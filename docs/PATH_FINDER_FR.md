# Path Finder · guide de test 2.8.0-beta

Utilise Nickel 2.8.0-beta (ou plus récent).

## Essai rapide dans une mine à régénération

1. Dans **Movement → Path Finder**, active **Visible uniquement** et **Minage intelligent**. Laisse **Minage rapide** désactivé pour tester le ramassage automatique.
2. Envoie `.mine emerald 10` dans le chat. Ce filtre inclut les minerais d’émeraude ordinaires et ceux des abîmes. Pour ne viser que le premier type, utilise `.mine minecraft:emerald_ore 10`.
3. Surveille le viseur quand le bloc se transforme en pierre. Le Pathfinder doit abandonner ce bloc et choisir une autre émeraude visible. Si aucune cible n’est disponible, il attend. Un minerai qui réapparaît peut redevenir une cible.
4. Tape `.path stats` pendant la tâche pour lire le compteur. Tape `.stop` pour tout arrêter.

### Commandes utiles

| Commande | Effet |
|---|---|
| `.mine` | Utilise la liste des blocs configurés dans le module. |
| `.mine emerald` | Continue à chercher des émeraudes sans limite de quantité. |
| `.path area 100 60 -30 125 73 -6` | Sélectionne les blocs compris entre deux coins opposés. Remplace ces nombres par tes coordonnées X Y Z. |
| `.path area` | Affiche la sélection en cours. |
| `.path area clear` | Supprime la délimitation et recalcule les cibles de la mine en cours. |
| `.path status` | Donne l’état, l’activité et les étapes restantes du trajet calculé. |
| `.path stats` | Affiche les changements de bloc, les gains d’objets observés quand ils sont suivis, la durée active et, après 10 secondes, le rythme estimé par heure. |
| `.path pause` et `.path resume` | Suspendent puis reprennent la tâche. Une pause volontaire reste en vigueur jusqu’à la reprise. |
| `.path recalc` | Oublie le trajet et repart de la position actuelle en gardant la tâche. |
| `.stop` | Arrête la tâche. La zone reste disponible pour la commande suivante. |

Les deux coins de la zone sont inclus. Leur ordre est libre et les coordonnées négatives sont acceptées. La zone limite les blocs à miner. Le personnage peut marcher à l’extérieur pour contourner un obstacle. Une zone active interdit de creuser ou de poser des blocs pour tracer le chemin de minage. Elle s’efface à la désactivation du module ou en quittant le monde ou la dimension. Elle ne s’applique pas à `.chop`, `.goto` ou `.tunnel`.

## Réglages

| Réglage | Comportement |
|---|---|
| Visible uniquement | Actif par défaut. Exige une ligne de vue vers le centre d’une face. Interdit de creuser ou de poser des blocs pour avancer pendant `.mine`. Pour retrouver le minage souterrain, désactive cette option, enlève la zone et autorise la casse. |
| Minage intelligent | Actif par défaut. Compare la distance, le déplacement estimé et la rotation. Donner la priorité aux blocs à portée évite des allers-retours inutiles. |
| Minage rapide | Désactivé par défaut. Privilégie les rotations courtes et saute systématiquement le ramassage. |
| Déplacements fluides | Actif par défaut. Anticipe la direction du prochain segment à pied et ralentit avant un virage serré. |
| Reprise automatique | Active par défaut. Recalcule le trajet après une interruption temporaire, par exemple la fermeture du menu Nickel ou la fin d’un déplacement manuel. Si elle est désactivée, utilise `.path resume`. |
| HUD du trajet | Actif par défaut. Affiche la commande, la cible et la distance directe approximative quand elles sont connues, ainsi que les blocages récents. Il se déplace dans l’éditeur du HUD. |
| Statistiques de minage | Actives par défaut. Sous la cible, la ligne `12/50 | 1:00 | 720/h` signifie 12 blocs sur 50, une minute active, soit 720 blocs par heure à ce rythme. Les pauses sont exclues et l’attente de réapparition est comprise. |

Si le jeu change de monde, de dimension ou de personnage local, le Pathfinder arrête la tâche. Après une mort, la reprise automatique ne fonctionne que si le même personnage et le même monde restent disponibles.

## Ramassage et comptage

En mode normal, le client compare les quantités par type d’objet dans les 36 cases de la barre rapide et de l’inventaire. Il détecte une unité ajoutée à une pile existante. Réorganiser des piles ou user la pioche ne suffit pas à déclencher un gain. Pour une émeraude, il cherche l’émeraude ou le bloc de minerai d’origine obtenu avec Toucher de soie. Un gain de terre ne compte donc pas. Les objets de certains serveurs personnalisés peuvent échapper à cette règle.

- Si l’émeraude se transforme directement en pierre, le client relâche le bloc. Il n’avance pas pour aller chercher une récompense dans la pierre.
- Si le bloc laisse de l’air, le client cherche un objet près du point miné, dans un rayon de 1,5 bloc. Les piles présentes avant la casse sont ignorées, sauf si leur quantité augmente. Quand un ramassage est nécessaire, le client attend au plus huit ticks en mode visible, quatre sinon, pour voir apparaître l’objet. Il avance seulement vers un objet détecté. Le trajet s’arrête si l’objet disparaît, si le gain est détecté ou si le bloc redevient solide.
- Quand tout l’inventaire est occupé, une pile incomplète du produit attendu peut encore permettre de continuer pour un minerai unique reconnu. Essaie par exemple une pile de 63 émeraudes avec toutes les autres cases occupées. Les objets personnalisés ou non empilables et les filtres multiples sont moins prévisibles.
- Si **Auto Eat** est activé en plus du réglage du Pathfinder, le module séparé gère les repas.

La limite de `.mine emerald 10` correspond à dix blocs ayant changé après le début du minage. La mention `items observed` compte séparément les gains compatibles observés dans l’inventaire. Un autre joueur peut casser la cible. Un crédit très tardif peut arriver après la sélection suivante, et deux gains identiques simultanés peuvent se confondre. Les compteurs ne prouvent donc pas l’origine d’une récompense.

## Autres modes

- `.goto x y z` actualise le chemin quand le sol disparaît ou qu’un obstacle apparaît. Après trois utilisations sans effet d’une porte, le Pathfinder cherche un détour.
- `.follow nom 3` anticipe brièvement la marche de la cible. Une téléportation, un demi-tour ou la perte de la cible annulent cette anticipation. La distance d’arrêt se base sur la position observée.
- `.build` privilégie les travaux à portée, les faces avec support, les trajets courts et la réutilisation du matériau précédent. Le schéma doit être chargé et affiché.
- `.wander`, `.chop` et `.tunnel` bénéficient des corrections communes de déplacement et de reprise. Le mode **Visible uniquement** concerne seulement `.mine`.

## Scénarios à vérifier dans Minecraft

| Essai | Résultat attendu |
|---|---|
| Deux émeraudes voisines, puis l’une devient pierre et réapparaît | Passer à l’autre sans frapper la pierre, puis reprendre la première lorsqu’elle est visible. |
| Une émeraude cachée sous un bloc protégé | Aucun coup sur le bloc de couverture en mode visible. |
| Une émeraude créditée directement, puis un vrai objet au sol | Rester sur place dans le premier cas. Dans le second, approcher si nécessaire avec le minage rapide désactivé. |
| Une zone qui coupe une veine en deux | Miner seulement les blocs sélectionnés. Vérifier la limite au niveau des coins. |
| Un virage, une porte verrouillée et un obstacle ajouté en chemin | Ralentir, abandonner la porte après les tentatives et recalculer la route. |
| Déplacement manuel, ouverture du menu et pause explicite | Reprendre après les deux premières interruptions si l’option est active. Conserver la pause explicite. |
| Joueur qui change de direction, construction sur plusieurs étages | Vérifier le retour vers la cible réelle et l’ordre de pose du schéma. |

Les tests automatiques utilisent des mondes simulés. Le comportement sur le serveur de jeu et le rendu du HUD restent à vérifier en partie.
