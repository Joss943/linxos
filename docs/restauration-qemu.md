# Vérification du retour arrière

La branche système enchaîne la fabrication de l’ISO et le test QEMU. Pour rejouer une image antérieure, choisir **Tester l’ISO (QEMU)** dans GitHub Actions et indiquer `run:` suivi du numéro de la construction. Le test vérifie la somme SHA-256 si l’artefact contient son manifeste.

1. L’installateur crée le premier instantané Btrfs. Le test lit les métadonnées et le menu GRUB du disque.
2. Les démarrages ordinaires utilisent des écritures temporaires. Une sonde recueille les mesures de mémoire et de démarrage, crée un instantané manuel et vérifie le menu actualisé.
3. Le scénario de panne travaille sur une copie de l’image disque de la CI. Il renomme le Docteur dans la racine courante, dépose un témoin dans le volume personnel et choisit l’entrée GRUB existante de l’instantané 1 par son titre.
4. La machine virtuelle privée de réseau vérifie la racine de l’instantané, lance la vraie commande de restauration puis redémarre. Le test attend la racine normale, le témoin personnel, le Docteur restauré, LightDM et la politique de refus par défaut du pare-feu.
5. Le journal série `retour.log` doit contenir `LYNX_SNAPSHOT_BOOT_OK` puis `LYNX_RESTAURATION_OK`. Le test expire après cinq minutes. Un échec du second démarrage ou un code de retour incorrect bloque la validation.

Ce scénario ajoute un service de test dans l’instantané de la copie jetable pour piloter les deux démarrages. Il ne simule ni une panne matérielle ni la perte de la partition EFI. Le chemin avec chiffrement LUKS possède un test distinct d’installation et de connexion. Il ne prouve pas une restauration chiffrée.

Les instantanés système de Lynx excluent `/home` et `/var/log`. Une sauvegarde séparée des documents reste indispensable.
