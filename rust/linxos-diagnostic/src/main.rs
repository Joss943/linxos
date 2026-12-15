//! Diagnostics à la demande. Seules les valeurs explicitement sélectionnées
//! entrent dans le rapport. Pas de journaux, de ligne de commande ou d'identité.
#![forbid(unsafe_code)]

use std::env;
use std::fs::{self, OpenOptions};
use std::io::{self, Write};
use std::os::unix::fs::{MetadataExt, OpenOptionsExt};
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

fn materiel(fr: bool) -> String {
    let t = |a: &'static str, b: &'static str| if fr { a } else { b };
    let inconnu = t("inconnu", "unknown");
    let mut res = String::from(t("Lynx OS — Diagnostic matériel hors ligne\n", "Lynx OS — Offline hardware diagnostics\n"));
    let mut ligne = |label: &str, val: &str| res.push_str(&format!("{label} = {val}\n"));

    // Processeur (modèle + cœurs logiques)
    if let Some(cpu) = lire("/proc/cpuinfo") {
        let modele = cpu
            .lines()
            .find_map(|l| l.strip_prefix("model name"))
            .and_then(|l| l.split_once(':'))
            .map(|(_, v)| v.trim())
            .unwrap_or(inconnu);
        let coeurs = cpu
            .lines()
            .filter(|l| l.starts_with("processor"))
            .count();
        ligne(t("Processeur", "CPU"), &format!("{modele} ({coeurs} threads)"));
    }
    if let Some(k) = lire("/proc/sys/kernel/osrelease") {
        ligne(t("Noyau Linux", "Linux kernel"), &k);
    }

    // Température maximale observée
    let mut max_temp: Option<f64> = None;
    for z in 0..16 {
        if let Some(s) = lire(format!("/sys/class/thermal/thermal_zone{z}/temp")) {
            if let Ok(mv) = s.parse::<f64>() {
                let c = mv / 1000.0;
                if (1.0..150.0).contains(&c) {
                    max_temp = Some(max_temp.map_or(c, |m| m.max(c)));
                }
            }
        }
    }
    if let Some(c) = max_temp {
        ligne(t("Température max", "Max temperature"), &format!("{c:.1} °C"));
    }

    // Mémoire vive + zram
    if let Some(mem) = lire("/proc/meminfo") {
        let champ = |cle: &str| -> Option<u64> {
            mem.lines()
                .find_map(|l| l.strip_prefix(cle))
                .and_then(|v| v.split_whitespace().next())
                .and_then(|n| n.parse::<u64>().ok())
        };
        if let (Some(tot), Some(dispo)) = (champ("MemTotal:"), champ("MemAvailable:")) {
            ligne(
                t("Mémoire vive", "RAM"),
                &format!(
                    "{} Mio {} / {} Mio",
                    dispo / 1024,
                    t("disponibles", "available"),
                    tot / 1024
                ),
            );
        }
    }
    if let Some(mm) = lire("/sys/block/zram0/mm_stat") {
        let mut it = mm.split_whitespace();
        if let (Some(orig), Some(comp)) = (
            it.next().and_then(|s| s.parse::<u64>().ok()),
            it.next().and_then(|s| s.parse::<u64>().ok()),
        ) {
            let algo = lire("/sys/block/zram0/comp_algorithm").unwrap_or_default();
            let actif = algo
                .split_whitespace()
                .find(|w| w.starts_with('[') && w.ends_with(']'))
                .map(|w| &w[1..w.len() - 1])
                .unwrap_or("zstd");
            ligne(
                "zram",
                &format!(
                    "{} ({} Mio → {} Mio)",
                    actif,
                    orig / 1_048_576,
                    comp / 1_048_576
                ),
            );
        }
    }

    // Pilotes GPU DRM et Vulkan matériel (sans exposer d'identifiant unique)
    let mut pilotes = Vec::new();
    if let Ok(entrees) = fs::read_dir("/sys/class/drm") {
        for e in entrees.flatten() {
            let nom = e.file_name().to_string_lossy().into_owned();
            if !nom.starts_with("renderD") {
                continue;
            }
            if let Ok(cible) = fs::read_link(e.path().join("device/driver")) {
                if let Some(drv) = cible.file_name().and_then(|s| s.to_str()) {
                    if !pilotes.iter().any(|p| p == drv) {
                        pilotes.push(drv.to_owned());
                    }
                }
            }
        }
    }
    let pilotes_str = pilotes.join(", ");
    ligne(
        t("Pilote GPU (DRM)", "GPU driver (DRM)"),
        if pilotes.is_empty() {
            t("aucun (rendu logiciel)", "none (software rendering)")
        } else {
            &pilotes_str
        },
    );
    let vulkan_hw = commande("vulkaninfo", &["--summary"])
        .map(|s| s.contains("INTEGRATED_GPU") || s.contains("DISCRETE_GPU"));
    ligne(
        t("Accélération Vulkan (rust-glass)", "Hardware Vulkan (rust-glass)"),
        match vulkan_hw {
            Some(true) => t("oui", "yes"),
            Some(false) => t("non (repli Rofi automatique)", "no (automatic Rofi fallback)"),
            None => inconnu,
        },
    );

    // Profil d'alimentation et batterie
    if let Some(pp) = commande("powerprofilesctl", &["get"]) {
        ligne(t("Profil d'énergie", "Power profile"), &pp);
    }
    let mut nb_bat = 0;
    for f in fs::read_dir("/sys/class/power_supply")
        .into_iter()
        .flatten()
        .flatten()
    {
        let p = f.path();
        if lire(p.join("type")).as_deref() != Some("Battery") {
            continue;
        }
        nb_bat += 1;
        let cap = lire(p.join("capacity")).unwrap_or_else(|| "?".into());
        let st = lire(p.join("status")).unwrap_or_else(|| "?".into());
        let s = batterie(&p)
            .map(|v| format!(", {} {v} %", t("santé", "health")))
            .unwrap_or_default();
        ligne(
            &format!("{} {nb_bat}", t("Batterie", "Battery")),
            &format!("{cap} % ({st}{s})"),
        );
    }

    // Disque racine
    let fs_type = commande("findmnt", &["-no", "FSTYPE", "/"]).unwrap_or_else(|| inconnu.into());
    let libre = commande("df", &["-h", "--output=avail,pcent", "/"])
        .and_then(|s| s.lines().last().map(|l| l.trim().to_owned()))
        .unwrap_or_else(|| inconnu.into());
    ligne(t("Stockage racine", "Root storage"), &format!("{fs_type} ({libre})"));

    res
}

/// Vérifie localement un éventuel ancien journal d'installation sans jamais
/// afficher son contenu ni aucun secret.
fn controler_journal_ancien(chemin: &Path, fr: bool) -> String {
    let t = |a: &'static str, b: &'static str| if fr { a } else { b };
    let Ok(meta) = fs::metadata(chemin) else {
        return format!(
            "{}\n",
            t(
                "Journal d'installation : absent (aucun risque local).",
                "Installation log: absent (no local exposure)."
            )
        );
    };
    let mode = meta.mode() & 0o777;
    let droits_ouverts = (mode & 0o077) != 0;
    let mut trace_bash = false;
    let mut lisible = false;
    if let Ok(contenu) = fs::read_to_string(chemin) {
        lisible = true;
        for l in contenu.lines().take(20000) {
            if l.starts_with("+ ") || l.starts_with("++ ") {
                if l.contains("chpasswd") || l.contains("cryptsetup") || l.contains("MDP") {
                    trace_bash = true;
                    break;
                }
            }
        }
    }
    let mut out = String::new();
    out.push_str(&format!(
        "{} = {:04o}\n",
        t("Droits du journal", "Log permissions"),
        mode
    ));
    if !lisible {
        out.push_str(t(
            "Contenu non lisible sans privilèges administrateur (permissions restreintes).\n",
            "Content not readable without administrator privileges (restricted permissions).\n",
        ));
    } else if trace_bash {
        out.push_str(t(
            "ALERTE : d'anciennes traces Bash susceptibles de contenir un secret ont été détectées (aucune ligne affichée).\nAction recommandée : sudo rm -f /var/log/linxos-installation.log\n",
            "WARNING: legacy Bash trace lines that may contain a secret were detected (no lines printed).\nRecommended action: sudo rm -f /var/log/linxos-installation.log\n",
        ));
    } else {
        out.push_str(t(
            "Aucune trace Bash sensible détectée dans le journal.\n",
            "No sensitive Bash trace detected in the installation log.\n",
        ));
    }
    if droits_ouverts {
        out.push_str(t(
            "ALERTE : permissions trop larges. Action recommandée : sudo chmod 600 /var/log/linxos-installation.log\n",
            "WARNING: overly broad permissions. Recommended action: sudo chmod 600 /var/log/linxos-installation.log\n",
        ));
    }
    out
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
        Some("--materiel") if args.len() == 1 => print!("{}", materiel(fr)),
        Some("--journaux-anciens") if args.len() == 1 => {
            print!(
                "{}",
                controler_journal_ancien(Path::new("/var/log/linxos-installation.log"), fr)
            );
        }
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
            "linxos-docteur [--corriger | --etat | --materiel | --journaux-anciens | --export {} | --historique | --ports]",
            if fr { "FICHIER" } else { "FILE" }
        ),
        _ => {
            eprintln!(
                "linxos-docteur --etat | --materiel | --journaux-anciens | --export {} | --historique | --ports",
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
        let _ = fs::remove_dir_all(&d);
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

    #[test]
    fn controle_journal_ancien_sans_fuite() {
        use std::os::unix::fs::PermissionsExt;
        let d = env::temp_dir().join(format!("linxos-log-test-{}", std::process::id()));
        let _ = fs::remove_dir_all(&d);
        fs::create_dir(&d).unwrap();
        let j = d.join("ancien.log");
        let secret = "MotDePasseFictifUnique9876";
        fs::write(&j, format!("LYNX_ETAPE 2 0\n+ printf '%s:%s' test {secret}\n+ chpasswd\n")).unwrap();
        fs::set_permissions(&j, fs::Permissions::from_mode(0o644)).unwrap();

        let bilan = controler_journal_ancien(&j, true);
        assert!(bilan.contains("ALERTE"));
        assert!(bilan.contains("0644"));
        assert!(!bilan.contains(secret), "le secret ne doit jamais être imprimé");

        let propre = d.join("propre.log");
        fs::write(&propre, "LYNX_ETAPE 2 0\nCopie SquashFS parallèle\n").unwrap();
        fs::set_permissions(&propre, fs::Permissions::from_mode(0o600)).unwrap();
        let bilan_ok = controler_journal_ancien(&propre, true);
        assert!(bilan_ok.contains("Aucune trace Bash sensible"));
        assert!(!bilan_ok.contains("ALERTE"));

        fs::remove_dir_all(d).unwrap();
    }
}
