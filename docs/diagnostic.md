# Diagnostiquer Lynx OS hors ligne

Ouvrir un terminal sous le compte de la session. Les commandes de lecture ne modifient aucun réglage et fonctionnent sans connexion. La langue suit les variables de la session (`LC_ALL=C linxos-docteur --etat` pour forcer l’anglais).

| Commande | Utilisation |
|---|---|
| `linxos-docteur --etat` | Vérifier le démarrage, le stockage, les protections, le son, le Wi-Fi et la batterie. |
| `linxos-docteur --securite` | Synthèse sécurité en un coup d’œil (pare-feu, Secure Boot, AppArmor, DNS chiffré, mises à jour, SSH). |
| `linxos-docteur --disque` | Occupation racine `/`, instantanés Btrfs, caches APT/journal et estimation de marge avant saturation. |
| `linxos-docteur --batterie` | État détaillé de la batterie (charge, santé, cycles et seuil de charge matériel si disponible). |
| `linxos-docteur --materiel` | Afficher le diagnostic matériel hors ligne (CPU, cœurs, RAM, GPU et pilotes noyau, disques/NVMe, Wi-Fi, capteurs thermiques, batterie, profil d’alimentation). |
| `linxos-docteur --journaux-anciens` | Vérifier localement si `/var/log/linxos-installation.log` (ancienne installation) présente des permissions trop larges ou un motif de traçage shell (`set -x`), **sans jamais imprimer son contenu ni aucun secret**. |
| `linxos-docteur --export "$HOME/lynx-etat.txt"` | Créer un rapport privé (mode `0600`, refuse d’écraser un fichier ou lien existant). |
| `linxos-docteur --ports` | Afficher les ports TCP et UDP en écoute et les processus accessibles au compte courant. |
| `linxos-docteur --historique` | Relire les 50 derniers changements de paquets dans les journaux `dpkg`. |
| `linxos-docteur --corriger` | Assistant de réparation sûr (nettoyage APT, réinitialisation radio Wi-Fi / relance audio PipeWire de session / diagnostic disque). |

## Lire le résultat

- **Démarrage.** La présence de GRUB et de l’initrd du noyau en cours indique que les fichiers existent. Seul un véritable redémarrage vérifie leur fonctionnement. Le montage de `/.instantanes` est contrôlé séparément.
- **Sécurité.** Le rapport distingue le service du pare-feu (`nftables`) de la politique réellement chargée. Une politique DNS opportuniste autorise une connexion sans TLS si le résolveur distant ne le prend pas en charge.
- **Son.** Vérifier PipeWire, WirePlumber et la compatibilité PulseAudio dans la session concernée.
- **Wi-Fi.** Le premier nombre compte les radios WLAN visibles par `rfkill` ; les deux autres comptent les blocages logiciels et matériels.
- **Batterie.** Le pourcentage de santé compare la capacité à pleine charge à la capacité de conception.
- **Journaux anciens.** Si un ancien journal d’installation contient du traçage shell ou est lisible par d’autres utilisateurs, la commande recommande `sudo chmod 600` ou `sudo rm -f /var/log/linxos-installation.log`.

## Partager un rapport

Le fichier privé `--export` est créé en `0600`. Il exclut les adresses réseau, noms de machine ou de compte, commandes APT, liste de ports ou contenu des journaux. Aucun envoi automatique n’a lieu.
