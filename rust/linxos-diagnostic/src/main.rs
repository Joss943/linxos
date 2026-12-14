//! Diagnostics à la demande. Seules les valeurs explicitement sélectionnées
//! entrent dans le rapport. Pas de journaux, de ligne de commande ou d'identité.
use std::env;
use std::fs::{self, OpenOptions};
use std::io::{self, Write};
use std::os::unix::fs::OpenOptionsExt;
use std::path::Path;
use std::process::Command;

fn lire(path: impl AsRef<Path>) -> Option<String> {
    fs::read_to_string(path).ok().map(|s| s.trim().to_owned())
}

fn commande(outil: &str, args: &[&str]) -> Option<String> {
    let r = Command::new("/usr/bin/timeout")
        .args(["-k", "1", "4", outil])
        .args(args)
        .env("LC_ALL", "C")
        .output()
        .ok()?;
    r.status
        .success()
        .then(|| String::from_utf8_lossy(&r.stdout).trim().to_owned())
}

fn sante(plein: u64, usine: u64) -> Option<u64> {
    if usine == 0 || plein == 0 {
        return None;
    }
    plein.checked_mul(100)?.checked_div(usine)
}
fn batterie(d: &Path) -> Option<u64> {
    ["energy", "charge"].iter().find_map(|unite| {
        let valeur = |suffixe| lire(d.join(format!("{unite}_{suffixe}")))?.parse().ok();
        sante(valeur("full")?, valeur("full_design")?)
    })
}

fn radio(base: &Path) -> Option<(usize, usize, usize)> {
    let (mut n, mut soft, mut hard) = (0, 0, 0);
    for f in fs::read_dir(base).ok()? {
        let p = f.ok()?.path();
        if !p.is_dir() {
            continue;
        }
        if lire(p.join("type"))? == "wlan" {
            n += 1;
            soft += usize::from(lire(p.join("soft"))? == "1");
            hard += usize::from(lire(p.join("hard"))? == "1");
        }
    }
    Some((n, soft, hard))
}

fn rapport(fr: bool) -> String {
    let t = |a: &'static str, b: &'static str| if fr { a } else { b };
    let inconnu = t("inconnu", "unknown");
    let oui = t("oui", "yes");
    let non = t("non", "no");
    let etat = |b: Option<bool>| match b {
        Some(true) => oui,
        Some(false) => non,
        None => inconnu,
    };
    let mut res = String::from("Lynx OS\n");
    let mut ligne = |label: &str, val: &str| res.push_str(&format!("{label} = {val}\n"));
    let service = |nom: &str, utilisateur: bool| {
        let mut args = vec!["show", "-p", "ActiveState", "--value", nom];
        if utilisateur {
            args.insert(0, "--user");
        }
        let valeur = commande("systemctl", &args)?;
        match valeur.as_str() {
            "active" => Some(true),
            "inactive" | "failed" => Some(false),
            _ => None,
        }
    };
    let present = |p: &str| Path::new(p).try_exists().ok();
    ligne(
        t("Démarrage UEFI", "UEFI boot"),
        etat(present("/sys/firmware/efi")),
    );
    ligne("GRUB (grub.cfg)", etat(present("/boot/grub/grub.cfg")));
    if let Some(k) = lire("/proc/sys/kernel/osrelease") {
        ligne(
            t("Initrd du noyau actif", "Current kernel initrd"),
            etat(present(&format!("/boot/initrd.img-{k}"))),
        );
    }
    ligne(
        t("Racine Btrfs", "Btrfs root"),
        etat(commande("findmnt", &["-no", "FSTYPE", "/"]).map(|s| s == "btrfs")),
    );
    ligne(
        t("Volume des instantanés monté", "Snapshot volume mounted"),
        etat(lire("/proc/self/mountinfo").map(|s| {
            s.lines()
                .any(|l| l.split_whitespace().nth(4) == Some("/.instantanes"))
        })),
    );
    let espace = commande("df", &["--output=pcent", "/"]).and_then(|s| {
        s.lines()
            .last()?
            .trim()
            .strip_suffix('%')?
            .parse::<u32>()
            .ok()
    });
    ligne(
        t("Occupation de la racine (%)", "Root used (%)"),
        &espace.map(|x| x.to_string()).unwrap_or(inconnu.to_string()),
    );
    ligne(
        t("Service du pare-feu actif", "Firewall service active"),
        etat(service("linxos-parefeu.service", false)),
    );
    ligne(
        t("Filtrage entrant par défaut", "Default input drop"),
        etat(
            commande(
                "/usr/sbin/nft",
                &["list", "chain", "inet", "linxos", "entree"],
            )
            .map(|s| s.contains("policy drop;")),
        ),
    );
    ligne(
        "AppArmor",
        etat(lire("/sys/module/apparmor/parameters/enabled").map(|s| s == "Y")),
    );
    let sb = commande("mokutil", &["--sb-state"]);
    ligne(
        "Secure Boot",
        match sb.as_deref().and_then(|s| s.lines().next()) {
            Some("SecureBoot enabled") => oui,
            Some("SecureBoot disabled") => non,
            _ => inconnu,
        },
    );
    let dns = commande("resolvectl", &["dnsovertls"]);
    ligne(
        t(
            "DNS sur TLS (politique globale)",
            "DNS over TLS (global policy)",
        ),
        match dns
            .as_deref()
            .and_then(|s| s.lines().find_map(|l| l.strip_prefix("Global: ")))
        {
            Some("yes") => t("obligatoire", "required"),
            Some("no") => non,
            Some("opportunistic") => t("si disponible", "opportunistic"),
            _ => inconnu,
        },
    );
    ligne(
        t("Horloge synchronisée", "Clock synchronized"),
        etat(
            commande("timedatectl", &["show", "-p", "NTPSynchronized", "--value"])
                .map(|s| s == "yes"),
        ),
    );
    for nom in [
        "pipewire.service",
        "wireplumber.service",
        "pipewire-pulse.service",
    ] {
        ligne(nom, etat(service(nom, true)));
    }
    if let Some((n, soft, hard)) = radio(Path::new("/sys/class/rfkill")) {
        ligne(
            t(
                "Wi-Fi (radios, blocages logiciels, matériels)",
                "Wi-Fi (radios, software blocks, hardware blocks)",
            ),
            &format!("{n}, {soft}, {hard}"),
        );
    } else {
        ligne("Wi-Fi", inconnu);
    }
    let mut count = 0;
    for f in fs::read_dir("/sys/class/power_supply")
        .into_iter()
        .flatten()
        .flatten()
    {
        let p = f.path();
        if lire(p.join("type")).as_deref() != Some("Battery") {
            continue;
        }
        count += 1;
        let v = batterie(&p)
            .map(|v| format!("{v} %"))
            .unwrap_or(inconnu.to_string());
        ligne(
            &format!("{} {count}", t("Santé batterie", "Battery health")),
            &v,
        );
    }
    if count == 0 {
        ligne(t("Batterie", "Battery"), t("non détectée", "not detected"));
    }
    res
}

// Le journal dpkg enregistre une ligne par paquet. Ignorer les commandes APT.
fn operation(l: &str, fr: bool) -> Option<String> {
    let mut it = l.split_whitespace();
    let (jour, heure, acte, pkg, ancien, nouveau) = (
        it.next()?,
        it.next()?,
        it.next()?,
        it.next()?,
        it.next()?,
        it.next()?,
    );
    if !matches!(acte, "upgrade" | "install" | "remove" | "purge")
        || l.chars().any(|c| c.is_control())
    {
        return None;
    }
    let nom = match (fr, acte) {
        (true, "upgrade") => "mise à jour",
        (true, "install") => "installation",
        (true, "remove") => "suppression",
        _ => acte,
    };
    Some(format!(
        "{jour} {heure}  {nom}  {pkg}  {ancien} → {nouveau}"
    ))
}

fn historique(fr: bool) -> io::Result<()> {
    let mut n = 0;
    for i in 0..=12 {
        let fichier = match i {
            0 => "/var/log/dpkg.log".into(),
            1 => "/var/log/dpkg.log.1".into(),
            _ => format!("/var/log/dpkg.log.{i}.gz"),
        };
        if !Path::new(&fichier).exists() {
            continue;
        }
        let lignes =
            commande("zcat", &["-f", "--", &fichier]).ok_or_else(|| io::Error::other(fichier))?;
        for l in lignes.lines().rev().filter_map(|l| operation(l, fr)) {
            println!("{l}");
            n += 1;
            if n == 50 {
                return Ok(());
            }
        }
    }
    if n == 0 {
        println!(
            "{}",
            if fr {
                "Aucune opération lisible"
            } else {
                "No readable entries"
            }
        );
    }
    Ok(())
}

fn exporter(p: &Path, texte: &str) -> io::Result<()> {
    let mut f = OpenOptions::new()
        .create_new(true)
        .write(true)
        .mode(0o600)
        .open(p)?;
    f.write_all(texte.as_bytes())?;
    f.sync_all()
}
fn main() -> io::Result<()> {
    let fr = ["LC_ALL", "LC_MESSAGES", "LANG"]
        .iter()
        .find_map(|k| env::var(k).ok().filter(|v| !v.is_empty()))
        .is_some_and(|s| s.starts_with("fr"));
    let args: Vec<_> = env::args().skip(1).collect();
    match args.first().map(String::as_str) {
        Some("--etat") if args.len() == 1 => print!("{}", rapport(fr)),
        Some("--export") if args.len() == 2 => exporter(Path::new(&args[1]), &rapport(fr))?,
        Some("--historique") if args.len() == 1 => historique(fr)?,
        Some("--ports") if args.len() == 1 => {
            println!(
                "{}",
                if fr {
                    "Ports locaux TCP/UDP. Les processus des autres comptes peuvent être masqués."
                } else {
                    "Local TCP/UDP ports. Processes owned by other users may be hidden."
                }
            );
            let ss = commande("ss", &["-lntup"]).ok_or_else(|| io::Error::other("ss"))?;
            println!("{ss}");
        }
        Some("--help") => println!(
            "linxos-docteur [--corriger | --etat | --export {} | --historique | --ports]",
            if fr { "FICHIER" } else { "FILE" }
        ),
        _ => {
            eprintln!(
                "linxos-docteur --etat | --export {} | --historique | --ports",
                if fr { "FICHIER" } else { "FILE" }
            );
            std::process::exit(2);
        }
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn charge() {
        assert_eq!(sante(4300, 5000), Some(86));
        assert_eq!(sante(1, 0), None);
        assert_eq!(sante(u64::MAX, 1), None);
    }
    #[test]
    fn filtrer() {
        let l = "2026-10-01 10:11:12 upgrade linux:amd64 1.0 2.0";
        assert!(operation(l, true).unwrap().contains("mise à jour"));
        assert!(operation(l, false).unwrap().contains("upgrade"));
        assert!(operation("Commandline: apt install local.deb", true).is_none());
        assert!(operation("2026-01-01 00:00:00 status installed a 1", true).is_none());
    }
    #[test]
    fn prive() {
        use std::os::unix::fs::{symlink, PermissionsExt};
        let d = env::temp_dir().join(format!("linxos-test-{}", std::process::id()));
        fs::create_dir(&d).unwrap();
        let p = d.join("rapport");
        exporter(&p, "initial").unwrap();
        assert_eq!(p.metadata().unwrap().permissions().mode() & 0o777, 0o600);
        assert!(exporter(&p, "autre").is_err());
        symlink(&p, d.join("lien")).unwrap();
        assert!(exporter(&d.join("lien"), "autre").is_err());
        assert_eq!(lire(&p).unwrap(), "initial");
        let w = d.join("wifi");
        fs::create_dir(&w).unwrap();
        for (k, v) in [("type", "wlan"), ("soft", "1"), ("hard", "0")] {
            fs::write(w.join(k), v).unwrap();
        }
        assert_eq!(radio(&d), Some((1, 1, 0)));
        fs::remove_dir_all(d).unwrap();
    }
}
