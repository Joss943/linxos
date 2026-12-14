//! Calculatrice hors ligne pour la saisie libre de Rofi.
//!
//! Le parseur accepte uniquement des nombres, opérateurs et parenthèses : aucune
//! commande ni expression n'est transmise à un shell ou à un interpréteur.
#![forbid(unsafe_code)]

use std::env;
use std::io::Write;
use std::process::{Command, Stdio};

struct Parseur<'a> {
    octets: &'a [u8],
    pos: usize,
}

impl<'a> Parseur<'a> {
    fn nouveau(s: &'a str) -> Self {
        Self {
            octets: s.as_bytes(),
            pos: 0,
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
            let v = self.expression()?;
            if !self.consommer(b')') {
                return None;
            }
            return Some(v);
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

        while self.pos < self.octets.len() && self.octets[self.pos].is_ascii_alphabetic() {
            self.pos += 1;
        }
        match std::str::from_utf8(&self.octets[debut..self.pos])
            .ok()?
            .to_ascii_lowercase()
            .as_str()
        {
            "pi" => Some(std::f64::consts::PI),
            "e" => Some(std::f64::consts::E),
            _ => None,
        }
    }
}

fn calculer(s: &str) -> Option<f64> {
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

fn resultat(v: f64) -> String {
    if v == 0.0 {
        "0".to_string()
    } else {
        v.to_string()
    }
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
        println!("linxos-calcul-mode --eval | --copy <expression>  (+ - * / % ^, pi, e)");
        return;
    }
    if !matches!(mode, Some("--eval" | "--copy")) || args.len() != 3 {
        std::process::exit(2);
    }
    let Some(value) = calculer(&args[2]) else {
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
    let output = resultat(value);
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
    use super::calculer;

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
        assert!(calculer(&"π".repeat(129)).is_none());
    }

    #[test]
    fn rejette_division_et_syntaxe_invalides() {
        for expr in [
            "1/0", "3%0", "1+", "(1+2", "1/0*0", "1;system", "NaN", "1.2.3",
        ] {
            assert!(calculer(expr).is_none(), "accepté : {expr}");
        }
    }
}
