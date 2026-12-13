# Réglages rapides

Le panneau existant garde ses douze actions (réseau, mode avion, éclairage, notifications, effets, moniteur, son, thème et paramètres). Dans les profils Windows et macOS, Rofi les affiche désormais dans une grille de deux colonnes et six rangées, largeur 440 px.

L’index des entrées est conservé pour que les actions clavier existantes continuent de viser les mêmes commandes. Cette vue ne reproduit pas encore les curseurs séparés du Centre de contrôle macOS ou de Windows, et ne règle pas la luminosité de l’écran.

Le moniteur système est automatique par profil : visible dans Expert, caché dans Windows et macOS. Le lanceur XDG lit cette préférence à la connexion; la session Lite garde son démarrage actuel. Pour le changer, cliquer sur **Moniteur** dans les réglages rapides, ou lancer `linxos-interface --moniteur on|off`. `linxos-interface --moniteur auto` restaure le choix du profil. Les choix explicites restent mémorisés après un changement d’interface.

L’aperçu CI prend une capture Windows et une capture macOS et refuse un panneau plus étroit que 420 px. Les images finales et PSS correspondants seront consignés dans `AUDIT.md` après CI.
