/*
 * linxos-tumblerd : enveloppe minimale (libc seule) autour de tumblerd.
 *
 * tumblerd conserve un délai d'inactivité fixe de 5 minutes (300 s) : sous
 * Windows 11, xfdesktop le réveille au démarrage uniquement pour GetSupported()
 * même avec show-thumbnails=false, retenant ~2,8 Mio inutilement.
 *
 * Ce lanceur démarre le vrai tumblerd et mesure son travail réel sur chaque
 * fenêtre de 8 s (CPU multi-threads en ns + octets écrits dans /proc/<pid>/io) :
 * les micro-réveils internes GLib/D-Bus (< 3 ms, < 1 Ko écrits) sont ignorés ;
 * tant que Thunar génère des vignettes il reste actif ; après 16 s sans travail
 * (après 8 s de grâce initiale = 24 s), il arrête proprement tumblerd et libère
 * 100 % de sa RAM. D-Bus le réactive à la demande en ~20 ms dès que nécessaire.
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

typedef struct {
    unsigned long long cpu_ns;
    unsigned long long wchar_bytes;
    unsigned long long jiffies;
    int has_sched;
    int has_io;
} Activite;

static Activite lire_activite(pid_t pid) {
    Activite a;
    memset(&a, 0, sizeof a);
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
                if (fscanf(f, "%llu", &ns) == 1) {
                    a.cpu_ns += ns;
                    a.has_sched = 1;
                }
                fclose(f);
            }
        }
        closedir(d);
    }

    /* 2. Octets écrits (création d'une vignette PNG >= 2-4 Ko) */
    snprintf(path, sizeof path, "/proc/%ld/io", (long)pid);
    f = fopen(path, "r");
    if (f) {
        char key[32];
        unsigned long long val = 0;
        while (fscanf(f, "%31[^:]: %llu\n", key, &val) == 2) {
            if (strcmp(key, "wchar") == 0) {
                a.wchar_bytes = val;
                a.has_io = 1;
            }
        }
        fclose(f);
    }

    /* 3. Repli stat (utime + stime en jiffies) si schedstat indisponible */
    if (!a.has_sched) {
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
                    a.jiffies = ut + st;
                }
            }
        }
    }
    return a;
}

static int est_actif(Activite prev, Activite cur) {
    if (cur.has_io && cur.wchar_bytes > prev.wchar_bytes &&
        (cur.wchar_bytes - prev.wchar_bytes) >= 1024ULL) {
        return 1;
    }
    if (cur.has_sched) {
        if (cur.cpu_ns > prev.cpu_ns && (cur.cpu_ns - prev.cpu_ns) >= 3000000ULL) {
            return 1; /* >= 3 ms de CPU sur la fenêtre de 8 s */
        }
        return 0;
    }
    return (cur.jiffies > prev.jiffies && (cur.jiffies - prev.jiffies) >= 2ULL);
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
        puts("Usage : linxos-tumblerd — enveloppe d'arrêt rapide (16 s d'inactivité) pour tumblerd");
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
        /* Évite que tumblerd ne réveille gvfs-udisks2/mtp au démarrage (Thunar garde GVfs complet) */
        setenv("GIO_USE_VOLUME_MONITOR", "unix", 1);
        argv[0] = (char *)reel;
        execv(reel, argv);
        _exit(127);
    }

    int rc = 0;
    /* Grâce initiale : démarrage + éventuel GetSupported() / premières vignettes */
    if (dormir_ou_fin(pid, 8, &rc)) return rc;

    Activite prev = lire_activite(pid);
    int inactif = 0;
    while (!g_stop) {
        if (dormir_ou_fin(pid, 8, &rc)) return rc;
        if (g_stop) break;
        Activite cur = lire_activite(pid);
        if (est_actif(prev, cur)) {
            inactif = 0;
        } else {
            inactif++;
            if (inactif >= 2) break;
        }
        prev = cur;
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
