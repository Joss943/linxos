/* Lynx OS : Centre de réglages rapides (Win+A) et Centre de notifications + Calendrier (Win+N)
 * Windows 11 natif C / GTK3.
 *
 * Modes :
 *   linxos-rapide                 grille 3x3 Fluent + curseurs volume/luminosité + pied énergie
 *   linxos-rapide --notifications cartes de notifications + Ne pas déranger + Calendrier Fluent
 *
 * Zéro processus résident : ouvert à la demande, quitte aussitôt après action
 * ou Échap. GDK_GL=disable empêche le chargement de Mesa/libLLVM.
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
static int g_ancrage_haut = 0;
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

static void sur_cmd(GtkWidget *w, gpointer data) {
    (void)w;
    const char *cmd = (const char *)data;
    if (cmd) {
        puts(cmd);
        fflush(stdout);
    }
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

static void placer_coin_droite(GtkWidget *win) {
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
    int y = g_ancrage_haut ? (geo.y + 8) : (geo.y + geo.height - h - 12);
    if (x < geo.x) x = geo.x;
    if (y < geo.y) y = geo.y;
    gtk_window_move(GTK_WINDOW(win), x, y);
    malloc_trim(0);
}

static gboolean sur_map(GtkWidget *win, GdkEvent *ev, gpointer data) {
    (void)ev;
    (void)data;
    placer_coin_droite(win);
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
          ".notif-entete { padding: 14px 16px 8px 16px; }\n"
          ".notif-titre { font-size: 13.5px; font-weight: 600; color: #f3f3f7; }\n"
          ".notif-pill { background: #2c2c34; border: 1px solid rgba(255,255,255,0.10); border-radius: 6px; padding: 4px 10px; font-size: 11px; color: #e2e2ea; box-shadow: none; background-image: none; }\n"
          ".notif-pill:hover { background: #383842; }\n"
          ".notif-pill.active { background: #4cc2ff; border-color: #4cc2ff; color: #0c1218; }\n"
          ".notif-liste { padding: 4px 14px 14px 14px; }\n"
          ".notif-item { background: #2a2a33; border: 1px solid rgba(255,255,255,0.08); border-radius: 8px; padding: 10px 12px; }\n"
          ".notif-app { font-size: 11px; color: #9a9aa8; font-weight: 500; }\n"
          ".notif-heure { font-size: 10.5px; color: #8c8c9c; }\n"
          ".notif-sujet { font-size: 12px; font-weight: 600; color: #f3f3f7; }\n"
          ".notif-corps { font-size: 11.5px; color: #c8c8d4; }\n"
          ".notif-vide { font-size: 12px; color: #9a9aa8; padding: 24px 8px; }\n"
          ".cal-cadre { padding: 12px 14px 14px 14px; }\n"
          ".cal-date { font-size: 13px; font-weight: 600; color: #f3f3f7; }\n"
          "calendar.fluent-cal { background: transparent; color: #f3f3f7; border: none; font-family: Inter, sans-serif; font-size: 11.5px; }\n"
          "calendar.fluent-cal.header { background: transparent; border: none; color: #d4d4e0; }\n"
          "calendar.fluent-cal.button { color: #c8c8d4; background: transparent; border: none; }\n"
          "calendar.fluent-cal.button:hover { color: #ffffff; background: rgba(255,255,255,0.10); border-radius: 6px; }\n"
          "calendar.fluent-cal:selected { background-color: #4cc2ff; color: #0c1218; border-radius: 99px; font-weight: 600; }\n"
          "calendar.fluent-cal.highlight { color: #8c8c9c; }\n"
          "calendar.fluent-cal:indeterminate { color: #565666; }\n"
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
          ".pied-txt { font-size: 12px; color: #3a3a44; }\n"
          ".notif-entete { padding: 14px 16px 8px 16px; }\n"
          ".notif-titre { font-size: 13.5px; font-weight: 600; color: #1b1b1f; }\n"
          ".notif-pill { background: #ffffff; border: 1px solid rgba(0,0,0,0.10); border-radius: 6px; padding: 4px 10px; font-size: 11px; color: #1b1b1f; box-shadow: none; background-image: none; }\n"
          ".notif-pill:hover { background: #eaecf2; }\n"
          ".notif-pill.active { background: #0067c0; border-color: #0067c0; color: #ffffff; }\n"
          ".notif-liste { padding: 4px 14px 14px 14px; }\n"
          ".notif-item { background: #ffffff; border: 1px solid rgba(0,0,0,0.08); border-radius: 8px; padding: 10px 12px; }\n"
          ".notif-app { font-size: 11px; color: #5f5f68; font-weight: 500; }\n"
          ".notif-heure { font-size: 10.5px; color: #6e6e7a; }\n"
          ".notif-sujet { font-size: 12px; font-weight: 600; color: #1b1b1f; }\n"
          ".notif-corps { font-size: 11.5px; color: #3a3a44; }\n"
          ".notif-vide { font-size: 12px; color: #5f5f68; padding: 24px 8px; }\n"
          ".cal-cadre { padding: 12px 14px 14px 14px; }\n"
          ".cal-date { font-size: 13px; font-weight: 600; color: #1b1b1f; }\n"
          "calendar.fluent-cal { background: transparent; color: #1b1b1f; border: none; font-family: Inter, sans-serif; font-size: 11.5px; }\n"
          "calendar.fluent-cal.header { background: transparent; border: none; color: #3a3a44; }\n"
          "calendar.fluent-cal.button { color: #3a3a44; background: transparent; border: none; }\n"
          "calendar.fluent-cal.button:hover { color: #000000; background: rgba(0,0,0,0.07); border-radius: 6px; }\n"
          "calendar.fluent-cal:selected { background-color: #0067c0; color: #ffffff; border-radius: 99px; font-weight: 600; }\n"
          "calendar.fluent-cal.highlight { color: #5f5f68; }\n"
          "calendar.fluent-cal:indeterminate { color: #9a9aa6; }\n";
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

static int mode_notifications(int fr, int sombre) {
    const char *env_dnd = getenv("LINXOS_NOTIF_DND");
    const char *env_date = getenv("LINXOS_NOTIF_DATE");
    const char *env_file = getenv("LINXOS_NOTIF_FILE");
    const char *env_haut = getenv("LINXOS_NOTIF_HAUT");
    const char *env_style = getenv("LINXOS_NOTIF_STYLE");
    int dnd = env_dnd && (!strcmp(env_dnd, "1") || !strcmp(env_dnd, "true"));
    g_ancrage_haut = env_haut && (!strcmp(env_haut, "1") || !strcmp(env_haut, "true"));

    GdkScreen *def_scr = gdk_screen_get_default();
    int compose = def_scr && gdk_screen_is_composited(def_scr) && gdk_screen_get_rgba_visual(def_scr);
    appliquer_css(sombre, compose);
    if (env_style && !strcmp(env_style, "macos")) {
        const char *accent_css = sombre
            ? "window.rapide.compose .cadre { border-radius: 14px; }\n"
              ".notif-pill.active { background: #0a84ff; border-color: #0a84ff; color: #ffffff; }\n"
              "calendar.fluent-cal:selected { background-color: #0a84ff; color: #ffffff; }\n"
            : "window.rapide.compose .cadre { border-radius: 14px; }\n"
              ".notif-pill.active { background: #007aff; border-color: #007aff; color: #ffffff; }\n"
              "calendar.fluent-cal:selected { background-color: #007aff; color: #ffffff; }\n";
        GtkCssProvider *p2 = gtk_css_provider_new();
        gtk_css_provider_load_from_data(p2, accent_css, -1, NULL);
        gtk_style_context_add_provider_for_screen(
            gdk_screen_get_default(), GTK_STYLE_PROVIDER(p2),
            GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 1);
        g_object_unref(p2);
    } else if (env_style && !strcmp(env_style, "expert")) {
        const char *accent_css =
            ".notif-pill.active { background: #3584e4; border-color: #3584e4; color: #ffffff; }\n"
            "calendar.fluent-cal:selected { background-color: #3584e4; color: #ffffff; }\n";
        GtkCssProvider *p2 = gtk_css_provider_new();
        gtk_css_provider_load_from_data(p2, accent_css, -1, NULL);
        gtk_style_context_add_provider_for_screen(
            gdk_screen_get_default(), GTK_STYLE_PROVIDER(p2),
            GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 1);
        g_object_unref(p2);
    }

    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(win), fr ? "Notifications et calendrier" : "Notifications and Calendar");
    gtk_window_set_decorated(GTK_WINDOW(win), FALSE);
    gtk_window_set_resizable(GTK_WINDOW(win), FALSE);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(win), TRUE);
    gtk_window_set_skip_pager_hint(GTK_WINDOW(win), TRUE);
    gtk_window_set_keep_above(GTK_WINDOW(win), TRUE);
    gtk_window_set_type_hint(GTK_WINDOW(win), GDK_WINDOW_TYPE_HINT_DIALOG);
    gtk_widget_set_size_request(win, 404, -1);
    gtk_style_context_add_class(gtk_widget_get_style_context(win), "rapide");
    if (compose) gtk_style_context_add_class(gtk_widget_get_style_context(win), "compose");

    GdkScreen *scr = gtk_widget_get_screen(win);
    GdkVisual *vis = compose ? gdk_screen_get_rgba_visual(scr) : NULL;
    if (vis) gtk_widget_set_visual(win, vis);

    GtkWidget *pile = gtk_box_new(GTK_ORIENTATION_VERTICAL, compose ? 10 : 1);
    gtk_container_add(GTK_CONTAINER(win), pile);

    /* Carte 1 : Notifications */
    GtkWidget *carte_n = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(carte_n), "cadre");
    gtk_box_pack_start(GTK_BOX(pile), carte_n, TRUE, TRUE, 0);

    GtkWidget *entete = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(entete), "notif-entete");
    gtk_box_pack_start(GTK_BOX(carte_n), entete, FALSE, FALSE, 0);

    GtkWidget *lbl_t = gtk_label_new("Notifications");
    gtk_style_context_add_class(gtk_widget_get_style_context(lbl_t), "notif-titre");
    gtk_box_pack_start(GTK_BOX(entete), lbl_t, FALSE, FALSE, 0);

    GtkWidget *b_clear = gtk_button_new_with_label(fr ? "Tout effacer" : "Clear all");
    gtk_style_context_add_class(gtk_widget_get_style_context(b_clear), "notif-pill");
    g_signal_connect(b_clear, "clicked", G_CALLBACK(sur_cmd), (gpointer)"clear");
    gtk_box_pack_end(GTK_BOX(entete), b_clear, FALSE, FALSE, 0);

    GtkWidget *b_dnd = gtk_button_new_from_icon_name(
        dnd ? "notifications-disabled-symbolic" : "preferences-system-notifications-symbolic",
        GTK_ICON_SIZE_MENU);
    gtk_style_context_add_class(gtk_widget_get_style_context(b_dnd), "notif-pill");
    if (dnd) gtk_style_context_add_class(gtk_widget_get_style_context(b_dnd), "active");
    gtk_widget_set_tooltip_text(b_dnd, fr ? "Ne pas déranger" : "Do not disturb");
    g_signal_connect(b_dnd, "clicked", G_CALLBACK(sur_cmd), (gpointer)"dnd");
    gtk_box_pack_end(GTK_BOX(entete), b_dnd, FALSE, FALSE, 0);

    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(scroll), 108);
    gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(scroll), 236);
    gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(scroll), TRUE);
    gtk_box_pack_start(GTK_BOX(carte_n), scroll, TRUE, TRUE, 0);

    GtkWidget *liste = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(liste), "notif-liste");
    gtk_container_add(GTK_CONTAINER(scroll), liste);

    int nb = 0;
    if (env_file && *env_file) {
        FILE *f = fopen(env_file, "r");
        if (f) {
            char ligne[1024];
            while (fgets(ligne, sizeof ligne, f) && nb < 12) {
                size_t l = strlen(ligne);
                while (l > 0 && (ligne[l - 1] == '\n' || ligne[l - 1] == '\r')) ligne[--l] = '\0';
                char *p1 = strchr(ligne, '\t');
                if (!p1) continue;
                *p1++ = '\0';
                char *p2 = strchr(p1, '\t');
                if (!p2) continue;
                *p2++ = '\0';
                char *p3 = strchr(p2, '\t');
                const char *body = "";
                if (p3) { *p3++ = '\0'; body = p3; }
                const char *heure = ligne;
                const char *app = *p1 ? p1 : "Lynx OS";
                const char *sujet = p2;
                if (!*sujet && !*body) continue;

                GtkWidget *item = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
                gtk_style_context_add_class(gtk_widget_get_style_context(item), "notif-item");

                GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
                GtkWidget *l_app = gtk_label_new(app);
                gtk_style_context_add_class(gtk_widget_get_style_context(l_app), "notif-app");
                gtk_label_set_xalign(GTK_LABEL(l_app), 0.0);
                gtk_label_set_ellipsize(GTK_LABEL(l_app), PANGO_ELLIPSIZE_END);
                gtk_box_pack_start(GTK_BOX(top), l_app, TRUE, TRUE, 0);

                if (*heure) {
                    GtkWidget *l_h = gtk_label_new(heure);
                    gtk_style_context_add_class(gtk_widget_get_style_context(l_h), "notif-heure");
                    gtk_box_pack_end(GTK_BOX(top), l_h, FALSE, FALSE, 0);
                }
                gtk_box_pack_start(GTK_BOX(item), top, FALSE, FALSE, 0);

                if (*sujet) {
                    GtkWidget *l_s = gtk_label_new(sujet);
                    gtk_style_context_add_class(gtk_widget_get_style_context(l_s), "notif-sujet");
                    gtk_label_set_xalign(GTK_LABEL(l_s), 0.0);
                    gtk_label_set_line_wrap(GTK_LABEL(l_s), TRUE);
                    gtk_label_set_max_width_chars(GTK_LABEL(l_s), 44);
                    gtk_box_pack_start(GTK_BOX(item), l_s, FALSE, FALSE, 0);
                }
                if (*body) {
                    GtkWidget *l_b = gtk_label_new(body);
                    gtk_style_context_add_class(gtk_widget_get_style_context(l_b), "notif-corps");
                    gtk_label_set_xalign(GTK_LABEL(l_b), 0.0);
                    gtk_label_set_line_wrap(GTK_LABEL(l_b), TRUE);
                    gtk_label_set_lines(GTK_LABEL(l_b), 2);
                    gtk_label_set_ellipsize(GTK_LABEL(l_b), PANGO_ELLIPSIZE_END);
                    gtk_label_set_max_width_chars(GTK_LABEL(l_b), 44);
                    gtk_box_pack_start(GTK_BOX(item), l_b, FALSE, FALSE, 0);
                }
                gtk_box_pack_start(GTK_BOX(liste), item, FALSE, FALSE, 0);
                nb++;
            }
            fclose(f);
        }
    }
    if (nb == 0) {
        GtkWidget *vide = gtk_label_new(fr ? "Aucune nouvelle notification" : "No new notifications");
        gtk_style_context_add_class(gtk_widget_get_style_context(vide), "notif-vide");
        gtk_box_pack_start(GTK_BOX(liste), vide, TRUE, TRUE, 0);
    }

    /* Carte 2 : Calendrier Fluent */
    GtkWidget *carte_c = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(carte_c), "cadre");
    gtk_style_context_add_class(gtk_widget_get_style_context(carte_c), "cal-cadre");
    gtk_box_pack_start(GTK_BOX(pile), carte_c, FALSE, FALSE, 0);

    GtkWidget *cal_top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *lbl_date = gtk_label_new((env_date && *env_date) ? env_date : (fr ? "Calendrier" : "Calendar"));
    gtk_style_context_add_class(gtk_widget_get_style_context(lbl_date), "cal-date");
    gtk_label_set_xalign(GTK_LABEL(lbl_date), 0.0);
    gtk_box_pack_start(GTK_BOX(cal_top), lbl_date, TRUE, TRUE, 0);

    GtkWidget *b_set = gtk_button_new_from_icon_name("preferences-system-symbolic", GTK_ICON_SIZE_MENU);
    gtk_style_context_add_class(gtk_widget_get_style_context(b_set), "icone-plat");
    gtk_widget_set_tooltip_text(b_set, fr ? "Réglages rapides" : "Quick settings");
    g_signal_connect(b_set, "clicked", G_CALLBACK(sur_cmd), (gpointer)"settings");
    gtk_box_pack_end(GTK_BOX(cal_top), b_set, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(carte_c), cal_top, FALSE, FALSE, 0);

    GtkWidget *cal = gtk_calendar_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(cal), "fluent-cal");
    gtk_calendar_set_display_options(GTK_CALENDAR(cal),
        GTK_CALENDAR_SHOW_HEADING | GTK_CALENDAR_SHOW_DAY_NAMES);
    gtk_box_pack_start(GTK_BOX(carte_c), cal, FALSE, FALSE, 0);

    g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    g_signal_connect(win, "key-press-event", G_CALLBACK(sur_touche), NULL);
    g_signal_connect(win, "map-event", G_CALLBACK(sur_map), NULL);

    gtk_widget_show_all(win);
    placer_coin_droite(win);
    gtk_window_present(GTK_WINDOW(win));
    gtk_main();
    return 0;
}

int main(int argc, char **argv) {
    if (argc > 1 && (!strcmp(argv[1], "--help") || !strcmp(argv[1], "-h"))) {
        puts("linxos-rapide [--notifications] : réglages rapides ou centre de notifications + calendrier Windows 11");
        return 0;
    }
    int mode_notif = (argc > 1 && !strcmp(argv[1], "--notifications"));
    setenv("GDK_GL", "disable", 1);
    setenv("NO_AT_BRIDGE", "1", 1);
    g_set_prgname("linxos-rapide");
    gtk_init(&argc, &argv);
    /* Conserver le point décimal C pour lire/écrire volume et luminosité quelle que soit la locale */
    setlocale(LC_NUMERIC, "C");

    const char *env_sombre = getenv("LINXOS_RAPIDE_SOMBRE");
    int sombre = env_sombre && (!strcmp(env_sombre, "1") || !strcmp(env_sombre, "true"));
    const char *lang = getenv("LANG");
    int fr = (!lang || !strncmp(lang, "fr", 2));
    if (mode_notif) return mode_notifications(fr, sombre);

    const char *actifs = getenv("LINXOS_RAPIDE_ACTIFS");
    const char *env_vol = getenv("LINXOS_RAPIDE_VOL");
    const char *env_lum = getenv("LINXOS_RAPIDE_LUM");
    const char *env_bat = getenv("LINXOS_RAPIDE_BAT");
    const char *env_prof = getenv("LINXOS_RAPIDE_PROFIL");
    const char *env_theme = getenv("LINXOS_RAPIDE_THEME");
    const char *env_wifi = getenv("LINXOS_RAPIDE_WIFI");
    const char *env_muet = getenv("LINXOS_RAPIDE_MUET");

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

    const char *lbl_wifi = (env_wifi && *env_wifi) ? env_wifi : "Wi-Fi";
    gtk_grid_attach(GTK_GRID(grille), creer_tuile("network-wireless-symbolic", lbl_wifi, lire_bit(actifs, 0), 0, 0), 0, 0, 1, 1);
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
    placer_coin_droite(win);
    gtk_window_present(GTK_WINDOW(win));
    gtk_main();
    return 0;
}
