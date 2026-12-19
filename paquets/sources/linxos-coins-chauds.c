/* Lynx OS : coins chauds configurables (Hot Corners) en C / Xlib pur.
 * Opt-in : ne tourne pas par défaut (0 Ko au repos). Une fois activé depuis le
 * Centre Expert ou « linxos-coins-chauds --activer », consomme < 400 Ko PSS.
 *
 * Configuration lisible : ~/.config/linxos/coins-chauds.conf
 *   haut-gauche=/usr/bin/linxos-activites
 *   haut-droite=/usr/bin/linxos-palette
 *   bas-gauche=
 *   bas-droite=
 *
 * Ignore automatiquement les fenêtres plein écran (jeux, MPV). Recharge sur SIGHUP.
 */
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define MARGE_COIN 4
#define MARGE_SORTIE 48
#define POLL_US 120000

static volatile sig_atomic_t arret = 0;
static volatile sig_atomic_t recharger = 1;
static char cmds[4][256];

static void sur_signal(int sig) {
    if (sig == SIGHUP) recharger = 1;
    else arret = 1;
}

static void charger_config(void) {
    memset(cmds, 0, sizeof cmds);
    snprintf(cmds[0], sizeof cmds[0], "/usr/bin/linxos-activites");
    snprintf(cmds[1], sizeof cmds[1], "/usr/bin/linxos-palette");

    const char *home = getenv("HOME");
    if (!home) return;
    char chemin[512];
    snprintf(chemin, sizeof chemin, "%s/.config/linxos/coins-chauds.conf", home);
    FILE *f = fopen(chemin, "r");
    if (!f) return;

    char ligne[512];
    while (fgets(ligne, sizeof ligne, f)) {
        char *p = ligne;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '#' || *p == '\n' || *p == '\0') continue;
        char *eq = strchr(p, '=');
        if (!eq) continue;
        *eq++ = '\0';
        size_t l = strlen(eq);
        while (l > 0 && (eq[l - 1] == '\n' || eq[l - 1] == '\r' || eq[l - 1] == ' ')) eq[--l] = '\0';
        if (!strcmp(eq, "aucun") || !strcmp(eq, "none")) eq[0] = '\0';

        int idx = -1;
        if (!strcmp(p, "haut-gauche")) idx = 0;
        else if (!strcmp(p, "haut-droite")) idx = 1;
        else if (!strcmp(p, "bas-gauche")) idx = 2;
        else if (!strcmp(p, "bas-droite")) idx = 3;
        if (idx >= 0) snprintf(cmds[idx], sizeof cmds[idx], "%s", eq);
    }
    fclose(f);
}

static int est_plein_ecran(Display *d, Window root, Atom a_active, Atom a_state, Atom a_fs) {
    Atom t;
    int fmt;
    unsigned long n = 0, reste = 0;
    unsigned char *data = NULL;
    Window active = None;
    if (XGetWindowProperty(d, root, a_active, 0, 1, False, XA_WINDOW, &t, &fmt, &n, &reste, &data) == Success && data) {
        if (n >= 1 && fmt == 32) active = *(Window *)data;
        XFree(data);
    }
    if (!active) return 0;

    data = NULL;
    int fs = 0;
    if (XGetWindowProperty(d, active, a_state, 0, 32, False, XA_ATOM, &t, &fmt, &n, &reste, &data) == Success && data) {
        Atom *atoms = (Atom *)data;
        for (unsigned long i = 0; i < n; i++) {
            if (atoms[i] == a_fs) { fs = 1; break; }
        }
        XFree(data);
    }
    return fs;
}

static void executer(const char *cmd) {
    if (!cmd || !*cmd) return;
    pid_t pid = fork();
    if (pid == 0) {
        setsid();
        pid_t p2 = fork();
        if (p2 == 0) {
            execl("/bin/sh", "sh", "-c", cmd, (char *)NULL);
            _exit(127);
        }
        _exit(0);
    } else if (pid > 0) {
        waitpid(pid, NULL, 0);
    }
}

static int erreur_x(Display *d, XErrorEvent *e) { (void)d; (void)e; return 0; }

int main(int argc, char **argv) {
    if (argc > 1 && (!strcmp(argv[1], "--help") || !strcmp(argv[1], "-h"))) {
        puts("linxos-coins-chauds : démon opt-in Xlib des coins chauds (< 400 Ko PSS)");
        return 0;
    }
    Display *d = XOpenDisplay(NULL);
    if (!d) return 1;
    XSetErrorHandler(erreur_x);
    signal(SIGTERM, sur_signal);
    signal(SIGINT, sur_signal);
    signal(SIGHUP, sur_signal);

    Window root = DefaultRootWindow(d);
    Atom a_active = XInternAtom(d, "_NET_ACTIVE_WINDOW", False);
    Atom a_state = XInternAtom(d, "_NET_WM_STATE", False);
    Atom a_fs = XInternAtom(d, "_NET_WM_STATE_FULLSCREEN", False);

    int arme = 1;
    int coin_maintenu = -1;
    int ticks = 0;

    while (!arret) {
        if (recharger) {
            recharger = 0;
            charger_config();
        }
        Window rr, cr;
        int rx = 0, ry = 0, wx = 0, wy = 0;
        unsigned int mask = 0;
        int sw = DisplayWidth(d, DefaultScreen(d));
        int sh = DisplayHeight(d, DefaultScreen(d));

        if (XQueryPointer(d, root, &rr, &cr, &rx, &ry, &wx, &wy, &mask)) {
            int coin = -1;
            if (rx <= MARGE_COIN && ry <= MARGE_COIN) coin = 0;
            else if (rx >= sw - 1 - MARGE_COIN && ry <= MARGE_COIN) coin = 1;
            else if (rx <= MARGE_COIN && ry >= sh - 1 - MARGE_COIN) coin = 2;
            else if (rx >= sw - 1 - MARGE_COIN && ry >= sh - 1 - MARGE_COIN) coin = 3;

            if (!arme) {
                int loin = (rx > MARGE_SORTIE && rx < sw - MARGE_SORTIE) ||
                           (ry > MARGE_SORTIE && ry < sh - MARGE_SORTIE);
                if (loin) arme = 1;
            } else if (coin >= 0 && cmds[coin][0] != '\0') {
                if (coin == coin_maintenu) {
                    ticks++;
                    if (ticks >= 2 && !est_plein_ecran(d, root, a_active, a_state, a_fs)) {
                        executer(cmds[coin]);
                        arme = 0;
                        coin_maintenu = -1;
                        ticks = 0;
                    }
                } else {
                    coin_maintenu = coin;
                    ticks = 1;
                }
            } else {
                coin_maintenu = -1;
                ticks = 0;
            }
        }
        usleep(POLL_US);
    }

    XCloseDisplay(d);
    return 0;
}
