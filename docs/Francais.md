# SaddleGear · Sacoches et tenues à moto dans GTA VI

[**Télécharger la v1.0.1 (ZIP)**](https://github.com/banane-dev/GTA6-SaddleGear-Motorcycle-Stash/releases/download/v1.0.1/SaddleGear-1.0.1-VODKA.zip) · [ASI seule](https://github.com/banane-dev/GTA6-SaddleGear-Motorcycle-Stash/releases/download/v1.0.1/SaddleGear.asi) · [Notes de version](https://github.com/banane-dev/GTA6-SaddleGear-Motorcycle-Stash/releases/tag/v1.0.1)

[Réglages](#réglages) · [English](../README.md) · [Deutsch](Deutsch.md) · [Guide illustré des commandes](../assets/SaddleGear-Guide.jpg)

![Sacoche de moto, option de retrait de 2 000 $ et repère de la moto garée](../assets/SaddleGear-Cover.jpg)

**Transporte de l’argent et du butin à moto dans le mode Histoire de GTA 6.** Tu disposes de deux emplacements par défaut et tu peux en choisir jusqu’à dix. Sur une moto enregistrée à ton nom, tu peux aussi changer de tenue avec la roue d’équipement du jeu. Une icône de sac sur la carte et dans Scooter Bros t’aide à retrouver la moto chargée.

## Installation

**GTA VI en mode Histoire 1.0.2.1** sous Windows x64 (build 1794606036). Mode solo uniquement. Utilisez une seule version de ViceHook.

1. Faites une sauvegarde à part. Videz les sacs des autres mods de rangement moto. Fermez le jeu, désactivez ces mods, y compris BikeStash, et décompressez le ZIP.
2. Copiez `SaddleGear.asi`, `SaddleGear.ini` et `Localization\SaddleGear` dans **un seul** dossier.
   - **VISE avec son interface ViceHook** — utilisez `plugins` à côté de l’exécutable, y compris sur VODKA Continued avec VISE. Sur LarpMoreBetter, il s’agit généralement de `bin\plugins`.
   - **ViceHook autonome** sur VODKA, larp ou un autre environnement compatible — activez les mods natifs et utilisez le dossier `mods` actif contenant `ViceHook.dll`.
3. Conservez votre fichier INI lors des mises à jour. Fusionnez les dossiers Localization. Relancez le jeu en mode Histoire. En mode libre, placez-vous derrière votre moto à l’arrêt et repérez la commande des sacs. AutoStash est facultatif.

**Erreur 1114 ou 126 ?** Vérifiez que le chargeur fournit ViceHook et qu’il existe une seule copie de ce fichier ASI. Après redémarrage, consultez `Vise.log` pour VISE ou `ViceHook.log` pour ViceHook autonome.

Sauvegardez `SaddleGear.bags` avec vos parties. Les anciennes installations peuvent le conserver près de `ViceHook.dll`. Videz les motos avant de réduire la capacité ou de désinstaller le mod, et les motos non enregistrées avant de partir ou de recharger. Si deux fichiers existent, le mod les laisse intacts. Sauvegardez les deux et ne gardez que le fichier correspondant à votre partie dans les dossiers actifs.

**L’ASI seule** est identique à celle du ZIP. Elle contient les alertes en anglais et en allemand. Elle crée le fichier `SaddleGear.ini` au premier démarrage compatible s’il manque. Pour le français, installe les fichiers de langue du ZIP. Lors d’une mise à jour, ferme le jeu et remplace seulement l’ASI pour conserver tes réglages et tes sacs.

## Commandes

Gare la moto dehors, descends et place-toi juste derrière elle. La place du conducteur doit rester libre. Suis les indications à l’écran. Voici les commandes Xbox par défaut.

| Action | Commande |
| --- | --- |
| Ranger un sac | Approche-toi de l’arrière avec le sac et appuie sur **X** quand le jeu le propose. |
| Examiner ou récupérer un sac | Appuie sur **X** quand le jeu le propose. Sélectionne un sac, puis appuie sur **A** pour le prendre ou sur **B** pour revenir. |
| Changer de tenue | Sur ta **moto enregistrée**, maintiens **LB** et appuie sur **RB** pour accéder aux objets. Sélectionne le cintre en bas à droite. Utilise **LT** ou **RT** pour parcourir les tenues. |

Prépare tes tenues pour les véhicules dans une garde-robe. Les chapeaux, masques et lunettes ont leurs propres emplacements. La roue fonctionne même si la moto est vide. Si tu n’as rien à déposer, le jeu peut alors proposer uniquement l’équipement.

## Captures en jeu

| [Sac à l’arrière](../assets/screenshots/SaddleGear-Stash-Bag.jpg) | [Choix du sac](../assets/screenshots/SaddleGear-Bag-List.jpg) | [Repère de la moto](../assets/screenshots/SaddleGear-Bike-Marker.jpg) |
| --- | --- | --- |
| ![Sac avec 2 000 $ de billets marqués](../assets/screenshots/SaddleGear-Stash-Bag.jpg) | ![Sac sélectionné avec 540 $ de bijoux et 2 000 $ de billets marqués](../assets/screenshots/SaddleGear-Bag-List.jpg) | ![Icône turquoise de moto avec un sac au-dessus du véhicule](../assets/screenshots/SaddleGear-Bike-Marker.jpg) |

La jauge indique le remplissage du sac sélectionné. La deuxième capture montre un sac de 2 540 $ et une autre ligne à 0 $. Le prix seul ne permet pas de savoir si un sac est vide.

## Réglages

Ferme le jeu, modifie la section `[SaddleGear]` de [`SaddleGear.ini`](../src/SaddleGear.ini) et relance complètement le jeu. Le journal `Vise.log` ou `ViceHook.log` indique le nombre d’emplacements au démarrage. Utilise `1` pour activer une option et `0` pour la désactiver. Chaque valeur numérique absente ou incorrecte reprend sa valeur par défaut.

| Option | Défaut | Effet |
| --- | --- | --- |
| `StashSize` | `2` | Choisis **2, 4, 6, 8 ou 10** emplacements par moto. La capacité de chaque sac reste la même. |
| `AutoPack` | `1` | Regrouper les objets compatibles sur une même moto. |
| `PackDelayMs` | `1500` | Temps d’attente après stabilisation de l’inventaire avant le regroupement ou le nettoyage, de 500 à 10 000 ms. |
| `RemoveEmptyBags` | `1` | Retirer les sacs vides après vérification, même si le regroupement est désactivé. |
| `ShowBags` | `1` | Afficher jusqu’à deux sacs à l’arrière, sans modifier l’inventaire. |
| `ItemsWheel` | `1` | Activer la page des objets de la roue LB sur une moto enregistrée. |
| `ShowBagIcons` | `1` | Afficher le sac sur le repère de la moto et dans Scooter Bros. |
| `ShowStashValue` | `1` | Afficher la valeur maximale du butin sur la carte du menu pause. |
| `KeepParked` | `1` | Garder temporairement jusqu’à quatre motos chargées non enregistrées dans la session. |
| `Language` | `Auto` | Suivre la langue du jeu pour cinq alertes. `fr` sélectionne le français. Le ZIP contient 18 langues. Le jeu gère les textes de l’inventaire. |

Pour **six places sans regroupement automatique**, modifie les lignes existantes en `StashSize=6` et `AutoPack=0`. Indique aussi `RemoveEmptyBags=0` pour désactiver le retrait des sacs vides par SaddleGear. AutoStash garde ses propres réglages.

> [!IMPORTANT]
> **Avant de réduire le nombre de places**, conserve une copie des sauvegardes et de `SaddleGear.bags` et vide les motos enregistrées concernées dans chaque partie. Si un sac occupe une place au-delà de la limite, SaddleGear conserve les données et bloque l’accès au rangement de cette moto. Rétablis `StashSize=10`, relance complètement le jeu, charge la bonne sauvegarde et récupère les sacs avant de réduire à nouveau le nombre de places.

## Sacs, icônes et sauvegardes

- **Regroupement automatique.** Après quelques secondes, à l’arrêt ou en roulant, SaddleGear transfère des objets entiers vers les sacs les plus remplis, dans la limite de la place et des quantités autorisées. Le surplus reste dans son sac d’origine. Si le jeu refuse de retirer un sac vide, l’emplacement reste occupé.
- **Bagages visibles.** Deux sacs au maximum apparaissent de part et d’autre de la selle, même avec dix emplacements. Les sacs reculent pour laisser de la place au passager. Leur affichage peut prendre un instant. Vérifie le contenu dans l’inventaire.
- **Motos enregistrées.** Une icône de sac remplace l’initiale du personnage sur le repère existant et dans la ligne correspondante de l’application Scooter Bros. L’icône précédente revient une fois la moto vide. Les repères ambigus et les alertes de réparation ou de mise en fourrière restent intacts.
- **Valeur maximale du butin.** Sélectionne ta moto sur la carte du menu pause. Le montant additionne les meilleures offres en argent pour chaque objet de tous les sacs. Un acheteur peut proposer moins. La ligne reste masquée à zéro. Elle peut aussi manquer si la moto est mal identifiée, si le cache est plein ou si une alerte est prioritaire.
- **Conserve `SaddleGear.bags` avec tes sauvegardes.** Pour retrouver les sacs, le mod recoupe la moto enregistrée, l’inventaire et l’heure du jeu. Attends quelques secondes avant de sauvegarder. Une partie plus ancienne ou un inventaire différent peuvent empêcher la restauration.
- **Motos non enregistrées.** Les sacs restent dans le monde en cours. Le mod peut y maintenir temporairement jusqu’à quatre motos chargées. Vide-les avant de t’éloigner, de les mettre au garage ou de recharger une partie. Une moto détruite peut perdre son contenu.

> [!IMPORTANT]
> En cas d’alerte, vérifie tous les emplacements et `Vise.log` ou `ViceHook.log` **avant de sauvegarder**. Si un transfert reste sans confirmation, le regroupement s’arrête. Le mod ne relance ni n’annule automatiquement ce transfert. Évite de recharger les plugins pendant l’opération.

SaddleGear utilise les transactions d’inventaire du jeu et écrit son propre fichier de sacs. Les changements sauvegardés par le jeu peuvent persister. Récupère les sacs avant de vendre leur contenu.

## Compatibilité et limites

- **AutoStash** est facultatif. Avec l’interface `AutoStashReserveBikeV1`, SaddleGear réserve l’inventaire de la moto pendant le transfert, même quand tu montes en selle. Garde les noms des deux ASI. Avec les versions plus anciennes, attends la fin du regroupement avant de monter.
- Le mod propose [19 profils](../src/fit.hpp) et une position par défaut pour les autres motos compatibles. Certains pots d’échappement, carénages ou coffres peuvent traverser les sacs. Les vélos, trottinettes électriques, scooters de mobilité et fauteuils roulants sont exclus.

## Dépannage et désinstallation

Si une action manque, vérifie la version du jeu, le journal, ta position et les autres mods. La roue et l’icône nécessitent une moto enregistrée. L’affichage sur la carte et le téléphone peut tarder à s’actualiser. Le rangement peut rester disponible si une fonction d’affichage est désactivée.

Pour **désinstaller** SaddleGear, vide les motos, attends la fin des transferts, sauvegarde manuellement et ferme le jeu. Retire `SaddleGear.asi`, `SaddleGear.ini` et uniquement le sous-dossier `Localization\SaddleGear`. Conserve une copie de `SaddleGear.bags` le temps de vérifier ton inventaire.

## Images et crédits

La couverture et le guide associent des captures en jeu à des icônes générées par IA.

SaddleGear de **banane-dev** est adapté de [BikeStash 0.14.0 par matstar862](https://github.com/matstar862/BikeStash/tree/466b7775b06b8b43fdefec98471229b82e195517). [Crédits et mentions](../NOTICES.txt) · [Licences de BikeStash](../BIKESTASH-LICENSES.txt) · [Licence de MinHook](../vendor/minhook/LICENSE.txt)
