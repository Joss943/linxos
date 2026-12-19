/* Lynx OS : Vue des tâches Windows 11 (Win+Tab) et Mission Control macOS Tahoe (Ctrl+Haut)
 * natifs C / GTK3.
 *
 * Modes :
 *   linxos-vue --windows   cartes visuelles des fenêtres ouvertes + bande des bureaux virtuels en bas
 *   linxos-vue --macos     bande des Spaces (bureaux) en haut + cartes visuelles des fenêtres dessous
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

#define MAX_WINS 64

typedef struct {
    char *wid;
    char *cls;
    int desk;
    char *titre;
    char *norm;
} WinItem;

static WinItem g_wins[MAX_WINS];
static int g_nwins = 0;
static int g_nb_desks = 1;
static int g_cur_desk = 0;

static int g_fr = 1;
static int g_sombre = 0;
static int g_macos = 0;

static GtkWidget *g_win = NULL;
static GtkWidget *g_entry = NULL;
static GtkWidget *g_grid_box = NULL;
static char *g_first_wid = NULL;

static void lancer_async(const char *const argv[]) {
    g_spawn_async(NULL, (gchar **)argv, NULL,
                  G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL,
                  NULL, NULL, NULL, NULL);
}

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

static const char *icone_pour_classe(const char *cls) {
    if (!cls || !*cls) return "preferences-system-windows";
    if (strcasestr(cls, "thunar")) return "system-file-manager";
    if (strcasestr(cls, "mousepad")) return "org.xfce.mousepad";
    if (strcasestr(cls, "terminal")) return "utilities-terminal";
    if (strcasestr(cls, "brave")) return "brave-browser";
    if (strcasestr(cls, "firefox")) return "firefox";
    if (strcasestr(cls, "wordcraft")) return "wordcraft";
    if (strcasestr(cls, "gridcraft")) return "gridcraft";
    if (strcasestr(cls, "deckcraft")) return "deckcraft";
    if (strcasestr(cls, "mpv")) return "mpv";
    if (strcasestr(cls, "ristretto")) return "org.xfce.ristretto";
    if (strcasestr(cls, "atril")) return "atril";
    if (strcasestr(cls, "gparted")) return "gparted";
    if (strcasestr(cls, "linxos-taches")) return "utilities-system-monitor";
    if (strcasestr(cls, "centre-expert") || strcasestr(cls, "settings") || strcasestr(cls, "parametres"))
        return "preferences-system";
    return cls;
}

static GtkWidget *charger_icone(const char *cls, int taille) {
    GtkIconTheme *theme = gtk_icon_theme_get_default();
    const char *nom = icone_pour_classe(cls);
    GdkPixbuf *pb = gtk_icon_theme_load_icon(theme, nom, taille, GTK_ICON_LOOKUP_FORCE_SIZE, NULL);
    if (!pb && cls && *cls) {
        char *low = normaliser(cls);
        pb = gtk_icon_theme_load_icon(theme, low, taille, GTK_ICON_LOOKUP_FORCE_SIZE, NULL);
        free(low);
    }
    if (!pb) pb = gtk_icon_theme_load_icon(theme, "preferences-system-windows", taille, GTK_ICON_LOOKUP_FORCE_SIZE, NULL);
    if (!pb) pb = gtk_icon_theme_load_icon(theme, "application-x-executable", taille, GTK_ICON_LOOKUP_FORCE_SIZE, NULL);
    GtkWidget *img;
    if (pb) {
        img = gtk_image_new_from_pixbuf(pb);
        g_object_unref(pb);
    } else {
        img = gtk_image_new_from_icon_name("preferences-system-windows", GTK_ICON_SIZE_DND);
        gtk_image_set_pixel_size(GTK_IMAGE(img), taille);
    }
    return img;
}

static void charger_fenetres(void) {
    FILE *fp = popen("/usr/bin/linxos-ancrage toutes-fenetres 2>/dev/null", "r");
    if (!fp) return;
    char *line = NULL;
    size_t cap = 0;
    ssize_t nread;
    while (g_nwins < MAX_WINS && (nread = getline(&line, &cap, fp)) > 0) {
        while (nread > 0 && (line[nread - 1] == '\n' || line[nread - 1] == '\r')) line[--nread] = '\0';
        char *p1 = strchr(line, '\t');
        if (!p1) continue;
        *p1++ = '\0';
        char *p2 = strchr(p1, '\t');
        if (!p2) continue;
        *p2++ = '\0';
        char *p3 = strchr(p2, '\t');
        if (!p3) continue;
        *p3++ = '\0';
        if (!*line) continue;
        g_wins[g_nwins].wid = strdup(line);
        g_wins[g_nwins].cls = strdup(p1);
        g_wins[g_nwins].desk = atoi(p2);
        g_wins[g_nwins].titre = strdup(*p3 ? p3 : p1);
        char comb[512];
        snprintf(comb, sizeof comb, "%s %s", g_wins[g_nwins].cls, g_wins[g_nwins].titre);
        g_wins[g_nwins].norm = normaliser(comb);
        g_nwins++;
    }
    free(line);
    pclose(fp);
}

static int lire_int_cmd(const char *cmd, int defaut) {
    FILE *fp = popen(cmd, "r");
    if (!fp) return defaut;
    char buf[64] = "";
    if (!fgets(buf, sizeof buf, fp)) { pclose(fp); return defaut; }
    pclose(fp);
    int v = atoi(buf);
    return v >= 0 ? v : defaut;
}

static void sur_activer_fenetre(GtkWidget *w, gpointer data) {
    (void)w;
    const char *wid = (const char *)data;
    if (wid && *wid) {
        const char *c[] = {"/usr/bin/linxos-ancrage", "activer", wid, NULL};
        lancer_async(c);
    }
    gtk_main_quit();
}

static void sur_changer_bureau(GtkWidget *w, gpointer data) {
    (void)w;
    int idx = GPOINTER_TO_INT(data);
    char num[16];
    snprintf(num, sizeof num, "%d", idx);
    const char *c[] = {"/usr/bin/linxos-ancrage", "bureau", num, NULL};
    lancer_async(c);
    gtk_main_quit();
}

static void sur_ajouter_bureau(GtkWidget *w, gpointer data) {
    (void)w;
    (void)data;
    const char *c[] = {"/usr/bin/linxos-bureaux", "ajouter", NULL};
    lancer_async(c);
    gtk_main_quit();
}

static void sur_fermer_bureau(GtkWidget *w, gpointer data) {
    (void)w;
    (void)data;
    const char *c[] = {"/usr/bin/linxos-bureaux", "fermer", NULL};
    lancer_async(c);
    gtk_main_quit();
}

static void reconstruire_fenetres(const char *filtre_brut) {
    GList *ch = gtk_container_get_children(GTK_CONTAINER(g_grid_box));
    for (GList *it = ch; it; it = it->next) gtk_widget_destroy(GTK_WIDGET(it->data));
    g_list_free(ch);
    free(g_first_wid);
    g_first_wid = NULL;

    char *qn = normaliser(filtre_brut ? filtre_brut : "");
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 10);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
    gtk_grid_set_column_homogeneous(GTK_GRID(grid), TRUE);

    int col = 0, row = 0, nb = 0;
    for (int i = 0; i < g_nwins; i++) {
        if (*qn && !strstr(g_wins[i].norm, qn)) continue;
        if (!g_first_wid) g_first_wid = strdup(g_wins[i].wid);

        GtkWidget *btn = gtk_button_new();
        gtk_style_context_add_class(gtk_widget_get_style_context(btn), "win-card");
        if (nb == 0) gtk_style_context_add_class(gtk_widget_get_style_context(btn), "premiere");
        gtk_widget_set_hexpand(btn, TRUE);
        gtk_widget_set_tooltip_text(btn, g_wins[i].titre);

        GtkWidget *vb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
        GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
        GtkWidget *ic = charger_icone(g_wins[i].cls, 32);
        gtk_box_pack_start(GTK_BOX(top), ic, FALSE, FALSE, 0);

        GtkWidget *meta = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
        GtkWidget *lt = gtk_label_new(g_wins[i].titre);
        gtk_label_set_xalign(GTK_LABEL(lt), 0.0);
        gtk_label_set_line_wrap(GTK_LABEL(lt), TRUE);
        gtk_label_set_lines(GTK_LABEL(lt), 2);
        gtk_label_set_ellipsize(GTK_LABEL(lt), PANGO_ELLIPSIZE_END);
        gtk_label_set_max_width_chars(GTK_LABEL(lt), 24);
        gtk_style_context_add_class(gtk_widget_get_style_context(lt), "win-titre");
        gtk_box_pack_start(GTK_BOX(meta), lt, FALSE, FALSE, 0);

        char tag[64];
        if (g_wins[i].desk >= 0)
            snprintf(tag, sizeof tag, "%s %d  ·  %s", g_fr ? "Bureau" : "Desktop", g_wins[i].desk + 1, g_wins[i].cls);
        else
            snprintf(tag, sizeof tag, "%s", g_wins[i].cls);
        GtkWidget *ls = gtk_label_new(tag);
        gtk_label_set_xalign(GTK_LABEL(ls), 0.0);
        gtk_label_set_ellipsize(GTK_LABEL(ls), PANGO_ELLIPSIZE_END);
        gtk_style_context_add_class(gtk_widget_get_style_context(ls), "win-sous");
        gtk_box_pack_start(GTK_BOX(meta), ls, FALSE, FALSE, 0);

        gtk_box_pack_start(GTK_BOX(top), meta, TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(vb), top, TRUE, TRUE, 0);
        gtk_container_add(GTK_CONTAINER(btn), vb);
        g_signal_connect(btn, "clicked", G_CALLBACK(sur_activer_fenetre), g_wins[i].wid);

        gtk_grid_attach(GTK_GRID(grid), btn, col, row, 1, 1);
        col++;
        if (col >= 3) { col = 0; row++; }
        nb++;
    }
    free(qn);

    if (nb == 0) {
        GtkWidget *vide = gtk_label_new(g_fr ? "Aucune fenêtre ouverte" : "No open windows");
        gtk_style_context_add_class(gtk_widget_get_style_context(vide), "vide-txt");
        gtk_box_pack_start(GTK_BOX(g_grid_box), vide, TRUE, TRUE, 0);
    } else {
        gtk_box_pack_start(GTK_BOX(g_grid_box), grid, FALSE, FALSE, 0);
    }
    gtk_widget_show_all(g_grid_box);
}

static void sur_filtre(GtkEditable *ed, gpointer data) {
    (void)data;
    reconstruire_fenetres(gtk_entry_get_text(GTK_ENTRY(ed)));
}

static void sur_valider(GtkEntry *ed, gpointer data) {
    (void)ed;
    (void)data;
    if (g_first_wid && *g_first_wid) {
        sur_activer_fenetre(NULL, g_first_wid);
    } else {
        gtk_main_quit();
    }
}

static gboolean sur_touche(GtkWidget *w, GdkEventKey *ev, gpointer data) {
    (void)w;
    (void)data;
    if (ev->keyval == GDK_KEY_Escape || ev->keyval == GDK_KEY_Super_L || ev->keyval == GDK_KEY_Super_R) {
        gtk_main_quit();
        return TRUE;
    }
    if (ev->state & GDK_MOD1_MASK) {
        if (ev->keyval == GDK_KEY_1) { sur_ajouter_bureau(NULL, NULL); return TRUE; }
        if (ev->keyval == GDK_KEY_2 && g_nb_desks > 1) { sur_fermer_bureau(NULL, NULL); return TRUE; }
    }
    return FALSE;
}

static void placer_centre(GtkWidget *win) {
    GdkDisplay *disp = gdk_display_get_default();
    GdkMonitor *mon = gdk_display_get_primary_monitor(disp);
    if (!mon) mon = gdk_display_get_monitor(disp, 0);
    if (!mon) return;
    GdkRectangle geo;
    gdk_monitor_get_workarea(mon, &geo);
    if (geo.width <= 0 || geo.height <= 0) gdk_monitor_get_geometry(mon, &geo);
    int w = 0, h = 0;
    gtk_window_get_size(GTK_WINDOW(win), &w, &h);
    if (w < 820) w = 820;
    int x = geo.x + (geo.width - w) / 2;
    int y = geo.y + (geo.height - h) / 2;
    if (g_macos) y = geo.y + (int)(geo.height * 0.14);
    if (x < geo.x + 8) x = geo.x + 8;
    if (y < geo.y + 12) y = geo.y + 12;
    gtk_window_move(GTK_WINDOW(win), x, y);
    malloc_trim(0);
}

static gboolean recentrer_differe(gpointer data) {
    GtkWidget *win = GTK_WIDGET(data);
    if (win && gtk_widget_get_visible(win)) placer_centre(win);
    return G_SOURCE_REMOVE;
}

static gboolean sur_map(GtkWidget *win, GdkEvent *ev, gpointer data) {
    (void)ev;
    (void)data;
    placer_centre(win);
    g_timeout_add(35, recentrer_differe, win);
    gtk_window_present(GTK_WINDOW(win));
    if (g_entry) gtk_widget_grab_focus(g_entry);
    return FALSE;
}

static GtkWidget *construire_bande_bureaux(void) {
    GtkWidget *wrap = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(wrap), "bande-bureaux");

    GtkWidget *hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    char tbuf[96];
    snprintf(tbuf, sizeof tbuf, "%s  ·  %d / %d",
             g_macos ? (g_fr ? "Espaces (Spaces)" : "Spaces") : (g_fr ? "Bureaux virtuels" : "Virtual desktops"),
             g_cur_desk + 1, g_nb_desks);
    GtkWidget *lt = gtk_label_new(tbuf);
    gtk_style_context_add_class(gtk_widget_get_style_context(lt), "sec-titre");
    gtk_box_pack_start(GTK_BOX(hdr), lt, FALSE, FALSE, 0);

    if (g_nb_desks > 1) {
        GtkWidget *b_del = gtk_button_new_with_label(g_fr ? "− Fermer le dernier" : "− Remove last");
        gtk_style_context_add_class(gtk_widget_get_style_context(b_del), "pill-btn");
        g_signal_connect(b_del, "clicked", G_CALLBACK(sur_fermer_bureau), NULL);
        gtk_box_pack_end(GTK_BOX(hdr), b_del, FALSE, FALSE, 0);
    }

    GtkWidget *b_add = gtk_button_new_with_label(g_fr ? "+ Nouveau bureau" : "+ New desktop");
    gtk_style_context_add_class(gtk_widget_get_style_context(b_add), "pill-btn");
    g_signal_connect(b_add, "clicked", G_CALLBACK(sur_ajouter_bureau), NULL);
    gtk_box_pack_end(GTK_BOX(hdr), b_add, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(wrap), hdr, FALSE, FALSE, 0);

    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    int max_b = g_nb_desks < 6 ? g_nb_desks : 6;
    for (int i = 0; i < max_b; i++) {
        int nb_w = 0;
        for (int k = 0; k < g_nwins; k++) if (g_wins[k].desk == i) nb_w++;
        GtkWidget *b = gtk_button_new();
        gtk_style_context_add_class(gtk_widget_get_style_context(b), "desk-card");
        if (i == g_cur_desk) gtk_style_context_add_class(gtk_widget_get_style_context(b), "actif");
        gtk_widget_set_size_request(b, 134, 58);

        GtkWidget *vb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
        gtk_widget_set_valign(vb, GTK_ALIGN_CENTER);
        char l1[48], l2[48];
        snprintf(l1, sizeof l1, "%s %d%s", g_fr ? "Bureau" : "Desktop", i + 1,
                 i == g_cur_desk ? (g_fr ? "  ●" : "  ●") : "");
        if (nb_w == 0) snprintf(l2, sizeof l2, "%s", g_fr ? "Vide" : "Empty");
        else if (nb_w == 1) snprintf(l2, sizeof l2, "%s", g_fr ? "1 fenêtre" : "1 window");
        else snprintf(l2, sizeof l2, "%d %s", nb_w, g_fr ? "fenêtres" : "windows");

        GtkWidget *lb1 = gtk_label_new(l1);
        gtk_label_set_xalign(GTK_LABEL(lb1), 0.0);
        gtk_style_context_add_class(gtk_widget_get_style_context(lb1), "desk-nom");
        GtkWidget *lb2 = gtk_label_new(l2);
        gtk_label_set_xalign(GTK_LABEL(lb2), 0.0);
        gtk_style_context_add_class(gtk_widget_get_style_context(lb2), "desk-nb");
        gtk_box_pack_start(GTK_BOX(vb), lb1, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(vb), lb2, FALSE, FALSE, 0);
        gtk_container_add(GTK_CONTAINER(b), vb);
        g_signal_connect(b, "clicked", G_CALLBACK(sur_changer_bureau), GINT_TO_POINTER(i));
        gtk_box_pack_start(GTK_BOX(row), b, FALSE, FALSE, 0);
    }
    gtk_box_pack_start(GTK_BOX(wrap), row, FALSE, FALSE, 0);
    return wrap;
}

static void appliquer_css(int sombre, int macos) {
    const char *rad = macos ? "16px" : "12px";
    const char *acc = macos ? (sombre ? "#0a84ff" : "#007aff") : (sombre ? "#4cc2ff" : "#0067c0");
    char css[4096];
    if (sombre) {
        snprintf(css, sizeof css,
            "window.vue { background-color: #1e1f26; color: #f3f3f7; font-family: Inter, sans-serif; }\n"
            "window.vue.compose { background-color: transparent; }\n"
            ".cadre { background-color: rgba(30, 31, 38, 0.98); border: 1px solid rgba(255,255,255,0.15); border-radius: 0px; }\n"
            "window.vue.compose .cadre { border-radius: %s; }\n"
            ".zone-pad { padding: 18px 22px 16px 22px; }\n"
            ".titre { font-size: 15px; font-weight: 600; color: #ffffff; }\n"
            ".sec-titre { font-size: 12px; font-weight: 600; color: #a8acb8; }\n"
            "entry.vue-in { background: #2b2c36; color: #f3f3f7; border: 1px solid rgba(255,255,255,0.12); border-bottom: 2px solid %s; border-radius: 9px; padding: 6px 12px; font-size: 12.5px; box-shadow: none; }\n"
            "button.pill-btn { background: rgba(255,255,255,0.08); border: 1px solid rgba(255,255,255,0.12); border-radius: 7px; padding: 4px 10px; font-size: 11.5px; color: #ececf4; box-shadow: none; background-image: none; }\n"
            "button.pill-btn:hover { background: rgba(255,255,255,0.15); }\n"
            "button.win-card { background: rgba(255,255,255,0.06); border: 1px solid rgba(255,255,255,0.10); border-radius: 10px; padding: 12px; min-height: 76px; color: #f3f3f7; box-shadow: none; background-image: none; }\n"
            "button.win-card.premiere { border-color: %s; background: rgba(76,194,255,0.14); }\n"
            "button.win-card:hover { background: rgba(255,255,255,0.12); border-color: %s; }\n"
            ".win-titre { font-size: 12.5px; font-weight: 600; color: #ffffff; }\n"
            ".win-sous { font-size: 10.5px; color: #9ea2b2; }\n"
            ".bande-bureaux { background: rgba(20, 21, 27, 0.96); border-top: 1px solid rgba(255,255,255,0.08); border-bottom: 1px solid rgba(255,255,255,0.08); padding: 12px 22px 14px 22px; }\n"
            "window.vue.compose .bande-haut { border-top: none; border-radius: 15px 15px 0 0; }\n"
            "window.vue.compose .bande-bas { border-bottom: none; border-radius: 0 0 11px 11px; }\n"
            "button.desk-card { background: rgba(255,255,255,0.06); border: 1px solid rgba(255,255,255,0.12); border-radius: 9px; padding: 8px 12px; color: #f3f3f7; box-shadow: none; background-image: none; }\n"
            "button.desk-card.actif { border: 2px solid %s; background: rgba(10,132,255,0.20); }\n"
            "button.desk-card:hover { background: rgba(255,255,255,0.12); }\n"
            ".desk-nom { font-size: 12px; font-weight: 600; color: #ffffff; }\n"
            ".desk-nb { font-size: 10.5px; color: #a4a8b8; }\n"
            ".vide-txt { font-size: 13px; color: #9ea2b2; padding: 48px 12px; }\n",
            rad, acc, acc, acc, acc);
    } else {
        snprintf(css, sizeof css,
            "window.vue { background-color: #f3f5fa; color: #1b1b1f; font-family: Inter, sans-serif; }\n"
            "window.vue.compose { background-color: transparent; }\n"
            ".cadre { background-color: rgba(244, 246, 251, 0.98); border: 1px solid rgba(0,0,0,0.13); border-radius: 0px; }\n"
            "window.vue.compose .cadre { border-radius: %s; }\n"
            ".zone-pad { padding: 18px 22px 16px 22px; }\n"
            ".titre { font-size: 15px; font-weight: 600; color: #1b1b1f; }\n"
            ".sec-titre { font-size: 12px; font-weight: 600; color: #5e6270; }\n"
            "entry.vue-in { background: #ffffff; color: #1b1b1f; border: 1px solid rgba(0,0,0,0.12); border-bottom: 2px solid %s; border-radius: 9px; padding: 6px 12px; font-size: 12.5px; box-shadow: none; }\n"
            "button.pill-btn { background: #ffffff; border: 1px solid rgba(0,0,0,0.11); border-radius: 7px; padding: 4px 10px; font-size: 11.5px; color: #1b1b1f; box-shadow: none; background-image: none; }\n"
            "button.pill-btn:hover { background: #e9edf5; }\n"
            "button.win-card { background: #ffffff; border: 1px solid rgba(0,0,0,0.09); border-radius: 10px; padding: 12px; min-height: 76px; color: #1b1b1f; box-shadow: none; background-image: none; }\n"
            "button.win-card.premiere { border-color: %s; background: rgba(0,103,192,0.09); }\n"
            "button.win-card:hover { background: #edf2fb; border-color: %s; }\n"
            ".win-titre { font-size: 12.5px; font-weight: 600; color: #1b1b1f; }\n"
            ".win-sous { font-size: 10.5px; color: #5e6270; }\n"
            ".bande-bureaux { background: rgba(233, 237, 245, 0.96); border-top: 1px solid rgba(0,0,0,0.08); border-bottom: 1px solid rgba(0,0,0,0.08); padding: 12px 22px 14px 22px; }\n"
            "window.vue.compose .bande-haut { border-top: none; border-radius: 15px 15px 0 0; }\n"
            "window.vue.compose .bande-bas { border-bottom: none; border-radius: 0 0 11px 11px; }\n"
            "button.desk-card { background: #ffffff; border: 1px solid rgba(0,0,0,0.10); border-radius: 9px; padding: 8px 12px; color: #1b1b1f; box-shadow: none; background-image: none; }\n"
            "button.desk-card.actif { border: 2px solid %s; background: rgba(0,122,255,0.10); }\n"
            "button.desk-card:hover { background: #eef3fb; }\n"
            ".desk-nom { font-size: 12px; font-weight: 600; color: #1b1b1f; }\n"
            ".desk-nb { font-size: 10.5px; color: #5e6270; }\n"
            ".vide-txt { font-size: 13px; color: #5e6270; padding: 48px 12px; }\n",
            rad, acc, acc, acc, acc);
    }

    GtkCssProvider *prov = gtk_css_provider_new();
    gtk_css_provider_load_from_data(prov, css, -1, NULL);
    gtk_style_context_add_provider_for_screen(
        gdk_screen_get_default(), GTK_STYLE_PROVIDER(prov),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(prov);
}

int main(int argc, char **argv) {
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) {
            puts("linxos-vue [--windows | --macos] : Vue des tâches Windows 11 et Mission Control macOS Tahoe (C/GTK3)");
            return 0;
        } else if (!strcmp(argv[i], "--macos")) {
            g_macos = 1;
        } else if (!strcmp(argv[i], "--windows")) {
            g_macos = 0;
        }
    }

    setenv("GDK_GL", "disable", 1);
    setenv("NO_AT_BRIDGE", "1", 1);
    g_set_prgname("linxos-vue");
    gtk_init(&argc, &argv);
    setlocale(LC_NUMERIC, "C");

    const char *env_s = getenv("LINXOS_VUE_SOMBRE");
    g_sombre = env_s && (!strcmp(env_s, "1") || !strcmp(env_s, "true"));
    const char *lang = getenv("LANG");
    g_fr = (!lang || !strncmp(lang, "fr", 2));

    g_nb_desks = lire_int_cmd("xfconf-query -c xfwm4 -p /general/workspace_count 2>/dev/null", 1);
    if (g_nb_desks < 1) g_nb_desks = 1;
    g_cur_desk = lire_int_cmd("/usr/bin/linxos-ancrage bureau-courant 2>/dev/null", 0);
    if (g_cur_desk < 0 || g_cur_desk >= g_nb_desks) g_cur_desk = 0;
    charger_fenetres();

    GdkScreen *def_scr = gdk_screen_get_default();
    int compose = def_scr && gdk_screen_is_composited(def_scr) && gdk_screen_get_rgba_visual(def_scr);
    appliquer_css(g_sombre, g_macos);

    g_win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(g_win), g_macos ? "Mission Control" : (g_fr ? "Vue des tâches" : "Task View"));
    gtk_window_set_decorated(GTK_WINDOW(g_win), FALSE);
    gtk_window_set_resizable(GTK_WINDOW(g_win), FALSE);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(g_win), TRUE);
    gtk_window_set_skip_pager_hint(GTK_WINDOW(g_win), TRUE);
    gtk_window_set_keep_above(GTK_WINDOW(g_win), TRUE);
    gtk_window_set_type_hint(GTK_WINDOW(g_win), GDK_WINDOW_TYPE_HINT_UTILITY);
    gtk_window_set_position(GTK_WINDOW(g_win), GTK_WIN_POS_CENTER);
    gtk_widget_set_size_request(g_win, 820, -1);
    gtk_style_context_add_class(gtk_widget_get_style_context(g_win), "vue");
    if (compose) {
        gtk_style_context_add_class(gtk_widget_get_style_context(g_win), "compose");
        GdkVisual *vis = gdk_screen_get_rgba_visual(gtk_widget_get_screen(g_win));
        if (vis) gtk_widget_set_visual(g_win, vis);
    }

    GtkWidget *cadre = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(cadre), "cadre");
    gtk_container_add(GTK_CONTAINER(g_win), cadre);

    GtkWidget *bande = construire_bande_bureaux();
    gtk_style_context_add_class(gtk_widget_get_style_context(bande), g_macos ? "bande-haut" : "bande-bas");

    /* Sur macOS Mission Control : Spaces en haut, fenêtres dessous */
    if (g_macos) gtk_box_pack_start(GTK_BOX(cadre), bande, FALSE, FALSE, 0);

    GtkWidget *corps = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_style_context_add_class(gtk_widget_get_style_context(corps), "zone-pad");
    gtk_box_pack_start(GTK_BOX(cadre), corps, TRUE, TRUE, 0);

    GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget *lt = gtk_label_new(g_macos ? "Mission Control" : (g_fr ? "Vue des tâches" : "Task View"));
    gtk_style_context_add_class(gtk_widget_get_style_context(lt), "titre");
    gtk_box_pack_start(GTK_BOX(top), lt, FALSE, FALSE, 0);

    g_entry = gtk_entry_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(g_entry), "vue-in");
    gtk_entry_set_placeholder_text(GTK_ENTRY(g_entry),
        g_fr ? "Filtrer les fenêtres ouvertes…" : "Filter open windows…");
    g_signal_connect(g_entry, "changed", G_CALLBACK(sur_filtre), NULL);
    g_signal_connect(g_entry, "activate", G_CALLBACK(sur_valider), NULL);
    g_signal_connect(g_entry, "key-press-event", G_CALLBACK(sur_touche), NULL);
    gtk_box_pack_end(GTK_BOX(top), g_entry, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(corps), top, FALSE, FALSE, 0);

    GtkWidget *scr = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scr), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(scr), 184);
    gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(scr), 310);
    gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(scr), TRUE);

    g_grid_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(scr), g_grid_box);
    gtk_box_pack_start(GTK_BOX(corps), scr, TRUE, TRUE, 0);

    /* Sur Windows 11 Vue des tâches : bureaux virtuels en bas */
    if (!g_macos) gtk_box_pack_start(GTK_BOX(cadre), bande, FALSE, FALSE, 0);

    reconstruire_fenetres("");

    g_signal_connect(g_win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    g_signal_connect(g_win, "key-press-event", G_CALLBACK(sur_touche), NULL);
    g_signal_connect(g_win, "map-event", G_CALLBACK(sur_map), NULL);

    gtk_widget_show_all(g_win);
    placer_centre(g_win);
    gtk_widget_grab_focus(g_entry);
    gtk_main();
    return 0;
}
