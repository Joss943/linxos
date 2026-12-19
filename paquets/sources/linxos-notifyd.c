/* Lynx OS : démon de notifications Freedesktop 1.2 léger, lancé à la demande.
 * Sans GTK, Pango ni HarfBuzz (GIO D-Bus + Xlib + Cairo seul) ; la connexion X11
 * n'est ouverte que lorsqu'une bulle est affichée, et le démon quitte proprement
 * après 15 s d'inactivité (0 Mo de RAM au repos).
 *
 * Compatible avec notify-send, gdbus, linxos-notifications (journal ~/.cache/xfce4/notifyd/log)
 * et le mode Ne pas déranger (~/.config/linxos/ne-pas-deranger).
 */
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/Xrandr.h>
#include <X11/extensions/shape.h>
#include <cairo.h>
#include <cairo-xlib.h>
#include <fcntl.h>
#include <gio/gio.h>
#include <glib-unix.h>
#include <malloc.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define MAX_TOASTS 4
#define LARGEUR 356
#define RAYON 12.0
#define INACTIVITE_SEC 15
#define JOURNAL_MAX_OCTETS (160 * 1024)

static const gchar INTROSPECTION_XML[] =
    "<node>"
    "  <interface name='org.freedesktop.Notifications'>"
    "    <method name='GetCapabilities'>"
    "      <arg type='as' name='capabilities' direction='out'/>"
    "    </method>"
    "    <method name='Notify'>"
    "      <arg type='s' name='app_name' direction='in'/>"
    "      <arg type='u' name='replaces_id' direction='in'/>"
    "      <arg type='s' name='app_icon' direction='in'/>"
    "      <arg type='s' name='summary' direction='in'/>"
    "      <arg type='s' name='body' direction='in'/>"
    "      <arg type='as' name='actions' direction='in'/>"
    "      <arg type='a{sv}' name='hints' direction='in'/>"
    "      <arg type='i' name='expire_timeout' direction='in'/>"
    "      <arg type='u' name='id' direction='out'/>"
    "    </method>"
    "    <method name='CloseNotification'>"
    "      <arg type='u' name='id' direction='in'/>"
    "    </method>"
    "    <method name='GetServerInformation'>"
    "      <arg type='s' name='name' direction='out'/>"
    "      <arg type='s' name='vendor' direction='out'/>"
    "      <arg type='s' name='version' direction='out'/>"
    "      <arg type='s' name='spec_version' direction='out'/>"
    "    </method>"
    "    <signal name='NotificationClosed'>"
    "      <arg type='u' name='id'/>"
    "      <arg type='u' name='reason'/>"
    "    </signal>"
    "    <signal name='ActionInvoked'>"
    "      <arg type='u' name='id'/>"
    "      <arg type='s' name='action_key'/>"
    "    </signal>"
    "  </interface>"
    "</node>";

typedef struct {
    guint32 id;
    Window win;
    int x, y, w, h;
    int urgence;
    char app[64];
    char titre[160];
    char ligne1[160];
    char ligne2[160];
    guint timer_id;
} Toast;

static GMainLoop *boucle = NULL;
static GDBusConnection *connexion = NULL;
static GDBusNodeInfo *noeud_info = NULL;
static guint objet_id = 0;
static guint nom_id = 0;
static guint timer_inactivite = 0;
static guint32 prochain_id = 1;

static Display *dpy = NULL;
static int ecran = 0;
static guint x11_watch = 0;
static Toast toasts[MAX_TOASTS];
static int nb_toasts = 0;

static int erreur_x(Display *d, XErrorEvent *e) {
    (void)d;
    (void)e;
    return 0;
}

/* ------------------------------------------------------------ lecture état */
static void lire_petit(const char *chemin, char *buf, size_t n) {
    buf[0] = '\0';
    FILE *f = fopen(chemin, "r");
    if (!f) return;
    if (fgets(buf, (int)n, f)) {
        size_t l = strlen(buf);
        while (l > 0 && (buf[l - 1] == '\n' || buf[l - 1] == '\r')) buf[--l] = '\0';
    }
    fclose(f);
}

static void interface_courante(char *iface, size_t n, int *clair) {
    const char *home = g_get_home_dir();
    char p[512], var[32];
    snprintf(p, sizeof p, "%s/.config/linxos/interface", home);
    lire_petit(p, iface, n);
    if (!iface[0]) snprintf(iface, n, "expert");
    snprintf(p, sizeof p, "%s/.config/linxos/variante-appliquee", home);
    lire_petit(p, var, sizeof var);
    if (!strcmp(iface, "expert")) *clair = 0;
    else if (!strcmp(var, "sombre")) *clair = 0;
    else *clair = 1;
}

static int est_ne_pas_deranger(void) {
    const char *home = g_get_home_dir();
    char p[512];
    snprintf(p, sizeof p, "%s/.config/linxos/ne-pas-deranger", home);
    if (access(p, F_OK) == 0) return 1;
    snprintf(p, sizeof p, "%s/.config/xfce4/xfconf/xfce-perchannel-xml/xfce4-notifyd.xml", home);
    FILE *f = fopen(p, "r");
    if (!f) return 0;
    char l[256];
    int dnd = 0;
    while (fgets(l, sizeof l, f)) {
        if (strstr(l, "do-not-disturb") && strstr(l, "value=\"true\"")) {
            dnd = 1;
            break;
        }
    }
    fclose(f);
    return dnd;
}

/* ------------------------------------------------------------ texte / journal */
static void nettoyer_texte(const char *src, char *dst, size_t max, int garder_balises) {
    size_t j = 0;
    int dans_balise = 0;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    const unsigned char *s = (const unsigned char *)src;
    for (; *s && j + 1 < max; s++) {
        if (!garder_balises && *s == '<') {
            dans_balise = 1;
            continue;
        }
        if (dans_balise) {
            if (*s == '>') dans_balise = 0;
            continue;
        }
        if (*s == '\r' || *s == '\n' || *s == '\t') {
            if (j > 0 && dst[j - 1] != ' ') dst[j++] = ' ';
        } else if (*s >= 32) {
            dst[j++] = (char)*s;
        }
    }
    while (j > 0 && dst[j - 1] == ' ') j--;
    /* Si tronqué en milieu de caractère UTF-8 multi-octets, reculer au début de la séquence */
    if (*s != '\0' && j > 0 && ((unsigned char)dst[j - 1] & 0x80) != 0) {
        size_t k = j;
        while (k > 0 && ((unsigned char)dst[k - 1] & 0xC0) == 0x80) k--;
        if (k > 0) {
            unsigned char lead = (unsigned char)dst[k - 1];
            size_t attendu = ((lead & 0xE0) == 0xC0) ? 2
                           : ((lead & 0xF0) == 0xE0) ? 3
                           : ((lead & 0xF8) == 0xF0) ? 4 : 1;
            if (j - (k - 1) < attendu) j = k - 1;
        }
    }
    dst[j] = '\0';
}

static void tronquer_cairo(cairo_t *cr, const char *src, double max_w, char *out, size_t n) {
    if (!src || !*src) {
        out[0] = '\0';
        return;
    }
    snprintf(out, n, "%s", src);
    cairo_text_extents_t ext;
    cairo_text_extents(cr, out, &ext);
    if (ext.x_advance <= max_w) return;
    size_t len = strlen(out);
    while (len > 4) {
        len--;
        while (len > 0 && ((unsigned char)out[len] & 0xC0) == 0x80) len--;
        if (len + 4 >= n) continue;
        memcpy(out + len, "\xe2\x80\xa6", 4);
        cairo_text_extents(cr, out, &ext);
        if (ext.x_advance <= max_w) return;
    }
    out[0] = '\0';
}

static void decouper_corps(const char *corps, char *l1, size_t n1, char *l2, size_t n2) {
    char propre[320];
    nettoyer_texte(corps, propre, sizeof propre, 0);
    l1[0] = '\0';
    l2[0] = '\0';
    if (!propre[0]) return;
    size_t len = strlen(propre);
    if (len <= 44) {
        snprintf(l1, n1, "%s", propre);
        return;
    }
    size_t coupe = 44;
    while (coupe > 24 && propre[coupe] != ' ') coupe--;
    if (propre[coupe] != ' ') {
        coupe = 44;
        while (coupe > 0 && ((unsigned char)propre[coupe] & 0xC0) == 0x80) coupe--;
    }
    size_t c1 = coupe < n1 - 1 ? coupe : n1 - 1;
    memcpy(l1, propre, c1);
    l1[c1] = '\0';
    const char *suite = propre + coupe;
    while (*suite == ' ') suite++;
    snprintf(l2, n2, "%s", suite);
}

static void journaliser(const char *app, const char *summary, const char *body, int timeout) {
    const char *cache = g_get_user_cache_dir();
    char dir1[512], dir2[512], path[544];
    snprintf(dir1, sizeof dir1, "%s/xfce4", cache);
    snprintf(dir2, sizeof dir2, "%s/xfce4/notifyd", cache);
    snprintf(path, sizeof path, "%s/log", dir2);
    mkdir(dir1, 0700);
    mkdir(dir2, 0700);

    struct stat st;
    int flags = O_WRONLY | O_CREAT | O_APPEND;
    if (stat(path, &st) == 0 && st.st_size > JOURNAL_MAX_OCTETS) {
        flags = O_WRONLY | O_CREAT | O_TRUNC;
    }
    int fd = open(path, flags, 0600);
    if (fd < 0) return;
    FILE *f = fdopen(fd, "a");
    if (!f) {
        close(fd);
        return;
    }
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    char ts[32], a[80], s[180], b[260];
    strftime(ts, sizeof ts, "%Y-%m-%dT%H:%M:%S", &tm);
    nettoyer_texte(app && *app ? app : "Système", a, sizeof a, 1);
    nettoyer_texte(summary, s, sizeof s, 0);
    nettoyer_texte(body, b, sizeof b, 0);
    fprintf(f, "[%s]\napp_name=%s\nsummary=%s\nbody=%s\nexpire-timeout=%d\n\n",
            ts, a, s, b, timeout);
    fclose(f);
}

/* ------------------------------------------------------------ cycle de vie */
static gboolean sur_inactivite(gpointer data) {
    (void)data;
    timer_inactivite = 0;
    if (nb_toasts == 0 && boucle) g_main_loop_quit(boucle);
    return G_SOURCE_REMOVE;
}

static void armer_inactivite(void) {
    if (timer_inactivite) {
        g_source_remove(timer_inactivite);
        timer_inactivite = 0;
    }
    if (nb_toasts == 0) {
        timer_inactivite = g_timeout_add_seconds(INACTIVITE_SEC, sur_inactivite, NULL);
    }
}

static void emettre_fermee(guint32 id, guint32 raison) {
    if (!connexion) return;
    g_dbus_connection_emit_signal(connexion, NULL, "/org/freedesktop/Notifications",
                                  "org.freedesktop.Notifications", "NotificationClosed",
                                  g_variant_new("(uu)", id, raison), NULL);
}

/* ------------------------------------------------------------ rendu X11/Cairo */
static void geom_ecran(int *ox, int *oy, int *ow, int *oh) {
    *ox = 0;
    *oy = 0;
    *ow = DisplayWidth(dpy, ecran);
    *oh = DisplayHeight(dpy, ecran);
    Window root = RootWindow(dpy, ecran);
    XRRScreenResources *res = XRRGetScreenResourcesCurrent(dpy, root);
    if (!res) return;
    RROutput prim = XRRGetOutputPrimary(dpy, root);
    for (int i = 0; i < res->noutput; i++) {
        if (prim && res->outputs[i] != prim) continue;
        XRROutputInfo *oi = XRRGetOutputInfo(dpy, res, res->outputs[i]);
        if (oi && oi->crtc) {
            XRRCrtcInfo *ci = XRRGetCrtcInfo(dpy, res, oi->crtc);
            if (ci && ci->width > 0 && ci->height > 0) {
                *ox = ci->x;
                *oy = ci->y;
                *ow = (int)ci->width;
                *oh = (int)ci->height;
                XRRFreeCrtcInfo(ci);
                XRRFreeOutputInfo(oi);
                break;
            }
            if (ci) XRRFreeCrtcInfo(ci);
        }
        if (oi) XRRFreeOutputInfo(oi);
        if (prim) break;
    }
    XRRFreeScreenResources(res);
}

static void chemin_arrondi(cairo_t *cr, double x, double y, double w, double h, double r) {
    double d = M_PI / 180.0;
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -90 * d, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, 90 * d);
    cairo_arc(cr, x + r, y + h - r, r, 90 * d, 180 * d);
    cairo_arc(cr, x + r, y + r, r, 180 * d, 270 * d);
    cairo_close_path(cr);
}

static void forme_arrondie(Window win, int w, int h) {
    Pixmap mask = XCreatePixmap(dpy, win, (unsigned)w, (unsigned)h, 1);
    if (!mask) return;
    cairo_surface_t *ms = cairo_xlib_surface_create_for_bitmap(
        dpy, mask, ScreenOfDisplay(dpy, ecran), w, h);
    cairo_t *mc = cairo_create(ms);
    cairo_set_operator(mc, CAIRO_OPERATOR_CLEAR);
    cairo_paint(mc);
    cairo_set_operator(mc, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_rgba(mc, 1, 1, 1, 1);
    chemin_arrondi(mc, 0, 0, w, h, RAYON);
    cairo_fill(mc);
    cairo_destroy(mc);
    cairo_surface_destroy(ms);
    XShapeCombineMask(dpy, win, ShapeBounding, 0, 0, mask, ShapeSet);
    XFreePixmap(dpy, mask);
}

static void dessiner_toast(const Toast *t) {
    if (!dpy || !t->win) return;
    char iface[32];
    int clair = 0;
    interface_courante(iface, sizeof iface, &clair);

    cairo_surface_t *surf = cairo_xlib_surface_create(
        dpy, t->win, DefaultVisual(dpy, ecran), t->w, t->h);
    cairo_t *cr = cairo_create(surf);

    /* Fond */
    if (clair) cairo_set_source_rgb(cr, 0.96, 0.96, 0.975);
    else cairo_set_source_rgb(cr, 0.118, 0.118, 0.15);
    cairo_paint(cr);

    /* Liseré d'accent à gauche */
    if (t->urgence == 2) cairo_set_source_rgb(cr, 0.88, 0.30, 0.30);
    else if (clair) cairo_set_source_rgb(cr, 0.0, 0.404, 0.753);
    else cairo_set_source_rgb(cr, 0.30, 0.55, 1.0);
    cairo_rectangle(cr, 0, 0, 4, t->h);
    cairo_fill(cr);

    /* Bordure fine */
    if (clair) cairo_set_source_rgba(cr, 0, 0, 0, 0.16);
    else cairo_set_source_rgba(cr, 1, 1, 1, 0.16);
    cairo_set_line_width(cr, 1.0);
    chemin_arrondi(cr, 0.5, 0.5, t->w - 1.0, t->h - 1.0, RAYON);
    cairo_stroke(cr);

    double tx = 16.0;
    double max_w = t->w - 30.0;
    char buf[180];

    /* Nom de l'application */
    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 10.5);
    if (clair) cairo_set_source_rgb(cr, 0.42, 0.42, 0.48);
    else cairo_set_source_rgb(cr, 0.62, 0.62, 0.70);
    tronquer_cairo(cr, t->app, max_w, buf, sizeof buf);
    cairo_move_to(cr, tx, 21.0);
    cairo_show_text(cr, buf);

    /* Titre */
    cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 13.0);
    if (clair) cairo_set_source_rgb(cr, 0.10, 0.10, 0.13);
    else cairo_set_source_rgb(cr, 0.96, 0.96, 0.98);
    tronquer_cairo(cr, t->titre, max_w, buf, sizeof buf);
    cairo_move_to(cr, tx, 41.0);
    cairo_show_text(cr, buf);

    /* Corps (1 ou 2 lignes) */
    if (t->ligne1[0]) {
        cairo_select_font_face(cr, "Inter", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(cr, 11.5);
        if (clair) cairo_set_source_rgb(cr, 0.28, 0.28, 0.34);
        else cairo_set_source_rgb(cr, 0.78, 0.78, 0.84);
        tronquer_cairo(cr, t->ligne1, max_w, buf, sizeof buf);
        cairo_move_to(cr, tx, 61.0);
        cairo_show_text(cr, buf);
        if (t->ligne2[0]) {
            tronquer_cairo(cr, t->ligne2, max_w, buf, sizeof buf);
            cairo_move_to(cr, tx, 78.0);
            cairo_show_text(cr, buf);
        }
    }

    cairo_destroy(cr);
    cairo_surface_destroy(surf);
    XFlush(dpy);
}

static void replacer_toasts(void) {
    if (!dpy || nb_toasts == 0) return;
    char iface[32];
    int clair = 0;
    interface_courante(iface, sizeof iface, &clair);
    int ox, oy, ow, oh;
    geom_ecran(&ox, &oy, &ow, &oh);
    int en_bas = !strcmp(iface, "windows");
    int decal = 0;
    for (int i = 0; i < nb_toasts; i++) {
        int x = ox + ow - toasts[i].w - 16;
        int y = en_bas ? (oy + oh - 60 - toasts[i].h - decal) : (oy + 42 + decal);
        toasts[i].x = x;
        toasts[i].y = y;
        if (toasts[i].win) XMoveWindow(dpy, toasts[i].win, x, y);
        decal += toasts[i].h + 10;
    }
    XFlush(dpy);
}

static void fermer_x11_si_vide(void) {
    if (nb_toasts > 0) return;
    if (x11_watch) {
        g_source_remove(x11_watch);
        x11_watch = 0;
    }
    if (dpy) {
        XCloseDisplay(dpy);
        dpy = NULL;
    }
    malloc_trim(0);
    armer_inactivite();
}

static void fermer_toast_index(int idx, guint32 raison) {
    if (idx < 0 || idx >= nb_toasts) return;
    guint32 id = toasts[idx].id;
    if (toasts[idx].timer_id) g_source_remove(toasts[idx].timer_id);
    if (dpy && toasts[idx].win) {
        XDestroyWindow(dpy, toasts[idx].win);
        XFlush(dpy);
    }
    for (int i = idx; i + 1 < nb_toasts; i++) toasts[i] = toasts[i + 1];
    nb_toasts--;
    replacer_toasts();
    emettre_fermee(id, raison);
    fermer_x11_si_vide();
}

static gboolean sur_expiration(gpointer data) {
    guint32 id = GPOINTER_TO_UINT(data);
    for (int i = 0; i < nb_toasts; i++) {
        if (toasts[i].id == id) {
            toasts[i].timer_id = 0;
            fermer_toast_index(i, 1);
            break;
        }
    }
    return G_SOURCE_REMOVE;
}

static gboolean sur_x11(GIOChannel *ch, GIOCondition cond, gpointer data) {
    (void)ch;
    (void)cond;
    (void)data;
    if (!dpy) return G_SOURCE_REMOVE;
    while (XPending(dpy)) {
        XEvent ev;
        XNextEvent(dpy, &ev);
        if (ev.type == Expose && ev.xexpose.count == 0) {
            for (int i = 0; i < nb_toasts; i++) {
                if (toasts[i].win == ev.xexpose.window) dessiner_toast(&toasts[i]);
            }
        } else if (ev.type == ButtonPress) {
            for (int i = 0; i < nb_toasts; i++) {
                if (toasts[i].win == ev.xbutton.window) {
                    fermer_toast_index(i, 2);
                    break;
                }
            }
        }
    }
    return G_SOURCE_CONTINUE;
}

static int ouvrir_x11(void) {
    if (dpy) return 1;
    dpy = XOpenDisplay(NULL);
    if (!dpy) return 0;
    XSetErrorHandler(erreur_x);
    ecran = DefaultScreen(dpy);
    GIOChannel *ch = g_io_channel_unix_new(ConnectionNumber(dpy));
    x11_watch = g_io_add_watch(ch, G_IO_IN, sur_x11, NULL);
    g_io_channel_unref(ch);
    return 1;
}

static void afficher_toast(guint32 id, const char *app, const char *summary,
                           const char *body, int urgence, int timeout_ms) {
    if (!ouvrir_x11()) return;
    if (timer_inactivite) {
        g_source_remove(timer_inactivite);
        timer_inactivite = 0;
    }

    int idx = -1;
    for (int i = 0; i < nb_toasts; i++) {
        if (toasts[i].id == id) {
            idx = i;
            break;
        }
    }
    if (idx < 0) {
        if (nb_toasts >= MAX_TOASTS) fermer_toast_index(0, 1);
        idx = nb_toasts++;
        memset(&toasts[idx], 0, sizeof(Toast));
    } else if (toasts[idx].timer_id) {
        g_source_remove(toasts[idx].timer_id);
        toasts[idx].timer_id = 0;
    }

    Toast *t = &toasts[idx];
    t->id = id;
    t->urgence = urgence;
    t->w = LARGEUR;
    nettoyer_texte(app && *app ? app : "Lynx OS", t->app, sizeof t->app, 1);
    nettoyer_texte(summary && *summary ? summary : "Notification", t->titre, sizeof t->titre, 0);
    decouper_corps(body, t->ligne1, sizeof t->ligne1, t->ligne2, sizeof t->ligne2);
    t->h = t->ligne2[0] ? 94 : (t->ligne1[0] ? 78 : 58);

    if (!t->win) {
        XSetWindowAttributes attr;
        memset(&attr, 0, sizeof attr);
        attr.override_redirect = True;
        attr.event_mask = ExposureMask | ButtonPressMask;
        t->win = XCreateWindow(dpy, RootWindow(dpy, ecran), 0, 0,
                               (unsigned)t->w, (unsigned)t->h, 0,
                               CopyFromParent, InputOutput, CopyFromParent,
                               CWOverrideRedirect | CWEventMask, &attr);
        Atom a_type = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE", False);
        Atom a_notif = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_NOTIFICATION", False);
        XChangeProperty(dpy, t->win, a_type, XA_ATOM, 32, PropModeReplace,
                        (unsigned char *)&a_notif, 1);
        XClassHint ch = {"linxos-notifyd", "Linxos-notifyd"};
        XSetClassHint(dpy, t->win, &ch);
        forme_arrondie(t->win, t->w, t->h);
        replacer_toasts();
        XMapRaised(dpy, t->win);
    } else {
        XResizeWindow(dpy, t->win, (unsigned)t->w, (unsigned)t->h);
        forme_arrondie(t->win, t->w, t->h);
        replacer_toasts();
    }
    dessiner_toast(t);

    if (timeout_ms <= 0) timeout_ms = (urgence == 2) ? 9000 : 5000;
    if (timeout_ms < 1500) timeout_ms = 1500;
    if (timeout_ms > 15000) timeout_ms = 15000;
    t->timer_id = g_timeout_add((guint)timeout_ms, sur_expiration, GUINT_TO_POINTER(id));
}

/* ------------------------------------------------------------ D-Bus */
static void sur_appel_methode(GDBusConnection *conn, const gchar *sender,
                              const gchar *object_path, const gchar *interface_name,
                              const gchar *method_name, GVariant *parameters,
                              GDBusMethodInvocation *invocation, gpointer user_data) {
    (void)conn;
    (void)sender;
    (void)object_path;
    (void)interface_name;
    (void)user_data;

    if (!g_strcmp0(method_name, "GetCapabilities")) {
        const gchar *caps[] = {"body", "persistence", NULL};
        g_dbus_method_invocation_return_value(invocation, g_variant_new("(^as)", caps));
        armer_inactivite();
    } else if (!g_strcmp0(method_name, "GetServerInformation")) {
        g_dbus_method_invocation_return_value(
            invocation, g_variant_new("(ssss)", "linxos-notifyd", "Lynx OS", "1.0", "1.2"));
        armer_inactivite();
    } else if (!g_strcmp0(method_name, "CloseNotification")) {
        guint32 id = 0;
        g_variant_get(parameters, "(u)", &id);
        for (int i = 0; i < nb_toasts; i++) {
            if (toasts[i].id == id) {
                fermer_toast_index(i, 3);
                break;
            }
        }
        g_dbus_method_invocation_return_value(invocation, NULL);
    } else if (!g_strcmp0(method_name, "Notify")) {
        const gchar *app = NULL, *icon = NULL, *summary = NULL, *body = NULL;
        guint32 replaces_id = 0;
        gint32 timeout = -1;
        GVariant *actions = NULL, *hints = NULL;
        g_variant_get(parameters, "(&su&s&s&s@as@a{sv}i)",
                      &app, &replaces_id, &icon, &summary, &body, &actions, &hints, &timeout);
        (void)icon;
        gboolean transient = FALSE;
        guchar urgence = 1;
        if (hints) {
            g_variant_lookup(hints, "transient", "b", &transient);
            g_variant_lookup(hints, "urgency", "y", &urgence);
        }
        guint32 id = replaces_id ? replaces_id : prochain_id++;
        if (prochain_id == 0) prochain_id = 1;

        if (!transient) journaliser(app, summary, body, timeout);
        if (!est_ne_pas_deranger() || urgence == 2) {
            afficher_toast(id, app, summary, body, (int)urgence, timeout);
        } else {
            armer_inactivite();
        }
        if (actions) g_variant_unref(actions);
        if (hints) g_variant_unref(hints);
        g_dbus_method_invocation_return_value(invocation, g_variant_new("(u)", id));
    } else {
        g_dbus_method_invocation_return_error(invocation, G_DBUS_ERROR,
                                              G_DBUS_ERROR_UNKNOWN_METHOD, "Méthode inconnue");
    }
}

static const GDBusInterfaceVTable VTABLE = {sur_appel_methode, NULL, NULL, {0}};

static void sur_bus_acquis(GDBusConnection *conn, const gchar *name, gpointer data) {
    (void)name;
    (void)data;
    connexion = conn;
    GError *err = NULL;
    objet_id = g_dbus_connection_register_object(
        conn, "/org/freedesktop/Notifications", noeud_info->interfaces[0],
        &VTABLE, NULL, NULL, &err);
    if (err) {
        g_error_free(err);
        g_main_loop_quit(boucle);
        return;
    }
    malloc_trim(0);
    armer_inactivite();
}

static void sur_nom_perdu(GDBusConnection *conn, const gchar *name, gpointer data) {
    (void)conn;
    (void)name;
    (void)data;
    if (boucle) g_main_loop_quit(boucle);
}

static gboolean sur_signal(gpointer data) {
    (void)data;
    if (boucle) g_main_loop_quit(boucle);
    return G_SOURCE_REMOVE;
}

int main(void) {
    GError *err = NULL;
    noeud_info = g_dbus_node_info_new_for_xml(INTROSPECTION_XML, &err);
    if (!noeud_info) {
        if (err) g_error_free(err);
        return 1;
    }
    boucle = g_main_loop_new(NULL, FALSE);
    g_unix_signal_add(SIGTERM, sur_signal, NULL);
    g_unix_signal_add(SIGINT, sur_signal, NULL);

    nom_id = g_bus_own_name(
        G_BUS_TYPE_SESSION, "org.freedesktop.Notifications",
        G_BUS_NAME_OWNER_FLAGS_ALLOW_REPLACEMENT,
        sur_bus_acquis, NULL, sur_nom_perdu, NULL, NULL);

    g_main_loop_run(boucle);

    while (nb_toasts > 0) fermer_toast_index(0, 3);
    if (timer_inactivite) g_source_remove(timer_inactivite);
    if (objet_id && connexion) g_dbus_connection_unregister_object(connexion, objet_id);
    if (nom_id) g_bus_unown_name(nom_id);
    if (noeud_info) g_dbus_node_info_unref(noeud_info);
    g_main_loop_unref(boucle);
    return 0;
}
