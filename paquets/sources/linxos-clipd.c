/* Lynx OS : démon d'historique du presse-papiers ultra-léger (< 1 Mo PSS).
 * Xlib pure (sans GTK ni GLib), activé à la demande (opt-in) et stocké uniquement
 * en RAM (XDG_RUNTIME_DIR, mode 0600) : effacé automatiquement à l'extinction.
 *
 *   linxos-clipd                        démarre (remplace l'instance existante)
 *   kill -USR1 $(pgrep -x linxos-clipd) vide l'historique en mémoire et en RAM
 *   ~/.config/linxos/presse-papiers-max nombre maximal d'entrées (5..200, défaut 40)
 *   ~/.config/linxos/presse-papiers-pause si présent, suspend la capture
 */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <fcntl.h>
#include <malloc.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define MAX_TAILLE 65536
#define MAX_ENTREES_LIMITE 200
#define PERIODE_MS 600

static volatile sig_atomic_t flag_effacer = 0;
static volatile sig_atomic_t flag_arret = 0;

static void sur_usr1(int s) { (void)s; flag_effacer = 1; }
static void sur_term(int s) { (void)s; flag_arret = 1; }

static char *entrees[MAX_ENTREES_LIMITE];
static int nb_entrees = 0;
static int max_entrees = 40;
static char fichier_clips[512];
static char fichier_pause[512];

static int lire_max(void) {
    const char *h = getenv("HOME");
    if (!h) return 40;
    char p[512], b[32];
    snprintf(p, sizeof p, "%s/.config/linxos/presse-papiers-max", h);
    FILE *f = fopen(p, "r");
    if (!f) return 40;
    int v = 40;
    if (fgets(b, sizeof b, f)) v = atoi(b);
    fclose(f);
    if (v < 5) v = 5;
    if (v > MAX_ENTREES_LIMITE) v = MAX_ENTREES_LIMITE;
    return v;
}

static void vider_memoire(void) {
    for (int i = 0; i < nb_entrees; i++) {
        free(entrees[i]);
        entrees[i] = NULL;
    }
    nb_entrees = 0;
}

static void ecrire_fichier(void) {
    char tmp[544];
    snprintf(tmp, sizeof tmp, "%s.tmp", fichier_clips);
    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) return;
    FILE *f = fdopen(fd, "w");
    if (!f) { close(fd); unlink(tmp); return; }
    for (int i = 0; i < nb_entrees; i++) {
        for (const unsigned char *c = (const unsigned char *)entrees[i]; *c; c++) {
            if (*c == '\\') fputs("\\\\", f);
            else if (*c == '\n') fputs("\\n", f);
            else if (*c == '\t') fputs("\\t", f);
            else if (*c == '\r') continue;
            else fputc(*c, f);
        }
        fputc('\n', f);
    }
    fclose(f);
    rename(tmp, fichier_clips);
}

static int est_vide(const char *s, size_t n) {
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c != ' ' && c != '\t' && c != '\n' && c != '\r') return 0;
    }
    return 1;
}

static void ajouter(const char *data, size_t len) {
    if (len == 0 || len > MAX_TAILLE || memchr(data, '\0', len) || est_vide(data, len)) return;
    if (nb_entrees > 0 && strlen(entrees[0]) == len && !memcmp(entrees[0], data, len)) return;
    max_entrees = lire_max();
    /* Dédupliquer : si déjà présent, remonter en tête */
    for (int i = 1; i < nb_entrees; i++) {
        if (strlen(entrees[i]) == len && !memcmp(entrees[i], data, len)) {
            char *existant = entrees[i];
            memmove(&entrees[1], &entrees[0], (size_t)i * sizeof(char *));
            entrees[0] = existant;
            ecrire_fichier();
            return;
        }
    }
    char *copie = malloc(len + 1);
    if (!copie) return;
    memcpy(copie, data, len);
    copie[len] = '\0';
    if (nb_entrees >= max_entrees) {
        for (int i = max_entrees - 1; i < nb_entrees; i++) {
            free(entrees[i]);
            entrees[i] = NULL;
        }
        nb_entrees = max_entrees - 1;
    }
    if (nb_entrees > 0) memmove(&entrees[1], &entrees[0], (size_t)nb_entrees * sizeof(char *));
    entrees[0] = copie;
    nb_entrees++;
    ecrire_fichier();
}

static int erreur_x(Display *dd, XErrorEvent *e) { (void)dd; (void)e; return 0; }

int main(void) {
    const char *run = getenv("XDG_RUNTIME_DIR");
    const char *home = getenv("HOME");
    snprintf(fichier_clips, sizeof fichier_clips, "%s/linxos-clips-%lu",
             (run && *run) ? run : "/tmp", (unsigned long)getuid());
    snprintf(fichier_pause, sizeof fichier_pause, "%s/.config/linxos/presse-papiers-pause",
             home ? home : "");

    Display *d = XOpenDisplay(NULL);
    if (!d) return 1;
    XSetErrorHandler(erreur_x);
    int ecran = DefaultScreen(d);
    Window root = RootWindow(d, ecran);
    Window w = XCreateSimpleWindow(d, root, 0, 0, 1, 1, 0, 0, 0);

    char sel_nom[64];
    snprintf(sel_nom, sizeof sel_nom, "_LINXOS_CLIPD_S%d", ecran);
    Atom a_moi = XInternAtom(d, sel_nom, False);
    Atom a_clip = XInternAtom(d, "CLIPBOARD", False);
    Atom a_utf8 = XInternAtom(d, "UTF8_STRING", False);
    Atom a_text = XInternAtom(d, "TEXT", False);
    Atom a_prop = XInternAtom(d, "_LINXOS_CLIP_DATA", False);
    XSetSelectionOwner(d, a_moi, w, CurrentTime);
    XFlush(d);

    signal(SIGUSR1, sur_usr1);
    signal(SIGTERM, sur_term);
    signal(SIGINT, sur_term);

    max_entrees = lire_max();
    ecrire_fichier();
    malloc_trim(0);

    struct pollfd pf = {.fd = ConnectionNumber(d), .events = POLLIN};
    Window dernier_prop = None;
    int tics = 0;

    while (!flag_arret) {
        if (flag_effacer) {
            flag_effacer = 0;
            vider_memoire();
            ecrire_fichier();
            XSetSelectionOwner(d, a_clip, None, CurrentTime);
            XFlush(d);
            dernier_prop = None;
            tics = 0;
            malloc_trim(0);
            poll(&pf, 1, PERIODE_MS);
            continue;
        }
        while (XPending(d)) {
            XEvent e;
            XNextEvent(d, &e);
            if (e.type == SelectionClear && e.xselectionclear.selection == a_moi) {
                flag_arret = 1;
                break;
            }
            if (e.type == SelectionNotify) {
                if (e.xselection.property == None && e.xselection.target == a_utf8) {
                    XConvertSelection(d, a_clip, XA_STRING, a_prop, w, CurrentTime);
                    XFlush(d);
                } else if (e.xselection.property != None) {
                    Atom t; int fmt; unsigned long n = 0, reste = 0; unsigned char *p = NULL;
                    if (XGetWindowProperty(d, w, a_prop, 0, MAX_TAILLE / 4, True, AnyPropertyType,
                                           &t, &fmt, &n, &reste, &p) == Success && p) {
                        if (fmt == 8 && reste == 0 && (t == a_utf8 || t == XA_STRING || t == a_text)) {
                            ajouter((const char *)p, (size_t)n);
                        }
                        XFree(p);
                    }
                }
            }
        }
        if (flag_arret) break;
        if (access(fichier_pause, F_OK) != 0) {
            Window prop = XGetSelectionOwner(d, a_clip);
            if (prop != None && prop != w && (prop != dernier_prop || ++tics >= 2)) {
                dernier_prop = prop;
                tics = 0;
                XConvertSelection(d, a_clip, a_utf8, a_prop, w, CurrentTime);
                XFlush(d);
            }
        }
        if (!XPending(d)) poll(&pf, 1, PERIODE_MS);
    }

    vider_memoire();
    XDestroyWindow(d, w);
    XCloseDisplay(d);
    return 0;
}
