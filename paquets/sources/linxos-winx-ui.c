/* Lynx OS : Menu rapide Win+X et Écran de sécurité Ctrl+Alt+Suppr Windows 11
 * natifs en C / GTK3 (zéro coin noir, zéro processus résident).
 *
 * Modes :
 *   linxos-winx [--menu]      Menu rapide Fluent (Win+X), icônes + groupes + pied Session
 *   linxos-winx --securite    Écran de sécurité plein écran Fluent (Ctrl+Alt+Suppr)
 *
 * Zéro processus résident (0 Kio au repos), GDK_GL=disable, NO_AT_BRIDGE=1.
 */
#define _GNU_SOURCE
#include <cairo.h>
#include <gdk/gdkkeysyms.h>
#include <gtk/gtk.h>
#include <locale.h>
#include <malloc.h>
#include <math.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct {
    const char *icone;
    const char *fr;
    const char *en;
    const char *raccourci;
    const char *const *cmd;
} ActionItem;

static const char *const CMD_APPLIS[]     = {"/usr/bin/linxos-applis", NULL};
static const char *const CMD_MAJ[]        = {"/usr/bin/linxos-maj", NULL};
static const char *const CMD_ASSISTANT[]  = {"/usr/bin/linxos-assistant", NULL};
static const char *const CMD_PARAM[]      = {"xfce4-settings-manager", NULL};
static const char *const CMD_ECRANS[]     = {"xfce4-display-settings", "--minimal", NULL};

static const char *const CMD_TACHES[]     = {"/usr/bin/linxos-taches", NULL};
static const char *const CMD_DEMARRAGE[]  = {"/usr/bin/linxos-demarrage", NULL};
static const char *const CMD_TERMINAL[]   = {"xfce4-terminal", NULL};
static const char *const CMD_FICHIERS[]   = {"thunar", NULL};

static const char *const CMD_RECHERCHE[]  = {"/usr/bin/linxos-spotlight", "--fichiers", NULL};
static const char *const CMD_PARTAGE[]    = {"/usr/bin/linxos-partage-local", NULL};
static const char *const CMD_ESPACES[]    = {"/usr/bin/linxos-espaces", NULL};
static const char *const CMD_NOTIFS[]     = {"/usr/bin/linxos-notifications", NULL};
static const char *const CMD_REGLAGES[]   = {"/usr/bin/linxos-reglages-rapides", NULL};
static const char *const CMD_EXECUTER[]   = {"xfce4-appfinder", "--collapsed", NULL};

static const char *const CMD_LOCK[]       = {"xflock4", NULL};
static const char *const CMD_SWITCH[]     = {"dm-tool", "switch-to-greeter", NULL};
static const char *const CMD_LOGOUT[]     = {"xfce4-session-logout", "--logout", NULL};
static const char *const CMD_LOGOUT_F[]   = {"xfce4-session-logout", "--logout", "--fast", NULL};
static const char *const CMD_REBOOT[]     = {"xfce4-session-logout", "--reboot", NULL};
static const char *const CMD_REBOOT_F[]   = {"xfce4-session-logout", "--reboot", "--fast", NULL};
static const char *const CMD_HALT[]       = {"xfce4-session-logout", "--halt", NULL};
static const char *const CMD_HALT_F[]     = {"xfce4-session-logout", "--halt", "--fast", NULL};

static const ActionItem MENU_ITEMS[] = {
    /* Groupe 1 : Système & Applications */
    {"system-software-install-symbolic", "Applications installées", "Installed apps", NULL, CMD_APPLIS},
    {"software-update-available-symbolic", "Mises à jour Lynx OS", "Lynx OS updates", NULL, CMD_MAJ},
    {"dialog-information-symbolic", "Assistant Lynx OS", "Lynx OS Assistant", NULL, CMD_ASSISTANT},
    {"preferences-system-symbolic", "Paramètres", "Settings", "Win+I", CMD_PARAM},
    {"video-display-symbolic", "Écrans", "Display", NULL, CMD_ECRANS},
    {NULL, NULL, NULL, NULL, NULL},
    /* Groupe 2 : Administration & Fichiers */
    {"utilities-system-monitor-symbolic", "Gestionnaire des tâches", "Task Manager", "Ctrl+Maj+Échap", CMD_TACHES},
    {"emblem-system-symbolic", "Gestionnaire de démarrage", "Startup Manager", NULL, CMD_DEMARRAGE},
    {"utilities-terminal-symbolic", "Terminal", "Terminal", NULL, CMD_TERMINAL},
    {"system-file-manager-symbolic", "Explorateur de fichiers", "File Explorer", "Win+E", CMD_FICHIERS},
    {NULL, NULL, NULL, NULL, NULL},
    /* Groupe 3 : Productivité & Bureau */
    {"system-search-symbolic", "Rechercher des fichiers", "Search files", "Win+S", CMD_RECHERCHE},
    {"network-wireless-hotspot-symbolic", "Partage local (QR)", "Local share (QR)", NULL, CMD_PARTAGE},
    {"view-grid-symbolic", "Espaces de travail", "Workspaces", NULL, CMD_ESPACES},
    {"preferences-system-notifications-symbolic", "Centre de notifications", "Notifications", "Win+N", CMD_NOTIFS},
    {"linxos-rapide-symbolic", "Réglages rapides", "Quick Settings", "Win+A", CMD_REGLAGES},
    {"system-run-symbolic", "Exécuter", "Run", "Win+R", CMD_EXECUTER},
};

static const ActionItem PIED_ITEMS[] = {
    {"system-lock-screen-symbolic", "Verrouiller", "Lock", NULL, CMD_LOCK},
    {"system-log-out-symbolic", "Déconnexion", "Sign out", NULL, CMD_LOGOUT},
    {"system-reboot-symbolic", "Redémarrer", "Restart", NULL, CMD_REBOOT},
    {"system-shutdown-symbolic", "Arrêter", "Shut down", NULL, CMD_HALT},
};

static const ActionItem SEC_ITEMS[] = {
    {"system-lock-screen-symbolic", "Verrouiller", "Lock", NULL, CMD_LOCK},
    {"system-users-symbolic", "Changer d'utilisateur", "Switch user", NULL, CMD_SWITCH},
    {"system-log-out-symbolic", "Se déconnecter", "Sign out", NULL, CMD_LOGOUT_F},
    {"utilities-system-monitor-symbolic", "Gestionnaire des tâches", "Task Manager", NULL, CMD_TACHES},
    {NULL, NULL, NULL, NULL, NULL},
    {"system-reboot-symbolic", "Redémarrer", "Restart", NULL, CMD_REBOOT_F},
    {"system-shutdown-symbolic", "Arrêter", "Shut down", NULL, CMD_HALT_F},
};

static void lancer_et_quitter(GtkWidget *w, gpointer data) {
    (void)w;
    const char *const *cmd = (const char *const *)data;
    if (cmd && cmd[0]) {
        g_spawn_async(NULL, (gchar **)cmd, NULL,
                      G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL,
                      NULL, NULL, NULL, NULL);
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

static gboolean draw_transparent(GtkWidget *widget, cairo_t *cr, gpointer data) {
    (void)widget;
    (void)data;
    cairo_save(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.0);
    cairo_paint(cr);
    cairo_restore(cr);
    return FALSE;
}

static gboolean draw_fond_securite(GtkWidget *widget, cairo_t *cr, gpointer data) {
    (void)data;
    int w = gtk_widget_get_allocated_width(widget);
    int h = gtk_widget_get_allocated_height(widget);
    double cx = w * 0.5;
    double cy = h * 0.36;
    double r = hypot((double)w, (double)h) * 0.72;

    cairo_pattern_t *pat = cairo_pattern_create_radial(cx, cy, 10.0, cx, cy, r);
    cairo_pattern_add_color_stop_rgb(pat, 0.0, 0.094, 0.255, 0.490); /* #18417d */
    cairo_pattern_add_color_stop_rgb(pat, 0.55, 0.051, 0.149, 0.322); /* #0d2652 */
    cairo_pattern_add_color_stop_rgb(pat, 1.0, 0.027, 0.082, 0.192); /* #071531 */
    cairo_set_source(cr, pat);
    cairo_paint(cr);
    cairo_pattern_destroy(pat);
    return FALSE;
}

static void placer_menu_winx(GtkWidget *win) {
    GdkDisplay *disp = gdk_display_get_default();
    GdkMonitor *mon = gdk_display_get_primary_monitor(disp);
    if (!mon) mon = gdk_display_get_monitor(disp, 0);
    if (!mon) return;
    GdkRectangle geo;
    gdk_monitor_get_workarea(mon, &geo);
    if (geo.width <= 0 || geo.height <= 0) gdk_monitor_get_geometry(mon, &geo);
    int w = 0, h = 0;
    gtk_window_get_size(GTK_WINDOW(win), &w, &h);
    /* Aligné juste au-dessus du bouton Démarrer (partie gauche de la barre centrée) */
    int x = geo.x + geo.width / 2 - 224;
    int y = geo.y + geo.height - h - 8;
    if (x + w > geo.x + geo.width - 10) x = geo.x + geo.width - w - 10;
    if (x < geo.x + 10) x = geo.x + 10;
    if (y < geo.y + 8) y = geo.y + 8;
    gtk_window_move(GTK_WINDOW(win), x, y);
    malloc_trim(0);
}

static gboolean sur_map_menu(GtkWidget *win, GdkEvent *ev, gpointer data) {
    (void)ev;
    (void)data;
    placer_menu_winx(win);
    return FALSE;
}

static int lire_sombre(void) {
    const char *env = getenv("LINXOS_WINX_SOMBRE");
    if (env && *env) return (!strcmp(env, "1") || !strcmp(env, "true"));
    const char *home = getenv("HOME");
    if (!home || !*home) return 0;
    char p[512];
    snprintf(p, sizeof p, "%s/.config/linxos/variante-appliquee", home);
    FILE *f = fopen(p, "r");
    if (!f) return 0;
    char buf[32] = "";
    if (fgets(buf, sizeof buf, f)) {
        fclose(f);
        return strncmp(buf, "sombre", 6) == 0;
    }
    fclose(f);
    return 0;
}

static void obtenir_nom_utilisateur(char *out, size_t sz) {
    const char *env = getenv("LINXOS_MENU_NOM");
    if (env && *env) {
        snprintf(out, sz, "%s", env);
        return;
    }
    struct passwd *pw = getpwuid(getuid());
    if (pw) {
        if (pw->pw_gecos && *pw->pw_gecos) {
            snprintf(out, sz, "%s", pw->pw_gecos);
            char *comma = strchr(out, ',');
            if (comma) *comma = '\0';
            if (*out) return;
        }
        if (pw->pw_name && *pw->pw_name) {
            snprintf(out, sz, "%s", pw->pw_name);
            return;
        }
    }
    snprintf(out, sz, "Utilisateur");
}

static GtkWidget *creer_avatar_rond(const char *chemin, int taille) {
    GdkPixbuf *pb = NULL;
    if (chemin && *chemin && access(chemin, R_OK) == 0) {
        pb = gdk_pixbuf_new_from_file_at_scale(chemin, taille, taille, TRUE, NULL);
    }
    if (pb) {
        cairo_surface_t *surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, taille, taille);
        cairo_t *cr = cairo_create(surf);
        cairo_arc(cr, taille / 2.0, taille / 2.0, taille / 2.0, 0, 2.0 * G_PI);
        cairo_clip(cr);
        int pw = gdk_pixbuf_get_width(pb);
        int ph = gdk_pixbuf_get_height(pb);
        gdk_cairo_set_source_pixbuf(cr, pb, (taille - pw) / 2.0, (taille - ph) / 2.0);
        cairo_paint(cr);
        cairo_destroy(cr);
        g_object_unref(pb);
        GtkWidget *img = gtk_image_new_from_surface(surf);
        cairo_surface_destroy(surf);
        return img;
    }
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_size_request(box, taille, taille);
    gtk_widget_set_halign(box, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(box, GTK_ALIGN_CENTER);
    gtk_style_context_add_class(gtk_widget_get_style_context(box), "sec-avatar-cercle");
    GtkWidget *ic = gtk_image_new_from_icon_name("avatar-default-symbolic", GTK_ICON_SIZE_DND);
    gtk_image_set_pixel_size(GTK_IMAGE(ic), taille / 2 + 4);
    gtk_box_pack_start(GTK_BOX(box), ic, TRUE, TRUE, 0);
    return box;
}

static void appliquer_css_menu(int sombre, int compose) {
    const char *css = sombre
        ? "window.winx { background-color: #202026; color: #f3f3f7; font-family: Inter, sans-serif; }\n"
          "window.winx.compose { background-color: transparent; }\n"
          ".cadre { background-color: rgba(34, 34, 41, 0.96); border: 1px solid rgba(255,255,255,0.15); border-radius: 0px; }\n"
          "window.winx.compose .cadre { border-radius: 12px; }\n"
          ".entete { padding: 9px 14px 6px 14px; border-bottom: 1px solid rgba(255,255,255,0.08); }\n"
          ".entete-titre { font-size: 11.5px; font-weight: 600; color: #c4c4d2; }\n"
          ".badge-kbd { background: rgba(255,255,255,0.09); border: 1px solid rgba(255,255,255,0.12); border-radius: 5px; padding: 1px 6px; font-size: 10px; font-weight: 600; color: #b8b8c8; }\n"
          ".corps { padding: 6px 8px 6px 8px; }\n"
          "button.ligne { background: transparent; border: none; border-radius: 6px; padding: 5px 10px; min-height: 24px; color: #f2f2f7; box-shadow: none; background-image: none; }\n"
          "button.ligne:hover, button.ligne:focus { background: rgba(76, 194, 255, 0.16); color: #ffffff; outline: none; }\n"
          ".ligne-lbl { font-size: 12.5px; font-weight: 400; }\n"
          ".ligne-racc { font-size: 10.5px; color: #9494a6; }\n"
          "separator.sep { background: rgba(255,255,255,0.09); min-height: 1px; margin: 4px 8px; }\n"
          ".pied { background: rgba(24, 24, 30, 0.96); border-top: 1px solid rgba(255,255,255,0.09); padding: 8px 8px; border-radius: 0px; }\n"
          "window.winx.compose .pied { border-radius: 0 0 11px 11px; }\n"
          "button.pied-btn { background: transparent; border: 1px solid transparent; border-radius: 7px; padding: 5px 4px; color: #e6e6f0; box-shadow: none; background-image: none; }\n"
          "button.pied-btn:hover, button.pied-btn:focus { background: rgba(255,255,255,0.10); border-color: rgba(255,255,255,0.10); outline: none; }\n"
          "button.pied-btn.danger:hover, button.pied-btn.danger:focus { background: rgba(232, 72, 85, 0.24); border-color: rgba(232, 72, 85, 0.35); color: #ffd4d8; }\n"
          ".pied-lbl { font-size: 10.5px; font-weight: 500; }\n"
        : "window.winx { background-color: #f6f7fa; color: #1b1b1f; font-family: Inter, sans-serif; }\n"
          "window.winx.compose { background-color: transparent; }\n"
          ".cadre { background-color: rgba(248, 250, 253, 0.97); border: 1px solid rgba(0,0,0,0.14); border-radius: 0px; }\n"
          "window.winx.compose .cadre { border-radius: 12px; }\n"
          ".entete { padding: 9px 14px 6px 14px; border-bottom: 1px solid rgba(0,0,0,0.07); }\n"
          ".entete-titre { font-size: 11.5px; font-weight: 600; color: #52525e; }\n"
          ".badge-kbd { background: rgba(0,0,0,0.05); border: 1px solid rgba(0,0,0,0.10); border-radius: 5px; padding: 1px 6px; font-size: 10px; font-weight: 600; color: #52525e; }\n"
          ".corps { padding: 6px 8px 6px 8px; }\n"
          "button.ligne { background: transparent; border: none; border-radius: 6px; padding: 5px 10px; min-height: 24px; color: #1b1b1f; box-shadow: none; background-image: none; }\n"
          "button.ligne:hover, button.ligne:focus { background: rgba(0, 103, 192, 0.12); color: #0a2a4a; outline: none; }\n"
          ".ligne-lbl { font-size: 12.5px; font-weight: 400; }\n"
          ".ligne-racc { font-size: 10.5px; color: #6c6c78; }\n"
          "separator.sep { background: rgba(0,0,0,0.08); min-height: 1px; margin: 4px 8px; }\n"
          ".pied { background: rgba(236, 239, 245, 0.96); border-top: 1px solid rgba(0,0,0,0.08); padding: 8px 8px; border-radius: 0px; }\n"
          "window.winx.compose .pied { border-radius: 0 0 11px 11px; }\n"
          "button.pied-btn { background: transparent; border: 1px solid transparent; border-radius: 7px; padding: 5px 4px; color: #24242b; box-shadow: none; background-image: none; }\n"
          "button.pied-btn:hover, button.pied-btn:focus { background: rgba(0, 103, 192, 0.11); border-color: rgba(0, 103, 192, 0.14); outline: none; }\n"
          "button.pied-btn.danger:hover, button.pied-btn.danger:focus { background: rgba(208, 42, 56, 0.14); border-color: rgba(208, 42, 56, 0.24); color: #9c1622; }\n"
          ".pied-lbl { font-size: 10.5px; font-weight: 500; }\n";
    (void)compose;
    GtkCssProvider *prov = gtk_css_provider_new();
    gtk_css_provider_load_from_data(prov, css, -1, NULL);
    gtk_style_context_add_provider_for_screen(
        gdk_screen_get_default(), GTK_STYLE_PROVIDER(prov),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(prov);
}

static void appliquer_css_securite(void) {
    const char *css =
        "window.sec { background-color: #0b244e; color: #ffffff; font-family: Inter, sans-serif; }\n"
        ".sec-avatar-cercle { background: rgba(255,255,255,0.14); border: 1px solid rgba(255,255,255,0.22); border-radius: 99px; color: #ffffff; }\n"
        ".sec-nom { font-size: 20px; font-weight: 600; color: #ffffff; }\n"
        ".sec-sous { font-size: 12px; color: rgba(255,255,255,0.70); }\n"
        "button.sec-item { background: rgba(255,255,255,0.06); border: 1px solid rgba(255,255,255,0.08); border-radius: 8px; padding: 11px 18px; min-height: 26px; color: #ffffff; box-shadow: none; background-image: none; }\n"
        "button.sec-item:hover, button.sec-item:focus { background: rgba(255,255,255,0.20); border-color: rgba(255,255,255,0.34); color: #ffffff; outline: none; }\n"
        ".sec-lbl { font-size: 14.5px; font-weight: 500; color: #ffffff; }\n"
        ".sec-chev { font-size: 16px; color: rgba(255,255,255,0.55); }\n"
        "separator.sec-sep { background: rgba(255,255,255,0.14); min-height: 1px; margin: 6px 4px; }\n"
        "button.sec-annuler { background: rgba(255,255,255,0.10); border: 1px solid rgba(255,255,255,0.22); border-radius: 99px; padding: 8px 28px; color: #ffffff; font-size: 13px; font-weight: 500; box-shadow: none; background-image: none; }\n"
        "button.sec-annuler:hover, button.sec-annuler:focus { background: rgba(255,255,255,0.22); border-color: rgba(255,255,255,0.38); outline: none; }\n"
        ".sec-aide { font-size: 11.5px; color: rgba(255,255,255,0.58); padding: 14px 22px; }\n";
    GtkCssProvider *prov = gtk_css_provider_new();
    gtk_css_provider_load_from_data(prov, css, -1, NULL);
    gtk_style_context_add_provider_for_screen(
        gdk_screen_get_default(), GTK_STYLE_PROVIDER(prov),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(prov);
}

static int lancer_menu(int fr, int sombre) {
    GdkScreen *scr = gdk_screen_get_default();
    int compose = scr && gdk_screen_is_composited(scr) && gdk_screen_get_rgba_visual(scr);
    appliquer_css_menu(sombre, compose);

    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(win), fr ? "Menu rapide" : "Quick Link Menu");
    gtk_window_set_decorated(GTK_WINDOW(win), FALSE);
    gtk_window_set_resizable(GTK_WINDOW(win), FALSE);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(win), TRUE);
    gtk_window_set_skip_pager_hint(GTK_WINDOW(win), TRUE);
    gtk_window_set_keep_above(GTK_WINDOW(win), TRUE);
    gtk_window_set_type_hint(GTK_WINDOW(win), GDK_WINDOW_TYPE_HINT_DIALOG);
    gtk_widget_set_size_request(win, 356, -1);
    gtk_style_context_add_class(gtk_widget_get_style_context(win), "winx");
    if (compose) {
        gtk_style_context_add_class(gtk_widget_get_style_context(win), "compose");
        gtk_widget_set_visual(win, gdk_screen_get_rgba_visual(scr));
        gtk_widget_set_app_paintable(win, TRUE);
        g_signal_connect(win, "draw", G_CALLBACK(draw_transparent), NULL);
    }

    GtkWidget *cadre = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(cadre), "cadre");
    gtk_container_add(GTK_CONTAINER(win), cadre);

    /* En-tête compacte */
    GtkWidget *entete = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(entete), "entete");
    GtkWidget *titre = gtk_label_new(fr ? "Menu rapide" : "Quick Link");
    gtk_style_context_add_class(gtk_widget_get_style_context(titre), "entete-titre");
    gtk_box_pack_start(GTK_BOX(entete), titre, FALSE, FALSE, 0);
    GtkWidget *badge = gtk_label_new("Win+X");
    gtk_style_context_add_class(gtk_widget_get_style_context(badge), "badge-kbd");
    gtk_box_pack_end(GTK_BOX(entete), badge, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(cadre), entete, FALSE, FALSE, 0);

    /* Corps : groupes d'actions avec icônes symboliques */
    GtkWidget *corps = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
    gtk_style_context_add_class(gtk_widget_get_style_context(corps), "corps");
    gtk_box_pack_start(GTK_BOX(cadre), corps, TRUE, TRUE, 0);

    GtkWidget *premier_btn = NULL;
    size_t n_menu = sizeof(MENU_ITEMS) / sizeof(MENU_ITEMS[0]);
    for (size_t i = 0; i < n_menu; i++) {
        if (!MENU_ITEMS[i].fr) {
            GtkWidget *sep = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
            gtk_style_context_add_class(gtk_widget_get_style_context(sep), "sep");
            gtk_box_pack_start(GTK_BOX(corps), sep, FALSE, FALSE, 0);
            continue;
        }
        GtkWidget *btn = gtk_button_new();
        gtk_style_context_add_class(gtk_widget_get_style_context(btn), "ligne");
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
        GtkWidget *ic = gtk_image_new_from_icon_name(MENU_ITEMS[i].icone, GTK_ICON_SIZE_MENU);
        gtk_image_set_pixel_size(GTK_IMAGE(ic), 16);
        GtkWidget *lbl = gtk_label_new(fr ? MENU_ITEMS[i].fr : MENU_ITEMS[i].en);
        gtk_style_context_add_class(gtk_widget_get_style_context(lbl), "ligne-lbl");
        gtk_label_set_xalign(GTK_LABEL(lbl), 0.0);
        gtk_box_pack_start(GTK_BOX(row), ic, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(row), lbl, TRUE, TRUE, 0);
        if (MENU_ITEMS[i].raccourci) {
            GtkWidget *rk = gtk_label_new(MENU_ITEMS[i].raccourci);
            gtk_style_context_add_class(gtk_widget_get_style_context(rk), "ligne-racc");
            gtk_box_pack_end(GTK_BOX(row), rk, FALSE, FALSE, 0);
        }
        gtk_container_add(GTK_CONTAINER(btn), row);
        g_signal_connect(btn, "clicked", G_CALLBACK(lancer_et_quitter), (gpointer)MENU_ITEMS[i].cmd);
        gtk_box_pack_start(GTK_BOX(corps), btn, FALSE, FALSE, 0);
        if (!premier_btn) premier_btn = btn;
    }

    /* Pied Session Fluent : Verrouiller · Déconnexion · Redémarrer · Arrêter */
    GtkWidget *pied = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_box_set_homogeneous(GTK_BOX(pied), TRUE);
    gtk_style_context_add_class(gtk_widget_get_style_context(pied), "pied");
    gtk_box_pack_start(GTK_BOX(cadre), pied, FALSE, FALSE, 0);

    size_t n_pied = sizeof(PIED_ITEMS) / sizeof(PIED_ITEMS[0]);
    for (size_t i = 0; i < n_pied; i++) {
        GtkWidget *btn = gtk_button_new();
        gtk_style_context_add_class(gtk_widget_get_style_context(btn), "pied-btn");
        if (i == n_pied - 1) gtk_style_context_add_class(gtk_widget_get_style_context(btn), "danger");
        GtkWidget *vb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
        gtk_widget_set_halign(vb, GTK_ALIGN_CENTER);
        GtkWidget *ic = gtk_image_new_from_icon_name(PIED_ITEMS[i].icone, GTK_ICON_SIZE_MENU);
        gtk_image_set_pixel_size(GTK_IMAGE(ic), 16);
        GtkWidget *lbl = gtk_label_new(fr ? PIED_ITEMS[i].fr : PIED_ITEMS[i].en);
        gtk_style_context_add_class(gtk_widget_get_style_context(lbl), "pied-lbl");
        gtk_box_pack_start(GTK_BOX(vb), ic, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(vb), lbl, FALSE, FALSE, 0);
        gtk_container_add(GTK_CONTAINER(btn), vb);
        g_signal_connect(btn, "clicked", G_CALLBACK(lancer_et_quitter), (gpointer)PIED_ITEMS[i].cmd);
        gtk_box_pack_start(GTK_BOX(pied), btn, TRUE, TRUE, 0);
    }

    g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    g_signal_connect(win, "key-press-event", G_CALLBACK(sur_touche), NULL);
    g_signal_connect(win, "map-event", G_CALLBACK(sur_map_menu), NULL);

    gtk_widget_show_all(win);
    placer_menu_winx(win);
    gtk_window_present(GTK_WINDOW(win));
    if (premier_btn) gtk_widget_grab_focus(premier_btn);
    gtk_main();
    return 0;
}

static int lancer_securite(int fr) {
    appliquer_css_securite();

    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(win), fr ? "Options de sécurité" : "Security Options");
    gtk_window_set_decorated(GTK_WINDOW(win), FALSE);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(win), TRUE);
    gtk_window_set_skip_pager_hint(GTK_WINDOW(win), TRUE);
    gtk_window_set_keep_above(GTK_WINDOW(win), TRUE);
    gtk_style_context_add_class(gtk_widget_get_style_context(win), "sec");
    gtk_widget_set_app_paintable(win, TRUE);
    g_signal_connect(win, "draw", G_CALLBACK(draw_fond_securite), NULL);

    GdkDisplay *disp = gdk_display_get_default();
    GdkMonitor *mon = gdk_display_get_primary_monitor(disp);
    if (!mon) mon = gdk_display_get_monitor(disp, 0);
    if (mon) {
        GdkRectangle geo;
        gdk_monitor_get_geometry(mon, &geo);
        gtk_window_move(GTK_WINDOW(win), geo.x, geo.y);
        gtk_window_resize(GTK_WINDOW(win), geo.width, geo.height);
    }
    gtk_window_fullscreen(GTK_WINDOW(win));

    GtkWidget *racine = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(win), racine);

    /* Zone centrale */
    GtkWidget *centre = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_halign(centre, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(centre, GTK_ALIGN_CENTER);
    gtk_widget_set_size_request(centre, 360, -1);
    gtk_box_pack_start(GTK_BOX(racine), centre, TRUE, TRUE, 0);

    /* Identité utilisateur */
    GtkWidget *id_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_halign(id_box, GTK_ALIGN_CENTER);
    gtk_widget_set_margin_bottom(id_box, 26);

    const char *avatar_env = getenv("LINXOS_MENU_AVATAR");
    GtkWidget *avatar = creer_avatar_rond(avatar_env, 56);
    gtk_widget_set_halign(avatar, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(id_box), avatar, FALSE, FALSE, 0);

    char nom[128];
    obtenir_nom_utilisateur(nom, sizeof nom);
    GtkWidget *l_nom = gtk_label_new(nom);
    gtk_style_context_add_class(gtk_widget_get_style_context(l_nom), "sec-nom");
    gtk_box_pack_start(GTK_BOX(id_box), l_nom, FALSE, FALSE, 0);

    GtkWidget *l_sous = gtk_label_new(fr ? "Options de sécurité · Lynx OS" : "Security options · Lynx OS");
    gtk_style_context_add_class(gtk_widget_get_style_context(l_sous), "sec-sous");
    gtk_box_pack_start(GTK_BOX(id_box), l_sous, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(centre), id_box, FALSE, FALSE, 0);

    /* Liste Fluent des actions Ctrl+Alt+Suppr */
    GtkWidget *liste = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_box_pack_start(GTK_BOX(centre), liste, FALSE, FALSE, 0);

    GtkWidget *premier_btn = NULL;
    size_t n_sec = sizeof(SEC_ITEMS) / sizeof(SEC_ITEMS[0]);
    for (size_t i = 0; i < n_sec; i++) {
        if (!SEC_ITEMS[i].fr) {
            GtkWidget *sep = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
            gtk_style_context_add_class(gtk_widget_get_style_context(sep), "sec-sep");
            gtk_box_pack_start(GTK_BOX(liste), sep, FALSE, FALSE, 0);
            continue;
        }
        GtkWidget *btn = gtk_button_new();
        gtk_style_context_add_class(gtk_widget_get_style_context(btn), "sec-item");
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
        GtkWidget *ic = gtk_image_new_from_icon_name(SEC_ITEMS[i].icone, GTK_ICON_SIZE_BUTTON);
        gtk_image_set_pixel_size(GTK_IMAGE(ic), 20);
        GtkWidget *lbl = gtk_label_new(fr ? SEC_ITEMS[i].fr : SEC_ITEMS[i].en);
        gtk_style_context_add_class(gtk_widget_get_style_context(lbl), "sec-lbl");
        gtk_label_set_xalign(GTK_LABEL(lbl), 0.0);
        GtkWidget *chev = gtk_label_new("›");
        gtk_style_context_add_class(gtk_widget_get_style_context(chev), "sec-chev");
        gtk_box_pack_start(GTK_BOX(row), ic, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(row), lbl, TRUE, TRUE, 0);
        gtk_box_pack_end(GTK_BOX(row), chev, FALSE, FALSE, 0);
        gtk_container_add(GTK_CONTAINER(btn), row);
        g_signal_connect(btn, "clicked", G_CALLBACK(lancer_et_quitter), (gpointer)SEC_ITEMS[i].cmd);
        gtk_box_pack_start(GTK_BOX(liste), btn, FALSE, FALSE, 0);
        if (!premier_btn) premier_btn = btn;
    }

    GtkWidget *b_annuler = gtk_button_new_with_label(fr ? "Annuler" : "Cancel");
    gtk_style_context_add_class(gtk_widget_get_style_context(b_annuler), "sec-annuler");
    gtk_widget_set_halign(b_annuler, GTK_ALIGN_CENTER);
    gtk_widget_set_margin_top(b_annuler, 22);
    g_signal_connect(b_annuler, "clicked", G_CALLBACK(gtk_main_quit), NULL);
    gtk_box_pack_start(GTK_BOX(centre), b_annuler, FALSE, FALSE, 0);

    /* Pied discret en bas à droite */
    GtkWidget *bas = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    GtkWidget *aide = gtk_label_new(fr ? "Échap pour revenir au bureau · Lynx OS" : "Press Esc to return to desktop · Lynx OS");
    gtk_style_context_add_class(gtk_widget_get_style_context(aide), "sec-aide");
    gtk_box_pack_end(GTK_BOX(bas), aide, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(racine), bas, FALSE, FALSE, 0);

    g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    g_signal_connect(win, "key-press-event", G_CALLBACK(sur_touche), NULL);

    gtk_widget_show_all(win);
    gtk_window_present(GTK_WINDOW(win));
    if (premier_btn) gtk_widget_grab_focus(premier_btn);
    malloc_trim(0);
    gtk_main();
    return 0;
}

int main(int argc, char **argv) {
    int mode_sec = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) {
            puts("linxos-winx [--menu|--securite] : menu rapide Win+X et écran de sécurité Ctrl+Alt+Suppr Windows 11 (C/GTK3)");
            return 0;
        }
        if (!strcmp(argv[i], "--securite")) mode_sec = 1;
        else if (!strcmp(argv[i], "--menu")) mode_sec = 0;
    }
    setenv("GDK_GL", "disable", 1);
    setenv("NO_AT_BRIDGE", "1", 1);
    g_set_prgname("linxos-winx");
    gtk_init(&argc, &argv);
    setlocale(LC_NUMERIC, "C");

    const char *lang = getenv("LANG");
    int fr = (!lang || !strncmp(lang, "fr", 2));
    if (mode_sec) return lancer_securite(fr);
    return lancer_menu(fr, lire_sombre());
}
