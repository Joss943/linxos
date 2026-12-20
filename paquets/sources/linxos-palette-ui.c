/* Lynx OS (interface Expert) : Palette de commandes native C / GTK3 (Super+Maj+P).
 *
 * Remplace Rofi par une carte flottante sans coins noirs (RGBA + Cairo),
 * recherche instantanée multi-mots insensible aux accents, filtres par catégorie
 * (Tab), badges de raccourcis clavier, et calculatrice / conversions / UUID / mdp
 * en direct via linxos-calcul-mode.
 *
 * Lit les actions sur stdin au format « Libellé|icône|commande » (source unique
 * partagée avec /usr/bin/linxos-palette). Zéro processus résident (0 Kio au repos),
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

#define MAX_ACTIONS 256
#define MAX_RESULTATS 80

typedef struct {
    char *categorie;
    char *titre;
    char *raccourci;
    char *icone;
    char *cmd;
    char *norm;
    int groupe; /* 1=Fenêtres, 2=Productivité, 3=Système, 4=Réseau, 5=Affichage, 6=Session */
} Action;

typedef struct {
    int est_calcul;
    int action_idx;
    char *calc_expr;
    char *calc_res;
} Resultat;

static Action g_actions[MAX_ACTIONS];
static int g_n_actions = 0;

static Resultat g_res[MAX_RESULTATS];
static int g_n_res = 0;

static int g_groupe = 0; /* 0 = Tout */
static GtkWidget *g_win = NULL;
static GtkWidget *g_entry = NULL;
static GtkWidget *g_list = NULL;
static GtkWidget *g_count = NULL;
static GtkWidget *g_pills[7] = {NULL};
static char g_calc_cache_q[256] = "";
static char g_calc_cache_r[256] = "";

static const char *GROUPE_NOMS[7] = {
    "Tout", "Fenêtres", "Productivité", "Système", "Réseau", "Affichage", "Session"
};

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

static int classer_groupe(const char *cat) {
    if (!cat || !*cat) return 3;
    if (strcasestr(cat, "Fen") || strcasestr(cat, "Espace") || strcasestr(cat, "Bureau")) return 1;
    if (strcasestr(cat, "Prod") || strcasestr(cat, "Rech") || strcasestr(cat, "Presse") ||
        strcasestr(cat, "Terminal") || strcasestr(cat, "Calcul") || strcasestr(cat, "Dév") ||
        strcasestr(cat, "Assistant") || strcasestr(cat, "Fichiers") || strcasestr(cat, "App")) return 2;
    if (strcasestr(cat, "Réseau") || strcasestr(cat, "Reseau")) return 4;
    if (strcasestr(cat, "Affich") || strcasestr(cat, "Capture") || strcasestr(cat, "Interf")) return 5;
    if (strcasestr(cat, "Session")) return 6;
    return 3; /* Système, Sécurité, Disque, Batterie, Énergie */
}

static const char *classe_badge(const char *cat) {
    if (!cat) return "badge-sys";
    if (strcasestr(cat, "Fen") || strcasestr(cat, "Espace") || strcasestr(cat, "Bureau")) return "badge-win";
    if (strcasestr(cat, "Sécur") || strcasestr(cat, "Secur")) return "badge-sec";
    if (strcasestr(cat, "Réseau") || strcasestr(cat, "Reseau")) return "badge-net";
    if (strcasestr(cat, "Session")) return "badge-ses";
    if (strcasestr(cat, "Prod") || strcasestr(cat, "Terminal") || strcasestr(cat, "Rech") ||
        strcasestr(cat, "Presse") || strcasestr(cat, "Calcul") || strcasestr(cat, "Dév")) return "badge-dev";
    return "badge-sys";
}

static void charger_actions_stdin(void) {
    char line[2048];
    while (g_n_actions < MAX_ACTIONS && fgets(line, sizeof line, stdin)) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
        if (len == 0) continue;

        char *p1 = strchr(line, '|');
        if (!p1) continue;
        *p1 = '\0';
        char *p2 = strchr(p1 + 1, '|');
        if (!p2) continue;
        *p2 = '\0';

        const char *libelle = line;
        const char *icone = p1 + 1;
        const char *cmd = p2 + 1;
        if (!*libelle || !*cmd) continue;

        /* Découper « Catégorie : titre » */
        char cat[64] = "Action";
        char titre[512] = "";
        const char *sep = strstr(libelle, " : ");
        if (sep && (size_t)(sep - libelle) < sizeof cat - 1) {
            size_t cl = (size_t)(sep - libelle);
            memcpy(cat, libelle, cl);
            cat[cl] = '\0';
            snprintf(titre, sizeof titre, "%s", sep + 3);
        } else {
            snprintf(titre, sizeof titre, "%s", libelle);
        }

        /* Extraire un raccourci terminal éventuel « (Super+...) » */
        char racc[64] = "";
        size_t tl = strlen(titre);
        if (tl > 6 && titre[tl - 1] == ')') {
            char *op = strrchr(titre, '(');
            if (op && (strstr(op, "Super+") || strstr(op, "Ctrl+") || strstr(op, "Alt+"))) {
                size_t rl = (size_t)(titre + tl - 1 - (op + 1));
                if (rl > 0 && rl < sizeof racc - 1) {
                    memcpy(racc, op + 1, rl);
                    racc[rl] = '\0';
                    while (op > titre && op[-1] == ' ') op--;
                    *op = '\0';
                }
            }
        }

        /* Mettre une majuscule au début du titre si minuscule */
        if (titre[0] >= 'a' && titre[0] <= 'z') titre[0] = (char)toupper((unsigned char)titre[0]);

        Action *a = &g_actions[g_n_actions++];
        a->categorie = strdup(cat);
        a->titre = strdup(titre);
        a->raccourci = strdup(racc);
        a->icone = strdup(icone);
        a->cmd = strdup(cmd);
        a->groupe = classer_groupe(cat);

        char full[768];
        snprintf(full, sizeof full, "%s %s %s %s", cat, titre, racc, GROUPE_NOMS[a->groupe]);
        a->norm = normaliser(full);
    }
}

static int evaluer_calcul(const char *q, char *out, size_t outsz) {
    if (!q || strlen(q) < 2 || strlen(q) >= sizeof g_calc_cache_q) return 0;
    /* Ne lancer linxos-calcul-mode que pour une expression plausible */
    int plausible = 0;
    for (const char *p = q; *p; p++) {
        if (isdigit((unsigned char)*p) || *p == '#') { plausible = 1; break; }
    }
    if (!plausible) {
        if (strncasecmp(q, "uuid", 4) == 0 || strncasecmp(q, "mdp", 3) == 0 ||
            strncasecmp(q, "heure ", 6) == 0 || strncasecmp(q, "rgb(", 4) == 0 ||
            strncasecmp(q, "sqrt(", 5) == 0 || strncasecmp(q, "pi", 2) == 0) {
            plausible = 1;
        }
    }
    if (!plausible) return 0;

    if (strcmp(q, g_calc_cache_q) == 0) {
        if (!g_calc_cache_r[0]) return 0;
        snprintf(out, outsz, "%s", g_calc_cache_r);
        return 1;
    }

    snprintf(g_calc_cache_q, sizeof g_calc_cache_q, "%s", q);
    g_calc_cache_r[0] = '\0';

    const char *argv[] = {"/usr/libexec/linxos/linxos-calcul-mode", "--eval", q, NULL};
    gchar *stdout_buf = NULL;
    gint status = 0;
    if (g_spawn_sync(NULL, (gchar **)argv, NULL, G_SPAWN_STDERR_TO_DEV_NULL,
                     NULL, NULL, &stdout_buf, NULL, &status, NULL) &&
        status == 0 && stdout_buf) {
        size_t l = strlen(stdout_buf);
        while (l > 0 && (stdout_buf[l - 1] == '\n' || stdout_buf[l - 1] == '\r')) stdout_buf[--l] = '\0';
        if (l > 0 && strcmp(stdout_buf, q) != 0) {
            snprintf(g_calc_cache_r, sizeof g_calc_cache_r, "%s", stdout_buf);
            snprintf(out, outsz, "%s", stdout_buf);
            g_free(stdout_buf);
            return 1;
        }
    }
    g_free(stdout_buf);
    return 0;
}

static GtkWidget *charger_icone(const char *nom, int taille) {
    GdkPixbuf *pb = NULL;
    GtkIconTheme *theme = gtk_icon_theme_get_default();
    if (nom && *nom && theme) {
        pb = gtk_icon_theme_load_icon(theme, nom, taille, GTK_ICON_LOOKUP_FORCE_SIZE, NULL);
    }
    if (!pb && theme) {
        pb = gtk_icon_theme_load_icon(theme, "system-run", taille, GTK_ICON_LOOKUP_FORCE_SIZE, NULL);
    }
    if (pb) {
        GtkWidget *img = gtk_image_new_from_pixbuf(pb);
        g_object_unref(pb);
        return img;
    }
    return gtk_image_new_from_icon_name("system-run", GTK_ICON_SIZE_MENU);
}

static int score_action(const Action *a, const char *qnorm) {
    if (!qnorm || !*qnorm) return 10;
    char copy[256];
    snprintf(copy, sizeof copy, "%s", qnorm);
    int score = 0;
    char *save = NULL;
    char *tok = strtok_r(copy, " \t", &save);
    int n_tok = 0;
    while (tok) {
        n_tok++;
        const char *hit = strstr(a->norm, tok);
        if (!hit) return 0;
        if (hit == a->norm) score += 40;
        else if (hit > a->norm && hit[-1] == ' ') score += 25;
        else score += 10;
        tok = strtok_r(NULL, " \t", &save);
    }
    return n_tok > 0 ? score : 10;
}

static void vider_resultats(void) {
    for (int i = 0; i < g_n_res; i++) {
        free(g_res[i].calc_expr);
        free(g_res[i].calc_res);
    }
    g_n_res = 0;
    GList *ch = gtk_container_get_children(GTK_CONTAINER(g_list));
    for (GList *it = ch; it; it = it->next) gtk_widget_destroy(GTK_WIDGET(it->data));
    g_list_free(ch);
}

static GtkWidget *construire_ligne_action(const Action *a) {
    GtkWidget *row = gtk_list_box_row_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(row), "ligne-action");

    GtkWidget *hb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_set_margin_start(hb, 10);
    gtk_widget_set_margin_end(hb, 10);
    gtk_widget_set_margin_top(hb, 7);
    gtk_widget_set_margin_bottom(hb, 7);

    GtkWidget *ic = charger_icone(a->icone, 20);
    gtk_box_pack_start(GTK_BOX(hb), ic, FALSE, FALSE, 0);

    GtkWidget *badge = gtk_label_new(a->categorie);
    gtk_style_context_add_class(gtk_widget_get_style_context(badge), "badge");
    gtk_style_context_add_class(gtk_widget_get_style_context(badge), classe_badge(a->categorie));
    gtk_box_pack_start(GTK_BOX(hb), badge, FALSE, FALSE, 0);

    GtkWidget *lbl = gtk_label_new(a->titre);
    gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(lbl), PANGO_ELLIPSIZE_END);
    gtk_style_context_add_class(gtk_widget_get_style_context(lbl), "titre-action");
    gtk_box_pack_start(GTK_BOX(hb), lbl, TRUE, TRUE, 0);

    if (a->raccourci && *a->raccourci) {
        GtkWidget *kbd = gtk_label_new(a->raccourci);
        gtk_style_context_add_class(gtk_widget_get_style_context(kbd), "touche");
        gtk_box_pack_end(GTK_BOX(hb), kbd, FALSE, FALSE, 0);
    }

    gtk_container_add(GTK_CONTAINER(row), hb);
    return row;
}

static GtkWidget *construire_ligne_calcul(const char *expr, const char *res) {
    GtkWidget *row = gtk_list_box_row_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(row), "ligne-action");
    gtk_style_context_add_class(gtk_widget_get_style_context(row), "ligne-calcul");

    GtkWidget *hb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_set_margin_start(hb, 10);
    gtk_widget_set_margin_end(hb, 10);
    gtk_widget_set_margin_top(hb, 9);
    gtk_widget_set_margin_bottom(hb, 9);

    GtkWidget *ic = charger_icone("accessories-calculator", 20);
    gtk_box_pack_start(GTK_BOX(hb), ic, FALSE, FALSE, 0);

    GtkWidget *badge = gtk_label_new("Calcul");
    gtk_style_context_add_class(gtk_widget_get_style_context(badge), "badge");
    gtk_style_context_add_class(gtk_widget_get_style_context(badge), "badge-dev");
    gtk_box_pack_start(GTK_BOX(hb), badge, FALSE, FALSE, 0);

    char txt[384];
    snprintf(txt, sizeof txt, "%s  =  %s", expr, res);
    GtkWidget *lbl = gtk_label_new(txt);
    gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(lbl), PANGO_ELLIPSIZE_END);
    gtk_style_context_add_class(gtk_widget_get_style_context(lbl), "titre-calcul");
    gtk_box_pack_start(GTK_BOX(hb), lbl, TRUE, TRUE, 0);

    GtkWidget *kbd = gtk_label_new("Entrée · copier");
    gtk_style_context_add_class(gtk_widget_get_style_context(kbd), "touche");
    gtk_box_pack_end(GTK_BOX(hb), kbd, FALSE, FALSE, 0);

    gtk_container_add(GTK_CONTAINER(row), hb);
    return row;
}

static void mettre_a_jour_liste(void) {
    vider_resultats();
    const char *q = gtk_entry_get_text(GTK_ENTRY(g_entry));
    while (*q == ' ' || *q == '\t') q++;

    char calc_out[256];
    if (evaluer_calcul(q, calc_out, sizeof calc_out) && g_n_res < MAX_RESULTATS) {
        Resultat *r = &g_res[g_n_res++];
        r->est_calcul = 1;
        r->action_idx = -1;
        r->calc_expr = strdup(q);
        r->calc_res = strdup(calc_out);
        gtk_container_add(GTK_CONTAINER(g_list), construire_ligne_calcul(q, calc_out));
    }

    char *qnorm = normaliser(q);
    int idx_scores[MAX_ACTIONS];
    int idx_order[MAX_ACTIONS];
    int n_cand = 0;

    for (int i = 0; i < g_n_actions; i++) {
        if (g_groupe != 0 && g_actions[i].groupe != g_groupe) continue;
        int sc = score_action(&g_actions[i], qnorm);
        if (sc > 0) {
            idx_order[n_cand] = i;
            idx_scores[n_cand] = sc;
            n_cand++;
        }
    }
    free(qnorm);

    /* Tri par score décroissant (ordre d'origine préservé à égalité) */
    for (int i = 1; i < n_cand; i++) {
        int oi = idx_order[i], si = idx_scores[i];
        int j = i - 1;
        while (j >= 0 && idx_scores[j] < si) {
            idx_order[j + 1] = idx_order[j];
            idx_scores[j + 1] = idx_scores[j];
            j--;
        }
        idx_order[j + 1] = oi;
        idx_scores[j + 1] = si;
    }

    for (int i = 0; i < n_cand && g_n_res < MAX_RESULTATS; i++) {
        Resultat *r = &g_res[g_n_res++];
        r->est_calcul = 0;
        r->action_idx = idx_order[i];
        r->calc_expr = NULL;
        r->calc_res = NULL;
        gtk_container_add(GTK_CONTAINER(g_list), construire_ligne_action(&g_actions[idx_order[i]]));
    }

    char cbuf[48];
    snprintf(cbuf, sizeof cbuf, "%d %s", g_n_res, g_n_res > 1 ? "actions" : "action");
    gtk_label_set_text(GTK_LABEL(g_count), cbuf);

    gtk_widget_show_all(g_list);
    GtkListBoxRow *first = gtk_list_box_get_row_at_index(GTK_LIST_BOX(g_list), 0);
    if (first) gtk_list_box_select_row(GTK_LIST_BOX(g_list), first);
}

static void executer_selection(void) {
    GtkListBoxRow *row = gtk_list_box_get_selected_row(GTK_LIST_BOX(g_list));
    if (!row) row = gtk_list_box_get_row_at_index(GTK_LIST_BOX(g_list), 0);
    if (!row) return;
    int idx = gtk_list_box_row_get_index(row);
    if (idx < 0 || idx >= g_n_res) return;

    if (g_res[idx].est_calcul) {
        const char *argv[] = {"/usr/libexec/linxos/linxos-calcul-mode", "--copy", g_res[idx].calc_expr, NULL};
        g_spawn_async(NULL, (gchar **)argv, NULL,
                      G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL,
                      NULL, NULL, NULL, NULL);
    } else {
        int ai = g_res[idx].action_idx;
        if (ai >= 0 && ai < g_n_actions) {
            const char *argv[] = {"/bin/sh", "-c", g_actions[ai].cmd, NULL};
            g_spawn_async(NULL, (gchar **)argv, NULL,
                          G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL,
                          NULL, NULL, NULL, NULL);
        }
    }
    gtk_main_quit();
}

static void selectionner_groupe(int g) {
    if (g < 0) g = 6;
    if (g > 6) g = 0;
    g_groupe = g;
    for (int i = 0; i < 7; i++) {
        if (!g_pills[i]) continue;
        GtkStyleContext *sc = gtk_widget_get_style_context(g_pills[i]);
        if (i == g_groupe) gtk_style_context_add_class(sc, "pilule-active");
        else gtk_style_context_remove_class(sc, "pilule-active");
    }
    mettre_a_jour_liste();
    gtk_widget_grab_focus(g_entry);
}

static void on_pill_clicked(GtkButton *b, gpointer data) {
    (void)b;
    selectionner_groupe(GPOINTER_TO_INT(data));
}

static void on_row_activated(GtkListBox *box, GtkListBoxRow *row, gpointer data) {
    (void)box; (void)row; (void)data;
    executer_selection();
}

static void on_entry_changed(GtkEditable *ed, gpointer data) {
    (void)ed; (void)data;
    mettre_a_jour_liste();
}

static gboolean on_key_press(GtkWidget *w, GdkEventKey *ev, gpointer data) {
    (void)w; (void)data;
    if (ev->keyval == GDK_KEY_Escape || ev->keyval == GDK_KEY_Super_L || ev->keyval == GDK_KEY_Super_R ||
        ((ev->state & GDK_CONTROL_MASK) && (ev->keyval == GDK_KEY_g || ev->keyval == GDK_KEY_G))) {
        gtk_main_quit();
        return TRUE;
    }
    if (ev->keyval == GDK_KEY_Return || ev->keyval == GDK_KEY_KP_Enter) {
        executer_selection();
        return TRUE;
    }
    if (ev->keyval == GDK_KEY_Tab || ev->keyval == GDK_KEY_ISO_Left_Tab) {
        int dir = (ev->keyval == GDK_KEY_ISO_Left_Tab || (ev->state & GDK_SHIFT_MASK)) ? -1 : 1;
        selectionner_groupe(g_groupe + dir);
        return TRUE;
    }
    if (ev->keyval == GDK_KEY_Down || ev->keyval == GDK_KEY_Up ||
        ev->keyval == GDK_KEY_Page_Down || ev->keyval == GDK_KEY_Page_Up) {
        if (g_n_res <= 0) return TRUE;
        GtkListBoxRow *cur = gtk_list_box_get_selected_row(GTK_LIST_BOX(g_list));
        int idx = cur ? gtk_list_box_row_get_index(cur) : 0;
        if (ev->keyval == GDK_KEY_Down) idx = (idx + 1) % g_n_res;
        else if (ev->keyval == GDK_KEY_Up) idx = (idx - 1 + g_n_res) % g_n_res;
        else if (ev->keyval == GDK_KEY_Page_Down) { idx += 7; if (idx >= g_n_res) idx = g_n_res - 1; }
        else if (ev->keyval == GDK_KEY_Page_Up) { idx -= 7; if (idx < 0) idx = 0; }
        GtkListBoxRow *nxt = gtk_list_box_get_row_at_index(GTK_LIST_BOX(g_list), idx);
        if (nxt) {
            gtk_list_box_select_row(GTK_LIST_BOX(g_list), nxt);
            GtkAdjustment *adj = gtk_list_box_get_adjustment(GTK_LIST_BOX(g_list));
            if (adj) {
                GtkAllocation alloc;
                gtk_widget_get_allocation(GTK_WIDGET(nxt), &alloc);
                double top = alloc.y;
                double bot = alloc.y + alloc.height;
                double val = gtk_adjustment_get_value(adj);
                double page = gtk_adjustment_get_page_size(adj);
                if (top < val) gtk_adjustment_set_value(adj, top);
                else if (bot > val + page) gtk_adjustment_set_value(adj, bot - page);
            }
        }
        return TRUE;
    }
    return FALSE;
}

static gboolean on_draw_transparent(GtkWidget *w, cairo_t *cr, gpointer data) {
    (void)w; (void)data;
    cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.0);
    cairo_paint(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
    return FALSE;
}

static void appliquer_css(void) {
    const char *css_sombre =
        "window, window.background { background-color: transparent; }\n"
        ".carte {\n"
        "  background-color: rgba(20, 24, 32, 0.97);\n"
        "  border-radius: 14px;\n"
        "  border: 1px solid rgba(255, 255, 255, 0.14);\n"
        "  color: #edf2fa;\n"
        "}\n"
        ".entete {\n"
        "  border-bottom: 1px solid rgba(255, 255, 255, 0.09);\n"
        "  padding: 12px 16px 10px 16px;\n"
        "}\n"
        ".chev { color: #38a3f0; font-size: 20px; font-weight: 700; }\n"
        ".champ {\n"
        "  background: transparent; border: none; box-shadow: none;\n"
        "  color: #f4f7fc; font-size: 15px; caret-color: #38a3f0;\n"
        "}\n"
        ".compteur {\n"
        "  font-size: 11px; color: #96a4b8;\n"
        "  background: rgba(255, 255, 255, 0.07);\n"
        "  border-radius: 999px; padding: 3px 9px;\n"
        "}\n"
        ".barre-pilules {\n"
        "  padding: 8px 14px;\n"
        "  border-bottom: 1px solid rgba(255, 255, 255, 0.07);\n"
        "}\n"
        ".pilule {\n"
        "  background: rgba(255, 255, 255, 0.05);\n"
        "  color: #b7c4d6; border: 1px solid rgba(255, 255, 255, 0.08);\n"
        "  border-radius: 999px; padding: 3px 11px; font-size: 12px;\n"
        "  box-shadow: none; min-height: 22px;\n"
        "}\n"
        ".pilule:hover { background: rgba(255, 255, 255, 0.11); color: #ffffff; }\n"
        ".pilule-active {\n"
        "  background: rgba(56, 163, 240, 0.24);\n"
        "  color: #7cc8ff; border-color: rgba(56, 163, 240, 0.55);\n"
        "  font-weight: 600;\n"
        "}\n"
        "list, scrolledwindow, viewport { background: transparent; }\n"
        ".ligne-action {\n"
        "  border-radius: 9px; margin: 2px 8px; padding: 0;\n"
        "  background: transparent;\n"
        "}\n"
        ".ligne-action:hover { background: rgba(255, 255, 255, 0.06); }\n"
        ".ligne-action:selected {\n"
        "  background: rgba(56, 163, 240, 0.24);\n"
        "  box-shadow: inset 3px 0 0 #38a3f0;\n"
        "}\n"
        ".ligne-calcul { background: rgba(56, 163, 240, 0.12); }\n"
        ".titre-action { font-size: 13px; color: #eef3fb; }\n"
        ".titre-calcul { font-size: 14px; font-weight: 700; color: #7cc8ff; }\n"
        ".badge {\n"
        "  font-size: 10px; font-weight: 600; border-radius: 6px;\n"
        "  padding: 2px 7px;\n"
        "}\n"
        ".badge-win { background: rgba(56, 163, 240, 0.18); color: #7ac7ff; }\n"
        ".badge-dev { background: rgba(74, 222, 128, 0.16); color: #86efac; }\n"
        ".badge-sys { background: rgba(45, 212, 191, 0.16); color: #5eead4; }\n"
        ".badge-sec { background: rgba(251, 191, 36, 0.18); color: #fcd34d; }\n"
        ".badge-net { background: rgba(168, 85, 247, 0.20); color: #d8b4fe; }\n"
        ".badge-ses { background: rgba(248, 113, 113, 0.18); color: #fca5a5; }\n"
        ".touche {\n"
        "  font-family: 'JetBrains Mono', monospace; font-size: 11px;\n"
        "  color: #a9b8cc; background: rgba(255, 255, 255, 0.08);\n"
        "  border: 1px solid rgba(255, 255, 255, 0.12);\n"
        "  border-radius: 5px; padding: 2px 7px;\n"
        "}\n"
        ".pied {\n"
        "  border-top: 1px solid rgba(255, 255, 255, 0.08);\n"
        "  padding: 7px 16px; font-size: 11px; color: #8896aa;\n"
        "}\n";

    GtkCssProvider *prov = gtk_css_provider_new();
    gtk_css_provider_load_from_data(prov, css_sombre, -1, NULL);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(),
                                              GTK_STYLE_PROVIDER(prov),
                                              GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(prov);
}

int main(int argc, char **argv) {
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            puts("Usage : linxos-pal — palette de commandes native C/GTK3 (lit Libellé|icône|commande sur stdin)");
            return 0;
        }
    }

    setlocale(LC_ALL, "");
    setenv("GDK_GL", "disable", 0);
    gtk_init(&argc, &argv);

    charger_actions_stdin();
    if (g_n_actions == 0) return 0;

    appliquer_css();

    g_win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(g_win), "Palette de commandes");
    gtk_window_set_role(GTK_WINDOW(g_win), "linxos-palette");
    gtk_window_set_decorated(GTK_WINDOW(g_win), FALSE);
    gtk_window_set_resizable(GTK_WINDOW(g_win), FALSE);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(g_win), TRUE);
    gtk_window_set_skip_pager_hint(GTK_WINDOW(g_win), TRUE);
    gtk_window_set_keep_above(GTK_WINDOW(g_win), TRUE);
    gtk_window_set_type_hint(GTK_WINDOW(g_win), GDK_WINDOW_TYPE_HINT_DIALOG);
    gtk_widget_set_app_paintable(g_win, TRUE);

    GdkScreen *scr = gtk_widget_get_screen(g_win);
    GdkVisual *vis = gdk_screen_get_rgba_visual(scr);
    if (vis) gtk_widget_set_visual(g_win, vis);

    const int W = 740, H = 548;
    gtk_window_set_default_size(GTK_WINDOW(g_win), W, H);
    gtk_widget_set_size_request(g_win, W, H);

    GdkRectangle geo = {0, 0, 1920, 1080};
    GdkDisplay *disp = gdk_display_get_default();
    if (disp) {
        GdkMonitor *mon = gdk_display_get_primary_monitor(disp);
        if (!mon) mon = gdk_display_get_monitor(disp, 0);
        if (mon) gdk_monitor_get_workarea(mon, &geo);
    }
    int px = geo.x + (geo.width - W) / 2;
    int py = geo.y + (geo.height - H) / 4;
    if (py < geo.y + 36) py = geo.y + 36;
    gtk_window_move(GTK_WINDOW(g_win), px, py);

    g_signal_connect(g_win, "draw", G_CALLBACK(on_draw_transparent), NULL);
    g_signal_connect(g_win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    g_signal_connect(g_win, "key-press-event", G_CALLBACK(on_key_press), NULL);

    GtkWidget *carte = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(carte), "carte");
    gtk_container_add(GTK_CONTAINER(g_win), carte);

    /* En-tête recherche */
    GtkWidget *entete = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_style_context_add_class(gtk_widget_get_style_context(entete), "entete");
    GtkWidget *chev = gtk_label_new("›");
    gtk_style_context_add_class(gtk_widget_get_style_context(chev), "chev");
    gtk_box_pack_start(GTK_BOX(entete), chev, FALSE, FALSE, 0);

    g_entry = gtk_entry_new();
    gtk_entry_set_has_frame(GTK_ENTRY(g_entry), FALSE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(g_entry),
        "Taper une commande, un outil ou un calcul (ex. mosaïque, btrfs, 25 c in f, uuid)…");
    gtk_style_context_add_class(gtk_widget_get_style_context(g_entry), "champ");
    g_signal_connect(g_entry, "changed", G_CALLBACK(on_entry_changed), NULL);
    g_signal_connect(g_entry, "key-press-event", G_CALLBACK(on_key_press), NULL);
    gtk_box_pack_start(GTK_BOX(entete), g_entry, TRUE, TRUE, 0);

    g_count = gtk_label_new("");
    gtk_style_context_add_class(gtk_widget_get_style_context(g_count), "compteur");
    gtk_box_pack_end(GTK_BOX(entete), g_count, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(carte), entete, FALSE, FALSE, 0);

    /* Barre de catégories */
    GtkWidget *barre = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_style_context_add_class(gtk_widget_get_style_context(barre), "barre-pilules");
    for (int i = 0; i < 7; i++) {
        GtkWidget *btn = gtk_button_new_with_label(GROUPE_NOMS[i]);
        gtk_widget_set_can_focus(btn, FALSE);
        gtk_style_context_add_class(gtk_widget_get_style_context(btn), "pilule");
        if (i == 0) gtk_style_context_add_class(gtk_widget_get_style_context(btn), "pilule-active");
        g_signal_connect(btn, "clicked", G_CALLBACK(on_pill_clicked), GINT_TO_POINTER(i));
        gtk_box_pack_start(GTK_BOX(barre), btn, FALSE, FALSE, 0);
        g_pills[i] = btn;
    }
    gtk_box_pack_start(GTK_BOX(carte), barre, FALSE, FALSE, 0);

    /* Liste déroulante */
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_overlay_scrolling(GTK_SCROLLED_WINDOW(scroll), TRUE);
    g_list = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(g_list), GTK_SELECTION_SINGLE);
    gtk_list_box_set_activate_on_single_click(GTK_LIST_BOX(g_list), TRUE);
    g_signal_connect(g_list, "row-activated", G_CALLBACK(on_row_activated), NULL);
    gtk_container_add(GTK_CONTAINER(scroll), g_list);
    gtk_box_pack_start(GTK_BOX(carte), scroll, TRUE, TRUE, 0);

    /* Pied de carte */
    GtkWidget *pied = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(pied), "pied");
    GtkWidget *aide = gtk_label_new("↑↓ naviguer  ·  Entrée exécuter  ·  Tab catégorie  ·  Échap fermer");
    gtk_label_set_xalign(GTK_LABEL(aide), 0.0f);
    gtk_box_pack_start(GTK_BOX(pied), aide, TRUE, TRUE, 0);
    GtkWidget *marque = gtk_label_new("Palette Expert · Lynx OS");
    gtk_box_pack_end(GTK_BOX(pied), marque, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(carte), pied, FALSE, FALSE, 0);

    mettre_a_jour_liste();
    gtk_widget_show_all(g_win);
    gtk_window_present_with_time(GTK_WINDOW(g_win), GDK_CURRENT_TIME);
    gtk_widget_grab_focus(g_entry);

    malloc_trim(0);
    gtk_main();
    return 0;
}
