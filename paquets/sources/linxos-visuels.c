/* Lynx OS : prépare une fois par session X les visuels OpenGL de GTK 3.
 *
 * GTK 3 garde ces visuels sur la fenêtre racine (propriété GDK_VISUALS, voir
 * gdk/x11/gdkglcontext-x11.c). Le premier programme GTK de la session doit les
 * calculer : il charge alors le pilote OpenGL (Mesa et libLLVM, ~30 Mo) et le garde
 * jusqu'à la fin de la session. Sans ce programme, c'est xfce4-session qui paie.
 *
 * Ici un processus éphémère fait ce calcul, puis reste connecté 20 secondes : le
 * serveur X efface les propriétés de la racine quand son dernier client se
 * déconnecte, il faut donc tenir jusqu'à ce que la session soit connectée. */
#include <gtk/gtk.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    if (!gtk_init_check(&argc, &argv))
        return 1;
    gdk_display_sync(gdk_display_get_default());
    pid_t p = fork();
    if (p != 0)
        return 0;           /* parent (ou échec du fork) : la session continue tout de suite */
    setsid();
    sleep(20);              /* enfant : garde la connexion X ouverte */
    _exit(0);
}
