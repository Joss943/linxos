/* Lynx OS : Historique du presse-papiers & Sélecteur d'émojis natif C / GTK3.
 *
 * Unifie Win+V (Presse-papiers RAM uniquement) et Win+. (Émojis & Symboles) dans
 * une seule carte flottante native sans coins noirs (RGBA + Cairo), fidèle au
 * thème actif (Windows 11 Fluent clair/sombre, macOS Tahoe clair/sombre, Expert
 * Qogir-Dark, Lite).
 *
 *   linxos-clip [--clips|--emojis] [--filtre TEXTE]
 *
 * Zéro processus résident (0 Kio au repos), zéro Python, GDK_GL=disable.
 * Confidentialité : historique et épingles stockés uniquement en RAM (tmpfs
 * XDG_RUNTIME_DIR, mode 0600) et effacés automatiquement à l'arrêt.
 */
#define _GNU_SOURCE
#include <ctype.h>
#include <fcntl.h>
#include <gdk/gdkkeysyms.h>
#include <gtk/gtk.h>
#include <locale.h>
#include <malloc.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define MAX_CLIPS 200
#define MAX_PINS 64
#define MAX_EMOJIS 256

typedef struct {
    char *brut;      /* ligne encodée (\n, \t, \\) telle que dans linxos-clips */
    char *texte;     /* texte réel décodé */
    char *apercu;    /* aperçu compact pour la carte */
    char *norm;      /* normalisé sans accents pour recherche */
    int epingle;
    int nb_lignes;
    int nb_cars;
} ClipItem;

typedef struct {
    char *symbole;
    char *court;
    char *mots;
    char *norm;
    int cat; /* 1=Visages, 2=Gestes, 3=Objets, 4=Tech, 5=Symboles */
} EmojiItem;

static ClipItem g_clips[MAX_CLIPS];
static int g_n_clips = 0;

static char *g_pins[MAX_PINS];
static int g_n_pins = 0;

static EmojiItem g_emojis[MAX_EMOJIS];
static int g_n_emojis = 0;

static char g_iface[32] = "windows";
static int g_sombre = 0;
static int g_onglet = 0; /* 0 = Presse-papiers, 1 = Émojis */
static int g_emoji_cat = 0; /* 0 = Tout, 1..5 */

static char g_fic_clips[512];
static char g_fic_pins[512];
static char g_conf_dir[512];

static GtkWidget *g_win = NULL;
static GtkWidget *g_entry = NULL;
static GtkWidget *g_stack = NULL;
static GtkWidget *g_tab_clips = NULL;
static GtkWidget *g_tab_emojis = NULL;
static GtkWidget *g_btn_clear = NULL;
static GtkWidget *g_clips_box = NULL;
static GtkWidget *g_emoji_flow = NULL;
static GtkWidget *g_emoji_preview = NULL;
static GtkWidget *g_footer_lbl = NULL;
static GtkWidget *g_btn_toggle_daemon = NULL;
static GtkWidget *g_cat_pills[6] = {NULL};

static const char *CAT_NOMS[6] = {
    "Tout", "Visages", "Gestes", "Objets", "Tech", "Symboles"
};

/* Symboles complémentaires hors ligne (dédupliqués avec linxos-lanceur emojis) */
static const struct {
    const char *sym;
    const char *court;
    const char *mots;
} SYMBOLES_EXTRA[] = {
    {"→", "flèche droite", "fleche droite arrow right"},
    {"←", "flèche gauche", "fleche gauche arrow left"},
    {"↑", "flèche haut", "fleche haut arrow up"},
    {"↓", "flèche bas", "fleche bas arrow down"},
    {"⇒", "implique · double flèche", "fleche double implique arrow"},
    {"⇔", "équivalent", "equivalent fleche double"},
    {"✓", "validé · coche", "coche ok valide check"},
    {"✗", "croix · erreur", "croix erreur non cross"},
    {"•", "puce · point", "puce point bullet"},
    {"…", "points de suspension", "suspension ellipsis"},
    {"—", "tiret cadratin", "tiret dash emdash"},
    {"±", "plus ou moins", "plus moins math"},
    {"×", "multiplier", "fois multiplier math"},
    {"÷", "diviser", "diviser math"},
    {"≠", "différent", "different inegal math"},
    {"≤", "inférieur ou égal", "inferieur egal math"},
    {"≥", "supérieur ou égal", "superieur egal math"},
    {"≈", "environ · presque égal", "environ approx math"},
    {"∞", "infini", "infini infinity math"},
    {"€", "euro", "euro monnaie devise"},
    {"£", "livre sterling", "livre monnaie pound"},
    {"°", "degré", "degre temperature angle"},
    {"©", "copyright", "copyright droit auteur"},
    {"™", "marque déposée", "marque trademark tm"},
    {"⌘", "commande macOS", "commande cmd mac touche"},
    {"⌥", "option macOS", "option alt mac touche"},
    {"⇧", "majuscule", "majuscule shift touche"},
    {"⌃", "contrôle", "controle ctrl touche"},
};

static void lire_conf_str(const char *nom, char *out, size_t sz, const char *def) {
    char p[576];
    snprintf(p, sizeof p, "%s/%s", g_conf_dir, nom);
    FILE *f = fopen(p, "r");
    if (!f) {
        snprintf(out, sz, "%s", def);
        return;
    }
    if (!fgets(out, (int)sz, f)) snprintf(out, sz, "%s", def);
    fclose(f);
    size_t n = strlen(out);
    while (n > 0 && (out[n - 1] == '\n' || out[n - 1] == '\r' || out[n - 1] == ' ')) out[--n] = '\0';
    if (!*out) snprintf(out, sz, "%s", def);
}

static char *normaliser(const char *src) {
    if (!src) return strdup("");
    size_t len = strlen(src);
    char *out = malloc(len + 1);
    if (!out) return strdup("");
    size_t j = 0;
    const unsigned char *s = (const unsigned char *)src;
    for (size_t i = 0; s[i]; ) {
        unsigned char c = s[i];
        if (c < 0x80) {
            out[j++] = (char)tolower(c);
            i++;
        } else if (c == 0xC3 && s[i + 1]) {
            unsigned char n = s[i + 1];
            char r = 0;
            if ((n >= 0x80 && n <= 0x85) || (n >= 0xA0 && n <= 0xA5)) r = 'a';
            else if (n == 0x87 || n == 0xA7) r = 'c';
            else if ((n >= 0x88 && n <= 0x8B) || (n >= 0xA8 && n <= 0xAB)) r = 'e';
            else if ((n >= 0x8C && n <= 0x8F) || (n >= 0xAC && n <= 0xAF)) r = 'i';
            else if (n == 0x91 || n == 0xB1) r = 'n';
            else if ((n >= 0x92 && n <= 0x96) || (n >= 0xB2 && n <= 0xB6)) r = 'o';
            else if ((n >= 0x99 && n <= 0x9C) || (n >= 0xB9 && n <= 0xBC)) r = 'u';
            else if (n == 0x9D || n == 0xBD || n == 0xBF) r = 'y';
            if (r) out[j++] = r;
            i += 2;
        } else {
            out[j++] = (char)c;
            i++;
        }
    }
    out[j] = '\0';
    return out;
}

static int correspond_mots(const char *hay, const char *q_norm) {
    if (!q_norm || !*q_norm) return 1;
    char buf[256];
    snprintf(buf, sizeof buf, "%s", q_norm);
    char *save = NULL;
    for (char *tok = strtok_r(buf, " \t", &save); tok; tok = strtok_r(NULL, " \t", &save)) {
        if (!strstr(hay, tok)) return 0;
    }
    return 1;
}

static char *decoder_clip(const char *brut) {
    size_t len = strlen(brut);
    char *out = malloc(len + 1);
    if (!out) return strdup("");
    size_t j = 0;
    for (size_t i = 0; i < len; ) {
        if (brut[i] == '\\' && i + 1 < len) {
            char n = brut[i + 1];
            if (n == 'n') out[j++] = '\n';
            else if (n == 't') out[j++] = '\t';
            else if (n == '\\') out[j++] = '\\';
            else out[j++] = n;
            i += 2;
        } else {
            out[j++] = brut[i++];
        }
    }
    out[j] = '\0';
    return out;
}

static char *construire_apercu(const char *txt, int *out_lignes, int *out_cars) {
    int lignes = 1, cars = 0;
    const unsigned char *p = (const unsigned char *)txt;
    while (*p) {
        if (*p == '\n') lignes++;
        if ((*p & 0xC0) != 0x80) cars++;
        p++;
    }
    *out_lignes = lignes;
    *out_cars = cars;

    /* Construire un aperçu UTF-8 propre (2 lignes max, ~140 octets max) */
    char buf[220];
    size_t j = 0;
    int nl_vus = 0;
    for (size_t i = 0; txt[i] && j + 8 < sizeof buf; i++) {
        unsigned char c = (unsigned char)txt[i];
        if (c == '\r') continue;
        if (c == '\n') {
            nl_vus++;
            if (nl_vus == 1) {
                buf[j++] = '\n';
            } else {
                memcpy(buf + j, " ↵ ", 5);
                j += 5;
            }
        } else if (c == '\t') {
            buf[j++] = ' ';
            buf[j++] = ' ';
        } else {
            buf[j++] = (char)c;
        }
    }
    /* Couper proprement sur une frontière UTF-8 si tronqué */
    if (txt[0] && j + 8 >= sizeof buf) {
        while (j > 0 && ((unsigned char)buf[j - 1] & 0xC0) == 0x80) j--;
        if (j > 0 && ((unsigned char)buf[j - 1] & 0x80)) j--;
        memcpy(buf + j, "…", 3);
        j += 3;
    }
    buf[j] = '\0';
    return strdup(buf);
}

static void copier_presse_papiers(const char *txt, size_t len) {
    int pfd[2];
    if (pipe(pfd) != 0) return;
    pid_t pid = fork();
    if (pid == 0) {
        dup2(pfd[0], STDIN_FILENO);
        int devnull = open("/dev/null", O_RDWR);
        if (devnull >= 0) {
            dup2(devnull, STDOUT_FILENO);
            dup2(devnull, STDERR_FILENO);
            if (devnull > 2) close(devnull);
        }
        close(pfd[0]);
        close(pfd[1]);
        execlp("xclip", "xclip", "-selection", "clipboard", NULL);
        _exit(127);
    }
    close(pfd[0]);
    if (pid > 0) {
        size_t off = 0;
        while (off < len) {
            ssize_t w = write(pfd[1], txt + off, len - off);
            if (w <= 0) break;
            off += (size_t)w;
        }
        close(pfd[1]);
        waitpid(pid, NULL, 0);
    } else {
        close(pfd[1]);
    }
}

static int clipd_actif(void) {
    int st = system("pgrep -u \"$(id -u)\" -x linxos-clipd >/dev/null 2>&1");
    return (WIFEXITED(st) && WEXITSTATUS(st) == 0);
}

static void liberer_pins(void) {
    for (int i = 0; i < g_n_pins; i++) free(g_pins[i]);
    g_n_pins = 0;
}

static void charger_pins(void) {
    liberer_pins();
    FILE *f = fopen(g_fic_pins, "r");
    if (!f) return;
    char *line = NULL;
    size_t cap = 0;
    ssize_t n;
    while (g_n_pins < MAX_PINS && (n = getline(&line, &cap, f)) > 0) {
        while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = '\0';
        if (n == 0) continue;
        int dup = 0;
        for (int i = 0; i < g_n_pins; i++) {
            if (strcmp(g_pins[i], line) == 0) { dup = 1; break; }
        }
        if (!dup) g_pins[g_n_pins++] = strdup(line);
    }
    free(line);
    fclose(f);
}

static void sauver_pins(void) {
    char tmp[544];
    snprintf(tmp, sizeof tmp, "%s.tmp", g_fic_pins);
    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) return;
    FILE *f = fdopen(fd, "w");
    if (!f) { close(fd); unlink(tmp); return; }
    for (int i = 0; i < g_n_pins; i++) fprintf(f, "%s\n", g_pins[i]);
    fclose(f);
    rename(tmp, g_fic_pins);
}

static int est_epingle(const char *brut) {
    for (int i = 0; i < g_n_pins; i++) {
        if (strcmp(g_pins[i], brut) == 0) return 1;
    }
    return 0;
}

static void liberer_clips(void) {
    for (int i = 0; i < g_n_clips; i++) {
        free(g_clips[i].brut);
        free(g_clips[i].texte);
        free(g_clips[i].apercu);
        free(g_clips[i].norm);
    }
    g_n_clips = 0;
}

static void ajouter_clip_interne(const char *brut, int epingle) {
    if (g_n_clips >= MAX_CLIPS || !brut || !*brut) return;
    for (int i = 0; i < g_n_clips; i++) {
        if (strcmp(g_clips[i].brut, brut) == 0) return;
    }
    ClipItem *c = &g_clips[g_n_clips++];
    c->brut = strdup(brut);
    c->texte = decoder_clip(brut);
    c->apercu = construire_apercu(c->texte, &c->nb_lignes, &c->nb_cars);
    c->norm = normaliser(c->texte);
    c->epingle = epingle;
}

static void charger_clips(void) {
    charger_pins();
    liberer_clips();
    for (int i = 0; i < g_n_pins; i++) ajouter_clip_interne(g_pins[i], 1);
    FILE *f = fopen(g_fic_clips, "r");
    if (!f) return;
    char *line = NULL;
    size_t cap = 0;
    ssize_t n;
    while (g_n_clips < MAX_CLIPS && (n = getline(&line, &cap, f)) > 0) {
        while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = '\0';
        if (n > 0) ajouter_clip_interne(line, 0);
    }
    free(line);
    fclose(f);
}

static void sauver_clips_fichier(void) {
    char tmp[544];
    snprintf(tmp, sizeof tmp, "%s.tmp", g_fic_clips);
    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) return;
    FILE *f = fdopen(fd, "w");
    if (!f) { close(fd); unlink(tmp); return; }
    for (int i = 0; i < g_n_clips; i++) {
        if (!g_clips[i].epingle) fprintf(f, "%s\n", g_clips[i].brut);
    }
    fclose(f);
    rename(tmp, g_fic_clips);
}

static int classer_emoji(const char *mots_norm) {
    if (strstr(mots_norm, "sourire") || strstr(mots_norm, "rire") || strstr(mots_norm, "visage") ||
        strstr(mots_norm, "clin") || strstr(mots_norm, "cool") || strstr(mots_norm, "triste") ||
        strstr(mots_norm, "pleur") || strstr(mots_norm, "colere") || strstr(mots_norm, "surpris") ||
        strstr(mots_norm, "reflechir") || strstr(mots_norm, "sueur") || strstr(mots_norm, "amour") ||
        strstr(mots_norm, "fatigue") || strstr(mots_norm, "dodo") || strstr(mots_norm, "fete") ||
        strstr(mots_norm, "yeux") || strstr(mots_norm, "smile") || strstr(mots_norm, "face"))
        return 1; /* Visages */
    if (strstr(mots_norm, "pouce") || strstr(mots_norm, "main") || strstr(mots_norm, "bravo") ||
        strstr(mots_norm, "merci") || strstr(mots_norm, "salut") || strstr(mots_norm, "muscle") ||
        strstr(mots_norm, "coeur") || strstr(mots_norm, "ok ") || strstr(mots_norm, "applau") ||
        strstr(mots_norm, "hand") || strstr(mots_norm, "clap") || strstr(mots_norm, "pray"))
        return 2; /* Gestes */
    if (strstr(mots_norm, "ordinateur") || strstr(mots_norm, "terminal") || strstr(mots_norm, "code") ||
        strstr(mots_norm, "securite") || strstr(mots_norm, "cadenas") || strstr(mots_norm, "cle") ||
        strstr(mots_norm, "fusee") || strstr(mots_norm, "bug") || strstr(mots_norm, "reseau") ||
        strstr(mots_norm, "wifi") || strstr(mots_norm, "batterie") || strstr(mots_norm, "disque") ||
        strstr(mots_norm, "dossier") || strstr(mots_norm, "fichier") || strstr(mots_norm, "linux") ||
        strstr(mots_norm, "laptop") || strstr(mots_norm, "gear") || strstr(mots_norm, "outil"))
        return 4; /* Tech */
    if (strstr(mots_norm, "fleche") || strstr(mots_norm, "math") || strstr(mots_norm, "monnaie") ||
        strstr(mots_norm, "euro") || strstr(mots_norm, "degre") || strstr(mots_norm, "copyright") ||
        strstr(mots_norm, "marque") || strstr(mots_norm, "coche") || strstr(mots_norm, "croix") ||
        strstr(mots_norm, "attention") || strstr(mots_norm, "interdit") || strstr(mots_norm, "question") ||
        strstr(mots_norm, "exclam") || strstr(mots_norm, "touche") || strstr(mots_norm, "puce") ||
        strstr(mots_norm, "tiret") || strstr(mots_norm, "check") || strstr(mots_norm, "warning"))
        return 5; /* Symboles */
    return 3; /* Objets */
}

static int emoji_deja_present(const char *sym) {
    for (int i = 0; i < g_n_emojis; i++) {
        if (strcmp(g_emojis[i].symbole, sym) == 0) return 1;
    }
    return 0;
}

static void charger_emojis(void) {
    if (g_n_emojis > 0) return;
    FILE *fp = popen("linxos-lanceur emojis 2>/dev/null", "r");
    if (fp) {
        char *line = NULL;
        size_t cap = 0;
        ssize_t n;
        while (g_n_emojis < MAX_EMOJIS - 32 && (n = getline(&line, &cap, fp)) > 0) {
            while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = '\0';
            /* Format : "{em}  {court}\0info\x1f{em}\x1fmeta\x1f{mots}" */
            char *nul = memchr(line, '\0', (size_t)n);
            if (!nul) continue;
            const char *rest = nul + 1;
            const char *end = line + n;
            const char *p_info = strstr(rest, "info\x1f");
            if (!p_info || p_info >= end) continue;
            p_info += 5;
            const char *p_meta = strstr(p_info, "\x1fmeta\x1f");
            if (!p_meta || p_meta >= end) continue;
            size_t sym_len = (size_t)(p_meta - p_info);
            if (sym_len == 0 || sym_len > 31) continue;
            char sym[32];
            memcpy(sym, p_info, sym_len);
            sym[sym_len] = '\0';
            if (emoji_deja_present(sym)) continue;
            const char *mots = p_meta + 6;
            const char *court = strstr(line, "  ");
            court = court ? court + 2 : mots;

            EmojiItem *e = &g_emojis[g_n_emojis++];
            e->symbole = strdup(sym);
            e->court = strdup(court);
            e->mots = strdup(mots);
            char comb[512];
            snprintf(comb, sizeof comb, "%s %s %s", sym, court, mots);
            e->norm = normaliser(comb);
            e->cat = classer_emoji(e->norm);
        }
        free(line);
        pclose(fp);
    }
    /* Ajouter les symboles utiles manquants */
    size_t nb_extra = sizeof(SYMBOLES_EXTRA) / sizeof(SYMBOLES_EXTRA[0]);
    for (size_t i = 0; i < nb_extra && g_n_emojis < MAX_EMOJIS; i++) {
        if (emoji_deja_present(SYMBOLES_EXTRA[i].sym)) continue;
        EmojiItem *e = &g_emojis[g_n_emojis++];
        e->symbole = strdup(SYMBOLES_EXTRA[i].sym);
        e->court = strdup(SYMBOLES_EXTRA[i].court);
        e->mots = strdup(SYMBOLES_EXTRA[i].mots);
        char comb[256];
        snprintf(comb, sizeof comb, "%s %s %s", e->symbole, e->court, e->mots);
        e->norm = normaliser(comb);
        e->cat = 5;
    }
}

/* --- Avant-déclarations UI --- */
static void peupler_clips(void);
static void peupler_emojis(void);
static void maj_entete_et_pied(void);

static void vider_conteneur(GtkWidget *box) {
    GList *children = gtk_container_get_children(GTK_CONTAINER(box));
    for (GList *l = children; l; l = l->next) gtk_widget_destroy(GTK_WIDGET(l->data));
    g_list_free(children);
}

static void sur_activer_clipd(GtkWidget *w, gpointer data) {
    (void)w; (void)data;
    int st = system("/usr/bin/linxos-presse-papiers --activer >/dev/null 2>&1");
    (void)st;
    usleep(250000);
    charger_clips();
    maj_entete_et_pied();
    peupler_clips();
}

static void sur_desactiver_clipd(GtkWidget *w, gpointer data) {
    (void)w; (void)data;
    int st = system("/usr/bin/linxos-presse-papiers --desactiver >/dev/null 2>&1");
    (void)st;
    charger_clips();
    maj_entete_et_pied();
    peupler_clips();
}

static void sur_effacer_tout(GtkWidget *w, gpointer data) {
    (void)w; (void)data;
    /* Efface l'historique non épinglé (ou tout si aucun élément non épinglé) */
    int non_epingles = 0;
    for (int i = 0; i < g_n_clips; i++) {
        if (!g_clips[i].epingle) non_epingles++;
    }
    if (non_epingles > 0) {
        int st = system("pkill -USR1 -u \"$(id -u)\" -x linxos-clipd 2>/dev/null || : > \"${XDG_RUNTIME_DIR:-/tmp}/linxos-clips-$(id -u)\"");
        (void)st;
        usleep(120000);
    } else {
        unlink(g_fic_pins);
        liberer_pins();
        int st = system("/usr/bin/linxos-presse-papiers --effacer >/dev/null 2>&1");
        (void)st;
    }
    charger_clips();
    maj_entete_et_pied();
    peupler_clips();
}

static void sur_clic_clip(GtkWidget *w, gpointer data) {
    (void)w;
    int idx = GPOINTER_TO_INT(data);
    if (idx < 0 || idx >= g_n_clips) return;
    copier_presse_papiers(g_clips[idx].texte, strlen(g_clips[idx].texte));
    gtk_main_quit();
}

static void sur_epingle_clip(GtkWidget *w, gpointer data) {
    (void)w;
    int idx = GPOINTER_TO_INT(data);
    if (idx < 0 || idx >= g_n_clips) return;
    const char *brut = g_clips[idx].brut;
    if (est_epingle(brut)) {
        for (int i = 0; i < g_n_pins; i++) {
            if (strcmp(g_pins[i], brut) == 0) {
                free(g_pins[i]);
                memmove(&g_pins[i], &g_pins[i + 1], (size_t)(g_n_pins - i - 1) * sizeof(char *));
                g_n_pins--;
                break;
            }
        }
    } else if (g_n_pins < MAX_PINS) {
        g_pins[g_n_pins++] = strdup(brut);
    }
    sauver_pins();
    charger_clips();
    maj_entete_et_pied();
    peupler_clips();
}

static void sur_supprimer_clip(GtkWidget *w, gpointer data) {
    (void)w;
    int idx = GPOINTER_TO_INT(data);
    if (idx < 0 || idx >= g_n_clips) return;
    const char *brut = g_clips[idx].brut;
    if (g_clips[idx].epingle) {
        for (int i = 0; i < g_n_pins; i++) {
            if (strcmp(g_pins[i], brut) == 0) {
                free(g_pins[i]);
                memmove(&g_pins[i], &g_pins[i + 1], (size_t)(g_n_pins - i - 1) * sizeof(char *));
                g_n_pins--;
                break;
            }
        }
        sauver_pins();
    } else {
        free(g_clips[idx].brut);
        free(g_clips[idx].texte);
        free(g_clips[idx].apercu);
        free(g_clips[idx].norm);
        memmove(&g_clips[idx], &g_clips[idx + 1], (size_t)(g_n_clips - idx - 1) * sizeof(ClipItem));
        g_n_clips--;
        sauver_clips_fichier();
    }
    charger_clips();
    maj_entete_et_pied();
    peupler_clips();
}

static void peupler_clips(void) {
    vider_conteneur(g_clips_box);
    int actif = clipd_actif();
    const char *q_brut = g_entry ? gtk_entry_get_text(GTK_ENTRY(g_entry)) : "";
    char *q_norm = normaliser(q_brut);

    if (!actif && g_n_clips == 0) {
        GtkWidget *carte = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
        gtk_style_context_add_class(gtk_widget_get_style_context(carte), "etat-vide");
        gtk_widget_set_valign(carte, GTK_ALIGN_CENTER);
        gtk_widget_set_vexpand(carte, TRUE);

        GtkWidget *ic = gtk_label_new("📋");
        gtk_style_context_add_class(gtk_widget_get_style_context(ic), "vide-ic");
        GtkWidget *t = gtk_label_new("Historique du presse-papiers désactivé");
        gtk_style_context_add_class(gtk_widget_get_style_context(t), "vide-titre");
        GtkWidget *s = gtk_label_new(
            "Conserve tes derniers textes copiés uniquement en mémoire RAM\n"
            "(< 400 Ko, jamais écrit sur le disque, effacé à l'extinction).");
        gtk_label_set_justify(GTK_LABEL(s), GTK_JUSTIFY_CENTER);
        gtk_label_set_line_wrap(GTK_LABEL(s), TRUE);
        gtk_style_context_add_class(gtk_widget_get_style_context(s), "vide-sous");

        GtkWidget *btn = gtk_button_new_with_label("Activer l'historique (RAM)");
        gtk_style_context_add_class(gtk_widget_get_style_context(btn), "btn-accent");
        gtk_widget_set_halign(btn, GTK_ALIGN_CENTER);
        g_signal_connect(btn, "clicked", G_CALLBACK(sur_activer_clipd), NULL);

        gtk_box_pack_start(GTK_BOX(carte), ic, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(carte), t, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(carte), s, FALSE, FALSE, 2);
        gtk_box_pack_start(GTK_BOX(carte), btn, FALSE, FALSE, 8);
        gtk_box_pack_start(GTK_BOX(g_clips_box), carte, TRUE, TRUE, 0);
        gtk_widget_show_all(g_clips_box);
        free(q_norm);
        return;
    }

    int affiches = 0;
    for (int i = 0; i < g_n_clips; i++) {
        if (!correspond_mots(g_clips[i].norm, q_norm)) continue;
        affiches++;

        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
        gtk_style_context_add_class(gtk_widget_get_style_context(row), "clip-card");
        if (g_clips[i].epingle)
            gtk_style_context_add_class(gtk_widget_get_style_context(row), "clip-pinned");

        GtkWidget *btn_copie = gtk_button_new();
        gtk_style_context_add_class(gtk_widget_get_style_context(btn_copie), "clip-main");
        gtk_button_set_relief(GTK_BUTTON(btn_copie), GTK_RELIEF_NONE);
        g_signal_connect(btn_copie, "clicked", G_CALLBACK(sur_clic_clip), GINT_TO_POINTER(i));

        GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
        GtkWidget *lbl = gtk_label_new(g_clips[i].apercu);
        gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
        gtk_label_set_line_wrap(GTK_LABEL(lbl), TRUE);
        gtk_label_set_lines(GTK_LABEL(lbl), 2);
        gtk_label_set_ellipsize(GTK_LABEL(lbl), PANGO_ELLIPSIZE_END);
        gtk_style_context_add_class(gtk_widget_get_style_context(lbl), "clip-texte");

        char meta[96];
        if (g_clips[i].epingle) {
            snprintf(meta, sizeof meta, "Épinglé · %d car.%s", g_clips[i].nb_cars,
                     g_clips[i].nb_lignes > 1 ? " · multiligne" : "");
        } else if (g_clips[i].nb_lignes > 1) {
            snprintf(meta, sizeof meta, "%d car. · %d lignes", g_clips[i].nb_cars, g_clips[i].nb_lignes);
        } else {
            snprintf(meta, sizeof meta, "%d caractères", g_clips[i].nb_cars);
        }
        GtkWidget *mlbl = gtk_label_new(meta);
        gtk_label_set_xalign(GTK_LABEL(mlbl), 0.0f);
        gtk_style_context_add_class(gtk_widget_get_style_context(mlbl), "clip-meta");

        gtk_box_pack_start(GTK_BOX(vbox), lbl, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(vbox), mlbl, FALSE, FALSE, 0);
        gtk_container_add(GTK_CONTAINER(btn_copie), vbox);
        gtk_box_pack_start(GTK_BOX(row), btn_copie, TRUE, TRUE, 0);

        GtkWidget *actions = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
        gtk_widget_set_valign(actions, GTK_ALIGN_CENTER);

        GtkWidget *b_pin = gtk_button_new_with_label(g_clips[i].epingle ? "★" : "☆");
        gtk_widget_set_tooltip_text(b_pin, g_clips[i].epingle ? "Désépingler" : "Épingler en RAM");
        gtk_style_context_add_class(gtk_widget_get_style_context(b_pin), "clip-act");
        if (g_clips[i].epingle)
            gtk_style_context_add_class(gtk_widget_get_style_context(b_pin), "clip-act-pin");
        g_signal_connect(b_pin, "clicked", G_CALLBACK(sur_epingle_clip), GINT_TO_POINTER(i));

        GtkWidget *b_del = gtk_button_new_with_label("×");
        gtk_widget_set_tooltip_text(b_del, "Supprimer cet élément");
        gtk_style_context_add_class(gtk_widget_get_style_context(b_del), "clip-act");
        g_signal_connect(b_del, "clicked", G_CALLBACK(sur_supprimer_clip), GINT_TO_POINTER(i));

        gtk_box_pack_start(GTK_BOX(actions), b_pin, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(actions), b_del, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(row), actions, FALSE, FALSE, 0);

        gtk_box_pack_start(GTK_BOX(g_clips_box), row, FALSE, FALSE, 0);
    }

    if (affiches == 0) {
        GtkWidget *vide = gtk_label_new(
            g_n_clips == 0 ? "Aucun élément copié pour l'instant.\nCopie du texte (Ctrl+C) : il apparaîtra ici."
                           : "Aucun élément ne correspond à cette recherche.");
        gtk_label_set_justify(GTK_LABEL(vide), GTK_JUSTIFY_CENTER);
        gtk_style_context_add_class(gtk_widget_get_style_context(vide), "vide-sous");
        gtk_widget_set_vexpand(vide, TRUE);
        gtk_widget_set_valign(vide, GTK_ALIGN_CENTER);
        gtk_box_pack_start(GTK_BOX(g_clips_box), vide, TRUE, TRUE, 24);
    }

    gtk_widget_show_all(g_clips_box);
    free(q_norm);
}

static void sur_clic_emoji(GtkWidget *w, gpointer data) {
    (void)w;
    int idx = GPOINTER_TO_INT(data);
    if (idx < 0 || idx >= g_n_emojis) return;
    copier_presse_papiers(g_emojis[idx].symbole, strlen(g_emojis[idx].symbole));
    gtk_main_quit();
}

static gboolean sur_survol_emoji(GtkWidget *w, GdkEventCrossing *ev, gpointer data) {
    (void)w; (void)ev;
    int idx = GPOINTER_TO_INT(data);
    if (idx >= 0 && idx < g_n_emojis && g_emoji_preview) {
        char buf[160];
        snprintf(buf, sizeof buf, "%s  %s", g_emojis[idx].symbole, g_emojis[idx].court);
        gtk_label_set_text(GTK_LABEL(g_emoji_preview), buf);
    }
    return FALSE;
}

static void peupler_emojis(void) {
    charger_emojis();
    vider_conteneur(g_emoji_flow);
    const char *q_brut = g_entry ? gtk_entry_get_text(GTK_ENTRY(g_entry)) : "";
    char *q_norm = normaliser(q_brut);

    int affiches = 0;
    int premier = -1;
    for (int i = 0; i < g_n_emojis; i++) {
        if (g_emoji_cat != 0 && g_emojis[i].cat != g_emoji_cat) continue;
        if (!correspond_mots(g_emojis[i].norm, q_norm)) continue;
        if (premier < 0) premier = i;
        affiches++;

        GtkWidget *btn = gtk_button_new_with_label(g_emojis[i].symbole);
        gtk_style_context_add_class(gtk_widget_get_style_context(btn), "emoji-btn");
        gtk_widget_set_tooltip_text(btn, g_emojis[i].court);
        gtk_widget_add_events(btn, GDK_ENTER_NOTIFY_MASK);
        g_signal_connect(btn, "clicked", G_CALLBACK(sur_clic_emoji), GINT_TO_POINTER(i));
        g_signal_connect(btn, "enter-notify-event", G_CALLBACK(sur_survol_emoji), GINT_TO_POINTER(i));
        gtk_flow_box_insert(GTK_FLOW_BOX(g_emoji_flow), btn, -1);
    }

    if (g_emoji_preview) {
        if (premier >= 0) {
            char buf[160];
            snprintf(buf, sizeof buf, "%s  %s  (%d résultats)", g_emojis[premier].symbole,
                     g_emojis[premier].court, affiches);
            gtk_label_set_text(GTK_LABEL(g_emoji_preview), buf);
        } else {
            gtk_label_set_text(GTK_LABEL(g_emoji_preview), "Aucun émoji ou symbole trouvé");
        }
    }
    gtk_widget_show_all(g_emoji_flow);
    free(q_norm);
}

static void maj_entete_et_pied(void) {
    int actif = clipd_actif();
    if (g_tab_clips && g_tab_emojis) {
        GtkStyleContext *sc1 = gtk_widget_get_style_context(g_tab_clips);
        GtkStyleContext *sc2 = gtk_widget_get_style_context(g_tab_emojis);
        if (g_onglet == 0) {
            gtk_style_context_add_class(sc1, "tab-actif");
            gtk_style_context_remove_class(sc2, "tab-actif");
        } else {
            gtk_style_context_remove_class(sc1, "tab-actif");
            gtk_style_context_add_class(sc2, "tab-actif");
        }
    }
    if (g_entry) {
        gtk_entry_set_placeholder_text(GTK_ENTRY(g_entry),
            g_onglet == 0 ? "Rechercher dans le presse-papiers…"
                          : "Rechercher un émoji ou symbole (ex. fusée, cœur, flèche)…");
    }
    if (g_btn_clear) {
        gtk_widget_set_visible(g_btn_clear, g_onglet == 0 && g_n_clips > 0);
    }
    if (g_footer_lbl) {
        char buf[128];
        if (g_onglet == 0) {
            if (actif)
                snprintf(buf, sizeof buf, "RAM uniquement · %d élément%s · effacé à l'arrêt",
                         g_n_clips, g_n_clips > 1 ? "s" : "");
            else
                snprintf(buf, sizeof buf, "Inactif (0 Kio) · activation 1 clic");
        } else {
            snprintf(buf, sizeof buf, "Entrée copier · Alt+1/2 onglets · Échap fermer");
        }
        gtk_label_set_text(GTK_LABEL(g_footer_lbl), buf);
    }
    if (g_btn_toggle_daemon) {
        gtk_widget_set_visible(g_btn_toggle_daemon, g_onglet == 0 && actif);
    }
}

static void basculer_onglet(int onglet) {
    g_onglet = onglet ? 1 : 0;
    gtk_stack_set_visible_child_name(GTK_STACK(g_stack), g_onglet == 0 ? "clips" : "emojis");
    maj_entete_et_pied();
    if (g_onglet == 0) peupler_clips();
    else peupler_emojis();
    if (g_entry) gtk_widget_grab_focus(g_entry);
}

static void sur_tab_clips(GtkWidget *w, gpointer d) { (void)w; (void)d; basculer_onglet(0); }
static void sur_tab_emojis(GtkWidget *w, gpointer d) { (void)w; (void)d; basculer_onglet(1); }

static void sur_cat_emoji(GtkWidget *w, gpointer d) {
    (void)w;
    g_emoji_cat = GPOINTER_TO_INT(d);
    for (int i = 0; i < 6; i++) {
        if (!g_cat_pills[i]) continue;
        GtkStyleContext *sc = gtk_widget_get_style_context(g_cat_pills[i]);
        if (i == g_emoji_cat) gtk_style_context_add_class(sc, "cat-actif");
        else gtk_style_context_remove_class(sc, "cat-actif");
    }
    peupler_emojis();
}

static void sur_recherche(GtkEditable *ed, gpointer d) {
    (void)ed; (void)d;
    if (g_onglet == 0) peupler_clips();
    else peupler_emojis();
}

static void sur_entree_validee(GtkEntry *ed, gpointer d) {
    (void)ed; (void)d;
    const char *q_brut = gtk_entry_get_text(GTK_ENTRY(g_entry));
    char *q_norm = normaliser(q_brut);
    if (g_onglet == 0) {
        for (int i = 0; i < g_n_clips; i++) {
            if (correspond_mots(g_clips[i].norm, q_norm)) {
                copier_presse_papiers(g_clips[i].texte, strlen(g_clips[i].texte));
                free(q_norm);
                gtk_main_quit();
                return;
            }
        }
    } else {
        for (int i = 0; i < g_n_emojis; i++) {
            if (g_emoji_cat != 0 && g_emojis[i].cat != g_emoji_cat) continue;
            if (correspond_mots(g_emojis[i].norm, q_norm)) {
                copier_presse_papiers(g_emojis[i].symbole, strlen(g_emojis[i].symbole));
                free(q_norm);
                gtk_main_quit();
                return;
            }
        }
    }
    free(q_norm);
}

static gboolean sur_touche(GtkWidget *w, GdkEventKey *ev, gpointer d) {
    (void)w; (void)d;
    if (ev->keyval == GDK_KEY_Escape) {
        gtk_main_quit();
        return TRUE;
    }
    if ((ev->state & GDK_MOD1_MASK)) {
        if (ev->keyval == GDK_KEY_1) { basculer_onglet(0); return TRUE; }
        if (ev->keyval == GDK_KEY_2) { basculer_onglet(1); return TRUE; }
    }
    if (ev->keyval == GDK_KEY_Tab && (ev->state & GDK_CONTROL_MASK)) {
        basculer_onglet(g_onglet == 0 ? 1 : 0);
        return TRUE;
    }
    return FALSE;
}

static gboolean sur_dessin_transparent(GtkWidget *w, cairo_t *cr, gpointer d) {
    (void)w; (void)d;
    cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.0);
    cairo_paint(cr);
    return FALSE;
}

static void appliquer_css(int compose) {
    const char *bg, *bord, *surf, *surf_h, *txt, *dim, *acc, *pill_bg;
    if (strcmp(g_iface, "windows") == 0) {
        if (g_sombre) {
            bg = "rgba(31,32,39,0.97)"; bord = "rgba(255,255,255,0.12)";
            surf = "rgba(44,46,56,0.94)"; surf_h = "rgba(58,61,74,0.98)";
            txt = "#f4f5f8"; dim = "#a5abb8"; acc = "#4cc2ff"; pill_bg = "rgba(255,255,255,0.07)";
        } else {
            bg = "rgba(248,249,253,0.97)"; bord = "rgba(0,0,0,0.12)";
            surf = "rgba(255,255,255,0.96)"; surf_h = "rgba(0,103,192,0.09)";
            txt = "#1a1b20"; dim = "#5b6070"; acc = "#0067c0"; pill_bg = "rgba(0,0,0,0.05)";
        }
    } else if (strcmp(g_iface, "macos") == 0) {
        if (g_sombre) {
            bg = "rgba(30,31,38,0.96)"; bord = "rgba(255,255,255,0.15)";
            surf = "rgba(46,47,56,0.92)"; surf_h = "rgba(10,132,255,0.22)";
            txt = "#f5f5f7"; dim = "#a1a1a6"; acc = "#0a84ff"; pill_bg = "rgba(255,255,255,0.08)";
        } else {
            bg = "rgba(246,247,252,0.96)"; bord = "rgba(0,0,0,0.12)";
            surf = "rgba(255,255,255,0.92)"; surf_h = "rgba(0,122,255,0.10)";
            txt = "#1d1d1f"; dim = "#636366"; acc = "#007aff"; pill_bg = "rgba(0,0,0,0.055)";
        }
    } else {
        bg = "rgba(24,27,36,0.97)"; bord = "rgba(255,255,255,0.12)";
        surf = "rgba(35,39,52,0.95)"; surf_h = "rgba(82,148,226,0.20)";
        txt = "#eff2f9"; dim = "#96a0b5"; acc = "#5294e2"; pill_bg = "rgba(255,255,255,0.07)";
    }

    char css[4096];
    snprintf(css, sizeof css,
        "window.clip-win { background: transparent; }\n"
        ".clip-card-root { background: %s; border: 1px solid %s; border-radius: %dpx; padding: 14px; color: %s; }\n"
        ".tab-bar { background: %s; border-radius: 10px; padding: 3px; }\n"
        ".tab-btn { background: transparent; border: none; border-radius: 8px; padding: 6px 14px; color: %s; font-weight: 600; font-size: 13px; box-shadow: none; }\n"
        ".tab-btn:hover { color: %s; }\n"
        ".tab-actif { background: %s; color: #ffffff; }\n"
        ".tab-actif:hover { color: #ffffff; }\n"
        ".btn-clair { background: %s; border: 1px solid %s; border-radius: 8px; padding: 5px 10px; color: %s; font-size: 12px; font-weight: 600; box-shadow: none; }\n"
        ".btn-clair:hover { border-color: %s; color: %s; }\n"
        ".clip-search { background: %s; border: 1px solid %s; border-radius: 9px; padding: 8px 12px; color: %s; font-size: 13.5px; box-shadow: none; }\n"
        ".clip-search:focus { border-color: %s; }\n"
        ".clip-card { background: %s; border: 1px solid %s; border-radius: 10px; padding: 6px 8px; margin-bottom: 6px; }\n"
        ".clip-card:hover { background: %s; border-color: %s; }\n"
        ".clip-pinned { border-left: 3px solid %s; }\n"
        ".clip-main { background: transparent; border: none; padding: 2px 4px; box-shadow: none; }\n"
        ".clip-texte { color: %s; font-size: 13px; }\n"
        ".clip-meta { color: %s; font-size: 11px; }\n"
        ".clip-act { background: transparent; border: none; border-radius: 6px; min-width: 24px; min-height: 24px; padding: 0 4px; color: %s; font-size: 13px; box-shadow: none; }\n"
        ".clip-act:hover { background: %s; color: %s; }\n"
        ".clip-act-pin { color: %s; }\n"
        ".cat-pill { background: %s; border: none; border-radius: 999px; padding: 4px 8px; color: %s; font-size: 11px; font-weight: 600; box-shadow: none; }\n"
        ".cat-pill:hover { color: %s; }\n"
        ".cat-actif { background: %s; color: #ffffff; }\n"
        ".cat-actif:hover { color: #ffffff; }\n"
        ".emoji-btn { background: %s; border: 1px solid transparent; border-radius: 8px; font-size: 19px; min-width: 44px; min-height: 40px; padding: 2px; box-shadow: none; }\n"
        ".emoji-btn:hover { background: %s; border-color: %s; }\n"
        ".emoji-preview { color: %s; font-size: 12.5px; font-weight: 600; padding: 4px 2px; }\n"
        ".etat-vide { padding: 28px 14px; }\n"
        ".vide-ic { font-size: 36px; }\n"
        ".vide-titre { color: %s; font-size: 15px; font-weight: 700; }\n"
        ".vide-sous { color: %s; font-size: 12.5px; }\n"
        ".btn-accent { background: %s; border: none; border-radius: 9px; padding: 9px 18px; color: #ffffff; font-weight: 700; font-size: 13px; box-shadow: none; }\n"
        ".btn-accent:hover { opacity: 0.92; }\n"
        ".pied-lbl { color: %s; font-size: 11.5px; }\n"
        "scrolledwindow, viewport { background: transparent; border: none; }\n",
        bg, bord, compose ? 14 : 0, txt,
        pill_bg,
        dim, txt, acc,
        pill_bg, bord, dim, acc, txt,
        surf, bord, txt, acc,
        surf, bord, surf_h, acc, acc,
        txt, dim, dim, pill_bg, txt, acc,
        pill_bg, dim, txt, acc,
        surf, surf_h, acc,
        txt,
        txt, dim, acc,
        dim);

    GtkCssProvider *prov = gtk_css_provider_new();
    gtk_css_provider_load_from_data(prov, css, -1, NULL);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(),
                                              GTK_STYLE_PROVIDER(prov),
                                              GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(prov);
}

int main(int argc, char **argv) {
    const char *filtre_init = NULL;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            printf("Usage : linxos-clip [--clips|--emojis] [--filtre TEXTE]\n"
                   "Historique du presse-papiers (RAM uniquement) et sélecteur d'émojis/symboles natif C/GTK3.\n");
            return 0;
        } else if (strcmp(argv[i], "--emojis") == 0) {
            g_onglet = 1;
        } else if (strcmp(argv[i], "--clips") == 0) {
            g_onglet = 0;
        } else if (strcmp(argv[i], "--filtre") == 0 && i + 1 < argc) {
            filtre_init = argv[++i];
        }
    }

    signal(SIGPIPE, SIG_IGN);
    setenv("GDK_GL", "disable", 1);
    setenv("NO_AT_BRIDGE", "1", 1);

    const char *home = getenv("HOME");
    const char *run = getenv("XDG_RUNTIME_DIR");
    snprintf(g_conf_dir, sizeof g_conf_dir, "%s/.config/linxos", home ? home : "/tmp");
    snprintf(g_fic_clips, sizeof g_fic_clips, "%s/linxos-clips-%lu",
             (run && *run) ? run : "/tmp", (unsigned long)getuid());
    snprintf(g_fic_pins, sizeof g_fic_pins, "%s/linxos-clips-pins-%lu",
             (run && *run) ? run : "/tmp", (unsigned long)getuid());

    lire_conf_str("interface", g_iface, sizeof g_iface, "windows");
    char var[32];
    lire_conf_str("variante-appliquee", var, sizeof var, "clair");
    g_sombre = (strcmp(g_iface, "expert") == 0 || strcmp(g_iface, "lite") == 0 || strcmp(var, "sombre") == 0);

    gtk_init(&argc, &argv);
    setlocale(LC_NUMERIC, "C");

    g_win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(g_win), g_onglet == 0 ? "Presse-papiers" : "Émojis");
    gtk_window_set_wmclass(GTK_WINDOW(g_win), "linxos-clip", "linxos-clip");
    gtk_window_set_decorated(GTK_WINDOW(g_win), FALSE);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(g_win), TRUE);
    gtk_window_set_keep_above(GTK_WINDOW(g_win), TRUE);
    gtk_window_set_resizable(GTK_WINDOW(g_win), FALSE);
    gtk_window_set_default_size(GTK_WINDOW(g_win), 432, 528);
    gtk_widget_set_size_request(g_win, 432, 528);
    gtk_style_context_add_class(gtk_widget_get_style_context(g_win), "clip-win");

    GdkScreen *scr = gtk_window_get_screen(GTK_WINDOW(g_win));
    GdkVisual *vis = gdk_screen_get_rgba_visual(scr);
    int compose = (vis && gdk_screen_is_composited(scr)) ? 1 : 0;
    if (compose) {
        gtk_widget_set_visual(g_win, vis);
        gtk_widget_set_app_paintable(g_win, TRUE);
        g_signal_connect(g_win, "draw", G_CALLBACK(sur_dessin_transparent), NULL);
    }

    appliquer_css(compose);

    /* Positionnement : coin bas-droite sur Windows 11, centré sur macOS/Expert */
    GdkDisplay *disp = gdk_display_get_default();
    GdkMonitor *mon = disp ? gdk_display_get_primary_monitor(disp) : NULL;
    if (!mon && disp) mon = gdk_display_get_monitor(disp, 0);
    if (mon && strcmp(g_iface, "windows") == 0) {
        GdkRectangle r;
        gdk_monitor_get_workarea(mon, &r);
        int x = r.x + r.width - 432 - 18;
        int y = r.y + r.height - 528 - 14;
        if (x < r.x + 8) x = r.x + 8;
        if (y < r.y + 8) y = r.y + 8;
        gtk_window_move(GTK_WINDOW(g_win), x, y);
    } else {
        gtk_window_set_position(GTK_WINDOW(g_win), GTK_WIN_POS_CENTER);
    }

    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_style_context_add_class(gtk_widget_get_style_context(root), "clip-card-root");
    gtk_container_add(GTK_CONTAINER(g_win), root);

    /* Barre d'en-tête : onglets Presse-papiers / Émojis + bouton Effacer */
    GtkWidget *hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *tabs = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 3);
    gtk_style_context_add_class(gtk_widget_get_style_context(tabs), "tab-bar");

    g_tab_clips = gtk_button_new_with_label("Presse-papiers");
    gtk_style_context_add_class(gtk_widget_get_style_context(g_tab_clips), "tab-btn");
    g_signal_connect(g_tab_clips, "clicked", G_CALLBACK(sur_tab_clips), NULL);

    g_tab_emojis = gtk_button_new_with_label("Émojis & Symboles");
    gtk_style_context_add_class(gtk_widget_get_style_context(g_tab_emojis), "tab-btn");
    g_signal_connect(g_tab_emojis, "clicked", G_CALLBACK(sur_tab_emojis), NULL);

    gtk_box_pack_start(GTK_BOX(tabs), g_tab_clips, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(tabs), g_tab_emojis, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(hdr), tabs, FALSE, FALSE, 0);

    g_btn_clear = gtk_button_new_with_label("Effacer");
    gtk_style_context_add_class(gtk_widget_get_style_context(g_btn_clear), "btn-clair");
    g_signal_connect(g_btn_clear, "clicked", G_CALLBACK(sur_effacer_tout), NULL);
    gtk_box_pack_end(GTK_BOX(hdr), g_btn_clear, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), hdr, FALSE, FALSE, 0);

    /* Champ de recherche partagé */
    g_entry = gtk_entry_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(g_entry), "clip-search");
    if (filtre_init && *filtre_init) gtk_entry_set_text(GTK_ENTRY(g_entry), filtre_init);
    g_signal_connect(g_entry, "changed", G_CALLBACK(sur_recherche), NULL);
    g_signal_connect(g_entry, "activate", G_CALLBACK(sur_entree_validee), NULL);
    g_signal_connect(g_entry, "key-press-event", G_CALLBACK(sur_touche), NULL);
    gtk_box_pack_start(GTK_BOX(root), g_entry, FALSE, FALSE, 0);

    /* Stack des 2 vues */
    g_stack = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(g_stack), GTK_STACK_TRANSITION_TYPE_NONE);
    gtk_box_pack_start(GTK_BOX(root), g_stack, TRUE, TRUE, 0);

    /* Vue 1 : Presse-papiers */
    GtkWidget *sc_clips = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc_clips), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    g_clips_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(sc_clips), g_clips_box);
    gtk_stack_add_named(GTK_STACK(g_stack), sc_clips, "clips");

    /* Vue 2 : Émojis & Symboles */
    GtkWidget *em_page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    GtkWidget *cats = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    for (int i = 0; i < 6; i++) {
        g_cat_pills[i] = gtk_button_new_with_label(CAT_NOMS[i]);
        gtk_style_context_add_class(gtk_widget_get_style_context(g_cat_pills[i]), "cat-pill");
        if (i == 0) gtk_style_context_add_class(gtk_widget_get_style_context(g_cat_pills[i]), "cat-actif");
        g_signal_connect(g_cat_pills[i], "clicked", G_CALLBACK(sur_cat_emoji), GINT_TO_POINTER(i));
        gtk_box_pack_start(GTK_BOX(cats), g_cat_pills[i], FALSE, FALSE, 0);
    }
    gtk_box_pack_start(GTK_BOX(em_page), cats, FALSE, FALSE, 0);

    GtkWidget *sc_em = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc_em), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    g_emoji_flow = gtk_flow_box_new();
    gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(g_emoji_flow), GTK_SELECTION_NONE);
    gtk_flow_box_set_min_children_per_line(GTK_FLOW_BOX(g_emoji_flow), 6);
    gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(g_emoji_flow), 6);
    gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(g_emoji_flow), 4);
    gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(g_emoji_flow), 5);
    gtk_flow_box_set_homogeneous(GTK_FLOW_BOX(g_emoji_flow), TRUE);
    gtk_container_add(GTK_CONTAINER(sc_em), g_emoji_flow);
    gtk_box_pack_start(GTK_BOX(em_page), sc_em, TRUE, TRUE, 0);

    g_emoji_preview = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(g_emoji_preview), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(g_emoji_preview), PANGO_ELLIPSIZE_END);
    gtk_style_context_add_class(gtk_widget_get_style_context(g_emoji_preview), "emoji-preview");
    gtk_box_pack_start(GTK_BOX(em_page), g_emoji_preview, FALSE, FALSE, 0);
    gtk_stack_add_named(GTK_STACK(g_stack), em_page, "emojis");

    /* Pied */
    GtkWidget *pied = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    g_footer_lbl = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(g_footer_lbl), 0.0f);
    gtk_style_context_add_class(gtk_widget_get_style_context(g_footer_lbl), "pied-lbl");
    gtk_box_pack_start(GTK_BOX(pied), g_footer_lbl, TRUE, TRUE, 0);

    g_btn_toggle_daemon = gtk_button_new_with_label("Désactiver");
    gtk_style_context_add_class(gtk_widget_get_style_context(g_btn_toggle_daemon), "btn-clair");
    g_signal_connect(g_btn_toggle_daemon, "clicked", G_CALLBACK(sur_desactiver_clipd), NULL);
    gtk_box_pack_end(GTK_BOX(pied), g_btn_toggle_daemon, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), pied, FALSE, FALSE, 0);

    g_signal_connect(g_win, "key-press-event", G_CALLBACK(sur_touche), NULL);
    g_signal_connect(g_win, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    charger_clips();
    gtk_widget_show_all(g_win);
    basculer_onglet(g_onglet);
    gtk_window_present(GTK_WINDOW(g_win));
    gtk_widget_grab_focus(g_entry);
    malloc_trim(0);

    gtk_main();

    liberer_clips();
    liberer_pins();
    for (int i = 0; i < g_n_emojis; i++) {
        free(g_emojis[i].symbole);
        free(g_emojis[i].court);
        free(g_emojis[i].mots);
        free(g_emojis[i].norm);
    }
    return 0;
}
