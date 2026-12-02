//! Just enough PE to know the CPU, whether it is a GUI program, a .NET assembly, and which installer made it.

#[derive(Debug, Clone, PartialEq, Eq, serde::Serialize)]
pub struct PeInfo {
    pub machine: &'static str,
    pub gui: bool,
    pub dotnet: bool,
    pub installer: Option<&'static str>,
}

fn u16le(b: &[u8], o: usize) -> Option<u16> {
    b.get(o..o + 2).map(|s| u16::from_le_bytes([s[0], s[1]]))
}
fn u32le(b: &[u8], o: usize) -> Option<u32> {
    b.get(o..o + 4).map(|s| u32::from_le_bytes([s[0], s[1], s[2], s[3]]))
}

pub fn parse(bytes: &[u8]) -> Option<PeInfo> {
    if bytes.get(0..2)? != b"MZ" {
        return None;
    }
    let pe = u32le(bytes, 0x3c)? as usize;
    if bytes.get(pe..pe + 4)? != b"PE\0\0" {
        return None;
    }
    let machine = match u16le(bytes, pe + 4)? {
        0x014c => "i386",
        0x8664 => "x86_64",
        0xaa64 => "arm64",
        0x01c4 => "arm",
        _ => "unknown",
    };
    let optional = pe + 24;
    let magic = u16le(bytes, optional)?;
    let subsystem = u16le(bytes, optional + 68)?;
    // The CLR runtime header is data directory 14.
    let dirs = optional + if magic == 0x20b { 112 } else { 96 };
    let clr = u32le(bytes, dirs + 14 * 8).unwrap_or(0);
    let find = |needle: &[u8]| bytes.windows(needle.len()).any(|w| w == needle);
    let installer = if find(b"Inno Setup") {
        Some("inno")
    } else if find(b"Nullsoft") || find(b"NullsoftInst") {
        Some("nsis")
    } else if find(b"InstallShield") {
        Some("installshield")
    } else {
        None
    };
    Some(PeInfo { machine, gui: subsystem == 2, dotnet: clr != 0, installer })
}

#[cfg(test)]
mod tests {
    use super::*;

    fn pe(machine: u16, subsystem: u16) -> Vec<u8> {
        let mut b = vec![0u8; 512];
        b[0] = b'M';
        b[1] = b'Z';
        b[0x3c] = 0x80;
        b[0x80..0x84].copy_from_slice(b"PE\0\0");
        b[0x84..0x86].copy_from_slice(&machine.to_le_bytes());
        b[0x98..0x9a].copy_from_slice(&0x20bu16.to_le_bytes());
        b[0x98 + 68..0x98 + 70].copy_from_slice(&subsystem.to_le_bytes());
        b
    }

    #[test]
    fn reads_machine_and_subsystem() {
        let info = parse(&pe(0x8664, 2)).unwrap();
        assert_eq!(info.machine, "x86_64");
        assert!(info.gui);
        assert!(!info.dotnet);
        assert_eq!(info.installer, None);
    }

    #[test]
    fn rejects_other_files() {
        assert!(parse(b"\x7fELF....").is_none());
    }
}
