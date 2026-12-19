/* Lynx OS (Windows 11 & Expert) : Snap Layouts visuels (Win+Z) et Assistant d'ancrage natifs C / GTK3.
 *
 * Modes :
 *   linxos-snap                 grille visuelle de 6 dispositions Fluent + actions rapides + filtre clavier
 *   linxos-snap --choisir NOM   Assistant d'ancrage (lit "<wid>\t<titre>" sur stdin, renvoie la ligne choisie)
 *
 * Zéro processus résident (0 Kio au repos), zéro coin noir sous xrender/picom,
 * GDK_GL=disable empêche le chargement de Mesa/libLLVM.
 */
#define _GNU_SOURCE
#include <ctype.h>
#include <gdk/gdkkeysyms.h>
#include <gtk/gtk.h>
#include <locale.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

typedef struct {
    const char *id;
    const char *nom_fr;
    const char *nom_en;
    const char *cles;
    GtkWidget *btn;
} ZoneEntry;

#define MAX_ZONES 32
static ZoneEntry g_zones[MAX_ZONES];
static int g_nz = 0;

static int g_fr = 1;
static int g_sombre = 0;
static int g_choisi = 0;
static int g_active_idx = 0;
static GtkWidget *g_win = NULL;
static GtkWidget *g_entry = NULL;
static GtkWidget *g_status = NULL;
static GtkWidget *g_assist_list = NULL;

typedef struct {
    char *wid;
    char *titre;
} CandWin;

#define MAX_CAND 32
static CandWin g_cands[MAX_CAND];
static int g_ncands = 0;

static char *normaliser(const char *src) {
    if (!src) return strdup("");
    size_t len = strlen(src);
    char *out = malloc(len + 1);
    if (!out) return strdup("");
    size_t j = 0;
    const unsigned char *s = (const unsigned char *)src;
    for (size_t i = 0; s[i]; ) {
        unsigned char c = s[i];
        if (c < 0x80) {
            out[j++] = (char)tolower(c);
            i++;
        } else if (c == 0xC3 && s[i + 1]) {
            unsigned char n = s[i + 1];
            char r = 0;
            if ((n >= 0x80 && n <= 0x85) || (n >= 0xA0 && n <= 0xA5)) r = 'a';
            else if (n == 0x87 || n == 0xA7) r = 'c';
            else if ((n >= 0x88 && n <= 0x8B) || (n >= 0xA8 && n <= 0xAB)) r = 'e';
            else if ((n >= 0x8C && n <= 0x8F) || (n >= 0xAC && n <= 0xAF)) r = 'i';
            else if (n == 0x91 || n == 0xB1) r = 'n';
            else if ((n >= 0x92 && n <= 0x96) || (n >= 0xB2 && n <= 0xB6)) r = 'o';
            else if ((n >= 0x99 && n <= 0x9C) || (n >= 0xB9 && n <= 0xBC)) r = 'u';
            else if (n == 0x9D || n == 0xBD || n == 0xBF) r = 'y';
            if (r) out[j++] = r;
            i += 2;
        } else {
            out[j++] = (char)c;
            i++;
        }
    }
    out[j] = '\0';
    return out;
}

static void placer_haut_centre(GtkWidget *win) {
    GdkDisplay *disp = gdk_display_get_default();
    GdkMonitor *mon = gdk_display_get_primary_monitor(disp);
    if (!mon) mon = gdk_display_get_monitor(disp, 0);
    if (!mon) return;
    GdkRectangle geo;
    gdk_monitor_get_workarea(mon, &geo);
    if (geo.width <= 0 || geo.height <= 0) gdk_monitor_get_geometry(mon, &geo);
    int w = 0, h = 0;
    gtk_window_get_size(GTK_WINDOW(win), &w, &h);
    int x = geo.x + (geo.width - w) / 2;
    int y = geo.y + (int)(geo.height * 0.14);
    if (x < geo.x + 8) x = geo.x + 8;
    if (y < geo.y + 12) y = geo.y + 12;
    gtk_window_move(GTK_WINDOW(win), x, y);
    malloc_trim(0);
}

static gboolean recentrer_differe(gpointer data) {
    GtkWidget *win = GTK_WIDGET(data);
    if (win && gtk_widget_get_visible(win)) placer_haut_centre(win);
    return G_SOURCE_REMOVE;
}

static gboolean sur_map(GtkWidget *win, GdkEvent *ev, gpointer data) {
    (void)ev;
    (void)data;
    placer_haut_centre(win);
    g_timeout_add(35, recentrer_differe, win);
    gtk_window_present(GTK_WINDOW(win));
    if (g_entry) gtk_widget_grab_focus(g_entry);
    else if (g_assist_list) gtk_widget_grab_focus(g_assist_list);
    return FALSE;
}

static void maj_surbrillance(int idx) {
    if (idx < 0 || idx >= g_nz) return;
    g_active_idx = idx;
    for (int i = 0; i < g_nz; i++) {
        if (!g_zones[i].btn) continue;
        GtkStyleContext *sc = gtk_widget_get_style_context(g_zones[i].btn);
        if (i == idx) gtk_style_context_add_class(sc, "cible");
        else gtk_style_context_remove_class(sc, "cible");
    }
    if (g_status) {
        char buf[160];
        snprintf(buf, sizeof buf, "%s : %s  ·  %s",
                 g_fr ? "Zone" : "Zone",
                 g_fr ? g_zones[idx].nom_fr : g_zones[idx].nom_en,
                 g_fr ? "↵ Entrée pour ancrer" : "↵ Enter to snap");
        gtk_label_set_text(GTK_LABEL(g_status), buf);
    }
}

static void choisir_zone_id(const char *id) {
    if (!id || !*id) return;
    puts(id);
    fflush(stdout);
    g_choisi = 1;
    gtk_main_quit();
}

static void sur_clic_zone(GtkWidget *w, gpointer data) {
    (void)w;
    int idx = GPOINTER_TO_INT(data);
    if (idx >= 0 && idx < g_nz) choisir_zone_id(g_zones[idx].id);
}

static gboolean sur_survol_zone(GtkWidget *w, GdkEventCrossing *ev, gpointer data) {
    (void)w;
    (void)ev;
    maj_surbrillance(GPOINTER_TO_INT(data));
    return FALSE;
}

static GtkWidget *enregistrer_zone(const char *id, const char *nom_fr, const char *nom_en,
                                   const char *cles, int w_px, int h_px, const char *label_txt, int est_pill) {
    GtkWidget *b = label_txt ? gtk_button_new_with_label(label_txt) : gtk_button_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(b), est_pill ? "snap-pill" : "snap-pane");
    gtk_widget_set_tooltip_text(b, g_fr ? nom_fr : nom_en);
    if (w_px > 0 || h_px > 0) gtk_widget_set_size_request(b, w_px, h_px);
    if (g_nz < MAX_ZONES) {
        int idx = g_nz++;
        g_zones[idx].id = id;
        g_zones[idx].nom_fr = nom_fr;
        g_zones[idx].nom_en = nom_en;
        g_zones[idx].cles = cles;
        g_zones[idx].btn = b;
        g_signal_connect(b, "clicked", G_CALLBACK(sur_clic_zone), GINT_TO_POINTER(idx));
        gtk_widget_add_events(b, GDK_ENTER_NOTIFY_MASK);
        g_signal_connect(b, "enter-notify-event", G_CALLBACK(sur_survol_zone), GINT_TO_POINTER(idx));
    }
    return b;
}

static void sur_filtre(GtkEditable *ed, gpointer data) {
    (void)data;
    const char *q = gtk_entry_get_text(GTK_ENTRY(ed));
    while (q && (*q == ' ' || *q == '\t')) q++;
    if (!q || !*q) {
        maj_surbrillance(0);
        return;
    }
    char *qn = normaliser(q);
    int best = -1;
    /* Passe 1 : correspondance exacte sur l'id ; Passe 2 : nom ou mots-clés */
    for (int i = 0; i < g_nz; i++) {
        if (!strcmp(g_zones[i].id, qn)) { best = i; break; }
    }
    if (best < 0) {
        for (int i = 0; i < g_nz; i++) {
            char *nf = normaliser(g_zones[i].nom_fr);
            char *ne = normaliser(g_zones[i].nom_en);
            int ok = (strstr(nf, qn) != NULL || strstr(ne, qn) != NULL || strstr(g_zones[i].cles, qn) != NULL);
            free(nf);
            free(ne);
            if (ok) { best = i; break; }
        }
    }
    free(qn);
    if (best >= 0) maj_surbrillance(best);
}

static void sur_valider_entree(GtkEntry *ed, gpointer data) {
    (void)ed;
    (void)data;
    if (g_active_idx >= 0 && g_active_idx < g_nz) {
        choisir_zone_id(g_zones[g_active_idx].id);
    }
}

static gboolean sur_touche_snap(GtkWidget *w, GdkEventKey *ev, gpointer data) {
    (void)w;
    (void)data;
    if (ev->keyval == GDK_KEY_Escape || ev->keyval == GDK_KEY_Super_L || ev->keyval == GDK_KEY_Super_R) {
        gtk_main_quit();
        return TRUE;
    }
    if (ev->keyval == GDK_KEY_Right || ev->keyval == GDK_KEY_Down) {
        maj_surbrillance((g_active_idx + 1) % g_nz);
        return TRUE;
    }
    if (ev->keyval == GDK_KEY_Left || ev->keyval == GDK_KEY_Up) {
        maj_surbrillance((g_active_idx - 1 + g_nz) % g_nz);
        return TRUE;
    }
    return FALSE;
}

static void appliquer_css(int sombre) {
    const char *css = sombre
        ? "window.snap { background-color: #202026; color: #f3f3f7; font-family: Inter, sans-serif; }\n"
          "window.snap.compose { background-color: transparent; }\n"
          ".cadre { background-color: rgba(32, 32, 38, 0.98); border: 1px solid rgba(255,255,255,0.15); border-radius: 0px; padding: 18px 20px 16px 20px; }\n"
          "window.snap.compose .cadre { border-radius: 12px; }\n"
          ".titre { font-size: 14px; font-weight: 600; color: #f3f3f7; }\n"
          ".sous { font-size: 11.5px; color: #a4a6b4; }\n"
          "entry.snap-in { background: #2b2b34; color: #f3f3f7; border: 1px solid rgba(255,255,255,0.12); border-bottom: 2px solid #4cc2ff; border-radius: 8px; padding: 6px 12px; font-size: 12.5px; box-shadow: none; }\n"
          ".carte-layout { background: rgba(255,255,255,0.05); border: 1px solid rgba(255,255,255,0.10); border-radius: 8px; padding: 6px; }\n"
          "button.snap-pane { background: #363642; border: 1px solid rgba(255,255,255,0.14); border-radius: 5px; padding: 0; min-width: 0; min-height: 0; box-shadow: none; background-image: none; }\n"
          "button.snap-pane:hover, button.snap-pane.cible { background: #4cc2ff; border-color: #70d2ff; }\n"
          "button.snap-pill { background: #2c2c34; border: 1px solid rgba(255,255,255,0.10); border-radius: 7px; padding: 5px 10px; font-size: 11.5px; color: #e8e8f0; box-shadow: none; background-image: none; }\n"
          "button.snap-pill:hover, button.snap-pill.cible { background: #4cc2ff; border-color: #4cc2ff; color: #0c1218; font-weight: 600; }\n"
          ".statut { font-size: 12px; font-weight: 500; color: #70d2ff; }\n"
          "list.assist-list { background: transparent; }\n"
          "list.assist-list row { border-radius: 8px; padding: 9px 12px; margin: 2px 0; background: rgba(255,255,255,0.05); }\n"
          "list.assist-list row:selected { background: #4cc2ff; color: #0c1218; }\n"
          "list.assist-list row:selected label { color: #0c1218; font-weight: 600; }\n"
          "list.assist-list row:hover:not(:selected) { background: rgba(255,255,255,0.10); }\n"
        : "window.snap { background-color: #f3f5fa; color: #1b1b1f; font-family: Inter, sans-serif; }\n"
          "window.snap.compose { background-color: transparent; }\n"
          ".cadre { background-color: rgba(243, 245, 250, 0.98); border: 1px solid rgba(0,0,0,0.13); border-radius: 0px; padding: 18px 20px 16px 20px; }\n"
          "window.snap.compose .cadre { border-radius: 12px; }\n"
          ".titre { font-size: 14px; font-weight: 600; color: #1b1b1f; }\n"
          ".sous { font-size: 11.5px; color: #5e6270; }\n"
          "entry.snap-in { background: #ffffff; color: #1b1b1f; border: 1px solid rgba(0,0,0,0.12); border-bottom: 2px solid #0067c0; border-radius: 8px; padding: 6px 12px; font-size: 12.5px; box-shadow: none; }\n"
          ".carte-layout { background: rgba(255,255,255,0.75); border: 1px solid rgba(0,0,0,0.10); border-radius: 8px; padding: 6px; }\n"
          "button.snap-pane { background: #dfe4ee; border: 1px solid rgba(0,0,0,0.12); border-radius: 5px; padding: 0; min-width: 0; min-height: 0; box-shadow: none; background-image: none; }\n"
          "button.snap-pane:hover, button.snap-pane.cible { background: #0067c0; border-color: #0058a8; }\n"
          "button.snap-pill { background: #ffffff; border: 1px solid rgba(0,0,0,0.10); border-radius: 7px; padding: 5px 10px; font-size: 11.5px; color: #1b1b1f; box-shadow: none; background-image: none; }\n"
          "button.snap-pill:hover, button.snap-pill.cible { background: #0067c0; border-color: #0067c0; color: #ffffff; font-weight: 600; }\n"
          ".statut { font-size: 12px; font-weight: 500; color: #0058a8; }\n"
          "list.assist-list { background: transparent; }\n"
          "list.assist-list row { border-radius: 8px; padding: 9px 12px; margin: 2px 0; background: #ffffff; border: 1px solid rgba(0,0,0,0.06); }\n"
          "list.assist-list row:selected { background: #0067c0; color: #ffffff; }\n"
          "list.assist-list row:selected label { color: #ffffff; font-weight: 600; }\n"
          "list.assist-list row:hover:not(:selected) { background: #eaedf5; }\n";

    GtkCssProvider *prov = gtk_css_provider_new();
    gtk_css_provider_load_from_data(prov, css, -1, NULL);
    gtk_style_context_add_provider_for_screen(
        gdk_screen_get_default(), GTK_STYLE_PROVIDER(prov),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(prov);
}

static GtkWidget *creer_carte_layout(void) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 5);
    gtk_style_context_add_class(gtk_widget_get_style_context(box), "carte-layout");
    gtk_widget_set_size_request(box, 152, 86);
    return box;
}

static void sur_assist_activer(GtkListBox *box, GtkListBoxRow *row, gpointer data) {
    (void)box;
    (void)data;
    if (!row || g_choisi) return;
    int idx = gtk_list_box_row_get_index(row);
    if (idx >= 0 && idx < g_ncands) {
        printf("%s\t%s\n", g_cands[idx].wid, g_cands[idx].titre);
        fflush(stdout);
        g_choisi = 1;
        gtk_main_quit();
    }
}

static gboolean sur_touche_assist(GtkWidget *w, GdkEventKey *ev, gpointer data) {
    (void)w;
    (void)data;
    if (ev->keyval == GDK_KEY_Escape || ev->keyval == GDK_KEY_Super_L || ev->keyval == GDK_KEY_Super_R) {
        gtk_main_quit();
        return TRUE;
    }
    if (ev->keyval == GDK_KEY_Return || ev->keyval == GDK_KEY_KP_Enter) {
        GtkListBoxRow *sel = gtk_list_box_get_selected_row(GTK_LIST_BOX(g_assist_list));
        if (!sel) sel = gtk_list_box_get_row_at_index(GTK_LIST_BOX(g_assist_list), 0);
        sur_assist_activer(GTK_LIST_BOX(g_assist_list), sel, NULL);
        return TRUE;
    }
    if ((ev->keyval == GDK_KEY_Down || ev->keyval == GDK_KEY_Up) && g_ncands > 0) {
        GtkListBoxRow *sel = gtk_list_box_get_selected_row(GTK_LIST_BOX(g_assist_list));
        int cur = sel ? gtk_list_box_row_get_index(sel) : 0;
        int nxt = (cur + (ev->keyval == GDK_KEY_Down ? 1 : -1) + g_ncands) % g_ncands;
        GtkListBoxRow *r = gtk_list_box_get_row_at_index(GTK_LIST_BOX(g_assist_list), nxt);
        if (r) gtk_list_box_select_row(GTK_LIST_BOX(g_assist_list), r);
        return TRUE;
    }
    return FALSE;
}

static int mode_assistant(const char *nom_zone, int compose) {
    char *line = NULL;
    size_t cap = 0;
    ssize_t nread;
    while (g_ncands < MAX_CAND && (nread = getline(&line, &cap, stdin)) > 0) {
        while (nread > 0 && (line[nread - 1] == '\n' || line[nread - 1] == '\r')) line[--nread] = '\0';
        char *tab = strchr(line, '\t');
        if (!tab || tab == line) continue;
        *tab++ = '\0';
        g_cands[g_ncands].wid = strdup(line);
        g_cands[g_ncands].titre = strdup(*tab ? tab : line);
        g_ncands++;
    }
    free(line);
    if (g_ncands == 0) return 1;

    g_win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(g_win), g_fr ? "Assistant d'ancrage" : "Snap Assist");
    gtk_window_set_decorated(GTK_WINDOW(g_win), FALSE);
    gtk_window_set_resizable(GTK_WINDOW(g_win), FALSE);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(g_win), TRUE);
    gtk_window_set_skip_pager_hint(GTK_WINDOW(g_win), TRUE);
    gtk_window_set_keep_above(GTK_WINDOW(g_win), TRUE);
    gtk_window_set_type_hint(GTK_WINDOW(g_win), GDK_WINDOW_TYPE_HINT_UTILITY);
    gtk_widget_set_size_request(g_win, 440, -1);
    gtk_style_context_add_class(gtk_widget_get_style_context(g_win), "snap");
    if (compose) {
        gtk_style_context_add_class(gtk_widget_get_style_context(g_win), "compose");
        GdkVisual *vis = gdk_screen_get_rgba_visual(gtk_widget_get_screen(g_win));
        if (vis) gtk_widget_set_visual(g_win, vis);
    }

    GtkWidget *cadre = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_style_context_add_class(gtk_widget_get_style_context(cadre), "cadre");
    gtk_container_add(GTK_CONTAINER(g_win), cadre);

    char tbuf[160];
    snprintf(tbuf, sizeof tbuf, "%s  ·  %s",
             g_fr ? "Assistant d'ancrage" : "Snap Assist", nom_zone ? nom_zone : "");
    GtkWidget *lt = gtk_label_new(tbuf);
    gtk_label_set_xalign(GTK_LABEL(lt), 0.0);
    gtk_style_context_add_class(gtk_widget_get_style_context(lt), "titre");
    gtk_box_pack_start(GTK_BOX(cadre), lt, FALSE, FALSE, 0);

    GtkWidget *ls = gtk_label_new(g_fr ? "Choisis la fenêtre à placer dans cette zone (↵ Entrée · Échap : terminer)"
                                       : "Choose the window to snap here (↵ Enter · Esc: done)");
    gtk_label_set_xalign(GTK_LABEL(ls), 0.0);
    gtk_style_context_add_class(gtk_widget_get_style_context(ls), "sous");
    gtk_box_pack_start(GTK_BOX(cadre), ls, FALSE, FALSE, 0);

    g_assist_list = gtk_list_box_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(g_assist_list), "assist-list");
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(g_assist_list), GTK_SELECTION_SINGLE);
    for (int i = 0; i < g_ncands; i++) {
        GtkWidget *hb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
        GtkWidget *ic = gtk_image_new_from_icon_name("preferences-system-windows", GTK_ICON_SIZE_MENU);
        GtkWidget *lb = gtk_label_new(g_cands[i].titre);
        gtk_label_set_xalign(GTK_LABEL(lb), 0.0);
        gtk_label_set_ellipsize(GTK_LABEL(lb), PANGO_ELLIPSIZE_END);
        gtk_box_pack_start(GTK_BOX(hb), ic, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(hb), lb, TRUE, TRUE, 0);
        gtk_list_box_insert(GTK_LIST_BOX(g_assist_list), hb, -1);
    }
    g_signal_connect(g_assist_list, "row-activated", G_CALLBACK(sur_assist_activer), NULL);
    gtk_box_pack_start(GTK_BOX(cadre), g_assist_list, TRUE, TRUE, 0);

    g_signal_connect(g_win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    g_signal_connect(g_win, "key-press-event", G_CALLBACK(sur_touche_assist), NULL);
    g_signal_connect(g_win, "map-event", G_CALLBACK(sur_map), NULL);

    gtk_widget_show_all(g_win);
    GtkListBoxRow *first = gtk_list_box_get_row_at_index(GTK_LIST_BOX(g_assist_list), 0);
    if (first) gtk_list_box_select_row(GTK_LIST_BOX(g_assist_list), first);
    placer_haut_centre(g_win);
    gtk_main();
    return g_choisi ? 0 : 1;
}

int main(int argc, char **argv) {
    const char *assist_zone = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) {
            puts("linxos-snap [--choisir ZONE] : Snap Layouts visuels Windows 11 et Assistant d'ancrage (C/GTK3)");
            return 0;
        } else if (!strcmp(argv[i], "--choisir") && i + 1 < argc) {
            assist_zone = argv[++i];
        }
    }

    setenv("GDK_GL", "disable", 1);
    setenv("NO_AT_BRIDGE", "1", 1);
    g_set_prgname("linxos-snap");
    gtk_init(&argc, &argv);
    setlocale(LC_NUMERIC, "C");

    const char *env_s = getenv("LINXOS_SNAP_SOMBRE");
    g_sombre = env_s && (!strcmp(env_s, "1") || !strcmp(env_s, "true"));
    const char *lang = getenv("LANG");
    g_fr = (!lang || !strncmp(lang, "fr", 2));

    GdkScreen *def_scr = gdk_screen_get_default();
    int compose = def_scr && gdk_screen_is_composited(def_scr) && gdk_screen_get_rgba_visual(def_scr);
    appliquer_css(g_sombre);

    if (assist_zone) return mode_assistant(assist_zone, compose);

    g_win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(g_win), g_fr ? "Dispositions d'ancrage" : "Snap Layouts");
    gtk_window_set_decorated(GTK_WINDOW(g_win), FALSE);
    gtk_window_set_resizable(GTK_WINDOW(g_win), FALSE);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(g_win), TRUE);
    gtk_window_set_skip_pager_hint(GTK_WINDOW(g_win), TRUE);
    gtk_window_set_keep_above(GTK_WINDOW(g_win), TRUE);
    gtk_window_set_type_hint(GTK_WINDOW(g_win), GDK_WINDOW_TYPE_HINT_UTILITY);
    gtk_widget_set_size_request(g_win, 520, -1);
    gtk_style_context_add_class(gtk_widget_get_style_context(g_win), "snap");
    if (compose) {
        gtk_style_context_add_class(gtk_widget_get_style_context(g_win), "compose");
        GdkVisual *vis = gdk_screen_get_rgba_visual(gtk_widget_get_screen(g_win));
        if (vis) gtk_widget_set_visual(g_win, vis);
    }

    GtkWidget *cadre = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_style_context_add_class(gtk_widget_get_style_context(cadre), "cadre");
    gtk_container_add(GTK_CONTAINER(g_win), cadre);

    /* En-tête + champ de filtre clavier rapide */
    GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *lt = gtk_label_new(g_fr ? "Ancrer la fenêtre" : "Snap Layouts");
    gtk_style_context_add_class(gtk_widget_get_style_context(lt), "titre");
    gtk_box_pack_start(GTK_BOX(top), lt, FALSE, FALSE, 0);

    g_entry = gtk_entry_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(g_entry), "snap-in");
    gtk_entry_set_placeholder_text(GTK_ENTRY(g_entry),
        g_fr ? "Cliquer ou taper (ex. droite, tiers, focus)…" : "Click or type (e.g. right, third, focus)…");
    g_signal_connect(g_entry, "changed", G_CALLBACK(sur_filtre), NULL);
    g_signal_connect(g_entry, "activate", G_CALLBACK(sur_valider_entree), NULL);
    g_signal_connect(g_entry, "key-press-event", G_CALLBACK(sur_touche_snap), NULL);
    gtk_box_pack_end(GTK_BOX(top), g_entry, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(cadre), top, FALSE, FALSE, 0);

    /* Grille 3x2 des 6 schémas visuels Windows 11 */
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
    gtk_grid_set_column_homogeneous(GTK_GRID(grid), TRUE);

    /* 1. [ 50% | 50% ] */
    {
        GtkWidget *c = creer_carte_layout();
        GtkWidget *b1 = enregistrer_zone("gauche", "Moitié gauche", "Left half", "moitie gauche left half", 66, 70, NULL, 0);
        GtkWidget *b2 = enregistrer_zone("droite", "Moitié droite", "Right half", "moitie droite right half", 66, 70, NULL, 0);
        gtk_box_pack_start(GTK_BOX(c), b1, TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(c), b2, TRUE, TRUE, 0);
        gtk_grid_attach(GTK_GRID(grid), c, 0, 0, 1, 1);
    }
    /* 2. [ 66% | 33% ] */
    {
        GtkWidget *c = creer_carte_layout();
        GtkWidget *b1 = enregistrer_zone("deux-tiers-gauche", "Deux tiers à gauche", "Left two-thirds", "deux tiers gauche 66", 90, 70, NULL, 0);
        GtkWidget *b2 = enregistrer_zone("tiers-droite", "Tiers droit", "Right third", "tiers droit droite 33", 42, 70, NULL, 0);
        gtk_box_pack_start(GTK_BOX(c), b1, TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(c), b2, FALSE, FALSE, 0);
        gtk_grid_attach(GTK_GRID(grid), c, 1, 0, 1, 1);
    }
    /* 3. [ 33% | 33% | 33% ] */
    {
        GtkWidget *c = creer_carte_layout();
        GtkWidget *b1 = enregistrer_zone("tiers-gauche", "Tiers gauche", "Left third", "tiers gauche", 42, 70, NULL, 0);
        GtkWidget *b2 = enregistrer_zone("tiers-centre", "Tiers central", "Center third", "tiers central centre middle", 42, 70, NULL, 0);
        GtkWidget *b3 = enregistrer_zone("tiers-droite", "Tiers droit", "Right third", "tiers droit droite", 42, 70, NULL, 0);
        gtk_box_pack_start(GTK_BOX(c), b1, TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(c), b2, TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(c), b3, TRUE, TRUE, 0);
        gtk_grid_attach(GTK_GRID(grid), c, 2, 0, 1, 1);
    }
    /* 4. [ 50% | 25% / 25% ] */
    {
        GtkWidget *c = creer_carte_layout();
        GtkWidget *b1 = enregistrer_zone("gauche", "Moitié gauche", "Left half", "gauche principal", 66, 70, NULL, 0);
        GtkWidget *col = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
        GtkWidget *b2 = enregistrer_zone("haut-droite", "Quart en haut à droite", "Top-right quarter", "quart haut droite top right", 66, 32, NULL, 0);
        GtkWidget *b3 = enregistrer_zone("bas-droite", "Quart en bas à droite", "Bottom-right quarter", "quart bas droite bottom right", 66, 32, NULL, 0);
        gtk_box_pack_start(GTK_BOX(col), b2, TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(col), b3, TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(c), b1, TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(c), col, TRUE, TRUE, 0);
        gtk_grid_attach(GTK_GRID(grid), c, 0, 1, 1, 1);
    }
    /* 5. [ 25%/25% | 25%/25% ] */
    {
        GtkWidget *c = creer_carte_layout();
        GtkWidget *cl = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
        GtkWidget *cr = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
        gtk_box_pack_start(GTK_BOX(cl), enregistrer_zone("haut-gauche", "Quart en haut à gauche", "Top-left quarter", "quart haut gauche top left", 66, 32, NULL, 0), TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(cl), enregistrer_zone("bas-gauche", "Quart en bas à gauche", "Bottom-left quarter", "quart bas gauche bottom left", 66, 32, NULL, 0), TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(cr), enregistrer_zone("haut-droite", "Quart en haut à droite", "Top-right quarter", "quart haut droite", 66, 32, NULL, 0), TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(cr), enregistrer_zone("bas-droite", "Quart en bas à droite", "Bottom-right quarter", "quart bas droite", 66, 32, NULL, 0), TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(c), cl, TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(c), cr, TRUE, TRUE, 0);
        gtk_grid_attach(GTK_GRID(grid), c, 1, 1, 1, 1);
    }
    /* 6. [ 50% / 50% ] (Haut / Bas) */
    {
        GtkWidget *c = creer_carte_layout();
        GtkWidget *col = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
        gtk_box_pack_start(GTK_BOX(col), enregistrer_zone("haut", "Moitié haute", "Top half", "moitie haute top", 136, 32, NULL, 0), TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(col), enregistrer_zone("bas", "Moitié basse", "Bottom half", "moitie basse bottom", 136, 32, NULL, 0), TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(c), col, TRUE, TRUE, 0);
        gtk_grid_attach(GTK_GRID(grid), c, 2, 1, 1, 1);
    }
    gtk_box_pack_start(GTK_BOX(cadre), grid, FALSE, FALSE, 0);

    /* Bandeau d'actions rapides */
    GtkWidget *pills = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_set_homogeneous(GTK_BOX(pills), TRUE);
    gtk_box_pack_start(GTK_BOX(pills), enregistrer_zone("focus", "Mode focus (74 %)", "Focus mode (74%)", "focus 74 centre", 0, 0, g_fr ? "Focus 74 %" : "Focus 74%", 1), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(pills), enregistrer_zone("plein", "Agrandir", "Maximize", "agrandir plein ecran max", 0, 0, g_fr ? "Agrandir" : "Maximize", 1), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(pills), enregistrer_zone("centre", "Au centre", "Center", "au centre center", 0, 0, g_fr ? "Centrer" : "Center", 1), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(pills), enregistrer_zone("grille", "Grille (toutes)", "Grid (all)", "grille grid toutes", 0, 0, g_fr ? "Grille" : "Grid", 1), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(pills), enregistrer_zone("colonnes", "Colonnes (toutes)", "Columns (all)", "colonnes columns toutes", 0, 0, g_fr ? "Colonnes" : "Columns", 1), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(pills), enregistrer_zone("libre", "Taille d'origine", "Original size", "libre taille origine reset", 0, 0, g_fr ? "Origine" : "Reset", 1), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(cadre), pills, FALSE, FALSE, 0);

    g_status = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(g_status), 0.0);
    gtk_style_context_add_class(gtk_widget_get_style_context(g_status), "statut");
    gtk_box_pack_start(GTK_BOX(cadre), g_status, FALSE, FALSE, 0);
    maj_surbrillance(0);

    g_signal_connect(g_win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    g_signal_connect(g_win, "key-press-event", G_CALLBACK(sur_touche_snap), NULL);
    g_signal_connect(g_win, "map-event", G_CALLBACK(sur_map), NULL);

    gtk_widget_show_all(g_win);
    placer_haut_centre(g_win);
    gtk_widget_grab_focus(g_entry);
    gtk_main();
    return g_choisi ? 0 : 1;
}
