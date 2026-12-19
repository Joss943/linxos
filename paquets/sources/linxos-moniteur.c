/* Lynx OS : moniteur posé sur le fond d'écran (processeur, mémoire, disque,
 * réseau, batterie), pour toutes les interfaces (Expert, Windows, macOS, Lite).
 * Ultra léger : Xlib + cairo seul (sans GTK, Pango ni GLib) ; surface réutilisée
 * entre les rafraîchissements ; une lecture de /proc toutes les 2 s.
 * Double-clic : gestionnaire des tâches.
 *
 *   linxos-moniteur                  démarre (remplace celui déjà ouvert)
 *   ~/.config/linxos/sans-moniteur   s'il existe, le moniteur ne démarre pas
 */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/extensions/shape.h>
#include <cairo.h>
#include <cairo-xlib.h>
#include <malloc.h>
#include <math.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define LARGEUR 286
#define MARGE 22
#define PERIODE 2000

typedef struct { double r, g, b, a; } Couleur;
static struct {
    Couleur fond, texte, discret, piste, accent, alerte;
    double rayon;
    const char *police;
    int clair;
} S;

static Display *d;
static Window w;
static Visual *visuel;
static GC gc;
static Pixmap buf_pm = None;
static cairo_surface_t *buf_surf = NULL;
static cairo_t *buf_cr = NULL;
static int prof, larg = LARGEUR, haut = 0, ecran;
static Atom a_cm, a_workarea;

/* ------------------------------------------------------------ mesures */
static unsigned long long c_tot, c_idle, n_r, n_e;
static double cpu, temp = -1, debit_r, debit_e;
static long long m_tot, m_dispo, d_tot, d_libre;
static int bat = -1, en_charge;
static double uptime;
static struct timespec t_prec;

static int lire(const char *p, char *b, size_t n) {
    FILE *f = fopen(p, "r");
    if (!f) return 0;
    size_t l = fread(b, 1, n - 1, f);
    fclose(f);
    b[l] = 0;
    return (int)l;
}

static void mesurer(void) {
    char b[4096];
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    double dt = t_prec.tv_sec ? (t.tv_sec - t_prec.tv_sec) + (t.tv_nsec - t_prec.tv_nsec) / 1e9 : 0;
    t_prec = t;
    unsigned long long u = 0, n = 0, s = 0, i = 0, io = 0, q = 0, sq = 0, st = 0;
    if (lire("/proc/stat", b, sizeof b)) {
        sscanf(b, "cpu %llu %llu %llu %llu %llu %llu %llu %llu", &u, &n, &s, &i, &io, &q, &sq, &st);
        unsigned long long tot = u + n + s + i + io + q + sq + st, idle = i + io;
        if (c_tot && tot > c_tot) cpu = 100.0 * (1.0 - (double)(idle - c_idle) / (tot - c_tot));
        c_tot = tot; c_idle = idle;
    }
    if (lire("/proc/meminfo", b, sizeof b)) {
        char *p;
        if ((p = strstr(b, "MemTotal:"))) m_tot = atoll(p + 9) * 1024;
        if ((p = strstr(b, "MemAvailable:"))) m_dispo = atoll(p + 13) * 1024;
    }
    struct statvfs v;
    if (!statvfs("/", &v)) { d_tot = (long long)v.f_blocks * v.f_frsize; d_libre = (long long)v.f_bavail * v.f_frsize; }
    FILE *f = fopen("/proc/net/dev", "r");
    if (f) {
        unsigned long long r = 0, e = 0, a, c;
        char l[512];
        while (fgets(l, sizeof l, f)) {
            char *x = strchr(l, ':');
            if (!x) continue;
            *x = 0;
            char *nm = l; while (*nm == ' ') nm++;
            if (!strcmp(nm, "lo")) continue;
            if (sscanf(x + 1, "%llu %*u %*u %*u %*u %*u %*u %*u %llu", &a, &c) == 2) { r += a; e += c; }
        }
        fclose(f);
        if (dt > 0 && n_r) { debit_r = (r - n_r) / dt; debit_e = (e - n_e) / dt; }
        n_r = r; n_e = e;
    }
    /* Température : capteur du processeur s'il existe, sinon la première zone */
    temp = -1;
    for (int z = 0; z < 12; z++) {
        char p[96], ty[64];
        snprintf(p, sizeof p, "/sys/class/thermal/thermal_zone%d/type", z);
        if (!lire(p, ty, sizeof ty)) break;
        snprintf(p, sizeof p, "/sys/class/thermal/thermal_zone%d/temp", z);
        if (!lire(p, b, sizeof b)) continue;
        double tv = atof(b) / 1000.0;
        if (tv <= 0 || tv > 150) continue;
        if (temp < 0 || strstr(ty, "x86_pkg") || strstr(ty, "cpu") || strstr(ty, "k10temp")) temp = tv;
        if (strstr(ty, "x86_pkg")) break;
    }
    bat = -1;
    for (int k = 0; k < 4; k++) {
        char p[96];
        snprintf(p, sizeof p, "/sys/class/power_supply/BAT%d/capacity", k);
        if (lire(p, b, sizeof b)) {
            bat = atoi(b);
            snprintf(p, sizeof p, "/sys/class/power_supply/BAT%d/status", k);
            en_charge = lire(p, b, sizeof b) && (!strncmp(b, "Charging", 8) || !strncmp(b, "Full", 4));
            break;
        }
    }
    if (lire("/proc/uptime", b, sizeof b)) uptime = atof(b);
}

/* ------------------------------------------------------------ formats */
static void virgule(char *s) { for (; *s; s++) if (*s == '.') *s = ','; }
static void go(long long o, char *b, size_t n) {
    double g = o / 1073741824.0;
    snprintf(b, n, g >= 100 ? "%.0f Go" : "%.1f Go", g);
    virgule(b);
}
static void debit(double o, char *b, size_t n) {
    if (o >= 1048576) snprintf(b, n, "%.1f Mo/s", o / 1048576.0);
    else snprintf(b, n, "%.0f Ko/s", o / 1024.0);
    virgule(b);
}

/* ------------------------------------------------------------ style */
static Couleur hex(unsigned v, double a) { return (Couleur){((v >> 16) & 255) / 255.0, ((v >> 8) & 255) / 255.0, (v & 255) / 255.0, a}; }

static void choisir_style(void) {
    char b[64] = "", var[32] = "", chemin[512];
    const char *h = getenv("HOME"), *x = getenv("XDG_CURRENT_DESKTOP");
    snprintf(chemin, sizeof chemin, "%s/.config/linxos/interface", h ? h : "");
    lire(chemin, b, sizeof b);
    b[strcspn(b, "\n")] = 0;
    snprintf(chemin, sizeof chemin, "%s/.config/linxos/variante-appliquee", h ? h : "");
    lire(chemin, var, sizeof var);
    var[strcspn(var, "\n")] = 0;
    int sombre = !strcmp(var, "sombre");
    if (x && strstr(x, "Lite")) strcpy(b, "lite");
    S.police = "Inter";
    if (!strcmp(b, "windows")) {           /* Windows 11 : Mica clair ou sombre */
        if (sombre) {
            S.fond = hex(0x202024, 0.82); S.texte = hex(0xf3f3f3, 1); S.discret = hex(0xb4b4bc, 1);
            S.piste = hex(0xffffff, 0.12); S.accent = hex(0x4cc2ff, 1); S.rayon = 8; S.clair = 0;
        } else {
            S.fond = hex(0xf3f3f3, 0.78); S.texte = hex(0x1b1b1b, 1); S.discret = hex(0x5f5f5f, 1);
            S.piste = hex(0x000000, 0.09); S.accent = hex(0x0067c0, 1); S.rayon = 8; S.clair = 1;
        }
    } else if (!strcmp(b, "macos")) {      /* macOS : widget givré clair ou sombre */
        if (sombre) {
            S.fond = hex(0x1c1c22, 0.74); S.texte = hex(0xf2f2f7, 1); S.discret = hex(0xa4a4b0, 1);
            S.piste = hex(0xffffff, 0.12); S.accent = hex(0x0a84ff, 1); S.rayon = 22; S.clair = 0;
        } else {
            S.fond = hex(0xffffff, 0.62); S.texte = hex(0x1d1d1f, 1); S.discret = hex(0x6e6e73, 1);
            S.piste = hex(0x000000, 0.08); S.accent = hex(0x007aff, 1); S.rayon = 22; S.clair = 1;
        }
    } else {                               /* Expert et Lite : sombre */
        S.fond = hex(0x1e1e24, 0.72); S.texte = hex(0xf2f2f2, 1); S.discret = hex(0xa8a8b3, 1);
        S.piste = hex(0xffffff, 0.12); S.accent = hex(0x4c9bff, 1); S.rayon = 14; S.clair = 0;
    }
    S.alerte = hex(0xe5484d, 1);
}

/* ------------------------------------------------------------ dessin */
static void coins(cairo_t *cr, double x, double y, double l, double h, double r) {
    if (r > h / 2) r = h / 2;
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + l - r, y + r, r, -M_PI / 2, 0);
    cairo_arc(cr, x + l - r, y + h - r, r, 0, M_PI / 2);
    cairo_arc(cr, x + r, y + h - r, r, M_PI / 2, M_PI);
    cairo_arc(cr, x + r, y + r, r, M_PI, 3 * M_PI / 2);
    cairo_close_path(cr);
}

static void couleur(cairo_t *cr, Couleur c, int opaque) { cairo_set_source_rgba(cr, c.r, c.g, c.b, opaque ? 1.0 : c.a); }

static void texte(cairo_t *cr, int gras, double taille, const char *t, Couleur c, double x, double y, int droite) {
    cairo_select_font_face(cr, S.police, CAIRO_FONT_SLANT_NORMAL, gras ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, taille);
    cairo_text_extents_t te;
    cairo_font_extents_t fe;
    cairo_text_extents(cr, t, &te);
    cairo_font_extents(cr, &fe);
    couleur(cr, c, 0);
    cairo_move_to(cr, droite ? x - te.x_advance : x, y + fe.ascent);
    cairo_show_text(cr, t);
}

/* Une ligne : libellé, valeur à droite, barre dessous (frac < 0 : pas de barre) */
static double ligne(cairo_t *cr, double y, const char *nom, const char *val, double frac) {
    texte(cr, 0, 12.5, nom, S.discret, 18, y, 0);
    texte(cr, 1, 13.0, val, S.texte, larg - 18, y - 0.5, 1);
    y += 21;
    if (frac >= 0) {
        if (frac > 1) frac = 1;
        couleur(cr, S.piste, 0);
        coins(cr, 18, y, larg - 36, 5, 2.5); cairo_fill(cr);
        couleur(cr, frac > 0.9 ? S.alerte : S.accent, 0);
        if (frac > 0.01) { coins(cr, 18, y, (larg - 36) * frac, 5, 2.5); cairo_fill(cr); }
        y += 5;
    }
    return y + 13;
}

static int composite(void) { return prof == 32 && a_cm != None && XGetSelectionOwner(d, a_cm) != None; }

static void contenu(cairo_t *cr) {
    char a[64], b[64], c[96];
    double y = 16;
    texte(cr, 1, 13.5, "Système", S.texte, 18, y, 0);
    y += 28;
    snprintf(a, sizeof a, temp > 0 ? "%.0f %%  ·  %.0f °C" : "%.0f %%", cpu, temp);
    y = ligne(cr, y, "Processeur", a, cpu / 100.0);
    go(m_tot - m_dispo, a, sizeof a); go(m_tot, b, sizeof b);
    snprintf(c, sizeof c, "%s / %s", a, b);
    y = ligne(cr, y, "Mémoire", c, m_tot ? (double)(m_tot - m_dispo) / m_tot : 0);
    go(d_libre, a, sizeof a);
    snprintf(c, sizeof c, "%s libres", a);
    y = ligne(cr, y, "Disque", c, d_tot ? 1.0 - (double)d_libre / d_tot : 0);
    debit(debit_r, a, sizeof a); debit(debit_e, b, sizeof b);
    snprintf(c, sizeof c, "↓ %s   ↑ %s", a, b);
    y = ligne(cr, y, "Réseau", c, -1);
    if (bat >= 0) {
        snprintf(c, sizeof c, en_charge ? "%d %%  ·  en charge" : "%d %%", bat);
        y = ligne(cr, y, "Batterie", c, bat / 100.0);
    }
    int h = (int)uptime / 3600, m = (int)uptime % 3600 / 60;
    if (h >= 24) snprintf(c, sizeof c, "Allumé depuis %d j %d h", h / 24, h % 24);
    else if (h) snprintf(c, sizeof c, "Allumé depuis %d h %02d", h, m);
    else snprintf(c, sizeof c, "Allumé depuis %d min", m);
    texte(cr, 0, 12.0, c, S.discret, 18, y - 2, 0);
}

static void placer(void);
static int px = -1, py = -1;

static void forme(void) {
    Pixmap pm = XCreatePixmap(d, w, larg, haut, 1);
    cairo_surface_t *s = cairo_xlib_surface_create_for_bitmap(d, pm, ScreenOfDisplay(d, ecran), larg, haut);
    cairo_t *cr = cairo_create(s);
    cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR); cairo_paint(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER); cairo_set_source_rgb(cr, 1, 1, 1);
    coins(cr, 0, 0, larg, haut, S.rayon); cairo_fill(cr);
    cairo_destroy(cr); cairo_surface_destroy(s);
    XShapeCombineMask(d, w, ShapeBounding, 0, 0, pm, ShapeSet);
    XFreePixmap(d, pm);
}

static void preparer_tampon(int h) {
    if (buf_cr) { cairo_destroy(buf_cr); buf_cr = NULL; }
    if (buf_surf) { cairo_surface_destroy(buf_surf); buf_surf = NULL; }
    if (buf_pm != None) { XFreePixmap(d, buf_pm); buf_pm = None; }
    haut = h;
    XResizeWindow(d, w, larg, haut);
    forme();
    buf_pm = XCreatePixmap(d, w, larg, haut, prof);
    buf_surf = cairo_xlib_surface_create(d, buf_pm, visuel, larg, haut);
    buf_cr = cairo_create(buf_surf);
    cairo_font_options_t *fo = cairo_font_options_create();
    cairo_font_options_set_antialias(fo, CAIRO_ANTIALIAS_GRAY);
    cairo_set_font_options(buf_cr, fo);
    cairo_font_options_destroy(fo);
    px = -1;
    placer();
}

static void dessiner(void) {
    int h = 16 + 28 + 39 * 3 + 34 + (bat >= 0 ? 39 : 0) + 30;
    if (h != haut || !buf_cr) preparer_tampon(h);
    int opaque = !composite();      /* sans compositeur, pas de transparence : fond plein */
    cairo_set_operator(buf_cr, CAIRO_OPERATOR_SOURCE);
    couleur(buf_cr, S.fond, opaque); cairo_paint(buf_cr);
    cairo_set_operator(buf_cr, CAIRO_OPERATOR_OVER);
    /* liseré discret */
    cairo_set_source_rgba(buf_cr, S.clair ? 0 : 1, S.clair ? 0 : 1, S.clair ? 0 : 1, S.clair ? 0.08 : 0.10);
    cairo_set_line_width(buf_cr, 1);
    coins(buf_cr, 0.5, 0.5, larg - 1, haut - 1, S.rayon); cairo_stroke(buf_cr);
    contenu(buf_cr);
    cairo_surface_flush(buf_surf);
    XCopyArea(d, buf_pm, w, gc, 0, 0, larg, haut, 0, 0);
    XFlush(d);
}

/* En haut à droite de la zone utile (sous la barre de menus macOS, hors des barres) */
static void placer(void) {
    long x = 0, y = 0, l = DisplayWidth(d, ecran), h = DisplayHeight(d, ecran);
    Atom t; int f; unsigned long n, r; unsigned char *p = NULL;
    if (a_workarea != None && XGetWindowProperty(d, RootWindow(d, ecran), a_workarea, 0, 4, False, XA_CARDINAL,
                                                 &t, &f, &n, &r, &p) == Success && p) {
        if (n >= 4) { long *v = (long *)p; x = v[0]; y = v[1]; l = v[2]; h = v[3]; }
        XFree(p);
    }
    (void)h;
    int nx = (int)(x + l - larg - MARGE), ny = (int)(y + MARGE);
    if (nx != px || ny != py) {
        /* Position imposée (sinon le gestionnaire de fenêtres la centrerait) */
        XSizeHints *sh = XAllocSizeHints();
        if (sh) {
            sh->flags = USPosition | PPosition | PMinSize | PMaxSize;
            sh->x = nx; sh->y = ny;
            sh->min_width = sh->max_width = larg; sh->min_height = sh->max_height = haut;
            XSetWMNormalHints(d, w, sh);
            XFree(sh);
        }
        XMoveWindow(d, w, nx, ny); px = nx; py = ny;
    }
}

static void propriete(const char *nom, const char **valeurs, int n) {
    Atom v[8];
    for (int i = 0; i < n; i++) v[i] = XInternAtom(d, valeurs[i], False);
    XChangeProperty(d, w, XInternAtom(d, nom, False), XA_ATOM, 32, PropModeReplace, (unsigned char *)v, n);
}

static void lancer_taches(void) {
    if (fork() == 0) {
        setsid();
        execl("/usr/bin/linxos-taches", "linxos-taches", (char *)NULL);
        _exit(1);
    }
}

int main(void) {
    char drapeau[512];
    const char *home = getenv("HOME");
    snprintf(drapeau, sizeof drapeau, "%s/.config/linxos/sans-moniteur", home ? home : "");
    if (!access(drapeau, F_OK)) return 0;
    if (!(d = XOpenDisplay(NULL))) return 1;
    ecran = DefaultScreen(d);
    Window racine = RootWindow(d, ecran);
    char sel[64];
    snprintf(sel, sizeof sel, "_NET_WM_CM_S%d", ecran);
    a_cm = XInternAtom(d, sel, False);
    a_workarea = XInternAtom(d, "_NET_WORKAREA", False);
    /* Une seule instance par écran : la nouvelle remplace l'ancienne (qui reçoit SelectionClear) */
    snprintf(sel, sizeof sel, "_LINXOS_MONITEUR_S%d", ecran);
    Atom a_moi = XInternAtom(d, sel, False);
    choisir_style();

    /* Fenêtre ARGB (transparence avec un compositeur), sinon visuel par défaut */
    XVisualInfo modele = {.screen = ecran, .depth = 32, .class = TrueColor}, *vi = NULL;
    int nv = 0;
    visuel = DefaultVisual(d, ecran); prof = DefaultDepth(d, ecran);
    Colormap cm = DefaultColormap(d, ecran);
    /* Lite (Enlightenment) : visuel ordinaire, fond plein (son compositeur gère mal les fenêtres ARGB découpées) */
    const char *bureau = getenv("XDG_CURRENT_DESKTOP");
    int argb = !(bureau && strstr(bureau, "Lite"));
    if (argb && (vi = XGetVisualInfo(d, VisualScreenMask | VisualDepthMask | VisualClassMask, &modele, &nv)) && nv) {
        visuel = vi[0].visual; prof = 32;
        cm = XCreateColormap(d, racine, visuel, AllocNone);
    }
    if (argb && vi) XFree(vi);
    XSetWindowAttributes at = {.colormap = cm, .border_pixel = 0, .background_pixel = 0,
                               .event_mask = ExposureMask | ButtonPressMask};
    w = XCreateWindow(d, racine, 0, 0, larg, 10, 0, prof, InputOutput, visuel,
                      CWColormap | CWBorderPixel | CWBackPixel | CWEventMask, &at);
    gc = XCreateGC(d, w, 0, NULL);
    XSetSelectionOwner(d, a_moi, w, CurrentTime);
    XStoreName(d, w, "Moniteur système");
    XClassHint ch = {"linxos-moniteur", "Linxos-moniteur"};
    XSetClassHint(d, w, &ch);
    XWMHints wh = {.flags = InputHint, .input = False};
    XSetWMHints(d, w, &wh);
    /* Sous les fenêtres, sur tous les bureaux, hors de la barre des tâches et d'Alt+Tab */
    const char *type[] = {"_NET_WM_WINDOW_TYPE_NORMAL"};
    propriete("_NET_WM_WINDOW_TYPE", type, 1);
    const char *etat[] = {"_NET_WM_STATE_BELOW", "_NET_WM_STATE_STICKY", "_NET_WM_STATE_SKIP_TASKBAR", "_NET_WM_STATE_SKIP_PAGER"};
    propriete("_NET_WM_STATE", etat, 4);
    long tous = 0xFFFFFFFF;
    XChangeProperty(d, w, XInternAtom(d, "_NET_WM_DESKTOP", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&tous, 1);
    long motif[5] = {2, 0, 0, 0, 0};       /* sans décoration */
    Atom am = XInternAtom(d, "_MOTIF_WM_HINTS", False);
    XChangeProperty(d, w, am, am, 32, PropModeReplace, (unsigned char *)motif, 5);
    XSelectInput(d, racine, PropertyChangeMask);

    mesurer();
    usleep(300000);
    mesurer();
    haut = 0;
    dessiner();
    malloc_trim(0);
    placer();
    XMapWindow(d, w);
    XSync(d, False);
    px = -1;
    placer();
    XFlush(d);

    struct pollfd pf = {.fd = ConnectionNumber(d), .events = POLLIN};
    Time dernier = 0;
    int trim_fait = 0;
    struct timespec prochain;
    clock_gettime(CLOCK_MONOTONIC, &prochain);
    for (;;) {
        while (XPending(d)) {
            XEvent e;
            XNextEvent(d, &e);
            if (e.type == Expose && e.xexpose.count == 0) dessiner();
            else if (e.type == ButtonPress && e.xbutton.button == Button1) {
                if (e.xbutton.time - dernier < 400) { lancer_taches(); dernier = 0; }
                else dernier = e.xbutton.time;
            } else if (e.type == PropertyNotify && e.xproperty.atom == a_workarea) placer();
            else if (e.type == SelectionClear) return 0;    /* remplacé par une nouvelle instance */
        }
        struct timespec t;
        clock_gettime(CLOCK_MONOTONIC, &t);
        long reste = (prochain.tv_sec - t.tv_sec) * 1000 + (prochain.tv_nsec - t.tv_nsec) / 1000000;
        if (reste <= 0) {
            mesurer();
            dessiner();
            if (!trim_fait) { malloc_trim(0); trim_fait = 1; }
            prochain = t;
            prochain.tv_sec += PERIODE / 1000;
            reste = PERIODE;
        }
        if (poll(&pf, 1, (int)reste) < 0) usleep(100000);
        while (waitpid(-1, NULL, WNOHANG) > 0) {}
    }
}
