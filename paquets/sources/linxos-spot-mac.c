/* Lynx OS (interface macOS Tahoe & universel) : Spotlight natif C / GTK3 avec aperçu latéral en direct.
 *
 * Modes :
 *   linxos-spot                 recherche universelle (calcul/conversions en direct, apps intelligentes, fichiers, préfixes)
 *   linxos-spot --fichiers [q]  recherche instantanée de fichiers locaux avec aperçu image/texte
 *   linxos-spot --recents       fichiers récemment modifiés (100 % hors ligne)
 *   linxos-spot --calcul        calculatrice, conversions d'unités/couleurs, horloges, mdp et UUID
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
#include <time.h>
#include <unistd.h>

#define MAX_APPS 512
#define MAX_FICHIERS 128
#define MAX_RESULTATS 28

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
    ITEM_CALC = 1,
    ITEM_APP = 2,
    ITEM_FICHIER = 3,
    ITEM_ACTION = 4
};

typedef struct {
    int type;
    int app_idx;
    char *titre;
    char *sous;
    char *icone;
    char *cible;
    char *expr;
} SpotItem;

enum {
    MODE_TOUT = 0,
    MODE_FICHIERS = 1,
    MODE_RECENTS = 2,
    MODE_CALCUL = 3
};

static AppItem apps[MAX_APPS];
static int n_apps = 0;
static FileItem fichiers[MAX_FICHIERS];
static int n_fichiers = 0;
static SpotItem items[MAX_RESULTATS];
static int n_items = 0;

static int g_fr = 1;
static int g_sombre = 0;
static int g_mode = MODE_TOUT;
static int g_fichiers_charges = 0;

static GtkWidget *g_win = NULL;
static GtkWidget *g_entry = NULL;
static GtkWidget *g_list = NULL;
static GtkWidget *g_preview = NULL;
static GtkWidget *g_btn_modes[4] = {NULL, NULL, NULL, NULL};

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

static void charger_apps(void) {
    FILE *fp = popen("linxos-lanceur liste intelligents 2>/dev/null", "r");
    if (!fp) return;
    char *line = NULL;
    size_t cap = 0;
    ssize_t nread;
    while (n_apps < MAX_APPS && (nread = getline(&line, &cap, fp)) > 0) {
        const char *nom = NULL;
        char icone[256], info[512], meta[512];
        parse_ligne_lanceur(line, nread, &nom, icone, sizeof icone, info, sizeof info, meta, sizeof meta);
        if (!nom || !*nom) continue;
        apps[n_apps].idx = n_apps;
        apps[n_apps].nom = strdup(nom);
        apps[n_apps].icone = strdup(icone);
        apps[n_apps].meta = strdup(meta);
        apps[n_apps].nom_norm = normaliser(nom);
        apps[n_apps].meta_norm = normaliser(meta);
        n_apps++;
    }
    free(line);
    pclose(fp);
}

static void vider_fichiers(void) {
    for (int i = 0; i < n_fichiers; i++) {
        free(fichiers[i].affiche);
        free(fichiers[i].nom);
        free(fichiers[i].sous);
        free(fichiers[i].icone);
        free(fichiers[i].chemin);
        free(fichiers[i].norm);
    }
    n_fichiers = 0;
}

static void charger_fichiers_cmd(const char *cmd) {
    vider_fichiers();
    FILE *fp = popen(cmd, "r");
    if (!fp) return;
    char *line = NULL;
    size_t cap = 0;
    ssize_t nread;
    while (n_fichiers < MAX_FICHIERS && (nread = getline(&line, &cap, fp)) > 0) {
        const char *affiche = NULL;
        char icone[256], info[1024], meta[1024];
        parse_ligne_lanceur(line, nread, &affiche, icone, sizeof icone, info, sizeof info, meta, sizeof meta);
        if (!affiche || !*affiche || !*info) continue;
        const char *base = strrchr(info, '/');
        base = base ? base + 1 : affiche;
        const char *sep = strstr(affiche, "  ·  ");
        const char *sous = sep ? sep + 6 : "~";
        fichiers[n_fichiers].affiche = strdup(affiche);
        fichiers[n_fichiers].nom = strdup(base);
        fichiers[n_fichiers].sous = strdup(sous);
        fichiers[n_fichiers].icone = strdup(*icone ? icone : "text-x-generic");
        fichiers[n_fichiers].chemin = strdup(info);
        fichiers[n_fichiers].norm = normaliser(affiche);
        n_fichiers++;
    }
    free(line);
    pclose(fp);
    g_fichiers_charges = 1;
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

static int extraire_hex_couleur(const char *s, char out[8]) {
    if (!s) return 0;
    const char *p = strchr(s, '#');
    while (p) {
        int ok = 1;
        for (int i = 1; i <= 6; i++) {
            if (!isxdigit((unsigned char)p[i])) { ok = 0; break; }
        }
        if (ok && !isxdigit((unsigned char)p[7])) {
            memcpy(out, p, 7);
            out[7] = '\0';
            return 1;
        }
        p = strchr(p + 1, '#');
    }
    return 0;
}

static int est_image_ext(const char *chemin) {
    const char *dot = strrchr(chemin, '.');
    if (!dot) return 0;
    return !strcasecmp(dot, ".png") || !strcasecmp(dot, ".jpg") || !strcasecmp(dot, ".jpeg") ||
           !strcasecmp(dot, ".webp") || !strcasecmp(dot, ".gif") || !strcasecmp(dot, ".svg") ||
           !strcasecmp(dot, ".bmp");
}

static void formater_taille(off_t sz, char *out, size_t n) {
    if (sz < 1024) snprintf(out, n, "%lld %s", (long long)sz, g_fr ? "octets" : "bytes");
    else if (sz < 1024 * 1024) snprintf(out, n, "%.1f %s", sz / 1024.0, g_fr ? "Kio" : "KiB");
    else if (sz < 1024LL * 1024 * 1024) snprintf(out, n, "%.1f %s", sz / (1024.0 * 1024.0), g_fr ? "Mio" : "MiB");
    else snprintf(out, n, "%.2f %s", sz / (1024.0 * 1024.0 * 1024.0), g_fr ? "Gio" : "GiB");
}

static void vider_widget(GtkWidget *box) {
    GList *ch = gtk_container_get_children(GTK_CONTAINER(box));
    for (GList *it = ch; it; it = it->next) gtk_widget_destroy(GTK_WIDGET(it->data));
    g_list_free(ch);
}

static void afficher_apercu(int idx) {
    vider_widget(g_preview);
    if (idx < 0 || idx >= n_items) {
        GtkWidget *ic = charger_icone("system-search", 52, "system-search");
        gtk_widget_set_margin_top(ic, 56);
        GtkWidget *t = gtk_label_new("Spotlight · Lynx OS");
        gtk_style_context_add_class(gtk_widget_get_style_context(t), "prev-titre");
        GtkWidget *s = gtk_label_new(g_fr
            ? "100 % hors ligne · zéro télémétrie\n\n• Calculs : 2*(3+4), sqrt(144), 15% de 240\n• Conversions : 25 c in f, #38a3f0 in rgb\n• Outils : heure tokyo, mdp 20, uuid\n• Préfixes : f fichier, > palette, cb clips"
            : "100% offline · zero telemetry\n\n• Math: 2*(3+4), sqrt(144), 15% of 240\n• Convert: 25 c in f, #38a3f0 in rgb\n• Tools: time tokyo, pass 20, uuid\n• Prefixes: f file, > palette, cb clips");
        gtk_style_context_add_class(gtk_widget_get_style_context(s), "prev-hint");
        gtk_label_set_line_wrap(GTK_LABEL(s), TRUE);
        gtk_label_set_xalign(GTK_LABEL(s), 0.0);
        gtk_box_pack_start(GTK_BOX(g_preview), ic, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(g_preview), t, FALSE, FALSE, 6);
        gtk_box_pack_start(GTK_BOX(g_preview), s, FALSE, FALSE, 8);
        gtk_widget_show_all(g_preview);
        return;
    }

    SpotItem *it = &items[idx];
    if (it->type == ITEM_CALC) {
        GtkWidget *badge = gtk_label_new(g_fr ? "CALCUL & OUTIL LOCAL" : "LOCAL CALC & TOOL");
        gtk_style_context_add_class(gtk_widget_get_style_context(badge), "prev-badge");
        gtk_widget_set_halign(badge, GTK_ALIGN_START);
        gtk_box_pack_start(GTK_BOX(g_preview), badge, FALSE, FALSE, 0);

        GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
        gtk_style_context_add_class(gtk_widget_get_style_context(card), "calc-card");
        gtk_widget_set_margin_top(card, 14);

        GtkWidget *lexpr = gtk_label_new(it->expr ? it->expr : "");
        gtk_style_context_add_class(gtk_widget_get_style_context(lexpr), "calc-expr");
        gtk_label_set_xalign(GTK_LABEL(lexpr), 0.5);
        gtk_label_set_line_wrap(GTK_LABEL(lexpr), TRUE);
        gtk_box_pack_start(GTK_BOX(card), lexpr, FALSE, FALSE, 0);

        GtkWidget *lval = gtk_label_new(it->titre);
        gtk_style_context_add_class(gtk_widget_get_style_context(lval),
                                    strlen(it->titre) <= 14 ? "calc-big" : "calc-med");
        gtk_label_set_xalign(GTK_LABEL(lval), 0.5);
        gtk_label_set_justify(GTK_LABEL(lval), GTK_JUSTIFY_CENTER);
        gtk_label_set_line_wrap(GTK_LABEL(lval), TRUE);
        gtk_label_set_selectable(GTK_LABEL(lval), TRUE);
        gtk_box_pack_start(GTK_BOX(card), lval, FALSE, FALSE, 4);

        char hex[8];
        if (extraire_hex_couleur(it->titre, hex) || extraire_hex_couleur(it->expr, hex)) {
            GtkWidget *sw = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
            gtk_widget_set_size_request(sw, 96, 36);
            gtk_widget_set_halign(sw, GTK_ALIGN_CENTER);
            gtk_style_context_add_class(gtk_widget_get_style_context(sw), "swatch");
            char sc[160];
            snprintf(sc, sizeof sc, ".swatch { background-color: %s; border-radius: 8px; border: 1px solid rgba(128,128,128,0.45); }", hex);
            GtkCssProvider *p = gtk_css_provider_new();
            gtk_css_provider_load_from_data(p, sc, -1, NULL);
            gtk_style_context_add_provider(gtk_widget_get_style_context(sw),
                                           GTK_STYLE_PROVIDER(p), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
            g_object_unref(p);
            gtk_box_pack_start(GTK_BOX(card), sw, FALSE, FALSE, 4);
        }

        gtk_box_pack_start(GTK_BOX(g_preview), card, FALSE, FALSE, 0);

        GtkWidget *foot = gtk_label_new(g_fr ? "↵  Entrée : copier dans le presse-papiers"
                                             : "↵  Enter: copy to clipboard");
        gtk_style_context_add_class(gtk_widget_get_style_context(foot), "prev-foot");
        gtk_box_pack_end(GTK_BOX(g_preview), foot, FALSE, FALSE, 0);
    } else if (it->type == ITEM_APP || it->type == ITEM_ACTION) {
        GtkWidget *badge = gtk_label_new(it->type == ITEM_APP ? "APPLICATION" : (g_fr ? "ACTION RAPIDE" : "QUICK ACTION"));
        gtk_style_context_add_class(gtk_widget_get_style_context(badge), "prev-badge");
        gtk_widget_set_halign(badge, GTK_ALIGN_START);
        gtk_box_pack_start(GTK_BOX(g_preview), badge, FALSE, FALSE, 0);

        GtkWidget *ic = charger_icone(it->icone, 64, "application-x-executable");
        gtk_widget_set_margin_top(ic, 28);
        gtk_box_pack_start(GTK_BOX(g_preview), ic, FALSE, FALSE, 0);

        GtkWidget *lt = gtk_label_new(it->titre);
        gtk_style_context_add_class(gtk_widget_get_style_context(lt), "prev-titre");
        gtk_label_set_justify(GTK_LABEL(lt), GTK_JUSTIFY_CENTER);
        gtk_label_set_line_wrap(GTK_LABEL(lt), TRUE);
        gtk_box_pack_start(GTK_BOX(g_preview), lt, FALSE, FALSE, 8);

        if (it->sous && *it->sous) {
            GtkWidget *ls = gtk_label_new(it->sous);
            gtk_style_context_add_class(gtk_widget_get_style_context(ls), "prev-desc");
            gtk_label_set_justify(GTK_LABEL(ls), GTK_JUSTIFY_CENTER);
            gtk_label_set_line_wrap(GTK_LABEL(ls), TRUE);
            gtk_label_set_lines(GTK_LABEL(ls), 4);
            gtk_label_set_ellipsize(GTK_LABEL(ls), PANGO_ELLIPSIZE_END);
            gtk_box_pack_start(GTK_BOX(g_preview), ls, FALSE, FALSE, 4);
        }

        GtkWidget *foot = gtk_label_new(g_fr ? "↵  Entrée : ouvrir" : "↵  Enter: open");
        gtk_style_context_add_class(gtk_widget_get_style_context(foot), "prev-foot");
        gtk_box_pack_end(GTK_BOX(g_preview), foot, FALSE, FALSE, 0);
    } else if (it->type == ITEM_FICHIER) {
        GtkWidget *badge = gtk_label_new(g_fr ? "APERÇU DU FICHIER" : "FILE PREVIEW");
        gtk_style_context_add_class(gtk_widget_get_style_context(badge), "prev-badge");
        gtk_widget_set_halign(badge, GTK_ALIGN_START);
        gtk_box_pack_start(GTK_BOX(g_preview), badge, FALSE, FALSE, 0);

        struct stat st;
        int ok_st = (it->cible && stat(it->cible, &st) == 0);
        GtkWidget *vis = NULL;
        if (ok_st && S_ISREG(st.st_mode) && st.st_size > 0 && st.st_size < 8 * 1024 * 1024 &&
            est_image_ext(it->cible)) {
            GdkPixbuf *pb = gdk_pixbuf_new_from_file_at_scale(it->cible, 240, 128, TRUE, NULL);
            if (pb) {
                vis = gtk_image_new_from_pixbuf(pb);
                g_object_unref(pb);
            }
        }
        if (!vis) vis = charger_icone(it->icone, 56, "text-x-generic");
        gtk_widget_set_margin_top(vis, 12);
        gtk_box_pack_start(GTK_BOX(g_preview), vis, FALSE, FALSE, 0);

        GtkWidget *lt = gtk_label_new(it->titre);
        gtk_style_context_add_class(gtk_widget_get_style_context(lt), "prev-titre");
        gtk_label_set_justify(GTK_LABEL(lt), GTK_JUSTIFY_CENTER);
        gtk_label_set_ellipsize(GTK_LABEL(lt), PANGO_ELLIPSIZE_MIDDLE);
        gtk_box_pack_start(GTK_BOX(g_preview), lt, FALSE, FALSE, 4);

        if (ok_st) {
            char sz[32], dt[48], meta_line[256];
            formater_taille(st.st_size, sz, sizeof sz);
            struct tm tm_buf;
            localtime_r(&st.st_mtime, &tm_buf);
            strftime(dt, sizeof dt, "%d/%m/%Y %H:%M", &tm_buf);
            snprintf(meta_line, sizeof meta_line, "%s  ·  %s\n%s",
                     S_ISDIR(st.st_mode) ? (g_fr ? "Dossier" : "Folder") : sz,
                     dt, it->sous ? it->sous : "~");
            GtkWidget *lm = gtk_label_new(meta_line);
            gtk_style_context_add_class(gtk_widget_get_style_context(lm), "prev-desc");
            gtk_label_set_justify(GTK_LABEL(lm), GTK_JUSTIFY_CENTER);
            gtk_label_set_line_wrap(GTK_LABEL(lm), TRUE);
            gtk_box_pack_start(GTK_BOX(g_preview), lm, FALSE, FALSE, 2);

            if (S_ISREG(st.st_mode) && st.st_size > 0 && !est_image_ext(it->cible)) {
                FILE *f = fopen(it->cible, "r");
                if (f) {
                    char buf[384];
                    size_t r = fread(buf, 1, sizeof(buf) - 1, f);
                    fclose(f);
                    buf[r] = '\0';
                    int bin = 0;
                    for (size_t k = 0; k < r; k++) {
                        unsigned char c = (unsigned char)buf[k];
                        if (c == 0 || (c < 0x09) || (c > 0x0d && c < 0x20)) { bin = 1; break; }
                    }
                    if (!bin && r > 0 && g_utf8_validate(buf, (gssize)r, NULL)) {
                        GtkWidget *box_txt = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
                        gtk_style_context_add_class(gtk_widget_get_style_context(box_txt), "prev-code");
                        GtkWidget *ltxt = gtk_label_new(buf);
                        gtk_label_set_xalign(GTK_LABEL(ltxt), 0.0);
                        gtk_label_set_line_wrap(GTK_LABEL(ltxt), TRUE);
                        gtk_label_set_lines(GTK_LABEL(ltxt), 5);
                        gtk_label_set_ellipsize(GTK_LABEL(ltxt), PANGO_ELLIPSIZE_END);
                        gtk_box_pack_start(GTK_BOX(box_txt), ltxt, FALSE, FALSE, 0);
                        gtk_box_pack_start(GTK_BOX(g_preview), box_txt, FALSE, FALSE, 6);
                    }
                }
            }
        }

        GtkWidget *foot = gtk_label_new(g_fr ? "↵  Entrée : ouvrir  ·  Alt+1 : Aperçu rapide"
                                             : "↵  Enter: open  ·  Alt+1: Quick Look");
        gtk_style_context_add_class(gtk_widget_get_style_context(foot), "prev-foot");
        gtk_box_pack_end(GTK_BOX(g_preview), foot, FALSE, FALSE, 0);
    }

    gtk_widget_show_all(g_preview);
}

static void vider_items(void) {
    for (int i = 0; i < n_items; i++) {
        free(items[i].titre);
        free(items[i].sous);
        free(items[i].icone);
        free(items[i].cible);
        free(items[i].expr);
    }
    n_items = 0;
    vider_widget(g_list);
}

static void ajouter_section(const char *titre) {
    GtkWidget *row = gtk_list_box_row_new();
    gtk_list_box_row_set_selectable(GTK_LIST_BOX_ROW(row), FALSE);
    gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(row), FALSE);
    g_object_set_data(G_OBJECT(row), "spot-idx", GINT_TO_POINTER(-1));
    GtkWidget *lb = gtk_label_new(titre);
    gtk_label_set_xalign(GTK_LABEL(lb), 0.0);
    gtk_style_context_add_class(gtk_widget_get_style_context(lb), "sec-hdr");
    gtk_container_add(GTK_CONTAINER(row), lb);
    gtk_list_box_insert(GTK_LIST_BOX(g_list), row, -1);
}

static GtkWidget *ajouter_item(int type, int app_idx, const char *icone, const char *repli,
                               const char *titre, const char *sous, const char *cible, const char *expr) {
    if (n_items >= MAX_RESULTATS) return NULL;
    int pos = n_items++;
    items[pos].type = type;
    items[pos].app_idx = app_idx;
    items[pos].titre = strdup(titre ? titre : "");
    items[pos].sous = strdup(sous ? sous : "");
    items[pos].icone = strdup(icone ? icone : "");
    items[pos].cible = strdup(cible ? cible : "");
    items[pos].expr = strdup(expr ? expr : "");

    GtkWidget *row = gtk_list_box_row_new();
    g_object_set_data(G_OBJECT(row), "spot-idx", GINT_TO_POINTER(pos));
    gtk_style_context_add_class(gtk_widget_get_style_context(row), "spot-row");

    GtkWidget *hb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_style_context_add_class(gtk_widget_get_style_context(hb), "spot-row-box");
    GtkWidget *ic = charger_icone(icone, 22, repli);
    gtk_box_pack_start(GTK_BOX(hb), ic, FALSE, FALSE, 0);

    GtkWidget *vb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
    GtkWidget *lt = gtk_label_new(titre);
    gtk_label_set_xalign(GTK_LABEL(lt), 0.0);
    gtk_label_set_ellipsize(GTK_LABEL(lt), PANGO_ELLIPSIZE_END);
    gtk_style_context_add_class(gtk_widget_get_style_context(lt), type == ITEM_CALC ? "row-calc" : "row-titre");
    gtk_box_pack_start(GTK_BOX(vb), lt, FALSE, FALSE, 0);

    if (sous && *sous) {
        char propre[160];
        snprintf(propre, sizeof propre, "%s", sous);
        char *semi = strchr(propre, ';');
        if (semi) {
            while (semi > propre && semi[-1] != ' ') semi--;
            if (semi > propre + 3) *semi = '\0';
            else snprintf(propre, sizeof propre, "Application");
        }
        GtkWidget *ls = gtk_label_new(propre);
        gtk_label_set_xalign(GTK_LABEL(ls), 0.0);
        gtk_label_set_ellipsize(GTK_LABEL(ls), PANGO_ELLIPSIZE_END);
        gtk_style_context_add_class(gtk_widget_get_style_context(ls), "row-sous");
        gtk_box_pack_start(GTK_BOX(vb), ls, FALSE, FALSE, 0);
    }
    gtk_box_pack_start(GTK_BOX(hb), vb, TRUE, TRUE, 0);
    gtk_container_add(GTK_CONTAINER(row), hb);
    gtk_list_box_insert(GTK_LIST_BOX(g_list), row, -1);
    return row;
}

static void executer_item(int pos) {
    if (pos < 0 || pos >= n_items) return;
    SpotItem *it = &items[pos];
    if (it->type == ITEM_CALC) {
        const char *c[] = {"/usr/libexec/linxos/linxos-calcul-mode", "--copy", it->expr, NULL};
        lancer_async(c);
    } else if (it->type == ITEM_APP) {
        char num[16];
        snprintf(num, sizeof num, "%d", it->app_idx);
        const char *c[] = {"linxos-lanceur", "lancer", "intelligents", num, NULL};
        lancer_async(c);
    } else if (it->type == ITEM_FICHIER) {
        const char *c[] = {"linxos-lanceur", "ouvrir", it->cible, NULL};
        lancer_async(c);
    } else if (it->type == ITEM_ACTION) {
        if (!strcmp(it->cible, "palette")) {
            const char *c[] = {"/usr/bin/linxos-palette", NULL};
            lancer_async(c);
        } else if (!strcmp(it->cible, "clips")) {
            const char *c[] = {"/usr/bin/linxos-presse-papiers", NULL};
            lancer_async(c);
        } else if (!strcmp(it->cible, "actions")) {
            const char *c[] = {"/usr/bin/linxos-actions", "--menu", NULL};
            lancer_async(c);
        } else if (!strncmp(it->cible, "snippets:", 9)) {
            const char *c[] = {"/usr/bin/linxos-snippets", it->cible + 9, NULL};
            lancer_async(c);
        } else if (!strncmp(it->cible, "emojis:", 7)) {
            const char *c[] = {"/usr/bin/linxos-emojis", it->cible + 7, NULL};
            lancer_async(c);
        }
    }
    gtk_main_quit();
}

static void sur_selection(GtkListBox *box, GtkListBoxRow *row, gpointer data) {
    (void)box;
    (void)data;
    if (!row) { afficher_apercu(-1); return; }
    int pos = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(row), "spot-idx"));
    afficher_apercu(pos);
}

static void sur_activation(GtkListBox *box, GtkListBoxRow *row, gpointer data) {
    (void)box;
    (void)data;
    if (!row) return;
    int pos = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(row), "spot-idx"));
    executer_item(pos);
}

static void maj_boutons_modes(void) {
    for (int i = 0; i < 4; i++) {
        if (!g_btn_modes[i]) continue;
        GtkStyleContext *sc = gtk_widget_get_style_context(g_btn_modes[i]);
        if (i == g_mode) gtk_style_context_add_class(sc, "mode-actif");
        else gtk_style_context_remove_class(sc, "mode-actif");
    }
}

static void reconstruire_liste(const char *q_brut) {
    vider_items();
    const char *q = q_brut ? q_brut : "";
    while (*q == ' ' || *q == '\t') q++;

    GtkWidget *first_row = NULL;

    /* Routage rapide par préfixes façon Raycast / Alfred */
    if (g_mode == MODE_TOUT && *q) {
        if (q[0] == '>') {
            ajouter_section(g_fr ? "ACTIONS RAPIDES" : "QUICK ACTIONS");
            first_row = ajouter_item(ITEM_ACTION, -1, "utilities-terminal", "utilities-terminal",
                g_fr ? "Ouvrir la palette de commandes" : "Open command palette",
                g_fr ? "Commandes système, outils Expert, réseau…" : "System commands, Expert tools…",
                "palette", q);
        } else if (!strncasecmp(q, "s ", 2)) {
            char target[256];
            snprintf(target, sizeof target, "snippets:%s", q + 2);
            ajouter_section("SNIPPETS");
            first_row = ajouter_item(ITEM_ACTION, -1, "edit-paste", "edit-paste",
                g_fr ? "Extraits TOML (Snippets)" : "TOML Snippets", q + 2, target, q);
        } else if (!strncasecmp(q, "e ", 2)) {
            char target[256];
            snprintf(target, sizeof target, "emojis:%s", q + 2);
            ajouter_section("EMOJIS");
            first_row = ajouter_item(ITEM_ACTION, -1, "face-smile", "face-smile",
                g_fr ? "Rechercher un émoji hors ligne" : "Search offline emojis", q + 2, target, q);
        } else if (!strncasecmp(q, "a ", 2)) {
            ajouter_section("ROUTINES");
            first_row = ajouter_item(ITEM_ACTION, -1, "system-run", "system-run",
                g_fr ? "Exécuter une routine Lynx (TOML)" : "Run a Lynx routine (TOML)",
                g_fr ? "Ouvrir le sélecteur de routines" : "Open routine selector", "actions", q);
        } else if (!strcasecmp(q, "cb") || !strncasecmp(q, "clip", 4)) {
            ajouter_section(g_fr ? "PRESSE-PAPIERS" : "CLIPBOARD");
            first_row = ajouter_item(ITEM_ACTION, -1, "edit-paste", "edit-paste",
                g_fr ? "Historique du presse-papiers (RAM)" : "Clipboard history (RAM)",
                g_fr ? "20 derniers éléments en mémoire vive" : "Last 20 entries in RAM", "clips", q);
        }
    }

    /* Mode Calcul ou expression détectée */
    if (*q && (g_mode == MODE_TOUT || g_mode == MODE_CALCUL)) {
        char calc[256];
        if (evaluer_calcul(q, calc, sizeof calc)) {
            ajouter_section(g_fr ? "CALCUL & CONVERSION" : "CALC & CONVERSION");
            GtkWidget *r = ajouter_item(ITEM_CALC, -1, "accessories-calculator", "accessories-calculator",
                                        calc, q, "", q);
            if (!first_row) first_row = r;
        }
    }

    /* Préfixe fichiers « f ... » ou « ~/... » */
    int forcer_fichiers = (g_mode == MODE_FICHIERS || g_mode == MODE_RECENTS);
    const char *q_fich = q;
    if (g_mode == MODE_TOUT) {
        if (!strncasecmp(q, "f ", 2)) { forcer_fichiers = 1; q_fich = q + 2; }
        else if (!strncmp(q, "~/", 2)) { forcer_fichiers = 1; q_fich = q + 2; }
    }

    char *qn = normaliser(q);

    /* Applications intelligentes */
    if (!forcer_fichiers && g_mode == MODE_TOUT) {
        int matches[MAX_APPS];
        int nb = 0;
        int max_a = *q ? 8 : 6;
        if (!*q) {
            for (int i = 0; i < n_apps && nb < max_a; i++) matches[nb++] = i;
        } else {
            for (int prio = 0; prio < 3 && nb < max_a; prio++) {
                for (int i = 0; i < n_apps && nb < max_a; i++) {
                    int ok = 0;
                    if (prio == 0) ok = (strncmp(apps[i].nom_norm, qn, strlen(qn)) == 0);
                    else if (prio == 1) ok = (strstr(apps[i].nom_norm, qn) != NULL);
                    else ok = (strstr(apps[i].meta_norm, qn) != NULL);
                    if (!ok) continue;
                    int deja = 0;
                    for (int k = 0; k < nb; k++) if (matches[k] == i) deja = 1;
                    if (!deja) matches[nb++] = i;
                }
            }
        }
        if (nb > 0) {
            ajouter_section("APPLICATIONS");
            for (int k = 0; k < nb; k++) {
                AppItem *a = &apps[matches[k]];
                GtkWidget *r = ajouter_item(ITEM_APP, a->idx, a->icone, "application-x-executable",
                                            a->nom, a->meta[0] ? a->meta : "Application", "", "");
                if (!first_row) first_row = r;
            }
        }
    }

    /* Fichiers locaux */
    if (g_mode != MODE_CALCUL && n_fichiers > 0) {
        char *qfn = normaliser(q_fich);
        int nb_f = 0;
        int max_f = forcer_fichiers ? 14 : (*q ? 6 : 4);
        int idx_f[16];
        for (int i = 0; i < n_fichiers && nb_f < max_f; i++) {
            if (!*qfn || strstr(fichiers[i].norm, qfn)) {
                idx_f[nb_f++] = i;
            }
        }
        free(qfn);
        if (nb_f > 0) {
            ajouter_section(g_mode == MODE_RECENTS
                ? (g_fr ? "FICHIERS RÉCENTS" : "RECENT FILES")
                : (g_fr ? "FICHIERS LOCAUX" : "LOCAL FILES"));
            for (int k = 0; k < nb_f; k++) {
                FileItem *f = &fichiers[idx_f[k]];
                GtkWidget *r = ajouter_item(ITEM_FICHIER, -1, f->icone, "text-x-generic",
                                            f->nom, f->sous, f->chemin, "");
                if (!first_row) first_row = r;
            }
        }
    }

    free(qn);

    if (n_items == 0) {
        GtkWidget *row = gtk_list_box_row_new();
        gtk_list_box_row_set_selectable(GTK_LIST_BOX_ROW(row), FALSE);
        g_object_set_data(G_OBJECT(row), "spot-idx", GINT_TO_POINTER(-1));
        GtkWidget *lb = gtk_label_new(g_mode == MODE_CALCUL
            ? (g_fr ? "Saisis un calcul (ex. 2*(3+4), 25 c in f, mdp 20)…"
                    : "Type a calculation (e.g. 2*(3+4), 25 c in f, pass 20)…")
            : (g_fr ? "Aucun résultat local" : "No local result"));
        gtk_style_context_add_class(gtk_widget_get_style_context(lb), "vide-txt");
        gtk_container_add(GTK_CONTAINER(row), lb);
        gtk_list_box_insert(GTK_LIST_BOX(g_list), row, -1);
    }

    gtk_widget_show_all(g_list);
    if (first_row) {
        gtk_list_box_select_row(GTK_LIST_BOX(g_list), GTK_LIST_BOX_ROW(first_row));
        afficher_apercu(GPOINTER_TO_INT(g_object_get_data(G_OBJECT(first_row), "spot-idx")));
    } else {
        afficher_apercu(-1);
    }
}

static void changer_mode(int m) {
    g_mode = m;
    if (m == MODE_FICHIERS) charger_fichiers_cmd("linxos-lanceur fichiers '' 2>/dev/null");
    else if (m == MODE_RECENTS) charger_fichiers_cmd("linxos-lanceur recents 15 2>/dev/null");
    else if (!g_fichiers_charges) charger_fichiers_cmd("linxos-lanceur recents 15 2>/dev/null");
    maj_boutons_modes();
    reconstruire_liste(gtk_entry_get_text(GTK_ENTRY(g_entry)));
    gtk_widget_grab_focus(g_entry);
}

static void sur_clic_mode(GtkWidget *w, gpointer data) {
    (void)w;
    changer_mode(GPOINTER_TO_INT(data));
}

static void sur_recherche(GtkEditable *ed, gpointer data) {
    (void)data;
    reconstruire_liste(gtk_entry_get_text(GTK_ENTRY(ed)));
}

static void sur_entree_validee(GtkEntry *ed, gpointer data) {
    (void)data;
    GtkListBoxRow *sel = gtk_list_box_get_selected_row(GTK_LIST_BOX(g_list));
    if (sel) {
        int pos = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(sel), "spot-idx"));
        if (pos >= 0 && pos < n_items) {
            executer_item(pos);
            return;
        }
    }
    const char *q = gtk_entry_get_text(ed);
    if (q && *q) {
        const char *c[] = {"/usr/libexec/linxos/linxos-calcul-mode", "--copy", q, NULL};
        lancer_async(c);
        gtk_main_quit();
    }
}

static void deplacer_selection(int dir) {
    GList *rows = gtk_container_get_children(GTK_CONTAINER(g_list));
    int total = (int)g_list_length(rows);
    if (total == 0) { g_list_free(rows); return; }

    GtkListBoxRow *sel = gtk_list_box_get_selected_row(GTK_LIST_BOX(g_list));
    int cur = sel ? gtk_list_box_row_get_index(sel) : -1;
    for (int step = 1; step <= total; step++) {
        int idx = (cur + dir * step + total * 4) % total;
        GtkListBoxRow *r = gtk_list_box_get_row_at_index(GTK_LIST_BOX(g_list), idx);
        if (r && gtk_list_box_row_get_selectable(r)) {
            gtk_list_box_select_row(GTK_LIST_BOX(g_list), r);
            break;
        }
    }
    g_list_free(rows);
}

static gboolean sur_touche(GtkWidget *w, GdkEventKey *ev, gpointer data) {
    (void)w;
    (void)data;
    if (ev->keyval == GDK_KEY_Escape || ev->keyval == GDK_KEY_Super_L || ev->keyval == GDK_KEY_Super_R) {
        gtk_main_quit();
        return TRUE;
    }
    if (ev->keyval == GDK_KEY_Down) { deplacer_selection(1); return TRUE; }
    if (ev->keyval == GDK_KEY_Up) { deplacer_selection(-1); return TRUE; }
    if (ev->state & GDK_MOD1_MASK) {
        if (ev->keyval == GDK_KEY_1) {
            GtkListBoxRow *sel = gtk_list_box_get_selected_row(GTK_LIST_BOX(g_list));
            int pos = sel ? GPOINTER_TO_INT(g_object_get_data(G_OBJECT(sel), "spot-idx")) : -1;
            if (pos >= 0 && pos < n_items && items[pos].type == ITEM_FICHIER) {
                const char *c[] = {"/usr/bin/linxos-apercu", items[pos].cible, NULL};
                lancer_async(c);
                gtk_main_quit();
            } else {
                changer_mode(MODE_FICHIERS);
            }
            return TRUE;
        }
        if (ev->keyval == GDK_KEY_2) {
            const char *c[] = {"/usr/bin/linxos-palette", NULL};
            lancer_async(c);
            gtk_main_quit();
            return TRUE;
        }
        if (ev->keyval == GDK_KEY_3) {
            changer_mode(MODE_RECENTS);
            return TRUE;
        }
    }
    return FALSE;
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
    if (w < 700) w = 700;
    if (h < 446) h = 446;
    int x = geo.x + (geo.width - w) / 2;
    int y = geo.y + (int)(geo.height * 0.19);
    if (x < geo.x + 8) x = geo.x + 8;
    if (y + h > geo.y + geo.height - 16) y = geo.y + geo.height - h - 16;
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
    g_timeout_add(40, recentrer_differe, win);
    gtk_window_present(GTK_WINDOW(win));
    if (g_entry) gtk_widget_grab_focus(g_entry);
    return FALSE;
}

static void appliquer_css(int sombre) {
    const char *css = sombre
        ? "window.spot { background-color: #1e1f26; color: #f4f5fa; font-family: Inter, sans-serif; }\n"
          "window.spot.compose { background-color: transparent; }\n"
          ".cadre { background-color: rgba(30, 31, 38, 0.99); border: 1px solid rgba(255,255,255,0.16); border-radius: 0px; }\n"
          "window.spot.compose .cadre { border-radius: 16px; }\n"
          ".barre-haut { padding: 14px 18px 10px 18px; border-bottom: 1px solid rgba(255,255,255,0.10); }\n"
          "entry.spot-entry { background: transparent; border: none; color: #ffffff; font-size: 20px; font-weight: 400; padding: 2px 4px; box-shadow: none; }\n"
          "button.mode-pill { background: transparent; border: 1px solid transparent; border-radius: 99px; padding: 3px 10px; font-size: 11px; color: #a4a7b8; box-shadow: none; background-image: none; }\n"
          "button.mode-pill:hover { background: rgba(255,255,255,0.08); color: #ffffff; }\n"
          "button.mode-pill.mode-actif { background: rgba(10,132,255,0.24); border-color: rgba(10,132,255,0.55); color: #7ac0ff; font-weight: 600; }\n"
          ".col-gauche { padding: 8px 8px 10px 10px; border-right: 1px solid rgba(255,255,255,0.09); }\n"
          ".col-droite { padding: 16px 20px; }\n"
          "list.spot-list { background: transparent; }\n"
          "list.spot-list row { border-radius: 8px; padding: 0; margin: 1px 0; background: transparent; }\n"
          "list.spot-list row:selected { background: #0a84ff; color: #ffffff; }\n"
          "list.spot-list row:selected label { color: #ffffff; }\n"
          "list.spot-list row:hover:not(:selected) { background: rgba(255,255,255,0.07); }\n"
          ".sec-hdr { font-size: 10px; font-weight: 700; letter-spacing: 0.6px; color: #8c90a4; padding: 8px 10px 3px 10px; }\n"
          ".spot-row-box { padding: 6px 10px; }\n"
          ".row-titre { font-size: 13px; font-weight: 500; color: #f2f3f8; }\n"
          ".row-calc { font-size: 14px; font-weight: 700; color: #7ac0ff; }\n"
          ".row-sous { font-size: 11px; color: #9a9eb0; }\n"
          ".prev-badge { font-size: 10px; font-weight: 700; letter-spacing: 0.7px; color: #7ac0ff; background: rgba(10,132,255,0.16); border-radius: 6px; padding: 3px 8px; }\n"
          ".prev-titre { font-size: 16px; font-weight: 600; color: #ffffff; }\n"
          ".prev-desc { font-size: 12px; color: #a6aab8; }\n"
          ".prev-hint { font-size: 12px; color: #9ca0b2; }\n"
          ".prev-foot { font-size: 11px; color: #8c90a4; padding-top: 8px; border-top: 1px solid rgba(255,255,255,0.08); }\n"
          ".calc-card { background: rgba(255,255,255,0.06); border: 1px solid rgba(255,255,255,0.10); border-radius: 12px; padding: 20px 14px; }\n"
          ".calc-expr { font-size: 13px; color: #a4a8ba; }\n"
          ".calc-big { font-size: 34px; font-weight: 700; color: #ffffff; }\n"
          ".calc-med { font-size: 19px; font-weight: 700; color: #ffffff; }\n"
          ".prev-code { background: rgba(0,0,0,0.28); border: 1px solid rgba(255,255,255,0.08); border-radius: 8px; padding: 8px 10px; font-family: monospace; font-size: 10.5px; color: #cfd3e0; }\n"
          ".vide-txt { font-size: 12.5px; color: #8c90a4; padding: 24px 12px; }\n"
        : "window.spot { background-color: #f5f6fa; color: #1d1d1f; font-family: Inter, sans-serif; }\n"
          "window.spot.compose { background-color: transparent; }\n"
          ".cadre { background-color: rgba(246, 247, 251, 0.99); border: 1px solid rgba(0,0,0,0.14); border-radius: 0px; }\n"
          "window.spot.compose .cadre { border-radius: 16px; }\n"
          ".barre-haut { padding: 14px 18px 10px 18px; border-bottom: 1px solid rgba(0,0,0,0.09); }\n"
          "entry.spot-entry { background: transparent; border: none; color: #1d1d1f; font-size: 20px; font-weight: 400; padding: 2px 4px; box-shadow: none; }\n"
          "button.mode-pill { background: transparent; border: 1px solid transparent; border-radius: 99px; padding: 3px 10px; font-size: 11px; color: #636674; box-shadow: none; background-image: none; }\n"
          "button.mode-pill:hover { background: rgba(0,0,0,0.06); color: #1d1d1f; }\n"
          "button.mode-pill.mode-actif { background: rgba(0,122,255,0.13); border-color: rgba(0,122,255,0.40); color: #0066d6; font-weight: 600; }\n"
          ".col-gauche { padding: 8px 8px 10px 10px; border-right: 1px solid rgba(0,0,0,0.08); }\n"
          ".col-droite { padding: 16px 20px; }\n"
          "list.spot-list { background: transparent; }\n"
          "list.spot-list row { border-radius: 8px; padding: 0; margin: 1px 0; background: transparent; }\n"
          "list.spot-list row:selected { background: #007aff; color: #ffffff; }\n"
          "list.spot-list row:selected label { color: #ffffff; }\n"
          "list.spot-list row:hover:not(:selected) { background: rgba(0,0,0,0.05); }\n"
          ".sec-hdr { font-size: 10px; font-weight: 700; letter-spacing: 0.6px; color: #6e7280; padding: 8px 10px 3px 10px; }\n"
          ".spot-row-box { padding: 6px 10px; }\n"
          ".row-titre { font-size: 13px; font-weight: 500; color: #1d1d1f; }\n"
          ".row-calc { font-size: 14px; font-weight: 700; color: #0066d6; }\n"
          ".row-sous { font-size: 11px; color: #636674; }\n"
          ".prev-badge { font-size: 10px; font-weight: 700; letter-spacing: 0.7px; color: #0066d6; background: rgba(0,122,255,0.12); border-radius: 6px; padding: 3px 8px; }\n"
          ".prev-titre { font-size: 16px; font-weight: 600; color: #1d1d1f; }\n"
          ".prev-desc { font-size: 12px; color: #5c606e; }\n"
          ".prev-hint { font-size: 12px; color: #5c606e; }\n"
          ".prev-foot { font-size: 11px; color: #6e7280; padding-top: 8px; border-top: 1px solid rgba(0,0,0,0.08); }\n"
          ".calc-card { background: #ffffff; border: 1px solid rgba(0,0,0,0.09); border-radius: 12px; padding: 20px 14px; }\n"
          ".calc-expr { font-size: 13px; color: #636674; }\n"
          ".calc-big { font-size: 34px; font-weight: 700; color: #1d1d1f; }\n"
          ".calc-med { font-size: 19px; font-weight: 700; color: #1d1d1f; }\n"
          ".prev-code { background: rgba(0,0,0,0.04); border: 1px solid rgba(0,0,0,0.08); border-radius: 8px; padding: 8px 10px; font-family: monospace; font-size: 10.5px; color: #2b2e38; }\n"
          ".vide-txt { font-size: 12.5px; color: #6e7280; padding: 24px 12px; }\n";

    GtkCssProvider *prov = gtk_css_provider_new();
    gtk_css_provider_load_from_data(prov, css, -1, NULL);
    gtk_style_context_add_provider_for_screen(
        gdk_screen_get_default(), GTK_STYLE_PROVIDER(prov),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(prov);
}

int main(int argc, char **argv) {
    const char *init_filtre = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) {
            puts("linxos-spot [--fichiers [filtre] | --recents | --calcul] : Spotlight natif C/GTK3 avec aperçu en direct");
            return 0;
        } else if (!strcmp(argv[i], "--fichiers")) {
            g_mode = MODE_FICHIERS;
            if (i + 1 < argc && argv[i + 1][0] != '-') init_filtre = argv[++i];
        } else if (!strcmp(argv[i], "--recents")) {
            g_mode = MODE_RECENTS;
        } else if (!strcmp(argv[i], "--calcul")) {
            g_mode = MODE_CALCUL;
        }
    }

    setenv("GDK_GL", "disable", 1);
    setenv("NO_AT_BRIDGE", "1", 1);
    g_set_prgname("linxos-spot");
    gtk_init(&argc, &argv);
    setlocale(LC_NUMERIC, "C");

    const char *env_s = getenv("LINXOS_SPOT_SOMBRE");
    g_sombre = env_s && (!strcmp(env_s, "1") || !strcmp(env_s, "true"));
    const char *lang = getenv("LANG");
    g_fr = (!lang || !strncmp(lang, "fr", 2));

    GdkScreen *def_scr = gdk_screen_get_default();
    int compose = def_scr && gdk_screen_is_composited(def_scr) && gdk_screen_get_rgba_visual(def_scr);
    appliquer_css(g_sombre);

    charger_apps();
    if (g_mode == MODE_FICHIERS) charger_fichiers_cmd("linxos-lanceur fichiers '' 2>/dev/null");
    else charger_fichiers_cmd("linxos-lanceur recents 15 2>/dev/null");

    g_win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(g_win), "Spotlight");
    gtk_window_set_decorated(GTK_WINDOW(g_win), FALSE);
    gtk_window_set_resizable(GTK_WINDOW(g_win), FALSE);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(g_win), TRUE);
    gtk_window_set_skip_pager_hint(GTK_WINDOW(g_win), TRUE);
    gtk_window_set_keep_above(GTK_WINDOW(g_win), TRUE);
    gtk_window_set_type_hint(GTK_WINDOW(g_win), GDK_WINDOW_TYPE_HINT_UTILITY);
    gtk_window_set_position(GTK_WINDOW(g_win), GTK_WIN_POS_CENTER);
    gtk_widget_set_size_request(g_win, 700, 446);
    gtk_style_context_add_class(gtk_widget_get_style_context(g_win), "spot");
    if (compose) {
        gtk_style_context_add_class(gtk_widget_get_style_context(g_win), "compose");
        GdkVisual *vis = gdk_screen_get_rgba_visual(gtk_widget_get_screen(g_win));
        if (vis) gtk_widget_set_visual(g_win, vis);
    }

    GtkWidget *cadre = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(cadre), "cadre");
    gtk_container_add(GTK_CONTAINER(g_win), cadre);

    /* Barre supérieure Spotlight + pilules de mode */
    GtkWidget *haut = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(haut), "barre-haut");
    gtk_box_pack_start(GTK_BOX(cadre), haut, FALSE, FALSE, 0);

    GtkWidget *ligne_s = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget *ic_loupe = gtk_image_new_from_icon_name("system-search-symbolic", GTK_ICON_SIZE_DND);
    gtk_image_set_pixel_size(GTK_IMAGE(ic_loupe), 22);
    gtk_box_pack_start(GTK_BOX(ligne_s), ic_loupe, FALSE, FALSE, 0);

    g_entry = gtk_entry_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(g_entry), "spot-entry");
    gtk_entry_set_placeholder_text(GTK_ENTRY(g_entry),
        g_fr ? "Recherche Spotlight…" : "Spotlight Search…");
    g_signal_connect(g_entry, "changed", G_CALLBACK(sur_recherche), NULL);
    g_signal_connect(g_entry, "activate", G_CALLBACK(sur_entree_validee), NULL);
    g_signal_connect(g_entry, "key-press-event", G_CALLBACK(sur_touche), NULL);
    gtk_box_pack_start(GTK_BOX(ligne_s), g_entry, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(haut), ligne_s, FALSE, FALSE, 0);

    GtkWidget *pilules = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    const char *const lib_fr[4] = {"Tout", "Fichiers (Alt+1)", "Récents (Alt+3)", "Calcul"};
    const char *const lib_en[4] = {"All", "Files (Alt+1)", "Recent (Alt+3)", "Calc"};
    for (int i = 0; i < 4; i++) {
        g_btn_modes[i] = gtk_button_new_with_label(g_fr ? lib_fr[i] : lib_en[i]);
        gtk_style_context_add_class(gtk_widget_get_style_context(g_btn_modes[i]), "mode-pill");
        g_signal_connect(g_btn_modes[i], "clicked", G_CALLBACK(sur_clic_mode), GINT_TO_POINTER(i));
        gtk_box_pack_start(GTK_BOX(pilules), g_btn_modes[i], FALSE, FALSE, 0);
    }
    gtk_box_pack_start(GTK_BOX(haut), pilules, FALSE, FALSE, 0);

    /* Corps 2 colonnes : résultats groupés à gauche + aperçu en direct à droite */
    GtkWidget *corps = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_box_pack_start(GTK_BOX(cadre), corps, TRUE, TRUE, 0);

    GtkWidget *scr = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scr), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_size_request(scr, 368, 344);
    gtk_style_context_add_class(gtk_widget_get_style_context(scr), "col-gauche");

    g_list = gtk_list_box_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(g_list), "spot-list");
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(g_list), GTK_SELECTION_SINGLE);
    g_signal_connect(g_list, "row-selected", G_CALLBACK(sur_selection), NULL);
    g_signal_connect(g_list, "row-activated", G_CALLBACK(sur_activation), NULL);
    gtk_container_add(GTK_CONTAINER(scr), g_list);
    gtk_box_pack_start(GTK_BOX(corps), scr, FALSE, FALSE, 0);

    g_preview = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_size_request(g_preview, 330, 344);
    gtk_style_context_add_class(gtk_widget_get_style_context(g_preview), "col-droite");
    gtk_box_pack_start(GTK_BOX(corps), g_preview, TRUE, TRUE, 0);

    maj_boutons_modes();
    if (init_filtre && *init_filtre) gtk_entry_set_text(GTK_ENTRY(g_entry), init_filtre);
    else reconstruire_liste("");

    g_signal_connect(g_win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    g_signal_connect(g_win, "key-press-event", G_CALLBACK(sur_touche), NULL);
    g_signal_connect(g_win, "map-event", G_CALLBACK(sur_map), NULL);

    gtk_widget_show_all(g_win);
    placer_haut_centre(g_win);
    gtk_widget_grab_focus(g_entry);
    gtk_main();
    return 0;
}
