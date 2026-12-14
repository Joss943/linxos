# Diagnostiquer Lynx OS hors ligne

Ouvrir un terminal sous le compte de la session. Ces commandes ne modifient aucun réglage et fonctionnent sans connexion. La langue suit les variables de la session. Pour forcer l’anglais, lancer `LC_ALL=C linxos-docteur --etat`.

| Commande | Utilisation |
|---|---|
| `linxos-docteur --etat` | Vérifier le démarrage, le stockage, les protections, le son, le Wi-Fi et la batterie. |
| `linxos-docteur --export "$HOME/lynx-etat.txt"` | Créer un rapport de diagnostic. Un fichier existant, même un lien symbolique, est refusé. |
| `linxos-docteur --ports` | Afficher les ports TCP et UDP, leurs adresses locales et les processus accessibles au compte courant. |
| `linxos-docteur --historique` | Relire les 50 derniers changements de paquets, du plus récent au plus ancien. |

## Lire le résultat

- **Démarrage.** La présence de GRUB et de l’initrd du noyau en cours indique que les fichiers existent. Seul un véritable redémarrage vérifie leur fonctionnement. Le montage de `/.instantanes` est contrôlé séparément.
- **Sécurité.** Le rapport distingue le service du pare-feu de la politique de filtrage réellement chargée. La seconde lecture peut exiger les droits administrateur. Une politique DNS opportuniste autorise une connexion sans TLS si le résolveur distant ne le prend pas en charge.
- **Son.** Vérifier PipeWire, WirePlumber et la compatibilité PulseAudio dans la session concernée. Un administrateur hors session ne voit généralement pas les services de l’utilisateur.
- **Wi-Fi.** Le premier nombre compte les radios WLAN visibles par rfkill. Les deux autres comptent les blocages logiciels et matériels. En cas de blocage matériel, vérifier le commutateur physique ou la touche radio du clavier.
- **Batterie.** Le pourcentage compare la capacité à pleine charge à la capacité de conception annoncée. Il peut dépasser 100 %. Le niveau de charge instantané est indépendant de cette mesure.

« Inconnu » indique une donnée inaccessible, une commande absente ou un délai dépassé. La commande historique consulte les journaux dpkg disponibles jusqu’à la douzième rotation. Des événements plus anciens peuvent avoir disparu. Les ports locaux en écoute ne sont pas forcément joignables depuis le réseau.

## Partager un rapport

Le fichier privé est créé avec le mode 0600, sous réserve d’un masque de création plus strict. Il ne contient ni adresse réseau, ni nom de machine ou de compte, ni commande APT, ni liste de ports ou de paquets. Le relire avant de le joindre à un ticket. Aucun envoi automatique n’a lieu. En cas d’erreur d’écriture, choisir un emplacement libre et vérifier l’espace disponible.

Le diagnostic historique sans argument conserve sa vérification DNS en ligne. `--corriger` reste l’outil de réparation avec authentification. `--rapport` conserve le bilan mensuel du disque, distinct de cet export.
