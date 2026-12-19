/* Lynx OS : gestionnaire des tâches (interfaces Windows 11 et Expert) et
 * Moniteur d'activité (interface macOS), en un seul petit programme C + GTK 3.
 * Ultra léger : il lit /proc directement, ne lance aucun service et ne tourne
 * que lorsqu'il est ouvert.
 *
 *   linxos-taches                 style de l'interface choisie (~/.config/linxos/interface)
 *   linxos-taches --windows       gestionnaire des tâches façon Windows 11
 *   linxos-taches --macos         Moniteur d'activité façon macOS
 *   linxos-taches --performances  (Windows) ouvre l'onglet Performances
 *   linxos-taches --forcer        (macOS) « Forcer à quitter les applications »
 */
#include <gtk/gtk.h>
#include <gdk/gdkx.h>
#include <gio/gdesktopappinfo.h>
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <pwd.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define HIST 60
#define PF_KTHREAD 0x00200000

/* ------------------------------------------------------------------ données */
typedef struct {
    int pid, ppid, uid, threads, gen, fenetre;
    char comm[64], etat;
    unsigned long long ticks, ticks_prec, io, io_prec;
    double cpu;                  /* % de toute la machine */
    long long mem, lu, ecrit;    /* octets ; lu/ecrit = -1 si illisible */
    double disque;               /* octets/s */
    char classe[64];             /* WM_CLASS de sa fenêtre */
} Proc;

static GHashTable *procs;               /* pid → Proc* */
static GHashTable *applis;              /* nom en minuscules → GAppInfo* */
static int generation, nb_threads;
static long page_taille;
static double hz, intervalle = 2.0;
static unsigned long long cpu_tot_p, cpu_idle_p, cpu_user_p, cpu_sys_p;
static double cpu_pct, cpu_user, cpu_sys;
static long long mem_total, mem_dispo, mem_cache, swap_total, swap_libre;
static unsigned long long dk_lu_p, dk_ec_p, net_r_p, net_e_p, dk_lu, dk_ec, net_r, net_e;
static double dk_lu_s, dk_ec_s, net_r_s, net_e_s;
static double h_cpu[HIST], h_mem[HIST], h_disque[HIST], h_net[HIST];
static gint64 t_prec;
static char cpu_modele[128] = "Processeur";
static int ncpu = 1;

static void pousser(double *h, double v) { memmove(h, h + 1, (HIST - 1) * sizeof(double)); h[HIST - 1] = v; }

static int lire_fichier(const char *chemin, char *buf, size_t n) {
    FILE *f = fopen(chemin, "r");
    if (!f) return 0;
    size_t l = fread(buf, 1, n - 1, f);
    fclose(f);
    buf[l] = 0;
    return (int)l;
}

static void lire_cpu(void) {
    char buf[512];
    unsigned long long u = 0, n = 0, s = 0, i = 0, w = 0, q = 0, sq = 0, st = 0;
    if (!lire_fichier("/proc/stat", buf, sizeof buf)) return;
    sscanf(buf, "cpu %llu %llu %llu %llu %llu %llu %llu %llu", &u, &n, &s, &i, &w, &q, &sq, &st);
    unsigned long long tot = u + n + s + i + w + q + sq + st, idle = i + w;
    if (cpu_tot_p && tot > cpu_tot_p) {
        double d = (double)(tot - cpu_tot_p);
        cpu_pct = 100.0 * (1.0 - (idle - cpu_idle_p) / d);
        cpu_user = 100.0 * ((u + n) - cpu_user_p) / d;
        cpu_sys = 100.0 * ((s + q + sq) - cpu_sys_p) / d;
    }
    cpu_tot_p = tot; cpu_idle_p = idle; cpu_user_p = u + n; cpu_sys_p = s + q + sq;
}

static void lire_memoire(void) {
    char buf[4096], *l;
    long long v;
    if (!lire_fichier("/proc/meminfo", buf, sizeof buf)) return;
    for (l = strtok(buf, "\n"); l; l = strtok(NULL, "\n")) {
        char k[64];
        if (sscanf(l, "%63[^:]: %lld", k, &v) != 2) continue;
        v *= 1024;
        if (!strcmp(k, "MemTotal")) mem_total = v;
        else if (!strcmp(k, "MemAvailable")) mem_dispo = v;
        else if (!strcmp(k, "Cached")) mem_cache = v;
        else if (!strcmp(k, "SwapTotal")) swap_total = v;
        else if (!strcmp(k, "SwapFree")) swap_libre = v;
    }
}

/* Disques réels (sda, nvme0n1, vda, mmcblk0) et interfaces réseau (sauf lo) */
static void lire_disques_reseau(double dt) {
    char ligne[512], nom[64];
    unsigned long long lu = 0, ec = 0, r = 0, e = 0, a, b;
    unsigned int maj, min;
    FILE *f = fopen("/proc/diskstats", "r");
    if (f) {
        while (fgets(ligne, sizeof ligne, f)) {
            unsigned long long x[10];
            if (sscanf(ligne, "%u %u %63s %llu %llu %llu %llu %llu %llu %llu", &maj, &min, nom,
                       &x[0], &x[1], &x[2], &x[3], &x[4], &x[5], &x[6]) < 10) continue;
            int ok = (!strncmp(nom, "sd", 2) || !strncmp(nom, "vd", 2) || !strncmp(nom, "hd", 2))
                         ? !isdigit((unsigned char)nom[strlen(nom) - 1])
                         : (!strncmp(nom, "nvme", 4) || !strncmp(nom, "mmcblk", 6)) && !strchr(nom, 'p');
            if (!ok) continue;
            lu += x[2] * 512; ec += x[6] * 512;
        }
        fclose(f);
    }
    f = fopen("/proc/net/dev", "r");
    if (f) {
        while (fgets(ligne, sizeof ligne, f)) {
            char *c = strchr(ligne, ':');
            if (!c) continue;
            *c = 0;
            char *n = ligne; while (*n == ' ') n++;
            if (!strcmp(n, "lo")) continue;
            if (sscanf(c + 1, "%llu %*u %*u %*u %*u %*u %*u %*u %llu", &a, &b) == 2) { r += a; e += b; }
        }
        fclose(f);
    }
    if (dt > 0 && dk_lu_p) {
        dk_lu_s = (lu - dk_lu_p) / dt; dk_ec_s = (ec - dk_ec_p) / dt;
        net_r_s = (r - net_r_p) / dt; net_e_s = (e - net_e_p) / dt;
    }
    dk_lu_p = dk_lu = lu; dk_ec_p = dk_ec = ec; net_r_p = net_r = r; net_e_p = net_e = e;
}

/* Fenêtres ouvertes (_NET_CLIENT_LIST) : leurs processus sont des « applications » */
static void lire_fenetres(void) {
    GdkDisplay *gd = gdk_display_get_default();
    if (!GDK_IS_X11_DISPLAY(gd)) return;
    Display *d = GDK_DISPLAY_XDISPLAY(gd);
    Atom liste = XInternAtom(d, "_NET_CLIENT_LIST", True), apid = XInternAtom(d, "_NET_WM_PID", True);
    Atom type = XInternAtom(d, "_NET_WM_WINDOW_TYPE", True), normal = XInternAtom(d, "_NET_WM_WINDOW_TYPE_NORMAL", True);
    Atom dialogue = XInternAtom(d, "_NET_WM_WINDOW_TYPE_DIALOG", True);
    if (liste == None || apid == None) return;
    Atom t; int fmt; unsigned long n, reste; unsigned char *data = NULL;
    gdk_x11_display_error_trap_push(gd);
    if (XGetWindowProperty(d, DefaultRootWindow(d), liste, 0, 4096, False, XA_WINDOW, &t, &fmt, &n, &reste, &data) == Success && data) {
        Window *w = (Window *)data;
        for (unsigned long i = 0; i < n; i++) {
            unsigned char *p = NULL, *ty = NULL; unsigned long n2, n3;
            int garder = 1;
            if (type != None && XGetWindowProperty(d, w[i], type, 0, 8, False, XA_ATOM, &t, &fmt, &n3, &reste, &ty) == Success && ty) {
                Atom *a = (Atom *)ty;
                garder = n3 == 0 || a[0] == normal || a[0] == dialogue;
                XFree(ty);
            }
            if (!garder) continue;
            if (XGetWindowProperty(d, w[i], apid, 0, 1, False, XA_CARDINAL, &t, &fmt, &n2, &reste, &p) == Success && p) {
                if (n2) {
                    int pid = (int)*(unsigned long *)p;
                    Proc *pr = g_hash_table_lookup(procs, GINT_TO_POINTER(pid));
                    if (pr) {
                        XClassHint ch;
                        pr->fenetre = 1;
                        if (XGetClassHint(d, w[i], &ch)) {
                            g_strlcpy(pr->classe, ch.res_class ? ch.res_class : "", sizeof pr->classe);
                            if (ch.res_name) XFree(ch.res_name);
                            if (ch.res_class) XFree(ch.res_class);
                        }
                    }
                }
                XFree(p);
            }
        }
        XFree(data);
    }
    gdk_x11_display_error_trap_pop_ignored(gd);
}

static void echantillonner(void) {
    gint64 t = g_get_monotonic_time();
    double dt = t_prec ? (t - t_prec) / 1e6 : 0;
    unsigned long long tot_avant = cpu_tot_p;
    lire_cpu();
    double dtot = tot_avant ? (double)(cpu_tot_p - tot_avant) : 0;
    lire_memoire();
    lire_disques_reseau(dt);
    generation++;
    nb_threads = 0;
    DIR *dir = opendir("/proc");
    struct dirent *e;
    char chemin[64], buf[4096];
    while (dir && (e = readdir(dir))) {
        if (!isdigit((unsigned char)e->d_name[0])) continue;
        int pid = atoi(e->d_name);
        snprintf(chemin, sizeof chemin, "/proc/%d/stat", pid);
        if (!lire_fichier(chemin, buf, sizeof buf)) continue;
        char *g = strchr(buf, '('), *dr = strrchr(buf, ')');
        if (!g || !dr) continue;
        char etat; int ppid, threads = 1; unsigned int flags; unsigned long long ut, st;
        if (sscanf(dr + 2, "%c %d %*d %*d %*d %*d %u %*u %*u %*u %*u %llu %llu %*d %*d %*d %*d %d",
                   &etat, &ppid, &flags, &ut, &st, &threads) < 6) continue;
        if (flags & PF_KTHREAD) continue;
        Proc *p = g_hash_table_lookup(procs, GINT_TO_POINTER(pid));
        if (!p) {
            p = g_new0(Proc, 1);
            p->pid = pid;
            struct stat sb;
            if (!stat(chemin, &sb)) p->uid = sb.st_uid;
            g_hash_table_insert(procs, GINT_TO_POINTER(pid), p);
        }
        size_t l = MIN((size_t)(dr - g - 1), sizeof p->comm - 1);
        memcpy(p->comm, g + 1, l); p->comm[l] = 0;
        p->etat = etat; p->ppid = ppid; p->threads = threads; p->gen = generation; p->fenetre = 0;
        nb_threads += threads;
        p->ticks_prec = p->ticks ? p->ticks : ut + st;
        p->ticks = ut + st;
        p->cpu = dtot > 0 ? 100.0 * (p->ticks - p->ticks_prec) / dtot : 0;
        /* Mémoire privée (comme la « plage de travail privée » de Windows) : RssAnon + RssShmem */
        snprintf(chemin, sizeof chemin, "/proc/%d/status", pid);
        p->mem = 0;
        if (lire_fichier(chemin, buf, sizeof buf)) {
            char *m = strstr(buf, "RssAnon:"), *sh = strstr(buf, "RssShmem:");
            if (m) p->mem = atoll(m + 8) * 1024;
            if (sh) p->mem += atoll(sh + 9) * 1024;
        }
        snprintf(chemin, sizeof chemin, "/proc/%d/io", pid);
        p->lu = p->ecrit = -1;
        if (lire_fichier(chemin, buf, sizeof buf)) {
            char *a = strstr(buf, "read_bytes:"), *b = strstr(buf, "\nwrite_bytes:");
            if (a && b) { p->lu = atoll(a + 11); p->ecrit = atoll(b + 13); }
        }
        if (p->lu >= 0) {
            unsigned long long io = p->lu + p->ecrit;
            p->io_prec = p->io ? p->io : io;
            p->io = io;
            p->disque = dt > 0 ? (io - p->io_prec) / dt : 0;
        }
    }
    if (dir) closedir(dir);
    GHashTableIter it; gpointer k, v;
    g_hash_table_iter_init(&it, procs);
    while (g_hash_table_iter_next(&it, &k, &v))
        if (((Proc *)v)->gen != generation) g_hash_table_iter_remove(&it);
    lire_fenetres();
    pousser(h_cpu, cpu_pct);
    pousser(h_mem, mem_total ? 100.0 * (mem_total - mem_dispo) / mem_total : 0);
    pousser(h_disque, dk_lu_s + dk_ec_s);
    pousser(h_net, net_r_s + net_e_s);
    t_prec = t;
}

/* Nom et icône lisibles : ceux de l'application installée correspondante */
static void charger_applis(void) {
    applis = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_object_unref);
    GList *l = g_app_info_get_all();
    for (GList *i = l; i; i = i->next) {
        GAppInfo *a = i->data;
        const char *ex = g_app_info_get_executable(a);
        if (ex) {
            char *b = g_path_get_basename(ex), *m = g_ascii_strdown(b, -1);
            if (!g_hash_table_contains(applis, m)) g_hash_table_insert(applis, m, g_object_ref(a)); else g_free(m);
            g_free(b);
        }
        if (G_IS_DESKTOP_APP_INFO(a)) {
            const char *wm = g_desktop_app_info_get_startup_wm_class(G_DESKTOP_APP_INFO(a));
            if (wm) {
                char *m = g_ascii_strdown(wm, -1);
                g_hash_table_replace(applis, m, g_object_ref(a));
            }
        }
    }
    g_list_free_full(l, g_object_unref);
}

static GAppInfo *appli_de(Proc *p) {
    char *m;
    GAppInfo *a = NULL;
    if (p->classe[0]) { m = g_ascii_strdown(p->classe, -1); a = g_hash_table_lookup(applis, m); g_free(m); }
    if (!a) { m = g_ascii_strdown(p->comm, -1); a = g_hash_table_lookup(applis, m); g_free(m); }
    return a;
}

static const char *nom_de(Proc *p) {
    GAppInfo *a = appli_de(p);
    return a ? g_app_info_get_name(a) : p->comm;
}

static GIcon *icone_de(Proc *p) {
    GAppInfo *a = appli_de(p);
    return a ? g_app_info_get_icon(a) : NULL;
}

static const char *utilisateur(int uid) {
    static GHashTable *cache;
    if (!cache) cache = g_hash_table_new_full(NULL, NULL, NULL, g_free);
    char *n = g_hash_table_lookup(cache, GINT_TO_POINTER(uid + 1));
    if (!n) {
        struct passwd *pw = getpwuid(uid);
        n = pw ? g_strdup(pw->pw_name) : g_strdup_printf("%d", uid);
        g_hash_table_insert(cache, GINT_TO_POINTER(uid + 1), n);
    }
    return n;
}

/* Formats à la française : 12,3 Mo ; 0,1 Mo/s */
static void virgule(char *s) { for (; *s; s++) if (*s == '.') *s = ','; }
static void fmt_octets(long long o, char *buf, size_t n) {
    if (o < 0) { g_strlcpy(buf, "—", n); return; }
    double v = o;
    if (v >= 1e9) snprintf(buf, n, "%.1f Go", v / 1073741824.0);
    else if (v >= 1048576) snprintf(buf, n, "%.1f Mo", v / 1048576.0);
    else snprintf(buf, n, "%.0f Ko", v / 1024.0);
    virgule(buf);
}
static void fmt_debit(double o, char *buf, size_t n) {
    if (o >= 1048576) snprintf(buf, n, "%.1f Mo/s", o / 1048576.0);
    else snprintf(buf, n, "%.0f Ko/s", o / 1024.0);
    virgule(buf);
}
static void fmt_pct(double v, char *buf, size_t n) { snprintf(buf, n, "%.1f %%", v); virgule(buf); }

static void terminer(int pid, int forcer) {
    if (pid <= 1) return;
    if (kill(pid, forcer ? SIGKILL : SIGTERM) && errno == EPERM) {
        GtkWidget *d = gtk_message_dialog_new(NULL, GTK_DIALOG_MODAL, GTK_MESSAGE_WARNING, GTK_BUTTONS_OK,
                                              "Accès refusé");
        gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d),
            "Ce processus appartient au système ou à un autre compte : il ne peut pas être arrêté d'ici.");
        gtk_dialog_run(GTK_DIALOG(d));
        gtk_widget_destroy(d);
    }
}

/* ------------------------------------------------------------------ graphique */
typedef struct { double *h; double max; double r, g, b; int auto_max; } Graph;

static gboolean dessiner_graph(GtkWidget *w, cairo_t *cr, Graph *g) {
    int W = gtk_widget_get_allocated_width(w), H = gtk_widget_get_allocated_height(w);
    double max = g->max;
    if (g->auto_max) { max = 1024 * 1024; for (int i = 0; i < HIST; i++) if (g->h[i] > max) max = g->h[i]; max *= 1.2; }
    cairo_set_source_rgba(cr, g->r, g->g, g->b, 0.05);
    cairo_rectangle(cr, 0.5, 0.5, W - 1, H - 1);
    cairo_fill_preserve(cr);
    cairo_set_source_rgba(cr, g->r, g->g, g->b, 0.55);
    cairo_set_line_width(cr, 1);
    cairo_stroke(cr);
    cairo_set_source_rgba(cr, g->r, g->g, g->b, 0.12);
    for (int i = 1; i < 10; i++) { cairo_move_to(cr, W * i / 10.0, 0); cairo_line_to(cr, W * i / 10.0, H); }
    for (int i = 1; i < 5; i++) { cairo_move_to(cr, 0, H * i / 5.0); cairo_line_to(cr, W, H * i / 5.0); }
    cairo_stroke(cr);
    cairo_move_to(cr, 0, H);
    for (int i = 0; i < HIST; i++) {
        double v = g->h[i] / max; if (v > 1) v = 1;
        cairo_line_to(cr, W * i / (double)(HIST - 1), H - v * (H - 2));
    }
    cairo_line_to(cr, W, H);
    cairo_close_path(cr);
    cairo_set_source_rgba(cr, g->r, g->g, g->b, 0.18);
    cairo_fill_preserve(cr);
    cairo_set_source_rgba(cr, g->r, g->g, g->b, 0.9);
    cairo_set_line_width(cr, 1.5);
    cairo_stroke(cr);
    return TRUE;
}

static GtkWidget *nouveau_graph(Graph *g, int l, int h) {
    GtkWidget *d = gtk_drawing_area_new();
    gtk_widget_set_size_request(d, l, h);
    g_signal_connect(d, "draw", G_CALLBACK(dessiner_graph), g);
    return d;
}

static Graph g_cpu = {h_cpu, 100, 0.07, 0.42, 0.74, 0}, g_mem = {h_mem, 100, 0.55, 0.25, 0.70, 0},
             g_dk = {h_disque, 1, 0.30, 0.60, 0.15, 1}, g_net = {h_net, 1, 0.85, 0.45, 0.10, 1};

/* ------------------------------------------------------------------ outils d'interface */
static GtkWidget *fenetre, *recherche;
static int pid_choisi = -1;

static GtkWidget *label(const char *t, const char *classe, float x) {
    GtkWidget *l = gtk_label_new(t);
    gtk_label_set_xalign(GTK_LABEL(l), x);
    if (classe) gtk_style_context_add_class(gtk_widget_get_style_context(l), classe);
    return l;
}

static gboolean correspond(Proc *p) {
    const char *q = recherche ? gtk_entry_get_text(GTK_ENTRY(recherche)) : "";
    if (!q || !*q) return TRUE;
    char *a = g_utf8_casefold(nom_de(p), -1), *b = g_utf8_casefold(q, -1), *c = g_utf8_casefold(p->comm, -1);
    gboolean ok = strstr(a, b) || strstr(c, b) || (isdigit((unsigned char)*q) && atoi(q) == p->pid);
    g_free(a); g_free(b); g_free(c);
    return ok;
}

static void garder_defilement(GtkTreeView *tv, double *v, int lire) {
    GtkAdjustment *a = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(tv));
    if (lire) *v = gtk_adjustment_get_value(a); else gtk_adjustment_set_value(a, *v);
}

static void choisir_pid(GtkTreeView *tv, int col) {
    GtkTreeModel *m = gtk_tree_view_get_model(tv);
    GtkTreeIter it;
    int ok = gtk_tree_model_get_iter_first(m, &it);
    GtkTreeIter pile[8]; int niv = 0;
    while (ok) {
        int pid; gtk_tree_model_get(m, &it, col, &pid, -1);
        if (pid == pid_choisi) {
            GtkTreePath *pa = gtk_tree_model_get_path(m, &it);
            gtk_tree_selection_select_path(gtk_tree_view_get_selection(tv), pa);
            gtk_tree_path_free(pa);
            return;
        }
        GtkTreeIter enf;
        if (niv < 7 && gtk_tree_model_iter_children(m, &enf, &it)) { pile[niv++] = it; it = enf; continue; }
        ok = gtk_tree_model_iter_next(m, &it);
        while (!ok && niv > 0) { it = pile[--niv]; ok = gtk_tree_model_iter_next(m, &it); }
    }
}

static void selection_changee(GtkTreeSelection *s, gpointer col) {
    GtkTreeModel *m; GtkTreeIter it;
    if (gtk_tree_selection_get_selected(s, &m, &it)) gtk_tree_model_get(m, &it, GPOINTER_TO_INT(col), &pid_choisi, -1);
}

static GtkTreeViewColumn *colonne(GtkTreeView *tv, const char *titre, int col_txt, int col_tri, int col_fond, float x, int largeur) {
    GtkCellRenderer *r = gtk_cell_renderer_text_new();
    g_object_set(r, "xalign", x, "ellipsize", x < 0.5 ? PANGO_ELLIPSIZE_END : PANGO_ELLIPSIZE_NONE, NULL);
    GtkTreeViewColumn *c = gtk_tree_view_column_new_with_attributes(titre, r, "text", col_txt, NULL);
    if (col_fond >= 0) gtk_tree_view_column_add_attribute(c, r, "cell-background", col_fond);
    gtk_tree_view_column_set_sort_column_id(c, col_tri);
    gtk_tree_view_column_set_resizable(c, TRUE);
    gtk_tree_view_column_set_alignment(c, x);
    if (largeur > 0) { gtk_tree_view_column_set_sizing(c, GTK_TREE_VIEW_COLUMN_FIXED); gtk_tree_view_column_set_fixed_width(c, largeur); }
    else gtk_tree_view_column_set_expand(c, TRUE);
    gtk_tree_view_append_column(tv, c);
    return c;
}

/* Couleur « chaleur » des cases, comme le gestionnaire des tâches de Windows */
static const char *chaleur(double f) {
    static const char *c[] = {"#fff9e6", "#fff4c4", "#ffe99a", "#ffd86b", "#ffc83d", "#ffb02e"};
    int i = f <= 0.002 ? 0 : 1 + (int)(MIN(f, 0.999) * 5);
    return c[MIN(i, 5)];
}

/* ================================================================== WINDOWS 11 */
enum { W_ICONE, W_NOM, W_STATUT, W_CPU, W_CPU_T, W_MEM, W_MEM_T, W_DK, W_DK_T, W_PID, W_POIDS,
       W_F_CPU, W_F_MEM, W_F_DK, W_N };
static GtkTreeStore *w_store;
static GtkTreeView *w_tv;
static GtkWidget *w_pile, *w_titre, *w_action, *w_action2, *w_h_cpu, *w_h_mem, *w_h_dk;
static GHashTable *deplies;
static int remplissage;

/* Détails, démarrage, services */
enum { D_NOM, D_PID, D_STATUT, D_USER, D_CPU, D_CPU_T, D_MEM, D_MEM_T, D_CMD, D_N };
static GtkListStore *d_store; static GtkTreeView *d_tv;
enum { S_NOM, S_DESC, S_STATUT, S_CHEMIN, S_N };
static GtkListStore *dem_store, *srv_store; static GtkTreeView *dem_tv, *srv_tv;
static GtkWidget *perf_titre, *perf_sous, *perf_grille, *perf_graph, *perf_liste;
static GtkWidget *perf_mini[4], *perf_val[4];
static int perf_choix;

static int tri_groupes(GtkTreeModel *m, GtkTreeIter *a, GtkTreeIter *b, gpointer col) {
    int pa, pb; gtk_tree_model_get(m, a, W_PID, &pa, -1); gtk_tree_model_get(m, b, W_PID, &pb, -1);
    if (pa < 0 && pb < 0) return pb - pa;          /* Applications puis arrière-plan */
    int c = GPOINTER_TO_INT(col);
    if (c == W_NOM) {
        char *x, *y; gtk_tree_model_get(m, a, W_NOM, &x, -1); gtk_tree_model_get(m, b, W_NOM, &y, -1);
        int r = g_utf8_collate(x ? x : "", y ? y : ""); g_free(x); g_free(y); return r;
    }
    if (c == W_MEM) { gint64 x, y; gtk_tree_model_get(m, a, c, &x, -1); gtk_tree_model_get(m, b, c, &y, -1); return (x > y) - (x < y); }
    double x, y; gtk_tree_model_get(m, a, c, &x, -1); gtk_tree_model_get(m, b, c, &y, -1);
    return (x > y) - (x < y);
}

static void ligne_proc(GtkTreeIter *it, GtkTreeIter *parent, Proc *p, double cpu, long long mem, double dk, const char *nom, GIcon *ic) {
    char a[32], b[32], c[32];
    fmt_pct(cpu, a, sizeof a); fmt_octets(mem, b, sizeof b); fmt_debit(dk, c, sizeof c);
    gtk_tree_store_insert_with_values(w_store, it, parent, -1,
        W_ICONE, ic, W_NOM, nom, W_STATUT, p && p->etat == 'T' ? "Suspendu" : "",
        W_CPU, cpu, W_CPU_T, a, W_MEM, (gint64)mem, W_MEM_T, b, W_DK, dk, W_DK_T, c,
        W_PID, p ? p->pid : 0, W_POIDS, PANGO_WEIGHT_NORMAL,
        W_F_CPU, chaleur(cpu / 50.0), W_F_MEM, chaleur(mem_total ? (double)mem / (mem_total * 0.15) : 0),
        W_F_DK, chaleur(dk / (20.0 * 1048576)), -1);
}

static void somme_desc(Proc *racine, GHashTable *enfants, double *cpu, long long *mem, double *dk, GPtrArray *liste) {
    GPtrArray *e = g_hash_table_lookup(enfants, GINT_TO_POINTER(racine->pid));
    if (!e) return;
    for (guint i = 0; i < e->len; i++) {
        Proc *c = e->pdata[i];
        *cpu += c->cpu; *mem += c->mem; *dk += c->disque;
        g_ptr_array_add(liste, c);
        somme_desc(c, enfants, cpu, mem, dk, liste);
    }
}

static void remplir_processus(void) {
    double defil; garder_defilement(w_tv, &defil, 1);
    remplissage = 1;
    gtk_tree_store_clear(w_store);
    GHashTable *enfants = g_hash_table_new_full(NULL, NULL, NULL, (GDestroyNotify)g_ptr_array_unref);
    GHashTable *pris = g_hash_table_new(NULL, NULL);
    GHashTableIter it; gpointer k, v;
    g_hash_table_iter_init(&it, procs);
    while (g_hash_table_iter_next(&it, &k, &v)) {
        Proc *p = v;
        GPtrArray *a = g_hash_table_lookup(enfants, GINT_TO_POINTER(p->ppid));
        if (!a) { a = g_ptr_array_new(); g_hash_table_insert(enfants, GINT_TO_POINTER(p->ppid), a); }
        g_ptr_array_add(a, p);
    }
    GtkTreeIter g_app, g_fond, l;
    gtk_tree_store_insert_with_values(w_store, &g_app, NULL, -1, W_PID, -1, W_POIDS, PANGO_WEIGHT_BOLD, W_CPU, 0.0, W_MEM, (gint64)0, W_DK, 0.0, -1);
    gtk_tree_store_insert_with_values(w_store, &g_fond, NULL, -1, W_PID, -2, W_POIDS, PANGO_WEIGHT_BOLD, W_CPU, 0.0, W_MEM, (gint64)0, W_DK, 0.0, -1);
    int n_app = 0, n_fond = 0;
    /* Applications : processus avec une fenêtre, et leurs processus enfants regroupés */
    g_hash_table_iter_init(&it, procs);
    while (g_hash_table_iter_next(&it, &k, &v)) {
        Proc *p = v;
        if (!p->fenetre || g_hash_table_contains(pris, k)) continue;
        double cpu = p->cpu, dk = p->disque; long long mem = p->mem;
        GPtrArray *desc = g_ptr_array_new();
        somme_desc(p, enfants, &cpu, &mem, &dk, desc);
        g_hash_table_add(pris, k);
        for (guint i = 0; i < desc->len; i++) g_hash_table_add(pris, GINT_TO_POINTER(((Proc *)desc->pdata[i])->pid));
        if (!correspond(p)) { g_ptr_array_unref(desc); continue; }
        char *nom = desc->len ? g_strdup_printf("%s (%u)", nom_de(p), desc->len + 1) : g_strdup(nom_de(p));
        ligne_proc(&l, &g_app, p, cpu, mem, dk, nom, icone_de(p));
        g_free(nom);
        if (desc->len) {
            GtkTreeIter e;
            ligne_proc(&e, &l, p, p->cpu, p->mem, p->disque, nom_de(p), icone_de(p));
            for (guint i = 0; i < desc->len; i++) {
                Proc *c = desc->pdata[i];
                ligne_proc(&e, &l, c, c->cpu, c->mem, c->disque, nom_de(c), icone_de(c));
            }
        }
        g_ptr_array_unref(desc);
        n_app++;
    }
    g_hash_table_iter_init(&it, procs);
    while (g_hash_table_iter_next(&it, &k, &v)) {
        Proc *p = v;
        if (g_hash_table_contains(pris, k) || !correspond(p)) continue;
        ligne_proc(&l, &g_fond, p, p->cpu, p->mem, p->disque, nom_de(p), icone_de(p));
        n_fond++;
    }
    char t[64];
    snprintf(t, sizeof t, "Applications (%d)", n_app);
    gtk_tree_store_set(w_store, &g_app, W_NOM, t, -1);
    snprintf(t, sizeof t, "Processus en arrière-plan (%d)", n_fond);
    gtk_tree_store_set(w_store, &g_fond, W_NOM, t, -1);
    GtkTreePath *pa = gtk_tree_model_get_path(GTK_TREE_MODEL(w_store), &g_app);
    gtk_tree_view_expand_row(w_tv, pa, FALSE); gtk_tree_path_free(pa);
    pa = gtk_tree_model_get_path(GTK_TREE_MODEL(w_store), &g_fond);
    gtk_tree_view_expand_row(w_tv, pa, FALSE); gtk_tree_path_free(pa);
    /* Applications dépliées par l'utilisateur */
    GtkTreeIter a;
    if (gtk_tree_model_iter_children(GTK_TREE_MODEL(w_store), &a, &g_app)) do {
        int pid; gtk_tree_model_get(GTK_TREE_MODEL(w_store), &a, W_PID, &pid, -1);
        if (g_hash_table_contains(deplies, GINT_TO_POINTER(pid))) {
            pa = gtk_tree_model_get_path(GTK_TREE_MODEL(w_store), &a);
            gtk_tree_view_expand_row(w_tv, pa, FALSE); gtk_tree_path_free(pa);
        }
    } while (gtk_tree_model_iter_next(GTK_TREE_MODEL(w_store), &a));
    choisir_pid(w_tv, W_PID);
    garder_defilement(w_tv, &defil, 0);
    remplissage = 0;
    g_hash_table_unref(enfants); g_hash_table_unref(pris);
    /* Totaux dans les en-têtes, comme Windows */
    char x[48];
    snprintf(x, sizeof x, "<b>%.0f %%</b>\nProcesseur", cpu_pct); gtk_label_set_markup(GTK_LABEL(w_h_cpu), x);
    snprintf(x, sizeof x, "<b>%.0f %%</b>\nMémoire", mem_total ? 100.0 * (mem_total - mem_dispo) / mem_total : 0);
    gtk_label_set_markup(GTK_LABEL(w_h_mem), x);
    char d[32]; fmt_debit(dk_lu_s + dk_ec_s, d, sizeof d);
    snprintf(x, sizeof x, "<b>%s</b>\nDisque", d); gtk_label_set_markup(GTK_LABEL(w_h_dk), x);
}

static void deplie(GtkTreeView *tv, GtkTreeIter *it, GtkTreePath *p, gpointer ouvert) {
    if (remplissage) return;
    int pid; gtk_tree_model_get(gtk_tree_view_get_model(tv), it, W_PID, &pid, -1);
    if (pid <= 0) return;
    if (GPOINTER_TO_INT(ouvert)) g_hash_table_add(deplies, GINT_TO_POINTER(pid));
    else g_hash_table_remove(deplies, GINT_TO_POINTER(pid));
}

static void remplir_details(void) {
    double defil; garder_defilement(d_tv, &defil, 1);
    gtk_list_store_clear(d_store);
    GHashTableIter it; gpointer k, v;
    g_hash_table_iter_init(&it, procs);
    while (g_hash_table_iter_next(&it, &k, &v)) {
        Proc *p = v;
        if (!correspond(p)) continue;
        char a[32], b[32], chemin[64], cmd[256] = "";
        fmt_pct(p->cpu, a, sizeof a); fmt_octets(p->mem, b, sizeof b);
        snprintf(chemin, sizeof chemin, "/proc/%d/cmdline", p->pid);
        int n = lire_fichier(chemin, cmd, sizeof cmd);
        for (int i = 0; i < n - 1; i++) if (!cmd[i]) cmd[i] = ' ';
        const char *etat = p->etat == 'T' ? "Suspendu" : p->etat == 'Z' ? "Zombie" : "En cours d'exécution";
        gtk_list_store_insert_with_values(d_store, NULL, -1, D_NOM, p->comm, D_PID, p->pid, D_STATUT, etat,
            D_USER, utilisateur(p->uid), D_CPU, p->cpu, D_CPU_T, a, D_MEM, (gint64)p->mem, D_MEM_T, b, D_CMD, cmd, -1);
    }
    choisir_pid(d_tv, D_PID);
    garder_defilement(d_tv, &defil, 0);
}

/* Applications de démarrage : /etc/xdg/autostart et ~/.config/autostart */
static void remplir_demarrage(void) {
    gtk_list_store_clear(dem_store);
    char *perso = g_build_filename(g_get_user_config_dir(), "autostart", NULL);
    const char *dossiers[] = {"/etc/xdg/autostart", perso};
    GHashTable *vus = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    for (int d = 1; d >= 0; d--) {
        GDir *dir = g_dir_open(dossiers[d], 0, NULL);
        const char *f;
        while (dir && (f = g_dir_read_name(dir))) {
            if (!g_str_has_suffix(f, ".desktop") || g_hash_table_contains(vus, f)) continue;
            char *chemin = g_build_filename(dossiers[d], f, NULL);
            g_hash_table_insert(vus, g_strdup(f), chemin);
        }
        if (dir) g_dir_close(dir);
    }
    GHashTableIter it; gpointer k, v;
    g_hash_table_iter_init(&it, vus);
    while (g_hash_table_iter_next(&it, &k, &v)) {
        GKeyFile *kf = g_key_file_new();
        if (g_key_file_load_from_file(kf, v, G_KEY_FILE_NONE, NULL)) {
            const char *G = G_KEY_FILE_DESKTOP_GROUP;
            char *only = g_key_file_get_string(kf, G, "OnlyShowIn", NULL);
            gboolean cache = g_key_file_get_boolean(kf, G, "NoDisplay", NULL);
            if (!cache && (!only || strstr(only, "XFCE"))) {
                gboolean off = g_key_file_get_boolean(kf, G, "Hidden", NULL) ||
                               (g_key_file_has_key(kf, G, "X-GNOME-Autostart-enabled", NULL) &&
                                !g_key_file_get_boolean(kf, G, "X-GNOME-Autostart-enabled", NULL));
                char *nom = g_key_file_get_locale_string(kf, G, "Name", NULL, NULL);
                char *com = g_key_file_get_locale_string(kf, G, "Comment", NULL, NULL);
                gtk_list_store_insert_with_values(dem_store, NULL, -1, S_NOM, nom ? nom : (char *)k,
                    S_DESC, com ? com : "", S_STATUT, off ? "Désactivé" : "Activé", S_CHEMIN, (char *)k, -1);
                g_free(nom); g_free(com);
            }
            g_free(only);
        }
        g_key_file_free(kf);
    }
    g_hash_table_unref(vus);
    g_free(perso);
}

static void basculer_demarrage(void) {
    GtkTreeModel *m; GtkTreeIter it;
    if (!gtk_tree_selection_get_selected(gtk_tree_view_get_selection(dem_tv), &m, &it)) return;
    char *f, *statut; gtk_tree_model_get(m, &it, S_CHEMIN, &f, S_STATUT, &statut, -1);
    char *perso = g_build_filename(g_get_user_config_dir(), "autostart", f, NULL);
    char *sys = g_build_filename("/etc/xdg/autostart", f, NULL);
    GKeyFile *kf = g_key_file_new();
    if (g_key_file_load_from_file(kf, perso, G_KEY_FILE_KEEP_COMMENTS, NULL) ||
        g_key_file_load_from_file(kf, sys, G_KEY_FILE_KEEP_COMMENTS, NULL)) {
        gboolean activer = !strcmp(statut, "Désactivé");
        g_key_file_set_boolean(kf, G_KEY_FILE_DESKTOP_GROUP, "Hidden", !activer);
        g_key_file_remove_key(kf, G_KEY_FILE_DESKTOP_GROUP, "X-GNOME-Autostart-enabled", NULL);
        char *dir = g_path_get_dirname(perso); g_mkdir_with_parents(dir, 0700); g_free(dir);
        g_key_file_save_to_file(kf, perso, NULL);
    }
    g_key_file_free(kf); g_free(perso); g_free(sys); g_free(f); g_free(statut);
    remplir_demarrage();
}

/* Services (systemd), lus à l'ouverture de l'onglet puis toutes les 10 s */
static void remplir_services(void) {
    char *sortie = NULL;
    char *argv[] = {"systemctl", "list-units", "--type=service", "--all", "--plain", "--no-legend", "--no-pager", NULL};
    if (!g_spawn_sync(NULL, argv, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_STDERR_TO_DEV_NULL, NULL, NULL, &sortie, NULL, NULL, NULL)) return;
    gtk_list_store_clear(srv_store);
    char **l = g_strsplit(sortie, "\n", -1);
    for (char **i = l; *i; i++) {
        char nom[256], charge[32], actif[32], sous[32];
        int n = 0;
        if (sscanf(*i, " %255s %31s %31s %31s %n", nom, charge, actif, sous, &n) < 4 || !strcmp(charge, "not-found")) continue;
        char *pt = strstr(nom, ".service"); if (pt) *pt = 0;
        gtk_list_store_insert_with_values(srv_store, NULL, -1, S_NOM, nom, S_DESC, *i + n,
            S_STATUT, !strcmp(sous, "running") ? "En cours d'exécution" : !strcmp(actif, "failed") ? "Échec" : "Arrêté",
            S_CHEMIN, nom, -1);
    }
    g_strfreev(l); g_free(sortie);
}

static gboolean services_plus_tard(gpointer x) { remplir_services(); return G_SOURCE_REMOVE; }

static void action_service(const char *quoi) {
    GtkTreeModel *m; GtkTreeIter it;
    if (!gtk_tree_selection_get_selected(gtk_tree_view_get_selection(srv_tv), &m, &it)) return;
    char *nom; gtk_tree_model_get(m, &it, S_NOM, &nom, -1);
    char *argv[] = {"pkexec", "systemctl", (char *)quoi, nom, NULL};
    g_spawn_async(NULL, argv, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, NULL);
    g_free(nom);
    g_timeout_add_seconds(2, services_plus_tard, NULL);
}

/* Performances : liste à gauche, grand graphique et détails à droite */
static void perf_detail(int i, const char *k, const char *v) {
    GtkWidget *a = gtk_grid_get_child_at(GTK_GRID(perf_grille), (i % 2) * 2, i / 2);
    if (!a) {
        gtk_grid_attach(GTK_GRID(perf_grille), label("", "discret", 0), (i % 2) * 2, i / 2, 1, 1);
        gtk_grid_attach(GTK_GRID(perf_grille), label("", "valeur", 0), (i % 2) * 2 + 1, i / 2, 1, 1);
        gtk_widget_show_all(perf_grille);
        a = gtk_grid_get_child_at(GTK_GRID(perf_grille), (i % 2) * 2, i / 2);
    }
    gtk_label_set_text(GTK_LABEL(a), k);
    gtk_label_set_text(GTK_LABEL(gtk_grid_get_child_at(GTK_GRID(perf_grille), (i % 2) * 2 + 1, i / 2)), v);
}

static void remplir_performances(void) {
    char a[48], b[48], c[48];
    Graph *gs[] = {&g_cpu, &g_mem, &g_dk, &g_net};
    fmt_pct(cpu_pct, a, sizeof a); gtk_label_set_text(GTK_LABEL(perf_val[0]), a);
    fmt_octets(mem_total - mem_dispo, b, sizeof b); fmt_octets(mem_total, c, sizeof c);
    snprintf(a, sizeof a, "%s / %s", b, c); gtk_label_set_text(GTK_LABEL(perf_val[1]), a);
    fmt_debit(dk_lu_s + dk_ec_s, a, sizeof a); gtk_label_set_text(GTK_LABEL(perf_val[2]), a);
    fmt_debit(net_r_s + net_e_s, a, sizeof a); gtk_label_set_text(GTK_LABEL(perf_val[3]), a);
    for (int i = 0; i < 4; i++) gtk_widget_queue_draw(perf_mini[i]);
    g_signal_handlers_disconnect_matched(perf_graph, G_SIGNAL_MATCH_FUNC, 0, 0, NULL, (gpointer)dessiner_graph, NULL);
    g_signal_connect(perf_graph, "draw", G_CALLBACK(dessiner_graph), gs[perf_choix]);
    gtk_widget_queue_draw(perf_graph);
    GList *enf = gtk_container_get_children(GTK_CONTAINER(perf_grille));
    for (GList *i = enf; i; i = i->next) gtk_label_set_text(GTK_LABEL(i->data), "");
    g_list_free(enf);
    char up[32]; double s = 0;
    if (lire_fichier("/proc/uptime", a, sizeof a)) s = atof(a);
    snprintf(up, sizeof up, "%d:%02d:%02d:%02d", (int)s / 86400, (int)s % 86400 / 3600, (int)s % 3600 / 60, (int)s % 60);
    switch (perf_choix) {
    case 0: {
        gtk_label_set_text(GTK_LABEL(perf_titre), "Processeur"); gtk_label_set_text(GTK_LABEL(perf_sous), cpu_modele);
        fmt_pct(cpu_pct, a, sizeof a); perf_detail(0, "Utilisation", a);
        snprintf(b, sizeof b, "%d", ncpu); perf_detail(1, "Processeurs logiques", b);
        snprintf(b, sizeof b, "%u", g_hash_table_size(procs)); perf_detail(2, "Processus", b);
        snprintf(b, sizeof b, "%d", nb_threads); perf_detail(3, "Threads", b);
        perf_detail(4, "Temps de fonctionnement", up);
        /* Température CPU/système si exposée par le matériel */
        double temp = -1.0;
        for (int z = 0; z < 12; z++) {
            char p[96], ty[64], tv[32];
            snprintf(p, sizeof p, "/sys/class/thermal/thermal_zone%d/type", z);
            if (!lire_fichier(p, ty, sizeof ty)) break;
            snprintf(p, sizeof p, "/sys/class/thermal/thermal_zone%d/temp", z);
            if (!lire_fichier(p, tv, sizeof tv)) continue;
            double v = atof(tv) / 1000.0;
            if (v <= 0 || v > 150) continue;
            if (temp < 0 || strstr(ty, "x86_pkg") || strstr(ty, "cpu") || strstr(ty, "k10temp")) temp = v;
            if (strstr(ty, "x86_pkg")) break;
        }
        if (temp > 0) {
            snprintf(b, sizeof b, "%.0f °C", temp);
            perf_detail(5, "Température", b);
        }
        /* Batterie si présente */
        for (int k = 0; k < 4; k++) {
            char p[96], cap[16], st[32];
            snprintf(p, sizeof p, "/sys/class/power_supply/BAT%d/capacity", k);
            if (lire_fichier(p, cap, sizeof cap)) {
                snprintf(p, sizeof p, "/sys/class/power_supply/BAT%d/status", k);
                int chg = lire_fichier(p, st, sizeof st) && (!strncmp(st, "Charging", 8) || !strncmp(st, "Full", 4));
                snprintf(b, sizeof b, "%d %% (%s)", atoi(cap), chg ? "secteur" : "batterie");
                perf_detail(temp > 0 ? 6 : 5, "Batterie", b);
                break;
            }
        }
        break;
    }
    case 1:
        gtk_label_set_text(GTK_LABEL(perf_titre), "Mémoire");
        fmt_octets(mem_total, c, sizeof c); gtk_label_set_text(GTK_LABEL(perf_sous), c);
        fmt_octets(mem_total - mem_dispo, a, sizeof a); perf_detail(0, "Utilisée", a);
        fmt_octets(mem_dispo, a, sizeof a); perf_detail(1, "Disponible", a);
        fmt_octets(mem_cache, a, sizeof a); perf_detail(2, "En cache", a);
        fmt_octets(swap_total - swap_libre, a, sizeof a); fmt_octets(swap_total, b, sizeof b);
        snprintf(c, sizeof c, "%s / %s", a, b); perf_detail(3, "Mémoire compressée (zram)", c);
        break;
    case 2:
        gtk_label_set_text(GTK_LABEL(perf_titre), "Disque"); gtk_label_set_text(GTK_LABEL(perf_sous), "Tous les disques");
        fmt_debit(dk_lu_s, a, sizeof a); perf_detail(0, "Vitesse de lecture", a);
        fmt_debit(dk_ec_s, a, sizeof a); perf_detail(1, "Vitesse d'écriture", a);
        fmt_octets(dk_lu, a, sizeof a); perf_detail(2, "Lu depuis le démarrage", a);
        fmt_octets(dk_ec, a, sizeof a); perf_detail(3, "Écrit depuis le démarrage", a);
        break;
    default:
        gtk_label_set_text(GTK_LABEL(perf_titre), "Réseau"); gtk_label_set_text(GTK_LABEL(perf_sous), "Wi-Fi et Ethernet");
        fmt_debit(net_e_s, a, sizeof a); perf_detail(0, "Envoi", a);
        fmt_debit(net_r_s, a, sizeof a); perf_detail(1, "Réception", a);
        fmt_octets(net_e, a, sizeof a); perf_detail(2, "Envoyé depuis le démarrage", a);
        fmt_octets(net_r, a, sizeof a); perf_detail(3, "Reçu depuis le démarrage", a);
    }
}

static const char *page_w(void) { return gtk_stack_get_visible_child_name(GTK_STACK(w_pile)); }

static void maj_action_w(void) {
    const char *p = page_w();
    gtk_widget_set_visible(w_action2, !strcmp(p, "services"));
    gtk_widget_set_visible(w_action, strcmp(p, "performances") != 0);
    if (!strcmp(p, "demarrage")) gtk_button_set_label(GTK_BUTTON(w_action), "Activer / Désactiver");
    else if (!strcmp(p, "services")) gtk_button_set_label(GTK_BUTTON(w_action), "Démarrer / Arrêter");
    else gtk_button_set_label(GTK_BUTTON(w_action), "Fin de tâche");
}

static int tic_services;
static void remplir_w(void) {
    const char *p = page_w();
    if (!strcmp(p, "processus")) remplir_processus();
    else if (!strcmp(p, "details")) remplir_details();
}
static gboolean actualiser_w(gpointer x) {
    echantillonner();
    const char *p = page_w();
    if (!strcmp(p, "processus")) remplir_processus();
    else if (!strcmp(p, "details")) remplir_details();
    else if (!strcmp(p, "performances")) remplir_performances();
    else if (!strcmp(p, "services") && ++tic_services % 5 == 0) remplir_services();
    return G_SOURCE_CONTINUE;
}

static void action_w(GtkButton *b, gpointer x) {
    const char *p = page_w();
    if (!strcmp(p, "demarrage")) { basculer_demarrage(); return; }
    if (!strcmp(p, "services")) {
        GtkTreeModel *m; GtkTreeIter it; char *st = NULL;
        if (!gtk_tree_selection_get_selected(gtk_tree_view_get_selection(srv_tv), &m, &it)) return;
        gtk_tree_model_get(m, &it, S_STATUT, &st, -1);
        action_service(st && !strcmp(st, "En cours d'exécution") ? "stop" : "start");
        g_free(st);
        return;
    }
    if (pid_choisi <= 0) return;
    Proc *pr = g_hash_table_lookup(procs, GINT_TO_POINTER(pid_choisi));
    if (pr && pr->fenetre) {                     /* une application : tout son groupe */
        GHashTableIter it; gpointer k, v;
        g_hash_table_iter_init(&it, procs);
        while (g_hash_table_iter_next(&it, &k, &v)) if (((Proc *)v)->ppid == pid_choisi) terminer(((Proc *)v)->pid, 0);
    }
    terminer(pid_choisi, 0);
    actualiser_w(NULL);
}

static void page_changee(GtkListBox *lb, GtkListBoxRow *r, gpointer x) {
    if (!r) return;
    const char *noms[] = {"processus", "performances", "demarrage", "details", "services"};
    const char *titres[] = {"Processus", "Performances", "Applications de démarrage", "Détails", "Services"};
    int i = gtk_list_box_row_get_index(r);
    gtk_stack_set_visible_child_name(GTK_STACK(w_pile), noms[i]);
    gtk_label_set_text(GTK_LABEL(w_titre), titres[i]);
    if (i == 2) remplir_demarrage();
    if (i == 4) remplir_services();
    maj_action_w();
    actualiser_w(NULL);
}

static void perf_ligne(GtkListBox *lb, GtkListBoxRow *r, gpointer x) {
    if (r) { perf_choix = gtk_list_box_row_get_index(r); remplir_performances(); }
}

static GtkWidget *defilable(GtkWidget *w) {
    GtkWidget *s = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(s), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(s), w);
    gtk_widget_set_vexpand(s, TRUE);
    return s;
}

static void nouvelle_tache(GtkButton *b, gpointer x) {
    char *argv[] = {"xfce4-appfinder", "--collapsed", NULL};
    g_spawn_async(NULL, argv, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, NULL);
}

static void creer_windows(const char *page) {
    gtk_window_set_title(GTK_WINDOW(fenetre), "Gestionnaire des tâches");
    gtk_window_set_default_size(GTK_WINDOW(fenetre), 1000, 680);
    GtkWidget *h = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_container_add(GTK_CONTAINER(fenetre), h);
    /* Rail de navigation à gauche */
    GtkWidget *nav = gtk_list_box_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(nav), "nav");
    const char *ic[] = {"view-grid-symbolic", "utilities-system-monitor-symbolic", "system-run-symbolic",
                        "view-list-symbolic", "emblem-system-symbolic"};
    const char *tx[] = {"Processus", "Performances", "Applications de démarrage", "Détails", "Services"};
    for (int i = 0; i < 5; i++) {
        GtkWidget *b = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
        gtk_box_pack_start(GTK_BOX(b), gtk_image_new_from_icon_name(ic[i], GTK_ICON_SIZE_MENU), FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(b), label(tx[i], NULL, 0), FALSE, FALSE, 0);
        g_object_set(b, "margin", 10, NULL);
        gtk_list_box_insert(GTK_LIST_BOX(nav), b, -1);
    }
    gtk_widget_set_size_request(nav, 230, -1);
    gtk_box_pack_start(GTK_BOX(h), nav, FALSE, FALSE, 0);
    GtkWidget *v = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_box_pack_start(GTK_BOX(h), v, TRUE, TRUE, 0);
    GtkWidget *barre = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    g_object_set(barre, "margin", 12, NULL);
    w_titre = label("Processus", "titre", 0);
    gtk_box_pack_start(GTK_BOX(barre), w_titre, FALSE, FALSE, 0);
    recherche = gtk_search_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(recherche), "Tapez un nom ou un PID pour rechercher");
    gtk_widget_set_size_request(recherche, 300, -1);
    gtk_box_set_center_widget(GTK_BOX(barre), recherche);
    w_action2 = gtk_button_new_with_label("Redémarrer");
    g_signal_connect_swapped(w_action2, "clicked", G_CALLBACK(action_service), "restart");
    w_action = gtk_button_new_with_label("Fin de tâche");
    g_signal_connect(w_action, "clicked", G_CALLBACK(action_w), NULL);
    GtkWidget *nt = gtk_button_new_with_label("Exécuter une nouvelle tâche");
    g_signal_connect(nt, "clicked", G_CALLBACK(nouvelle_tache), NULL);
    gtk_box_pack_end(GTK_BOX(barre), w_action, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(barre), w_action2, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(barre), nt, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), barre, FALSE, FALSE, 0);
    w_pile = gtk_stack_new();
    gtk_box_pack_start(GTK_BOX(v), w_pile, TRUE, TRUE, 0);

    /* Processus */
    w_store = gtk_tree_store_new(W_N, G_TYPE_ICON, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_DOUBLE, G_TYPE_STRING,
                                 G_TYPE_INT64, G_TYPE_STRING, G_TYPE_DOUBLE, G_TYPE_STRING, G_TYPE_INT, G_TYPE_INT,
                                 G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING);
    static const int tries[] = {W_NOM, W_CPU, W_MEM, W_DK};
    for (int i = 0, c; i < 4 && (c = tries[i]); i++) gtk_tree_sortable_set_sort_func(GTK_TREE_SORTABLE(w_store), c, tri_groupes, GINT_TO_POINTER(c), NULL);
    w_tv = GTK_TREE_VIEW(gtk_tree_view_new_with_model(GTK_TREE_MODEL(w_store)));
    GtkCellRenderer *ri = gtk_cell_renderer_pixbuf_new(), *rt = gtk_cell_renderer_text_new();
    g_object_set(ri, "stock-size", GTK_ICON_SIZE_MENU, NULL);
    g_object_set(rt, "ellipsize", PANGO_ELLIPSIZE_END, NULL);
    GtkTreeViewColumn *cn = gtk_tree_view_column_new();
    gtk_tree_view_column_set_title(cn, "Nom");
    gtk_tree_view_column_pack_start(cn, ri, FALSE);
    gtk_tree_view_column_pack_start(cn, rt, TRUE);
    gtk_tree_view_column_add_attribute(cn, ri, "gicon", W_ICONE);
    gtk_tree_view_column_add_attribute(cn, rt, "text", W_NOM);
    gtk_tree_view_column_add_attribute(cn, rt, "weight", W_POIDS);
    gtk_tree_view_column_set_expand(cn, TRUE);
    gtk_tree_view_column_set_sort_column_id(cn, W_NOM);
    gtk_tree_view_column_set_resizable(cn, TRUE);
    gtk_tree_view_append_column(w_tv, cn);
    gtk_tree_view_column_set_sort_column_id(colonne(w_tv, "Statut", W_STATUT, W_STATUT, -1, 0, 90), -1);
    GtkTreeViewColumn *c1 = colonne(w_tv, "", W_CPU_T, W_CPU, W_F_CPU, 1, 110);
    GtkTreeViewColumn *c2 = colonne(w_tv, "", W_MEM_T, W_MEM, W_F_MEM, 1, 120);
    GtkTreeViewColumn *c3 = colonne(w_tv, "", W_DK_T, W_DK, W_F_DK, 1, 110);
    w_h_cpu = label("Processeur", NULL, 1); w_h_mem = label("Mémoire", NULL, 1); w_h_dk = label("Disque", NULL, 1);
    gtk_label_set_justify(GTK_LABEL(w_h_cpu), GTK_JUSTIFY_RIGHT); gtk_label_set_justify(GTK_LABEL(w_h_mem), GTK_JUSTIFY_RIGHT);
    gtk_label_set_justify(GTK_LABEL(w_h_dk), GTK_JUSTIFY_RIGHT);
    gtk_widget_show(w_h_cpu); gtk_widget_show(w_h_mem); gtk_widget_show(w_h_dk);
    gtk_tree_view_column_set_widget(c1, w_h_cpu); gtk_tree_view_column_set_widget(c2, w_h_mem); gtk_tree_view_column_set_widget(c3, w_h_dk);
    deplies = g_hash_table_new(NULL, NULL);
    g_signal_connect(w_tv, "row-expanded", G_CALLBACK(deplie), GINT_TO_POINTER(1));
    g_signal_connect(w_tv, "row-collapsed", G_CALLBACK(deplie), GINT_TO_POINTER(0));
    g_signal_connect(gtk_tree_view_get_selection(w_tv), "changed", G_CALLBACK(selection_changee), GINT_TO_POINTER(W_PID));
    gtk_stack_add_named(GTK_STACK(w_pile), defilable(GTK_WIDGET(w_tv)), "processus");

    /* Performances */
    GtkWidget *ph = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    g_object_set(ph, "margin", 12, NULL);
    perf_liste = gtk_list_box_new();
    Graph *gs[] = {&g_cpu, &g_mem, &g_dk, &g_net};
    const char *pn[] = {"Processeur", "Mémoire", "Disque", "Réseau"};
    for (int i = 0; i < 4; i++) {
        GtkWidget *b = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10), *t = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
        perf_mini[i] = nouveau_graph(gs[i], 70, 44);
        perf_val[i] = label("", "discret", 0);
        gtk_box_pack_start(GTK_BOX(b), perf_mini[i], FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(t), label(pn[i], "nom", 0), FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(t), perf_val[i], FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(b), t, TRUE, TRUE, 0);
        g_object_set(b, "margin", 8, NULL);
        gtk_list_box_insert(GTK_LIST_BOX(perf_liste), b, -1);
    }
    gtk_widget_set_size_request(perf_liste, 250, -1);
    g_signal_connect(perf_liste, "row-selected", G_CALLBACK(perf_ligne), NULL);
    gtk_box_pack_start(GTK_BOX(ph), perf_liste, FALSE, FALSE, 0);
    GtkWidget *pd = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8), *pt = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    perf_titre = label("Processeur", "titre", 0); perf_sous = label("", "discret", 1);
    gtk_box_pack_start(GTK_BOX(pt), perf_titre, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(pt), perf_sous, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(pd), pt, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(pd), label("Utilisation sur 2 minutes", "discret", 0), FALSE, FALSE, 0);
    perf_graph = nouveau_graph(&g_cpu, 400, 300);
    gtk_widget_set_vexpand(perf_graph, TRUE);
    gtk_box_pack_start(GTK_BOX(pd), perf_graph, TRUE, TRUE, 0);
    perf_grille = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(perf_grille), 18); gtk_grid_set_row_spacing(GTK_GRID(perf_grille), 6);
    gtk_box_pack_start(GTK_BOX(pd), perf_grille, FALSE, FALSE, 6);
    gtk_box_pack_start(GTK_BOX(ph), pd, TRUE, TRUE, 0);
    gtk_stack_add_named(GTK_STACK(w_pile), ph, "performances");
    gtk_list_box_select_row(GTK_LIST_BOX(perf_liste), gtk_list_box_get_row_at_index(GTK_LIST_BOX(perf_liste), 0));

    /* Applications de démarrage */
    dem_store = gtk_list_store_new(S_N, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING);
    dem_tv = GTK_TREE_VIEW(gtk_tree_view_new_with_model(GTK_TREE_MODEL(dem_store)));
    colonne(dem_tv, "Nom", S_NOM, S_NOM, -1, 0, 260);
    colonne(dem_tv, "Description", S_DESC, S_DESC, -1, 0, 0);
    colonne(dem_tv, "Statut", S_STATUT, S_STATUT, -1, 0, 110);
    gtk_stack_add_named(GTK_STACK(w_pile), defilable(GTK_WIDGET(dem_tv)), "demarrage");

    /* Détails */
    d_store = gtk_list_store_new(D_N, G_TYPE_STRING, G_TYPE_INT, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_DOUBLE,
                                 G_TYPE_STRING, G_TYPE_INT64, G_TYPE_STRING, G_TYPE_STRING);
    d_tv = GTK_TREE_VIEW(gtk_tree_view_new_with_model(GTK_TREE_MODEL(d_store)));
    colonne(d_tv, "Nom", D_NOM, D_NOM, -1, 0, 170);
    GtkCellRenderer *rp = gtk_cell_renderer_text_new();
    GtkTreeViewColumn *cp = gtk_tree_view_column_new_with_attributes("PID", rp, "text", D_PID, NULL);
    gtk_tree_view_column_set_sort_column_id(cp, D_PID); gtk_tree_view_append_column(d_tv, cp);
    colonne(d_tv, "Statut", D_STATUT, D_STATUT, -1, 0, 150);
    colonne(d_tv, "Nom d'utilisateur", D_USER, D_USER, -1, 0, 130);
    colonne(d_tv, "Processeur", D_CPU_T, D_CPU, -1, 1, 90);
    colonne(d_tv, "Mémoire", D_MEM_T, D_MEM, -1, 1, 100);
    colonne(d_tv, "Ligne de commande", D_CMD, D_CMD, -1, 0, 0);
    g_signal_connect(gtk_tree_view_get_selection(d_tv), "changed", G_CALLBACK(selection_changee), GINT_TO_POINTER(D_PID));
    gtk_stack_add_named(GTK_STACK(w_pile), defilable(GTK_WIDGET(d_tv)), "details");

    /* Services */
    srv_store = gtk_list_store_new(S_N, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING);
    srv_tv = GTK_TREE_VIEW(gtk_tree_view_new_with_model(GTK_TREE_MODEL(srv_store)));
    colonne(srv_tv, "Nom", S_NOM, S_NOM, -1, 0, 230);
    colonne(srv_tv, "Description", S_DESC, S_DESC, -1, 0, 0);
    colonne(srv_tv, "Statut", S_STATUT, S_STATUT, -1, 0, 160);
    gtk_stack_add_named(GTK_STACK(w_pile), defilable(GTK_WIDGET(srv_tv)), "services");

    g_signal_connect(nav, "row-selected", G_CALLBACK(page_changee), NULL);
    g_signal_connect_swapped(recherche, "search-changed", G_CALLBACK(remplir_w), NULL);
    gtk_widget_show_all(fenetre);
    int depart = page && !strcmp(page, "performances") ? 1 : 0;
    gtk_list_box_select_row(GTK_LIST_BOX(nav), gtk_list_box_get_row_at_index(GTK_LIST_BOX(nav), depart));
    g_timeout_add(1000 * intervalle, actualiser_w, NULL);
}

/* ================================================================== macOS */
enum { M_ICONE, M_NOM, M_CPU, M_CPU_T, M_TEMPS, M_THREADS, M_PID, M_USER, M_MEM, M_MEM_T, M_ENERGIE,
       M_ENERGIE_T, M_ECRIT, M_ECRIT_T, M_LU, M_LU_T, M_N };
static GtkListStore *m_store;
static GtkTreeView *m_tv;
static int m_onglet;
static GtkTreeViewColumn *m_cols[M_N];
static GtkWidget *m_bas_g, *m_bas_d, *m_graph, *m_graph_titre;

static void remplir_mac(void) {
    double defil; garder_defilement(m_tv, &defil, 1);
    gtk_list_store_clear(m_store);
    GHashTableIter it; gpointer k, v;
    g_hash_table_iter_init(&it, procs);
    while (g_hash_table_iter_next(&it, &k, &v)) {
        Proc *p = v;
        if (!correspond(p)) continue;
        char a[32], b[32], c[32], e[32], f[32], t[32];
        double cpu1 = p->cpu * ncpu;               /* % d'un cœur, comme sur Mac */
        snprintf(a, sizeof a, "%.1f", cpu1); virgule(a);
        double s = p->ticks / hz;
        snprintf(t, sizeof t, "%d:%05.2f", (int)s / 60, s - 60 * ((int)s / 60)); virgule(t);
        fmt_octets(p->mem, b, sizeof b);
        snprintf(c, sizeof c, "%.1f", cpu1 / 10.0); virgule(c);
        fmt_octets(p->ecrit, e, sizeof e); fmt_octets(p->lu, f, sizeof f);
        gtk_list_store_insert_with_values(m_store, NULL, -1, M_ICONE, p->fenetre ? icone_de(p) : NULL,
            M_NOM, p->fenetre ? nom_de(p) : p->comm, M_CPU, cpu1, M_CPU_T, a, M_TEMPS, t, M_THREADS, p->threads,
            M_PID, p->pid, M_USER, utilisateur(p->uid), M_MEM, (gint64)p->mem, M_MEM_T, b,
            M_ENERGIE, cpu1 / 10.0, M_ENERGIE_T, c, M_ECRIT, (gint64)p->ecrit, M_ECRIT_T, e,
            M_LU, (gint64)p->lu, M_LU_T, f, -1);
    }
    choisir_pid(m_tv, M_PID);
    garder_defilement(m_tv, &defil, 0);
    /* Panneau du bas */
    char g[512], d[512], x1[32], x2[32], x3[32], x4[32];
    switch (m_onglet) {
    case 0:
        snprintf(g, sizeof g, "Système :\t<b>%.2f %%</b>\nUtilisateur :\t<b>%.2f %%</b>\nInactif :\t\t<b>%.2f %%</b>",
                 cpu_sys, cpu_user, 100 - cpu_pct);
        snprintf(d, sizeof d, "Threads :\t\t<b>%d</b>\nProcessus :\t<b>%u</b>", nb_threads, g_hash_table_size(procs));
        gtk_label_set_text(GTK_LABEL(m_graph_titre), "CHARGE DU PROCESSEUR");
        g_signal_handlers_disconnect_matched(m_graph, G_SIGNAL_MATCH_FUNC, 0, 0, NULL, (gpointer)dessiner_graph, NULL);
        g_signal_connect(m_graph, "draw", G_CALLBACK(dessiner_graph), &g_cpu);
        break;
    case 1:
        fmt_octets(mem_total, x1, sizeof x1); fmt_octets(mem_total - mem_dispo, x2, sizeof x2);
        fmt_octets(mem_cache, x3, sizeof x3); fmt_octets(swap_total - swap_libre, x4, sizeof x4);
        snprintf(g, sizeof g, "Mémoire physique :\t<b>%s</b>\nMémoire utilisée :\t<b>%s</b>\nFichiers en cache :\t<b>%s</b>\nMémoire compressée :\t<b>%s</b>",
                 x1, x2, x3, x4);
        snprintf(d, sizeof d, " ");
        gtk_label_set_text(GTK_LABEL(m_graph_titre), "PRESSION DE LA MÉMOIRE");
        g_signal_handlers_disconnect_matched(m_graph, G_SIGNAL_MATCH_FUNC, 0, 0, NULL, (gpointer)dessiner_graph, NULL);
        g_signal_connect(m_graph, "draw", G_CALLBACK(dessiner_graph), &g_mem);
        break;
    case 2: {
        char bat[64] = "Secteur", buf[32];
        GDir *dir = g_dir_open("/sys/class/power_supply", 0, NULL); const char *n;
        while (dir && (n = g_dir_read_name(dir))) {
            char *ch = g_strdup_printf("/sys/class/power_supply/%s/capacity", n);
            if (lire_fichier(ch, buf, sizeof buf)) snprintf(bat, sizeof bat, "%d %%", atoi(buf));
            g_free(ch);
        }
        if (dir) g_dir_close(dir);
        snprintf(g, sizeof g, "Impact énergétique :\t<b>%.1f</b>", cpu_pct * ncpu / 10.0);
        snprintf(d, sizeof d, "Charge de la batterie :\t<b>%s</b>", bat);
        gtk_label_set_text(GTK_LABEL(m_graph_titre), "IMPACT ÉNERGÉTIQUE");
        g_signal_handlers_disconnect_matched(m_graph, G_SIGNAL_MATCH_FUNC, 0, 0, NULL, (gpointer)dessiner_graph, NULL);
        g_signal_connect(m_graph, "draw", G_CALLBACK(dessiner_graph), &g_cpu);
        break; }
    case 3:
        fmt_octets(dk_lu, x1, sizeof x1); fmt_octets(dk_ec, x2, sizeof x2);
        fmt_debit(dk_lu_s, x3, sizeof x3); fmt_debit(dk_ec_s, x4, sizeof x4);
        snprintf(g, sizeof g, "Données lues :\t<b>%s</b>\nDonnées écrites :\t<b>%s</b>", x1, x2);
        snprintf(d, sizeof d, "Lecture/s :\t<b>%s</b>\nÉcriture/s :\t<b>%s</b>", x3, x4);
        gtk_label_set_text(GTK_LABEL(m_graph_titre), "DONNÉES");
        g_signal_handlers_disconnect_matched(m_graph, G_SIGNAL_MATCH_FUNC, 0, 0, NULL, (gpointer)dessiner_graph, NULL);
        g_signal_connect(m_graph, "draw", G_CALLBACK(dessiner_graph), &g_dk);
        break;
    default:
        fmt_octets(net_r, x1, sizeof x1); fmt_octets(net_e, x2, sizeof x2);
        fmt_debit(net_r_s, x3, sizeof x3); fmt_debit(net_e_s, x4, sizeof x4);
        snprintf(g, sizeof g, "Données reçues :\t<b>%s</b>\nDonnées envoyées :\t<b>%s</b>", x1, x2);
        snprintf(d, sizeof d, "Reçues/s :\t<b>%s</b>\nEnvoyées/s :\t<b>%s</b>", x3, x4);
        gtk_label_set_text(GTK_LABEL(m_graph_titre), "DONNÉES");
        g_signal_handlers_disconnect_matched(m_graph, G_SIGNAL_MATCH_FUNC, 0, 0, NULL, (gpointer)dessiner_graph, NULL);
        g_signal_connect(m_graph, "draw", G_CALLBACK(dessiner_graph), &g_net);
    }
    virgule(g); virgule(d);
    gtk_label_set_markup(GTK_LABEL(m_bas_g), g);
    gtk_label_set_markup(GTK_LABEL(m_bas_d), d);
    gtk_widget_queue_draw(m_graph);
}

static gboolean actualiser_m(gpointer x) { echantillonner(); remplir_mac(); return G_SOURCE_CONTINUE; }

static void onglet_mac(GtkToggleButton *b, gpointer i) {
    if (!gtk_toggle_button_get_active(b)) return;
    m_onglet = GPOINTER_TO_INT(i);
    /* colonnes visibles par onglet */
    static const int vis[5][M_N] = {
        /* NOM CPU TEMPS THREADS PID USER MEM ENERGIE ECRIT LU */
        [0] = {[M_NOM] = 1, [M_CPU_T] = 1, [M_TEMPS] = 1, [M_THREADS] = 1, [M_PID] = 1, [M_USER] = 1},
        [1] = {[M_NOM] = 1, [M_MEM_T] = 1, [M_THREADS] = 1, [M_PID] = 1, [M_USER] = 1},
        [2] = {[M_NOM] = 1, [M_ENERGIE_T] = 1, [M_PID] = 1, [M_USER] = 1},
        [3] = {[M_NOM] = 1, [M_ECRIT_T] = 1, [M_LU_T] = 1, [M_PID] = 1, [M_USER] = 1},
        [4] = {[M_NOM] = 1, [M_PID] = 1, [M_USER] = 1},
    };
    for (int c = 0; c < M_N; c++) if (m_cols[c]) gtk_tree_view_column_set_visible(m_cols[c], vis[m_onglet][c]);
    static const int tri[5] = {M_CPU, M_MEM, M_ENERGIE, M_ECRIT, M_NOM};
    gtk_tree_sortable_set_sort_column_id(GTK_TREE_SORTABLE(m_store), tri[m_onglet],
                                         m_onglet == 4 ? GTK_SORT_ASCENDING : GTK_SORT_DESCENDING);
    remplir_mac();
}

static void quitter_mac(GtkButton *b, gpointer x) {
    if (pid_choisi <= 0) return;
    Proc *p = g_hash_table_lookup(procs, GINT_TO_POINTER(pid_choisi));
    GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(fenetre), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE,
                                          "Voulez-vous vraiment quitter ce processus ?");
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d), "« %s »", p ? nom_de(p) : "?");
    gtk_dialog_add_buttons(GTK_DIALOG(d), "Annuler", 0, "Forcer à quitter", 2, "Quitter", 1, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(d), 1);
    int r = gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    if (r == 1 || r == 2) terminer(pid_choisi, r == 2);
}

static void info_mac(GtkButton *b, gpointer x) {
    Proc *p = pid_choisi > 0 ? g_hash_table_lookup(procs, GINT_TO_POINTER(pid_choisi)) : NULL;
    if (!p) return;
    char ch[64], cmd[512] = "", mem[32];
    snprintf(ch, sizeof ch, "/proc/%d/cmdline", p->pid);
    int n = lire_fichier(ch, cmd, sizeof cmd);
    for (int i = 0; i < n - 1; i++) if (!cmd[i]) cmd[i] = ' ';
    fmt_octets(p->mem, mem, sizeof mem);
    GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(fenetre), GTK_DIALOG_MODAL, GTK_MESSAGE_INFO, GTK_BUTTONS_CLOSE,
                                          "%s (%d)", nom_de(p), p->pid);
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d),
        "Processus parent : %d\nUtilisateur : %s\nMémoire : %s\nThreads : %d\n\n%s",
        p->ppid, utilisateur(p->uid), mem, p->threads, cmd);
    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
}

static void creer_macos(void) {
    gtk_window_set_title(GTK_WINDOW(fenetre), "Moniteur d'activité");
    gtk_window_set_default_size(GTK_WINDOW(fenetre), 940, 640);
    GtkWidget *hb = gtk_header_bar_new();
    gtk_header_bar_set_show_close_button(GTK_HEADER_BAR(hb), TRUE);
    gtk_header_bar_set_title(GTK_HEADER_BAR(hb), "Moniteur d'activité");
    GtkWidget *bq = gtk_button_new_from_icon_name("process-stop-symbolic", GTK_ICON_SIZE_BUTTON);
    gtk_widget_set_tooltip_text(bq, "Quitter le processus");
    g_signal_connect(bq, "clicked", G_CALLBACK(quitter_mac), NULL);
    GtkWidget *bi = gtk_button_new_from_icon_name("dialog-information-symbolic", GTK_ICON_SIZE_BUTTON);
    gtk_widget_set_tooltip_text(bi, "Informations sur le processus");
    g_signal_connect(bi, "clicked", G_CALLBACK(info_mac), NULL);
    gtk_header_bar_pack_start(GTK_HEADER_BAR(hb), bq);
    gtk_header_bar_pack_start(GTK_HEADER_BAR(hb), bi);
    GtkWidget *seg = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(seg), "linked");
    const char *tx[] = {"Processeur", "Mémoire", "Énergie", "Disque", "Réseau"};
    GtkWidget *prem = NULL, *bt[5];
    for (int i = 0; i < 5; i++) {
        bt[i] = prem ? gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(prem), tx[i]) : gtk_radio_button_new_with_label(NULL, tx[i]);
        if (!prem) prem = bt[i];
        gtk_toggle_button_set_mode(GTK_TOGGLE_BUTTON(bt[i]), FALSE);
        gtk_box_pack_start(GTK_BOX(seg), bt[i], FALSE, FALSE, 0);
    }
    gtk_header_bar_set_custom_title(GTK_HEADER_BAR(hb), seg);
    recherche = gtk_search_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(recherche), "Rechercher");
    gtk_header_bar_pack_end(GTK_HEADER_BAR(hb), recherche);
    gtk_window_set_titlebar(GTK_WINDOW(fenetre), hb);

    GtkWidget *v = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(fenetre), v);
    m_store = gtk_list_store_new(M_N, G_TYPE_ICON, G_TYPE_STRING, G_TYPE_DOUBLE, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_INT,
                                 G_TYPE_INT, G_TYPE_STRING, G_TYPE_INT64, G_TYPE_STRING, G_TYPE_DOUBLE, G_TYPE_STRING,
                                 G_TYPE_INT64, G_TYPE_STRING, G_TYPE_INT64, G_TYPE_STRING);
    m_tv = GTK_TREE_VIEW(gtk_tree_view_new_with_model(GTK_TREE_MODEL(m_store)));
    GtkCellRenderer *ri = gtk_cell_renderer_pixbuf_new(), *rt = gtk_cell_renderer_text_new();
    g_object_set(rt, "ellipsize", PANGO_ELLIPSIZE_END, NULL);
    GtkTreeViewColumn *cn = gtk_tree_view_column_new();
    gtk_tree_view_column_set_title(cn, "Nom du processus");
    gtk_tree_view_column_pack_start(cn, ri, FALSE);
    gtk_tree_view_column_pack_start(cn, rt, TRUE);
    gtk_tree_view_column_add_attribute(cn, ri, "gicon", M_ICONE);
    gtk_tree_view_column_add_attribute(cn, rt, "text", M_NOM);
    gtk_tree_view_column_set_expand(cn, TRUE);
    gtk_tree_view_column_set_resizable(cn, TRUE);
    gtk_tree_view_column_set_sort_column_id(cn, M_NOM);
    gtk_tree_view_append_column(m_tv, cn);
    m_cols[M_NOM] = cn;
    m_cols[M_CPU_T] = colonne(m_tv, "% processeur", M_CPU_T, M_CPU, -1, 1, 110);
    m_cols[M_TEMPS] = colonne(m_tv, "Temps processeur", M_TEMPS, M_TEMPS, -1, 1, 130);
    m_cols[M_MEM_T] = colonne(m_tv, "Mémoire", M_MEM_T, M_MEM, -1, 1, 110);
    m_cols[M_ENERGIE_T] = colonne(m_tv, "Impact énergétique", M_ENERGIE_T, M_ENERGIE, -1, 1, 150);
    m_cols[M_ECRIT_T] = colonne(m_tv, "Octets écrits", M_ECRIT_T, M_ECRIT, -1, 1, 120);
    m_cols[M_LU_T] = colonne(m_tv, "Octets lus", M_LU_T, M_LU, -1, 1, 120);
    GtkCellRenderer *r2 = gtk_cell_renderer_text_new(); g_object_set(r2, "xalign", 1.0, NULL);
    m_cols[M_THREADS] = gtk_tree_view_column_new_with_attributes("Threads", r2, "text", M_THREADS, NULL);
    gtk_tree_view_column_set_sort_column_id(m_cols[M_THREADS], M_THREADS); gtk_tree_view_append_column(m_tv, m_cols[M_THREADS]);
    GtkCellRenderer *r3 = gtk_cell_renderer_text_new(); g_object_set(r3, "xalign", 1.0, NULL);
    m_cols[M_PID] = gtk_tree_view_column_new_with_attributes("PID", r3, "text", M_PID, NULL);
    gtk_tree_view_column_set_sort_column_id(m_cols[M_PID], M_PID); gtk_tree_view_append_column(m_tv, m_cols[M_PID]);
    m_cols[M_USER] = colonne(m_tv, "Utilisateur", M_USER, M_USER, -1, 0, 110);
    g_signal_connect(gtk_tree_view_get_selection(m_tv), "changed", G_CALLBACK(selection_changee), GINT_TO_POINTER(M_PID));
    gtk_box_pack_start(GTK_BOX(v), defilable(GTK_WIDGET(m_tv)), TRUE, TRUE, 0);
    /* Panneau du bas : statistiques et graphique */
    GtkWidget *bas = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 24);
    gtk_style_context_add_class(gtk_widget_get_style_context(bas), "bas");
    g_object_set(bas, "margin", 14, NULL);
    m_bas_g = label("", NULL, 0); m_bas_d = label("", NULL, 0);
    GtkWidget *gb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    m_graph_titre = label("", "discret", 0.5);
    m_graph = nouveau_graph(&g_cpu, 260, 90);
    gtk_box_pack_start(GTK_BOX(gb), m_graph_titre, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(gb), m_graph, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(bas), m_bas_g, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(bas), gb, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bas), m_bas_d, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(v), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), bas, FALSE, FALSE, 0);
    for (int i = 0; i < 5; i++) g_signal_connect(bt[i], "toggled", G_CALLBACK(onglet_mac), GINT_TO_POINTER(i));
    g_signal_connect_swapped(recherche, "search-changed", G_CALLBACK(remplir_mac), NULL);
    gtk_widget_show_all(fenetre);
    echantillonner();
    onglet_mac(GTK_TOGGLE_BUTTON(bt[0]), GINT_TO_POINTER(0));
    g_timeout_add(1000 * intervalle, actualiser_m, NULL);
}

/* ================================================================== Forcer à quitter (macOS) */
static GtkListStore *f_store; static GtkTreeView *f_tv;
static gboolean remplir_forcer(gpointer x) {
    echantillonner();
    GtkTreeModel *m; GtkTreeIter it; int choisi = -1;
    if (gtk_tree_selection_get_selected(gtk_tree_view_get_selection(f_tv), &m, &it)) gtk_tree_model_get(m, &it, 2, &choisi, -1);
    gtk_list_store_clear(f_store);
    GHashTableIter hi; gpointer k, v;
    g_hash_table_iter_init(&hi, procs);
    while (g_hash_table_iter_next(&hi, &k, &v)) {
        Proc *p = v;
        if (!p->fenetre || p->pid == getpid()) continue;
        gtk_list_store_insert_with_values(f_store, &it, -1, 0, icone_de(p), 1, nom_de(p), 2, p->pid, -1);
        if (p->pid == choisi) gtk_tree_selection_select_iter(gtk_tree_view_get_selection(f_tv), &it);
    }
    return G_SOURCE_CONTINUE;
}

static void forcer(GtkButton *b, gpointer x) {
    GtkTreeModel *m; GtkTreeIter it; int pid; char *nom;
    if (!gtk_tree_selection_get_selected(gtk_tree_view_get_selection(f_tv), &m, &it)) return;
    gtk_tree_model_get(m, &it, 1, &nom, 2, &pid, -1);
    GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(fenetre), GTK_DIALOG_MODAL, GTK_MESSAGE_WARNING, GTK_BUTTONS_NONE,
                                          "Voulez-vous forcer « %s » à quitter ?", nom);
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d), "Les modifications non enregistrées seront perdues.");
    gtk_dialog_add_buttons(GTK_DIALOG(d), "Annuler", 0, "Forcer à quitter", 1, NULL);
    if (gtk_dialog_run(GTK_DIALOG(d)) == 1) terminer(pid, 1);
    gtk_widget_destroy(d); g_free(nom);
    remplir_forcer(NULL);
}

static void creer_forcer(void) {
    gtk_window_set_title(GTK_WINDOW(fenetre), "Forcer à quitter les applications");
    gtk_window_set_default_size(GTK_WINDOW(fenetre), 420, 380);
    gtk_window_set_resizable(GTK_WINDOW(fenetre), FALSE);
    gtk_window_set_keep_above(GTK_WINDOW(fenetre), TRUE);
    GtkWidget *v = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    g_object_set(v, "margin", 16, NULL);
    GtkWidget *t = label("Si une application ne répond pas, sélectionnez son nom et cliquez sur Forcer à quitter.", NULL, 0);
    gtk_label_set_line_wrap(GTK_LABEL(t), TRUE);
    gtk_box_pack_start(GTK_BOX(v), t, FALSE, FALSE, 0);
    f_store = gtk_list_store_new(3, G_TYPE_ICON, G_TYPE_STRING, G_TYPE_INT);
    gtk_tree_sortable_set_sort_column_id(GTK_TREE_SORTABLE(f_store), 1, GTK_SORT_ASCENDING);
    f_tv = GTK_TREE_VIEW(gtk_tree_view_new_with_model(GTK_TREE_MODEL(f_store)));
    gtk_tree_view_set_headers_visible(f_tv, FALSE);
    GtkCellRenderer *ri = gtk_cell_renderer_pixbuf_new(), *rt = gtk_cell_renderer_text_new();
    g_object_set(ri, "stock-size", GTK_ICON_SIZE_LARGE_TOOLBAR, NULL);
    GtkTreeViewColumn *c = gtk_tree_view_column_new();
    gtk_tree_view_column_pack_start(c, ri, FALSE); gtk_tree_view_column_pack_start(c, rt, TRUE);
    gtk_tree_view_column_add_attribute(c, ri, "gicon", 0); gtk_tree_view_column_add_attribute(c, rt, "text", 1);
    gtk_tree_view_append_column(f_tv, c);
    GtkWidget *cadre = gtk_frame_new(NULL);
    gtk_container_add(GTK_CONTAINER(cadre), defilable(GTK_WIDGET(f_tv)));
    gtk_box_pack_start(GTK_BOX(v), cadre, TRUE, TRUE, 0);
    GtkWidget *bas = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(bas), label("Cmd + Option + Échap ouvre cette fenêtre.", "discret", 0), TRUE, TRUE, 0);
    GtkWidget *b = gtk_button_new_with_label("Forcer à quitter");
    gtk_style_context_add_class(gtk_widget_get_style_context(b), "suggested-action");
    g_signal_connect(b, "clicked", G_CALLBACK(forcer), NULL);
    gtk_box_pack_end(GTK_BOX(bas), b, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(v), bas, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(fenetre), v);
    gtk_widget_show_all(fenetre);
    remplir_forcer(NULL);
    g_timeout_add_seconds(2, remplir_forcer, NULL);
}

/* ================================================================== démarrage */
static const char *CSS =
    ".titre { font-size: 17px; font-weight: 600; }"
    ".discret { opacity: 0.7; font-size: 12px; }"
    ".valeur { font-weight: 600; font-size: 13px; }"
    ".nom { font-weight: 600; }"
    "list.nav row { border-radius: 6px; margin: 2px 6px; }";

int main(int argc, char **argv) {
    const char *style = NULL, *page = NULL;
    int force = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--windows")) style = "windows";
        else if (!strcmp(argv[i], "--macos")) style = "macos";
        else if (!strcmp(argv[i], "--forcer")) force = 1;
        else if (!strcmp(argv[i], "--performances")) page = "performances";
    }
    char *conf = g_build_filename(g_get_user_config_dir(), "linxos", "interface", NULL), *inter = NULL;
    if (!style && g_file_get_contents(conf, &inter, NULL, NULL)) { g_strstrip(inter); style = !strcmp(inter, "macos") ? "macos" : "windows"; }
    if (!style) style = "windows";
    g_free(conf);
    gtk_init(&argc, &argv);
    /* Une seule fenêtre : un second lancement remet la première au premier plan */
    GApplication *app = g_application_new(force ? "fr.lynxos.ForcerAQuitter" : "fr.lynxos.Taches", (GApplicationFlags)0);
    if (g_application_register(app, NULL, NULL) && g_application_get_is_remote(app)) { g_application_activate(app); return 0; }
    page_taille = sysconf(_SC_PAGESIZE); hz = sysconf(_SC_CLK_TCK); ncpu = (int)sysconf(_SC_NPROCESSORS_ONLN);
    char buf[8192];
    if (lire_fichier("/proc/cpuinfo", buf, sizeof buf)) {
        char *m = strstr(buf, "model name");
        if (m && (m = strchr(m, ':'))) { m += 2; size_t l = strcspn(m, "\n"); g_strlcpy(cpu_modele, m, MIN(l + 1, sizeof cpu_modele)); }
    }
    procs = g_hash_table_new_full(NULL, NULL, NULL, g_free);
    charger_applis();
    GtkCssProvider *css = gtk_css_provider_new();
    gtk_css_provider_load_from_data(css, CSS, -1, NULL);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(), GTK_STYLE_PROVIDER(css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    fenetre = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_icon_name(GTK_WINDOW(fenetre), "utilities-system-monitor");
    gtk_window_set_position(GTK_WINDOW(fenetre), GTK_WIN_POS_CENTER);
    g_signal_connect(fenetre, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    g_signal_connect_swapped(app, "activate", G_CALLBACK(gtk_window_present), fenetre);
    echantillonner();
    if (force) creer_forcer();
    else if (!strcmp(style, "macos")) creer_macos();
    else creer_windows(page);
    gtk_main();
    return 0;
}
