//! Calculatrice hors ligne en mode script Rofi.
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
        Self { octets: s.as_bytes(), pos: 0 }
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
                if d == 0.0 { return None; }
                v /= d;
            } else if self.consommer(b'%') {
                let d = self.unary()?;
                if d == 0.0 { return None; }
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
            if !self.consommer(b')') { return None; }
            return Some(v);
        }

        let debut = self.pos;
        while self.pos < self.octets.len()
            && (self.octets[self.pos].is_ascii_digit() || matches!(self.octets[self.pos], b'.' | b','))
        {
            self.pos += 1;
        }
        if self.pos > debut {
            let s = std::str::from_utf8(&self.octets[debut..self.pos]).ok()?.replace(',', ".");
            // Refuser deux séparateurs décimaux au lieu d'interpréter une valeur ambiguë.
            if s.matches('.').count() > 1 { return None; }
            return s.parse().ok();
        }

        while self.pos < self.octets.len() && self.octets[self.pos].is_ascii_alphabetic() {
            self.pos += 1;
        }
        match std::str::from_utf8(&self.octets[debut..self.pos]).ok()?.to_ascii_lowercase().as_str() {
            "pi" => Some(std::f64::consts::PI),
            "e" => Some(std::f64::consts::E),
            _ => None,
        }
    }
}

fn calculer(s: &str) -> Option<f64> {
    if s.is_empty() || s.len() > 256 || !s.is_ascii() { return None; }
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
    Ok(())
}

fn resultat(v: f64) -> String {
    if v == 0.0 { "0".to_string() } else { v.to_string() }
}

fn ligne_sure(s: &str) -> String {
    s.chars().map(|c| if c.is_control() || c == '\u{1f}' { ' ' } else { c }).collect()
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
    if args.get(1).map(String::as_str) == Some("--eval") {
        let Some(expr) = args.get(2) else { eprintln!("expression attendue"); std::process::exit(2); };
        match calculer(expr) {
            Some(v) => println!("{}", resultat(v)),
            None => std::process::exit(1),
        }
        return;
    }
    if args.get(1).map(String::as_str) == Some("--help") {
        println!("linxos-calcul-mode : mode calculatrice Rofi / Rofi calculator mode\nSyntaxe / Syntax: + - * / % ^, parenthèses / parentheses, pi et e. Entrée / Enter copies the result.");
        return;
    }

    if env::var("ROFI_RETV").ok().as_deref() == Some("1") {
        if let Ok(v) = env::var("ROFI_INFO") {
            if calculer(&v).is_some() {
                if let Err(e) = copier(&v) { eprintln!("{e}"); }
            }
        }
        return; // aucune ligne ferme Rofi après la copie
    }

    let input = env::var("ROFI_INPUT").unwrap_or_default();
    let (prompt, message, aide, invalide) = if anglais() {
        ("Calculate", "Offline · Enter copies the result", "Type an expression (e.g. 2 * (3 + 4))", "Incomplete or invalid expression")
    } else {
        ("Calculer", "Hors ligne · Entrée copie le résultat", "Tape une expression (ex. 2 * (3 + 4))", "Expression incomplète ou invalide")
    };
    println!("\0prompt\x1f{prompt}\n\0message\x1f{message}\n\0no-custom\x1ftrue");
    if input.trim().is_empty() {
        println!("{aide}\0nonselectable\x1ftrue");
    } else if let Some(v) = calculer(&input) {
        let v = resultat(v);
        println!("{} = {v}\0icon\x1faccessories-calculator\x1finfo\x1f{v}", ligne_sure(input.trim()));
    } else {
        println!("{} · {invalide}\0nonselectable\x1ftrue", ligne_sure(input.trim()));
    }
}

#[cfg(test)]
mod tests {
    use super::calculer;

    fn proche(expr: &str, attendu: f64) {
        let obtenu = calculer(expr).expect(expr);
        assert!((obtenu - attendu).abs() < 1e-10, "{expr} = {obtenu}, attendu {attendu}");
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
    }

    #[test]
    fn rejette_division_et_syntaxe_invalides() {
        for expr in ["1/0", "3%0", "1+", "(1+2", "1/0*0", "1;system", "NaN", "1.2.3"] {
            assert!(calculer(expr).is_none(), "accepté : {expr}");
        }
    }
}
