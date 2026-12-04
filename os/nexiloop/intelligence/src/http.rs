//! A small HTTP/1.1 client for local model servers (Ollama, llama.cpp's llama-server, LM Studio).
//! It only connects to the loopback address: nothing the assistant does locally leaves the machine
//! through it, and the daemon needs no TLS stack. Responses can be streamed line by line (NDJSON and
//! server-sent events), with a cancel flag checked between reads.

use std::io::{BufRead, BufReader, Read, Write};
use std::net::{SocketAddr, TcpStream};
use std::sync::atomic::{AtomicBool, Ordering};
use std::time::Duration;

#[derive(Debug)]
pub struct Response {
    pub status: u16,
    pub body: String,
}

fn connect(port: u16, timeout: Duration) -> std::io::Result<TcpStream> {
    let addr = SocketAddr::from(([127, 0, 0, 1], port));
    let s = TcpStream::connect_timeout(&addr, timeout)?;
    s.set_read_timeout(Some(Duration::from_secs(600)))?;
    s.set_write_timeout(Some(Duration::from_secs(30)))?;
    Ok(s)
}

fn request(method: &str, port: u16, path: &str, body: Option<&str>) -> String {
    let mut r = format!("{method} {path} HTTP/1.1\r\nHost: 127.0.0.1:{port}\r\nUser-Agent: nl-intelligenced\r\nAccept: */*\r\nConnection: close\r\n");
    if let Some(b) = body {
        r.push_str(&format!("Content-Type: application/json\r\nContent-Length: {}\r\n", b.len()));
    }
    r.push_str("\r\n");
    if let Some(b) = body {
        r.push_str(b);
    }
    r
}

struct Head {
    status: u16,
    chunked: bool,
    length: Option<usize>,
}

fn read_head(r: &mut impl BufRead) -> std::io::Result<Head> {
    let mut line = String::new();
    r.read_line(&mut line)?;
    let status = line.split_whitespace().nth(1).and_then(|s| s.parse().ok()).unwrap_or(0);
    let mut head = Head { status, chunked: false, length: None };
    loop {
        line.clear();
        if r.read_line(&mut line)? == 0 || line == "\r\n" || line == "\n" {
            break;
        }
        let lower = line.to_ascii_lowercase();
        if lower.starts_with("transfer-encoding:") && lower.contains("chunked") {
            head.chunked = true;
        } else if let Some(v) = lower.strip_prefix("content-length:") {
            head.length = v.trim().parse().ok();
        }
    }
    Ok(head)
}

/// The body as a reader with chunked encoding removed.
struct Body<R: BufRead> {
    r: R,
    chunked: bool,
    left: usize,
    done: bool,
}

impl<R: BufRead> Read for Body<R> {
    fn read(&mut self, buf: &mut [u8]) -> std::io::Result<usize> {
        if self.done {
            return Ok(0);
        }
        if !self.chunked {
            return self.r.read(buf);
        }
        if self.left == 0 {
            let mut line = String::new();
            if self.r.read_line(&mut line)? == 0 {
                self.done = true;
                return Ok(0);
            }
            if line.trim().is_empty() {
                line.clear();
                self.r.read_line(&mut line)?;
            }
            let size = usize::from_str_radix(line.trim().split(';').next().unwrap_or("0"), 16).unwrap_or(0);
            if size == 0 {
                self.done = true;
                return Ok(0);
            }
            self.left = size;
        }
        let n = buf.len().min(self.left);
        let got = self.r.read(&mut buf[..n])?;
        self.left -= got;
        if got == 0 {
            self.done = true;
        }
        Ok(got)
    }
}

pub fn get(port: u16, path: &str, timeout: Duration) -> std::io::Result<Response> {
    send("GET", port, path, None, timeout)
}

fn send(method: &str, port: u16, path: &str, body: Option<&str>, timeout: Duration) -> std::io::Result<Response> {
    let mut s = connect(port, timeout)?;
    s.set_read_timeout(Some(timeout.max(Duration::from_secs(2))))?;
    s.write_all(request(method, port, path, body).as_bytes())?;
    let mut r = BufReader::new(s);
    let head = read_head(&mut r)?;
    let mut out = Vec::new();
    let mut b = Body { r, chunked: head.chunked, left: 0, done: false };
    match head.length {
        Some(n) if !head.chunked => {
            out.resize(n.min(64 << 20), 0);
            b.read_exact(&mut out)?;
        }
        _ => {
            b.take(64 << 20).read_to_end(&mut out)?;
        }
    }
    Ok(Response { status: head.status, body: String::from_utf8_lossy(&out).into_owned() })
}

/// POSTs and hands every line of the body to `line` until it returns false, the body ends or
/// `cancel` is set. Returns the status.
pub fn post_stream(
    port: u16,
    path: &str,
    body: &str,
    cancel: &AtomicBool,
    mut line: impl FnMut(&str) -> bool,
) -> std::io::Result<u16> {
    let mut s = connect(port, Duration::from_secs(3))?;
    s.set_read_timeout(Some(Duration::from_millis(500)))?;
    s.write_all(request("POST", port, path, Some(body)).as_bytes())?;
    let mut r = BufReader::new(s);
    // The head can take as long as the model takes to start answering.
    let head = loop {
        match read_head(&mut r) {
            Ok(h) => break h,
            Err(e) if matches!(e.kind(), std::io::ErrorKind::WouldBlock | std::io::ErrorKind::TimedOut) => {
                if cancel.load(Ordering::Relaxed) {
                    return Ok(499);
                }
            }
            Err(e) => return Err(e),
        }
    };
    let mut body = BufReader::new(Body { r, chunked: head.chunked, left: 0, done: false });
    let mut buf = String::new();
    loop {
        if cancel.load(Ordering::Relaxed) {
            return Ok(499);
        }
        match body.read_line(&mut buf) {
            Ok(0) => break,
            Ok(_) => {
                if buf.ends_with('\n') {
                    let l = buf.trim_end().to_string();
                    buf.clear();
                    if !l.is_empty() && !line(&l) {
                        break;
                    }
                }
            }
            Err(e) if matches!(e.kind(), std::io::ErrorKind::WouldBlock | std::io::ErrorKind::TimedOut) => continue,
            Err(e) => return Err(e),
        }
    }
    if !buf.trim().is_empty() {
        line(buf.trim());
    }
    Ok(head.status)
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::net::TcpListener;

    fn serve_once(reply: &'static str) -> u16 {
        let l = TcpListener::bind("127.0.0.1:0").unwrap();
        let port = l.local_addr().unwrap().port();
        std::thread::spawn(move || {
            let (mut s, _) = l.accept().unwrap();
            let mut buf = [0; 4096];
            let _ = s.read(&mut buf);
            s.write_all(reply.as_bytes()).unwrap();
        });
        port
    }

    #[test]
    fn reads_a_plain_body() {
        let port = serve_once("HTTP/1.1 200 OK\r\nContent-Length: 11\r\n\r\n{\"ok\":true}");
        let r = get(port, "/api/tags", Duration::from_secs(2)).unwrap();
        assert_eq!(r.status, 200);
        assert_eq!(r.body, "{\"ok\":true}");
    }

    #[test]
    fn streams_chunked_lines() {
        let port = serve_once(
            "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n6\r\n{\"a\":1\r\n3\r\n}\n{\r\n7\r\n\"b\":2}\n\r\n0\r\n\r\n",
        );
        let cancel = AtomicBool::new(false);
        let mut lines = vec![];
        let status = post_stream(port, "/api/chat", "{}", &cancel, |l| {
            lines.push(l.to_string());
            true
        })
        .unwrap();
        assert_eq!(status, 200);
        assert_eq!(lines, vec!["{\"a\":1}", "{\"b\":2}"]);
    }
}
