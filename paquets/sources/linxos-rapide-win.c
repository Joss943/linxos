/* Lynx OS : Centre de réglages rapides Windows 11 (Win+A) natif C / GTK3.
 *
 * Style Fluent clair/sombre fidèle à Windows 11 :
 *  - Grille de tuiles 3x3 avec état actif accentué bleu Fluent
 *  - Curseur de luminosité en direct (si rétroéclairage détecté)
 *  - Curseur de volume en direct (wpctl) + bouton muet
 *  - Pied de panneau : batterie, profil d'alimentation, réseau, paramètres
 *
 * Zéro processus résident : ouvert à la demande, quitte aussitôt après action
 * ou Échap. GDK_GL=disable empêche le chargement de Mesa/libLLVM.
 * Sortie stdout : indice d'action (0..12) traité par linxos-reglages-rapides.
 */
#include <gtk/gtk.h>
#include <gdk/gdkkeysyms.h>
#include <locale.h>
#include <malloc.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int dernier_vol = -1;
static int dernier_lum = -1;
static GtkWidget *lbl_vol = NULL;
static GtkWidget *lbl_lum = NULL;

static void lancer_async(const char *const argv[]) {
    g_spawn_async(NULL, (gchar **)argv, NULL,
                  G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL,
                  NULL, NULL, NULL, NULL);
}

static void sur_volume(GtkRange *range, gpointer data) {
    (void)data;
    int pct = (int)llround(gtk_range_get_value(range));
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    if (lbl_vol) {
        char t[16];
        snprintf(t, sizeof t, "%d %%", pct);
        gtk_label_set_text(GTK_LABEL(lbl_vol), t);
    }
    if (pct == dernier_vol) return;
    dernier_vol = pct;
    char arg[16];
    snprintf(arg, sizeof arg, "%.2f", pct / 100.0);
    const char *cmd[] = {"wpctl", "set-volume", "@DEFAULT_AUDIO_SINK@", arg, NULL};
    lancer_async(cmd);
}

static void sur_luminosite(GtkRange *range, gpointer data) {
    (void)data;
    int pct = (int)llround(gtk_range_get_value(range));
    if (pct < 5) pct = 5;
    if (pct > 100) pct = 100;
    if (lbl_lum) {
        char t[16];
        snprintf(t, sizeof t, "%d %%", pct);
        gtk_label_set_text(GTK_LABEL(lbl_lum), t);
    }
    if (pct == dernier_lum) return;
    dernier_lum = pct;
    char sh_cmd[256];
    snprintf(sh_cmd, sizeof sh_cmd,
             "m=$(xfpm-power-backlight-helper --get-max-brightness 2>/dev/null); "
             "[ -n \"$m\" ] && [ \"$m\" -gt 0 ] && "
             "pkexec /usr/sbin/xfpm-power-backlight-helper --set-brightness $(( (m * %d + 50) / 100 ))",
             pct);
    const char *cmd[] = {"sh", "-c", sh_cmd, NULL};
    lancer_async(cmd);
}

static void sur_action(GtkWidget *w, gpointer data) {
    (void)w;
    int id = GPOINTER_TO_INT(data);
    printf("%d\n", id);
    fflush(stdout);
    gtk_main_quit();
}

static gboolean sur_touche(GtkWidget *w, GdkEventKey *ev, gpointer data) {
    (void)w;
    (void)data;
    if (ev->keyval == GDK_KEY_Escape || ev->keyval == GDK_KEY_Super_L || ev->keyval == GDK_KEY_Super_R) {
        gtk_main_quit();
        return TRUE;
    }
    return FALSE;
}

static void placer_bas_droite(GtkWidget *win) {
    GdkDisplay *disp = gdk_display_get_default();
    GdkMonitor *mon = gdk_display_get_primary_monitor(disp);
    if (!mon) mon = gdk_display_get_monitor(disp, 0);
    if (!mon) return;
    GdkRectangle geo;
    gdk_monitor_get_workarea(mon, &geo);
    if (geo.width <= 0 || geo.height <= 0) gdk_monitor_get_geometry(mon, &geo);
    int w = 0, h = 0;
    gtk_window_get_size(GTK_WINDOW(win), &w, &h);
    int x = geo.x + geo.width - w - 12;
    int y = geo.y + geo.height - h - 12;
    if (x < geo.x) x = geo.x;
    if (y < geo.y) y = geo.y;
    gtk_window_move(GTK_WINDOW(win), x, y);
    malloc_trim(0);
}

static gboolean sur_map(GtkWidget *win, GdkEvent *ev, gpointer data) {
    (void)ev;
    (void)data;
    placer_bas_droite(win);
    return FALSE;
}

static GtkWidget *creer_tuile(const char *icone, const char *texte, int actif, int id, int compact) {
    GtkWidget *btn = gtk_button_new();
    gtk_widget_set_hexpand(btn, TRUE);
    GtkStyleContext *sc = gtk_widget_get_style_context(btn);
    gtk_style_context_add_class(sc, "tuile");
    if (compact) gtk_style_context_add_class(sc, "compacte");
    if (actif) gtk_style_context_add_class(sc, "active");

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, compact ? 4 : 6);
    gtk_widget_set_halign(box, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(box, GTK_ALIGN_CENTER);

    GtkWidget *img = gtk_image_new_from_icon_name(icone, GTK_ICON_SIZE_BUTTON);
    gtk_image_set_pixel_size(GTK_IMAGE(img), compact ? 16 : 20);
    GtkWidget *lbl = gtk_label_new(texte);
    gtk_label_set_ellipsize(GTK_LABEL(lbl), PANGO_ELLIPSIZE_END);
    gtk_label_set_max_width_chars(GTK_LABEL(lbl), 14);
    gtk_style_context_add_class(gtk_widget_get_style_context(lbl), "tuile-lbl");

    gtk_box_pack_start(GTK_BOX(box), img, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), lbl, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(btn), box);
    g_signal_connect(btn, "clicked", G_CALLBACK(sur_action), GINT_TO_POINTER(id));
    return btn;
}

static void appliquer_css(int sombre, int compose) {
    const char *css = sombre
        ? "window.rapide { background-color: #202026; color: #f3f3f7; font-family: Inter, sans-serif; }\n"
          "window.rapide.compose { background-color: transparent; }\n"
          ".cadre { background-color: #202026; border: 1px solid rgba(255,255,255,0.14); border-radius: 0px; }\n"
          "window.rapide.compose .cadre { border-radius: 12px; }\n"
          ".corps { padding: 16px 16px 12px 16px; }\n"
          "button.tuile { background: #2c2c34; border: 1px solid rgba(255,255,255,0.08); border-radius: 6px; padding: 10px 6px; min-height: 46px; color: #f3f3f7; box-shadow: none; background-image: none; }\n"
          "button.tuile.compacte { min-height: 36px; padding: 7px 6px; }\n"
          "button.tuile:hover { background: #363640; }\n"
          "button.tuile.active { background: #4cc2ff; border-color: #4cc2ff; color: #0c1218; }\n"
          "button.tuile.active:hover { background: #6fd0ff; }\n"
          ".tuile-lbl { font-size: 11.5px; font-weight: 500; }\n"
          ".curseur-box { margin-top: 8px; }\n"
          "button.icone-plat { background: transparent; border: none; border-radius: 6px; padding: 6px; color: #e2e2ea; box-shadow: none; background-image: none; }\n"
          "button.icone-plat:hover { background: rgba(255,255,255,0.10); }\n"
          ".pct { font-size: 11.5px; color: #b4b4c0; min-width: 36px; }\n"
          "scale trough { min-height: 4px; border-radius: 99px; background: rgba(255,255,255,0.18); border: none; }\n"
          "scale highlight { border-radius: 99px; background: #4cc2ff; border: none; }\n"
          "scale slider { min-width: 16px; min-height: 16px; border-radius: 99px; background: #4cc2ff; border: 3px solid #2b2b33; box-shadow: none; }\n"
          ".pied { background: #19191f; border-top: 1px solid rgba(255,255,255,0.08); border-radius: 0px; padding: 8px 14px; }\n"
          "window.rapide.compose .pied { border-radius: 0 0 11px 11px; }\n"
          ".pied-txt { font-size: 12px; color: #c8c8d4; }\n"
        : "window.rapide { background-color: #f3f4f7; color: #1b1b1f; font-family: Inter, sans-serif; }\n"
          "window.rapide.compose { background-color: transparent; }\n"
          ".cadre { background-color: #f3f4f7; border: 1px solid rgba(0,0,0,0.14); border-radius: 0px; }\n"
          "window.rapide.compose .cadre { border-radius: 12px; }\n"
          ".corps { padding: 16px 16px 12px 16px; }\n"
          "button.tuile { background: #ffffff; border: 1px solid rgba(0,0,0,0.08); border-radius: 6px; padding: 10px 6px; min-height: 46px; color: #1b1b1f; box-shadow: none; background-image: none; }\n"
          "button.tuile.compacte { min-height: 36px; padding: 7px 6px; }\n"
          "button.tuile:hover { background: #eaecf2; }\n"
          "button.tuile.active { background: #0067c0; border-color: #0067c0; color: #ffffff; }\n"
          "button.tuile.active:hover { background: #1477cc; }\n"
          ".tuile-lbl { font-size: 11.5px; font-weight: 500; }\n"
          ".curseur-box { margin-top: 8px; }\n"
          "button.icone-plat { background: transparent; border: none; border-radius: 6px; padding: 6px; color: #1b1b1f; box-shadow: none; background-image: none; }\n"
          "button.icone-plat:hover { background: rgba(0,0,0,0.07); }\n"
          ".pct { font-size: 11.5px; color: #5f5f68; min-width: 36px; }\n"
          "scale trough { min-height: 4px; border-radius: 99px; background: rgba(0,0,0,0.16); border: none; }\n"
          "scale highlight { border-radius: 99px; background: #0067c0; border: none; }\n"
          "scale slider { min-width: 16px; min-height: 16px; border-radius: 99px; background: #0067c0; border: 3px solid #ffffff; box-shadow: none; }\n"
          ".pied { background: #e9ebf0; border-top: 1px solid rgba(0,0,0,0.08); border-radius: 0px; padding: 8px 14px; }\n"
          "window.rapide.compose .pied { border-radius: 0 0 11px 11px; }\n"
          ".pied-txt { font-size: 12px; color: #3a3a44; }\n";
    (void)compose;

    GtkCssProvider *prov = gtk_css_provider_new();
    gtk_css_provider_load_from_data(prov, css, -1, NULL);
    gtk_style_context_add_provider_for_screen(
        gdk_screen_get_default(), GTK_STYLE_PROVIDER(prov),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(prov);
}

static int lire_bit(const char *s, int i) {
    if (!s || (int)strlen(s) <= i) return 0;
    return s[i] == '1';
}

int main(int argc, char **argv) {
    if (argc > 1 && (!strcmp(argv[1], "--help") || !strcmp(argv[1], "-h"))) {
        puts("linxos-rapide : centre de réglages rapides Windows 11 (appelé par linxos-reglages-rapides)");
        return 0;
    }
    setenv("GDK_GL", "disable", 1);
    setenv("NO_AT_BRIDGE", "1", 1);
    g_set_prgname("linxos-rapide");
    gtk_init(&argc, &argv);
    /* Conserver le point décimal C pour lire/écrire volume et luminosité quelle que soit la locale */
    setlocale(LC_NUMERIC, "C");

    const char *env_sombre = getenv("LINXOS_RAPIDE_SOMBRE");
    int sombre = env_sombre && (!strcmp(env_sombre, "1") || !strcmp(env_sombre, "true"));
    const char *actifs = getenv("LINXOS_RAPIDE_ACTIFS");
    const char *env_vol = getenv("LINXOS_RAPIDE_VOL");
    const char *env_lum = getenv("LINXOS_RAPIDE_LUM");
    const char *env_bat = getenv("LINXOS_RAPIDE_BAT");
    const char *env_prof = getenv("LINXOS_RAPIDE_PROFIL");
    const char *env_theme = getenv("LINXOS_RAPIDE_THEME");
    const char *env_muet = getenv("LINXOS_RAPIDE_MUET");
    const char *lang = getenv("LANG");
    int fr = (!lang || !strncmp(lang, "fr", 2));

    double vol_pct = env_vol && *env_vol ? atof(env_vol) * 100.0 : 50.0;
    if (vol_pct < 0) vol_pct = 0;
    if (vol_pct > 100) vol_pct = 100;
    dernier_vol = (int)llround(vol_pct);

    int a_lum = (env_lum && *env_lum);
    double lum_pct = a_lum ? atof(env_lum) * 100.0 : 80.0;
    if (lum_pct < 5) lum_pct = 5;
    if (lum_pct > 100) lum_pct = 100;
    if (a_lum) dernier_lum = (int)llround(lum_pct);

    int muet = env_muet && !strcmp(env_muet, "1");

    GdkScreen *def_scr = gdk_screen_get_default();
    int compose = def_scr && gdk_screen_is_composited(def_scr) && gdk_screen_get_rgba_visual(def_scr);
    appliquer_css(sombre, compose);

    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(win), fr ? "Réglages rapides" : "Quick Settings");
    gtk_window_set_decorated(GTK_WINDOW(win), FALSE);
    gtk_window_set_resizable(GTK_WINDOW(win), FALSE);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(win), TRUE);
    gtk_window_set_skip_pager_hint(GTK_WINDOW(win), TRUE);
    gtk_window_set_keep_above(GTK_WINDOW(win), TRUE);
    gtk_window_set_type_hint(GTK_WINDOW(win), GDK_WINDOW_TYPE_HINT_DIALOG);
    gtk_widget_set_size_request(win, 440, -1);
    gtk_style_context_add_class(gtk_widget_get_style_context(win), "rapide");
    if (compose) gtk_style_context_add_class(gtk_widget_get_style_context(win), "compose");

    GdkScreen *scr = gtk_widget_get_screen(win);
    GdkVisual *vis = compose ? gdk_screen_get_rgba_visual(scr) : NULL;
    if (vis) gtk_widget_set_visual(win, vis);

    GtkWidget *racine = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(racine), "cadre");
    gtk_container_add(GTK_CONTAINER(win), racine);

    GtkWidget *corps = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_style_context_add_class(gtk_widget_get_style_context(corps), "corps");
    gtk_box_pack_start(GTK_BOX(racine), corps, TRUE, TRUE, 0);

    /* Grille 3x3 Fluent (2 rangées principales + 1 rangée utilitaire) */
    GtkWidget *grille = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grille), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grille), 8);
    gtk_grid_set_column_homogeneous(GTK_GRID(grille), TRUE);
    gtk_box_pack_start(GTK_BOX(corps), grille, FALSE, FALSE, 0);

    const char *lbl_theme = (env_theme && *env_theme) ? env_theme : (fr ? "Thème" : "Theme");

    gtk_grid_attach(GTK_GRID(grille), creer_tuile("network-wireless-symbolic", "Wi-Fi", lire_bit(actifs, 0), 0, 0), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grille), creer_tuile("bluetooth-symbolic", "Bluetooth", lire_bit(actifs, 1), 1, 0), 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grille), creer_tuile("airplane-mode-symbolic", fr ? "Mode avion" : "Airplane", lire_bit(actifs, 2), 2, 0), 2, 0, 1, 1);

    gtk_grid_attach(GTK_GRID(grille), creer_tuile("weather-clear-night-symbolic", fr ? "Mode nuit" : "Night light", lire_bit(actifs, 3), 3, 0), 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grille), creer_tuile("notifications-disabled-symbolic", fr ? "Ne pas déranger" : "Do not disturb", lire_bit(actifs, 4), 4, 0), 1, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grille), creer_tuile("power-profile-performance-symbolic", fr ? "Performances" : "Performance", lire_bit(actifs, 5), 5, 0), 2, 1, 1, 1);

    gtk_grid_attach(GTK_GRID(grille), creer_tuile("utilities-system-monitor-symbolic", fr ? "Moniteur" : "Monitor", lire_bit(actifs, 6), 6, 1), 0, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(grille), creer_tuile("weather-clear-symbolic", lbl_theme, lire_bit(actifs, 8), 8, 1), 1, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(grille), creer_tuile("network-wireless-hotspot-symbolic", fr ? "Point d'accès" : "Hotspot", 0, 9, 1), 2, 2, 1, 1);

    /* Curseur Luminosité (si rétroéclairage matériel présent) */
    if (a_lum) {
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        gtk_style_context_add_class(gtk_widget_get_style_context(row), "curseur-box");
        GtkWidget *ic = gtk_image_new_from_icon_name("display-brightness-symbolic", GTK_ICON_SIZE_BUTTON);
        gtk_widget_set_margin_start(ic, 4);
        GtkWidget *sc = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 5, 100, 5);
        gtk_scale_set_draw_value(GTK_SCALE(sc), FALSE);
        gtk_range_set_value(GTK_RANGE(sc), lum_pct);
        gtk_widget_set_hexpand(sc, TRUE);
        char t[16];
        snprintf(t, sizeof t, "%d %%", (int)llround(lum_pct));
        lbl_lum = gtk_label_new(t);
        gtk_style_context_add_class(gtk_widget_get_style_context(lbl_lum), "pct");
        gtk_label_set_xalign(GTK_LABEL(lbl_lum), 1.0);
        g_signal_connect(sc, "value-changed", G_CALLBACK(sur_luminosite), NULL);
        gtk_box_pack_start(GTK_BOX(row), ic, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(row), sc, TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(row), lbl_lum, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(corps), row, FALSE, FALSE, 0);
    }

    /* Curseur Volume + bouton Muet */
    {
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        gtk_style_context_add_class(gtk_widget_get_style_context(row), "curseur-box");
        GtkWidget *b_son = gtk_button_new_from_icon_name(
            muet ? "audio-volume-muted-symbolic" : "audio-volume-high-symbolic",
            GTK_ICON_SIZE_BUTTON);
        gtk_style_context_add_class(gtk_widget_get_style_context(b_son), "icone-plat");
        gtk_widget_set_tooltip_text(b_son, fr ? "Couper / rétablir le son" : "Toggle mute");
        g_signal_connect(b_son, "clicked", G_CALLBACK(sur_action), GINT_TO_POINTER(7));

        GtkWidget *sc = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 100, 5);
        gtk_scale_set_draw_value(GTK_SCALE(sc), FALSE);
        gtk_range_set_value(GTK_RANGE(sc), vol_pct);
        gtk_widget_set_hexpand(sc, TRUE);
        char t[16];
        snprintf(t, sizeof t, "%d %%", (int)llround(vol_pct));
        lbl_vol = gtk_label_new(t);
        gtk_style_context_add_class(gtk_widget_get_style_context(lbl_vol), "pct");
        gtk_label_set_xalign(GTK_LABEL(lbl_vol), 1.0);
        g_signal_connect(sc, "value-changed", G_CALLBACK(sur_volume), NULL);
        gtk_box_pack_start(GTK_BOX(row), b_son, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(row), sc, TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(row), lbl_vol, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(corps), row, FALSE, FALSE, 0);
    }

    /* Pied Fluent : batterie / énergie à gauche, Réseau + Paramètres à droite */
    GtkWidget *pied = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_style_context_add_class(gtk_widget_get_style_context(pied), "pied");
    gtk_box_pack_start(GTK_BOX(racine), pied, FALSE, FALSE, 0);

    char info[96] = "";
    if (env_bat && *env_bat && env_prof && *env_prof)
        snprintf(info, sizeof info, "%s  ·  %s", env_bat, env_prof);
    else if (env_bat && *env_bat)
        snprintf(info, sizeof info, "%s", env_bat);
    else if (env_prof && *env_prof)
        snprintf(info, sizeof info, "%s : %s", fr ? "Énergie" : "Power", env_prof);
    else
        snprintf(info, sizeof info, "Lynx OS · Windows 11");

    GtkWidget *b_ener = gtk_button_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(b_ener), "icone-plat");
    GtkWidget *b_ener_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *ic_ener = gtk_image_new_from_icon_name(
        (env_bat && *env_bat) ? "battery-good-symbolic" : "power-profile-balanced-symbolic",
        GTK_ICON_SIZE_MENU);
    GtkWidget *l_ener = gtk_label_new(info);
    gtk_style_context_add_class(gtk_widget_get_style_context(l_ener), "pied-txt");
    gtk_box_pack_start(GTK_BOX(b_ener_box), ic_ener, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(b_ener_box), l_ener, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(b_ener), b_ener_box);
    gtk_widget_set_tooltip_text(b_ener, fr ? "Changer le mode d'alimentation" : "Change power mode");
    g_signal_connect(b_ener, "clicked", G_CALLBACK(sur_action), GINT_TO_POINTER(12));
    gtk_box_pack_start(GTK_BOX(pied), b_ener, FALSE, FALSE, 0);

    GtkWidget *b_param = gtk_button_new_from_icon_name("preferences-system-symbolic", GTK_ICON_SIZE_BUTTON);
    gtk_style_context_add_class(gtk_widget_get_style_context(b_param), "icone-plat");
    gtk_widget_set_tooltip_text(b_param, fr ? "Tous les paramètres" : "All settings");
    g_signal_connect(b_param, "clicked", G_CALLBACK(sur_action), GINT_TO_POINTER(11));
    gtk_box_pack_end(GTK_BOX(pied), b_param, FALSE, FALSE, 0);

    GtkWidget *b_res = gtk_button_new_from_icon_name("preferences-system-network-symbolic", GTK_ICON_SIZE_BUTTON);
    gtk_style_context_add_class(gtk_widget_get_style_context(b_res), "icone-plat");
    gtk_widget_set_tooltip_text(b_res, fr ? "Paramètres réseau" : "Network settings");
    g_signal_connect(b_res, "clicked", G_CALLBACK(sur_action), GINT_TO_POINTER(10));
    gtk_box_pack_end(GTK_BOX(pied), b_res, FALSE, FALSE, 0);

    g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    g_signal_connect(win, "key-press-event", G_CALLBACK(sur_touche), NULL);
    g_signal_connect(win, "map-event", G_CALLBACK(sur_map), NULL);

    gtk_widget_show_all(win);
    placer_bas_droite(win);
    gtk_main();
    return 0;
}
