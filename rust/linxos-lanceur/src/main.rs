//! linxos-lanceur : lanceur universel hors ligne (applications, fichiers, snippets TOML, émojis).
//!
//!   linxos-lanceur liste epingles|toutes    une ligne par application (format rofi)
//!   linxos-lanceur lancer epingles|toutes N lance la N-ième application de la liste
//!   linxos-lanceur fichiers [REQUÊTE]       liste instantanée des fichiers du dossier personnel
//!   linxos-lanceur ouvrir CHEMIN            ouvre un fichier avec son application par défaut
//!   linxos-lanceur snippets [REQUÊTE]       liste les extraits TOML (~/.config/linxos/snippets.toml)
//!   linxos-lanceur snippet-texte ID         affiche le texte expansé d'un extrait ({{date}}, {{heure}})
//!   linxos-lanceur emojis [REQUÊTE]         liste hors ligne des émojis (FR + EN)
//!
//! Sécurité : aucun code non sûr, aucun shell. La ligne Exec des fichiers
//! .desktop est découpée selon la spécification freedesktop puis passée
//! directement à execve. Aucun démon ni index persistant en mémoire.
#![forbid(unsafe_code)]

use std::collections::HashMap;
use std::env;
use std::fs;
use std::io::{self, Write};
use std::os::unix::process::CommandExt;
use std::path::{Path, PathBuf};
use std::process::{exit, Command, Stdio};
use std::time::SystemTime;

const TAILLE_MAX: u64 = 256 * 1024;
const PROFONDEUR_MAX: usize = 3;
const FICHIERS_PROFONDEUR_MAX: usize = 4;
const FICHIERS_MAX: usize = 1200;

#[derive(Debug, Clone)]
struct Appli {
    id: String,
    nom: String,
    icone: String,
    meta: String,
    exec: Vec<String>,
    terminal: bool,
    dossier: Option<PathBuf>,
}

fn maison() -> PathBuf {
    env::var_os("HOME").map(PathBuf::from).unwrap_or_else(|| PathBuf::from("/"))
}

fn xdg(var: &str, defaut: &str) -> PathBuf {
    match env::var_os(var) {
        Some(v) if Path::new(&v).is_absolute() => PathBuf::from(v),
        _ => maison().join(defaut),
    }
}

/// Langues à essayer pour Name[..] : « fr_FR » puis « fr ».
fn langues() -> Vec<String> {
    let brut = ["LC_ALL", "LC_MESSAGES", "LANG"]
        .iter()
        .filter_map(|k| env::var(k).ok())
        .find(|v| !v.is_empty())
        .unwrap_or_default();
    let base = brut.split(|c| c == '.' || c == '@').next().unwrap_or("").to_string();
    let mut v = Vec::new();
    if !base.is_empty() && base != "C" && base != "POSIX" {
        if let Some((l, _)) = base.split_once('_') {
            v.push(base.clone());
            v.push(l.to_string());
        } else {
            v.push(base);
        }
    }
    v
}

fn bureaux() -> Vec<String> {
    env::var("XDG_CURRENT_DESKTOP")
        .unwrap_or_default()
        .split(':')
        .filter(|s| !s.is_empty())
        .map(|s| s.to_ascii_uppercase())
        .collect()
}

/// Échappements des valeurs de type chaîne (\s \n \t \r \\).
fn deseschapper(v: &str) -> String {
    let mut s = String::with_capacity(v.len());
    let mut it = v.chars();
    while let Some(c) = it.next() {
        if c != '\\' {
            s.push(c);
            continue;
        }
        match it.next() {
            Some('s') => s.push(' '),
            Some('n') => s.push('\n'),
            Some('t') => s.push('\t'),
            Some('r') => s.push('\r'),
            Some('\\') => s.push('\\'),
            Some(o) => {
                s.push('\\');
                s.push(o);
            }
            None => s.push('\\'),
        }
    }
    s
}

/// Découpe la ligne Exec (guillemets, échappements, codes de champ) sans shell.
fn decouper(exec: &str, nom: &str, icone: &str, fichier: &str) -> Option<Vec<String>> {
    let mut mots: Vec<String> = Vec::new();
    let mut cur = String::new();
    let mut guillemets = false;
    let mut mot = false;
    let mut it = exec.chars();
    while let Some(c) = it.next() {
        if guillemets {
            match c {
                '"' => guillemets = false,
                '\\' => match it.next() {
                    Some(n @ ('"' | '`' | '$' | '\\')) => cur.push(n),
                    Some(n) => {
                        cur.push('\\');
                        cur.push(n);
                    }
                    None => return None,
                },
                _ => cur.push(c),
            }
        } else {
            match c {
                '"' => {
                    guillemets = true;
                    mot = true;
                }
                ' ' | '\t' => {
                    if mot {
                        mots.push(std::mem::take(&mut cur));
                        mot = false;
                    }
                }
                _ => {
                    cur.push(c);
                    mot = true;
                }
            }
        }
    }
    if guillemets {
        return None;
    }
    if mot {
        mots.push(cur);
    }
    let mut sortie = Vec::new();
    for m in mots {
        match m.as_str() {
            "%f" | "%F" | "%u" | "%U" | "%d" | "%D" | "%n" | "%N" | "%v" | "%m" => continue,
            "%i" => {
                if !icone.is_empty() {
                    sortie.push("--icon".to_string());
                    sortie.push(icone.to_string());
                }
                continue;
            }
            _ => {}
        }
        let mut s = String::new();
        let mut ch = m.chars();
        while let Some(c) = ch.next() {
            if c != '%' {
                s.push(c);
                continue;
            }
            match ch.next() {
                Some('%') => s.push('%'),
                Some('c') => s.push_str(nom),
                Some('k') => s.push_str(fichier),
                _ => {} // codes inconnus ou fichiers : retirés
            }
        }
        sortie.push(s);
    }
    match sortie.first() {
        Some(p) if !p.is_empty() => Some(sortie),
        _ => None,
    }
}

fn dans_path(prog: &str) -> bool {
    if prog.contains('/') {
        return Path::new(prog).is_file();
    }
    env::var_os("PATH")
        .map(|p| env::split_paths(&p).any(|d| d.join(prog).is_file()))
        .unwrap_or(false)
}

/// Lit un fichier .desktop. None : à cacher (et masque les fichiers de même identifiant plus bas).
fn lire(chemin: &Path, id: &str, langues: &[String], bureaux: &[String]) -> Option<Appli> {
    let meta = fs::metadata(chemin).ok()?;
    if !meta.is_file() || meta.len() > TAILLE_MAX {
        return None;
    }
    let texte = fs::read_to_string(chemin).ok()?;
    let mut cles: HashMap<&str, &str> = HashMap::new();
    let mut groupe = false;
    for ligne in texte.lines() {
        let l = ligne.trim();
        if l.is_empty() || l.starts_with('#') {
            continue;
        }
        if l.starts_with('[') {
            groupe = l == "[Desktop Entry]";
            continue;
        }
        if groupe {
            if let Some((k, v)) = l.split_once('=') {
                cles.entry(k.trim()).or_insert(v.trim());
            }
        }
    }
    let vrai = |k: &str| cles.get(k).is_some_and(|v| *v == "true");
    let local = |k: &str| -> Option<String> {
        for l in langues {
            if let Some(v) = cles.get(format!("{k}[{l}]").as_str()) {
                return Some(deseschapper(v));
            }
        }
        cles.get(k).map(|v| deseschapper(v))
    };
    if cles.get("Type").copied() != Some("Application") || vrai("NoDisplay") || vrai("Hidden") {
        return None;
    }
    let liste = |k: &str| -> Vec<String> {
        cles.get(k)
            .map(|v| v.split(';').filter(|s| !s.is_empty()).map(|s| s.to_ascii_uppercase()).collect())
            .unwrap_or_default()
    };
    let seulement = liste("OnlyShowIn");
    if !seulement.is_empty() && !seulement.iter().any(|b| bureaux.contains(b)) {
        return None;
    }
    if liste("NotShowIn").iter().any(|b| bureaux.contains(b)) {
        return None;
    }
    if let Some(t) = cles.get("TryExec") {
        if !dans_path(&deseschapper(t)) {
            return None;
        }
    }
    let nom = local("Name")?;
    let icone = cles.get("Icon").map(|v| deseschapper(v)).unwrap_or_default();
    let exec = decouper(
        &deseschapper(cles.get("Exec")?),
        &nom,
        &icone,
        &chemin.to_string_lossy(),
    )?;
    let meta = [local("GenericName"), local("Keywords"), local("Comment")]
        .into_iter()
        .flatten()
        .collect::<Vec<_>>()
        .join(" ");
    Some(Appli {
        id: id.to_string(),
        nom,
        icone,
        meta,
        exec,
        terminal: vrai("Terminal"),
        dossier: cles.get("Path").map(|p| PathBuf::from(deseschapper(p))),
    })
}

fn parcourir(dossier: &Path, prefixe: &str, profondeur: usize, vus: &mut HashMap<String, Option<Appli>>,
             langues: &[String], bureaux: &[String]) {
    let Ok(entrees) = fs::read_dir(dossier) else { return };
    let mut entrees: Vec<_> = entrees.flatten().collect();
    entrees.sort_by_key(|e| e.file_name());
    for e in entrees {
        let nom = e.file_name().to_string_lossy().into_owned();
        let chemin = e.path();
        let Ok(ty) = e.file_type() else { continue };
        if ty.is_dir() {
            if profondeur < PROFONDEUR_MAX {
                parcourir(&chemin, &format!("{prefixe}{nom}-"), profondeur + 1, vus, langues, bureaux);
            }
        } else if nom.ends_with(".desktop") {
            let id = format!("{prefixe}{nom}");
            if !vus.contains_key(&id) {
                let a = lire(&chemin, &id, langues, bureaux);
                vus.insert(id, a);
            }
        }
    }
}

fn applications() -> Vec<Appli> {
    let langues = langues();
    let bureaux = bureaux();
    let mut dossiers = vec![xdg("XDG_DATA_HOME", ".local/share")];
    let systeme = env::var("XDG_DATA_DIRS").unwrap_or_default();
    let systeme = if systeme.is_empty() { "/usr/local/share:/usr/share".to_string() } else { systeme };
    dossiers.extend(systeme.split(':').filter(|d| d.starts_with('/')).map(PathBuf::from));
    let mut vus = HashMap::new();
    for d in dossiers {
        parcourir(&d.join("applications"), "", 0, &mut vus, &langues, &bureaux);
    }
    vus.into_values().flatten().collect()
}

/// Clé de tri insensible à la casse et aux accents.
fn cle(s: &str) -> String {
    s.chars()
        .flat_map(char::to_lowercase)
        .map(|c| match c {
            'à' | 'â' | 'ä' | 'á' => 'a',
            'é' | 'è' | 'ê' | 'ë' => 'e',
            'î' | 'ï' | 'í' => 'i',
            'ô' | 'ö' | 'ó' => 'o',
            'ù' | 'û' | 'ü' | 'ú' => 'u',
            'ç' => 'c',
            x => x,
        })
        .collect()
}

fn fichier_usage() -> PathBuf {
    xdg("XDG_STATE_HOME", ".local/state").join("linxos").join("lanceur-usage")
}

fn usage() -> HashMap<String, u32> {
    let mut m = HashMap::new();
    if let Ok(t) = fs::read_to_string(fichier_usage()) {
        for l in t.lines().take(500) {
            if let Some((n, id)) = l.split_once(' ') {
                if let Ok(n) = n.parse::<u32>() {
                    m.insert(id.to_string(), n);
                }
            }
        }
    }
    m
}

fn noter_usage(id: &str) {
    let mut m = usage();
    let n = m.entry(id.to_string()).or_insert(0);
    *n = n.saturating_add(1);
    let mut v: Vec<_> = m.into_iter().collect();
    v.sort_by(|a, b| b.1.cmp(&a.1));
    v.truncate(300);
    let f = fichier_usage();
    if let Some(d) = f.parent() {
        let _ = fs::create_dir_all(d);
    }
    let tmp = f.with_extension("tmp");
    let texte: String = v.iter().map(|(id, n)| format!("{n} {id}\n")).collect();
    if fs::write(&tmp, texte).is_ok() {
        let _ = fs::rename(&tmp, &f);
    }
}

fn epingles() -> Vec<String> {
    let perso = xdg("XDG_CONFIG_HOME", ".config").join("linxos").join("epingles");
    let t = fs::read_to_string(&perso)
        .or_else(|_| fs::read_to_string("/usr/share/linxos/epingles"))
        .unwrap_or_default();
    t.lines().map(str::trim).filter(|l| l.ends_with(".desktop")).map(String::from).collect()
}

/// Liste dans l'ordre affiché : épinglées puis les plus utilisées, fréquentes d'abord, ou alphabétique.
fn liste(vue: &str) -> Vec<Appli> {
    let mut apps = applications();
    apps.sort_by(|a, b| cle(&a.nom).cmp(&cle(&b.nom)).then_with(|| a.id.cmp(&b.id)));
    if vue == "toutes" {
        return apps;
    }
    let u = usage();
    if vue == "intelligents" {
        apps.sort_by(|a, b| {
            u.get(&b.id)
                .unwrap_or(&0)
                .cmp(u.get(&a.id).unwrap_or(&0))
                .then_with(|| cle(&a.nom).cmp(&cle(&b.nom)))
        });
        return apps;
    }
    let ep = epingles();
    let rang = |a: &Appli| ep.iter().position(|e| *e == a.id).unwrap_or(usize::MAX);
    apps.sort_by(|a, b| {
        rang(a).cmp(&rang(b)).then_with(|| {
            u.get(&b.id).unwrap_or(&0).cmp(u.get(&a.id).unwrap_or(&0))
        })
    });
    apps
}

/// Texte sûr pour une ligne rofi (pas de saut de ligne ni de séparateur).
fn propre(s: &str) -> String {
    s.chars().map(|c| if c == '\n' || c == '\r' || c == '\0' || c == '\x1f' { ' ' } else { c }).collect()
}

fn lancer(a: &Appli) -> io::Result<()> {
    let mut cmd = a.exec.clone();
    if a.terminal {
        cmd.splice(0..0, ["xfce4-terminal".to_string(), "-x".to_string()]);
    }
    let dossier = a.dossier.clone().filter(|d| d.is_dir()).unwrap_or_else(maison);
    Command::new(&cmd[0])
        .args(&cmd[1..])
        .current_dir(dossier)
        .stdin(Stdio::null())
        .stdout(Stdio::null())
        .stderr(Stdio::null())
        .process_group(0)
        .spawn()
        .map(|_| ())
}

/* ----------------------------------------------------- recherche instantanée de fichiers */

fn icone_fichier(chemin: &Path, est_dossier: bool) -> &'static str {
    if est_dossier {
        return "folder";
    }
    let ext = chemin
        .extension()
        .and_then(|e| e.to_str())
        .map(|e| e.to_ascii_lowercase());
    match ext.as_deref() {
        Some("pdf") => "application-pdf",
        Some("doc" | "docx" | "odt" | "rtf") => "x-office-document",
        Some("xls" | "xlsx" | "ods" | "csv") => "x-office-spreadsheet",
        Some("ppt" | "pptx" | "odp") => "x-office-presentation",
        Some("png" | "jpg" | "jpeg" | "webp" | "gif" | "svg" | "bmp") => "image-x-generic",
        Some("mp4" | "mkv" | "webm" | "avi" | "mov") => "video-x-generic",
        Some("mp3" | "flac" | "ogg" | "wav" | "opus" | "m4a") => "audio-x-generic",
        Some("zip" | "tar" | "gz" | "xz" | "zst" | "7z" | "rar") => "package-x-generic",
        Some("rs" | "c" | "h" | "py" | "sh" | "js" | "ts" | "html" | "css" | "json" | "toml" | "yml" | "yaml") => {
            "text-x-script"
        }
        _ => "text-x-generic",
    }
}

fn ignorer_dossier(nom: &str) -> bool {
    nom.starts_with('.')
        || matches!(
            nom,
            "node_modules" | "target" | "__pycache__" | "venv" | ".venv" | "dist" | "build"
        )
}

fn collecter_fichiers(
    racine: &Path,
    courant: &Path,
    profondeur: usize,
    filtre: &str,
    out: &mut Vec<(SystemTime, PathBuf, bool)>,
) {
    if out.len() >= FICHIERS_MAX || profondeur > FICHIERS_PROFONDEUR_MAX {
        return;
    }
    let Ok(entrees) = fs::read_dir(courant) else { return };
    for e in entrees.flatten() {
        if out.len() >= FICHIERS_MAX {
            break;
        }
        let nom = e.file_name().to_string_lossy().into_owned();
        if nom.starts_with('.') {
            continue;
        }
        let chemin = e.path();
        let Ok(ty) = e.file_type() else { continue };
        if ty.is_symlink() {
            continue;
        }
        let est_dir = ty.is_dir();
        let rel = chemin
            .strip_prefix(racine)
            .unwrap_or(&chemin)
            .to_string_lossy()
            .into_owned();
        let correspond = filtre.is_empty() || cle(&rel).contains(filtre);
        if correspond {
            let mtime = e
                .metadata()
                .and_then(|m| m.modified())
                .unwrap_or(SystemTime::UNIX_EPOCH);
            out.push((mtime, chemin.clone(), est_dir));
        }
        if est_dir && !ignorer_dossier(&nom) && profondeur < FICHIERS_PROFONDEUR_MAX {
            collecter_fichiers(racine, &chemin, profondeur + 1, filtre, out);
        }
    }
}

fn lister_recents(racine: &Path, limite: usize) -> Vec<PathBuf> {
    let mut trouves = Vec::new();
    collecter_fichiers(racine, racine, 0, "", &mut trouves);
    trouves.retain(|(_, _, est_dir)| !*est_dir);
    trouves.sort_by(|a, b| b.0.cmp(&a.0).then_with(|| a.1.cmp(&b.1)));
    trouves
        .into_iter()
        .take(limite.clamp(1, 50))
        .map(|(_, p, _)| p)
        .collect()
}

fn lister_fichiers(racine: &Path, requete: &str) -> Vec<(PathBuf, bool)> {
    let filtre = cle(requete.trim());
    let mut trouves = Vec::new();
    collecter_fichiers(racine, racine, 0, &filtre, &mut trouves);
    trouves.sort_by(|a, b| b.0.cmp(&a.0).then_with(|| a.1.cmp(&b.1)));
    trouves.into_iter().map(|(_, p, d)| (p, d)).collect()
}

fn ouvrir_fichier(chemin: &Path) -> io::Result<()> {
    if !chemin.exists() {
        return Err(io::Error::new(io::ErrorKind::NotFound, "chemin introuvable"));
    }
    Command::new("xdg-open")
        .arg(chemin)
        .stdin(Stdio::null())
        .stdout(Stdio::null())
        .stderr(Stdio::null())
        .process_group(0)
        .spawn()
        .map(|_| ())
}

/* ----------------------------------------------------- snippets TOML hors ligne */

#[derive(Debug, Clone, PartialEq, Eq)]
struct Snippet {
    id: String,
    titre: String,
    texte: String,
}

fn date_utc_courante() -> (String, String) {
    let secs = SystemTime::now()
        .duration_since(SystemTime::UNIX_EPOCH)
        .map(|d| d.as_secs())
        .unwrap_or(0);
    let jours = (secs / 86_400) as i64;
    let rem = secs % 86_400;
    let h = rem / 3600;
    let m = (rem % 3600) / 60;
    // Algorithme civil de Howard Hinnant (sans dépendance externe)
    let z = jours + 719_468;
    let era = if z >= 0 { z } else { z - 146_096 } / 146_097;
    let doe = (z - era * 146_097) as u64;
    let yoe = (doe - doe / 1460 + doe / 36_524 - doe / 146_096) / 365;
    let y = yoe as i64 + era * 400;
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    let mp = (5 * doy + 2) / 153;
    let d = doy - (153 * mp + 2) / 5 + 1;
    let mo = if mp < 10 { mp + 3 } else { mp - 9 };
    let an = y + if mo <= 2 { 1 } else { 0 };
    (format!("{an:04}-{mo:02}-{d:02}"), format!("{h:02}:{m:02}"))
}

fn expanser_snippet(texte: &str) -> String {
    let (d, h) = date_utc_courante();
    let dh = format!("{d} {h}");
    texte
        .replace("{{datetime}}", &dh)
        .replace("{{date}}", &d)
        .replace("{{heure}}", &h)
}

fn dequoter_toml(v: &str) -> String {
    let v = v.trim();
    if v.len() >= 2 && v.starts_with('"') && v.ends_with('"') {
        let mut out = String::with_capacity(v.len() - 2);
        let mut it = v[1..v.len() - 1].chars();
        while let Some(c) = it.next() {
            if c == '\\' {
                match it.next() {
                    Some('n') => out.push('\n'),
                    Some('t') => out.push('\t'),
                    Some('"') => out.push('"'),
                    Some('\\') => out.push('\\'),
                    Some(x) => {
                        out.push('\\');
                        out.push(x);
                    }
                    None => out.push('\\'),
                }
            } else {
                out.push(c);
            }
        }
        return out;
    }
    if v.len() >= 2 && v.starts_with('\'') && v.ends_with('\'') {
        return v[1..v.len() - 1].to_string();
    }
    v.to_string()
}

fn parser_snippets_toml(contenu: &str) -> Vec<Snippet> {
    let mut res = Vec::new();
    let mut cur: Option<Snippet> = None;
    for ligne in contenu.lines() {
        let l = ligne.trim();
        if l.is_empty() || l.starts_with('#') {
            continue;
        }
        if l == "[[snippet]]" {
            if let Some(s) = cur.take() {
                if !s.id.is_empty() && !s.texte.is_empty() {
                    res.push(s);
                }
            }
            cur = Some(Snippet {
                id: String::new(),
                titre: String::new(),
                texte: String::new(),
            });
            continue;
        }
        if let Some(ref mut s) = cur {
            if let Some((k, v)) = l.split_once('=') {
                let val = dequoter_toml(v);
                match k.trim() {
                    "id" => s.id = val,
                    "titre" | "title" => s.titre = val,
                    "texte" | "text" => s.texte = val,
                    _ => {}
                }
            }
        }
    }
    if let Some(s) = cur {
        if !s.id.is_empty() && !s.texte.is_empty() {
            res.push(s);
        }
    }
    res
}

fn snippets_defaut() -> Vec<Snippet> {
    vec![
        Snippet { id: "date".into(), titre: "Date du jour (AAAA-MM-JJ)".into(), texte: "{{date}}".into() },
        Snippet { id: "horodatage".into(), titre: "Date et heure (AAAA-MM-JJ HH:MM)".into(), texte: "{{datetime}}".into() },
        Snippet { id: "ssh-cle".into(), titre: "Générer une clé SSH Ed25519".into(), texte: "ssh-keygen -t ed25519 -C \"lynx@{{date}}\"".into() },
        Snippet { id: "ports".into(), titre: "Lister les ports locaux ouverts".into(), texte: "ss -lntup".into() },
        Snippet { id: "btrfs-snaps".into(), titre: "Lister les instantanés Btrfs".into(), texte: "sudo /usr/sbin/linxos-instantane lister".into() },
        Snippet { id: "docteur".into(), titre: "Diagnostic complet hors ligne".into(), texte: "linxos-docteur --etat && linxos-docteur --materiel".into() },
        Snippet { id: "systemd-boot".into(), titre: "Analyser le temps de démarrage".into(), texte: "systemd-analyze && systemd-analyze blame | head -20".into() },
        Snippet { id: "sha256".into(), titre: "Vérifier une empreinte SHA-256".into(), texte: "sha256sum -c SHA256SUMS".into() },
    ]
}

fn charger_snippets() -> Vec<Snippet> {
    let mut liste = snippets_defaut();
    let f = xdg("XDG_CONFIG_HOME", ".config").join("linxos").join("snippets.toml");
    if let Ok(contenu) = fs::read_to_string(f) {
        let persos = parser_snippets_toml(&contenu);
        for p in persos {
            if let Some(ex) = liste.iter_mut().find(|s| s.id == p.id) {
                *ex = p;
            } else {
                liste.insert(0, p);
            }
        }
    }
    liste
}

/* ----------------------------------------------------- émojis hors ligne (FR + EN) */

const EMOJIS: &[(&str, &str)] = &[
    ("😀", "sourire content heureux smile happy grin"),
    ("😂", "rire larmes drole lol laugh joy"),
    ("😊", "sourire doux gentil blush warm"),
    ("😉", "clin oeil wink"),
    ("😎", "cool lunettes soleil sunglasses"),
    ("🤔", "reflechir penser question thinking"),
    ("😅", "sueur ouf soulage sweat smile"),
    ("😍", "amour coeur yeux love heart eyes"),
    ("🥳", "fete anniversaire celebration party"),
    ("😴", "dormir sommeil fatigue sleep"),
    ("🤯", "choc incroyable esprit mind blown"),
    ("👍", "pouce haut ok bien valide thumbs up"),
    ("👎", "pouce bas non thumbs down"),
    ("👏", "applaudir bravo clap"),
    ("🙌", "bravo merci victoire hands"),
    ("🙏", "merci priere s il te plait please thanks"),
    ("🤝", "accord poignée main deal handshake"),
    ("💪", "force muscle courage strong"),
    ("👋", "bonjour salut coucou wave hello"),
    ("✌️", "paix victoire peace victory"),
    ("❤️", "coeur rouge amour love red heart"),
    ("🧡", "coeur orange heart"),
    ("💙", "coeur bleu heart"),
    ("💚", "coeur vert heart"),
    ("🔥", "feu flamme top fire hot"),
    ("✨", "etoiles magie propre sparkles shine"),
    ("⭐", "etoile favori star"),
    ("🎉", "confettis fete succes tada party"),
    ("🚀", "fusee rapide lancement rocket fast"),
    ("⚡", "eclair rapide energie lightning fast power"),
    ("💡", "idee ampoule astuce idea bulb tip"),
    ("✅", "valide coche ok succes check done"),
    ("❌", "croix erreur echec non cross error"),
    ("⚠️", "attention alerte avertissement warning"),
    ("ℹ️", "info information aide"),
    ("❓", "question interrogation aide"),
    ("🔒", "cadenas verrou securite prive lock security"),
    ("🔓", "deverrouille ouvert unlock"),
    ("🔑", "cle mot de passe acces key password"),
    ("🛡️", "bouclier pare-feu protection shield firewall"),
    ("🐧", "linux pingouin manchot tux"),
    ("🦊", "renard fox"),
    ("🐱", "chat lynx felin cat"),
    ("💻", "ordinateur portable pc laptop computer"),
    ("🖥️", "ecran bureau ordinateur desktop monitor"),
    ("⌨️", "clavier keyboard"),
    ("🖱️", "souris mouse"),
    ("📱", "telephone mobile smartphone phone"),
    ("🔋", "batterie energie autonomie battery"),
    ("🔌", "prise secteur cable plug"),
    ("📡", "reseau wifi antenne signal network"),
    ("🌐", "web internet globe monde"),
    ("📁", "dossier repertoire fichier folder"),
    ("📄", "document page fichier file"),
    ("📝", "note ecrire editer memo text"),
    ("📌", "epingle fixer pin"),
    ("📎", "piece jointe trombone clip"),
    ("🔍", "recherche loupe trouver search find"),
    ("⚙️", "parametres reglages roue settings gear"),
    ("🛠️", "outils reparation maintenance tools wrench"),
    ("🧪", "test experience laboratoire science"),
    ("🐛", "bug erreur insecte debug"),
    ("📦", "paquet colis archive package box"),
    ("🗑️", "corbeille supprimer poubelle trash delete"),
    ("📅", "calendrier date agenda calendar"),
    ("⏰", "horloge alarme temps reveil clock alarm"),
    ("⏱️", "chronometre vitesse temps timer"),
    ("📊", "graphique statistiques mesures chart stats"),
    ("📈", "hausse progression gain chart up"),
    ("📉", "baisse reduction baisse ram chart down"),
    ("🎵", "musique note audio music"),
    ("🔊", "son volume haut parleur audio volume"),
    ("🔇", "muet silence coupe mute"),
    ("📸", "capture photo camera screenshot"),
    ("🎬", "video film cinema"),
    ("🎮", "jeu manette gaming game"),
    ("☕", "cafe pause coffee"),
    ("🍕", "pizza repas nourriture"),
    ("🌍", "terre monde europe afrique earth"),
    ("☀️", "soleil jour clair sun light"),
    ("🌙", "lune nuit sombre moon dark"),
    ("☁️", "nuage meteo cloud"),
    ("🌧️", "pluie meteo rain"),
    ("❄️", "neige froid hiver snow"),
    ("➡️", "fleche droite arrow right"),
    ("⬅️", "fleche gauche arrow left"),
    ("⬆️", "fleche haut arrow up"),
    ("⬇️", "fleche bas arrow down"),
    ("🔄", "actualiser synchro recharger refresh sync"),
    ("©️", "copyright droits"),
    ("™️", "marque trademark"),
    ("€", "euro monnaie devise"),
    ("£", "livre monnaie pound"),
    ("°", "degre temperature angle degree"),
];

fn filtrer_emojis(requete: &str) -> Vec<(&'static str, &'static str)> {
    let q = cle(requete.trim());
    EMOJIS
        .iter()
        .copied()
        .filter(|(e, mots)| q.is_empty() || cle(mots).contains(&q) || e.contains(requete.trim()))
        .collect()
}

fn main() {
    let args: Vec<String> = env::args().collect();
    match args.get(1).map(String::as_str) {
        Some("--help" | "-h") => {
            println!("linxos-lanceur liste|lancer epingles|toutes [N] | fichiers [REQUÊTE] | ouvrir CHEMIN | snippets [REQUÊTE] | snippet-texte ID | emojis [REQUÊTE]");
            return;
        }
        Some("snippets") => {
            let requete = cle(args.get(2).map(String::as_str).unwrap_or("").trim());
            let sortie = io::stdout();
            let mut s = io::BufWriter::new(sortie.lock());
            for sn in charger_snippets() {
                let cible = format!("{} {} {}", sn.id, sn.titre, sn.texte);
                if !requete.is_empty() && !cle(&cible).contains(&requete) {
                    continue;
                }
                let apercu = propre(&expanser_snippet(&sn.texte));
                let _ = write!(
                    s,
                    "{}  ·  {}\0icon\x1fedit-paste\x1finfo\x1f{}\x1fmeta\x1f{}\n",
                    propre(&sn.titre),
                    apercu,
                    propre(&sn.id),
                    propre(&cible)
                );
            }
            let _ = s.flush();
            return;
        }
        Some("snippet-texte") => {
            let Some(id) = args.get(2) else {
                eprintln!("identifiant attendu");
                exit(2);
            };
            if let Some(sn) = charger_snippets().into_iter().find(|s| &s.id == id) {
                print!("{}", expanser_snippet(&sn.texte));
                return;
            }
            eprintln!("snippet introuvable : {id}");
            exit(1);
        }
        Some("emojis") => {
            let requete = args.get(2).map(String::as_str).unwrap_or("");
            let sortie = io::stdout();
            let mut s = io::BufWriter::new(sortie.lock());
            for (em, mots) in filtrer_emojis(requete) {
                let court = mots.split_whitespace().take(3).collect::<Vec<_>>().join(" · ");
                let _ = write!(s, "{em}  {court}\0info\x1f{em}\x1fmeta\x1f{mots}\n");
            }
            let _ = s.flush();
            return;
        }
        Some("fichiers") => {
            let requete = args.get(2).map(String::as_str).unwrap_or("");
            let base = maison();
            let sortie = io::stdout();
            let mut s = io::BufWriter::new(sortie.lock());
            for (chemin, est_dir) in lister_fichiers(&base, requete) {
                let nom = chemin
                    .file_name()
                    .map(|n| n.to_string_lossy().into_owned())
                    .unwrap_or_default();
                let parent = chemin
                    .parent()
                    .and_then(|p| p.strip_prefix(&base).ok())
                    .map(|p| p.to_string_lossy().into_owned())
                    .unwrap_or_default();
                let affiche = if parent.is_empty() {
                    format!("~/{nom}")
                } else {
                    format!("{nom}  ·  ~/{parent}")
                };
                let abs = chemin.to_string_lossy();
                let rel = chemin.strip_prefix(&base).unwrap_or(&chemin).to_string_lossy();
                let _ = write!(
                    s,
                    "{}\0icon\x1f{}\x1finfo\x1f{}\x1fmeta\x1f{}\n",
                    propre(&affiche),
                    icone_fichier(&chemin, est_dir),
                    propre(&abs),
                    propre(&rel)
                );
            }
            let _ = s.flush();
            return;
        }
        Some("recents") => {
            let limite = args
                .get(2)
                .and_then(|s| s.parse::<usize>().ok())
                .unwrap_or(15);
            let base = maison();
            let sortie = io::stdout();
            let mut s = io::BufWriter::new(sortie.lock());
            for chemin in lister_recents(&base, limite) {
                let nom = chemin
                    .file_name()
                    .map(|n| n.to_string_lossy().into_owned())
                    .unwrap_or_default();
                let parent = chemin
                    .parent()
                    .and_then(|p| p.strip_prefix(&base).ok())
                    .map(|p| p.to_string_lossy().into_owned())
                    .unwrap_or_default();
                let affiche = if parent.is_empty() {
                    format!("~/{nom}")
                } else {
                    format!("{nom}  ·  ~/{parent}")
                };
                let abs = chemin.to_string_lossy();
                let rel = chemin.strip_prefix(&base).unwrap_or(&chemin).to_string_lossy();
                let _ = write!(
                    s,
                    "{}\0icon\x1f{}\x1finfo\x1f{}\x1fmeta\x1f{}\n",
                    propre(&affiche),
                    icone_fichier(&chemin, false),
                    propre(&abs),
                    propre(&rel)
                );
            }
            let _ = s.flush();
            return;
        }
        Some("ouvrir") => {
            let Some(cible) = args.get(2) else {
                eprintln!("chemin attendu");
                exit(2);
            };
            if let Err(e) = ouvrir_fichier(Path::new(cible)) {
                eprintln!("{cible} : {e}");
                exit(1);
            }
            return;
        }
        _ => {}
    }

    let vue = args.get(2).map(String::as_str).unwrap_or("epingles");
    if !matches!(vue, "epingles" | "toutes" | "intelligents") {
        eprintln!("vue inconnue : {vue}");
        exit(2);
    }
    match args.get(1).map(String::as_str) {
        Some("liste") => {
            let sortie = io::stdout();
            let mut s = io::BufWriter::new(sortie.lock());
            for a in liste(vue) {
                let _ = write!(s, "{}\0icon\x1f{}\x1fmeta\x1f{}\n", propre(&a.nom), propre(&a.icone), propre(&a.meta));
            }
            let _ = s.flush();
        }
        Some("lancer") => {
            let Some(n) = args.get(3).and_then(|n| n.parse::<usize>().ok()) else {
                eprintln!("numéro attendu");
                exit(2);
            };
            let apps = liste(vue);
            let Some(a) = apps.get(n) else { exit(1) };
            match lancer(a) {
                Ok(()) => noter_usage(&a.id),
                Err(e) => {
                    eprintln!("{} : {e}", a.nom);
                    exit(1);
                }
            }
        }
        _ => {
            eprintln!("usage : linxos-lanceur liste|lancer epingles|toutes [N] | fichiers [REQUÊTE] | ouvrir CHEMIN");
            exit(2);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn exec_simple() {
        assert_eq!(decouper("firefox %u", "F", "", "").unwrap(), vec!["firefox"]);
    }

    #[test]
    fn exec_guillemets() {
        let v = decouper(r#"sh -c "echo \"a b\" \$HOME" %F"#, "N", "", "").unwrap();
        assert_eq!(v, vec!["sh", "-c", "echo \"a b\" $HOME"]);
    }

    #[test]
    fn exec_codes() {
        let v = decouper("prog --name=%c %i %%x %k", "Nom", "ic", "/a.desktop").unwrap();
        assert_eq!(v, vec!["prog", "--name=Nom", "--icon", "ic", "%x", "/a.desktop"]);
    }

    #[test]
    fn exec_invalide() {
        assert!(decouper("\"non ferme", "", "", "").is_none());
        assert!(decouper("%f", "", "", "").is_none());
        assert!(decouper("", "", "", "").is_none());
    }

    #[test]
    fn tri_accents() {
        assert_eq!(cle("Éditeur"), "editeur");
    }

    #[test]
    fn texte_propre() {
        assert_eq!(propre("a\nb\x1fc"), "a b c");
    }

    #[test]
    fn recherche_fichiers_ignore_caches_et_trouve_accents() {
        let d = env::temp_dir().join(format!("linxos-lanceur-test-{}", std::process::id()));
        let _ = fs::remove_dir_all(&d);
        fs::create_dir_all(d.join("Documents")).unwrap();
        fs::create_dir_all(d.join(".cache")).unwrap();
        fs::create_dir_all(d.join("node_modules")).unwrap();
        fs::write(d.join("Documents/Résumé.docx"), "ok").unwrap();
        fs::write(d.join(".cache/secret.txt"), "non").unwrap();
        fs::write(d.join("node_modules/ignore.js"), "non").unwrap();

        let res = lister_fichiers(&d, "resume");
        assert_eq!(res.len(), 1);
        assert!(res[0].0.ends_with("Résumé.docx"));
        assert_eq!(icone_fichier(&res[0].0, false), "x-office-document");
        assert!(lister_fichiers(&d, "secret").is_empty());
        assert!(lister_fichiers(&d, "ignore").is_empty());

        let _ = fs::remove_dir_all(&d);
    }

    #[test]
    fn snippets_toml_et_expansion() {
        let toml = r#"
# Commentaire
[[snippet]]
id = "sig"
titre = "Signature"
texte = "Cordialement — {{date}}\nLynx"

[[snippet]]
id = "brut"
titre = 'Commande'
texte = 'ls -la'
"#;
        let v = parser_snippets_toml(toml);
        assert_eq!(v.len(), 2);
        assert_eq!(v[0].id, "sig");
        assert!(v[0].texte.contains('\n'));
        let exp = expanser_snippet(&v[0].texte);
        assert!(!exp.contains("{{date}}"));
        assert!(exp.contains("202") || exp.contains("203"));
        assert_eq!(v[1].texte, "ls -la");
    }

    #[test]
    fn emojis_hors_ligne_fr_en() {
        assert!(filtrer_emojis("fusee").iter().any(|(e, _)| *e == "🚀"));
        assert!(filtrer_emojis("rocket").iter().any(|(e, _)| *e == "🚀"));
        assert!(filtrer_emojis("sécurité").iter().any(|(e, _)| *e == "🔒"));
        assert!(filtrer_emojis("inexistant_xyz_999").is_empty());
    }
}
