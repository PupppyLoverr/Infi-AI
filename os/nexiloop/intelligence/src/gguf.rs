//! Reads the metadata of a local `.gguf` model (llama.cpp's format, versions 2 and 3) for the model
//! picker: architecture, trained context, layer and head counts, and the quantisation, which give a
//! RAM estimate for any context window without loading the model.

use std::fs::File;
use std::io::{BufReader, Read, Seek, SeekFrom};
use std::path::Path;

#[derive(Debug, Clone, Default, PartialEq)]
pub struct GgufInfo {
    pub architecture: String,
    pub name: String,
    pub context_length: u64,
    pub block_count: u64,
    pub embedding_length: u64,
    pub head_count: u64,
    pub head_count_kv: u64,
    pub key_length: u64,
    pub value_length: u64,
    pub file_type: Option<u32>,
    pub file_size: u64,
}

impl GgufInfo {
    /// The quantisation as llama.cpp names it (`Q4_K_M`), from the file type or the file name.
    pub fn quant(&self, file_name: &str) -> String {
        let named = match self.file_type {
            Some(0) => "F32",
            Some(1) => "F16",
            Some(2) => "Q4_0",
            Some(3) => "Q4_1",
            Some(7) => "Q8_0",
            Some(8) => "Q5_0",
            Some(9) => "Q5_1",
            Some(10) => "Q2_K",
            Some(11) => "Q3_K_S",
            Some(12) => "Q3_K_M",
            Some(13) => "Q3_K_L",
            Some(14) => "Q4_K_S",
            Some(15) => "Q4_K_M",
            Some(16) => "Q5_K_S",
            Some(17) => "Q5_K_M",
            Some(18) => "Q6_K",
            Some(32) => "BF16",
            _ => "",
        };
        if !named.is_empty() {
            return named.into();
        }
        quant_from_name(file_name).unwrap_or_else(|| "GGUF".into())
    }

    /// Bytes of the KV cache for `ctx` tokens at f16 (2 bytes per value, keys and values).
    pub fn kv_bytes(&self, ctx: u64) -> u64 {
        if self.block_count == 0 {
            return 0;
        }
        let heads = self.head_count.max(1);
        let kv_heads = if self.head_count_kv > 0 { self.head_count_kv } else { heads };
        let k = if self.key_length > 0 { self.key_length } else { self.embedding_length / heads };
        let v = if self.value_length > 0 { self.value_length } else { self.embedding_length / heads };
        self.block_count * ctx * kv_heads * (k + v) * 2
    }

    /// Weights + KV cache + a compute buffer that grows with the context (llama.cpp's is roughly
    /// a few hundred MB at 4K): what loading this model at `ctx` takes in RAM.
    pub fn ram_estimate(&self, ctx: u64) -> u64 {
        let compute = 96 * 1024 * 1024 + ctx * self.embedding_length.max(2048) * 4 * 4;
        self.file_size + self.kv_bytes(ctx) + compute
    }

    /// The largest context, a power of two from 2K up to the trained length, that fits in `budget`.
    #[cfg_attr(not(test), allow(dead_code))]
    pub fn max_context_within(&self, budget: u64) -> u64 {
        let trained = if self.context_length > 0 { self.context_length } else { 4096 };
        let mut best = 0;
        let mut ctx = 2048;
        while ctx <= trained {
            if self.ram_estimate(ctx) <= budget {
                best = ctx;
            }
            ctx *= 2;
        }
        best
    }
}

pub fn quant_from_name(name: &str) -> Option<String> {
    let upper = name.to_ascii_uppercase();
    for q in [
        "IQ4_XS", "IQ4_NL", "IQ3_XXS", "IQ3_M", "IQ2_XS", "Q4_K_M", "Q4_K_S", "Q5_K_M", "Q5_K_S", "Q3_K_M", "Q3_K_L",
        "Q3_K_S", "Q6_K", "Q8_0", "Q4_0", "Q4_1", "Q5_0", "Q5_1", "Q2_K", "BF16", "F16", "F32",
    ] {
        if upper.contains(q) {
            return Some(q.into());
        }
    }
    None
}

struct Reader<R: Read + Seek> {
    r: R,
}

impl<R: Read + Seek> Reader<R> {
    fn u32(&mut self) -> std::io::Result<u32> {
        let mut b = [0; 4];
        self.r.read_exact(&mut b)?;
        Ok(u32::from_le_bytes(b))
    }
    fn u64(&mut self) -> std::io::Result<u64> {
        let mut b = [0; 8];
        self.r.read_exact(&mut b)?;
        Ok(u64::from_le_bytes(b))
    }
    fn string(&mut self) -> std::io::Result<String> {
        let n = self.u64()?;
        if n > 1 << 20 {
            return Err(std::io::Error::new(std::io::ErrorKind::InvalidData, "string too long"));
        }
        let mut b = vec![0; n as usize];
        self.r.read_exact(&mut b)?;
        Ok(String::from_utf8_lossy(&b).into_owned())
    }
    fn skip(&mut self, n: u64) -> std::io::Result<()> {
        self.r.seek(SeekFrom::Current(n as i64)).map(|_| ())
    }
    /// A scalar value as u64 when it is an integer type; skips anything else.
    fn value(&mut self, ty: u32) -> std::io::Result<Option<u64>> {
        Ok(match ty {
            0 | 1 | 7 => {
                let mut b = [0; 1];
                self.r.read_exact(&mut b)?;
                Some(b[0] as u64)
            }
            2 | 3 => {
                let mut b = [0; 2];
                self.r.read_exact(&mut b)?;
                Some(u16::from_le_bytes(b) as u64)
            }
            4 | 5 => Some(self.u32()? as u64),
            6 => {
                self.skip(4)?;
                None
            }
            10 | 11 => Some(self.u64()?),
            12 => {
                self.skip(8)?;
                None
            }
            8 => {
                let n = self.u64()?;
                self.skip(n)?;
                None
            }
            9 => {
                let inner = self.u32()?;
                let n = self.u64()?;
                match inner {
                    0 | 1 | 7 => self.skip(n)?,
                    2 | 3 => self.skip(n * 2)?,
                    4..=6 => self.skip(n * 4)?,
                    10..=12 => self.skip(n * 8)?,
                    8 => {
                        for _ in 0..n {
                            let l = self.u64()?;
                            self.skip(l)?;
                        }
                    }
                    _ => return Err(std::io::Error::new(std::io::ErrorKind::InvalidData, "nested array")),
                }
                None
            }
            _ => return Err(std::io::Error::new(std::io::ErrorKind::InvalidData, "unknown value type")),
        })
    }
}

pub fn read(path: &Path) -> std::io::Result<GgufInfo> {
    let file = File::open(path)?;
    let size = file.metadata()?.len();
    read_from(BufReader::new(file), size)
}

pub fn read_from<R: Read + Seek>(r: R, file_size: u64) -> std::io::Result<GgufInfo> {
    let mut rd = Reader { r };
    let mut magic = [0; 4];
    rd.r.read_exact(&mut magic)?;
    if &magic != b"GGUF" {
        return Err(std::io::Error::new(std::io::ErrorKind::InvalidData, "not a GGUF file"));
    }
    let version = rd.u32()?;
    if !(2..=3).contains(&version) {
        return Err(std::io::Error::new(std::io::ErrorKind::InvalidData, format!("GGUF version {version}")));
    }
    let _tensors = rd.u64()?;
    let kv = rd.u64()?;
    let mut info = GgufInfo { file_size, ..Default::default() };
    let mut ints: Vec<(String, u64)> = Vec::new();
    for _ in 0..kv.min(100_000) {
        let key = rd.string()?;
        let ty = rd.u32()?;
        if ty == 8 && (key == "general.architecture" || key == "general.name") {
            let s = rd.string()?;
            if key == "general.architecture" {
                info.architecture = s;
            } else {
                info.name = s;
            }
            continue;
        }
        if let Some(v) = rd.value(ty)? {
            if key == "general.file_type" {
                info.file_type = Some(v as u32);
            } else {
                ints.push((key, v));
            }
        }
    }
    let arch = info.architecture.clone();
    let get = |suffix: &str| ints.iter().find(|(k, _)| *k == format!("{arch}.{suffix}")).map(|(_, v)| *v).unwrap_or(0);
    info.context_length = get("context_length");
    info.block_count = get("block_count");
    info.embedding_length = get("embedding_length");
    info.head_count = get("attention.head_count");
    info.head_count_kv = get("attention.head_count_kv");
    info.key_length = get("attention.key_length");
    info.value_length = get("attention.value_length");
    Ok(info)
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::io::Cursor;

    fn kv_str(out: &mut Vec<u8>, k: &str, v: &str) {
        out.extend((k.len() as u64).to_le_bytes());
        out.extend(k.as_bytes());
        out.extend(8u32.to_le_bytes());
        out.extend((v.len() as u64).to_le_bytes());
        out.extend(v.as_bytes());
    }
    fn kv_u32(out: &mut Vec<u8>, k: &str, v: u32) {
        out.extend((k.len() as u64).to_le_bytes());
        out.extend(k.as_bytes());
        out.extend(4u32.to_le_bytes());
        out.extend(v.to_le_bytes());
    }

    /// A Qwen2.5-1.5B-shaped header with a tokenizer array to skip.
    fn sample() -> Vec<u8> {
        let mut b = b"GGUF".to_vec();
        b.extend(3u32.to_le_bytes());
        b.extend(0u64.to_le_bytes());
        b.extend(9u64.to_le_bytes());
        kv_str(&mut b, "general.architecture", "qwen2");
        kv_str(&mut b, "general.name", "Qwen2.5 1.5B Instruct");
        // tokenizer.ggml.tokens: an array of 3 strings
        let k = "tokenizer.ggml.tokens";
        b.extend((k.len() as u64).to_le_bytes());
        b.extend(k.as_bytes());
        b.extend(9u32.to_le_bytes());
        b.extend(8u32.to_le_bytes());
        b.extend(3u64.to_le_bytes());
        for t in ["a", "bc", "def"] {
            b.extend((t.len() as u64).to_le_bytes());
            b.extend(t.as_bytes());
        }
        kv_u32(&mut b, "qwen2.context_length", 32768);
        kv_u32(&mut b, "qwen2.block_count", 28);
        kv_u32(&mut b, "qwen2.embedding_length", 1536);
        kv_u32(&mut b, "qwen2.attention.head_count", 12);
        kv_u32(&mut b, "qwen2.attention.head_count_kv", 2);
        kv_u32(&mut b, "general.file_type", 15);
        b
    }

    #[test]
    fn reads_a_header_and_estimates_ram() {
        let info = read_from(Cursor::new(sample()), 1_100_000_000).unwrap();
        assert_eq!(info.architecture, "qwen2");
        assert_eq!(info.name, "Qwen2.5 1.5B Instruct");
        assert_eq!(info.context_length, 32768);
        assert_eq!(info.block_count, 28);
        assert_eq!(info.quant("x.gguf"), "Q4_K_M");
        // 28 layers × 4096 × 2 kv heads × (128 + 128) × 2 bytes = 112 MiB
        assert_eq!(info.kv_bytes(4096), 28 * 4096 * 2 * 256 * 2);
        assert!(info.ram_estimate(4096) > info.file_size);
        assert!(info.ram_estimate(32768) > info.ram_estimate(4096));
        let fit = info.max_context_within(1_600_000_000);
        assert!(fit >= 4096 && fit <= 32768, "{fit}");
        assert_eq!(info.max_context_within(100), 0);
    }

    #[test]
    fn rejects_other_files() {
        assert!(read_from(Cursor::new(b"PK\x03\x04....".to_vec()), 8).is_err());
        assert_eq!(quant_from_name("qwen2.5-3b-instruct-q5_k_m.gguf").as_deref(), Some("Q5_K_M"));
    }
}
