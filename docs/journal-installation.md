# Confidentialité du journal d’installation

Les anciennes images dont l’installateur activait la trace des commandes Bash peuvent avoir enregistré des secrets en clair dans `/var/log/linxos-installation.log`. Le test sur une installation chiffrée a retrouvé trois occurrences du mot de passe fictif. Cette observation concerne la machine virtuelle du test. Elle ne démontre ni l’accès d’un tiers ni une fuite sur un PC particulier.

## Si Lynx OS a déjà été installé

- Ne publie pas le journal, même dans un ticket d’assistance. Si le fichier existe, réserve sa lecture à l’administrateur avec `sudo chmod 600 /var/log/linxos-installation.log`.
- Si des personnes non autorisées ont pu le lire, change le mot de passe du compte avec [passwd](https://manpages.debian.org/trixie/passwd/passwd.1.en.html) et remplace ce mot de passe sur les autres services où il aurait été réutilisé.
- Pour une installation chiffrée, la phrase LUKS initiale peut aussi être concernée. Le changement de mot de passe du compte ne change pas cette phrase. Sauvegarde les données avant toute modification des clés et suis les [précautions de Debian pour LUKS](https://manpages.debian.org/trixie/cryptsetup-bin/cryptsetup-luksChangeKey.8.en.html). Fais vérifier la partition à traiter en cas de doute.
- Vérifie les copies déjà partagées et les anciennes sauvegardes. Une restauration système Lynx laisse le volume des journaux en place.

## Dans la nouvelle image

L’installateur désactive le traçage avant la lecture des paramètres. Il crée son journal en mode 0600 et le copie avec ces mêmes droits. Les essais QEMU vérifient le propriétaire, les permissions et l’absence du secret de test. L’artefact de mesure extrait uniquement les étapes et les durées. Le correctif ne modifie aucun fichier d’une installation antérieure.
