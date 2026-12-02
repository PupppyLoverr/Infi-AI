//! Just enough Mach-O to know which CPUs an executable was built for.

pub const CPU_X86_64: u32 = 0x0100_0007;
pub const CPU_ARM64: u32 = 0x0100_000c;
pub const CPU_I386: u32 = 7;
pub const CPU_PPC: u32 = 18;

pub fn cpu_name(cpu: u32) -> &'static str {
    match cpu {
        CPU_X86_64 => "x86_64",
        CPU_ARM64 => "arm64",
        CPU_I386 => "i386",
        CPU_PPC => "ppc",
        _ => "unknown",
    }
}

/// The CPU types of every slice; empty when `bytes` is not Mach-O.
pub fn architectures(bytes: &[u8]) -> Vec<u32> {
    if bytes.len() < 8 {
        return vec![];
    }
    let be = |o: usize| u32::from_be_bytes(bytes[o..o + 4].try_into().unwrap());
    let le = |o: usize| u32::from_le_bytes(bytes[o..o + 4].try_into().unwrap());
    match be(0) {
        // Fat (universal) header, big-endian; 0xcafebabf is the 64-bit variant.
        0xcafe_babe | 0xcafe_babf => {
            let wide = be(0) == 0xcafe_babf;
            let count = be(4) as usize;
            // Java class files share the magic; real fat files have few slices.
            if count == 0 || count > 16 {
                return vec![];
            }
            let stride = if wide { 32 } else { 20 };
            (0..count)
                .filter_map(|i| {
                    let o = 8 + i * stride;
                    (o + 4 <= bytes.len()).then(|| be(o))
                })
                .collect()
        }
        _ => match le(0) {
            0xfeed_facf | 0xfeed_face => vec![le(4)],
            _ => match be(0) {
                0xfeed_facf | 0xfeed_face => vec![be(4)],
                _ => vec![],
            },
        },
    }
}

pub fn host_cpu() -> u32 {
    if cfg!(target_arch = "aarch64") { CPU_ARM64 } else { CPU_X86_64 }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn thin_x86_64() {
        let mut b = vec![0xcf, 0xfa, 0xed, 0xfe];
        b.extend_from_slice(&CPU_X86_64.to_le_bytes());
        assert_eq!(architectures(&b), vec![CPU_X86_64]);
    }

    #[test]
    fn universal_binary() {
        let mut b = vec![0xca, 0xfe, 0xba, 0xbe, 0, 0, 0, 2];
        for cpu in [CPU_X86_64, CPU_ARM64] {
            b.extend_from_slice(&cpu.to_be_bytes());
            b.extend_from_slice(&[0u8; 16]);
        }
        assert_eq!(architectures(&b), vec![CPU_X86_64, CPU_ARM64]);
    }

    #[test]
    fn not_macho() {
        assert!(architectures(b"\x7fELF\x02\x01\x01\0").is_empty());
    }
}
