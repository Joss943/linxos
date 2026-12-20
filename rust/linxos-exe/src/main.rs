//! linxos-exe : lance un programme Windows (.exe / .msi) avec Wine.
//! Détecte 32/64 bits en lisant l'en-tête PE, prépare un préfixe Wine
//! partagé et remplace son propre processus par Wine (zéro surcoût en RAM).
//! Aucune dépendance externe : bibliothèque standard uniquement.

#![forbid(unsafe_code)]

use std::env;
use std::fs::File;
use std::io::{Read, Seek, SeekFrom};
use std::os::unix::process::CommandExt;
use std::path::{Path, PathBuf};
use std::process::{exit, Command};

#[derive(Debug, PartialEq, Eq, Clone, Copy)]
enum Kind {
    Pe32,
    Pe64,
    Msi,
    Unknown,
}

impl Kind {
    fn label(self) -> &'static str {
        match self {
            Kind::Pe32 => "programme Windows 32 bits",
            Kind::Pe64 => "programme Windows 64 bits",
            Kind::Msi => "installateur Windows (.msi)",
            Kind::Unknown => "format inconnu",
        }
    }
}

fn has_ext(path: &Path, ext: &str) -> bool {
    path.extension()
        .and_then(|e| e.to_str())
        .is_some_and(|e| e.eq_ignore_ascii_case(ext))
}

/// Lit l'en-tête MZ/PE pour savoir si l'exécutable est 32 ou 64 bits.
fn detect(path: &Path) -> Kind {
    if has_ext(path, "msi") {
        return Kind::Msi;
    }
    let Ok(mut f) = File::open(path) else { return Kind::Unknown };
    let mut mz = [0u8; 64];
    if f.read_exact(&mut mz).is_err() || &mz[..2] != b"MZ" {
        return Kind::Unknown;
    }
    let pe_offset = u32::from_le_bytes([mz[60], mz[61], mz[62], mz[63]]) as u64;
    // "PE\0\0" (4 octets) + en-tête COFF (20 octets) + magic optionnel (2 octets)
    let mut hdr = [0u8; 26];
    if f.seek(SeekFrom::Start(pe_offset)).is_err()
        || f.read_exact(&mut hdr).is_err()
        || &hdr[..4] != b"PE\0\0"
    {
        return Kind::Unknown;
    }
    match u16::from_le_bytes([hdr[24], hdr[25]]) {
        0x10b => Kind::Pe32,
        0x20b => Kind::Pe64,
        _ => Kind::Unknown,
    }
}

fn wine_prefix() -> PathBuf {
    if let Some(p) = env::var_os("WINEPREFIX") {
        return PathBuf::from(p);
    }
    let home = env::var_os("HOME").map(PathBuf::from).unwrap_or_else(|| PathBuf::from("/tmp"));
    home.join(".local/share/linxos/wine")
}

/// Affiche une erreur dans une fenêtre (si zenity est là) et sur le terminal.
fn fail(msg: &str) -> ! {
    eprintln!("linxos-exe : {msg}");
    let _ = Command::new("zenity")
        .args(["--error", "--width=380", "--title=Lynx OS", "--text", msg])
        .status();
    exit(1);
}

fn main() {
    let mut args = env::args_os().skip(1);
    let Some(first) = args.next() else {
        eprintln!("Usage : linxos-exe [--info] <programme.exe|.msi> [arguments…]");
        exit(2);
    };

    let info_only = first == "--info";
    let target = if info_only {
        match args.next() {
            Some(t) => PathBuf::from(t),
            None => fail("Aucun fichier indiqué."),
        }
    } else {
        PathBuf::from(first)
    };

    if !target.is_file() {
        fail(&format!("Fichier introuvable : {}", target.display()));
    }
    let kind = detect(&target);

    if info_only {
        println!("{} : {}", target.display(), kind.label());
        exit(if kind == Kind::Unknown { 1 } else { 0 });
    }
    if kind == Kind::Unknown {
        fail(&format!("« {} » n'est pas un programme Windows valide.", target.display()));
    }

    let target = target.canonicalize().unwrap_or(target);
    let prefix = wine_prefix();
    if let Err(e) = std::fs::create_dir_all(&prefix) {
        fail(&format!("Impossible de créer {} : {e}", prefix.display()));
    }

    let mut cmd = Command::new("wine");
    cmd.env("WINEPREFIX", &prefix);
    if env::var_os("WINEDEBUG").is_none() {
        cmd.env("WINEDEBUG", "-all"); // pas de logs : moins de CPU et d'E/S
    }
    if let Some(dir) = target.parent() {
        cmd.current_dir(dir); // beaucoup de programmes cherchent leurs fichiers à côté d'eux
    }
    match kind {
        Kind::Msi => {
            cmd.arg("msiexec").arg("/i").arg(&target);
        }
        _ => {
            cmd.arg(&target);
        }
    }
    cmd.args(args);

    // exec() remplace ce processus par Wine : linxos-exe ne reste pas en mémoire.
    let err = cmd.exec();
    fail(&format!("Wine n'a pas pu démarrer : {err}"));
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::io::Write;

    fn fake_pe(magic: u16) -> tempfile::Tmp {
        let mut data = vec![0u8; 0x80 + 26];
        data[0] = b'M';
        data[1] = b'Z';
        data[60..64].copy_from_slice(&0x80u32.to_le_bytes());
        data[0x80..0x84].copy_from_slice(b"PE\0\0");
        data[0x80 + 24..0x80 + 26].copy_from_slice(&magic.to_le_bytes());
        tempfile::Tmp::new("exe", &data)
    }

    mod tempfile {
        use super::*;
        pub struct Tmp(pub PathBuf);
        impl Tmp {
            pub fn new(ext: &str, data: &[u8]) -> Tmp {
                static N: std::sync::atomic::AtomicU32 = std::sync::atomic::AtomicU32::new(0);
                let n = N.fetch_add(1, std::sync::atomic::Ordering::SeqCst);
                let p = env::temp_dir().join(format!("linxos-exe-test-{}-{n}.{ext}", std::process::id()));
                File::create(&p).unwrap().write_all(data).unwrap();
                Tmp(p)
            }
        }
        impl Drop for Tmp {
            fn drop(&mut self) {
                let _ = std::fs::remove_file(&self.0);
            }
        }
    }

    #[test]
    fn detects_32_bits() {
        assert_eq!(detect(&fake_pe(0x10b).0), Kind::Pe32);
    }

    #[test]
    fn detects_64_bits() {
        assert_eq!(detect(&fake_pe(0x20b).0), Kind::Pe64);
    }

    #[test]
    fn detects_msi_by_extension() {
        let t = tempfile::Tmp::new("MSI", b"anything");
        assert_eq!(detect(&t.0), Kind::Msi);
    }

    #[test]
    fn rejects_non_pe() {
        let t = tempfile::Tmp::new("exe", b"#!/bin/sh\necho pas un exe\n");
        assert_eq!(detect(&t.0), Kind::Unknown);
    }

    #[test]
    fn rejects_truncated_pe() {
        let t = tempfile::Tmp::new("exe", b"MZ");
        assert_eq!(detect(&t.0), Kind::Unknown);
    }
}
