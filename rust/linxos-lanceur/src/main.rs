//! linxos-lanceur : liste les applications installées pour le menu Démarrer
//! (rofi en mode dmenu) et lance celle qui est choisie.
//!
//!   linxos-lanceur liste epingles|toutes    une ligne par application (format rofi)
//!   linxos-lanceur lancer epingles|toutes N lance la N-ième application de la liste
//!
//! Sécurité : aucun code non sûr, aucun shell. La ligne Exec des fichiers
//! .desktop est découpée selon la spécification freedesktop puis passée
//! directement à execve. Les fichiers trop gros sont ignorés.
//! Bibliothèque standard uniquement ; ne tourne que le temps d'un clic.
#![forbid(unsafe_code)]

use std::collections::HashMap;
use std::env;
use std::fs;
use std::io::{self, Write};
use std::os::unix::process::CommandExt;
use std::path::{Path, PathBuf};
use std::process::{exit, Command, Stdio};

const TAILLE_MAX: u64 = 256 * 1024;
const PROFONDEUR_MAX: usize = 3;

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

/// Liste dans l'ordre affiché : épinglées puis les plus utilisées, ou alphabétique.
fn liste(vue: &str) -> Vec<Appli> {
    let mut apps = applications();
    apps.sort_by(|a, b| cle(&a.nom).cmp(&cle(&b.nom)).then_with(|| a.id.cmp(&b.id)));
    if vue != "epingles" {
        return apps;
    }
    let ep = epingles();
    let u = usage();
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

fn main() {
    let args: Vec<String> = env::args().collect();
    let vue = args.get(2).map(String::as_str).unwrap_or("epingles");
    if vue != "epingles" && vue != "toutes" {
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
            eprintln!("usage : linxos-lanceur liste|lancer epingles|toutes [N]");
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
}
