/* Lynx OS : Aperçu rapide natif C / GTK3 (façon Quick Look / GNOME Sushi),
 * identique et cohérent sur les quatre interfaces (Expert, Windows 11, macOS Tahoe, Lite).
 *
 *   linxos-apercu CHEMIN
 *   linxos-apercu --help
 *
 * Zéro processus résident (0 Kio au repos), zéro coin noir sous xrender/picom,
 * GDK_GL=disable empêche le chargement de Mesa/libLLVM.
 * Touches : Espace, Échap ou Q pour fermer ; Entrée pour ouvrir.
 */
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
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

#define MAX_TEXTE (128 * 1024)
#define MAX_DIR_ITEMS 400

typedef struct {
    char *nom;
    int est_dir;
    off_t taille;
} DirEntry;

static char g_cible[4096] = "";
static int g_est_media = 0;
static int g_fr = 1;
static GtkWidget *g_win = NULL;

static void format_taille(off_t o, char *buf, size_t sz) {
    if (o < 1024) snprintf(buf, sz, "%lld %s", (long long)o, g_fr ? "octets" : "B");
    else if (o < 1024LL * 1024) snprintf(buf, sz, "%.1f %s", o / 1024.0, g_fr ? "Kio" : "KiB");
    else if (o < 1024LL * 1024 * 1024) snprintf(buf, sz, "%.1f %s", o / (1024.0 * 1024.0), g_fr ? "Mio" : "MiB");
    else snprintf(buf, sz, "%.2f %s", o / (1024.0 * 1024.0 * 1024.0), g_fr ? "Gio" : "GiB");
}

static const char *extension_de(const char *nom) {
    const char *dot = strrchr(nom, '.');
    return (dot && dot != nom && dot[1]) ? dot + 1 : "";
}

static int ext_est(const char *ext, const char *const *liste) {
    for (int i = 0; liste[i]; i++) {
        if (!strcasecmp(ext, liste[i])) return 1;
    }
    return 0;
}

static char *lancer_capture(const char *const argv[], size_t max_bytes) {
    gchar *out = NULL;
    gint status = 0;
    if (!g_spawn_sync(NULL, (gchar **)argv, NULL,
                      G_SPAWN_SEARCH_PATH | G_SPAWN_STDERR_TO_DEV_NULL,
                      NULL, NULL, &out, NULL, &status, NULL)) {
        return NULL;
    }
    if (!out || !*out) {
        g_free(out);
        return NULL;
    }
    size_t len = strlen(out);
    if (len > max_bytes) {
        len = max_bytes;
        while (len > 0 && ((unsigned char)out[len] & 0xC0) == 0x80) len--;
        out[len] = '\0';
    }
    if (!g_utf8_validate(out, -1, NULL)) {
        gchar *clean = g_utf8_make_valid(out, -1);
        g_free(out);
        return clean;
    }
    return out;
}

static void ouvrir_cible(void) {
    if (!g_cible[0]) return;
    if (g_est_media) {
        const char *argv[] = {"mpv", "--force-window=yes", "--", g_cible, NULL};
        g_spawn_async(NULL, (gchar **)argv, NULL,
                      G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL,
                      NULL, NULL, NULL, NULL);
    } else {
        const char *argv[] = {"xdg-open", g_cible, NULL};
        g_spawn_async(NULL, (gchar **)argv, NULL,
                      G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL,
                      NULL, NULL, NULL, NULL);
    }
    gtk_main_quit();
}

static void sur_ouvrir(GtkWidget *w, gpointer data) {
    (void)w;
    (void)data;
    ouvrir_cible();
}

static void sur_copier_chemin(GtkWidget *w, gpointer data) {
    (void)data;
    const char *argv[] = {"sh", "-c", "printf '%s' \"$1\" | xclip -selection clipboard", "_", g_cible, NULL};
    g_spawn_async(NULL, (gchar **)argv, NULL,
                  G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL,
                  NULL, NULL, NULL, NULL);
    gtk_button_set_label(GTK_BUTTON(w), g_fr ? "Chemin copié ✓" : "Path copied ✓");
}

static void sur_fermer(GtkWidget *w, gpointer data) {
    (void)w;
    (void)data;
    gtk_main_quit();
}

static gboolean sur_touche(GtkWidget *w, GdkEventKey *ev, gpointer data) {
    (void)w;
    (void)data;
    if (ev->keyval == GDK_KEY_Escape || ev->keyval == GDK_KEY_space ||
        ev->keyval == GDK_KEY_q || ev->keyval == GDK_KEY_Q) {
        gtk_main_quit();
        return TRUE;
    }
    if ((ev->state & GDK_CONTROL_MASK) && ev->keyval == GDK_KEY_w) {
        gtk_main_quit();
        return TRUE;
    }
    if (ev->keyval == GDK_KEY_Return || ev->keyval == GDK_KEY_KP_Enter) {
        ouvrir_cible();
        return TRUE;
    }
    return FALSE;
}

static gboolean sur_map(GtkWidget *w, GdkEvent *ev, gpointer data) {
    (void)ev;
    (void)data;
    GdkWindow *gw = gtk_widget_get_window(w);
    if (gw) gdk_window_focus(gw, GDK_CURRENT_TIME);
    malloc_trim(0);
    return FALSE;
}

static int cmp_dir_entry(const void *a, const void *b) {
    const DirEntry *ea = (const DirEntry *)a;
    const DirEntry *eb = (const DirEntry *)b;
    if (ea->est_dir != eb->est_dir) return eb->est_dir - ea->est_dir;
    return strcasecmp(ea->nom, eb->nom);
}

static GtkWidget *creer_vue_texte(const char *texte) {
    GtkWidget *scr = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scr), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_style_context_add_class(gtk_widget_get_style_context(scr), "zone-texte");

    GtkWidget *tv = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(tv), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(tv), FALSE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(tv), GTK_WRAP_NONE);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(tv), 14);
    gtk_text_view_set_right_margin(GTK_TEXT_VIEW(tv), 14);
    gtk_text_view_set_top_margin(GTK_TEXT_VIEW(tv), 10);
    gtk_text_view_set_bottom_margin(GTK_TEXT_VIEW(tv), 10);
    gtk_style_context_add_class(gtk_widget_get_style_context(tv), "apercu-code");
    gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(tv)), texte, -1);
    g_signal_connect(tv, "key-press-event", G_CALLBACK(sur_touche), NULL);
    gtk_container_add(GTK_CONTAINER(scr), tv);
    return scr;
}

static char *formater_hex(const unsigned char *buf, size_t n) {
    GString *gs = g_string_new(g_fr
        ? "(Fichier binaire — aperçu hexadécimal des 512 premiers octets)\n\n"
        : "(Binary file — hexadecimal preview of the first 512 bytes)\n\n");
    size_t lim = n < 512 ? n : 512;
    for (size_t i = 0; i < lim; i += 16) {
        g_string_append_printf(gs, "%04zx  ", i);
        for (size_t j = 0; j < 16; j++) {
            if (i + j < lim) g_string_append_printf(gs, "%02x ", buf[i + j]);
            else g_string_append(gs, "   ");
            if (j == 7) g_string_append_c(gs, ' ');
        }
        g_string_append(gs, " |");
        for (size_t j = 0; j < 16 && i + j < lim; j++) {
            unsigned char c = buf[i + j];
            g_string_append_c(gs, (c >= 32 && c < 127) ? (char)c : '.');
        }
        g_string_append(gs, "|\n");
    }
    return g_string_free(gs, FALSE);
}

static void lire_profil(char *iface, size_t isz, int *sombre) {
    snprintf(iface, isz, "expert");
    *sombre = 1;
    const char *desk = getenv("XDG_CURRENT_DESKTOP");
    if (desk && strstr(desk, "Lite")) {
        snprintf(iface, isz, "lite");
        *sombre = 1;
        return;
    }
    const char *home = getenv("HOME");
    char p[512], v[32] = "";
    snprintf(p, sizeof p, "%s/.config/linxos/interface", home ? home : "");
    FILE *f = fopen(p, "r");
    if (f) {
        if (fgets(iface, (int)isz, f)) iface[strcspn(iface, "\r\n")] = '\0';
        fclose(f);
    }
    if (!strcmp(iface, "windows") || !strcmp(iface, "macos")) {
        snprintf(p, sizeof p, "%s/.config/linxos/variante-appliquee", home ? home : "");
        f = fopen(p, "r");
        if (f) {
            if (fgets(v, sizeof v, f)) v[strcspn(v, "\r\n")] = '\0';
            fclose(f);
        }
        *sombre = !strcmp(v, "sombre");
    }
}

static void appliquer_css(const char *iface, int sombre) {
    int rayon = !strcmp(iface, "macos") ? 16 : (!strcmp(iface, "windows") ? 12 : 14);
    const char *accent = !strcmp(iface, "macos") ? (sombre ? "#0a84ff" : "#007aff")
                       : (!strcmp(iface, "windows") ? (sombre ? "#4cc2ff" : "#0067c0") : "#3584e4");
    const char *accent_fg = (!strcmp(iface, "windows") && sombre) ? "#0a1018" : "#ffffff";

    char css[3200];
    if (!sombre) {
        snprintf(css, sizeof css,
            "window.apercu { background-color: #f6f7fb; color: #1d1d1f; font-family: Inter, sans-serif; }\n"
            "window.apercu.compose { background-color: transparent; }\n"
            ".cadre { background-color: rgba(248, 249, 253, 0.99); border: 1px solid rgba(0,0,0,0.14); border-radius: 0px; }\n"
            "window.apercu.compose .cadre { border-radius: %dpx; }\n"
            ".entete { padding: 14px 18px; border-bottom: 1px solid rgba(0,0,0,0.09); }\n"
            ".titre { font-size: 15px; font-weight: 600; color: #1d1d1f; }\n"
            ".meta { font-size: 11.5px; color: #5e6270; }\n"
            "button.btn-sec { background: rgba(0,0,0,0.055); border: 1px solid rgba(0,0,0,0.10); border-radius: 8px; padding: 6px 12px; font-size: 12px; font-weight: 500; color: #1d1d1f; box-shadow: none; background-image: none; }\n"
            "button.btn-sec:hover { background: rgba(0,0,0,0.10); }\n"
            "button.btn-pri { background: %s; border: none; border-radius: 8px; padding: 6px 14px; font-size: 12px; font-weight: 600; color: %s; box-shadow: none; background-image: none; }\n"
            "button.btn-pri:hover { opacity: 0.92; }\n"
            ".zone-img { background: rgba(0,0,0,0.035); padding: 16px; }\n"
            ".zone-texte { background: #ffffff; }\n"
            "textview.apercu-code, textview.apercu-code text { background-color: #ffffff; color: #1e222b; font-family: 'JetBrains Mono', monospace; font-size: 10.5pt; }\n"
            ".carte-media { padding: 36px 28px; }\n"
            ".media-nom { font-size: 18px; font-weight: 600; color: #1d1d1f; }\n"
            ".media-info { font-size: 12.5px; color: #5e6270; }\n"
            ".pied { padding: 8px 18px; border-top: 1px solid rgba(0,0,0,0.08); background: rgba(0,0,0,0.02); border-radius: 0px; }\n"
            "window.apercu.compose .pied { border-radius: 0 0 %dpx %dpx; }\n"
            ".pied-txt { font-size: 11px; color: #636775; }\n",
            rayon, accent, accent_fg, rayon - 1, rayon - 1);
    } else {
        snprintf(css, sizeof css,
            "window.apercu { background-color: #1c1e26; color: #f2f3f8; font-family: Inter, sans-serif; }\n"
            "window.apercu.compose { background-color: transparent; }\n"
            ".cadre { background-color: rgba(28, 30, 38, 0.99); border: 1px solid rgba(255,255,255,0.14); border-radius: 0px; }\n"
            "window.apercu.compose .cadre { border-radius: %dpx; }\n"
            ".entete { padding: 14px 18px; border-bottom: 1px solid rgba(255,255,255,0.09); }\n"
            ".titre { font-size: 15px; font-weight: 600; color: #ffffff; }\n"
            ".meta { font-size: 11.5px; color: #9ea2b4; }\n"
            "button.btn-sec { background: rgba(255,255,255,0.08); border: 1px solid rgba(255,255,255,0.13); border-radius: 8px; padding: 6px 12px; font-size: 12px; font-weight: 500; color: #eef0f7; box-shadow: none; background-image: none; }\n"
            "button.btn-sec:hover { background: rgba(255,255,255,0.15); }\n"
            "button.btn-pri { background: %s; border: none; border-radius: 8px; padding: 6px 14px; font-size: 12px; font-weight: 600; color: %s; box-shadow: none; background-image: none; }\n"
            "button.btn-pri:hover { opacity: 0.92; }\n"
            ".zone-img { background: rgba(0,0,0,0.26); padding: 16px; }\n"
            ".zone-texte { background: #15171e; }\n"
            "textview.apercu-code, textview.apercu-code text { background-color: #15171e; color: #e2e6f0; font-family: 'JetBrains Mono', monospace; font-size: 10.5pt; }\n"
            ".carte-media { padding: 36px 28px; }\n"
            ".media-nom { font-size: 18px; font-weight: 600; color: #ffffff; }\n"
            ".media-info { font-size: 12.5px; color: #9ea2b4; }\n"
            ".pied { padding: 8px 18px; border-top: 1px solid rgba(255,255,255,0.08); background: rgba(255,255,255,0.03); border-radius: 0px; }\n"
            "window.apercu.compose .pied { border-radius: 0 0 %dpx %dpx; }\n"
            ".pied-txt { font-size: 11px; color: #969ab0; }\n",
            rayon, accent, accent_fg, rayon - 1, rayon - 1);
    }

    GtkCssProvider *prov = gtk_css_provider_new();
    gtk_css_provider_load_from_data(prov, css, -1, NULL);
    gtk_style_context_add_provider_for_screen(
        gdk_screen_get_default(), GTK_STYLE_PROVIDER(prov),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(prov);
}

int main(int argc, char **argv) {
    const char *path_arg = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) {
            puts("linxos-apercu <fichier|dossier> : Aperçu rapide natif C/GTK3 (Quick Look, 0 Kio au repos)");
            return 0;
        } else if (argv[i][0] != '-') {
            path_arg = argv[i];
        }
    }
    if (!path_arg || !*path_arg) {
        fputs("Usage : linxos-apercu <fichier|dossier>\n", stderr);
        return 1;
    }

    struct stat st;
    if (stat(path_arg, &st) != 0) {
        perror(path_arg);
        return 1;
    }
    if (!realpath(path_arg, g_cible)) {
        snprintf(g_cible, sizeof g_cible, "%s", path_arg);
    }

    setenv("GDK_GL", "disable", 1);
    setenv("NO_AT_BRIDGE", "1", 1);
    g_set_prgname("linxos-apercu");
    gtk_init(&argc, &argv);
    setlocale(LC_NUMERIC, "C");

    const char *lang = getenv("LANG");
    g_fr = (!lang || !strncmp(lang, "fr", 2));

    char iface[32];
    int sombre = 1;
    lire_profil(iface, sizeof iface, &sombre);

    GdkScreen *scr_def = gdk_screen_get_default();
    int compose = scr_def && gdk_screen_is_composited(scr_def) && gdk_screen_get_rgba_visual(scr_def);
    appliquer_css(iface, sombre);

    const char *base = strrchr(g_cible, '/');
    const char *nom = (base && base[1]) ? base + 1 : g_cible;
    const char *ext = extension_de(nom);

    char date_str[64] = "";
    struct tm tm_buf;
    if (localtime_r(&st.st_mtime, &tm_buf)) {
        strftime(date_str, sizeof date_str, "%d/%m/%Y %H:%M", &tm_buf);
    }
    char taille_str[48];
    format_taille(st.st_size, taille_str, sizeof taille_str);

    static const char *const exts_img[] = {"png", "jpg", "jpeg", "webp", "gif", "svg", "bmp", "ico", NULL};
    static const char *const exts_vid[] = {"mp4", "mkv", "webm", "avi", "mov", NULL};
    static const char *const exts_aud[] = {"mp3", "flac", "ogg", "wav", "opus", "m4a", NULL};
    static const char *const exts_zip[] = {"zip", NULL};
    static const char *const exts_tar[] = {"tar", "gz", "tgz", "xz", "bz2", "zst", NULL};
    static const char *const exts_7z[]  = {"7z", NULL};

    const char *icone_nom = "text-x-generic";
    char detail_extra[128] = "";
    GtkWidget *contenu = NULL;

    if (S_ISDIR(st.st_mode)) {
        icone_nom = "folder";
        DirEntry items[MAX_DIR_ITEMS];
        int n = 0;
        DIR *dp = opendir(g_cible);
        if (dp) {
            struct dirent *de;
            while ((de = readdir(dp)) != NULL && n < MAX_DIR_ITEMS) {
                if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, "..")) continue;
                char full[4400];
                snprintf(full, sizeof full, "%s/%s", g_cible, de->d_name);
                struct stat est;
                int is_d = 0;
                off_t sz = 0;
                if (lstat(full, &est) == 0) {
                    is_d = S_ISDIR(est.st_mode);
                    sz = est.st_size;
                }
                items[n].nom = strdup(de->d_name);
                items[n].est_dir = is_d;
                items[n].taille = sz;
                n++;
            }
            closedir(dp);
        }
        qsort(items, (size_t)n, sizeof(DirEntry), cmp_dir_entry);
        GString *gs = g_string_new("");
        for (int i = 0; i < n; i++) {
            char tbuf[32];
            if (items[i].est_dir) snprintf(tbuf, sizeof tbuf, g_fr ? "<dossier>" : "<dir>");
            else format_taille(items[i].taille, tbuf, sizeof tbuf);
            g_string_append_printf(gs, "%-12s  %s%s\n", tbuf, items[i].nom, items[i].est_dir ? "/" : "");
            free(items[i].nom);
        }
        if (n == 0) g_string_append(gs, g_fr ? "(Dossier vide)\n" : "(Empty directory)\n");
        snprintf(detail_extra, sizeof detail_extra, "%d %s", n, g_fr ? "éléments" : "items");
        contenu = creer_vue_texte(gs->str);
        g_string_free(gs, TRUE);
    } else if (ext_est(ext, exts_img)) {
        icone_nom = "image-x-generic";
        GdkPixbuf *pb = gdk_pixbuf_new_from_file(g_cible, NULL);
        if (pb) {
            int orig_w = gdk_pixbuf_get_width(pb);
            int orig_h = gdk_pixbuf_get_height(pb);
            snprintf(detail_extra, sizeof detail_extra, "%d × %d px", orig_w, orig_h);
            int max_w = 800, max_h = 460;
            GdkPixbuf *aff = pb;
            if (orig_w > max_w || orig_h > max_h) {
                double r = (double)max_w / orig_w;
                double rh = (double)max_h / orig_h;
                if (rh < r) r = rh;
                int nw = (int)(orig_w * r);
                int nh = (int)(orig_h * r);
                if (nw < 1) nw = 1;
                if (nh < 1) nh = 1;
                aff = gdk_pixbuf_scale_simple(pb, nw, nh, GDK_INTERP_BILINEAR);
                g_object_unref(pb);
            }
            GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
            gtk_style_context_add_class(gtk_widget_get_style_context(box), "zone-img");
            GtkWidget *img = gtk_image_new_from_pixbuf(aff);
            g_object_unref(aff);
            gtk_widget_set_halign(img, GTK_ALIGN_CENTER);
            gtk_widget_set_valign(img, GTK_ALIGN_CENTER);
            gtk_box_pack_start(GTK_BOX(box), img, TRUE, TRUE, 0);
            contenu = box;
        }
    } else if (ext_est(ext, exts_zip) || ext_est(ext, exts_tar) || ext_est(ext, exts_7z)) {
        icone_nom = "package-x-generic";
        char *txt = NULL;
        if (ext_est(ext, exts_zip)) {
            const char *a[] = {"unzip", "-l", "--", g_cible, NULL};
            txt = lancer_capture(a, MAX_TEXTE);
        } else if (ext_est(ext, exts_tar)) {
            const char *a[] = {"tar", "-tvf", g_cible, NULL};
            txt = lancer_capture(a, MAX_TEXTE);
        } else {
            const char *a[] = {"7z", "l", "--", g_cible, NULL};
            txt = lancer_capture(a, MAX_TEXTE);
        }
        snprintf(detail_extra, sizeof detail_extra, "Archive .%s", ext);
        contenu = creer_vue_texte(txt ? txt : (g_fr ? "(Impossible de lister cette archive)" : "(Unable to list archive)"));
        g_free(txt);
    } else if (!strcasecmp(ext, "pdf")) {
        icone_nom = "application-pdf";
        const char *a_txt[] = {"pdftotext", "-f", "1", "-l", "4", g_cible, "-", NULL};
        char *txt = lancer_capture(a_txt, MAX_TEXTE);
        if (!txt) {
            const char *a_info[] = {"pdfinfo", g_cible, NULL};
            txt = lancer_capture(a_info, 16384);
        }
        snprintf(detail_extra, sizeof detail_extra, "Document PDF");
        if (txt) {
            contenu = creer_vue_texte(txt);
            g_free(txt);
        }
    } else if (ext_est(ext, exts_vid) || ext_est(ext, exts_aud)) {
        g_est_media = 1;
        icone_nom = ext_est(ext, exts_vid) ? "video-x-generic" : "audio-x-generic";
        snprintf(detail_extra, sizeof detail_extra, "%s .%s",
                 ext_est(ext, exts_vid) ? (g_fr ? "Vidéo" : "Video") : "Audio", ext);
    }

    if (!contenu && !S_ISDIR(st.st_mode) && !g_est_media && strcasecmp(ext, "pdf") != 0) {
        FILE *fp = fopen(g_cible, "rb");
        if (fp) {
            unsigned char *buf = malloc(MAX_TEXTE + 1);
            if (buf) {
                size_t nr = fread(buf, 1, MAX_TEXTE, fp);
                buf[nr] = '\0';
                int binaire = 0;
                for (size_t i = 0; i < nr && i < 4096; i++) {
                    if (buf[i] == 0) { binaire = 1; break; }
                }
                if (binaire) {
                    icone_nom = "application-x-executable";
                    snprintf(detail_extra, sizeof detail_extra, g_fr ? "Binaire" : "Binary");
                    char *hx = formater_hex(buf, nr);
                    contenu = creer_vue_texte(hx);
                    g_free(hx);
                } else {
                    int lignes = 1;
                    for (size_t i = 0; i < nr; i++) if (buf[i] == '\n') lignes++;
                    snprintf(detail_extra, sizeof detail_extra, "%d %s", lignes, g_fr ? "lignes" : "lines");
                    gchar *aff = g_utf8_validate((const char *)buf, (gssize)nr, NULL)
                        ? g_strndup((const char *)buf, nr)
                        : g_utf8_make_valid((const char *)buf, (gssize)nr);
                    contenu = creer_vue_texte(aff);
                    g_free(aff);
                }
                free(buf);
            }
            fclose(fp);
        }
    }

    if (!contenu) {
        /* Carte riche pour média, PDF sans pdftotext ou fichier illisible */
        GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
        gtk_style_context_add_class(gtk_widget_get_style_context(box), "carte-media");
        gtk_widget_set_halign(box, GTK_ALIGN_CENTER);
        gtk_widget_set_valign(box, GTK_ALIGN_CENTER);

        GtkWidget *big_ic = gtk_image_new_from_icon_name(icone_nom, GTK_ICON_SIZE_DIALOG);
        gtk_image_set_pixel_size(GTK_IMAGE(big_ic), 72);
        gtk_box_pack_start(GTK_BOX(box), big_ic, FALSE, FALSE, 4);

        GtkWidget *ln = gtk_label_new(nom);
        gtk_style_context_add_class(gtk_widget_get_style_context(ln), "media-nom");
        gtk_label_set_ellipsize(GTK_LABEL(ln), PANGO_ELLIPSIZE_MIDDLE);
        gtk_label_set_max_width_chars(GTK_LABEL(ln), 48);
        gtk_box_pack_start(GTK_BOX(box), ln, FALSE, FALSE, 0);

        char info[256];
        snprintf(info, sizeof info, "%s  ·  %s  ·  %s",
                 detail_extra[0] ? detail_extra : (g_fr ? "Fichier" : "File"),
                 taille_str, date_str);
        GtkWidget *li = gtk_label_new(info);
        gtk_style_context_add_class(gtk_widget_get_style_context(li), "media-info");
        gtk_box_pack_start(GTK_BOX(box), li, FALSE, FALSE, 0);

        GtkWidget *b_go = gtk_button_new_with_label(
            g_est_media ? (g_fr ? "Lire avec MPV (Entrée)" : "Play with MPV (Enter)")
                        : (g_fr ? "Ouvrir avec l'application par défaut (Entrée)" : "Open with default app (Enter)"));
        gtk_widget_set_can_focus(b_go, FALSE);
        gtk_style_context_add_class(gtk_widget_get_style_context(b_go), "btn-pri");
        gtk_widget_set_halign(b_go, GTK_ALIGN_CENTER);
        g_signal_connect(b_go, "clicked", G_CALLBACK(sur_ouvrir), NULL);
        gtk_box_pack_start(GTK_BOX(box), b_go, FALSE, FALSE, 8);
        contenu = box;
    }

    int win_w = 840, win_h = 580;
    g_win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(g_win), g_fr ? "Aperçu rapide" : "Quick Look");
    gtk_window_set_decorated(GTK_WINDOW(g_win), FALSE);
    gtk_window_set_resizable(GTK_WINDOW(g_win), FALSE);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(g_win), TRUE);
    gtk_window_set_skip_pager_hint(GTK_WINDOW(g_win), TRUE);
    gtk_window_set_keep_above(GTK_WINDOW(g_win), TRUE);
    gtk_window_set_type_hint(GTK_WINDOW(g_win), GDK_WINDOW_TYPE_HINT_UTILITY);
    gtk_window_set_position(GTK_WINDOW(g_win), GTK_WIN_POS_CENTER);
    gtk_widget_set_size_request(g_win, win_w, win_h);
    gtk_style_context_add_class(gtk_widget_get_style_context(g_win), "apercu");
    if (compose) {
        gtk_style_context_add_class(gtk_widget_get_style_context(g_win), "compose");
        GdkVisual *vis = gdk_screen_get_rgba_visual(gtk_widget_get_screen(g_win));
        if (vis) gtk_widget_set_visual(g_win, vis);
    }

    GtkWidget *cadre = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(cadre), "cadre");
    gtk_container_add(GTK_CONTAINER(g_win), cadre);

    /* En-tête */
    GtkWidget *entete = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_style_context_add_class(gtk_widget_get_style_context(entete), "entete");

    GtkWidget *ic = gtk_image_new_from_icon_name(icone_nom, GTK_ICON_SIZE_LARGE_TOOLBAR);
    gtk_image_set_pixel_size(GTK_IMAGE(ic), 28);
    gtk_box_pack_start(GTK_BOX(entete), ic, FALSE, FALSE, 0);

    GtkWidget *tvb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    GtkWidget *lt = gtk_label_new(nom);
    gtk_label_set_xalign(GTK_LABEL(lt), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(lt), PANGO_ELLIPSIZE_MIDDLE);
    gtk_style_context_add_class(gtk_widget_get_style_context(lt), "titre");
    gtk_box_pack_start(GTK_BOX(tvb), lt, FALSE, FALSE, 0);

    char meta[300];
    if (detail_extra[0]) {
        snprintf(meta, sizeof meta, "%s  ·  %s  ·  %s", taille_str, detail_extra, date_str);
    } else {
        snprintf(meta, sizeof meta, "%s  ·  %s", taille_str, date_str);
    }
    GtkWidget *lm = gtk_label_new(meta);
    gtk_label_set_xalign(GTK_LABEL(lm), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(lm), PANGO_ELLIPSIZE_END);
    gtk_style_context_add_class(gtk_widget_get_style_context(lm), "meta");
    gtk_box_pack_start(GTK_BOX(tvb), lm, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(entete), tvb, TRUE, TRUE, 0);

    GtkWidget *b_cp = gtk_button_new_with_label(g_fr ? "Copier chemin" : "Copy path");
    gtk_widget_set_can_focus(b_cp, FALSE);
    gtk_style_context_add_class(gtk_widget_get_style_context(b_cp), "btn-sec");
    g_signal_connect(b_cp, "clicked", G_CALLBACK(sur_copier_chemin), NULL);
    gtk_box_pack_start(GTK_BOX(entete), b_cp, FALSE, FALSE, 0);

    GtkWidget *b_open = gtk_button_new_with_label(
        g_est_media ? (g_fr ? "Lire" : "Play") : (g_fr ? "Ouvrir" : "Open"));
    gtk_widget_set_can_focus(b_open, FALSE);
    gtk_style_context_add_class(gtk_widget_get_style_context(b_open), "btn-pri");
    g_signal_connect(b_open, "clicked", G_CALLBACK(sur_ouvrir), NULL);
    gtk_box_pack_start(GTK_BOX(entete), b_open, FALSE, FALSE, 0);

    GtkWidget *b_cls = gtk_button_new_with_label("✕");
    gtk_widget_set_can_focus(b_cls, FALSE);
    gtk_style_context_add_class(gtk_widget_get_style_context(b_cls), "btn-sec");
    g_signal_connect(b_cls, "clicked", G_CALLBACK(sur_fermer), NULL);
    gtk_box_pack_start(GTK_BOX(entete), b_cls, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(cadre), entete, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(cadre), contenu, TRUE, TRUE, 0);

    /* Pied */
    GtkWidget *pied = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(pied), "pied");
    GtkWidget *lp = gtk_label_new(g_cible);
    gtk_label_set_xalign(GTK_LABEL(lp), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(lp), PANGO_ELLIPSIZE_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(lp), "pied-txt");
    gtk_box_pack_start(GTK_BOX(pied), lp, TRUE, TRUE, 0);

    GtkWidget *lh = gtk_label_new(g_fr ? "Espace / Échap : fermer  ·  Entrée : ouvrir"
                                       : "Space / Esc: close  ·  Enter: open");
    gtk_style_context_add_class(gtk_widget_get_style_context(lh), "pied-txt");
    gtk_box_pack_end(GTK_BOX(pied), lh, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(cadre), pied, FALSE, FALSE, 0);

    g_signal_connect(g_win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    g_signal_connect(g_win, "key-press-event", G_CALLBACK(sur_touche), NULL);
    g_signal_connect(g_win, "map-event", G_CALLBACK(sur_map), NULL);

    gtk_widget_show_all(g_win);
    GdkDisplay *disp = gdk_display_get_default();
    if (disp) {
        GdkMonitor *mon = gdk_display_get_primary_monitor(disp);
        if (!mon) mon = gdk_display_get_monitor(disp, 0);
        if (mon) {
            GdkRectangle geo;
            gdk_monitor_get_workarea(mon, &geo);
            gtk_window_move(GTK_WINDOW(g_win), geo.x + (geo.width - win_w) / 2, geo.y + (geo.height - win_h) / 2);
        }
    }
    gtk_main();
    return 0;
}
