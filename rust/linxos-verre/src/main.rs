//! Sélecteur de réglages macOS. Seul l'indice de l'action sort du processus.
#![forbid(unsafe_code)]
use rust_glass::{context::HostCommand, input::Key, prelude::*};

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
    title: String,
}

impl App for Controls {
    fn window_created(&mut self, w: &rust_glass::winit::window::Window) {
        use rust_glass::winit::dpi::PhysicalPosition;
        w.set_decorations(false);
        w.set_resizable(false);
        w.set_window_level(rust_glass::winit::window::WindowLevel::AlwaysOnTop);
        if let Some(monitor) = w.current_monitor().or_else(|| w.primary_monitor()) {
            let origin = monitor.position();
            let scale = monitor.scale_factor();
            let right = origin.x + monitor.size().width as i32;
            // Le gestionnaire X11 recentre les fenêtres lors du premier affichage.
            w.set_visible(true);
            w.set_outer_position(PhysicalPosition::new(
                right - w.outer_size().width as i32 - (12. * scale) as i32,
                origin.y + (36. * scale) as i32,
            ));
        }
    }

    fn update(&mut self, ctx: &mut Context, _: &FrameInfo) {
        if ctx.input.take_key(Key::Escape) {
            ctx.host_commands.push(HostCommand::Close);
            return;
        }
        let area = ctx.screen;
        let mut bg = ctx.background();
        bg.gradient(
            area,
            0.,
            Color::hex(0x15275a),
            Color::hex(0x998ad9),
            vec2(0.7, 0.9),
        );
        let lens = Rect::from_center_size(area.center() + vec2(158., -155.), vec2(415., 410.));
        bg.gradient(
            lens,
            205.,
            Color::hex(0x65e5ff),
            Color::hex(0x165bd5),
            vec2(0., 1.),
        );
        Panel::new("controls", area.shrink(12.))
            .padding(18.)
            .show(ctx, |ui| {
                ui.heading(&self.title);
                ui.space(6.);
                for row in 0..6 {
                    ui.horizontal(|ui| {
                        for i in [row * 2, row * 2 + 1] {
                            let b = Button::new(&self.labels[i])
                                .large()
                                .width(222.)
                                .icon(ICONS[i]);
                            if ui.add(b).clicked() {
                                println!("{i}");
                                ui.ctx.host_commands.push(HostCommand::Close);
                            }
                        }
                    });
                }
            });
    }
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
    let title = if std::env::var("LANG").unwrap_or_default().starts_with("fr") {
        "Centre de contrôle"
    } else {
        "Control Center"
    }
    .to_string();
    let size = (520., 452.);
    run(
        Options {
            size,
            min_size: size,
            title: title.clone(),
            ..Default::default()
        },
        Controls { labels, title },
    )
}
