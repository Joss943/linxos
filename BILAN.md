# Bilan — sprint interfaces

## État

Code préparé sur `sprint-interfaces`, à partir de `main` (`f97d554`). Commits, captures et chiffres finaux seront ajoutés après CI. Aucun merge sur `main` n’est prévu.

## Fonctions livrées dans le candidat

- Calculatrice Rust locale dans Spotlight macOS et la palette Expert : opérateurs usuels, parenthèses, nombres décimaux, pi/e et copie du résultat.
- Centre de réglages rapides en tuiles 2 × 6 dans Windows et macOS; actions existantes et index préservés.
- Moniteur bureau automatique : Expert visible par défaut; Windows/macOS masqué par défaut; l’utilisateur peut conserver `on`/`off` ou rétablir `auto`.
- Workflow aperçu : séparateur RAM Xvfb/session, calcul et copie vérifiés, géométrie de la grille contrôlée, Lite encore démarré et capturé.

## Chiffres avant/après

| Interface | Avant (PSS de session, Mo) | Après | Cible du brief | Statut |
|---|---:|---:|---:|---|
| Expert | 99 hors Xvfb dans l’aperçu de référence | à mesurer | ≤180 | Mesures non comparables aux valeurs README sans clarification méthodologique. |
| Windows 11 | 136 hors Xvfb; 4 Mo du moniteur | à mesurer | ≤250 | Mesure QEMU/aperçu à refaire. |
| macOS Tahoe | 129 hors Xvfb; 4 Mo du moniteur | à mesurer | ≤300 | Mesure QEMU/aperçu à refaire. |
| Lite | 74 hors Xvfb | à mesurer | démarrage vérifié | Aucun changement visuel voulu; non-régression à confirmer CI. |

## Écarts restants

- Fidélité native non prouvée faute d’OS Windows/macOS réel et de captures à résolution identique.
- Spotlight n’a ni résultats fichiers, aperçus ni groupes natifs; dock pas magnifiable; Liquid Glass non reproduit.
- Snap Layouts ne s’ouvre pas au survol du bouton agrandir.
- RAM/QEMU, ISO, captures et branche `review` à ajouter après exécution des workflows.

## Suite demandée

Après fermeture de ce sprint interfaces, traiter les briefs suivants sur une branche distincte `sprint-systeme`: fonctions du socle, puis remplacement des applications préinstallées par FreeOffice et Brave Origin sur toutes les interfaces, avec vérification de licences, taille ISO et tests hors ligne appropriés.
