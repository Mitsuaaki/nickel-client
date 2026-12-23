# Nickel 3.0.0 · essai local des PR

Cette version locale reprend les 201 modules de la copie de test précédente. Le lanceur et le menu en jeu doivent tous deux afficher **v3.0.0**. Pour distinguer cette copie de la précédente, vérifie la présence de la ligne « Menu du profil Minecraft » dans les paramètres du lanceur.

Merci à [@marep4539](https://github.com/marep4539) pour les PR #44 à #47. Les trois dernières sont intégrées avec les corrections locales. La #44 est partielle. Les fonctionnalités de compte et les limites sont décrites ci-dessous.

## Pour commencer

1. Copie le dossier `release-3.0.0-PR` sur le disque local de la VM ou extrais le ZIP dans un dossier séparé. Si Nickel est déjà chargé dans Minecraft, sauvegarde ton monde et quitte le jeu normalement avant le prochain essai.
2. Lance le `Nickel.exe` de ce dossier. Utilise un monde local jetable et un profil de configuration de test. Garde tes objets importants à l’écart. Les versions de Minecraft de référence sont 1.26.70.3 et 1.26.71.1.
3. Vérifie que le menu affiche **Auto Sword** et **Block Aim Assist**. Teste un module à la fois, puis les combinaisons que tu utilises. Les noms anglais ci-dessous servent à retrouver les modules.

## Les quatre PR

| PR | Essai | Résultat attendu |
| --- | --- | --- |
| #45 · Player → Inventory Tweaks | Dans un coffre de test, épingle une case avec Alt + clic gauche. Fais Alt + Tab, reviens et trace un rectangle avec Alt + Maj + glisser gauche. | L’épingle reste visible dans le même coffre. L’aperçu précède le déplacement. Une pile modifiée avant le relâchement annule la sélection. Un autre coffre ne reprend pas les épingles du premier. |
| #46 · Utility → Background FPS | Choisis 10 FPS, passe sur une autre fenêtre, puis reviens au jeu. | La limite s’applique en arrière-plan et se retire au retour. |
| #46 · Settings → Keybinds | Associe une touche libre à une commande locale inoffensive telle que `.path stats`. Essaie Toggle, Hold et Hold Off. Relâche la touche après Alt + Tab. | Une action par transition. Aucun déclenchement différé au retour. Le maintien d’un module restaure son état initial. |
| #47 · Combat → Crit Helper | Active Show timing. Sur une cible autorisée dans un monde de test, attaque en sautant avec Espace, puis réessaie en changeant d’objet avant la descente. | L’indicateur explique le délai et le changement d’objet annule le coup en attente. L’option Players Only exige un second joueur. |
| #44 · Compte Xbox | Au menu titre, appuie sur F4, ouvre la confirmation de déconnexion et annule avec Échap. | Aucun changement de compte après annulation. Les actions de compte restent indisponibles en monde. Les contrôles Xbox restent séparés de la connexion aux serveurs. |

## Vérifications complémentaires

- **#44** — dans les paramètres du lanceur, le bouton de déconnexion sous le gamertag est facultatif. Il demande confirmation et modifie le menu installé de Minecraft 1.26.71.1, jeu fermé. Pour un essai sans changement, annule la confirmation. Si tu choisis de l’activer, le bouton Restaurer remet le menu d’origine.
- **#44** — dans Utility → Spoofer, l’aperçu invité affiche une étiquette fictive `TEST-G` qui change entre les sessions. Elle reste sur l’écran. La connexion invitée et la rotation des identifiants transmis au serveur ne sont pas incluses.
- **#46** — affecte deux commandes locales à une touche en mode Toggle. Exécute la première, change de fenêtre puis reviens. La seconde doit être la prochaine. Essaie ensuite d’affecter cette touche à un module, puis l’inverse. Les deux conflits doivent être refusés.
- **#47** — active Auto Sword et Crit Helper ensemble. Vérifie que le coup en attente tient compte de l’épée choisie. Sélectionne ensuite une autre case à la main et vérifie l’annulation du coup.

## Les signalements à vérifier en premier

- **Inventory Move** — avance en maintenant ta touche habituelle, ouvre l’inventaire puis ferme-le sans relâcher. La marche doit continuer. Relâche la touche, puis recommence en changeant de fenêtre. La marche doit s’arrêter à chaque fois.
- **Schematics** — charge une construction avec une bûche, un escalier et une dalle en bois. Compare une orientation correcte, un axe inversé et une autre essence. Vérifie aussi le nombre de matériaux restants après une rotation et un miroir.
- **Settings → Schematics** — active Auto place et Remplir depuis l’inventaire, désactive Ghost place. Laisse une case libre dans la barre et garde les matériaux dans le sac. Maintiens le clic droit. Si le premier matériau manque, un autre disponible doit être proposé. Une barre pleine ne doit perdre aucun objet.
- **Path Finder** — dans une mine de test, active Visible Only. Remplace un minerai par un bloc plein, avec un deuxième minerai visible et un troisième caché. Le premier doit être abandonné, le deuxième choisi et le troisième ignoré. Vérifie aussi le retour du minerai et la réception directe dans l’inventaire avec le ramassage normal.

## Autres réglages

- **Player → Fast Use** — compare les délais d’utilisation et de canne à pêche à 0 puis 150 ms. Coche les protections des consommables et des armes à charge. Vérifie une pomme, un arc et une canne. Le réglage agit sur le délai local dans les limites du jeu.
- **Combat → Auto Clicker et Right Clicker** — teste Pause pendant l’utilisation et Préserver les actions longues. Le clic droit doit laisser finir l’action sans secousse du premier module.
- **Utility → Block Aim Assist** — bloc en main, approche doucement du bord d’une face avec le clic droit. Le mouvement doit rester léger et s’arrêter sur une face déjà visée. L’aide ne déclenche aucun clic.
- **Combat → Auto Sword** — place deux épées de dégâts différents dans la barre et essaie une attaque manuelle avec un autre joueur consentant en local. Vérifie la sélection dès le premier coup et l’absence de transfert depuis le sac.
- **Combat → Throw Aimbot** — active Objets appris après avoir enregistré un projectile personnalisé dans Trajectories. Un objet inconnu doit rester ignoré.
- **Visuals → Base Finder** — active Contours au sol sur une zone déjà détectée. Le contour est posé sur la surface du chunk et reste en place quand tu bouges. Avec Hauteur des contours → Tes pieds, il est à hauteur du joueur et sans remplissage. Vérifie aussi le retour à l’affichage détaillé en désactivant l’option.

Si quelque chose bloque, note la version du jeu, le module et ses options, les étapes, le résultat et l’heure. Une courte vidéo ou le fichier de construction sans données privées aidera à reproduire le problème.
