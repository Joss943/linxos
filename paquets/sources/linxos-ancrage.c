/* Lynx OS : ancrage des fenêtres façon Windows 11 / macOS.
 * Petit programme Xlib (aucun service : il place la fenêtre puis se termine).
 *
 *   linxos-ancrage gauche|droite|haut|bas   Win+flèches, comme Windows 11 :
 *        moitié → quart avec haut/bas, quart → quart voisin, agrandie → moitié,
 *        bas sur une fenêtre libre = réduire, sur une fenêtre agrandie = restaurer
 *   linxos-ancrage zone NOM [FENÊTRE]       place la fenêtre active (ou FENÊTRE, 0x…)
 *        NOM : gauche droite haut bas haut-gauche haut-droite bas-gauche bas-droite
 *              tiers-gauche tiers-centre tiers-droite deux-tiers-gauche
 *              deux-tiers-droite plein centre libre
 *   linxos-ancrage active                   identifiant de la fenêtre active
 *   linxos-ancrage autres [FENÊTRE]         fenêtres du bureau courant (id<TAB>titre),
 *                                           sauf FENÊTRE : pour l'Assistant d'ancrage
 *   linxos-ancrage zone-de [FENÊTRE]        zone occupée (ou « libre »)
 *   linxos-ancrage ecran suivant|precedent  Win+Maj+flèches : vers l'écran voisin,
 *                                           à la même place (moitié, quart, plein…)
 *   linxos-ancrage mosaique                 Expert : fenêtres du bureau en mosaïque
 *        (la fenêtre active à gauche, les autres empilées à droite)
 *   linxos-ancrage reduire-autres           Win+Origine : réduit les autres fenêtres
 *   linxos-ancrage bureau N                 va au bureau virtuel N (0 = le premier)
 *   linxos-ancrage bureau-courant           numéro du bureau virtuel affiché
 */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/extensions/Xrandr.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { long x, y, w, h; } Rect;

static Display *d;
static Window root;

static Atom A(const char *n) { return XInternAtom(d, n, False); }

/* Lit une propriété de type CARDINAL/WINDOW/ATOM ; renvoie le nombre d'éléments */
static long lire_longs(Window w, const char *prop, Atom type, long *out, long max) {
    Atom t; int f; unsigned long n = 0, reste; unsigned char *p = NULL; long i;
    if (XGetWindowProperty(d, w, A(prop), 0, max, False, type, &t, &f, &n, &reste, &p) != Success || !p)
        return 0;
    if (f != 32) { XFree(p); return 0; }
    for (i = 0; i < (long)n && i < max; i++) out[i] = ((long *)p)[i];
    XFree(p);
    return i;
}

static Window fenetre_active(void) {
    long v = 0;
    return lire_longs(root, "_NET_ACTIVE_WINDOW", XA_WINDOW, &v, 1) == 1 ? (Window)v : None;
}

static int a_etat(Window w, const char *etat) {
    long v[32]; long n = lire_longs(w, "_NET_WM_STATE", XA_ATOM, v, 32), i;
    for (i = 0; i < n; i++) if ((Atom)v[i] == A(etat)) return 1;
    return 0;
}

static int est_normale(Window w) {
    long v[8]; long n = lire_longs(w, "_NET_WM_WINDOW_TYPE", XA_ATOM, v, 8), i;
    if (a_etat(w, "_NET_WM_STATE_SKIP_TASKBAR")) return 0;
    if (n == 0) return 1;
    for (i = 0; i < n; i++)
        if ((Atom)v[i] == A("_NET_WM_WINDOW_TYPE_NORMAL") || (Atom)v[i] == A("_NET_WM_WINDOW_TYPE_DIALOG"))
            return 1;
    return 0;
}

static void message(Window w, const char *type, long a, long b, long c, long e, long f) {
    XEvent ev; memset(&ev, 0, sizeof ev);
    ev.xclient.type = ClientMessage; ev.xclient.window = w;
    ev.xclient.message_type = A(type); ev.xclient.format = 32;
    ev.xclient.data.l[0] = a; ev.xclient.data.l[1] = b; ev.xclient.data.l[2] = c;
    ev.xclient.data.l[3] = e; ev.xclient.data.l[4] = f;
    XSendEvent(d, root, False, SubstructureRedirectMask | SubstructureNotifyMask, &ev);
}

/* Rectangle du contenu (coordonnées écran) */
static Rect client(Window w) {
    Rect r = {0, 0, 0, 0}; Window racine, enfant; int x, y; unsigned int lw, lh, b, prof;
    if (!XGetGeometry(d, w, &racine, &x, &y, &lw, &lh, &b, &prof)) return r;
    XTranslateCoordinates(d, w, root, 0, 0, &x, &y, &enfant);
    r.x = x; r.y = y; r.w = lw; r.h = lh;
    return r;
}

/* Marges : bordure du gestionnaire de fenêtres (+) et ombre des fenêtres GTK (−) */
static void marges(Window w, long m[4]) {
    long f[4] = {0, 0, 0, 0}, g[4] = {0, 0, 0, 0}; int i;
    lire_longs(w, "_NET_FRAME_EXTENTS", XA_CARDINAL, f, 4);
    lire_longs(w, "_GTK_FRAME_EXTENTS", XA_CARDINAL, g, 4);
    for (i = 0; i < 4; i++) m[i] = f[i] - g[i];   /* gauche, droite, haut, bas */
}

static Rect cadre(Window w) {
    Rect r = client(w); long m[4]; marges(w, m);
    r.x -= m[0]; r.y -= m[2]; r.w += m[0] + m[1]; r.h += m[2] + m[3];
    return r;
}

/* Zone de travail de l'écran qui contient le centre de la fenêtre */
static Rect zone_travail(Rect f) {
    Rect e = {0, 0, DisplayWidth(d, DefaultScreen(d)), DisplayHeight(d, DefaultScreen(d))};
    long cx = f.x + f.w / 2, cy = f.y + f.h / 2, wa[4], bureau = 0, n;
    int nm = 0, i;
    XRRMonitorInfo *mon = XRRGetMonitors(d, root, True, &nm);
    for (i = 0; mon && i < nm; i++) {
        if (cx >= mon[i].x && cx < mon[i].x + mon[i].width && cy >= mon[i].y && cy < mon[i].y + mon[i].height) {
            e.x = mon[i].x; e.y = mon[i].y; e.w = mon[i].width; e.h = mon[i].height; break;
        }
        if (i == 0 || mon[i].primary) { e.x = mon[i].x; e.y = mon[i].y; e.w = mon[i].width; e.h = mon[i].height; }
    }
    if (mon) XRRFreeMonitors(mon);
    /* Retire les barres (intersection avec _NET_WORKAREA du bureau courant) */
    lire_longs(root, "_NET_CURRENT_DESKTOP", XA_CARDINAL, &bureau, 1);
    {
        long tout[4 * 32];
        n = lire_longs(root, "_NET_WORKAREA", XA_CARDINAL, tout, 4 * 32);
        if (n >= 4 * (bureau + 1)) { wa[0] = tout[4 * bureau]; wa[1] = tout[4 * bureau + 1];
                                     wa[2] = tout[4 * bureau + 2]; wa[3] = tout[4 * bureau + 3]; }
        else if (n >= 4) { wa[0] = tout[0]; wa[1] = tout[1]; wa[2] = tout[2]; wa[3] = tout[3]; }
        else return e;
    }
    {
        long x1 = e.x > wa[0] ? e.x : wa[0], y1 = e.y > wa[1] ? e.y : wa[1];
        long x2 = e.x + e.w < wa[0] + wa[2] ? e.x + e.w : wa[0] + wa[2];
        long y2 = e.y + e.h < wa[1] + wa[3] ? e.y + e.h : wa[1] + wa[3];
        if (x2 - x1 > 200 && y2 - y1 > 200) { e.x = x1; e.y = y1; e.w = x2 - x1; e.h = y2 - y1; }
    }
    return e;
}

static const char *ZONES[] = {"gauche", "droite", "haut", "bas", "haut-gauche", "haut-droite",
    "bas-gauche", "bas-droite", "tiers-gauche", "tiers-centre", "tiers-droite",
    "deux-tiers-gauche", "deux-tiers-droite", NULL};

static int rect_zone(const char *z, Rect e, Rect *r) {
    long w2 = e.w / 2, h2 = e.h / 2, w3 = e.w / 3;
    *r = e;
    if (!strcmp(z, "gauche")) r->w = w2;
    else if (!strcmp(z, "droite")) { r->x += w2; r->w = e.w - w2; }
    else if (!strcmp(z, "haut")) r->h = h2;
    else if (!strcmp(z, "bas")) { r->y += h2; r->h = e.h - h2; }
    else if (!strcmp(z, "haut-gauche")) { r->w = w2; r->h = h2; }
    else if (!strcmp(z, "haut-droite")) { r->x += w2; r->w = e.w - w2; r->h = h2; }
    else if (!strcmp(z, "bas-gauche")) { r->y += h2; r->w = w2; r->h = e.h - h2; }
    else if (!strcmp(z, "bas-droite")) { r->x += w2; r->y += h2; r->w = e.w - w2; r->h = e.h - h2; }
    else if (!strcmp(z, "tiers-gauche")) r->w = w3;
    else if (!strcmp(z, "tiers-centre")) { r->x += w3; r->w = w3; }
    else if (!strcmp(z, "tiers-droite")) { r->x += 2 * w3; r->w = e.w - 2 * w3; }
    else if (!strcmp(z, "deux-tiers-gauche")) r->w = 2 * w3;
    else if (!strcmp(z, "deux-tiers-droite")) { r->x += w3; r->w = e.w - w3; }
    else return 0;
    return 1;
}

static int proche(Rect a, Rect b) {
    return labs(a.x - b.x) <= 12 && labs(a.y - b.y) <= 12 && labs(a.w - b.w) <= 24 && labs(a.h - b.h) <= 24;
}

static int agrandie(Window w) {
    return a_etat(w, "_NET_WM_STATE_MAXIMIZED_VERT") && a_etat(w, "_NET_WM_STATE_MAXIMIZED_HORZ");
}

/* Zone actuelle : « plein », un nom de ZONES, ou « libre » */
static const char *zone_de(Window w) {
    Rect f = cadre(w), e = zone_travail(f), r; int i;
    if (agrandie(w) || proche(f, e)) return "plein";
    for (i = 0; ZONES[i]; i++) if (rect_zone(ZONES[i], e, &r) && proche(f, r)) return ZONES[i];
    return "libre";
}

/* Taille libre mémorisée (pour restaurer, comme Windows) */
static void memoriser(Window w) {
    Rect c = client(w); long v[4] = {c.x, c.y, c.w, c.h};
    XChangeProperty(d, w, A("_LINXOS_LIBRE"), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)v, 4);
}

static void desagrandir(Window w) {
    if (a_etat(w, "_NET_WM_STATE_MAXIMIZED_VERT") || a_etat(w, "_NET_WM_STATE_MAXIMIZED_HORZ"))
        message(w, "_NET_WM_STATE", 0 /* retirer */, A("_NET_WM_STATE_MAXIMIZED_VERT"),
                A("_NET_WM_STATE_MAXIMIZED_HORZ"), 2, 0);
    if (a_etat(w, "_NET_WM_STATE_FULLSCREEN"))
        message(w, "_NET_WM_STATE", 0, A("_NET_WM_STATE_FULLSCREEN"), 0, 2, 0);
}

/* Place le contenu pour que le cadre visible occupe exactement r */
static void placer(Window w, Rect r) {
    long m[4]; marges(w, m);
    desagrandir(w);
    XSync(d, False);
    message(w, "_NET_MOVERESIZE_WINDOW", StaticGravity | (0xF << 8) | (2 << 12),
            r.x + m[0], r.y + m[2], r.w - m[0] - m[1], r.h - m[2] - m[3]);
}

static void activer(Window w) {
    message(w, "_NET_ACTIVE_WINDOW", 2, CurrentTime, 0, 0, 0);
}

static void zone(Window w, const char *z) {
    Rect e, r; const char *avant = zone_de(w);
    if (!strcmp(avant, "libre")) memoriser(w);
    e = zone_travail(cadre(w));
    if (!strcmp(z, "plein")) {
        message(w, "_NET_WM_STATE", 1, A("_NET_WM_STATE_MAXIMIZED_VERT"), A("_NET_WM_STATE_MAXIMIZED_HORZ"), 2, 0);
    } else if (!strcmp(z, "libre") || !strcmp(z, "centre")) {
        long v[4];
        if (!strcmp(z, "libre") && lire_longs(w, "_LINXOS_LIBRE", XA_CARDINAL, v, 4) == 4 && v[2] > 50 && v[3] > 50) {
            Rect c = {v[0], v[1], v[2], v[3]}; long m[4]; marges(w, m);
            /* Ramenée sur l'écran actuel si elle a changé d'écran entre-temps */
            if (c.x + c.w / 2 < e.x || c.x + c.w / 2 > e.x + e.w) { c.x = e.x + (e.w - c.w) / 2; c.y = e.y + (e.h - c.h) / 2; }
            desagrandir(w); XSync(d, False);
            message(w, "_NET_MOVERESIZE_WINDOW", StaticGravity | (0xF << 8) | (2 << 12), c.x, c.y, c.w, c.h);
        } else {
            r.w = e.w * 3 / 5; r.h = e.h * 7 / 10; r.x = e.x + (e.w - r.w) / 2; r.y = e.y + (e.h - r.h) / 2;
            placer(w, r);
        }
    } else if (rect_zone(z, e, &r)) {
        placer(w, r);
    }
    activer(w);
}

/* Win+flèches : même logique que Windows 11 */
static void fleche(Window w, const char *f) {
    const char *z = zone_de(w), *n = NULL;
    if (!strcmp(f, "gauche")) {
        if (!strcmp(z, "haut-droite")) n = "haut-gauche";
        else if (!strcmp(z, "bas-droite")) n = "bas-gauche";
        else if (!strcmp(z, "droite") || !strncmp(z, "tiers-d", 7) || !strcmp(z, "deux-tiers-droite")) n = "libre";
        else n = "gauche";
    } else if (!strcmp(f, "droite")) {
        if (!strcmp(z, "haut-gauche")) n = "haut-droite";
        else if (!strcmp(z, "bas-gauche")) n = "bas-droite";
        else if (!strcmp(z, "gauche") || !strcmp(z, "tiers-gauche") || !strcmp(z, "deux-tiers-gauche")) n = "libre";
        else n = "droite";
    } else if (!strcmp(f, "haut")) {
        if (!strcmp(z, "gauche")) n = "haut-gauche";
        else if (!strcmp(z, "droite")) n = "haut-droite";
        else if (!strcmp(z, "bas-gauche")) n = "gauche";
        else if (!strcmp(z, "bas-droite")) n = "droite";
        else n = "plein";
    } else if (!strcmp(f, "bas")) {
        if (!strcmp(z, "plein") && agrandie(w)) { desagrandir(w); return; }   /* taille d'avant */
        if (!strcmp(z, "plein")) n = "libre";
        else if (!strcmp(z, "gauche")) n = "bas-gauche";
        else if (!strcmp(z, "droite")) n = "bas-droite";
        else if (!strcmp(z, "haut-gauche")) n = "gauche";
        else if (!strcmp(z, "haut-droite")) n = "droite";
        else { XIconifyWindow(d, w, DefaultScreen(d)); return; }
    }
    if (n) zone(w, n);
}

static Window lire_id(const char *s) {
    char *fin; unsigned long v = strtoul(s, &fin, 0);
    return (*fin || !v) ? None : (Window)v;
}

/* Fenêtres visibles du bureau courant, les plus récentes d'abord */
static int fenetres_bureau(Window *out, int max) {
    long liste[512], bureau = 0, b; long n, i; int k = 0;
    lire_longs(root, "_NET_CURRENT_DESKTOP", XA_CARDINAL, &bureau, 1);
    n = lire_longs(root, "_NET_CLIENT_LIST_STACKING", XA_WINDOW, liste, 512);
    for (i = n - 1; i >= 0 && k < max; i--) {
        Window w = (Window)liste[i];
        if (!est_normale(w) || a_etat(w, "_NET_WM_STATE_HIDDEN")) continue;
        if (lire_longs(w, "_NET_WM_DESKTOP", XA_CARDINAL, &b, 1) == 1 && b != bureau && b != (long)0xFFFFFFFF) continue;
        out[k++] = w;
    }
    return k;
}

/* Écrans : index de celui qui contient le centre de r (ou -1) */
static int ecran_de(XRRMonitorInfo *mon, int nm, Rect r) {
    long cx = r.x + r.w / 2, cy = r.y + r.h / 2; int i;
    for (i = 0; i < nm; i++)
        if (cx >= mon[i].x && cx < mon[i].x + mon[i].width && cy >= mon[i].y && cy < mon[i].y + mon[i].height) return i;
    return -1;
}

static void ecran(Window w, const char *sens) {
    int nm = 0, i, j; Rect f = cadre(w), e1, e2; const char *z = zone_de(w);
    XRRMonitorInfo *mon = XRRGetMonitors(d, root, True, &nm);
    if (!mon || nm < 2) { if (mon) XRRFreeMonitors(mon); return; }
    /* Écrans rangés de gauche à droite */
    int ordre[16]; for (i = 0; i < nm && i < 16; i++) ordre[i] = i;
    if (nm > 16) nm = 16;
    for (i = 0; i < nm; i++) for (j = i + 1; j < nm; j++)
        if (mon[ordre[j]].x < mon[ordre[i]].x) { int t = ordre[i]; ordre[i] = ordre[j]; ordre[j] = t; }
    i = ecran_de(mon, nm, f); if (i < 0) i = 0;
    for (j = 0; j < nm && ordre[j] != i; j++) ;
    j = (j + (!strcmp(sens, "precedent") ? nm - 1 : 1)) % nm;
    Rect cible = {mon[ordre[j]].x, mon[ordre[j]].y, mon[ordre[j]].width, mon[ordre[j]].height};
    XRRFreeMonitors(mon);
    e1 = zone_travail(f); e2 = zone_travail(cible);
    if (!strcmp(z, "plein")) {
        int etait = agrandie(w);
        Rect r = {e2.x + e2.w / 6, e2.y + e2.h / 6, e2.w * 2 / 3, e2.h * 2 / 3};
        placer(w, r);
        if (etait) { XSync(d, False); message(w, "_NET_WM_STATE", 1, A("_NET_WM_STATE_MAXIMIZED_VERT"), A("_NET_WM_STATE_MAXIMIZED_HORZ"), 2, 0); }
    } else if (strcmp(z, "libre")) {
        Rect r; if (rect_zone(z, e2, &r)) placer(w, r);
    } else {
        /* Même position relative, taille gardée (réduite si l'écran est plus petit) */
        Rect r = f;
        if (r.w > e2.w) r.w = e2.w;
        if (r.h > e2.h) r.h = e2.h;
        r.x = e2.x + (e1.w > f.w ? (f.x - e1.x) * (e2.w - r.w) / (e1.w - f.w) : 0);
        r.y = e2.y + (e1.h > f.h ? (f.y - e1.y) * (e2.h - r.h) / (e1.h - f.h) : 0);
        placer(w, r);
    }
    activer(w);
}

static long marge_mosaique(void) {
    const char *h = getenv("HOME");
    if (!h) return 0;
    char p[512], b[32];
    snprintf(p, sizeof p, "%s/.config/linxos/mosaique-marge", h);
    FILE *f = fopen(p, "r");
    if (!f) return 0;
    long g = 0;
    if (fgets(b, sizeof b, f)) g = atol(b);
    fclose(f);
    if (g < 0) g = 0;
    if (g > 32) g = 32;
    return g;
}

static void mosaique(void) {
    Window l[64]; int n = fenetres_bureau(l, 64), i;
    Window a = fenetre_active(); Rect e, r;
    long g = marge_mosaique();
    if (n == 0) return;
    /* La fenêtre active en premier (principale) */
    for (i = 1; i < n; i++) if (l[i] == a) { l[i] = l[0]; l[0] = a; break; }
    e = zone_travail(cadre(l[0]));
    if (n == 1) {
        r.x = e.x + g; r.y = e.y + g; r.w = e.w - 2 * g; r.h = e.h - 2 * g;
        placer(l[0], r); activer(l[0]); return;
    }
    long lw = (e.w - 3 * g) / 2;
    r.x = e.x + g; r.y = e.y + g; r.w = lw; r.h = e.h - 2 * g;
    placer(l[0], r);
    for (i = 1; i < n; i++) {
        long pile_h = e.h - (n) * g;
        long h = pile_h / (n - 1);
        r.x = e.x + 2 * g + lw; r.w = e.w - 3 * g - lw;
        r.y = e.y + g + (i - 1) * (h + g);
        r.h = (i == n - 1) ? (e.y + e.h - g - r.y) : h;
        placer(l[i], r);
    }
    activer(l[0]);
}

static void grille(void) {
    Window l[64]; int n = fenetres_bureau(l, 64), i;
    Window a = fenetre_active(); Rect e, r;
    long g = marge_mosaique();
    if (n == 0) return;
    for (i = 1; i < n; i++) if (l[i] == a) { l[i] = l[0]; l[0] = a; break; }
    e = zone_travail(cadre(l[0]));
    if (n == 1) {
        r.x = e.x + g; r.y = e.y + g; r.w = e.w - 2 * g; r.h = e.h - 2 * g;
        placer(l[0], r); activer(l[0]); return;
    }
    int cols = (n <= 4) ? 2 : 3;
    int rows = (n + cols - 1) / cols;
    long cell_h = (e.h - (rows + 1) * g) / rows;
    for (i = 0; i < n; i++) {
        int row = i / cols, col = i % cols;
        int dans_ligne = (row == rows - 1) ? (n - row * cols) : cols;
        long cell_w = (e.w - (dans_ligne + 1) * g) / dans_ligne;
        r.x = e.x + g + col * (cell_w + g);
        r.w = (col == dans_ligne - 1) ? (e.x + e.w - g - r.x) : cell_w;
        r.y = e.y + g + row * (cell_h + g);
        r.h = (row == rows - 1) ? (e.y + e.h - g - r.y) : cell_h;
        placer(l[i], r);
    }
    activer(l[0]);
}

static void colonnes(void) {
    Window l[64]; int n = fenetres_bureau(l, 64), i;
    Window a = fenetre_active(); Rect e, r;
    long g = marge_mosaique();
    if (n == 0) return;
    for (i = 1; i < n; i++) if (l[i] == a) { l[i] = l[0]; l[0] = a; break; }
    e = zone_travail(cadre(l[0]));
    long col_w = (e.w - (n + 1) * g) / n;
    for (i = 0; i < n; i++) {
        r.x = e.x + g + i * (col_w + g);
        r.w = (i == n - 1) ? (e.x + e.w - g - r.x) : col_w;
        r.y = e.y + g;
        r.h = e.h - 2 * g;
        placer(l[i], r);
    }
    activer(l[0]);
}

static void mode_focus(Window w) {
    Rect e = zone_travail(cadre(w)), r;
    if (!strcmp(zone_de(w), "libre")) memoriser(w);
    r.w = e.w * 74 / 100;
    r.h = e.h * 86 / 100;
    r.x = e.x + (e.w - r.w) / 2;
    r.y = e.y + (e.h - r.h) / 2;
    placer(w, r);
    activer(w);
}

static void etat_bureau(void) {
    Window l[64]; int n = fenetres_bureau(l, 64), i;
    for (i = 0; i < n; i++) {
        Window w = l[i];
        XClassHint ch = {NULL, NULL};
        const char *cls = "inconnu";
        if (XGetClassHint(d, w, &ch)) {
            if (ch.res_class && *ch.res_class) cls = ch.res_class;
            else if (ch.res_name && *ch.res_name) cls = ch.res_name;
        }
        long pid = 0;
        lire_longs(w, "_NET_WM_PID", XA_CARDINAL, &pid, 1);
        printf("0x%lx\t%s\t%s\t%ld\n", (unsigned long)w, cls, zone_de(w), pid);
        if (ch.res_name) XFree(ch.res_name);
        if (ch.res_class) XFree(ch.res_class);
    }
}

static void reduire_autres(void) {
    Window l[64], a = fenetre_active(); int n = fenetres_bureau(l, 64), i;
    for (i = 0; i < n; i++) if (l[i] != a) XIconifyWindow(d, l[i], DefaultScreen(d));
}

static void autres(Window sauf) {
    Window l[512]; int n = fenetres_bureau(l, 512), i;
    for (i = 0; i < n; i++) {
        Window w = l[i]; Atom t; int f; unsigned long nn, r; unsigned char *p = NULL;
        char titre[200] = "";
        if (w == sauf) continue;
        if (XGetWindowProperty(d, w, A("_NET_WM_NAME"), 0, 100, False, A("UTF8_STRING"), &t, &f, &nn, &r, &p) == Success && p) {
            snprintf(titre, sizeof titre, "%s", (char *)p); XFree(p);
        } else { XTextProperty tp; if (XGetWMName(d, w, &tp) && tp.value) { snprintf(titre, sizeof titre, "%s", (char *)tp.value); XFree(tp.value); } }
        for (char *c = titre; *c; c++) if (*c == '\t' || *c == '\n') *c = ' ';
        if (*titre) printf("0x%lx\t%s\n", (unsigned long)w, titre);
    }
}

static void toutes_fenetres(void) {
    long liste[512], b; long n, i;
    n = lire_longs(root, "_NET_CLIENT_LIST_STACKING", XA_WINDOW, liste, 512);
    for (i = n - 1; i >= 0; i--) {
        Window w = (Window)liste[i];
        Atom t; int f; unsigned long nn, r; unsigned char *p = NULL;
        char titre[200] = "";
        const char *cls = "inconnu";
        XClassHint ch = {NULL, NULL};
        if (!est_normale(w)) continue;
        b = 0;
        if (lire_longs(w, "_NET_WM_DESKTOP", XA_CARDINAL, &b, 1) == 1 && b == (long)0xFFFFFFFF) b = -1;
        if (XGetClassHint(d, w, &ch)) {
            if (ch.res_class && *ch.res_class) cls = ch.res_class;
            else if (ch.res_name && *ch.res_name) cls = ch.res_name;
        }
        if (XGetWindowProperty(d, w, A("_NET_WM_NAME"), 0, 100, False, A("UTF8_STRING"), &t, &f, &nn, &r, &p) == Success && p) {
            snprintf(titre, sizeof titre, "%s", (char *)p); XFree(p);
        } else { XTextProperty tp; if (XGetWMName(d, w, &tp) && tp.value) { snprintf(titre, sizeof titre, "%s", (char *)tp.value); XFree(tp.value); } }
        for (char *c = titre; *c; c++) if (*c == '\t' || *c == '\n') *c = ' ';
        if (*titre) printf("0x%lx\t%s\t%ld\t%s\n", (unsigned long)w, cls, b, titre);
        if (ch.res_name) XFree(ch.res_name);
        if (ch.res_class) XFree(ch.res_class);
    }
}

static void activer_fenetre(Window w) {
    long wb = 0, cb = 0;
    if (lire_longs(w, "_NET_WM_DESKTOP", XA_CARDINAL, &wb, 1) == 1 && wb >= 0 && wb != (long)0xFFFFFFFF) {
        lire_longs(root, "_NET_CURRENT_DESKTOP", XA_CARDINAL, &cb, 1);
        if (wb != cb) {
            message(root, "_NET_CURRENT_DESKTOP", wb, CurrentTime, 0, 0, 0);
            XSync(d, False);
        }
    }
    activer(w);
}

static void toujours_dessus(Window w) {
    /* Bascule _NET_WM_STATE_ABOVE (2 = toggle), façon PowerToys Always on Top (Win+Ctrl+T) */
    message(w, "_NET_WM_STATE", 2, (long)A("_NET_WM_STATE_ABOVE"), 0, 1, 0);
}

static void classe_bureau(const char *nom) {
    /* Renomme la classe X11 de la fenêtre _NET_WM_WINDOW_TYPE_DESKTOP (ex. Finder sous macOS) */
    long liste[512];
    long n = lire_longs(root, "_NET_CLIENT_LIST", XA_WINDOW, liste, 512);
    Atom a_desk = A("_NET_WM_WINDOW_TYPE_DESKTOP");
    for (long i = 0; i < n; i++) {
        long types[16];
        long nt = lire_longs((Window)liste[i], "_NET_WM_WINDOW_TYPE", XA_ATOM, types, 16);
        for (long j = 0; j < nt; j++) {
            if ((Atom)types[j] == a_desk) {
                char low[64];
                size_t k = 0;
                for (; nom[k] && k + 1 < sizeof low; k++)
                    low[k] = (nom[k] >= 'A' && nom[k] <= 'Z') ? (char)(nom[k] + 32) : nom[k];
                low[k] = '\0';
                XClassHint *ch = XAllocClassHint();
                if (ch) {
                    ch->res_name = low;
                    ch->res_class = (char *)nom;
                    XSetClassHint(d, (Window)liste[i], ch);
                    XFree(ch);
                }
            }
        }
    }
}

static int erreur_x(Display *dd, XErrorEvent *e) { (void)dd; (void)e; return 0; }

int main(int argc, char **argv) {
    Window w;
    if (argc < 2 || !strcmp(argv[1], "--help") || !strcmp(argv[1], "-h")) {
        fprintf(argc < 2 ? stderr : stdout,
                "usage : linxos-ancrage gauche|droite|haut|bas|zone NOM [ID]|toujours-dessus [ID]|classe-bureau NOM|active|autres [ID]|toutes-fenetres|activer ID|envoyer-bureau ID N|zone-de [ID]\n");
        return argc < 2 ? 2 : 0;
    }
    if (!(d = XOpenDisplay(NULL))) return 1;
    XSetErrorHandler(erreur_x);               /* fenêtre fermée entre-temps : sans plantage */
    root = DefaultRootWindow(d);

    if (!strcmp(argv[1], "active")) { w = fenetre_active(); if (!w) return 1; printf("0x%lx\n", (unsigned long)w); }
    else if (!strcmp(argv[1], "autres")) autres(argc > 2 ? lire_id(argv[2]) : fenetre_active());
    else if (!strcmp(argv[1], "toutes-fenetres")) toutes_fenetres();
    else if (!strcmp(argv[1], "activer") && argc > 2) { w = lire_id(argv[2]); if (w) activer_fenetre(w); }
    else if (!strcmp(argv[1], "envoyer-bureau") && argc > 3) { w = lire_id(argv[2]); if (w) message(w, "_NET_WM_DESKTOP", atol(argv[3]), 2, 0, 0, 0); }
    else if (!strcmp(argv[1], "mosaique")) mosaique();
    else if (!strcmp(argv[1], "grille")) grille();
    else if (!strcmp(argv[1], "colonnes")) colonnes();
    else if (!strcmp(argv[1], "etat-bureau")) etat_bureau();
    else if (!strcmp(argv[1], "bureau") && argc > 2) message(root, "_NET_CURRENT_DESKTOP", atol(argv[2]), CurrentTime, 0, 0, 0);
    else if (!strcmp(argv[1], "bureau-courant")) { long b = 0; lire_longs(root, "_NET_CURRENT_DESKTOP", XA_CARDINAL, &b, 1); printf("%ld\n", b); }
    else if (!strcmp(argv[1], "reduire-autres")) reduire_autres();
    else if (!strcmp(argv[1], "classe-bureau") && argc > 2) classe_bureau(argv[2]);
    else {
        int i = (!strcmp(argv[1], "zone") || !strcmp(argv[1], "ecran")) ? 3 : 2;
        w = argc > i ? lire_id(argv[i]) : fenetre_active();
        if (!w || !est_normale(w)) { XCloseDisplay(d); return 1; }
        if (!strcmp(argv[1], "zone-de")) puts(zone_de(w));
        else if (!strcmp(argv[1], "focus")) mode_focus(w);
        else if (!strcmp(argv[1], "toujours-dessus")) toujours_dessus(w);
        else if (!strcmp(argv[1], "zone") && argc > 2) zone(w, argv[2]);
        else if (!strcmp(argv[1], "ecran") && argc > 2) ecran(w, argv[2]);
        else if (!strcmp(argv[1], "gauche") || !strcmp(argv[1], "droite") || !strcmp(argv[1], "haut") || !strcmp(argv[1], "bas"))
            fleche(w, argv[1]);
        else { XCloseDisplay(d); return 2; }
    }
    XSync(d, False);
    XCloseDisplay(d);
    return 0;
}
