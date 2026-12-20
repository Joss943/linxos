/* Lynx OS : Fenêtre « À propos de Lynx OS » native en C / GTK3.
 *
 * Inspirée de « À propos de ce Mac » (macOS Tahoe) et adaptée au thème actif
 * sur les 4 interfaces (macOS Tahoe clair/sombre, Windows 11 Fluent clair/sombre,
 * Expert Qogir-Dark, Lite). Zéro coin noir, zéro processus résident (0 Kio au repos).
 *
 *   linxos-apropos [--help]
 *
 * Lecture matérielle 100 % en C (/etc/os-release, /proc, /sys, statvfs, uname).
 * Le bouton « Copier la fiche » copie un résumé anonymisé (sans nom d'hôte,
 * utilisateur ni adresse IP) prêt pour un signalement de bogue.
 */
#define _GNU_SOURCE
#include <cairo.h>
#include <dirent.h>
#include <fcntl.h>
#include <gdk/gdkkeysyms.h>
#include <gtk/gtk.h>
#include <locale.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <unistd.h>

static char g_fiche_txt[1536] = "";

static void trim_fin(char *s) {
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r' || s[n - 1] == ' ' || s[n - 1] == '\t'))
        s[--n] = '\0';
}

static int lire_ligne_fic(const char *chemin, char *out, size_t sz) {
    FILE *f = fopen(chemin, "r");
    if (!f) { out[0] = '\0'; return 0; }
    if (!fgets(out, (int)sz, f)) { fclose(f); out[0] = '\0'; return 0; }
    fclose(f);
    trim_fin(out);
    return out[0] != '\0';
}

static void lire_conf(const char *nom, char *out, size_t sz, const char *def) {
    const char *home = getenv("HOME");
    if (home && *home) {
        char p[512];
        snprintf(p, sizeof p, "%s/.config/linxos/%s", home, nom);
        if (lire_ligne_fic(p, out, sz)) return;
    }
    snprintf(out, sz, "%s", def);
}

static void lire_version_os(char *ver, size_t vsz) {
    snprintf(ver, vsz, "0.5");
    FILE *f = fopen("/etc/os-release", "r");
    if (!f) return;
    char l[256];
    while (fgets(l, sizeof l, f)) {
        if (!strncmp(l, "VERSION_ID=", 11)) {
            char *p = l + 11;
            trim_fin(p);
            if (*p == '"' || *p == '\'') p++;
            size_t n = strlen(p);
            if (n > 0 && (p[n - 1] == '"' || p[n - 1] == '\'')) p[n - 1] = '\0';
            if (*p) snprintf(ver, vsz, "%s", p);
            break;
        }
    }
    fclose(f);
}

static void lire_machine(char *out, size_t sz, int fr) {
    char prod[128] = "", vend[128] = "";
    lire_ligne_fic("/sys/class/dmi/id/product_name", prod, sizeof prod);
    lire_ligne_fic("/sys/class/dmi/id/sys_vendor", vend, sizeof vend);
    if (!strcmp(prod, "To Be Filled By O.E.M.") || !strcmp(prod, "System Product Name") || !strcmp(prod, "Default string"))
        prod[0] = '\0';
    if (!strcmp(vend, "To Be Filled By O.E.M.") || !strcmp(vend, "System manufacturer") || !strcmp(vend, "Default string"))
        vend[0] = '\0';
    if (*prod && *vend && strncasecmp(prod, vend, strlen(vend)) != 0)
        snprintf(out, sz, "%s %s", vend, prod);
    else if (*prod)
        snprintf(out, sz, "%s", prod);
    else if (*vend)
        snprintf(out, sz, "%s", vend);
    else
        snprintf(out, sz, fr ? "Ordinateur PC x86_64" : "PC x86_64");
}

static void lire_cpu(char *out, size_t sz, int fr) {
    FILE *f = fopen("/proc/cpuinfo", "r");
    char modele[160] = "";
    int coeurs = 0;
    if (f) {
        char l[256];
        while (fgets(l, sizeof l, f)) {
            if (!strncmp(l, "processor", 9)) coeurs++;
            else if (!*modele && !strncmp(l, "model name", 10)) {
                char *c = strchr(l, ':');
                if (c) {
                    c++;
                    while (*c == ' ' || *c == '\t') c++;
                    snprintf(modele, sizeof modele, "%s", c);
                    trim_fin(modele);
                }
            }
        }
        fclose(f);
    }
    /* Compacter les espaces multiples dans le nom CPU */
    char propre[160];
    size_t j = 0;
    int prev_sp = 0;
    for (size_t i = 0; modele[i] && j + 1 < sizeof propre; i++) {
        if (modele[i] == ' ' || modele[i] == '\t') {
            if (!prev_sp) propre[j++] = ' ';
            prev_sp = 1;
        } else {
            propre[j++] = modele[i];
            prev_sp = 0;
        }
    }
    propre[j] = '\0';
    if (!*propre) snprintf(propre, sizeof propre, fr ? "Processeur x86_64" : "x86_64 CPU");
    if (coeurs > 1)
        snprintf(out, sz, "%s (%d %s)", propre, coeurs, fr ? "cœurs" : "cores");
    else
        snprintf(out, sz, "%s", propre);
}

static void lire_memoire(char *out, size_t sz, int fr) {
    FILE *f = fopen("/proc/meminfo", "r");
    unsigned long long mem_kb = 0;
    if (f) {
        char l[128];
        while (fgets(l, sizeof l, f)) {
            if (sscanf(l, "MemTotal: %llu kB", &mem_kb) == 1) break;
        }
        fclose(f);
    }
    double go = (double)mem_kb / 1048576.0;
    char zbuf[64] = "";
    int has_zram = lire_ligne_fic("/sys/block/zram0/disksize", zbuf, sizeof zbuf) && strtoull(zbuf, NULL, 10) > 0;
    if (has_zram)
        snprintf(out, sz, "%.1f %s · zram zstd", go, fr ? "Go" : "GB");
    else
        snprintf(out, sz, "%.1f %s", go, fr ? "Go" : "GB");
}

static void lire_stockage(char *out, size_t sz, char *fstype_out, size_t fsz, int fr) {
    snprintf(fstype_out, fsz, "Linux");
    FILE *m = fopen("/proc/mounts", "r");
    if (m) {
        char dev[128], mp[256], fs[64];
        while (fscanf(m, "%127s %255s %63s %*[^\n]\n", dev, mp, fs) == 3) {
            if (!strcmp(mp, "/") && strcmp(fs, "rootfs") != 0) {
                snprintf(fstype_out, fsz, "%s", fs);
            }
        }
        fclose(m);
    }
    struct statvfs st;
    if (statvfs("/", &st) == 0 && st.f_blocks > 0) {
        double tot = (double)st.f_blocks * (double)st.f_frsize / (1024.0 * 1024.0 * 1024.0);
        double lib = (double)st.f_bavail * (double)st.f_frsize / (1024.0 * 1024.0 * 1024.0);
        snprintf(out, sz, fr ? "%.1f Go libres / %.1f Go (%s)" : "%.1f GB free / %.1f GB (%s)",
                 lib, tot, fstype_out);
    } else {
        snprintf(out, sz, "%s", fstype_out);
    }
}

static void lire_instantanes(char *out, size_t sz, const char *fstype, int fr) {
    const char *dirs[] = {"/@snapshots", "/mnt/snapshots", "/var/lib/linxos/snapshots", NULL};
    for (int i = 0; dirs[i]; i++) {
        DIR *d = opendir(dirs[i]);
        if (!d) continue;
        int n = 0;
        struct dirent *de;
        while ((de = readdir(d))) {
            if (de->d_name[0] == '.') continue;
            size_t len = strlen(de->d_name);
            if (len > 5 && !strcmp(de->d_name + len - 5, ".info")) n++;
        }
        closedir(d);
        if (n > 0) {
            snprintf(out, sz, fr ? "%d instantané(s) Btrfs prêts" : "%d Btrfs snapshot(s) ready", n);
            return;
        }
    }
    if (!strcmp(fstype, "btrfs"))
        snprintf(out, sz, fr ? "Btrfs actif (restauration prête)" : "Btrfs active (rollback ready)");
    else
        snprintf(out, sz, fr ? "Mode session (%s)" : "Session mode (%s)", fstype);
}

static void copier_presse_papiers(const char *texte) {
    if (!texte || !*texte) return;
    int pfd[2];
    if (pipe(pfd) != 0) return;
    pid_t pid = fork();
    if (pid == 0) {
        close(pfd[1]);
        dup2(pfd[0], STDIN_FILENO);
        close(pfd[0]);
        int devnull = open("/dev/null", O_WRONLY);
        if (devnull >= 0) {
            dup2(devnull, STDOUT_FILENO);
            dup2(devnull, STDERR_FILENO);
            close(devnull);
        }
        execlp("xclip", "xclip", "-selection", "clipboard", (char *)NULL);
        _exit(127);
    } else if (pid > 0) {
        close(pfd[0]);
        size_t len = strlen(texte), off = 0;
        while (off < len) {
            ssize_t w = write(pfd[1], texte + off, len - off);
            if (w <= 0) break;
            off += (size_t)w;
        }
        close(pfd[1]);
        int st = 0;
        waitpid(pid, &st, 0);
    } else {
        close(pfd[0]);
        close(pfd[1]);
    }
}

static void sur_copier(GtkWidget *btn, gpointer data) {
    int fr = GPOINTER_TO_INT(data);
    copier_presse_papiers(g_fiche_txt);
    gtk_button_set_label(GTK_BUTTON(btn), fr ? "Copié ✓" : "Copied ✓");
}

static void sur_lancer(GtkWidget *w, gpointer data) {
    (void)w;
    const char *prog = (const char *)data;
    if (prog && *prog) {
        const char *argv[] = {prog, NULL};
        g_spawn_async(NULL, (gchar **)argv, NULL,
                      G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL,
                      NULL, NULL, NULL, NULL);
    }
    gtk_main_quit();
}

static gboolean sur_touche(GtkWidget *w, GdkEventKey *ev, gpointer data) {
    (void)w;
    (void)data;
    if (ev->keyval == GDK_KEY_Escape || ev->keyval == GDK_KEY_q) {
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

static void centrer_fenetre(GtkWidget *win) {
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
    int y = geo.y + (geo.height - h) / 2 - 20;
    if (y < geo.y + 12) y = geo.y + 12;
    gtk_window_move(GTK_WINDOW(win), x, y);
    malloc_trim(0);
}

static gboolean sur_map(GtkWidget *win, GdkEvent *ev, gpointer data) {
    (void)ev;
    (void)data;
    centrer_fenetre(win);
    return FALSE;
}

static void ajouter_ligne(GtkGrid *grille, int row, const char *cle, const char *val) {
    GtkWidget *lk = gtk_label_new(cle);
    gtk_style_context_add_class(gtk_widget_get_style_context(lk), "spec-cle");
    gtk_label_set_xalign(GTK_LABEL(lk), 1.0);
    gtk_widget_set_halign(lk, GTK_ALIGN_END);
    gtk_widget_set_valign(lk, GTK_ALIGN_START);

    GtkWidget *lv = gtk_label_new(val);
    gtk_style_context_add_class(gtk_widget_get_style_context(lv), "spec-val");
    gtk_label_set_xalign(GTK_LABEL(lv), 0.0);
    gtk_widget_set_hexpand(lv, TRUE);
    gtk_label_set_ellipsize(GTK_LABEL(lv), PANGO_ELLIPSIZE_END);
    gtk_label_set_max_width_chars(GTK_LABEL(lv), 30);
    gtk_widget_set_tooltip_text(lv, val);

    gtk_grid_attach(grille, lk, 0, row, 1, 1);
    gtk_grid_attach(grille, lv, 1, row, 1, 1);
}

static void appliquer_css(const char *iface, int sombre) {
    int macos = !strcmp(iface, "macos");
    const char *radius = macos ? "16px" : "12px";
    const char *accent = macos ? (sombre ? "#0a84ff" : "#007aff")
                       : (!strcmp(iface, "expert") ? "#3584e4"
                       : (sombre ? "#4cc2ff" : "#0067c0"));
    const char *bg = sombre ? (macos ? "rgba(32, 33, 40, 0.95)" : "rgba(30, 31, 38, 0.96)")
                            : (macos ? "rgba(246, 247, 250, 0.96)" : "rgba(248, 250, 253, 0.97)");
    const char *card = sombre ? "rgba(255,255,255,0.05)" : "rgba(0,0,0,0.035)";
    const char *brd = sombre ? "rgba(255,255,255,0.14)" : "rgba(0,0,0,0.12)";
    const char *card_brd = sombre ? "rgba(255,255,255,0.08)" : "rgba(0,0,0,0.07)";
    const char *fg = sombre ? "#f3f4f8" : "#1a1b22";
    const char *muted = sombre ? "#a0a3b2" : "#626573";
    const char *btn_bg = sombre ? "rgba(255,255,255,0.09)" : "rgba(0,0,0,0.055)";
    const char *btn_hov = sombre ? "rgba(255,255,255,0.16)" : "rgba(0,0,0,0.10)";
    const char *dot_off = sombre ? "rgba(255,255,255,0.16)" : "rgba(0,0,0,0.14)";

    char css[4096];
    snprintf(css, sizeof css,
        "window.apropos { background-color: %s; color: %s; font-family: Inter, sans-serif; }\n"
        "window.apropos.compose { background-color: transparent; }\n"
        ".cadre { background-color: %s; border: 1px solid %s; border-radius: 0px; }\n"
        "window.apropos.compose .cadre { border-radius: %s; }\n"
        ".barre-haut { padding: 12px 14px 2px 14px; }\n"
        "button.feu-fermer { background: #ff5f57; border: 1px solid rgba(0,0,0,0.18); border-radius: 99px; min-width: 12px; min-height: 12px; padding: 0; box-shadow: none; background-image: none; }\n"
        "button.feu-fermer:hover { background: #ff3b30; }\n"
        ".feu-inactif { background: %s; border-radius: 99px; min-width: 12px; min-height: 12px; }\n"
        "button.fermer-plat { background: transparent; border: none; border-radius: 6px; padding: 4px; color: %s; box-shadow: none; background-image: none; }\n"
        "button.fermer-plat:hover { background: %s; color: %s; }\n"
        ".hero { padding: 4px 24px 14px 24px; }\n"
        ".titre-os { font-size: 22px; font-weight: 700; color: %s; }\n"
        ".sous-os { font-size: 12.5px; color: %s; }\n"
        ".specs { background: %s; border: 1px solid %s; border-radius: 10px; padding: 12px 16px; margin: 0 20px 14px 20px; }\n"
        ".spec-cle { font-size: 12px; font-weight: 600; color: %s; }\n"
        ".spec-val { font-size: 12px; font-weight: 400; color: %s; }\n"
        ".actions { padding: 2px 20px 16px 20px; }\n"
        "button.pill { background: %s; border: 1px solid %s; border-radius: 8px; padding: 6px 12px; font-size: 12px; font-weight: 500; color: %s; box-shadow: none; background-image: none; }\n"
        "button.pill:hover, button.pill:focus { background: %s; outline: none; }\n"
        "button.pill-accent { background: %s; border: 1px solid %s; border-radius: 8px; padding: 6px 12px; font-size: 12px; font-weight: 600; color: #ffffff; box-shadow: none; background-image: none; }\n"
        "button.pill-accent:hover, button.pill-accent:focus { opacity: 0.92; outline: none; }\n"
        ".pied-licence { font-size: 10.5px; color: %s; padding: 0 20px 14px 20px; }\n",
        sombre ? "#1e1f26" : "#f6f7fa", fg,
        bg, brd, radius,
        dot_off, muted, btn_hov, fg,
        fg, muted,
        card, card_brd,
        muted, fg,
        btn_bg, card_brd, fg, btn_hov,
        accent, accent,
        muted);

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
            puts("linxos-apropos : fenêtre « À propos de Lynx OS » native en C/GTK3 (zéro coin noir)");
            return 0;
        }
    }
    setenv("GDK_GL", "disable", 1);
    setenv("NO_AT_BRIDGE", "1", 1);
    g_set_prgname("linxos-apropos");
    gtk_init(&argc, &argv);
    setlocale(LC_NUMERIC, "C");

    const char *lang = getenv("LANG");
    int fr = (!lang || !strncmp(lang, "fr", 2));

    char iface[32], var[32];
    lire_conf("interface", iface, sizeof iface, "macos");
    lire_conf("variante-appliquee", var, sizeof var, "clair");
    int sombre = (!strcmp(iface, "expert") || !strcmp(var, "sombre"));
    int macos = !strcmp(iface, "macos");

    char ver[64], machine[160], cpu[192], ram[96], stockage[160], fstype[64], snaps[128], noyau[128], iface_lbl[96];
    lire_version_os(ver, sizeof ver);
    lire_machine(machine, sizeof machine, fr);
    lire_cpu(cpu, sizeof cpu, fr);
    lire_memoire(ram, sizeof ram, fr);
    lire_stockage(stockage, sizeof stockage, fstype, sizeof fstype, fr);
    lire_instantanes(snaps, sizeof snaps, fstype, fr);

    struct utsname un;
    if (uname(&un) == 0)
        snprintf(noyau, sizeof noyau, "Linux %s", un.release);
    else
        snprintf(noyau, sizeof noyau, "Linux Debian 13");

    const char *nom_if = !strcmp(iface, "macos") ? "macOS Tahoe"
                       : !strcmp(iface, "windows") ? "Windows 11"
                       : !strcmp(iface, "lite") ? "Lite (Enlightenment)"
                       : "Expert";
    if (!strcmp(iface, "macos") || !strcmp(iface, "windows"))
        snprintf(iface_lbl, sizeof iface_lbl, "%s (%s)", nom_if,
                 sombre ? (fr ? "sombre" : "dark") : (fr ? "clair" : "light"));
    else
        snprintf(iface_lbl, sizeof iface_lbl, "%s", nom_if);

    /* Fiche anonymisée prête à copier */
    snprintf(g_fiche_txt, sizeof g_fiche_txt,
             "Lynx OS %s (Debian 13 Trixie)\n"
             "Machine : %s\n"
             "CPU : %s\n"
             "RAM : %s\n"
             "Stockage : %s\n"
             "Instantanés : %s\n"
             "Noyau : %s\n"
             "Interface : %s\n",
             ver, machine, cpu, ram, stockage, snaps, noyau, iface_lbl);

    GdkScreen *scr = gdk_screen_get_default();
    int compose = scr && gdk_screen_is_composited(scr) && gdk_screen_get_rgba_visual(scr);
    appliquer_css(iface, sombre);

    GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(win), fr ? "À propos de Lynx OS" : "About Lynx OS");
    gtk_window_set_wmclass(GTK_WINDOW(win), "linxos-apropos", "linxos-apropos");
    gtk_window_set_decorated(GTK_WINDOW(win), FALSE);
    gtk_window_set_resizable(GTK_WINDOW(win), FALSE);
    gtk_window_set_type_hint(GTK_WINDOW(win), GDK_WINDOW_TYPE_HINT_DIALOG);
    gtk_widget_set_size_request(win, 412, -1);
    gtk_style_context_add_class(gtk_widget_get_style_context(win), "apropos");
    if (compose) {
        gtk_style_context_add_class(gtk_widget_get_style_context(win), "compose");
        gtk_widget_set_visual(win, gdk_screen_get_rgba_visual(scr));
        gtk_widget_set_app_paintable(win, TRUE);
        g_signal_connect(win, "draw", G_CALLBACK(draw_transparent), NULL);
    }

    GtkWidget *cadre = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(cadre), "cadre");
    gtk_container_add(GTK_CONTAINER(win), cadre);

    /* Barre supérieure : feux macOS à gauche OU croix discrète à droite */
    GtkWidget *barre = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 7);
    gtk_style_context_add_class(gtk_widget_get_style_context(barre), "barre-haut");
    if (macos) {
        GtkWidget *b_close = gtk_button_new();
        gtk_style_context_add_class(gtk_widget_get_style_context(b_close), "feu-fermer");
        gtk_widget_set_valign(b_close, GTK_ALIGN_CENTER);
        gtk_widget_set_tooltip_text(b_close, fr ? "Fermer (Échap)" : "Close (Esc)");
        g_signal_connect(b_close, "clicked", G_CALLBACK(gtk_main_quit), NULL);
        gtk_box_pack_start(GTK_BOX(barre), b_close, FALSE, FALSE, 0);
        for (int i = 0; i < 2; i++) {
            GtkWidget *dot = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
            gtk_style_context_add_class(gtk_widget_get_style_context(dot), "feu-inactif");
            gtk_widget_set_valign(dot, GTK_ALIGN_CENTER);
            gtk_box_pack_start(GTK_BOX(barre), dot, FALSE, FALSE, 0);
        }
    } else {
        GtkWidget *b_close = gtk_button_new_from_icon_name("window-close-symbolic", GTK_ICON_SIZE_MENU);
        gtk_style_context_add_class(gtk_widget_get_style_context(b_close), "fermer-plat");
        gtk_widget_set_tooltip_text(b_close, fr ? "Fermer (Échap)" : "Close (Esc)");
        g_signal_connect(b_close, "clicked", G_CALLBACK(gtk_main_quit), NULL);
        gtk_box_pack_end(GTK_BOX(barre), b_close, FALSE, FALSE, 0);
    }
    gtk_box_pack_start(GTK_BOX(cadre), barre, FALSE, FALSE, 0);

    /* Emblème + titre */
    GtkWidget *hero = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_halign(hero, GTK_ALIGN_CENTER);
    gtk_style_context_add_class(gtk_widget_get_style_context(hero), "hero");

    GdkPixbuf *logo_pb = gtk_icon_theme_load_icon(gtk_icon_theme_get_default(), "linxos-logo", 64, 0, NULL);
    if (!logo_pb) logo_pb = gdk_pixbuf_new_from_file_at_scale("/usr/share/icons/hicolor/48x48/apps/linxos-logo.png", 64, 64, TRUE, NULL);
    if (logo_pb) {
        GtkWidget *img = gtk_image_new_from_pixbuf(logo_pb);
        g_object_unref(logo_pb);
        gtk_widget_set_margin_bottom(img, 6);
        gtk_box_pack_start(GTK_BOX(hero), img, FALSE, FALSE, 0);
    }

    GtkWidget *l_os = gtk_label_new("Lynx OS");
    gtk_style_context_add_class(gtk_widget_get_style_context(l_os), "titre-os");
    gtk_box_pack_start(GTK_BOX(hero), l_os, FALSE, FALSE, 0);

    char sous[128];
    snprintf(sous, sizeof sous, fr ? "Version %s · Debian 13 « Trixie »" : "Version %s · Debian 13 \"Trixie\"", ver);
    GtkWidget *l_sous = gtk_label_new(sous);
    gtk_style_context_add_class(gtk_widget_get_style_context(l_sous), "sous-os");
    gtk_box_pack_start(GTK_BOX(hero), l_sous, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(cadre), hero, FALSE, FALSE, 0);

    /* Fiche matérielle 2 colonnes */
    GtkWidget *specs = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(specs), 7);
    gtk_grid_set_column_spacing(GTK_GRID(specs), 14);
    gtk_style_context_add_class(gtk_widget_get_style_context(specs), "specs");
    ajouter_ligne(GTK_GRID(specs), 0, fr ? "Ordinateur" : "Computer", machine);
    ajouter_ligne(GTK_GRID(specs), 1, fr ? "Processeur" : "Processor", cpu);
    ajouter_ligne(GTK_GRID(specs), 2, fr ? "Mémoire" : "Memory", ram);
    ajouter_ligne(GTK_GRID(specs), 3, fr ? "Stockage" : "Storage", stockage);
    ajouter_ligne(GTK_GRID(specs), 4, fr ? "Instantanés" : "Snapshots", snaps);
    ajouter_ligne(GTK_GRID(specs), 5, fr ? "Noyau" : "Kernel", noyau);
    ajouter_ligne(GTK_GRID(specs), 6, fr ? "Interface" : "Interface", iface_lbl);
    gtk_box_pack_start(GTK_BOX(cadre), specs, FALSE, FALSE, 0);

    /* Boutons d'action */
    GtkWidget *actions = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_set_homogeneous(GTK_BOX(actions), TRUE);
    gtk_style_context_add_class(gtk_widget_get_style_context(actions), "actions");

    GtkWidget *b_maj = gtk_button_new_with_label(fr ? "Mises à jour…" : "Updates…");
    gtk_style_context_add_class(gtk_widget_get_style_context(b_maj), "pill");
    g_signal_connect(b_maj, "clicked", G_CALLBACK(sur_lancer), (gpointer)"/usr/bin/linxos-maj");

    GtkWidget *b_diag = gtk_button_new_with_label(fr ? "Plus d'infos…" : "More Info…");
    gtk_style_context_add_class(gtk_widget_get_style_context(b_diag), "pill");
    g_signal_connect(b_diag, "clicked", G_CALLBACK(sur_lancer), (gpointer)"/usr/bin/linxos-assistant");

    GtkWidget *b_copy = gtk_button_new_with_label(fr ? "Copier la fiche" : "Copy Info");
    gtk_style_context_add_class(gtk_widget_get_style_context(b_copy), "pill-accent");
    g_signal_connect(b_copy, "clicked", G_CALLBACK(sur_copier), GINT_TO_POINTER(fr));

    gtk_box_pack_start(GTK_BOX(actions), b_maj, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(actions), b_diag, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(actions), b_copy, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(cadre), actions, FALSE, FALSE, 0);

    GtkWidget *pied = gtk_label_new(fr ? "Logiciel libre GPL-3.0 · Zéro télémétrie · 100 % hors ligne"
                                       : "Free Software GPL-3.0 · Zero telemetry · 100% offline");
    gtk_style_context_add_class(gtk_widget_get_style_context(pied), "pied-licence");
    gtk_box_pack_start(GTK_BOX(cadre), pied, FALSE, FALSE, 0);

    g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    g_signal_connect(win, "key-press-event", G_CALLBACK(sur_touche), NULL);
    g_signal_connect(win, "map-event", G_CALLBACK(sur_map), NULL);

    gtk_widget_show_all(win);
    centrer_fenetre(win);
    gtk_window_present(GTK_WINDOW(win));
    gtk_main();
    return 0;
}
