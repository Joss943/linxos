//! Calculatrice scientifique et convertisseur d'unités/bases hors ligne pour Rofi.
//!
//! Le parseur accepte uniquement des nombres, constantes, fonctions mathématiques
//! pures, opérateurs et conversions d'unités/bases : aucune commande n'est jamais
//! transmise à un shell ou à un interpréteur.
#![forbid(unsafe_code)]

use std::env;
use std::fs::File;
use std::io::{Read, Write};
use std::process::{Command, Stdio};
use std::time::{SystemTime, UNIX_EPOCH};

struct Parseur<'a> {
    octets: &'a [u8],
    pos: usize,
    profondeur: usize,
}

const PROFONDEUR_MAX: usize = 32;

impl<'a> Parseur<'a> {
    fn nouveau(s: &'a str) -> Self {
        Self {
            octets: s.as_bytes(),
            pos: 0,
            profondeur: 0,
        }
    }

    fn espaces(&mut self) {
        while self.pos < self.octets.len() && self.octets[self.pos].is_ascii_whitespace() {
            self.pos += 1;
        }
    }

    fn consommer(&mut self, c: u8) -> bool {
        self.espaces();
        if self.octets.get(self.pos) == Some(&c) {
            self.pos += 1;
            true
        } else {
            false
        }
    }

    fn expression(&mut self) -> Option<f64> {
        let mut v = self.produit()?;
        loop {
            if self.consommer(b'+') {
                v += self.produit()?;
            } else if self.consommer(b'-') {
                v -= self.produit()?;
            } else {
                return Some(v);
            }
        }
    }

    fn produit(&mut self) -> Option<f64> {
        let mut v = self.unary()?;
        loop {
            if self.consommer(b'*') {
                v *= self.unary()?;
            } else if self.consommer(b'/') {
                let d = self.unary()?;
                if d == 0.0 {
                    return None;
                }
                v /= d;
            } else if self.consommer(b'%') {
                let d = self.unary()?;
                if d == 0.0 {
                    return None;
                }
                v %= d;
            } else {
                return Some(v);
            }
        }
    }

    fn unary(&mut self) -> Option<f64> {
        if self.consommer(b'+') {
            self.unary()
        } else if self.consommer(b'-') {
            Some(-self.unary()?)
        } else {
            self.puissance()
        }
    }

    fn puissance(&mut self) -> Option<f64> {
        let base = self.primaire()?;
        if self.consommer(b'^') {
            Some(base.powf(self.unary()?))
        } else {
            Some(base)
        }
    }

    fn primaire(&mut self) -> Option<f64> {
        self.espaces();
        if self.consommer(b'(') {
            if self.profondeur >= PROFONDEUR_MAX {
                return None;
            }
            self.profondeur += 1;
            let v = self.expression()?;
            self.profondeur -= 1;
            if !self.consommer(b')') {
                return None;
            }
            return Some(v);
        }

        // Littéraux hexadécimaux (0x...), binaires (0b...) et octaux (0o...).
        if self.octets.get(self.pos) == Some(&b'0') {
            if let Some(&prefixe) = self.octets.get(self.pos + 1) {
                let base = match prefixe {
                    b'x' | b'X' => Some(16),
                    b'b' | b'B' => Some(2),
                    b'o' | b'O' => Some(8),
                    _ => None,
                };
                if let Some(radix) = base {
                    self.pos += 2;
                    let debut = self.pos;
                    while self.pos < self.octets.len()
                        && (self.octets[self.pos].is_ascii_hexdigit() || self.octets[self.pos] == b'_')
                    {
                        self.pos += 1;
                    }
                    if self.pos == debut {
                        return None;
                    }
                    let brut = std::str::from_utf8(&self.octets[debut..self.pos])
                        .ok()?
                        .replace('_', "");
                    let n = u64::from_str_radix(&brut, radix).ok()?;
                    return Some(n as f64);
                }
            }
        }

        let debut = self.pos;
        while self.pos < self.octets.len()
            && (self.octets[self.pos].is_ascii_digit()
                || matches!(self.octets[self.pos], b'.' | b','))
        {
            self.pos += 1;
        }
        if self.pos > debut {
            let s = std::str::from_utf8(&self.octets[debut..self.pos])
                .ok()?
                .replace(',', ".");
            // Refuser deux séparateurs décimaux au lieu d'interpréter une valeur ambiguë.
            if s.matches('.').count() > 1 {
                return None;
            }
            return s.parse().ok();
        }

        while self.pos < self.octets.len()
            && (self.octets[self.pos].is_ascii_alphanumeric() || self.octets[self.pos] == b'_')
        {
            self.pos += 1;
        }
        if self.pos == debut {
            return None;
        }
        let mot = std::str::from_utf8(&self.octets[debut..self.pos])
            .ok()?
            .to_ascii_lowercase();

        if self.consommer(b'(') {
            if self.profondeur >= PROFONDEUR_MAX {
                return None;
            }
            self.profondeur += 1;
            let arg = self.expression()?;
            self.profondeur -= 1;
            if !self.consommer(b')') {
                return None;
            }
            let r = match mot.as_str() {
                "sqrt" => arg.sqrt(),
                "abs" => arg.abs(),
                "sin" => arg.sin(),
                "cos" => arg.cos(),
                "tan" => arg.tan(),
                "ln" => arg.ln(),
                "log" | "log10" => arg.log10(),
                "log2" => arg.log2(),
                "exp" => arg.exp(),
                "round" => arg.round(),
                "floor" => arg.floor(),
                "ceil" => arg.ceil(),
                _ => return None,
            };
            return r.is_finite().then_some(r);
        }

        match mot.as_str() {
            "pi" => Some(std::f64::consts::PI),
            "tau" => Some(std::f64::consts::TAU),
            "e" => Some(std::f64::consts::E),
            _ => None,
        }
    }
}

fn calculer(s: &str) -> Option<f64> {
    let s = s.trim();
    if s.is_empty() || s.len() > 256 {
        return None;
    }
    let normalise = s
        .replace('π', "pi")
        .replace('×', "*")
        .replace('÷', "/")
        .replace('−', "-");
    let s = normalise.as_str();
    if !s.is_ascii() {
        return None;
    }
    let mut p = Parseur::nouveau(s);
    let v = p.expression()?;
    p.espaces();
    (p.pos == p.octets.len() && v.is_finite()).then_some(if v == 0.0 { 0.0 } else { v })
}

#[derive(Clone, Copy, PartialEq, Eq)]
enum Famille {
    Longueur,
    Masse,
    Donnees,
    Temps,
    Vitesse,
}

fn unite_lineaire(u: &str) -> Option<(Famille, f64, &'static str)> {
    match u {
        // Longueur (base : mètre)
        "mm" => Some((Famille::Longueur, 0.001, "mm")),
        "cm" => Some((Famille::Longueur, 0.01, "cm")),
        "dm" => Some((Famille::Longueur, 0.1, "dm")),
        "m" => Some((Famille::Longueur, 1.0, "m")),
        "km" => Some((Famille::Longueur, 1000.0, "km")),
        "in" | "po" => Some((Famille::Longueur, 0.0254, "in")),
        "ft" => Some((Famille::Longueur, 0.3048, "ft")),
        "yd" => Some((Famille::Longueur, 0.9144, "yd")),
        "mi" => Some((Famille::Longueur, 1609.344, "mi")),
        // Masse (base : gramme)
        "mg" => Some((Famille::Masse, 0.001, "mg")),
        "g" => Some((Famille::Masse, 1.0, "g")),
        "kg" => Some((Famille::Masse, 1000.0, "kg")),
        "t" => Some((Famille::Masse, 1_000_000.0, "t")),
        "oz" => Some((Famille::Masse, 28.349_523_125, "oz")),
        "lb" | "lbs" => Some((Famille::Masse, 453.592_37, "lb")),
        // Données (base : octet)
        "b" | "o" => Some((Famille::Donnees, 1.0, "o")),
        "kb" | "ko" => Some((Famille::Donnees, 1e3, "Ko")),
        "mb" | "mo" => Some((Famille::Donnees, 1e6, "Mo")),
        "gb" | "go" => Some((Famille::Donnees, 1e9, "Go")),
        "tb" | "to" => Some((Famille::Donnees, 1e12, "To")),
        "kib" | "kio" => Some((Famille::Donnees, 1024.0, "Kio")),
        "mib" | "mio" => Some((Famille::Donnees, 1048576.0, "Mio")),
        "gib" | "gio" => Some((Famille::Donnees, 1_073_741_824.0, "Gio")),
        "tib" | "tio" => Some((Famille::Donnees, 1_099_511_627_776.0, "Tio")),
        // Temps (base : seconde)
        "ms" => Some((Famille::Temps, 0.001, "ms")),
        "s" | "sec" => Some((Famille::Temps, 1.0, "s")),
        "min" => Some((Famille::Temps, 60.0, "min")),
        "h" => Some((Famille::Temps, 3600.0, "h")),
        "d" | "j" => Some((Famille::Temps, 86400.0, "j")),
        // Vitesse (base : m/s)
        "m/s" | "ms-1" => Some((Famille::Vitesse, 1.0, "m/s")),
        "km/h" | "kmh" => Some((Famille::Vitesse, 1.0 / 3.6, "km/h")),
        "mph" => Some((Famille::Vitesse, 0.44704, "mph")),
        "kt" | "kn" => Some((Famille::Vitesse, 1852.0 / 3600.0, "kn")),
        _ => None,
    }
}

fn convertir_temperature(v: f64, de: &str, vers: &str) -> Option<(f64, &'static str)> {
    let c = match de {
        "c" | "°c" => v,
        "f" | "°f" => (v - 32.0) * 5.0 / 9.0,
        "k" => v - 273.15,
        _ => return None,
    };
    let (res, nom) = match vers {
        "c" | "°c" => (c, "°C"),
        "f" | "°f" => (c * 9.0 / 5.0 + 32.0, "°F"),
        "k" => (c + 273.15, "K"),
        _ => return None,
    };
    res.is_finite().then_some((res, nom))
}

fn convertir_unite(v: f64, de: &str, vers: &str) -> Option<(f64, &'static str)> {
    let d = de.to_ascii_lowercase();
    let t = vers.to_ascii_lowercase();
    if let Some(r) = convertir_temperature(v, &d, &t) {
        return Some(r);
    }
    let (fd, cd, _) = unite_lineaire(&d)?;
    let (ft, ct, nom) = unite_lineaire(&t)?;
    if fd != ft {
        return None;
    }
    let res = v * cd / ct;
    res.is_finite().then_some((res, nom))
}

fn formater_nombre(v: f64, arrondi_conv: bool) -> String {
    if v == 0.0 {
        return "0".to_string();
    }
    if (v - v.round()).abs() < 1e-11 && v.abs() < 1e15 {
        return format!("{}", v.round() as i64);
    }
    if arrondi_conv {
        let s = format!("{v:.4}");
        let s = s.trim_end_matches('0').trim_end_matches('.');
        if s == "-0" {
            return "0".to_string();
        }
        return s.to_string();
    }
    v.to_string()
}

fn couper_conversion(s: &str) -> Option<(&str, &str)> {
    let mots: Vec<(usize, usize, &str)> = s
        .split_whitespace()
        .map(|m| {
            let start = m.as_ptr() as usize - s.as_ptr() as usize;
            (start, start + m.len(), m)
        })
        .collect();
    if mots.len() < 3 {
        return None;
    }
    let sep = mots[mots.len() - 2];
    if matches!(
        sep.2.to_ascii_lowercase().as_str(),
        "in" | "en" | "to" | "->" | "vers"
    ) {
        let gauche = s[..sep.0].trim();
        let cible = mots[mots.len() - 1].2;
        if !gauche.is_empty() {
            return Some((gauche, cible));
        }
    }
    None
}

fn civil_depuis_jours(jours: i64) -> (i64, u32, u32) {
    let z = jours + 719_468;
    let era = if z >= 0 { z } else { z - 146_096 } / 146_097;
    let doe = (z - era * 146_097) as u64;
    let yoe = (doe - doe / 1460 + doe / 36_524 - doe / 146_096) / 365;
    let y = yoe as i64 + era * 400;
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    let mp = (5 * doy + 2) / 153;
    let d = (doy - (153 * mp + 2) / 5 + 1) as u32;
    let mo = (if mp < 10 { mp + 3 } else { mp - 9 }) as u32;
    let an = y + if mo <= 2 { 1 } else { 0 };
    (an, mo, d)
}

fn octets_aleatoires(buf: &mut [u8]) -> Option<()> {
    let mut f = File::open("/dev/urandom").ok()?;
    f.read_exact(buf).ok()
}

fn generer_uuid_v4() -> Option<String> {
    let mut b = [0u8; 16];
    octets_aleatoires(&mut b)?;
    b[6] = (b[6] & 0x0f) | 0x40;
    b[8] = (b[8] & 0x3f) | 0x80;
    Some(format!(
        "{:02x}{:02x}{:02x}{:02x}-{:02x}{:02x}-{:02x}{:02x}-{:02x}{:02x}-{:02x}{:02x}{:02x}{:02x}{:02x}{:02x}",
        b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7],
        b[8], b[9], b[10], b[11], b[12], b[13], b[14], b[15]
    ))
}

fn generer_mot_de_passe(longueur: usize) -> Option<String> {
    const ALPHABET: &[u8] =
        b"ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz23456789!@#$%&*+-_?";
    let n = longueur.clamp(8, 64);
    let mut res = String::with_capacity(n);
    let mut octets = [0u8; 128];
    while res.len() < n {
        octets_aleatoires(&mut octets)?;
        let limite = (256 / ALPHABET.len()) * ALPHABET.len();
        for &b in &octets {
            if (b as usize) < limite {
                res.push(ALPHABET[(b as usize) % ALPHABET.len()] as char);
                if res.len() == n {
                    break;
                }
            }
        }
    }
    Some(res)
}

fn evaluer_couleur(gauche: &str, cible: &str) -> Option<String> {
    let g = gauche.trim();
    let c = cible.to_ascii_lowercase();
    let (r, v, b) = if let Some(hex) = g.strip_prefix('#') {
        if hex.len() == 6 && hex.bytes().all(|x| x.is_ascii_hexdigit()) {
            (
                u8::from_str_radix(&hex[0..2], 16).ok()?,
                u8::from_str_radix(&hex[2..4], 16).ok()?,
                u8::from_str_radix(&hex[4..6], 16).ok()?,
            )
        } else if hex.len() == 3 && hex.bytes().all(|x| x.is_ascii_hexdigit()) {
            let d = |i: usize| u8::from_str_radix(&hex[i..=i], 16).ok().map(|x| x * 17);
            (d(0)?, d(1)?, d(2)?)
        } else {
            return None;
        }
    } else if let Some(corps) = g
        .strip_prefix("rgb(")
        .or_else(|| g.strip_prefix("RGB("))
        .and_then(|s| s.strip_suffix(')'))
    {
        let p: Vec<u8> = corps
            .split(',')
            .map(|x| x.trim().parse::<u8>().ok())
            .collect::<Option<Vec<_>>>()?;
        if p.len() != 3 {
            return None;
        }
        (p[0], p[1], p[2])
    } else {
        return None;
    };

    match c.as_str() {
        "rgb" => Some(format!("rgb({r}, {v}, {b})")),
        "hex" => Some(format!("#{r:02x}{v:02x}{b:02x}")),
        "hsl" => {
            let rf = r as f64 / 255.0;
            let vf = v as f64 / 255.0;
            let bf = b as f64 / 255.0;
            let max = rf.max(vf).max(bf);
            let min = rf.min(vf).min(bf);
            let l = (max + min) / 2.0;
            let d = max - min;
            let (h, s) = if d == 0.0 {
                (0.0, 0.0)
            } else {
                let s = d / (1.0 - (2.0 * l - 1.0).abs());
                let mut h = if (max - rf).abs() < 1e-12 {
                    ((vf - bf) / d) % 6.0
                } else if (max - vf).abs() < 1e-12 {
                    (bf - rf) / d + 2.0
                } else {
                    (rf - vf) / d + 4.0
                };
                h *= 60.0;
                if h < 0.0 {
                    h += 360.0;
                }
                (h, s)
            };
            Some(format!(
                "hsl({}, {}%, {}%)",
                h.round() as i32,
                (s * 100.0).round() as i32,
                (l * 100.0).round() as i32
            ))
        }
        _ => None,
    }
}

fn evaluer_horloge_monde(s: &str) -> Option<String> {
    let min = s.trim().to_ascii_lowercase();
    let ville = min
        .strip_prefix("heure ")
        .or_else(|| min.strip_prefix("time "))
        .map(str::trim)?;
    if ville.is_empty() {
        return None;
    }
    // Décalages standard (hors ligne, sans base TZ externe).
    let (nom, decal_min): (&str, i64) = match ville {
        "utc" | "gmt" => ("UTC", 0),
        "londres" | "london" | "lisbonne" | "lisbon" => ("Londres", 0),
        "paris" | "berlin" | "madrid" | "rome" | "zurich" | "bruxelles" | "amsterdam" => {
            ("Paris / CET", 60)
        }
        "caire" | "le caire" | "cairo" | "athenes" | "athènes" => ("Le Caire", 120),
        "moscou" | "moscow" | "istanbul" => ("Moscou", 180),
        "dubai" | "dubaï" => ("Dubaï", 240),
        "mumbai" | "delhi" | "inde" | "india" => ("Mumbai", 330),
        "bangkok" | "hanoi" => ("Bangkok", 420),
        "pekin" | "pékin" | "beijing" | "shanghai" | "singapour" | "singapore" | "hong kong" => {
            ("Singapour / Pékin", 480)
        }
        "tokyo" | "seoul" | "séoul" | "japon" | "japan" => ("Tokyo / Séoul", 540),
        "sydney" | "melbourne" => ("Sydney", 660),
        "new york" | "nyc" | "montreal" | "montréal" | "toronto" => ("New York / Montréal", -300),
        "chicago" | "mexico" => ("Chicago", -360),
        "los angeles" | "san francisco" | "la" | "sf" => ("Los Angeles / SF", -480),
        "sao paulo" | "são paulo" | "rio" => ("São Paulo", -180),
        _ => return None,
    };
    let secs = SystemTime::now().duration_since(UNIX_EPOCH).ok()?.as_secs() as i64;
    let total_min = (secs / 60) + decal_min;
    let m_jour = total_min.rem_euclid(1440);
    let hh = m_jour / 60;
    let mm = m_jour % 60;
    let signe = if decal_min >= 0 { "+" } else { "-" };
    let ah = decal_min.abs() / 60;
    let am = decal_min.abs() % 60;
    let utc_lbl = if am == 0 {
        format!("UTC{signe}{ah}")
    } else {
        format!("UTC{signe}{ah}:{am:02}")
    };
    Some(format!("{nom} ({utc_lbl}) : {hh:02}:{mm:02}"))
}

fn evaluer_date_et_outils(s: &str) -> Option<String> {
    let min = s.trim().to_ascii_lowercase();
    if min == "uuid" {
        return generer_uuid_v4();
    }
    if min == "mdp" || min == "password" || min == "pass" {
        return generer_mot_de_passe(20);
    }
    if let Some(reste) = min
        .strip_prefix("mdp ")
        .or_else(|| min.strip_prefix("password "))
        .or_else(|| min.strip_prefix("pass "))
    {
        if let Ok(n) = reste.trim().parse::<usize>() {
            return generer_mot_de_passe(n);
        }
    }
    if min == "semaine" || min == "week" {
        let secs = SystemTime::now().duration_since(UNIX_EPOCH).ok()?.as_secs() as i64;
        let jours = secs / 86_400;
        let (an, mo, j) = civil_depuis_jours(jours);
        // Numéro de semaine approximatif ISO (jeudi de référence)
        let dow = (jours + 3).rem_euclid(7); // 0=lundi..6=dimanche
        let jeudi = jours + (3 - dow);
        let (an_iso, _, _) = civil_depuis_jours(jeudi);
        // 1er janvier de an_iso en jours depuis epoch
        let mut j_jan1 = jeudi - 366;
        while civil_depuis_jours(j_jan1) != (an_iso, 1, 1) {
            j_jan1 += 1;
        }
        let sem = (jeudi - j_jan1) / 7 + 1;
        return Some(format!("Semaine {sem:02} ({an:04}-{mo:02}-{j:02})"));
    }
    // Décalage de jours : « +30 jours », « -7 days », « dans 14 jours »
    let decal_txt = min
        .strip_prefix("dans ")
        .or_else(|| min.strip_prefix("in "))
        .unwrap_or(min.as_str());
    for suffixe in [" jours", " jour", " days", " day", " j", " d"] {
        if let Some(num) = decal_txt.strip_suffix(suffixe) {
            let num = num.trim();
            if (min.starts_with("dans ")
                || min.starts_with("in ")
                || num.starts_with('+')
                || num.starts_with('-'))
                && !num.is_empty()
            {
                if let Ok(delta) = num.parse::<i64>() {
                    if delta.abs() <= 36_500 {
                        let secs = SystemTime::now().duration_since(UNIX_EPOCH).ok()?.as_secs() as i64;
                        let (an, mo, j) = civil_depuis_jours((secs / 86_400) + delta);
                        return Some(format!("{an:04}-{mo:02}-{j:02}"));
                    }
                }
            }
        }
    }
    None
}

fn evaluer_pourcentage(s: &str) -> Option<String> {
    let min = s.trim().to_ascii_lowercase();
    // « 15% de 240 » ou « 20 % of 85 »
    for sep in ["% de ", "% of ", "% du ", "% des "] {
        if let Some((g, d)) = min.split_once(sep) {
            let p = calculer(g.trim())?;
            let base = calculer(d.trim())?;
            let res = base * (p / 100.0);
            if res.is_finite() {
                return Some(formater_nombre(res, true));
            }
        }
    }
    // « 120 + 20% » ou « 200 - 15% »
    if let Some(sans_pct) = min.strip_suffix('%') {
        let sans_pct = sans_pct.trim();
        for (op, signe) in [('+', 1.0_f64), ('-', -1.0_f64)] {
            if let Some(idx) = sans_pct.rfind(op) {
                if idx > 0 {
                    let base_s = sans_pct[..idx].trim();
                    let pct_s = sans_pct[idx + 1..].trim();
                    if let (Some(base), Some(pct)) = (calculer(base_s), calculer(pct_s)) {
                        let res = base * (1.0 + signe * pct / 100.0);
                        if res.is_finite() {
                            return Some(formater_nombre(res, true));
                        }
                    }
                }
            }
        }
    }
    None
}

fn evaluer(brut: &str) -> Option<String> {
    let s = brut.trim().strip_prefix('=').unwrap_or(brut).trim();
    if s.is_empty() || s.len() > 256 {
        return None;
    }
    if let Some(r) = evaluer_horloge_monde(s) {
        return Some(r);
    }
    if let Some(r) = evaluer_date_et_outils(s) {
        return Some(r);
    }
    if let Some(r) = evaluer_pourcentage(s) {
        return Some(r);
    }
    if let Some((gauche, cible)) = couper_conversion(s) {
        if let Some(col) = evaluer_couleur(gauche, cible) {
            return Some(col);
        }
        let cible_min = cible.to_ascii_lowercase();
        if matches!(cible_min.as_str(), "hex" | "bin" | "oct" | "dec") {
            let v = calculer(gauche)?;
            if (v - v.round()).abs() > 1e-9 || v.abs() > 4_503_599_627_370_495.0 {
                return None;
            }
            let n = v.round() as i64;
            let signe = if n < 0 { "-" } else { "" };
            let abs = n.unsigned_abs();
            return Some(match cible_min.as_str() {
                "hex" => format!("{signe}0x{abs:x}"),
                "bin" => format!("{signe}0b{abs:b}"),
                "oct" => format!("{signe}0o{abs:o}"),
                _ => format!("{n}"),
            });
        }
        // Conversion d'unités : dernier mot de `gauche` = unité source.
        if let Some(idx) = gauche.rfind(char::is_whitespace) {
            let expr = gauche[..idx].trim();
            let src = gauche[idx..].trim();
            if let Some(v) = calculer(expr) {
                if let Some((res, nom)) = convertir_unite(v, src, cible) {
                    return Some(format!("{} {nom}", formater_nombre(res, true)));
                }
            }
        }
        // Forme collée : « 10km in mi », « 25°c in f ».
        let fin_num = gauche
            .find(|c: char| !matches!(c, '0'..='9' | '.' | ',' | '-' | '+' | ' '))
            .unwrap_or(gauche.len());
        if fin_num > 0 && fin_num < gauche.len() {
            let expr = gauche[..fin_num].trim();
            let src = gauche[fin_num..].trim();
            if let Some(v) = calculer(expr) {
                if let Some((res, nom)) = convertir_unite(v, src, cible) {
                    return Some(format!("{} {nom}", formater_nombre(res, true)));
                }
            }
        }
        return None;
    }

    let v = calculer(s)?;
    Some(formater_nombre(v, false))
}

fn copier(s: &str) -> Result<(), String> {
    let mut enfant = Command::new("xclip")
        .args(["-selection", "clipboard"])
        .stdin(Stdio::piped())
        .stdout(Stdio::null())
        .stderr(Stdio::null())
        .spawn()
        .map_err(|e| format!("xclip indisponible : {e}"))?;
    if let Some(mut entree) = enfant.stdin.take() {
        entree.write_all(s.as_bytes()).map_err(|e| e.to_string())?;
    }
    if !enfant.wait().map_err(|e| e.to_string())?.success() {
        return Err("xclip".into());
    }
    Ok(())
}

fn anglais() -> bool {
    ["LC_ALL", "LC_MESSAGES", "LANG"]
        .iter()
        .filter_map(|k| env::var(k).ok())
        .find(|v| !v.is_empty())
        .map(|v| !v.starts_with("fr"))
        .unwrap_or(false)
}

fn main() {
    let args: Vec<String> = env::args().collect();
    let mode = args.get(1).map(String::as_str);
    if mode == Some("--help") {
        println!(
            "linxos-calcul-mode --eval | --copy <expr>  (+ - * / % ^, sqrt/sin/cos/ln/log, 0x/0b, unités & bases)"
        );
        return;
    }
    if !matches!(mode, Some("--eval" | "--copy")) || args.len() != 3 {
        std::process::exit(2);
    }
    let Some(output) = evaluer(&args[2]) else {
        if mode == Some("--copy") {
            let msg = if anglais() {
                "No result"
            } else {
                "Aucun résultat"
            };
            let _ = Command::new("notify-send").args(["Lynx", msg]).status();
        }
        std::process::exit(1);
    };
    if mode == Some("--eval") {
        println!("{output}");
    } else {
        if let Err(e) = copier(&output) {
            eprintln!("{e}");
            std::process::exit(1);
        }
        let title = if anglais() {
            "Result copied"
        } else {
            "Résultat copié"
        };
        let _ = Command::new("notify-send")
            .args(["--", title, &output])
            .status();
    }
}

#[cfg(test)]
mod tests {
    use super::{calculer, evaluer};

    fn proche(expr: &str, attendu: f64) {
        let obtenu = calculer(expr).expect(expr);
        assert!(
            (obtenu - attendu).abs() < 1e-10,
            "{expr} = {obtenu}, attendu {attendu}"
        );
    }

    #[test]
    fn priorites_parentheses_et_signe() {
        proche("2*(3+4)", 14.0);
        proche("-2^2", -4.0);
        proche("2^-2", 0.25);
        proche("(8-3)*2", 10.0);
    }

    #[test]
    fn operateurs_et_constantes() {
        proche("10%4", 2.0);
        proche("2^3^2", 512.0);
        proche("pi*2", std::f64::consts::PI * 2.0);
        proche("e", std::f64::consts::E);
        proche("2,5 + 1", 3.5);
        proche("π × 2 ÷ 4", std::f64::consts::PI / 2.0);
        proche("10 − 3", 7.0);
        assert_eq!(evaluer("π × 2 ÷ π").as_deref(), Some("2"));
        assert!(calculer(&"π".repeat(129)).is_none());
    }

    #[test]
    fn fonctions_scientifiques_et_bases() {
        assert_eq!(evaluer("sqrt(144)").as_deref(), Some("12"));
        assert_eq!(evaluer("abs(-42)").as_deref(), Some("42"));
        assert_eq!(evaluer("log10(1000)").as_deref(), Some("3"));
        assert_eq!(evaluer("log2(256)").as_deref(), Some("8"));
        assert_eq!(evaluer("=2*(3+4)").as_deref(), Some("14"));
        assert_eq!(evaluer("0xff + 1").as_deref(), Some("256"));
        assert_eq!(evaluer("0b1010").as_deref(), Some("10"));
        assert_eq!(evaluer("255 in hex").as_deref(), Some("0xff"));
        assert_eq!(evaluer("10 en bin").as_deref(), Some("0b1010"));
        assert_eq!(evaluer("0xff to dec").as_deref(), Some("255"));
    }

    #[test]
    fn conversions_unites_hors_ligne() {
        assert_eq!(evaluer("25 c in f").as_deref(), Some("77 °F"));
        assert_eq!(evaluer("32 f en c").as_deref(), Some("0 °C"));
        assert_eq!(evaluer("1024 mib in gib").as_deref(), Some("1 Gio"));
        assert_eq!(evaluer("2 h en min").as_deref(), Some("120 min"));
        assert_eq!(evaluer("100cm to m").as_deref(), Some("1 m"));
        assert_eq!(evaluer("36 km/h in m/s").as_deref(), Some("10 m/s"));
        assert!(evaluer("10 km in kg").is_none());
    }

    #[test]
    fn fonctions_intelligentes_hors_ligne() {
        // Pourcentages naturels
        assert_eq!(evaluer("15% de 240").as_deref(), Some("36"));
        assert_eq!(evaluer("20% of 85").as_deref(), Some("17"));
        assert_eq!(evaluer("120 + 20%").as_deref(), Some("144"));
        assert_eq!(evaluer("200 - 15%").as_deref(), Some("170"));
        // Conversions de couleurs
        assert_eq!(evaluer("#38a3f0 in rgb").as_deref(), Some("rgb(56, 163, 240)"));
        assert_eq!(evaluer("rgb(56, 163, 240) in hex").as_deref(), Some("#38a3f0"));
        assert_eq!(evaluer("#ff0000 in hsl").as_deref(), Some("hsl(0, 100%, 50%)"));
        // Horloge mondiale hors ligne
        let tk = evaluer("heure tokyo").expect("heure tokyo");
        assert!(tk.starts_with("Tokyo / Séoul (UTC+9) : "));
        let utc = evaluer("time utc").expect("time utc");
        assert!(utc.starts_with("UTC (UTC+0) : "));
        // Mot de passe fort & UUID v4
        let mdp = evaluer("mdp 24").expect("mdp");
        assert_eq!(mdp.len(), 24);
        let u = evaluer("uuid").expect("uuid");
        assert_eq!(u.len(), 36);
        assert_eq!(&u[14..15], "4");
        // Dates & semaines
        let d = evaluer("+30 jours").expect("+30 jours");
        assert_eq!(d.len(), 10);
        let sem = evaluer("semaine").expect("semaine");
        assert!(sem.starts_with("Semaine "));
    }

    #[test]
    fn rejette_division_et_syntaxe_invalides() {
        for expr in [
            "1/0",
            "3%0",
            "1+",
            "(1+2",
            "1/0*0",
            "1;system",
            "NaN",
            "1.2.3",
            "sqrt(-1)",
            "ln(0)",
            "0x",
        ] {
            assert!(evaluer(expr).is_none(), "accepté : {expr}");
        }
    }
}
