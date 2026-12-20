//! Centre de contrôle macOS en verre liquide (rust-glass).
//! Seul l'indice de l'action cliquée (0..11) sort sur stdout ; les curseurs
//! volume et luminosité appliquent directement leurs réglages sans shell.
#![forbid(unsafe_code)]

use rust_glass::{context::HostCommand, input::Key, prelude::*};
use std::process::Command;

const ICONS: [Icon; 12] = [
    Icon::Wifi,
    Icon::Bluetooth,
    Icon::Plane,
    Icon::Moon,
    Icon::Bell,
    Icon::Flash,
    Icon::Window,
    Icon::Volume,
    Icon::Palette,
    Icon::Share,
    Icon::Link,
    Icon::Gear,
];

struct Controls {
    labels: Vec<String>,
    active: [bool; 12],
    title: String,
    dark: bool,
    fr: bool,
    volume: f32,
    last_vol_pct: i32,
    brightness: Option<f32>,
    max_brightness: Option<u32>,
    last_lum_pct: i32,
    show_sliders: bool,
    info: String,
}

fn lire_max_luminosite() -> Option<u32> {
    if let Ok(entries) = std::fs::read_dir("/sys/class/backlight") {
        for e in entries.flatten() {
            let p = e.path().join("max_brightness");
            if let Ok(s) = std::fs::read_to_string(p) {
                if let Ok(v) = s.trim().parse::<u32>() {
                    if v > 0 {
                        return Some(v);
                    }
                }
            }
        }
    }
    None
}

impl Controls {
    fn appliquer_volume(&mut self) {
        let pct = (self.volume * 100.0).round().clamp(0.0, 100.0) as i32;
        if pct == self.last_vol_pct {
            return;
        }
        self.last_vol_pct = pct;
        let arg = format!("{:.2}", pct as f32 / 100.0);
        // Lancement asynchrone pour ne jamais bloquer le thread de rendu Vulkan
        let _ = Command::new("wpctl")
            .args(["set-volume", "@DEFAULT_AUDIO_SINK@", &arg])
            .stdout(std::process::Stdio::null())
            .stderr(std::process::Stdio::null())
            .spawn();
    }

    fn appliquer_luminosite(&mut self, val: f32) {
        let pct = (val * 100.0).round().clamp(5.0, 100.0) as i32;
        if pct == self.last_lum_pct {
            return;
        }
        self.last_lum_pct = pct;
        if let Some(max_b) = self.max_brightness {
            let target = ((max_b as f32 * pct as f32) / 100.0).round().max(1.0) as u32;
            let _ = Command::new("pkexec")
                .args([
                    "/usr/sbin/xfpm-power-backlight-helper",
                    "--set-brightness",
                    &target.to_string(),
                ])
                .stdout(std::process::Stdio::null())
                .stderr(std::process::Stdio::null())
                .spawn();
        }
    }
}

impl App for Controls {
    fn setup(&mut self, ctx: &mut Context) {
        ctx.theme.dark = self.dark;
        ctx.theme.accent = Color::hex(0x0a84ff);
    }

    fn window_created(&mut self, w: &rust_glass::winit::window::Window) {
        use rust_glass::winit::dpi::PhysicalPosition;
        w.set_decorations(false);
        w.set_resizable(false);
        w.set_window_level(rust_glass::winit::window::WindowLevel::AlwaysOnTop);
        if let Some(monitor) = w.current_monitor().or_else(|| w.primary_monitor()) {
            let origin = monitor.position();
            let scale = monitor.scale_factor();
            let right = origin.x + monitor.size().width as i32;
            let pos = PhysicalPosition::new(
                right - w.outer_size().width as i32 - (12. * scale) as i32,
                origin.y + (36. * scale) as i32,
            );
            // Positionner avant et après l'affichage évite le saut visuel tout en couvrant xfwm4
            w.set_outer_position(pos);
            w.set_visible(true);
            w.set_outer_position(pos);
        }
    }

    fn update(&mut self, ctx: &mut Context, _: &FrameInfo) {
        if ctx.input.take_key(Key::Escape) {
            ctx.host_commands.push(HostCommand::Close);
            return;
        }
        let area = ctx.screen;
        let bg_area = area.expand(64.0);
        let mut bg = ctx.background();
        if self.dark {
            bg.gradient(
                bg_area,
                0.,
                Color::hex(0x0b142e),
                Color::hex(0x3a266e),
                vec2(0.7, 0.9),
            );
            let lens = Rect::from_center_size(area.center() + vec2(150., -145.), vec2(420., 420.));
            bg.gradient(
                lens,
                210.,
                Color::hex(0x1f9bff),
                Color::hex(0x0e388a),
                vec2(0., 1.),
            );
        } else {
            bg.gradient(
                bg_area,
                0.,
                Color::hex(0x4f7fe8),
                Color::hex(0xc4d8ff),
                vec2(0.7, 0.9),
            );
            let lens = Rect::from_center_size(area.center() + vec2(158., -155.), vec2(415., 410.));
            bg.gradient(
                lens,
                205.,
                Color::hex(0xe6f6ff),
                Color::hex(0x4b93f5),
                vec2(0., 1.),
            );
        }
        Panel::new("controls", area.shrink(12.))
            .padding(18.)
            .show(ctx, |ui| {
                ui.heading(&self.title);
                ui.space(6.);
                for row in 0..6 {
                    ui.horizontal(|ui| {
                        for i in [row * 2, row * 2 + 1] {
                            let mut b = Button::new(&self.labels[i])
                                .large()
                                .width(222.)
                                .icon(ICONS[i]);
                            if self.active[i] {
                                b = b.prominent();
                            }
                            if ui.add(b).clicked() {
                                println!("{i}");
                                ui.ctx.host_commands.push(HostCommand::Close);
                            }
                        }
                    });
                }
                if self.show_sliders {
                    ui.space(6.);
                    ui.separator();
                    ui.space(4.);
                    let vol_lbl = if self.fr {
                        format!("Volume · {} %", (self.volume * 100.0).round() as i32)
                    } else {
                        format!("Volume · {}%", (self.volume * 100.0).round() as i32)
                    };
                    ui.caption(&vol_lbl);
                    let r_vol = ui.add(Slider::new(&mut self.volume, 0.0..=1.0).step(0.05).width(448.));
                    if r_vol.released || (r_vol.changed() && !r_vol.held) {
                        self.appliquer_volume();
                    }
                    if let Some(mut lum) = self.brightness {
                        let lum_lbl = if self.fr {
                            format!("Luminosité · {} %", (lum * 100.0).round() as i32)
                        } else {
                            format!("Brightness · {}%", (lum * 100.0).round() as i32)
                        };
                        ui.caption(&lum_lbl);
                        let r_lum = ui.add(Slider::new(&mut lum, 0.05..=1.0).step(0.05).width(448.));
                        self.brightness = Some(lum);
                        if r_lum.released || (r_lum.changed() && !r_lum.held) {
                            self.appliquer_luminosite(lum);
                        }
                    }
                    if !self.info.is_empty() {
                        ui.space(4.);
                        ui.caption(&self.info);
                    }
                }
            });
    }
}

fn lire_actifs() -> [bool; 12] {
    let mut a = [false; 12];
    if let Ok(s) = std::env::var("LINXOS_VERRE_ACTIFS") {
        for (i, b) in s.bytes().take(12).enumerate() {
            a[i] = b == b'1';
        }
    }
    a
}

fn lire_sombre() -> bool {
    if let Ok(v) = std::env::var("LINXOS_VERRE_SOMBRE") {
        return v == "1" || v == "true";
    }
    if let Ok(home) = std::env::var("HOME") {
        let p = format!("{home}/.config/linxos/variante-appliquee");
        if let Ok(s) = std::fs::read_to_string(p) {
            return s.trim() == "sombre";
        }
    }
    false
}

fn main() -> Result<(), String> {
    let labels: Vec<_> = std::env::args().skip(1).collect();
    if labels.first().is_some_and(|s| s == "--help") {
        println!("linxos-verre <12 libellés / labels> · Échap / Esc");
        return Ok(());
    }
    if labels.len() != ICONS.len() {
        return Err("12 libellés requis / 12 labels required".into());
    }
    let fr = std::env::var("LANG").unwrap_or_default().starts_with("fr");
    let title = if fr {
        "Centre de contrôle"
    } else {
        "Control Center"
    }
    .to_string();

    let vol_env = std::env::var("LINXOS_VERRE_VOL")
        .ok()
        .and_then(|s| s.parse::<f32>().ok());
    let lum_env = std::env::var("LINXOS_VERRE_LUM")
        .ok()
        .and_then(|s| s.parse::<f32>().ok())
        .map(|v| v.clamp(0.05, 1.0));
    let info = std::env::var("LINXOS_VERRE_INFO").unwrap_or_default();
    let show_sliders = vol_env.is_some() || lum_env.is_some();
    let volume = vol_env.unwrap_or(0.5).clamp(0.0, 1.0);
    let extra_info = if show_sliders && !info.is_empty() { 26. } else { 0. };
    let height = match (show_sliders, lum_env.is_some()) {
        (false, _) => 452.,
        (true, false) => 544. + extra_info,
        (true, true) => 612. + extra_info,
    };
    let size = (520., height);
    let active = lire_actifs();
    let dark = lire_sombre();
    run(
        Options {
            size,
            min_size: size,
            title: title.clone(),
            low_power: true,
            ..Default::default()
        },
        Controls {
            labels,
            active,
            title,
            dark,
            fr,
            volume,
            last_vol_pct: (volume * 100.0).round() as i32,
            brightness: lum_env,
            max_brightness: if lum_env.is_some() { lire_max_luminosite() } else { None },
            last_lum_pct: lum_env.map(|v| (v * 100.0).round() as i32).unwrap_or(-1),
            show_sliders,
            info,
        },
    )
}
