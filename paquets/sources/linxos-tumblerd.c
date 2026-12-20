/*
 * linxos-tumblerd : enveloppe minimale (libc seule) autour de tumblerd.
 *
 * tumblerd conserve un délai d'inactivité fixe de 5 minutes (300 s) : sous
 * Windows 11, xfdesktop le réveille au démarrage uniquement pour GetSupported()
 * même avec show-thumbnails=false, retenant ~2,8 Mio inutilement.
 *
 * Ce lanceur démarre le vrai tumblerd et surveille son activité réelle
 * (temps CPU multi-threads + E/S /proc) : tant que Thunar demande des
 * vignettes il reste actif ; après 20 s d'inactivité complète (après 10 s
 * de grâce initiale), il arrête proprement tumblerd et libère 100 % de sa RAM.
 * D-Bus le réactive à la demande en ~20 ms dès que nécessaire.
 */
#define _POSIX_C_SOURCE 200809L
#include <dirent.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t g_stop = 0;

static void on_sig(int sig) {
    (void)sig;
    g_stop = 1;
}

static unsigned long long lire_activite(pid_t pid) {
    unsigned long long total = 0;
    char path[128];
    FILE *f;

    /* 1. Temps d'exécution exact (ns) sur tous les threads */
    snprintf(path, sizeof path, "/proc/%ld/task", (long)pid);
    DIR *d = opendir(path);
    if (d) {
        struct dirent *de;
        while ((de = readdir(d)) != NULL) {
            if (de->d_name[0] < '0' || de->d_name[0] > '9') continue;
            char sp[192];
            snprintf(sp, sizeof sp, "/proc/%ld/task/%s/schedstat", (long)pid, de->d_name);
            f = fopen(sp, "r");
            if (f) {
                unsigned long long ns = 0;
                if (fscanf(f, "%llu", &ns) == 1) total += ns;
                fclose(f);
            }
        }
        closedir(d);
    }

    /* 2. Compteurs d'E/S processus entier (couvre les messages D-Bus rapides) */
    snprintf(path, sizeof path, "/proc/%ld/io", (long)pid);
    f = fopen(path, "r");
    if (f) {
        char key[32];
        unsigned long long val = 0;
        while (fscanf(f, "%31[^:]: %llu\n", key, &val) == 2) {
            if (strcmp(key, "rchar") == 0 || strcmp(key, "wchar") == 0 ||
                strcmp(key, "syscr") == 0 || strcmp(key, "syscw") == 0) {
                total += val;
            }
        }
        fclose(f);
    }

    /* 3. Repli stat (utime + stime) si schedstat/io indisponibles */
    snprintf(path, sizeof path, "/proc/%ld/stat", (long)pid);
    f = fopen(path, "r");
    if (f) {
        char buf[512];
        size_t n = fread(buf, 1, sizeof buf - 1, f);
        fclose(f);
        buf[n] = '\0';
        char *rp = strrchr(buf, ')');
        if (rp) {
            unsigned long long ut = 0, st = 0;
            if (sscanf(rp + 2, "%*c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %llu %llu",
                       &ut, &st) == 2) {
                total += ut + st;
            }
        }
    }
    return total;
}

static int dormir_ou_fin(pid_t child, int secondes, int *out_rc) {
    for (int i = 0; i < secondes && !g_stop; i++) {
        int st = 0;
        pid_t r = waitpid(child, &st, WNOHANG);
        if (r == child) {
            *out_rc = WIFEXITED(st) ? WEXITSTATUS(st) : 0;
            return 1;
        }
        struct timespec ts = {1, 0};
        nanosleep(&ts, NULL);
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc > 1 && (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0)) {
        puts("Usage : linxos-tumblerd — enveloppe d'arrêt rapide (20 s d'inactivité) pour tumblerd");
        return 0;
    }

    const char *candidats[] = {
        "/usr/lib/x86_64-linux-gnu/tumbler-1/tumblerd",
        "/usr/libexec/tumblerd",
        "/usr/lib/tumbler-1/tumblerd",
        NULL
    };
    const char *reel = NULL;
    for (int i = 0; candidats[i]; i++) {
        if (access(candidats[i], X_OK) == 0) { reel = candidats[i]; break; }
    }
    if (!reel) return 127;

    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_sig;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);

    pid_t pid = fork();
    if (pid < 0) return 1;
    if (pid == 0) {
        signal(SIGTERM, SIG_DFL);
        signal(SIGINT, SIG_DFL);
        argv[0] = (char *)reel;
        execv(reel, argv);
        _exit(127);
    }

    int rc = 0;
    /* Grâce initiale : démarrage + éventuel GetSupported() / premières vignettes */
    if (dormir_ou_fin(pid, 10, &rc)) return rc;

    unsigned long long prev = lire_activite(pid);
    int inactif = 0;
    while (!g_stop) {
        if (dormir_ou_fin(pid, 10, &rc)) return rc;
        if (g_stop) break;
        unsigned long long cur = lire_activite(pid);
        if (cur != prev) {
            prev = cur;
            inactif = 0;
        } else {
            inactif++;
            if (inactif >= 2) break;
        }
    }

    kill(pid, SIGTERM);
    for (int i = 0; i < 30; i++) {
        int st = 0;
        if (waitpid(pid, &st, WNOHANG) == pid) return 0;
        struct timespec ts = {0, 100000000}; /* 100 ms */
        nanosleep(&ts, NULL);
    }
    kill(pid, SIGKILL);
    waitpid(pid, NULL, 0);
    return 0;
}
