/* Lynx OS (interface Windows 11) : Menu Démarrer natif C / GTK3 (Fluent Design).
 *
 * Modes :
 *   linxos-menu            menu Démarrer complet (recherche + calcul en direct, Épinglé 6x3, Récents locaux, pied)
 *   linxos-menu --toutes   vue alphabétique de toutes les applications
 *   linxos-menu --recents  vue des fichiers récents locaux (100 % hors ligne, zéro pub)
 *   linxos-menu --alim     menu d'alimentation Fluent compact (Verrouiller, Veille, Déconnexion, Redémarrer, Arrêter)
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
#include <sys/stat.h>
#include <unistd.h>

#define MAX_APPS 512
#define MAX_RECENTS 32
#define MAX_RESULTATS 24

typedef struct {
    int idx;
    char *nom;
    char *icone;
    char *meta;
    char *nom_norm;
    char *meta_norm;
} AppItem;

typedef struct {
    char *affiche;
    char *nom;
    char *sous;
    char *icone;
    char *chemin;
    char *norm;
} FileItem;

enum {
    RES_CALCUL = 1,
    RES_APP = 2,
    RES_FICHIER = 3
};

typedef struct {
    int type;
    int app_idx;
    char *texte;
    char *cible;
} SearchRow;

static AppItem apps_ep[MAX_APPS];
static int n_ep = 0;
static AppItem apps_all[MAX_APPS];
static int n_all = 0;
static FileItem recents[MAX_RECENTS];
static int n_recents = 0;

static SearchRow resultats[MAX_RESULTATS];
static int n_resultats = 0;

static int g_fr = 1;
static int g_sombre = 0;
static GtkWidget *g_win = NULL;
static GtkWidget *g_entry = NULL;
static GtkWidget *g_stack = NULL;
static GtkWidget *g_search_list = NULL;
static const char *g_base_page = "epingles";

static void lancer_async(const char *const argv[]) {
    g_spawn_async(NULL, (gchar **)argv, NULL,
                  G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL,
                  NULL, NULL, NULL, NULL);
}

/* Normalisation UTF-8 (minuscules + repli d'accents français) pour la recherche instantanée. */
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

static GtkWidget *charger_icone(const char *nom, int taille, const char *repli) {
    GdkPixbuf *pb = NULL;
    if (nom && *nom) {
        if (nom[0] == '/') {
            pb = gdk_pixbuf_new_from_file_at_scale(nom, taille, taille, TRUE, NULL);
        } else {
            GtkIconTheme *theme = gtk_icon_theme_get_default();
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
    if (!pb && repli) {
        GtkIconTheme *theme = gtk_icon_theme_get_default();
        pb = gtk_icon_theme_load_icon(theme, repli, taille, GTK_ICON_LOOKUP_FORCE_SIZE, NULL);
    }
    GtkWidget *img;
    if (pb) {
        img = gtk_image_new_from_pixbuf(pb);
        g_object_unref(pb);
    } else {
        img = gtk_image_new_from_icon_name(repli ? repli : "application-x-executable", GTK_ICON_SIZE_DND);
        gtk_image_set_pixel_size(GTK_IMAGE(img), taille);
    }
    return img;
}

/* Parse les lignes rofi de linxos-lanceur (<nom>\0icon\x1f...\x1finfo\x1f...\x1fmeta\x1f...\n). */
static void parse_ligne_lanceur(const char *line, ssize_t nread,
                                const char **out_nom, char *icone, size_t ic_sz,
                                char *info, size_t in_sz, char *meta, size_t me_sz) {
    icone[0] = '\0';
    info[0] = '\0';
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
        } else if (klen == 4 && !memcmp(p, "info", 4)) {
            size_t c = vlen < in_sz - 1 ? vlen : in_sz - 1;
            memcpy(info, val, c);
            info[c] = '\0';
        } else if (klen == 4 && !memcmp(p, "meta", 4)) {
            size_t c = vlen < me_sz - 1 ? vlen : me_sz - 1;
            memcpy(meta, val, c);
            meta[c] = '\0';
        }
        if (!next) break;
        p = next + 1;
    }
}

static int charger_apps(const char *vue, AppItem *dest, int max_n) {
    char cmd[128];
    snprintf(cmd, sizeof cmd, "linxos-lanceur liste %s 2>/dev/null", vue);
    FILE *fp = popen(cmd, "r");
    if (!fp) return 0;
    char *line = NULL;
    size_t cap = 0;
    ssize_t nread;
    int n = 0;
    while (n < max_n && (nread = getline(&line, &cap, fp)) > 0) {
        const char *nom = NULL;
        char icone[256], info[512], meta[512];
        parse_ligne_lanceur(line, nread, &nom, icone, sizeof icone, info, sizeof info, meta, sizeof meta);
        if (!nom || !*nom) continue;
        dest[n].idx = n;
        dest[n].nom = strdup(nom);
        dest[n].icone = strdup(icone);
        dest[n].meta = strdup(meta);
        dest[n].nom_norm = normaliser(nom);
        dest[n].meta_norm = normaliser(meta);
        n++;
    }
    free(line);
    pclose(fp);
    return n;
}

static void ajouter_recent_dossier(const char *nom, const char *icone, const char *chemin, const char *sous) {
    if (n_recents >= MAX_RECENTS) return;
    struct stat st;
    if (stat(chemin, &st) != 0 || !S_ISDIR(st.st_mode)) return;
    for (int i = 0; i < n_recents; i++) {
        if (!strcmp(recents[i].chemin, chemin)) return;
    }
    recents[n_recents].affiche = strdup(nom);
    recents[n_recents].nom = strdup(nom);
    recents[n_recents].sous = strdup(sous);
    recents[n_recents].icone = strdup(icone);
    recents[n_recents].chemin = strdup(chemin);
    recents[n_recents].norm = normaliser(nom);
    n_recents++;
}

static void charger_recents(void) {
    FILE *fp = popen("linxos-lanceur recents 15 2>/dev/null", "r");
    if (fp) {
        char *line = NULL;
        size_t cap = 0;
        ssize_t nread;
        while (n_recents < MAX_RECENTS && (nread = getline(&line, &cap, fp)) > 0) {
            const char *affiche = NULL;
            char icone[256], info[1024], meta[1024];
            parse_ligne_lanceur(line, nread, &affiche, icone, sizeof icone, info, sizeof info, meta, sizeof meta);
            if (!affiche || !*affiche || !*info) continue;
            const char *base = strrchr(info, '/');
            base = base ? base + 1 : affiche;
            const char *sep = strstr(affiche, "  ·  ");
            const char *sous = sep ? sep + 6 : "~";
            recents[n_recents].affiche = strdup(affiche);
            recents[n_recents].nom = strdup(base);
            recents[n_recents].sous = strdup(sous);
            recents[n_recents].icone = strdup(*icone ? icone : "text-x-generic");
            recents[n_recents].chemin = strdup(info);
            recents[n_recents].norm = normaliser(affiche);
            n_recents++;
        }
        free(line);
        pclose(fp);
    }

    /* Sur un compte tout neuf sans document, compléter avec les dossiers personnels locaux. */
    if (n_recents < 4) {
        const char *home = getenv("HOME");
        if (home && *home) {
            const char *const noms[][3] = {
                {"Documents", "folder-documents", "Documents"},
                {"Téléchargements", "folder-download", "Téléchargements"},
                {"Images", "folder-pictures", "Images"},
                {"Musique", "folder-music", "Musique"},
                {"Vidéos", "folder-videos", "Vidéos"},
                {"Downloads", "folder-download", "Downloads"},
                {"Pictures", "folder-pictures", "Pictures"},
            };
            const char *sous = g_fr ? "Dossier personnel" : "Home folder";
            for (size_t i = 0; i < sizeof(noms) / sizeof(noms[0]) && n_recents < 6; i++) {
                char p[1024];
                snprintf(p, sizeof p, "%s/%s", home, noms[i][2]);
                ajouter_recent_dossier(noms[i][0], noms[i][1], p, sous);
            }
        }
    }
}

static int peut_calculer(const char *q) {
    if (!q) return 0;
    while (*q == ' ' || *q == '\t') q++;
    size_t l = strlen(q);
    if (l < 2 || l > 128) return 0;
    if (!strncasecmp(q, "heure ", 6) || !strncasecmp(q, "time ", 5) ||
        !strncasecmp(q, "mdp", 3) || !strncasecmp(q, "pass", 4) ||
        !strncasecmp(q, "uuid", 4) || !strncasecmp(q, "semaine", 7) ||
        !strncasecmp(q, "week", 4) || !strncasecmp(q, "rgb(", 4) ||
        !strncasecmp(q, "hsl(", 4) || q[0] == '#' || q[0] == '=' ||
        q[0] == '+' || q[0] == '-') {
        return 1;
    }
    int a_chiffre = 0, a_op = 0;
    for (size_t i = 0; i < l; i++) {
        unsigned char c = (unsigned char)q[i];
        if (isdigit(c)) a_chiffre = 1;
        if (strchr("+-*/%^()=#", c)) a_op = 1;
    }
    if (a_chiffre && (a_op || strstr(q, " in ") || strstr(q, " en ") || strstr(q, " to ") ||
                      strstr(q, " de ") || strstr(q, " of ") || strchr(q, ' '))) {
        return 1;
    }
    return 0;
}

static int evaluer_calcul(const char *expr, char *out, size_t out_sz) {
    out[0] = '\0';
    if (!peut_calculer(expr)) return 0;
    gchar *argv[] = {"/usr/libexec/linxos/linxos-calcul-mode", "--eval", (gchar *)expr, NULL};
    gchar *std_out = NULL;
    gint status = 0;
    if (!g_spawn_sync(NULL, argv, NULL, G_SPAWN_STDERR_TO_DEV_NULL, NULL, NULL,
                      &std_out, NULL, &status, NULL)) {
        return 0;
    }
    int ok = 0;
    if (status == 0 && std_out && *std_out) {
        size_t l = strlen(std_out);
        while (l > 0 && (std_out[l - 1] == '\n' || std_out[l - 1] == '\r')) std_out[--l] = '\0';
        if (l > 0) {
            snprintf(out, out_sz, "%s", std_out);
            ok = 1;
        }
    }
    g_free(std_out);
    return ok;
}

static void lancer_app_vue(const char *vue, int idx) {
    char num[16];
    snprintf(num, sizeof num, "%d", idx);
    const char *cmd[] = {"linxos-lanceur", "lancer", vue, num, NULL};
    lancer_async(cmd);
    gtk_main_quit();
}

static void ouvrir_chemin(const char *chemin) {
    const char *cmd[] = {"linxos-lanceur", "ouvrir", chemin, NULL};
    lancer_async(cmd);
    gtk_main_quit();
}

static void copier_calcul(const char *expr) {
    const char *cmd[] = {"/usr/libexec/linxos/linxos-calcul-mode", "--copy", expr, NULL};
    lancer_async(cmd);
    gtk_main_quit();
}

static void sur_clic_epingle(GtkWidget *w, gpointer data) {
    (void)w;
    lancer_app_vue("epingles", GPOINTER_TO_INT(data));
}

static void sur_clic_toute(GtkWidget *w, gpointer data) {
    (void)w;
    lancer_app_vue("toutes", GPOINTER_TO_INT(data));
}

static void sur_clic_recent(GtkWidget *w, gpointer data) {
    (void)w;
    int i = GPOINTER_TO_INT(data);
    if (i >= 0 && i < n_recents) ouvrir_chemin(recents[i].chemin);
}

static void sur_voir_page(GtkWidget *w, gpointer data) {
    (void)w;
    const char *page = (const char *)data;
    g_base_page = page;
    gtk_entry_set_text(GTK_ENTRY(g_entry), "");
    gtk_stack_set_visible_child_name(GTK_STACK(g_stack), page);
    gtk_widget_grab_focus(g_entry);
}

static void sur_ouvrir_alim(GtkWidget *w, gpointer data) {
    (void)w;
    (void)data;
    const char *cmd[] = {"/usr/bin/linxos-demarrer", "--alim", NULL};
    lancer_async(cmd);
    gtk_main_quit();
}

static void sur_ouvrir_parametres(GtkWidget *w, gpointer data) {
    (void)w;
    (void)data;
    const char *cmd[] = {"/usr/bin/linxos-parametres", NULL};
    lancer_async(cmd);
    gtk_main_quit();
}

static void sur_verrouiller(GtkWidget *w, gpointer data) {
    (void)w;
    (void)data;
    const char *cmd[] = {"xflock4", NULL};
    lancer_async(cmd);
    gtk_main_quit();
}

static void vider_resultats(void) {
    for (int i = 0; i < n_resultats; i++) {
        free(resultats[i].texte);
        free(resultats[i].cible);
    }
    n_resultats = 0;
    GList *ch = gtk_container_get_children(GTK_CONTAINER(g_search_list));
    for (GList *it = ch; it; it = it->next) gtk_widget_destroy(GTK_WIDGET(it->data));
    g_list_free(ch);
}

static void executer_resultat(int pos) {
    if (pos < 0 || pos >= n_resultats) return;
    SearchRow *r = &resultats[pos];
    if (r->type == RES_CALCUL) copier_calcul(r->cible);
    else if (r->type == RES_APP) lancer_app_vue("toutes", r->app_idx);
    else if (r->type == RES_FICHIER) ouvrir_chemin(r->cible);
}

static void sur_row_active(GtkListBox *box, GtkListBoxRow *row, gpointer data) {
    (void)box;
    (void)data;
    if (!row) return;
    int pos = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(row), "res-idx"));
    executer_resultat(pos);
}

static void ajouter_ligne_recherche(int type, int app_idx, const char *icone, const char *repli,
                                    const char *titre, const char *sous, const char *badge,
                                    const char *cible, int accent) {
    if (n_resultats >= MAX_RESULTATS) return;
    int pos = n_resultats++;
    resultats[pos].type = type;
    resultats[pos].app_idx = app_idx;
    resultats[pos].texte = strdup(titre);
    resultats[pos].cible = strdup(cible ? cible : "");

    GtkWidget *row = gtk_list_box_row_new();
    g_object_set_data(G_OBJECT(row), "res-idx", GINT_TO_POINTER(pos));
    gtk_style_context_add_class(gtk_widget_get_style_context(row), accent ? "res-row-calc" : "res-row");

    GtkWidget *hb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_style_context_add_class(gtk_widget_get_style_context(hb), "res-box");
    GtkWidget *ic = charger_icone(icone, accent ? 26 : 24, repli);
    gtk_box_pack_start(GTK_BOX(hb), ic, FALSE, FALSE, 0);

    GtkWidget *vb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    GtkWidget *lt = gtk_label_new(titre);
    gtk_label_set_xalign(GTK_LABEL(lt), 0.0);
    gtk_label_set_ellipsize(GTK_LABEL(lt), PANGO_ELLIPSIZE_END);
    gtk_style_context_add_class(gtk_widget_get_style_context(lt), accent ? "res-calc-val" : "res-titre");
    gtk_box_pack_start(GTK_BOX(vb), lt, FALSE, FALSE, 0);

    if (sous && *sous) {
        char propre[160];
        snprintf(propre, sizeof propre, "%s", sous);
        char *semi = strchr(propre, ';');
        if (semi) {
            /* Couper la liste brute de mots-clés .desktop pour garder un sous-titre lisible */
            while (semi > propre && semi[-1] != ' ') semi--;
            if (semi > propre + 3) *semi = '\0';
            else snprintf(propre, sizeof propre, "%s", g_fr ? "Application" : "Application");
        }
        GtkWidget *ls = gtk_label_new(propre);
        gtk_label_set_xalign(GTK_LABEL(ls), 0.0);
        gtk_label_set_ellipsize(GTK_LABEL(ls), PANGO_ELLIPSIZE_END);
        gtk_style_context_add_class(gtk_widget_get_style_context(ls), "res-sous");
        gtk_box_pack_start(GTK_BOX(vb), ls, FALSE, FALSE, 0);
    }
    gtk_box_pack_start(GTK_BOX(hb), vb, TRUE, TRUE, 0);

    if (badge && *badge) {
        GtkWidget *lb = gtk_label_new(badge);
        gtk_style_context_add_class(gtk_widget_get_style_context(lb), "res-badge");
        gtk_box_pack_end(GTK_BOX(hb), lb, FALSE, FALSE, 0);
    }

    gtk_container_add(GTK_CONTAINER(row), hb);
    gtk_list_box_insert(GTK_LIST_BOX(g_search_list), row, -1);
}

static void sur_recherche(GtkEditable *ed, gpointer data) {
    (void)data;
    const char *q = gtk_entry_get_text(GTK_ENTRY(ed));
    while (q && (*q == ' ' || *q == '\t')) q++;
    if (!q || !*q) {
        vider_resultats();
        gtk_stack_set_visible_child_name(GTK_STACK(g_stack), g_base_page);
        return;
    }

    vider_resultats();
    char calc[256];
    if (evaluer_calcul(q, calc, sizeof calc)) {
        ajouter_ligne_recherche(RES_CALCUL, -1, "accessories-calculator", "accessories-calculator",
                                calc, q, g_fr ? "Entrée : copier" : "Enter: copy", q, 1);
    }

    char *qn = normaliser(q);
    int passes_idx[MAX_APPS];
    int nb_m = 0;

    /* Priorité 1 : préfixe exact du nom ; Priorité 2 : sous-chaîne du nom ; Priorité 3 : métadonnées */
    for (int prio = 0; prio < 3 && nb_m < 12; prio++) {
        for (int i = 0; i < n_all && nb_m < 12; i++) {
            int match = 0;
            if (prio == 0) match = (strncmp(apps_all[i].nom_norm, qn, strlen(qn)) == 0);
            else if (prio == 1) match = (strstr(apps_all[i].nom_norm, qn) != NULL);
            else match = (strstr(apps_all[i].meta_norm, qn) != NULL);
            if (!match) continue;
            int deja = 0;
            for (int k = 0; k < nb_m; k++) if (passes_idx[k] == i) deja = 1;
            if (deja) continue;
            passes_idx[nb_m++] = i;
            ajouter_ligne_recherche(RES_APP, apps_all[i].idx, apps_all[i].icone,
                                    "application-x-executable", apps_all[i].nom,
                                    apps_all[i].meta[0] ? apps_all[i].meta : (g_fr ? "Application" : "Application"),
                                    g_fr ? "Application" : "App", "", 0);
        }
    }

    int nb_f = 0;
    for (int i = 0; i < n_recents && nb_f < 6; i++) {
        if (strstr(recents[i].norm, qn)) {
            ajouter_ligne_recherche(RES_FICHIER, -1, recents[i].icone, "text-x-generic",
                                    recents[i].nom, recents[i].sous,
                                    g_fr ? "Fichier" : "File", recents[i].chemin, 0);
            nb_f++;
        }
    }
    free(qn);

    if (n_resultats == 0) {
        GtkWidget *vide = gtk_label_new(g_fr ? "Aucun résultat local pour cette recherche"
                                             : "No local results for this search");
        gtk_style_context_add_class(gtk_widget_get_style_context(vide), "vide-txt");
        gtk_list_box_insert(GTK_LIST_BOX(g_search_list), vide, -1);
    }

    gtk_widget_show_all(g_search_list);
    if (n_resultats > 0) {
        GtkListBoxRow *first = gtk_list_box_get_row_at_index(GTK_LIST_BOX(g_search_list), 0);
        if (first) gtk_list_box_select_row(GTK_LIST_BOX(g_search_list), first);
    }
    gtk_stack_set_visible_child_name(GTK_STACK(g_stack), "recherche");
}

static void sur_entree_validee(GtkEntry *ed, gpointer data) {
    (void)data;
    const char *q = gtk_entry_get_text(ed);
    while (q && (*q == ' ' || *q == '\t')) q++;
    if (q && *q) {
        if (n_resultats > 0) {
            GtkListBoxRow *sel = gtk_list_box_get_selected_row(GTK_LIST_BOX(g_search_list));
            int pos = sel ? GPOINTER_TO_INT(g_object_get_data(G_OBJECT(sel), "res-idx")) : 0;
            executer_resultat(pos);
        } else {
            copier_calcul(q);
        }
        return;
    }
    if (!strcmp(g_base_page, "epingles") && n_ep > 0) lancer_app_vue("epingles", 0);
    else if (!strcmp(g_base_page, "toutes") && n_all > 0) lancer_app_vue("toutes", 0);
    else if (!strcmp(g_base_page, "recents") && n_recents > 0) ouvrir_chemin(recents[0].chemin);
}

static gboolean sur_touche(GtkWidget *w, GdkEventKey *ev, gpointer data) {
    (void)w;
    (void)data;
    if (ev->keyval == GDK_KEY_Escape || ev->keyval == GDK_KEY_Super_L || ev->keyval == GDK_KEY_Super_R) {
        gtk_main_quit();
        return TRUE;
    }
    if (g_stack && (ev->state & GDK_MOD1_MASK)) {
        if (ev->keyval == GDK_KEY_1) {
            sur_ouvrir_alim(NULL, NULL);
            return TRUE;
        }
        if (ev->keyval == GDK_KEY_2) {
            sur_voir_page(NULL, (gpointer)"toutes");
            return TRUE;
        }
        if (ev->keyval == GDK_KEY_3) {
            sur_voir_page(NULL, (gpointer)(strcmp(g_base_page, "epingles") ? "epingles" : "recents"));
            return TRUE;
        }
    }
    if (g_stack && !strcmp(gtk_stack_get_visible_child_name(GTK_STACK(g_stack)), "recherche") && n_resultats > 0) {
        if (ev->keyval == GDK_KEY_Down || ev->keyval == GDK_KEY_Up) {
            GtkListBoxRow *sel = gtk_list_box_get_selected_row(GTK_LIST_BOX(g_search_list));
            int cur = sel ? gtk_list_box_row_get_index(sel) : 0;
            int nxt = cur + (ev->keyval == GDK_KEY_Down ? 1 : -1);
            if (nxt < 0) nxt = n_resultats - 1;
            if (nxt >= n_resultats) nxt = 0;
            GtkListBoxRow *r = gtk_list_box_get_row_at_index(GTK_LIST_BOX(g_search_list), nxt);
            if (r) gtk_list_box_select_row(GTK_LIST_BOX(g_search_list), r);
            return TRUE;
        }
    }
    return FALSE;
}

static void placer_centre_bas(GtkWidget *win, int decalage_x) {
    GdkDisplay *disp = gdk_display_get_default();
    GdkMonitor *mon = gdk_display_get_primary_monitor(disp);
    if (!mon) mon = gdk_display_get_monitor(disp, 0);
    if (!mon) return;
    GdkRectangle geo;
    gdk_monitor_get_workarea(mon, &geo);
    if (geo.width <= 0 || geo.height <= 0) gdk_monitor_get_geometry(mon, &geo);
    int w = 0, h = 0;
    gtk_window_get_size(GTK_WINDOW(win), &w, &h);
    int x = geo.x + (geo.width - w) / 2 + decalage_x;
    int y = geo.y + geo.height - h - 12;
    if (x < geo.x + 8) x = geo.x + 8;
    if (x + w > geo.x + geo.width - 8) x = geo.x + geo.width - w - 8;
    if (y < geo.y + 8) y = geo.y + 8;
    gtk_window_move(GTK_WINDOW(win), x, y);
    malloc_trim(0);
}

static gboolean sur_map_menu(GtkWidget *win, GdkEvent *ev, gpointer data) {
    (void)ev;
    placer_centre_bas(win, GPOINTER_TO_INT(data));
    gtk_window_present(GTK_WINDOW(win));
    if (g_entry) gtk_widget_grab_focus(g_entry);
    return FALSE;
}

static void appliquer_css(int sombre) {
    const char *css = sombre
        ? "window.menu { background-color: #202026; color: #f3f3f7; font-family: Inter, sans-serif; }\n"
          "window.menu.compose { background-color: transparent; }\n"
          ".cadre { background-color: rgba(32, 32, 38, 0.97); border: 1px solid rgba(255,255,255,0.14); border-radius: 0px; }\n"
          "window.menu.compose .cadre { border-radius: 12px; }\n"
          ".corps { padding: 20px 24px 14px 24px; }\n"
          "entry.search { background: #2b2b34; color: #f3f3f7; border: 1px solid rgba(255,255,255,0.12); border-bottom: 2px solid #4cc2ff; border-radius: 20px; padding: 8px 16px; font-size: 13px; box-shadow: none; }\n"
          "entry.search image.left { margin-right: 8px; opacity: 0.72; }\n"
          "entry.search:focus { background: #30303b; border-color: rgba(76,194,255,0.55); border-bottom-color: #4cc2ff; }\n"
          ".sec-titre { font-size: 13px; font-weight: 600; color: #f3f3f7; }\n"
          "button.pill { background: rgba(255,255,255,0.08); border: 1px solid rgba(255,255,255,0.12); border-radius: 6px; padding: 4px 11px; font-size: 11.5px; color: #e8e8f0; box-shadow: none; background-image: none; }\n"
          "button.pill:hover { background: rgba(255,255,255,0.14); }\n"
          "button.tuile-app { background: transparent; border: 1px solid transparent; border-radius: 8px; padding: 8px 4px; min-height: 76px; color: #f0f0f6; box-shadow: none; background-image: none; }\n"
          "button.tuile-app:hover, button.tuile-app:focus { background: rgba(255,255,255,0.10); border-color: rgba(255,255,255,0.08); }\n"
          ".app-lbl { font-size: 11px; color: #ececf4; }\n"
          "button.recent-btn { background: transparent; border: 1px solid transparent; border-radius: 8px; padding: 7px 10px; color: #f0f0f6; box-shadow: none; background-image: none; }\n"
          "button.recent-btn:hover, button.recent-btn:focus { background: rgba(255,255,255,0.09); border-color: rgba(255,255,255,0.07); }\n"
          ".rec-nom { font-size: 12px; font-weight: 500; color: #f3f3f7; }\n"
          ".rec-sous { font-size: 10.5px; color: #9c9eac; }\n"
          "button.liste-btn { background: transparent; border: none; border-radius: 7px; padding: 7px 10px; color: #f0f0f6; box-shadow: none; background-image: none; }\n"
          "button.liste-btn:hover, button.liste-btn:focus { background: rgba(255,255,255,0.10); }\n"
          ".pied { background: rgba(24, 24, 30, 0.98); border-top: 1px solid rgba(255,255,255,0.08); border-radius: 0px; padding: 10px 24px; }\n"
          "window.menu.compose .pied { border-radius: 0 0 11px 11px; }\n"
          "button.pied-btn { background: transparent; border: none; border-radius: 7px; padding: 6px 10px; color: #f0f0f6; box-shadow: none; background-image: none; }\n"
          "button.pied-btn:hover { background: rgba(255,255,255,0.10); }\n"
          ".compte-nom { font-size: 12.5px; font-weight: 500; color: #ececf4; }\n"
          "list.res-list { background: transparent; }\n"
          "list.res-list row { border-radius: 8px; margin: 2px 0; padding: 0; background: transparent; }\n"
          "list.res-list row:selected { background: rgba(76, 194, 255, 0.22); }\n"
          "list.res-list row:hover { background: rgba(255, 255, 255, 0.08); }\n"
          "list.res-list row.res-row-calc { background: rgba(76, 194, 255, 0.14); border: 1px solid rgba(76, 194, 255, 0.35); }\n"
          ".res-box { padding: 8px 12px; }\n"
          ".res-titre { font-size: 13px; font-weight: 500; color: #f3f3f7; }\n"
          ".res-calc-val { font-size: 16px; font-weight: 700; color: #70d2ff; }\n"
          ".res-sous { font-size: 11px; color: #a4a6b4; }\n"
          ".res-badge { font-size: 10.5px; color: #c4c6d4; background: rgba(255,255,255,0.08); border-radius: 5px; padding: 2px 7px; }\n"
          ".vide-txt { font-size: 12.5px; color: #9c9eac; padding: 32px 12px; }\n"
          ".alim-pad { padding: 10px; }\n"
          ".alim-titre { font-size: 12px; font-weight: 600; color: #a4a6b4; padding: 4px 10px 6px 10px; }\n"
        : "window.menu { background-color: #f3f5fa; color: #1b1b1f; font-family: Inter, sans-serif; }\n"
          "window.menu.compose { background-color: transparent; }\n"
          ".cadre { background-color: rgba(243, 245, 250, 0.97); border: 1px solid rgba(0,0,0,0.13); border-radius: 0px; }\n"
          "window.menu.compose .cadre { border-radius: 12px; }\n"
          ".corps { padding: 20px 24px 14px 24px; }\n"
          "entry.search { background: #ffffff; color: #1b1b1f; border: 1px solid rgba(0,0,0,0.12); border-bottom: 2px solid #0067c0; border-radius: 20px; padding: 8px 16px; font-size: 13px; box-shadow: none; }\n"
          "entry.search image.left { margin-right: 8px; opacity: 0.65; }\n"
          "entry.search:focus { background: #ffffff; border-color: rgba(0,103,192,0.45); border-bottom-color: #0067c0; }\n"
          ".sec-titre { font-size: 13px; font-weight: 600; color: #1b1b1f; }\n"
          "button.pill { background: #ffffff; border: 1px solid rgba(0,0,0,0.11); border-radius: 6px; padding: 4px 11px; font-size: 11.5px; color: #1b1b1f; box-shadow: none; background-image: none; }\n"
          "button.pill:hover { background: #eaedf5; }\n"
          "button.tuile-app { background: transparent; border: 1px solid transparent; border-radius: 8px; padding: 8px 4px; min-height: 76px; color: #1b1b1f; box-shadow: none; background-image: none; }\n"
          "button.tuile-app:hover, button.tuile-app:focus { background: rgba(255,255,255,0.85); border-color: rgba(0,0,0,0.08); }\n"
          ".app-lbl { font-size: 11px; color: #1f1f24; }\n"
          "button.recent-btn { background: transparent; border: 1px solid transparent; border-radius: 8px; padding: 7px 10px; color: #1b1b1f; box-shadow: none; background-image: none; }\n"
          "button.recent-btn:hover, button.recent-btn:focus { background: rgba(255,255,255,0.85); border-color: rgba(0,0,0,0.07); }\n"
          ".rec-nom { font-size: 12px; font-weight: 500; color: #1b1b1f; }\n"
          ".rec-sous { font-size: 10.5px; color: #5e6270; }\n"
          "button.liste-btn { background: transparent; border: none; border-radius: 7px; padding: 7px 10px; color: #1b1b1f; box-shadow: none; background-image: none; }\n"
          "button.liste-btn:hover, button.liste-btn:focus { background: rgba(0,0,0,0.06); }\n"
          ".pied { background: rgba(233, 237, 245, 0.98); border-top: 1px solid rgba(0,0,0,0.08); border-radius: 0px; padding: 10px 24px; }\n"
          "window.menu.compose .pied { border-radius: 0 0 11px 11px; }\n"
          "button.pied-btn { background: transparent; border: none; border-radius: 7px; padding: 6px 10px; color: #1b1b1f; box-shadow: none; background-image: none; }\n"
          "button.pied-btn:hover { background: rgba(0,0,0,0.07); }\n"
          ".compte-nom { font-size: 12.5px; font-weight: 500; color: #1b1b1f; }\n"
          "list.res-list { background: transparent; }\n"
          "list.res-list row { border-radius: 8px; margin: 2px 0; padding: 0; background: transparent; }\n"
          "list.res-list row:selected { background: rgba(0, 103, 192, 0.14); }\n"
          "list.res-list row:hover { background: rgba(0, 0, 0, 0.05); }\n"
          "list.res-list row.res-row-calc { background: rgba(0, 103, 192, 0.10); border: 1px solid rgba(0, 103, 192, 0.30); }\n"
          ".res-box { padding: 8px 12px; }\n"
          ".res-titre { font-size: 13px; font-weight: 500; color: #1b1b1f; }\n"
          ".res-calc-val { font-size: 16px; font-weight: 700; color: #0058a8; }\n"
          ".res-sous { font-size: 11px; color: #5e6270; }\n"
          ".res-badge { font-size: 10.5px; color: #3a3e4c; background: rgba(0,0,0,0.07); border-radius: 5px; padding: 2px 7px; }\n"
          ".vide-txt { font-size: 12.5px; color: #5e6270; padding: 32px 12px; }\n"
          ".alim-pad { padding: 10px; }\n"
          ".alim-titre { font-size: 12px; font-weight: 600; color: #5e6270; padding: 4px 10px 6px 10px; }\n";

    GtkCssProvider *prov = gtk_css_provider_new();
    gtk_css_provider_load_from_data(prov, css, -1, NULL);
    gtk_style_context_add_provider_for_screen(
        gdk_screen_get_default(), GTK_STYLE_PROVIDER(prov),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(prov);
}

static void sur_action_alim(GtkWidget *w, gpointer data) {
    (void)w;
    int id = GPOINTER_TO_INT(data);
    if (id == 0) {
        const char *c[] = {"xflock4", NULL};
        lancer_async(c);
    } else if (id == 1) {
        const char *c[] = {"systemctl", "suspend", NULL};
        lancer_async(c);
    } else if (id == 2) {
        const char *c[] = {"xfce4-session-logout", "--logout", "--fast", NULL};
        lancer_async(c);
    } else if (id == 3) {
        const char *c[] = {"xfce4-session-logout", "--reboot", "--fast", NULL};
        lancer_async(c);
    } else if (id == 4) {
        const char *c[] = {"xfce4-session-logout", "--halt", "--fast", NULL};
        lancer_async(c);
    }
    gtk_main_quit();
}

static int mode_alim(int compose) {
    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(win), g_fr ? "Alimentation" : "Power");
    gtk_window_set_decorated(GTK_WINDOW(win), FALSE);
    gtk_window_set_resizable(GTK_WINDOW(win), FALSE);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(win), TRUE);
    gtk_window_set_skip_pager_hint(GTK_WINDOW(win), TRUE);
    gtk_window_set_keep_above(GTK_WINDOW(win), TRUE);
    gtk_window_set_type_hint(GTK_WINDOW(win), GDK_WINDOW_TYPE_HINT_DIALOG);
    gtk_widget_set_size_request(win, 248, -1);
    gtk_style_context_add_class(gtk_widget_get_style_context(win), "menu");
    if (compose) {
        gtk_style_context_add_class(gtk_widget_get_style_context(win), "compose");
        GdkVisual *vis = gdk_screen_get_rgba_visual(gtk_widget_get_screen(win));
        if (vis) gtk_widget_set_visual(win, vis);
    }

    GtkWidget *cadre = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_style_context_add_class(gtk_widget_get_style_context(cadre), "cadre");
    gtk_style_context_add_class(gtk_widget_get_style_context(cadre), "alim-pad");
    gtk_container_add(GTK_CONTAINER(win), cadre);

    GtkWidget *lt = gtk_label_new(g_fr ? "Alimentation" : "Power");
    gtk_label_set_xalign(GTK_LABEL(lt), 0.0);
    gtk_style_context_add_class(gtk_widget_get_style_context(lt), "alim-titre");
    gtk_box_pack_start(GTK_BOX(cadre), lt, FALSE, FALSE, 0);

    const char *const items[][3] = {
        {"system-lock-screen-symbolic", "Verrouiller", "Lock"},
        {"weather-clear-night-symbolic", "Mettre en veille", "Sleep"},
        {"system-log-out-symbolic", "Se déconnecter", "Sign out"},
        {"system-reboot-symbolic", "Redémarrer", "Restart"},
        {"system-shutdown-symbolic", "Arrêter", "Shut down"},
    };
    for (int i = 0; i < 5; i++) {
        GtkWidget *b = gtk_button_new();
        gtk_style_context_add_class(gtk_widget_get_style_context(b), "liste-btn");
        GtkWidget *hb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
        GtkWidget *ic = gtk_image_new_from_icon_name(items[i][0], GTK_ICON_SIZE_MENU);
        GtkWidget *lb = gtk_label_new(g_fr ? items[i][1] : items[i][2]);
        gtk_label_set_xalign(GTK_LABEL(lb), 0.0);
        gtk_box_pack_start(GTK_BOX(hb), ic, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(hb), lb, TRUE, TRUE, 0);
        gtk_container_add(GTK_CONTAINER(b), hb);
        g_signal_connect(b, "clicked", G_CALLBACK(sur_action_alim), GINT_TO_POINTER(i));
        gtk_box_pack_start(GTK_BOX(cadre), b, FALSE, FALSE, 0);
    }

    g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    g_signal_connect(win, "key-press-event", G_CALLBACK(sur_touche), NULL);
    g_signal_connect(win, "map-event", G_CALLBACK(sur_map_menu), GINT_TO_POINTER(196));
    gtk_widget_show_all(win);
    placer_centre_bas(win, 196);
    gtk_main();
    return 0;
}

static GtkWidget *construire_page_epingles(void) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);

    /* En-tête Épinglé + bouton Toutes les applications > */
    GtkWidget *h1 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *t1 = gtk_label_new(g_fr ? "Épinglé" : "Pinned");
    gtk_style_context_add_class(gtk_widget_get_style_context(t1), "sec-titre");
    gtk_box_pack_start(GTK_BOX(h1), t1, FALSE, FALSE, 0);

    GtkWidget *b_all = gtk_button_new_with_label(g_fr ? "Toutes les applications  ›" : "All apps  ›");
    gtk_style_context_add_class(gtk_widget_get_style_context(b_all), "pill");
    g_signal_connect(b_all, "clicked", G_CALLBACK(sur_voir_page), (gpointer)"toutes");
    gtk_box_pack_end(GTK_BOX(h1), b_all, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), h1, FALSE, FALSE, 0);

    /* Grille 6 colonnes × 3 rangées (18 épingles) */
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 4);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 4);
    gtk_grid_set_column_homogeneous(GTK_GRID(grid), TRUE);

    int limite = n_ep < 18 ? n_ep : 18;
    for (int i = 0; i < limite; i++) {
        GtkWidget *btn = gtk_button_new();
        gtk_style_context_add_class(gtk_widget_get_style_context(btn), "tuile-app");
        gtk_widget_set_hexpand(btn, TRUE);
        gtk_widget_set_tooltip_text(btn, apps_ep[i].nom);

        GtkWidget *vb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
        gtk_widget_set_halign(vb, GTK_ALIGN_CENTER);
        gtk_widget_set_valign(vb, GTK_ALIGN_CENTER);
        GtkWidget *ic = charger_icone(apps_ep[i].icone, 32, "application-x-executable");
        GtkWidget *lb = gtk_label_new(apps_ep[i].nom);
        gtk_style_context_add_class(gtk_widget_get_style_context(lb), "app-lbl");
        gtk_label_set_justify(GTK_LABEL(lb), GTK_JUSTIFY_CENTER);
        gtk_label_set_line_wrap(GTK_LABEL(lb), TRUE);
        gtk_label_set_line_wrap_mode(GTK_LABEL(lb), PANGO_WRAP_WORD_CHAR);
        gtk_label_set_lines(GTK_LABEL(lb), 2);
        gtk_label_set_ellipsize(GTK_LABEL(lb), PANGO_ELLIPSIZE_END);
        gtk_label_set_max_width_chars(GTK_LABEL(lb), 13);

        gtk_box_pack_start(GTK_BOX(vb), ic, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(vb), lb, FALSE, FALSE, 0);
        gtk_container_add(GTK_CONTAINER(btn), vb);
        g_signal_connect(btn, "clicked", G_CALLBACK(sur_clic_epingle), GINT_TO_POINTER(apps_ep[i].idx));
        gtk_grid_attach(GTK_GRID(grid), btn, i % 6, i / 6, 1, 1);
    }
    gtk_box_pack_start(GTK_BOX(box), grid, FALSE, FALSE, 0);

    /* Section Récents (100 % locaux, zéro pub / recommandation cloud) */
    GtkWidget *h2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_margin_top(h2, 6);
    GtkWidget *t2 = gtk_label_new(g_fr ? "Récents  ·  100 % local" : "Recent  ·  100% local");
    gtk_style_context_add_class(gtk_widget_get_style_context(t2), "sec-titre");
    gtk_box_pack_start(GTK_BOX(h2), t2, FALSE, FALSE, 0);

    GtkWidget *b_rec = gtk_button_new_with_label(g_fr ? "Plus  ›" : "More  ›");
    gtk_style_context_add_class(gtk_widget_get_style_context(b_rec), "pill");
    g_signal_connect(b_rec, "clicked", G_CALLBACK(sur_voir_page), (gpointer)"recents");
    gtk_box_pack_end(GTK_BOX(h2), b_rec, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), h2, FALSE, FALSE, 0);

    if (n_recents > 0) {
        GtkWidget *rgrid = gtk_grid_new();
        gtk_grid_set_row_spacing(GTK_GRID(rgrid), 4);
        gtk_grid_set_column_spacing(GTK_GRID(rgrid), 12);
        gtk_grid_set_column_homogeneous(GTK_GRID(rgrid), TRUE);

        int n_aff = n_recents < 6 ? n_recents : 6;
        for (int i = 0; i < n_aff; i++) {
            GtkWidget *btn = gtk_button_new();
            gtk_style_context_add_class(gtk_widget_get_style_context(btn), "recent-btn");
            gtk_widget_set_hexpand(btn, TRUE);
            gtk_widget_set_tooltip_text(btn, recents[i].chemin);

            GtkWidget *hb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
            GtkWidget *ic = charger_icone(recents[i].icone, 24, "text-x-generic");
            GtkWidget *vb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
            GtkWidget *ln = gtk_label_new(recents[i].nom);
            gtk_style_context_add_class(gtk_widget_get_style_context(ln), "rec-nom");
            gtk_label_set_xalign(GTK_LABEL(ln), 0.0);
            gtk_label_set_ellipsize(GTK_LABEL(ln), PANGO_ELLIPSIZE_END);
            gtk_label_set_max_width_chars(GTK_LABEL(ln), 26);

            GtkWidget *ls = gtk_label_new(recents[i].sous);
            gtk_style_context_add_class(gtk_widget_get_style_context(ls), "rec-sous");
            gtk_label_set_xalign(GTK_LABEL(ls), 0.0);
            gtk_label_set_ellipsize(GTK_LABEL(ls), PANGO_ELLIPSIZE_END);
            gtk_label_set_max_width_chars(GTK_LABEL(ls), 26);

            gtk_box_pack_start(GTK_BOX(vb), ln, FALSE, FALSE, 0);
            gtk_box_pack_start(GTK_BOX(vb), ls, FALSE, FALSE, 0);
            gtk_box_pack_start(GTK_BOX(hb), ic, FALSE, FALSE, 0);
            gtk_box_pack_start(GTK_BOX(hb), vb, TRUE, TRUE, 0);
            gtk_container_add(GTK_CONTAINER(btn), hb);
            g_signal_connect(btn, "clicked", G_CALLBACK(sur_clic_recent), GINT_TO_POINTER(i));
            gtk_grid_attach(GTK_GRID(rgrid), btn, i % 2, i / 2, 1, 1);
        }
        gtk_box_pack_start(GTK_BOX(box), rgrid, FALSE, FALSE, 0);
    } else {
        GtkWidget *vide = gtk_label_new(g_fr ? "Tes documents récents apparaîtront ici (aucun cloud, aucune pub)."
                                             : "Your recent documents will appear here (no cloud, no ads).");
        gtk_style_context_add_class(gtk_widget_get_style_context(vide), "rec-sous");
        gtk_label_set_xalign(GTK_LABEL(vide), 0.0);
        gtk_box_pack_start(GTK_BOX(box), vide, FALSE, FALSE, 0);
    }

    return box;
}

static GtkWidget *construire_page_toutes(void) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);

    GtkWidget *h = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *t = gtk_label_new(g_fr ? "Toutes les applications" : "All apps");
    gtk_style_context_add_class(gtk_widget_get_style_context(t), "sec-titre");
    gtk_box_pack_start(GTK_BOX(h), t, FALSE, FALSE, 0);

    GtkWidget *b_ret = gtk_button_new_with_label(g_fr ? "‹  Retour" : "‹  Back");
    gtk_style_context_add_class(gtk_widget_get_style_context(b_ret), "pill");
    g_signal_connect(b_ret, "clicked", G_CALLBACK(sur_voir_page), (gpointer)"epingles");
    gtk_box_pack_end(GTK_BOX(h), b_ret, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), h, FALSE, FALSE, 0);

    GtkWidget *scr = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scr), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(scr), 392);
    gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(scr), 392);

    GtkWidget *vb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    for (int i = 0; i < n_all; i++) {
        GtkWidget *btn = gtk_button_new();
        gtk_style_context_add_class(gtk_widget_get_style_context(btn), "liste-btn");
        GtkWidget *hb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
        GtkWidget *ic = charger_icone(apps_all[i].icone, 24, "application-x-executable");
        GtkWidget *lb = gtk_label_new(apps_all[i].nom);
        gtk_label_set_xalign(GTK_LABEL(lb), 0.0);
        gtk_label_set_ellipsize(GTK_LABEL(lb), PANGO_ELLIPSIZE_END);
        gtk_style_context_add_class(gtk_widget_get_style_context(lb), "rec-nom");
        gtk_box_pack_start(GTK_BOX(hb), ic, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(hb), lb, TRUE, TRUE, 0);
        gtk_container_add(GTK_CONTAINER(btn), hb);
        g_signal_connect(btn, "clicked", G_CALLBACK(sur_clic_toute), GINT_TO_POINTER(apps_all[i].idx));
        gtk_box_pack_start(GTK_BOX(vb), btn, FALSE, FALSE, 0);
    }
    gtk_container_add(GTK_CONTAINER(scr), vb);
    gtk_box_pack_start(GTK_BOX(box), scr, TRUE, TRUE, 0);
    return box;
}

static GtkWidget *construire_page_recents(void) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);

    GtkWidget *h = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *t = gtk_label_new(g_fr ? "Fichiers récents (100 % locaux)" : "Recent files (100% local)");
    gtk_style_context_add_class(gtk_widget_get_style_context(t), "sec-titre");
    gtk_box_pack_start(GTK_BOX(h), t, FALSE, FALSE, 0);

    GtkWidget *b_ret = gtk_button_new_with_label(g_fr ? "‹  Retour" : "‹  Back");
    gtk_style_context_add_class(gtk_widget_get_style_context(b_ret), "pill");
    g_signal_connect(b_ret, "clicked", G_CALLBACK(sur_voir_page), (gpointer)"epingles");
    gtk_box_pack_end(GTK_BOX(h), b_ret, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), h, FALSE, FALSE, 0);

    GtkWidget *scr = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scr), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(scr), 392);
    gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(scr), 392);

    GtkWidget *vb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    for (int i = 0; i < n_recents; i++) {
        GtkWidget *btn = gtk_button_new();
        gtk_style_context_add_class(gtk_widget_get_style_context(btn), "liste-btn");
        GtkWidget *hb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
        GtkWidget *ic = charger_icone(recents[i].icone, 24, "text-x-generic");
        GtkWidget *col = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
        GtkWidget *ln = gtk_label_new(recents[i].nom);
        gtk_label_set_xalign(GTK_LABEL(ln), 0.0);
        gtk_label_set_ellipsize(GTK_LABEL(ln), PANGO_ELLIPSIZE_END);
        gtk_style_context_add_class(gtk_widget_get_style_context(ln), "rec-nom");
        GtkWidget *ls = gtk_label_new(recents[i].sous);
        gtk_label_set_xalign(GTK_LABEL(ls), 0.0);
        gtk_label_set_ellipsize(GTK_LABEL(ls), PANGO_ELLIPSIZE_END);
        gtk_style_context_add_class(gtk_widget_get_style_context(ls), "rec-sous");
        gtk_box_pack_start(GTK_BOX(col), ln, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(col), ls, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(hb), ic, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(hb), col, TRUE, TRUE, 0);
        gtk_container_add(GTK_CONTAINER(btn), hb);
        g_signal_connect(btn, "clicked", G_CALLBACK(sur_clic_recent), GINT_TO_POINTER(i));
        gtk_box_pack_start(GTK_BOX(vb), btn, FALSE, FALSE, 0);
    }
    if (n_recents == 0) {
        GtkWidget *v = gtk_label_new(g_fr ? "Aucun fichier récent." : "No recent files.");
        gtk_style_context_add_class(gtk_widget_get_style_context(v), "vide-txt");
        gtk_box_pack_start(GTK_BOX(vb), v, TRUE, TRUE, 0);
    }
    gtk_container_add(GTK_CONTAINER(scr), vb);
    gtk_box_pack_start(GTK_BOX(box), scr, TRUE, TRUE, 0);
    return box;
}

int main(int argc, char **argv) {
    if (argc > 1 && (!strcmp(argv[1], "--help") || !strcmp(argv[1], "-h"))) {
        puts("linxos-menu [--toutes | --recents | --alim] : menu Démarrer Windows 11 natif C/GTK3");
        return 0;
    }
    int is_alim = (argc > 1 && !strcmp(argv[1], "--alim"));
    if (argc > 1 && !strcmp(argv[1], "--toutes")) g_base_page = "toutes";
    else if (argc > 1 && !strcmp(argv[1], "--recents")) g_base_page = "recents";

    setenv("GDK_GL", "disable", 1);
    setenv("NO_AT_BRIDGE", "1", 1);
    g_set_prgname("linxos-menu");
    gtk_init(&argc, &argv);
    setlocale(LC_NUMERIC, "C");

    const char *env_s = getenv("LINXOS_MENU_SOMBRE");
    g_sombre = env_s && (!strcmp(env_s, "1") || !strcmp(env_s, "true"));
    const char *lang = getenv("LANG");
    g_fr = (!lang || !strncmp(lang, "fr", 2));

    GdkScreen *def_scr = gdk_screen_get_default();
    int compose = def_scr && gdk_screen_is_composited(def_scr) && gdk_screen_get_rgba_visual(def_scr);
    appliquer_css(g_sombre);

    if (is_alim) return mode_alim(compose);

    n_ep = charger_apps("epingles", apps_ep, MAX_APPS);
    n_all = charger_apps("toutes", apps_all, MAX_APPS);
    charger_recents();

    g_win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(g_win), g_fr ? "Démarrer" : "Start");
    gtk_window_set_decorated(GTK_WINDOW(g_win), FALSE);
    gtk_window_set_resizable(GTK_WINDOW(g_win), FALSE);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(g_win), TRUE);
    gtk_window_set_skip_pager_hint(GTK_WINDOW(g_win), TRUE);
    gtk_window_set_keep_above(GTK_WINDOW(g_win), TRUE);
    gtk_window_set_type_hint(GTK_WINDOW(g_win), GDK_WINDOW_TYPE_HINT_DIALOG);
    gtk_widget_set_size_request(g_win, 656, -1);
    gtk_style_context_add_class(gtk_widget_get_style_context(g_win), "menu");
    if (compose) {
        gtk_style_context_add_class(gtk_widget_get_style_context(g_win), "compose");
        GdkVisual *vis = gdk_screen_get_rgba_visual(gtk_widget_get_screen(g_win));
        if (vis) gtk_widget_set_visual(g_win, vis);
    }

    GtkWidget *cadre = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(cadre), "cadre");
    gtk_container_add(GTK_CONTAINER(g_win), cadre);

    GtkWidget *corps = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_style_context_add_class(gtk_widget_get_style_context(corps), "corps");
    gtk_box_pack_start(GTK_BOX(cadre), corps, TRUE, TRUE, 0);

    /* Barre de recherche Fluent */
    g_entry = gtk_entry_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(g_entry), "search");
    gtk_entry_set_icon_from_icon_name(GTK_ENTRY(g_entry), GTK_ENTRY_ICON_PRIMARY, "system-search-symbolic");
    gtk_entry_set_placeholder_text(GTK_ENTRY(g_entry),
        g_fr ? "Rechercher des applications, des fichiers ou un calcul…"
             : "Search apps, files, or calculations…");
    g_signal_connect(g_entry, "changed", G_CALLBACK(sur_recherche), NULL);
    g_signal_connect(g_entry, "activate", G_CALLBACK(sur_entree_validee), NULL);
    g_signal_connect(g_entry, "key-press-event", G_CALLBACK(sur_touche), NULL);
    gtk_box_pack_start(GTK_BOX(corps), g_entry, FALSE, FALSE, 0);

    /* Pile de vues : Épinglé / Toutes / Récents / Recherche */
    g_stack = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(g_stack), GTK_STACK_TRANSITION_TYPE_NONE);
    gtk_stack_set_homogeneous(GTK_STACK(g_stack), TRUE);
    gtk_stack_add_named(GTK_STACK(g_stack), construire_page_epingles(), "epingles");
    gtk_stack_add_named(GTK_STACK(g_stack), construire_page_toutes(), "toutes");
    gtk_stack_add_named(GTK_STACK(g_stack), construire_page_recents(), "recents");

    GtkWidget *scr_res = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scr_res), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(scr_res), 426);
    gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(scr_res), 426);
    g_search_list = gtk_list_box_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(g_search_list), "res-list");
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(g_search_list), GTK_SELECTION_SINGLE);
    g_signal_connect(g_search_list, "row-activated", G_CALLBACK(sur_row_active), NULL);
    gtk_container_add(GTK_CONTAINER(scr_res), g_search_list);
    gtk_stack_add_named(GTK_STACK(g_stack), scr_res, "recherche");

    gtk_stack_set_visible_child_name(GTK_STACK(g_stack), g_base_page);
    gtk_box_pack_start(GTK_BOX(corps), g_stack, TRUE, TRUE, 0);

    /* Pied Windows 11 : Compte à gauche, Paramètres + Alimentation à droite */
    GtkWidget *pied = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(pied), "pied");
    gtk_box_pack_start(GTK_BOX(cadre), pied, FALSE, FALSE, 0);

    const char *nom = getenv("LINXOS_MENU_NOM");
    if (!nom || !*nom) nom = getenv("USER");
    if (!nom || !*nom) nom = "Lynx";
    const char *avatar = getenv("LINXOS_MENU_AVATAR");

    GtkWidget *b_user = gtk_button_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(b_user), "pied-btn");
    gtk_widget_set_tooltip_text(b_user, g_fr ? "Verrouiller la session" : "Lock session");
    GtkWidget *hb_u = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *ic_u = charger_icone(avatar && *avatar ? avatar : "avatar-default-symbolic", 24, "avatar-default-symbolic");
    GtkWidget *lb_u = gtk_label_new(nom);
    gtk_style_context_add_class(gtk_widget_get_style_context(lb_u), "compte-nom");
    gtk_box_pack_start(GTK_BOX(hb_u), ic_u, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(hb_u), lb_u, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(b_user), hb_u);
    g_signal_connect(b_user, "clicked", G_CALLBACK(sur_verrouiller), NULL);
    gtk_box_pack_start(GTK_BOX(pied), b_user, FALSE, FALSE, 0);

    GtkWidget *b_alim = gtk_button_new_from_icon_name("system-shutdown-symbolic", GTK_ICON_SIZE_MENU);
    gtk_style_context_add_class(gtk_widget_get_style_context(b_alim), "pied-btn");
    gtk_widget_set_tooltip_text(b_alim, g_fr ? "Alimentation (Alt+1)" : "Power (Alt+1)");
    g_signal_connect(b_alim, "clicked", G_CALLBACK(sur_ouvrir_alim), NULL);
    gtk_box_pack_end(GTK_BOX(pied), b_alim, FALSE, FALSE, 0);

    GtkWidget *b_set = gtk_button_new_from_icon_name("preferences-system-symbolic", GTK_ICON_SIZE_MENU);
    gtk_style_context_add_class(gtk_widget_get_style_context(b_set), "pied-btn");
    gtk_widget_set_tooltip_text(b_set, g_fr ? "Paramètres Lynx OS" : "Lynx OS Settings");
    g_signal_connect(b_set, "clicked", G_CALLBACK(sur_ouvrir_parametres), NULL);
    gtk_box_pack_end(GTK_BOX(pied), b_set, FALSE, FALSE, 0);

    g_signal_connect(g_win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    g_signal_connect(g_win, "key-press-event", G_CALLBACK(sur_touche), NULL);
    g_signal_connect(g_win, "map-event", G_CALLBACK(sur_map_menu), GINT_TO_POINTER(0));

    gtk_widget_show_all(g_win);
    placer_centre_bas(g_win, 0);
    gtk_widget_grab_focus(g_entry);
    gtk_main();
    return 0;
}
