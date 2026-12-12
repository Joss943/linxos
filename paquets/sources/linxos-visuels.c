/* Lynx OS : prépare une fois par session X les visuels OpenGL de GTK 3.
 *
 * GTK 3 garde ces visuels sur la fenêtre racine (propriété GDK_VISUALS). Le premier
 * programme GTK de la session doit les calculer : il charge alors le pilote OpenGL
 * (Mesa et libLLVM, ~30 Mo) et le garde jusqu'à la fin de la session. Sans ce
 * programme, c'est xfce4-session qui paie. Ici, un processus éphémère le fait à sa
 * place puis se termine : la mémoire est rendue, les autres lisent la propriété. */
#include <gtk/gtk.h>

int main(int argc, char **argv)
{
    if (!gtk_init_check(&argc, &argv))
        return 1;
    gdk_display_sync(gdk_display_get_default());
    return 0;
}
