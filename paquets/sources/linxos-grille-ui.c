/* Lynx OS : Launchpad / Applications (macOS Tahoe) et Vue Activités (Expert) natifs C / GTK3.
 *
 * Modes :
 *   linxos-grille --macos    Grille Applications / Launchpad Tahoe (clair/sombre, catégories, recherche + calcul)
 *   linxos-grille --expert   Vue Activités façon GNOME Qogir-Dark (bandeau bureaux 1..4, recherche + calcul, grille 64 px)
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

#define MAX_APPS 512
#define MAX_DESKS 8
#define NB_CATS 6

enum {
    CAT_TOUTES = 0,
    CAT_INTERNET = 1,
    CAT_BUREAUTIQUE = 2,
    CAT_MULTIMEDIA = 3,
    CAT_SYSTEME = 4,
    CAT_OUTILS = 5
};

typedef struct {
    int idx;
    int cat;
    char *nom;
    char *icone;
    char *meta;
    char *nom_norm;
    char *meta_norm;
} AppItem;

static AppItem apps[MAX_APPS];
static int n_apps = 0;

static int g_macos = 0;
static int g_sombre = 1;
static int g_fr = 1;
static int g_cat = CAT_TOUTES;
static int g_nb_bureaux = 4;
static int g_bureau_actif = 0;
static int g_premier_visible = -1;
static char g_calc_val[256] = "";
static char g_calc_expr[256] = "";

static GtkWidget *g_win = NULL;
static GtkWidget *g_entry = NULL;
static GtkWidget *g_flow = NULL;
static GtkWidget *g_calc_bar = NULL;
static GtkWidget *g_calc_lbl = NULL;
static GtkWidget *g_foot_lbl = NULL;
static GtkWidget *g_cat_btns[NB_CATS];
static GtkWidget *g_desk_btns[MAX_DESKS];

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

static int contient_un(const char *hay, const char *const *mots) {
    if (!hay || !*hay) return 0;
    for (int i = 0; mots[i]; i++) {
        if (strstr(hay, mots[i])) return 1;
    }
    return 0;
}

static int classer_app(const char *nom_n, const char *meta_n, const char *ic_n) {
    static const char *const m_net[] = {
        "brave", "firefox", "chromium", "navigateur", "browser", "web", "reseau",
        "network", "wifi", "partage", "hotspot", "mail", "courriel", "vpn", "ssh", NULL
    };
    static const char *const m_bur[] = {
        "wordcraft", "gridcraft", "deckcraft", "office", "libreoffice", "document",
        "texte", "text", "tableur", "sheet", "calc", "presentation", "slide", "pdf",
        "atril", "mousepad", "bloc-notes", "editeur", "editor", "writer", NULL
    };
    static const char *const m_med[] = {
        "mpv", "vlc", "ristretto", "photo", "image", "video", "audio", "musique",
        "music", "son", "sound", "media", "capture", "screenshot", "camera", "mixer",
        "volume", "pavucontrol", "apercu", NULL
    };
    static const char *const m_sys[] = {
        "parametre", "reglage", "setting", "system", "terminal", "tache", "moniteur",
        "monitor", "docteur", "nettoyage", "restaur", "instantane", "btrfs", "mise a jour",
        "mises a jour", "update", "disque", "disk", "gparted", "securite", "pare-feu",
        "demarrage", "expert", "apparence", "energie", "power", "batterie", "ecran",
        "display", "imprimante", "bluetooth", "clavier", "souris", "session", "profil",
        "cle usb", "secours", "assistant", "magasin", "flathub", "migration", NULL
    };

    if (contient_un(nom_n, m_net) || contient_un(meta_n, m_net) || contient_un(ic_n, m_net))
        return CAT_INTERNET;
    if (contient_un(nom_n, m_bur) || contient_un(meta_n, m_bur) || contient_un(ic_n, m_bur))
        return CAT_BUREAUTIQUE;
    if (contient_un(nom_n, m_med) || contient_un(meta_n, m_med) || contient_un(ic_n, m_med))
        return CAT_MULTIMEDIA;
    if (contient_un(nom_n, m_sys) || contient_un(meta_n, m_sys) || contient_un(ic_n, m_sys))
        return CAT_SYSTEME;
    return CAT_OUTILS;
}

static GtkWidget *charger_icone(const char *nom, int taille) {
    GdkPixbuf *pb = NULL;
    GtkIconTheme *theme = gtk_icon_theme_get_default();
    if (nom && *nom) {
        if (nom[0] == '/') {
            pb = gdk_pixbuf_new_from_file_at_scale(nom, taille, taille, TRUE, NULL);
        } else {
            char propre[256];
            snprintf(propre, sizeof propre, "%s", nom);
            size_t l = strlen(propre);
            if (l > 4 && (!strcmp(propre + l - 4, ".png") || !strcmp(propre + l - 4, ".svg") ||
                          !strcmp(propre + l - 4, ".xpm"))) {
                propre[l - 4] = '\0';
            }
            pb = gtk_icon_theme_load_icon(theme, propre, taille, GTK_ICON_LOOKUP_FORCE_SIZE, NULL);
        }
    }
    if (!pb) {
        pb = gtk_icon_theme_load_icon(theme, "application-x-executable", taille,
                                      GTK_ICON_LOOKUP_FORCE_SIZE, NULL);
    }
    GtkWidget *img;
    if (pb) {
        img = gtk_image_new_from_pixbuf(pb);
        g_object_unref(pb);
    } else {
        img = gtk_image_new_from_icon_name("application-x-executable", GTK_ICON_SIZE_DIALOG);
        gtk_image_set_pixel_size(GTK_IMAGE(img), taille);
    }
    return img;
}

static void parse_ligne_lanceur(const char *line, ssize_t nread,
                                const char **out_nom, char *icone, size_t ic_sz,
                                char *meta, size_t me_sz) {
    icone[0] = '\0';
    meta[0] = '\0';
    while (nread > 0 && (line[nread - 1] == '\n' || line[nread - 1] == '\r')) nread--;
    *out_nom = line;
    ssize_t nul = 0;
    while (nul < nread && line[nul] != '\0') nul++;
    if (nul >= nread) return;

    const char *p = line + nul + 1;
    const char *end = line + nread;
    while (p < end) {
        const char *sep = memchr(p, '\x1f', (size_t)(end - p));
        if (!sep) break;
        size_t klen = (size_t)(sep - p);
        const char *val = sep + 1;
        const char *next = memchr(val, '\x1f', (size_t)(end - val));
        size_t vlen = next ? (size_t)(next - val) : (size_t)(end - val);
        if (klen == 4 && !memcmp(p, "icon", 4)) {
            size_t c = vlen < ic_sz - 1 ? vlen : ic_sz - 1;
            memcpy(icone, val, c);
            icone[c] = '\0';
        } else if (klen == 4 && !memcmp(p, "meta", 4)) {
            size_t c = vlen < me_sz - 1 ? vlen : me_sz - 1;
            memcpy(meta, val, c);
            meta[c] = '\0';
        }
        if (!next) break;
        p = next + 1;
    }
}

static void charger_apps(void) {
    FILE *fp = popen("linxos-lanceur liste toutes 2>/dev/null", "r");
    if (!fp) return;
    char *line = NULL;
    size_t cap = 0;
    ssize_t nread;
    int idx = 0;
    while ((nread = getline(&line, &cap, fp)) != -1 && n_apps < MAX_APPS) {
        const char *nom = NULL;
        char icone[256], meta[512];
        parse_ligne_lanceur(line, nread, &nom, icone, sizeof icone, meta, sizeof meta);
        if (nom && *nom) {
            AppItem *a = &apps[n_apps];
            a->idx = idx;
            a->nom = strdup(nom);
            a->icone = strdup(icone);
            a->meta = strdup(meta);
            a->nom_norm = normaliser(nom);
            a->meta_norm = normaliser(meta);
            char *ic_n = normaliser(icone);
            a->cat = classer_app(a->nom_norm, a->meta_norm, ic_n);
            free(ic_n);
            n_apps++;
        }
        idx++;
    }
    free(line);
    pclose(fp);
}

static int lire_entier_cmd(const char *cmd, int defaut) {
    FILE *fp = popen(cmd, "r");
    if (!fp) return defaut;
    char buf[64] = "";
    int val = defaut;
    if (fgets(buf, sizeof buf, fp)) {
        char *end = NULL;
        long v = strtol(buf, &end, 10);
        if (end && end != buf) val = (int)v;
    }
    pclose(fp);
    return val;
}

static int evaluer_calcul(const char *q, char *out, size_t sz) {
    out[0] = '\0';
    if (!q || !*q) return 0;
    const char *argv[] = {"/usr/libexec/linxos/linxos-calcul-mode", "--eval", q, NULL};
    gchar *stdout_buf = NULL;
    gint status = 0;
    if (!g_spawn_sync(NULL, (gchar **)argv, NULL, G_SPAWN_STDERR_TO_DEV_NULL,
                      NULL, NULL, &stdout_buf, NULL, &status, NULL)) {
        return 0;
    }
    int ok = 0;
    if (status == 0 && stdout_buf && *stdout_buf) {
        size_t l = strlen(stdout_buf);
        while (l > 0 && (stdout_buf[l - 1] == '\n' || stdout_buf[l - 1] == '\r')) stdout_buf[--l] = '\0';
        if (l > 0) {
            snprintf(out, sz, "%s", stdout_buf);
            ok = 1;
        }
    }
    g_free(stdout_buf);
    return ok;
}

static void lancer_app_idx(int idx) {
    if (idx < 0) return;
    char num[16];
    snprintf(num, sizeof num, "%d", idx);
    const char *argv[] = {"linxos-lanceur", "lancer", "toutes", num, NULL};
    lancer_async(argv);
    gtk_main_quit();
}

static void copier_calcul(void) {
    if (!g_calc_expr[0]) return;
    const char *argv[] = {"/usr/libexec/linxos/linxos-calcul-mode", "--copy", g_calc_expr, NULL};
    lancer_async(argv);
    gtk_main_quit();
}

static void sur_tuile_cliquee(GtkWidget *w, gpointer data) {
    (void)w;
    lancer_app_idx(GPOINTER_TO_INT(data));
}

static void sur_calc_clique(GtkWidget *w, gpointer data) {
    (void)w;
    (void)data;
    copier_calcul();
}

static void sur_bureau_clique(GtkWidget *w, gpointer data) {
    (void)w;
    int idx = GPOINTER_TO_INT(data);
    char num[16];
    snprintf(num, sizeof num, "%d", idx);
    const char *argv[] = {"/usr/bin/linxos-ancrage", "bureau", num, NULL};
    lancer_async(argv);
    gtk_main_quit();
}

static void maj_boutons_cat(void) {
    for (int i = 0; i < NB_CATS; i++) {
        if (!g_cat_btns[i]) continue;
        GtkStyleContext *sc = gtk_widget_get_style_context(g_cat_btns[i]);
        if (i == g_cat) gtk_style_context_add_class(sc, "cat-active");
        else gtk_style_context_remove_class(sc, "cat-active");
    }
}

static void reconstruire_grille(const char *query) {
    GList *kids = gtk_container_get_children(GTK_CONTAINER(g_flow));
    for (GList *l = kids; l; l = l->next) gtk_widget_destroy(GTK_WIDGET(l->data));
    g_list_free(kids);

    char *qn = normaliser(query ? query : "");
    size_t qlen = strlen(qn);

    /* Aperçu calcul instantané si l'utilisateur saisit une expression */
    g_calc_val[0] = '\0';
    g_calc_expr[0] = '\0';
    if (query && strlen(query) >= 2 && evaluer_calcul(query, g_calc_val, sizeof g_calc_val)) {
        snprintf(g_calc_expr, sizeof g_calc_expr, "%s", query);
        char msg[320];
        snprintf(msg, sizeof msg, "%s  =  %s   ·   %s", query, g_calc_val,
                 g_fr ? "Entrée pour copier" : "Enter to copy");
        gtk_label_set_text(GTK_LABEL(g_calc_lbl), msg);
        gtk_widget_show_all(g_calc_bar);
    } else {
        gtk_widget_hide(g_calc_bar);
    }

    int visibles = 0;
    g_premier_visible = -1;
    int ic_size = g_macos ? 56 : 58;

    for (int i = 0; i < n_apps; i++) {
        if (qlen == 0 && g_cat != CAT_TOUTES && apps[i].cat != g_cat) continue;
        if (qlen > 0) {
            if (!strstr(apps[i].nom_norm, qn) && !strstr(apps[i].meta_norm, qn)) continue;
        }

        if (g_premier_visible < 0) g_premier_visible = apps[i].idx;

        GtkWidget *btn = gtk_button_new();
        gtk_button_set_relief(GTK_BUTTON(btn), GTK_RELIEF_NONE);
        gtk_style_context_add_class(gtk_widget_get_style_context(btn), "app-tuile");
        gtk_widget_set_size_request(btn, 134, 114);
        if (apps[i].meta && *apps[i].meta) gtk_widget_set_tooltip_text(btn, apps[i].meta);

        GtkWidget *vb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 7);
        gtk_widget_set_halign(vb, GTK_ALIGN_CENTER);
        gtk_widget_set_valign(vb, GTK_ALIGN_CENTER);

        GtkWidget *ic = charger_icone(apps[i].icone, ic_size);
        gtk_widget_set_halign(ic, GTK_ALIGN_CENTER);
        gtk_box_pack_start(GTK_BOX(vb), ic, FALSE, FALSE, 0);

        GtkWidget *lb = gtk_label_new(apps[i].nom);
        gtk_label_set_justify(GTK_LABEL(lb), GTK_JUSTIFY_CENTER);
        gtk_label_set_line_wrap(GTK_LABEL(lb), TRUE);
        gtk_label_set_line_wrap_mode(GTK_LABEL(lb), PANGO_WRAP_WORD_CHAR);
        gtk_label_set_lines(GTK_LABEL(lb), 2);
        gtk_label_set_max_width_chars(GTK_LABEL(lb), 15);
        gtk_label_set_ellipsize(GTK_LABEL(lb), PANGO_ELLIPSIZE_END);
        gtk_style_context_add_class(gtk_widget_get_style_context(lb), "app-nom");
        gtk_box_pack_start(GTK_BOX(vb), lb, FALSE, FALSE, 0);

        gtk_container_add(GTK_CONTAINER(btn), vb);
        g_signal_connect(btn, "clicked", G_CALLBACK(sur_tuile_cliquee), GINT_TO_POINTER(apps[i].idx));

        gtk_flow_box_insert(GTK_FLOW_BOX(g_flow), btn, -1);
        visibles++;
    }

    free(qn);
    gtk_widget_show_all(g_flow);

    char foot[160];
    if (g_macos) {
        snprintf(foot, sizeof foot,
                 g_fr ? "%d applications  ·  Tab : catégorie  ·  Entrée : lancer  ·  Échap : fermer"
                      : "%d applications  ·  Tab: category  ·  Enter: launch  ·  Esc: close",
                 visibles);
    } else {
        snprintf(foot, sizeof foot,
                 g_fr ? "%d applications  ·  Alt+1–%d : bureau  ·  Tab : catégorie  ·  Échap : fermer"
                      : "%d applications  ·  Alt+1–%d: workspace  ·  Tab: category  ·  Esc: close",
                 visibles, g_nb_bureaux > 1 ? g_nb_bureaux : 4);
    }
    gtk_label_set_text(GTK_LABEL(g_foot_lbl), foot);
}

static void sur_cat_cliquee(GtkWidget *w, gpointer data) {
    (void)w;
    g_cat = GPOINTER_TO_INT(data);
    maj_boutons_cat();
    reconstruire_grille(gtk_entry_get_text(GTK_ENTRY(g_entry)));
    gtk_widget_grab_focus(g_entry);
}

static void sur_recherche(GtkEditable *ed, gpointer data) {
    (void)data;
    reconstruire_grille(gtk_entry_get_text(GTK_ENTRY(ed)));
}

static void sur_entree_validee(GtkEntry *ed, gpointer data) {
    (void)ed;
    (void)data;
    if (g_premier_visible >= 0) {
        lancer_app_idx(g_premier_visible);
    } else if (g_calc_expr[0]) {
        copier_calcul();
    }
}

static gboolean sur_touche(GtkWidget *w, GdkEventKey *ev, gpointer data) {
    (void)w;
    (void)data;
    if (ev->keyval == GDK_KEY_Escape || ev->keyval == GDK_KEY_Super_L || ev->keyval == GDK_KEY_Super_R) {
        gtk_main_quit();
        return TRUE;
    }
    if ((ev->state & GDK_CONTROL_MASK) && (ev->keyval == GDK_KEY_g || ev->keyval == GDK_KEY_q)) {
        gtk_main_quit();
        return TRUE;
    }
    if (ev->keyval == GDK_KEY_Tab || ev->keyval == GDK_KEY_ISO_Left_Tab) {
        int dir = (ev->state & GDK_SHIFT_MASK) ? -1 : 1;
        g_cat = (g_cat + dir + NB_CATS) % NB_CATS;
        maj_boutons_cat();
        reconstruire_grille(gtk_entry_get_text(GTK_ENTRY(g_entry)));
        gtk_widget_grab_focus(g_entry);
        return TRUE;
    }
    if (!g_macos && (ev->state & GDK_MOD1_MASK)) {
        int target = -1;
        if (ev->keyval >= GDK_KEY_1 && ev->keyval <= GDK_KEY_8) target = (int)(ev->keyval - GDK_KEY_1);
        else if (ev->keyval == GDK_KEY_ampersand) target = 0;
        else if (ev->keyval == GDK_KEY_eacute) target = 1;
        else if (ev->keyval == GDK_KEY_quotedbl) target = 2;
        else if (ev->keyval == GDK_KEY_apostrophe) target = 3;
        if (target >= 0 && target < g_nb_bureaux) {
            sur_bureau_clique(NULL, GINT_TO_POINTER(target));
            return TRUE;
        }
    }
    return FALSE;
}

static gboolean sur_map(GtkWidget *w, GdkEvent *ev, gpointer data) {
    (void)ev;
    (void)data;
    GdkWindow *gw = gtk_widget_get_window(w);
    if (gw) gdk_window_focus(gw, GDK_CURRENT_TIME);
    gtk_widget_grab_focus(g_entry);
    malloc_trim(0);
    return FALSE;
}

static void placer_centre(GtkWidget *win, int w, int h) {
    GdkDisplay *disp = gdk_display_get_default();
    if (!disp) return;
    GdkMonitor *mon = gdk_display_get_primary_monitor(disp);
    if (!mon) mon = gdk_display_get_monitor(disp, 0);
    if (!mon) return;
    GdkRectangle geo;
    gdk_monitor_get_workarea(mon, &geo);
    int x = geo.x + (geo.width - w) / 2;
    int y = geo.y + (geo.height - h) / 2;
    if (y < geo.y + 12) y = geo.y + 12;
    gtk_window_move(GTK_WINDOW(win), x, y);
}

static void appliquer_css(int macos, int sombre) {
    const char *css;
    if (macos && !sombre) {
        /* macOS Tahoe clair (Liquid Glass lumineux) */
        css =
            "window.grille { background-color: #f4f6fb; color: #1d1d1f; font-family: Inter, sans-serif; }\n"
            "window.grille.compose { background-color: transparent; }\n"
            ".cadre { background-color: rgba(247, 248, 252, 0.98); border: 1px solid rgba(0,0,0,0.14); border-radius: 0px; }\n"
            "window.grille.compose .cadre { border-radius: 20px; }\n"
            ".entete { padding: 18px 24px 12px 24px; border-bottom: 1px solid rgba(0,0,0,0.08); }\n"
            ".search-box { background: rgba(0,0,0,0.055); border: 1px solid rgba(0,0,0,0.11); border-radius: 999px; padding: 6px 16px; }\n"
            "entry.grille-entry { background: transparent; border: none; color: #1d1d1f; font-size: 15px; box-shadow: none; padding: 2px 4px; }\n"
            "entry.grille-entry placeholder { color: #767a88; }\n"
            "button.cat-pill { background: transparent; border: 1px solid transparent; border-radius: 999px; padding: 5px 14px; font-size: 12.5px; font-weight: 500; color: #545866; box-shadow: none; background-image: none; }\n"
            "button.cat-pill:hover { background: rgba(0,0,0,0.06); color: #1d1d1f; }\n"
            "button.cat-pill.cat-active { background: #007aff; color: #ffffff; font-weight: 600; }\n"
            "button.calc-bar { background: rgba(0,122,255,0.11); border: 1px solid rgba(0,122,255,0.28); border-radius: 10px; padding: 6px 14px; color: #005ec4; font-weight: 600; box-shadow: none; background-image: none; }\n"
            "button.calc-bar:hover { background: rgba(0,122,255,0.18); }\n"
            ".corps-scroll { padding: 14px 20px 10px 20px; }\n"
            "flowbox { background: transparent; }\n"
            "flowboxchild { padding: 2px; border-radius: 14px; background: transparent; }\n"
            "flowboxchild:selected { background: transparent; }\n"
            "button.app-tuile { background: transparent; border: 1px solid transparent; border-radius: 14px; padding: 10px 6px; box-shadow: none; background-image: none; }\n"
            "button.app-tuile:hover, button.app-tuile:focus { background: rgba(0,122,255,0.10); border-color: rgba(0,122,255,0.24); }\n"
            ".app-nom { font-size: 12px; font-weight: 500; color: #1d1d1f; }\n"
            ".pied { padding: 10px 24px 12px 24px; border-top: 1px solid rgba(0,0,0,0.07); background: rgba(0,0,0,0.02); border-radius: 0px; }\n"
            "window.grille.compose .pied { border-radius: 0 0 19px 19px; }\n"
            ".pied-txt { font-size: 11.5px; color: #636775; }\n";
    } else if (macos) {
        /* macOS Tahoe sombre (Tahoe Night) */
        css =
            "window.grille { background-color: #1c1e26; color: #f2f3f8; font-family: Inter, sans-serif; }\n"
            "window.grille.compose { background-color: transparent; }\n"
            ".cadre { background-color: rgba(28, 30, 38, 0.98); border: 1px solid rgba(255,255,255,0.14); border-radius: 0px; }\n"
            "window.grille.compose .cadre { border-radius: 20px; }\n"
            ".entete { padding: 18px 24px 12px 24px; border-bottom: 1px solid rgba(255,255,255,0.09); }\n"
            ".search-box { background: rgba(255,255,255,0.08); border: 1px solid rgba(255,255,255,0.13); border-radius: 999px; padding: 6px 16px; }\n"
            "entry.grille-entry { background: transparent; border: none; color: #ffffff; font-size: 15px; box-shadow: none; padding: 2px 4px; }\n"
            "entry.grille-entry placeholder { color: #969ab0; }\n"
            "button.cat-pill { background: transparent; border: 1px solid transparent; border-radius: 999px; padding: 5px 14px; font-size: 12.5px; font-weight: 500; color: #a4a8ba; box-shadow: none; background-image: none; }\n"
            "button.cat-pill:hover { background: rgba(255,255,255,0.09); color: #ffffff; }\n"
            "button.cat-pill.cat-active { background: #0a84ff; color: #ffffff; font-weight: 600; }\n"
            "button.calc-bar { background: rgba(10,132,255,0.20); border: 1px solid rgba(10,132,255,0.42); border-radius: 10px; padding: 6px 14px; color: #8ac8ff; font-weight: 600; box-shadow: none; background-image: none; }\n"
            "button.calc-bar:hover { background: rgba(10,132,255,0.30); }\n"
            ".corps-scroll { padding: 14px 20px 10px 20px; }\n"
            "flowbox { background: transparent; }\n"
            "flowboxchild { padding: 2px; border-radius: 14px; background: transparent; }\n"
            "flowboxchild:selected { background: transparent; }\n"
            "button.app-tuile { background: transparent; border: 1px solid transparent; border-radius: 14px; padding: 10px 6px; box-shadow: none; background-image: none; }\n"
            "button.app-tuile:hover, button.app-tuile:focus { background: rgba(255,255,255,0.10); border-color: rgba(255,255,255,0.18); }\n"
            ".app-nom { font-size: 12px; font-weight: 500; color: #f2f3f8; }\n"
            ".pied { padding: 10px 24px 12px 24px; border-top: 1px solid rgba(255,255,255,0.08); background: rgba(255,255,255,0.03); border-radius: 0px; }\n"
            "window.grille.compose .pied { border-radius: 0 0 19px 19px; }\n"
            ".pied-txt { font-size: 11.5px; color: #9a9eb2; }\n";
    } else {
        /* Expert (GNOME / Qogir-Dark) */
        css =
            "window.grille { background-color: #1e1f26; color: #f2f3f7; font-family: Inter, sans-serif; }\n"
            "window.grille.compose { background-color: transparent; }\n"
            ".cadre { background-color: rgba(30, 31, 38, 0.98); border: 1px solid rgba(255,255,255,0.13); border-radius: 0px; }\n"
            "window.grille.compose .cadre { border-radius: 18px; }\n"
            ".bande-bureaux { padding: 12px 22px 10px 22px; background: rgba(255,255,255,0.03); border-bottom: 1px solid rgba(255,255,255,0.08); border-radius: 0px; }\n"
            "window.grille.compose .bande-bureaux { border-radius: 17px 17px 0 0; }\n"
            ".bur-titre { font-size: 11px; font-weight: 700; letter-spacing: 0.6px; color: #969ab0; }\n"
            "button.bur-pill { background: rgba(255,255,255,0.06); border: 1px solid rgba(255,255,255,0.10); border-radius: 10px; padding: 5px 14px; font-size: 12px; font-weight: 500; color: #cfd3e2; box-shadow: none; background-image: none; }\n"
            "button.bur-pill:hover { background: rgba(255,255,255,0.12); color: #ffffff; }\n"
            "button.bur-pill.bur-actif { background: #3584e4; border-color: #5ea3f5; color: #ffffff; font-weight: 600; }\n"
            ".entete { padding: 14px 24px 12px 24px; border-bottom: 1px solid rgba(255,255,255,0.08); }\n"
            ".search-box { background: rgba(255,255,255,0.08); border: 1px solid rgba(255,255,255,0.13); border-radius: 999px; padding: 6px 16px; }\n"
            "entry.grille-entry { background: transparent; border: none; color: #ffffff; font-size: 15px; box-shadow: none; padding: 2px 4px; }\n"
            "entry.grille-entry placeholder { color: #969ab0; }\n"
            "button.cat-pill { background: transparent; border: 1px solid transparent; border-radius: 999px; padding: 4px 13px; font-size: 12px; font-weight: 500; color: #a0a4b8; box-shadow: none; background-image: none; }\n"
            "button.cat-pill:hover { background: rgba(255,255,255,0.09); color: #ffffff; }\n"
            "button.cat-pill.cat-active { background: rgba(53,132,228,0.28); border-color: rgba(94,163,245,0.55); color: #8ec5ff; font-weight: 600; }\n"
            "button.calc-bar { background: rgba(53,132,228,0.22); border: 1px solid rgba(94,163,245,0.45); border-radius: 10px; padding: 6px 14px; color: #96cbff; font-weight: 600; box-shadow: none; background-image: none; }\n"
            "button.calc-bar:hover { background: rgba(53,132,228,0.32); }\n"
            ".corps-scroll { padding: 14px 20px 10px 20px; }\n"
            "flowbox { background: transparent; }\n"
            "flowboxchild { padding: 2px; border-radius: 14px; background: transparent; }\n"
            "flowboxchild:selected { background: transparent; }\n"
            "button.app-tuile { background: transparent; border: 1px solid transparent; border-radius: 14px; padding: 10px 6px; box-shadow: none; background-image: none; }\n"
            "button.app-tuile:hover, button.app-tuile:focus { background: rgba(255,255,255,0.10); border-color: rgba(94,163,245,0.38); }\n"
            ".app-nom { font-size: 12px; font-weight: 500; color: #f2f3f7; }\n"
            ".pied { padding: 10px 24px 12px 24px; border-top: 1px solid rgba(255,255,255,0.08); background: rgba(255,255,255,0.03); border-radius: 0px; }\n"
            "window.grille.compose .pied { border-radius: 0 0 17px 17px; }\n"
            ".pied-txt { font-size: 11.5px; color: #969ab0; }\n";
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
            puts("linxos-grille [--macos | --expert] : Launchpad Tahoe et Vue Activités Expert natifs C/GTK3");
            return 0;
        } else if (!strcmp(argv[i], "--macos")) {
            g_macos = 1;
        } else if (!strcmp(argv[i], "--expert")) {
            g_macos = 0;
        }
    }

    setenv("GDK_GL", "disable", 1);
    setenv("NO_AT_BRIDGE", "1", 1);
    g_set_prgname("linxos-grille");
    gtk_init(&argc, &argv);
    setlocale(LC_NUMERIC, "C");

    const char *lang = getenv("LANG");
    g_fr = (!lang || !strncmp(lang, "fr", 2));

    const char *env_s = getenv("LINXOS_GRILLE_SOMBRE");
    if (env_s) {
        g_sombre = (!strcmp(env_s, "1") || !strcmp(env_s, "true"));
    } else if (g_macos) {
        const char *home = getenv("HOME");
        char p[512], buf[32] = "";
        snprintf(p, sizeof p, "%s/.config/linxos/variante-appliquee", home ? home : "");
        FILE *f = fopen(p, "r");
        if (f) {
            if (fgets(buf, sizeof buf, f)) buf[strcspn(buf, "\r\n")] = '\0';
            fclose(f);
        }
        g_sombre = !strcmp(buf, "sombre");
    } else {
        g_sombre = 1;
    }

    GdkScreen *scr_def = gdk_screen_get_default();
    int compose = scr_def && gdk_screen_is_composited(scr_def) && gdk_screen_get_rgba_visual(scr_def);
    appliquer_css(g_macos, g_sombre);

    charger_apps();
    if (!g_macos) {
        g_nb_bureaux = lire_entier_cmd("xfconf-query -c xfwm4 -p /general/workspace_count 2>/dev/null", 4);
        if (g_nb_bureaux < 1) g_nb_bureaux = 1;
        if (g_nb_bureaux > MAX_DESKS) g_nb_bureaux = MAX_DESKS;
        g_bureau_actif = lire_entier_cmd("/usr/bin/linxos-ancrage bureau-courant 2>/dev/null", 0);
        if (g_bureau_actif < 0 || g_bureau_actif >= g_nb_bureaux) g_bureau_actif = 0;
    }

    int win_w = 940;
    int win_h = g_macos ? 556 : 626;

    g_win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(g_win), g_macos ? "Applications" : (g_fr ? "Activités" : "Activities"));
    gtk_window_set_decorated(GTK_WINDOW(g_win), FALSE);
    gtk_window_set_resizable(GTK_WINDOW(g_win), FALSE);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(g_win), TRUE);
    gtk_window_set_skip_pager_hint(GTK_WINDOW(g_win), TRUE);
    gtk_window_set_keep_above(GTK_WINDOW(g_win), TRUE);
    gtk_window_set_type_hint(GTK_WINDOW(g_win), GDK_WINDOW_TYPE_HINT_UTILITY);
    gtk_window_set_position(GTK_WINDOW(g_win), GTK_WIN_POS_CENTER);
    gtk_widget_set_size_request(g_win, win_w, win_h);
    gtk_style_context_add_class(gtk_widget_get_style_context(g_win), "grille");
    if (compose) {
        gtk_style_context_add_class(gtk_widget_get_style_context(g_win), "compose");
        GdkVisual *vis = gdk_screen_get_rgba_visual(gtk_widget_get_screen(g_win));
        if (vis) gtk_widget_set_visual(g_win, vis);
    }

    GtkWidget *cadre = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(cadre), "cadre");
    gtk_container_add(GTK_CONTAINER(g_win), cadre);

    /* Bande bureaux virtuels en haut sur Expert (façon GNOME Overview) */
    if (!g_macos) {
        GtkWidget *bande = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        gtk_style_context_add_class(gtk_widget_get_style_context(bande), "bande-bureaux");
        GtkWidget *bt = gtk_label_new(g_fr ? "ESPACES DE TRAVAIL" : "WORKSPACES");
        gtk_style_context_add_class(gtk_widget_get_style_context(bt), "bur-titre");
        gtk_box_pack_start(GTK_BOX(bande), bt, FALSE, FALSE, 4);

        for (int i = 0; i < g_nb_bureaux; i++) {
            char lbl[32];
            snprintf(lbl, sizeof lbl, g_fr ? "Bureau %d%s" : "Workspace %d%s",
                     i + 1, i == g_bureau_actif ? "  ●" : "");
            g_desk_btns[i] = gtk_button_new_with_label(lbl);
            gtk_style_context_add_class(gtk_widget_get_style_context(g_desk_btns[i]), "bur-pill");
            if (i == g_bureau_actif) {
                gtk_style_context_add_class(gtk_widget_get_style_context(g_desk_btns[i]), "bur-actif");
            }
            g_signal_connect(g_desk_btns[i], "clicked", G_CALLBACK(sur_bureau_clique), GINT_TO_POINTER(i));
            gtk_box_pack_start(GTK_BOX(bande), g_desk_btns[i], FALSE, FALSE, 0);
        }
        gtk_box_pack_start(GTK_BOX(cadre), bande, FALSE, FALSE, 0);
    }

    /* En-tête : barre de recherche centrée + pilules de catégories + barre calcul live */
    GtkWidget *entete = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_style_context_add_class(gtk_widget_get_style_context(entete), "entete");

    GtkWidget *search_wrap = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_set_halign(search_wrap, GTK_ALIGN_CENTER);
    gtk_widget_set_size_request(search_wrap, 460, -1);
    gtk_style_context_add_class(gtk_widget_get_style_context(search_wrap), "search-box");

    GtkWidget *loupe = gtk_image_new_from_icon_name("system-search-symbolic", GTK_ICON_SIZE_BUTTON);
    gtk_image_set_pixel_size(GTK_IMAGE(loupe), 18);
    gtk_box_pack_start(GTK_BOX(search_wrap), loupe, FALSE, FALSE, 0);

    g_entry = gtk_entry_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(g_entry), "grille-entry");
    gtk_entry_set_placeholder_text(GTK_ENTRY(g_entry),
        g_macos ? (g_fr ? "Rechercher dans Applications, calculs…" : "Search Applications, math…")
                : (g_fr ? "Rechercher une application, un calcul…" : "Search applications, math…"));
    g_signal_connect(g_entry, "changed", G_CALLBACK(sur_recherche), NULL);
    g_signal_connect(g_entry, "activate", G_CALLBACK(sur_entree_validee), NULL);
    g_signal_connect(g_entry, "key-press-event", G_CALLBACK(sur_touche), NULL);
    gtk_box_pack_start(GTK_BOX(search_wrap), g_entry, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(entete), search_wrap, FALSE, FALSE, 0);

    /* Pilules de catégories centrées */
    GtkWidget *cats = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_halign(cats, GTK_ALIGN_CENTER);
    const char *const cat_fr[NB_CATS] = {"Toutes", "Internet", "Bureautique", "Multimédia", "Système", "Outils"};
    const char *const cat_en[NB_CATS] = {"All", "Internet", "Office", "Media", "System", "Utilities"};
    for (int i = 0; i < NB_CATS; i++) {
        g_cat_btns[i] = gtk_button_new_with_label(g_fr ? cat_fr[i] : cat_en[i]);
        gtk_style_context_add_class(gtk_widget_get_style_context(g_cat_btns[i]), "cat-pill");
        g_signal_connect(g_cat_btns[i], "clicked", G_CALLBACK(sur_cat_cliquee), GINT_TO_POINTER(i));
        gtk_box_pack_start(GTK_BOX(cats), g_cat_btns[i], FALSE, FALSE, 0);
    }
    gtk_box_pack_start(GTK_BOX(entete), cats, FALSE, FALSE, 0);

    /* Pilule de calcul instantané (masquée hors calcul) */
    g_calc_bar = gtk_button_new();
    gtk_widget_set_halign(g_calc_bar, GTK_ALIGN_CENTER);
    gtk_style_context_add_class(gtk_widget_get_style_context(g_calc_bar), "calc-bar");
    g_calc_lbl = gtk_label_new("");
    gtk_container_add(GTK_CONTAINER(g_calc_bar), g_calc_lbl);
    g_signal_connect(g_calc_bar, "clicked", G_CALLBACK(sur_calc_clique), NULL);
    gtk_widget_set_no_show_all(g_calc_bar, TRUE);
    gtk_box_pack_start(GTK_BOX(entete), g_calc_bar, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(cadre), entete, FALSE, FALSE, 0);

    /* Grille défilable 6 colonnes */
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_style_context_add_class(gtk_widget_get_style_context(scroll), "corps-scroll");

    g_flow = gtk_flow_box_new();
    gtk_flow_box_set_homogeneous(GTK_FLOW_BOX(g_flow), TRUE);
    gtk_flow_box_set_min_children_per_line(GTK_FLOW_BOX(g_flow), 6);
    gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(g_flow), 6);
    gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(g_flow), 8);
    gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(g_flow), 12);
    gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(g_flow), GTK_SELECTION_NONE);
    gtk_widget_set_valign(g_flow, GTK_ALIGN_START);
    gtk_container_add(GTK_CONTAINER(scroll), g_flow);
    gtk_box_pack_start(GTK_BOX(cadre), scroll, TRUE, TRUE, 0);

    /* Pied de carte */
    GtkWidget *pied = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(pied), "pied");
    g_foot_lbl = gtk_label_new("");
    gtk_style_context_add_class(gtk_widget_get_style_context(g_foot_lbl), "pied-txt");
    gtk_widget_set_halign(g_foot_lbl, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(pied), g_foot_lbl, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(cadre), pied, FALSE, FALSE, 0);

    maj_boutons_cat();
    reconstruire_grille("");

    g_signal_connect(g_win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    g_signal_connect(g_win, "key-press-event", G_CALLBACK(sur_touche), NULL);
    g_signal_connect(g_win, "map-event", G_CALLBACK(sur_map), NULL);

    gtk_widget_show_all(g_win);
    placer_centre(g_win, win_w, win_h);
    gtk_widget_grab_focus(g_entry);
    gtk_main();
    return 0;
}
