---
title: Redwing
subtitle: Un studio d'enregistrement multipiste avec ses propres effets et instruments : audio, MIDI et plugins VST3 dans une seule fenêtre douce et sobre.
version: 0.18.0-rc
accent: #9a1713
cover: img/main.png
kind: Manuel de l'utilisateur
contents: Sommaire
manual: manuel
version_label: Version
---

# Bienvenue dans Redwing

Redwing est un studio d'enregistrement multipiste. Vous enregistrez ou importez du son, jouez du MIDI, mixez le tout sur une console et utilisez n'importe quel plugin VST3 comme effet ou comme instrument. Son interface est plate et dense, dans l'esprit de Reaper, et ses raccourcis par défaut suivent aussi ceux de Reaper : ils sont faciles à apprendre, et tous peuvent être modifiés.

![La fenêtre principale : la liste des pistes et la timeline en haut, la console en bas.](img/main.png)

### Ce qu'il vous faut

- Un Linux 64 bits (compilé et testé sous Ubuntu).
- Une interface audio (ou la carte son intégrée) pour l'enregistrement et la lecture.
- En option : un clavier MIDI et d'autres plugins VST3. Redwing fournit ses propres instruments et effets.

### Organisation de ce manuel

Les premiers chapitres vous mènent d'un projet vide à un mixage terminé. Les suivants couvrent le montage, les prises, le tempo, l'automation et le détail de chaque fenêtre. Viennent ensuite les plugins propres à Redwing : les effets, Synth, Drums, Mastering et les plus petits. Les derniers chapitres listent tous les raccourcis clavier, les dossiers et les licences.

Dans ce manuel, les noms des boutons, des menus et des potentiomètres sont donnés tels qu'ils sont écrits dans le programme (en anglais), et les explications sont en français.

!!! tip "Apprenez par le clic droit"
    Presque tout dans Redwing a un menu au clic droit : les pistes, les clips, les prises, la règle, les marqueurs, les fondus, les emplacements de plugins et les voies d'automation. Si vous vous demandez ce que vous pouvez faire d'un objet, faites un clic droit dessus.

## Installation

Redwing se compile à partir de ses sources et s'installe dans votre dossier personnel :

```
cmake -S . -B build-ninja -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-ninja --parallel
cmake --install build-ninja --prefix ~/.local
```

Cela installe le programme, son entrée de menu et ses plugins (dans `~/.vst3/Redwing`, où d'autres hôtes VST3 les trouvent aussi). Lancez-le depuis le menu ou avec `redwing`. Les sessions sont conservées dans `~/Music/Redwing`, les réglages dans `~/Redwing`. L'export MP3 nécessite le paquet `ffmpeg`.

# Premiers pas

## Démarrer une session

Un projet dans Redwing s'appelle une **session**. C'est un dossier contenant `session.redwing` et un dossier `Media` avec chaque enregistrement et chaque fichier importé. Les sessions sont conservées dans `~/Music/Redwing`, sauf si vous les enregistrez ailleurs ; une fois enregistrée, une session est sauvegardée automatiquement pendant que vous travaillez.

- **File → New session** (<kbd>Ctrl</kbd>+<kbd>N</kbd>) en démarre une vide.
- **File → Open session** (<kbd>Ctrl</kbd>+<kbd>O</kbd>) ouvre une session, ou un paquet d'un seul fichier.
- **File → Open recent** liste les dix dernières sessions enregistrées ; cliquez sur l'une d'elles pour l'ouvrir.
- Une nouvelle session n'est pas encore enregistrée : elle est conservée dans un dossier temporaire. **File → Save** (<kbd>Ctrl</kbd>+<kbd>S</kbd>) demande un nom la première fois ; la fermer sans enregistrer demande si vous voulez la garder.
- **File → Save as…** (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>S</kbd>) enregistre une copie sous un autre nom et vous continuez dans la copie.
- **File → Save as one file (.redwingz)** regroupe la session et tous ses médias dans un seul fichier que vous pouvez copier ou envoyer. Ouvrir un `.redwingz` le décompresse dans un nouveau dossier de session.
- **File → Rename session…** donne un nouveau nom à la session et déplace son dossier.
- **File → Restore from a backup** rétablit un état enregistré antérieur ; Redwing conserve des sauvegardes de la session à mesure que vous enregistrez.

## Configurer votre périphérique audio

Ouvrez **File → Options** (<kbd>Ctrl</kbd>+<kbd>P</kbd>) et choisissez la page **Audio and MIDI**. Choisissez le périphérique audio, la fréquence d'échantillonnage et la taille du tampon, et activez vos entrées MIDI. Un tampon plus petit signifie moins de latence quand vous jouez à travers des effets, et plus de charge pour l'ordinateur. Sous Windows, la liste des types de périphériques propose aussi les pilotes ASIO®, le meilleur choix pour une faible latence (ASIO est une marque déposée de Steinberg Media Technologies GmbH). En haut à droite de la fenêtre principale s'affichent la fréquence d'échantillonnage, la taille du tampon, la charge du processeur, la latence d'entrée et de sortie, et XRUN : le nombre de coupures depuis l'ouverture du périphérique. S'il augmente pendant que vous jouez, augmentez la taille du tampon. Les pistes qui ne s'alimentent pas entre elles sont traitées sur des cœurs de processeur différents.

Le **Safety fuse** (fusible de sécurité, sur la même page, activé par défaut à +6 dB) protège vos oreilles. Une piste qui devient plus forte que le niveau choisi est coupée aussitôt, avant que le son fort ne sorte ; baissez-la et appuyez de nouveau sur **M**. Si la sortie dans son ensemble dépasse ce niveau, tout devient silencieux jusqu'à ce que vous appuyiez sur **Turn sound on**. Le rendu vers un fichier n'est pas concerné. Le niveau est numérique (dBFS) : le volume dans la pièce dépend toujours de votre bouton de volume.

La fenêtre Options a quatre pages :

| Page | Ce qu'elle contient |
|---|---|
| **Audio and MIDI** | Périphérique, fréquence d'échantillonnage, taille du tampon, entrées MIDI. |
| **Plugins** | Dossiers de plugins, recherche des plugins VST3. |
| **Shortcuts** | Chaque raccourci clavier, réassignable. |
| **General** | Le dossier des nouvelles sessions, l'état de l'export MP3, **Remote control (API)**, la langue et le thème, et **Sessions** : à quelle fréquence une sauvegarde de la session est faite et combien sont conservées, combien de temps après une modification elle est enregistrée, combien d'étapes d'annulation sont conservées (plus d'étapes utilisent plus de mémoire), et si la dernière session s'ouvre au démarrage. |

## Votre premier enregistrement

1. Ajoutez une piste avec le bouton **+**, <kbd>Ctrl</kbd>+<kbd>T</kbd> ou **Edit → New track**.
2. Appuyez sur le bouton rond **R** de la piste pour l'armer. Faites un clic droit dessus pour choisir le canal d'entrée (ou une paire stéréo d'entrées, ou MIDI in).
3. Appuyez sur le bouton rouge **Record** (<kbd>Ctrl</kbd>+<kbd>R</kbd>). Jouez ou chantez.
4. Appuyez sur <kbd>Space</kbd> pour arrêter (le curseur reste là où vous vous êtes arrêté) ou sur <kbd>Enter</kbd> pour arrêter et ramener le curseur au début de l'enregistrement. L'enregistrement arrive sur la piste sous forme de clip. Redwing le décale plus tôt de la latence d'entrée de votre périphérique, pour qu'il soit calé sur ce que vous avez entendu.

Activez le **Metronome** (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>M</kbd>) pour avoir un clic. Faites un clic droit sur le bouton du métronome pour régler un décompte de quelques mesures avant le début de l'enregistrement, le son du clic, son volume et l'accent sur le premier temps.

## Modèles de pistes

**Edit → New track from a template** ajoute la ou les pistes enregistrées plus tôt avec **Save as a track template…** dans le menu d'un en-tête de piste. Un modèle conserve les plugins avec leurs réglages, le volume, le panoramique, la couleur et le routage entre les pistes enregistrées : sorties vers une autre piste, départs, sorties d'instruments et dossiers. Ce qui pointait vers une piste non enregistrée, et les sorties vers un périphérique, retournent au master. La même liste se trouve dans le menu du bouton **+** et dans le menu du clic droit sous la dernière piste.

Trois chaînes de voix sont fournies avec Redwing, en haut du même menu : **Voiceover**, **Podcast** et **Vocal**. Chacune ajoute une piste avec nos plugins déjà réglés (filtre passe-haut, réducteur de bruit, de-esser, égaliseur, compresseur, limiteur et d'autres) ; prenez les réglages comme point de départ et réglez le gate et le compresseur à l'oreille.

## Chaînes d'effets

Un modèle crée toujours une nouvelle piste. Pour mettre un ensemble de plugins sur une piste existante, ou sur le master, enregistrez-le comme chaîne : ouvrez le menu **+ plugin** et choisissez **Save chain as...**. Une chaîne ne conserve que les plugins, leur ordre, leurs réglages et leur bypass. **Load chain** dans le même menu les ajoute après les plugins déjà présents ; l'annulation les retire.

## Branches de projet

Une branche est une autre version de l'arrangement dans la même session : les pistes avec leurs clips, le MIDI, l'automation, les plugins et les réglages de faders, les marqueurs et le tempo. Les fichiers audio sont partagés, une branche ne coûte donc presque pas d'espace disque. Le canal master et le routage du master restent tels quels.

![Le bouton après la signature rythmique indique la branche dans laquelle vous êtes.](img/transport.png)

Cliquez sur le bouton après la signature rythmique dans la barre de transport. Le premier **New branch from here...** transforme ce que vous avez en **Main** et crée une copie dans laquelle vous pouvez essayer des choses. Choisir une autre branche dans la liste bascule vers elle, même pendant la lecture : le master se tait un instant puis revient, il n'y a donc pas de claquement. Les plugins que deux branches partagent restent chargés, ce qui rend le changement rapide.

**Take a track from...** copie une piste d'une autre branche dans celle-ci : tout, ou seulement ses clips et son automation, sa chaîne de plugins, ou son fader, panoramique, égaliseur, mute et solo. Une piste que vous avez supprimée ici revient entière. Prendre une piste est une seule étape d'annulation. Changer de branche efface l'historique d'annulation, comme l'ouverture d'une autre session, terminez donc d'abord ce que vous faites. **Rename this branch...** et **Delete a branch** sont dans le même menu ; la branche dans laquelle vous êtes ne peut pas être supprimée. Le contrôle à distance a des méthodes `branch.*`.

## Importer de l'audio et du MIDI

Faites glisser des fichiers audio (wav, flac, mp3, ogg, aiff) ou MIDI sur la timeline, ou utilisez **File → Import audio or MIDI files**. Un fichier MIDI crée une piste MIDI avec ses notes.

# La fenêtre principale

De haut en bas, la fenêtre comprend le menu, la **barre de transport**, la **timeline** avec ses en-têtes de pistes, et un **panneau du bas** qui montre la console, le piano roll ou le graphe de routage.

## Barre de transport

De gauche à droite : **New track**, aller au début, arrêt, lecture, enregistrement, l'affichage de la position (mesures et temps, minutes et secondes), le **tempo** et la **signature rythmique**, et des boutons pour **loop**, **metronome**, **snap to grid** (avec la liste **grid** à côté) et **input monitoring**. À droite s'affichent la fréquence d'échantillonnage, la taille du tampon, l'utilisation du processeur et la latence du périphérique.

![La barre de transport : commandes de lecture, l'horloge, le tempo, la signature rythmique, le bouton de branche et la grille.](img/transport.png)

**Lecture, pause et arrêt.** Le bouton **Play** lance la lecture à partir du curseur et ne fait rien d'autre. <kbd>Space</kbd> est la pause : elle s'arrête là où vous avez appuyé, et un nouvel appui reprend à partir de là. <kbd>Enter</kbd> est l'arrêt : il arrête et remet le curseur là où la lecture avait commencé, quelle que soit la façon dont vous l'avez lancée. <kbd>Ctrl</kbd>+<kbd>R</kbd> démarre et arrête l'enregistrement. Ces touches fonctionnent aussi dans les fenêtres de plugins, une fois que vous avez cliqué dans l'un de nos plugins ; dans un champ de texte, elles écrivent comme d'habitude.

## Pistes et en-têtes

Chaque en-tête de piste montre le nom, un curseur de volume avec sa valeur, un bouton de panoramique, **M** (mute), **S** (solo), le **R** rond (armer pour l'enregistrement), un indicateur de niveau, le bouton **FX** (la chaîne de plugins) et **Env** (voies d'automation). Le numéro de la piste dans le projet (à partir de 1, les dossiers comptent) est dessiné en grand et en pâle derrière les commandes, dans l'en-tête et dans la tranche de la console. Faites glisser le bord droit de la zone des en-têtes pour l'élargir. Faites glisser le **bord inférieur** d'une piste pour changer sa hauteur ; une piste plus haute a de plus grandes commandes. Double-cliquez sur le bord pour revenir à la hauteur commune, et utilisez <kbd>Ctrl</kbd> + molette au-dessus de la liste des pistes pour changer la hauteur commune. Au-dessus du volume ou du panoramique d'un en-tête, la molette fait défiler les pistes comme d'habitude ; maintenez <kbd>Ctrl</kbd> pour changer la valeur avec la molette (<kbd>Ctrl</kbd>+<kbd>Shift</kbd> pour des pas fins).

Une piste très basse (moins de 40 pixels) garde une seule ligne : le nom, **M**, **S** et le volume ; **R**, **FX** et le bouton de panoramique s'y ajoutent quand l'en-tête est assez large.

Sous la dernière piste, double-cliquez pour ajouter une piste, ou faites un clic droit pour le menu d'ajout (**New track**, **New drum kit**, **Import**, **Paste here**). Faites glisser un en-tête par le nom de la piste pour réorganiser les pistes.

**Choisir plusieurs pistes.** <kbd>Ctrl</kbd>+clic sur un en-tête ajoute une piste à la sélection ou la retire, <kbd>Shift</kbd>+clic sélectionne tout depuis la dernière piste choisie jusqu'à celle-ci ; un clic simple sélectionne de nouveau une seule piste. Les pistes choisies ont un cadre. Alors **M**, **S** et **R** de l'une d'elles les basculent toutes, les curseurs de volume et de panoramique les déplacent toutes de la même quantité, **Colour**, **Move into folder**, **Delete** et **Save as a track template…** du menu clic droit agissent sur toutes (une seule étape d'annulation), et faire glisser un en-tête les déplace ensemble, en gardant leur ordre.

Un clic droit sur un en-tête offre :

- **Rename**, **Colour**, **Plugins…**
- **Freeze track** et **Bounce in place** (voir le chapitre sur le freeze, le bounce et les stacks).
- **Save as a track template…** (la piste, ou toutes les pistes choisies, avec leurs plugins et réglages, volume, panoramique, couleur et le routage entre elles, prête pour n'importe quel projet).
- **Add track inside**, **Move into folder**, **Take out of folder** et **Make a summing stack**.
- **New track for an instrument output**, pour un instrument à plusieurs sorties (voir Plugins et VST3).
- **Play an instrument output on this track** : cette piste, déjà présente, reçoit une sortie d'un instrument à plusieurs sorties. Choisissez de nouveau la sortie cochée pour la retirer. Un départ de cet instrument vers cette piste est supprimé, car il ajouterait l'instrument entier par-dessus.
- **Detect chords** et **Remove chords** (voir Accords).
- **Duplicate track** (avec plusieurs pistes choisies, **Duplicate the chosen tracks**) : copie la piste avec ses clips, plugins, enveloppes et routage juste après elle, nommée « … copie ». Sur un dossier, elle copie aussi les pistes à l'intérieur. Une seule étape d'annulation. Aussi dans le menu **Track → Duplicate the selected tracks** (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>D</kbd>).
- **Delete track** (peut être annulé). Sur un dossier, **Delete track with the tracks inside** supprime le dossier entier.

Une piste **gelée** est teintée de bleu et marquée FROZEN dans son en-tête.

## Panneaux

Quatre vues se partagent le panneau du bas ; changez avec les boutons situés dessous ou avec le menu **View** :

- **Mixer** : une tranche pour chaque piste et pour le master.
- **Piano roll** : l'éditeur du clip MIDI sélectionné.
- **Routing** : le rack, où chaque liaison du projet est un câble.
- **Keyboard** : un clavier MIDI joué à la souris. Il joue, et enregistre, les pistes MIDI armées ; si aucune n'est armée, il joue la piste sélectionnée.

Les deux autres icônes ferment le panneau du bas et déplacent sa vue dans une fenêtre à part (le panneau se masque) ; un glissement du bord supérieur du panneau du bas change sa taille. <kbd>Alt</kbd>+<kbd>M</kbd> affiche ou masque la console.

**Faites glisser une fenêtre dans le panneau du bas** par son en-tête : une vue détachée. Déposez-la sur le panneau ouvert, ou au bord inférieur de la fenêtre principale à l'endroit où un panneau fermé s'ouvrirait (l'endroit s'éclaire). Redwing retient la disposition.

Quand la console est trop basse pour tout afficher, ses tranches abandonnent des commandes, les moins utilisées d'abord : la liste de plugins se replie en un seul bouton **FX** avec leur nombre (il ouvre la chaîne de plugins), puis la sortie et les départs disparaissent, puis la valeur en dB (elle s'affiche pendant que vous déplacez le fader), le bouton de panoramique et le bouton de plugin. Le nom, le fader, l'indicateur de niveau et **R**, **M**, **S** restent toujours.

**La ligne d'état.** À droite des boutons de panneaux, en bas de la fenêtre, se trouve une ligne de texte. Elle affiche l'aide de la commande sous la souris et, à défaut, le dernier message (un nouveau est mis en valeur quelques secondes, puis s'estompe). Un clic dessus ouvre la liste des derniers messages avec leur heure.

## Zoom, défilement et suivi

<kbd>Ctrl</kbd> + molette zoome dans le temps. <kbd>+</kbd> et <kbd>-</kbd> zooment avant et arrière, <kbd>F</kbd> zoome pour afficher tout le projet. La molette fait défiler vers le haut et le bas, <kbd>Shift</kbd> + molette (ou une molette latérale) fait défiler dans le temps, tout comme la barre sous les voies. Avec **Follow the playhead** activé, la vue défile d'elle-même pendant la lecture.

**Spectrogramme.** **Affichage → Spectrogramme dans les clips audio** dessine chaque clip audio sous forme de spectrogramme à la place de la forme d'onde : le temps va de gauche à droite, la hauteur vers le haut (logarithmique, de 30 Hz à 20 kHz), et le volume de chaque hauteur est la couleur, du sombre (faible) en passant par le violet et l'orange jusqu'au jaune pâle (fort). Il montre ce qu'une forme d'onde cache : les notes d'un accord, un ronflement, un souffle, une coupure à 16 kHz dans un MP3. Les étiquettes du bord gauche donnent la hauteur (1 kHz, et 100 Hz et 10 kHz si la piste est assez haute ; une piste très haute ajoute 200 Hz, 500 Hz, 2 kHz et 5 kHz). Le gain, les boucles et l'étirement du clip sont pris en compte comme pour la forme d'onde. L'image est calculée une fois par fichier en arrière-plan et le choix est enregistré avec le projet.

# Éditer les clips

## Sélectionner, déplacer et rogner

Cliquez sur un clip pour le sélectionner, <kbd>Shift</kbd>-clic ou <kbd>Ctrl</kbd>-clic pour l'ajouter à la sélection, <kbd>Ctrl</kbd>+<kbd>A</kbd> sélectionne tout. Faites glisser un clip pour le déplacer dans le temps ou sur une autre piste ; plusieurs clips sélectionnés se déplacent ensemble vers le haut et le bas. Faites glisser son bord gauche ou droit pour rogner. Maintenez <kbd>Alt</kbd> pendant le glissement pour contourner l'aimantation à la grille.

**Bouclage.** Comme le *loop source* de Reaper, faites glisser le bord droit d'un clip au-delà de ce qu'il contient et il se répète : un clip audio (sans marqueurs d'étirement ni changement de hauteur) rejoue son fichier depuis le début, un clip MIDI répète ses notes et ses contrôleurs sur la longueur qu'il avait la première fois que vous avez tiré son bord. Une fine ligne marque le début de chaque répétition. Dans le piano roll, les répétitions sont affichées atténuées ; éditez la première. Dessiner une note après le motif, ou découper le clip, transforme les répétitions en notes ordinaires.

Déposer un clip sous la dernière piste le met sur une nouvelle piste.

## Couper, dupliquer, copier, supprimer

| Action | Touches |
|---|---|
| Couper à la tête de lecture (ou à la sélection de temps) | <kbd>S</kbd> |
| Dupliquer | <kbd>Ctrl</kbd>+<kbd>D</kbd> |
| Copier / couper / coller à la tête de lecture | <kbd>Ctrl</kbd>+<kbd>C</kbd> / <kbd>X</kbd> / <kbd>V</kbd> |
| Supprimer | <kbd>Delete</kbd> |
| Annuler / rétablir | <kbd>Ctrl</kbd>+<kbd>Z</kbd> / <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Z</kbd> |
| Normaliser | <kbd>Shift</kbd>+<kbd>N</kbd> |

**Split at transients** (clic droit sur un clip audio) coupe les clips audio choisis juste avant chaque début de son : coups de batterie, notes pincées. Seuls les débuts nets comptent (un quart du plus fort), et aucun à moins de 50 ms d'un autre. Avec une sélection de temps, seule cette partie est coupée. Une seule étape d'annulation. Pratique pour déplacer un coup isolé ou pour transformer une boucle de batterie en coups séparés.

## Sélection de temps et répétition

Faites glisser sur la règle pour créer une **sélection de temps** ; un clic sur la règle l'efface. Le découpage, l'auto stretch et les changements de tempo ne s'appliquent alors qu'à cette partie. Le bouton **Repeat** (<kbd>R</kbd>) active et désactive la répétition : elle joue la sélection de temps en boucle, suit la sélection quand vous la changez ou l'effacez, et sans sélection répète tout le projet.

## Coller et réparer

**Glue** (<kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>G</kbd>) rend les clips sélectionnés en un seul clip, en conservant le gain, les fondus et les fondus enchaînés. Les clips MIDI sont fusionnés à la place. **Heal splits** (<kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>H</kbd>) rejoint de nouveau les morceaux voisins d'un même enregistrement sans rien rendre.

## Fondus et fondus enchaînés

Chaque clip audio a des **poignées de fondu** rondes à ses coins supérieurs ; faites-les glisser pour régler le fondu d'entrée et de sortie. Faites un clic droit sur un fondu pour choisir l'une de sept formes de courbe ou un fondu passe-bas, ou pour utiliser les durées prédéfinies de 3 ms, 50 ms, 250 ms ou 1 s. Là où deux clips se chevauchent sur une piste, ils font un **fondu enchaîné** automatique à puissance égale, et le fondu enchaîné est dessiné comme un X.

## Gain, vitesse et hauteur d'un clip

Le menu clic droit d'un clip propose **Clip gain** (−3 dB, +3 dB, réinitialiser) et **Normalize**. **Item properties** (<kbd>F2</kbd>) règle la **vitesse** de lecture (2 est deux fois plus vite, 0,5 moitié moins vite ; le clip devient plus court ou plus long) et la **hauteur** en demi-tons (la durée reste).

## Édition au rasoir (Razor)

Une zone de rasoir est un intervalle de temps sur une ou plusieurs pistes voisines. L'édition ne prend que cette partie : les clips sont coupés d'eux-mêmes à ses bords.

Appuyez sur le bouton **Razor** de la barre et glissez sur les pistes, ou glissez avec <kbd>Alt</kbd> et le bouton droit, ce qui marche sans le bouton. Les bords suivent la grille quand l'aimantation est active.

| Pour | Comment |
|---|---|
| Déplacer la partie, dans le temps ou vers d'autres pistes | Glissez dans la zone |
| La copier | Tenez <kbd>Ctrl</kbd> en relâchant |
| Supprimer, couper, copier | <kbd>Suppr</kbd>, <kbd>Ctrl</kbd>+<kbd>X</kbd>, <kbd>Ctrl</kbd>+<kbd>C</kbd> |
| Coller à la tête de lecture, avec les silences de la zone | <kbd>Ctrl</kbd>+<kbd>V</kbd> |
| Seulement diviser les clips aux bords | <kbd>S</kbd> |
| Enlever la zone | <kbd>Échap</kbd> ou un clic en dehors |

Ce qui se trouve à l'arrivée est remplacé. La suppression suit le mode ripple, le déplacement non. Une zone sur une piste d'un groupe d'édition couvre tout le groupe ; les pistes gelées sont laissées de côté. L'automation reste où elle est.

## Édition en cascade (ripple)

Avec le ripple activé, supprimer ou raccourcir un clip ramène les clips suivants en arrière. <kbd>Alt</kbd>+<kbd>P</kbd> fait défiler les modes : désactivé, cette piste, toutes les pistes. Le mode actuel est indiqué dans le menu Edit.

## Marqueurs d'étirement

Sélectionnez un clip et appuyez sur <kbd>W</kbd> pour ajouter un marqueur d'étirement là où se trouve la souris (ou la tête de lecture). Faites glisser la poignée du marqueur : l'audio entre les marqueurs est étiré ou comprimé, et la hauteur reste la même. **Auto stretch markers** (menu Edit) détecte les temps d'un clip et les place sur la grille ; avec une sélection de temps, il ne travaille que sur cette partie. Faites un clic droit sur un clip pour supprimer un marqueur ou les retirer tous.

# Prises et compilation (comping)

Un clip peut contenir plusieurs **prises** : des enregistrements alternatifs de la même partie. Redwing les garde dans le clip et les montre dans des **voies de prises** sous la piste, pour que vous puissiez les écouter et construire la meilleure interprétation à partir des morceaux.

![Voies de prises sous la piste Guitar. Le clip joue la prise du haut ; les voies en dessous contiennent les autres.](img/takes.png)

## D'où viennent les prises

- **Enregistrer par-dessus un clip.** Si vous enregistrez sur une piste où un clip commence déjà à l'intérieur du nouvel enregistrement, le nouveau passage devient une prise de ce clip. C'est celle qui joue ; l'ancien son passe dans une voie de prise.
- **Enregistrement en boucle.** Activez la boucle, démarrez l'enregistrement à l'intérieur et continuez à jouer. Chaque tour devient une prise d'un même clip ; le dernier tour joue et les précédents sont dans les voies. (Les pistes MIDI ne font pas de tours.)
- **Punch in/out.** Sélectionnez un passage sur la règle et appuyez sur **Punch** dans la barre de transport (<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>R</kbd>). Lancez l'enregistrement avant le passage : le projet joue jusqu'au punch-in, seul le passage est enregistré, et l'enregistrement s'arrête au punch-out tandis que la musique continue. Le nouveau morceau remplace ce qui se trouvait dessous ; le reste de l'ancienne prise reste de part et d'autre. Punch suit la sélection de temps, comme Repeat.
- **Combiner des clips en prises.** Sélectionnez plusieurs clips sur une piste, clic droit → **Combine the selected clips as takes**. Le premier clip garde les autres comme prises.
- **Reverse as a new take** et **Render as a new take** (ci-dessous).

## Afficher les voies et choisir

Clic droit sur la piste → **Show take lanes**. Ensuite :

- **Cliquez** sur une voie de prise pour jouer cette prise entière.
- **Faites glisser** sur une voie de prise pour n'utiliser que cette partie de la prise (comping par balayage). Redwing coupe le clip aux bords et fait des fondus enchaînés.
- Faites glisser une prise **vers le haut ou le bas** pour l'échanger avec une autre voie ou la déplacer vers une piste.
- <kbd>T</kbd> passe à la prise suivante, <kbd>Shift</kbd>+<kbd>T</kbd> à la précédente.
- Un clic droit sur une voie de prise propose **Play this take**, **Use this take for the time selection**, **Render as a new take** et **Delete this take**.

## Rendre en nouvelle prise

**Render as a new take** fige une prise avec ses marqueurs d'étirement et sa hauteur dans un nouveau fichier audio et l'ajoute comme une autre prise. Sur un clip, le menu de l'élément propose **Render item as a new take** : la prise rendue devient celle qui joue. Le gain du clip et les fondus ne sont pas incorporés, ils ne sont donc jamais appliqués deux fois.

## Groupes d'édition

Une batterie enregistrée avec plusieurs micros doit être éditée comme un tout. Clic droit sur chacune de ses pistes et choisissez le même numéro sous **Edit group**. Les clips de ces pistes qui commencent et finissent ensemble sont alors sélectionnés, déplacés, rognés, fondus, coupés et étirés ensemble, et choisir une prise, ou une partie de prise, la choisit sur toutes. **Split at transients** et **Auto stretch** cherchent les frappes sur toutes les pistes du groupe et utilisent les mêmes endroits sur chacune.

Les coupes gardent les micros exactement en phase. L'étirement traite chaque fichier séparément : écoutez les overheads après un étirement important. Ajouter ou retirer à la main un seul marqueur d'étirement n'agit que sur un clip.

# Freeze, bounce et stacks

## Freeze

**Freeze track** rend la piste telle qu'elle sonne avant son fader (clips et plugins) dans un fichier. La piste joue alors ce fichier et ses plugins sont en bypass, ce qui économise du processeur. Une piste gelée est teintée de bleu, marquée FROZEN dans son en-tête et dans la voie, et ses clips ne peuvent pas être édités tant que vous ne la dégelez pas (clic droit sur l'en-tête → **Unfreeze track**). Les clips et les plugins sont conservés.

## Bounce in place

**Bounce in place** (clic droit sur l'en-tête de la piste) rend la piste, avec ses plugins, avant le fader, sur une nouvelle piste audio à côté d'elle. Si vous avez une sélection de temps, il fait le bounce de cette partie ; sinon de tous les clips. La piste d'origine est coupée (mute), pas supprimée, donc rien n'est perdu. Les pistes MIDI sont bouncées en audio de la même manière.

## Sous-projets

Un groupe de pistes, par exemple tous les chœurs, peut passer dans une session à part. Dans le morceau il reste une piste avec un seul clip, qui ne coûte aucune puissance de plugins.

1. Enregistrez le morceau. Choisissez les pistes, faites un clic droit sur un en-tête et prenez **Move the chosen tracks to a subproject...**
2. Donnez un nom. Si les pistes sont reliées à d'autres (envois, sidechains, sorties), la fenêtre énumère ce qui sera coupé.
3. Un double-clic sur le clip marqué **SUB** ouvre le sous-projet. Les mesures sont les mêmes que dans le morceau.
4. Cliquez sur le nom du morceau à gauche de la règle (ou **File > Back to the song**). Ce qui a changé est rendu, et tous les clips de ce sous-projet dans le morceau jouent le nouveau son.

Si vous annulez le rendu, le morceau garde l'ancien son. Un clip entier grandit avec le sous-projet ; un bord rogné reste en place.

Bon à savoir : l'historique d'annulation repart de zéro à l'entrée et à la sortie, un changement de tempo ultérieur dans le morceau n'atteint pas le sous-projet, le son est stéréo, et un sous-projet ne peut pas en contenir un autre. Ils sont dans le dossier du morceau, donc **Save as** et le paquet en un fichier les emportent.

## Dossiers et stacks de sommation

Un **dossier** est une piste contenant d'autres pistes. Les pistes à l'intérieur jouent à travers le dossier : son fader, ses plugins, son mute et son solo agissent sur toutes, et vous pouvez le replier. Le chevron se replie en deux étapes : d'abord les pistes à l'intérieur sont montrées à mi-hauteur (nom, volume, panoramique, FX), puis elles sont masquées ; et on revient de la même façon. Faites glisser un en-tête de piste sur un autre pour la mettre à l'intérieur ; déposez-la entre deux pistes pour la déplacer là.

![Un dossier : les pistes à l'intérieur sont en retrait et jouent à travers lui.](img/folders.png)

**Make a summing stack with this track** crée un dossier à l'endroit de la piste et y met la piste. Faites glisser d'autres pistes dessus. C'est la façon rapide de faire un bus de batterie ou un groupe de voix. **New drum kit** (menu Edit) crée un dossier « Drums » avec une piste pour chaque élément d'une batterie multipiste.

# Tempo, grille et Smart Tempo

## Tempo et signature rythmique

Réglez le tempo du projet et la signature rythmique à côté de l'affichage de la position. Toute signature fonctionne (4/4, 3/4, 6/8, 7/8, 12/8…) ; les mesures, la grille, l'accent du métronome et le piano roll la suivent. Quand vous tapez dans le champ du tempo, seul le nombre est édité. Le bouton **TAP** à côté règle le tempo d'après vos clics : tapez en rythme avec la musique (une pause de deux secondes recommence) ; il fait la moyenne des huit derniers tapes.

Changer le tempo ici déplace tout avec lui : les clips gardent leurs mesures, l'audio et les prises sont étirés (la hauteur reste), et les contrôleurs MIDI, l'automation et les marqueurs bougent aussi. L'annulation ramène tout.

**Accents et sortie du métronome.** Clic droit sur le bouton **Metronome**. **Accents inside the bar...** reçoit le groupement des temps, par exemple `2+2+3` pour 7/8 : le premier temps de chaque groupe sonne plus aigu que les autres, et le premier temps de la mesure est le plus aigu. Donnez-en plusieurs avec des virgules (`2+2+3, 3+2`) et chaque signature prend celui qui remplit sa mesure. **Click output** envoie le clic vers sa propre paire de sorties matérielles, pour le casque de la batterie, si bien qu'il n'est pas dans le mix principal.

**Des accents qui changent au fil du morceau.** Si le couplet en 7/8 est en `2+2+3` et le refrain en `3+2+2`, donnez les accents avec le changement de tempo : clic droit sur la règle, choisissez **Tempo / time signature change here...** et remplissez **Accents**. Ils valent jusqu'au changement suivant ; si le champ est vide, les mesures suivent le réglage du métronome. La deuxième signature a son propre champ sous **Accents inside the bar...**.

**Deux signatures.** Quand une **2nd time signature** est active, le métronome ne joue que la première. Clic droit sur **Metronome**, puis activez **Click the 2nd time signature too** : ses temps sonnent plus grave, le premier de sa mesure un peu plus aigu que les autres, et là où des temps des deux coïncident, vous entendez les deux. Le décompte suit seulement la première.

**Une piste de clic.** Le bouton **+**, ou un clic droit sous la dernière piste, propose **Click track** : une nouvelle piste avec les clics du métronome dans un clip audio ordinaire, sur la sélection temporelle ou tout le projet (cinq minutes s'il est vide). Elle suit les changements de tempo et les accents, et comprend la deuxième signature si elle est active. Envoyez-la vers n'importe quelle sortie, changez son niveau, rendez-la pour le batteur. Elle est faite pour le tempo du moment : après un changement de tempo, supprimez-la et créez-en une nouvelle.

## Changements de tempo

Faites un clic droit sur la règle, ou appuyez sur <kbd>Shift</kbd>+<kbd>C</kbd>, pour changer le tempo et la signature rythmique à partir de n'importe quel point. Les clips peuvent rester en place (ils gardent leur position), suivre le tempo, ou bouger et s'étirer pour s'adapter. Une sélection de temps limite le changement à cette partie.

**Un changement progressif** (accelerando, ritardando) : faites une sélection temporelle sur les mesures, clic droit sur la règle, puis **Gradual tempo change over the selected range...**. Le tempo change un peu à chaque temps, de celui du début à celui que vous tapez, et y reste. Dans un clip MIDI qui traverse un tel changement, la grille du piano roll garde le tempo du début du clip. Pour retirer le changement, supprimez-le à sa fin.

## Smart Tempo

**Edit → Smart Tempo** analyse le clip audio sélectionné, trouve son tempo (entre 60 et 200 BPM) et la position de chaque temps, et vous dit à quel point le rythme est net. Vous choisissez ensuite :

- **Set the project tempo** : le projet reçoit le tempo détecté, et le premier temps trouvé devient le premier temps d'une mesure.
- **Follow the performance (tempo map)** : pour un musicien jouant en direct dont le tempo dérive. Redwing crée un tempo par mesure à partir de l'endroit où se trouvent vraiment les temps, lissé sur trois mesures, et n'ajoute un changement de tempo que là où il a bougé.

Si le détecteur a pris la moitié ou le double du tempo que vous ressentez, utilisez le choix **Twice as fast** ou **Half as fast** dans la même fenêtre. Smart Tempo ne modifie jamais l'audio ; c'est la grille qui s'adapte à l'audio. Pour amener l'audio sur une grille existante, utilisez **Auto stretch markers**.

!!! note "Il lui faut des attaques nettes"
    Smart Tempo fonctionne mieux sur la batterie, les instruments pincés ou grattés et tout ce qui a des attaques distinctes. Pour un pad doux ou une voix tenue longtemps, il dira qu'aucun rythme régulier n'a été trouvé.

# Marqueurs et régions

Les marqueurs étiquettent des endroits du projet ; une **région** est un marqueur avec une fin. Appuyez sur <kbd>M</kbd> pour ajouter un marqueur à la tête de lecture ; faites glisser sur la règle et appuyez sur <kbd>Shift</kbd>+<kbd>R</kbd> pour faire une région à partir de la sélection de temps. Faites glisser un marqueur pour le déplacer (une région se déplace en bloc, ou faites glisser sa fin), double-clic pour renommer, clic droit pour un menu. Une région peut être choisie comme sélection de temps, répétée (elle devient la sélection de temps et Repeat s'active), ou **rendue** seule.

<kbd>Ctrl</kbd>+<kbd>→</kbd> et <kbd>Ctrl</kbd>+<kbd>←</kbd> sautent au marqueur suivant et précédent.

**Transport → Markers and regions list** ouvre une fenêtre avec chaque marqueur et chaque région et son temps. Un clic sur une ligne amène la tête de lecture là, un double-clic renomme. Les boutons ajoutent un marqueur au curseur, une région à partir de la sélection, aller à, renommer, boucler la région et supprimer.

# La console

![La console : une tranche par piste et le master à droite.](img/mixer.png)

Chaque piste a une tranche : une liste d'emplacements **+ plugin**, un bouton de panoramique, un sélecteur de sortie (**Master**, une autre piste, ou une paire de sorties matérielles), **Sends**, le fader avec son indicateur de niveau et les boutons **R**, **M**, **S**. La tranche **Master** est à droite. Les plugins d'une tranche peuvent être mis en bypass et déplacés vers une autre place ou une autre piste.

## Plugins et VST3

Cliquez sur **+ plugin** (ou sur le bouton **FX** d'un en-tête de piste) pour ajouter un effet ou un instrument. Le menu est groupé : instruments, nos effets selon leur fonction (guitare, dynamique, égaliseur, etc.), les effets d'autres fabricants par fabricant. Ouvrez **File → Options → Plugins** et analysez d'abord les dossiers ; Redwing trouve les plugins VST3 dans les dossiers standard et dans ceux que vous ajoutez. La fenêtre FX montre la chaîne de la piste à gauche et l'éditeur du plugin choisi à droite ; **double-cliquez sur le nom d'un plugin** pour ouvrir son éditeur dans une fenêtre à part. L'état du plugin est enregistré avec la session.

**Déplacer des plugins.** Faites glisser une ligne de la fenêtre FX ou un emplacement de la console vers une autre piste ou un autre endroit d'une chaîne. Faire glisser le bouton **FX** d'une piste emporte toute la chaîne. Maintenez <kbd>Ctrl</kbd> pour copier au lieu de déplacer. L'annulation et le rétablissement fonctionnent.

**Marche et arrêt.** Le bypass dans Redwing et l'interrupteur **POWER** des plugins propres à Redwing sont un seul et même interrupteur : vert quand c'est allumé, rouge quand c'est éteint. Un plugin qui ne se charge pas est marqué et n'arrête pas le projet.

Pour un instrument à plusieurs sorties (comme Drums), faites un clic droit sur sa piste → **New track for an instrument output** : une piste MIDI joue l'instrument, et chaque sortie reçoit une piste avec son propre fader et ses propres plugins.

**Plugins manquants.** Une session ne charge que les plugins que Redwing a trouvés lors d'une recherche, et depuis l'endroit où il les a trouvés. Une session venue d'ailleurs ne peut donc pas lancer un fichier à elle. Un plugin absent de la liste est indiqué comme manquant, garde ses réglages et laisse passer le son ; lancez une recherche de plugins dans les options et il se charge.

**Des plugins sur un seul clip.** Un écho sur le dernier mot ou un EQ sur une mauvaise prise ne demande pas de piste à part : survolez un clip audio et cliquez sur le bouton **FX** dans son coin supérieur gauche (ou clic droit sur le clip → **Clip plugins...**), puis ajoutez-les dans la fenêtre qui s'ouvre. Sur un clip qui a des plugins, le bouton reste visible. Son signal passe par le gain et les fondus du clip, ses plugins, puis les plugins et le fader de la piste. Les échos et la réverbération continuent après la fin du clip.

Chaque morceau d'un clip divisé ou copié a ses propres copies des plugins, avec les mêmes réglages. Elles ne tournent que pendant que le clip joue et jusqu'à ce que sa queue soit restée silencieuse 3 secondes (10 secondes au plus) : les autres occupent de la mémoire, mais pas le processeur. **Glue clips** écrit les plugins et la queue dans le nouveau fichier, jusqu'au clip suivant de la piste. Les clips MIDI, les inserts matériels, l'automation et les LFO ne sont pas disponibles ici : utilisez la chaîne de la piste.

## Inserts matériels

**Hardware Insert**, dans le menu **+ plugin**, place dans la chaîne un compresseur externe, une pédale ou un ampli de guitare. Réglez **Send to output** et **Return from input** sur les canaux où l'appareil est branché (une paire, ou un seul canal en mono), ainsi que les niveaux dans les deux sens.

Le son met du temps à sortir et à revenir. Redwing commence avec ce qu'indique le périphérique audio ; pour le nombre exact, activez **Measure the latency** : un clic passe par l'appareil et Redwing attend son retour. Baissez d'abord les moniteurs. Les autres pistes sont alors retardées d'autant.

Un rendu, un freeze ou un bounce à travers un insert matériel se fait en temps réel, à la fréquence d'échantillonnage du périphérique audio. Gelez la piste quand le son vous convient, et l'appareil est libre pour la suivante.

## Routage et départs

La sortie d'une piste va par défaut au master ; choisissez une autre piste pour faire un **bus** ou un **groupe**, ou **None** pour que la piste ne joue qu'à travers ses départs. Un **send** copie le son d'une piste ailleurs avec son propre niveau et panoramique : une autre piste, l'entrée **sidechain** d'une autre piste (les plugins qui en ont une l'entendent), le master, ou des sorties du périphérique, en paire stéréo ou en un seul canal. Un départ peut commencer avant ou après le fader, ou à une sortie supplémentaire d'un plugin instrument (**Aux**). Le master peut jouer sur plus d'une paire de sorties. Il peut aussi jouer sur une piste, par exemple pour atteindre les sorties casque à travers leurs propres plugins : cette piste est retirée du master (on ne peut pas faire de boucle), et elle n'enregistre toujours que ses propres entrées. Les changements de sorties, de départs et de câbles vont dans l'annulation et le rétablissement. Dans le panneau **Routing**, faites glisser l'extrémité d'un câble vers une autre prise pour le déplacer. Un deuxième câble de **In** vers une piste qui enregistre déjà depuis la carte son ajoute une entrée de plus : les entrées d'une piste sont mélangées dans sa prise (une entrée mono joue des deux côtés d'une prise stéréo). Jusqu'à 8 entrées par piste.

![Le panneau Routing : les pistes, le master et les sorties, reliés par des câbles.](img/routing.png)

Le panneau **Routing** est un rack. Chaque piste, le master, les **Inputs** et **Outputs** de la carte son et l'entrée **MIDI** sont des modules avec des prises ; un câble relie une prise de sortie (côté droit) à une prise d'entrée (côté gauche). Une sortie a une grande prise pour la paire stéréo et deux petites pour ses canaux gauche et droit : de la paire, vous tirez un câble stéréo, d'un canal un câble mono. Faites glisser d'une prise de sortie vers une prise d'entrée (ou vers le corps d'une piste ou du master) pour brancher. Le premier câble d'une piste depuis **Out** est sa sortie principale, les suivants sont des départs. Les câbles depuis **Inputs** ou **MIDI** vers le **In** d'une piste définissent ce que la piste enregistre et l'arment ; retirer le câble la désarme. Double-cliquez sur le câble d'un départ (ou clic droit, *Level, pan, mute...*) pour régler son niveau, son panoramique, son mute et son pré-fader ; la molette au-dessus d'un câble change son niveau. Cliquez sur un câble pour le sélectionner (Delete le supprime), faites un clic droit pour son menu, ou coupez plusieurs câbles en faisant glisser le bouton droit à travers eux. Faites glisser les modules pour les ranger, déplacez la vue avec le bouton du milieu et zoomez avec la molette.

# Automation

Cliquez sur **Env** d'une piste pour ouvrir des voies d'enveloppe pour son **volume**, son **panoramique**, son **mute** ou **n'importe quel paramètre de n'importe quel plugin VST3 de la piste**. Cliquez sur une voie pour ajouter des points, faites-les glisser pour façonner la courbe, et choisissez la forme de chaque segment (droit, carré ou doux) dans le menu clic droit. Faites glisser le bord inférieur d'une voie pour changer sa hauteur.

![Une voie d'automation sous une piste : le volume de la piste Guitar.](img/automation.png)

Chaque piste a un **mode** d'automation :

| Mode | Ce qu'il fait |
|---|---|
| **Trim/Read** | Les enveloppes s'ajoutent par-dessus le fader et le bouton de panoramique. |
| **Read** | Les enveloppes pilotent le volume et le panoramique. Le fader est neutralisé. |
| **Touch** | Une commande que vous tenez écrit son enveloppe tant que vous la tenez. |
| **Latch** | L'écriture commence au premier toucher et dure jusqu'à l'arrêt. |
| **Write** | Chaque enveloppe affichée écrit en permanence. |

Les mouvements du fader, du bouton de panoramique et des commandes des plugins sont enregistrés en Touch, Latch et Write.

**LFO.** Un LFO déplace tout seul le volume, le panoramique ou un paramètre d'un plugin pendant la lecture du projet, sans enveloppe. Cliquez sur **Env** sur une piste et choisissez la cible sous **LFO** : une fenêtre s'ouvre avec la **forme** (sinus, triangle, dent de scie, carré, paliers aléatoires), la **vitesse** (en Hz, ou en temps si **Suivre le tempo** est activé), la **profondeur**, la **phase** et, pour un paramètre de plugin, le **centre** autour duquel il bouge. Les changements s'entendent tout de suite ; **Remove** supprime le LFO. Le LFO du volume s'ajoute au fader en dB, celui du panoramique au bouton de pan ; un LFO sur un paramètre qui a aussi une enveloppe prend la main. Pendant la lecture, les commandes sont réglées tous les 32 échantillons : l'onde suit la musique à la milliseconde près ; un plugin qui lisse lui-même ses commandes lisse aussi ces marches. À l'arrêt rien ne bouge, une commande touchée à la main reste où vous l'avez mise ; pendant la lecture, le LFO écrase la main.

**Suivre une autre piste.** Avec plus d'une piste, la première liste de la fenêtre propose **Volume de …** en plus de **Onde**. Le volume de cette piste (après son fader, de -60 dB à 0 dB) déplace alors la commande à la place de l'onde : plus la piste est forte, plus la commande s'éloigne de son centre, jusqu'à la **Profondeur**. **Plus fort, plus bas** inverse cela et baisse par exemple un pad sous une voix. **Attaque** et **Relâchement** règlent la vitesse de suivi du niveau. Le niveau est lu avec un bloc de retard, environ 5 à 10 ms : bon pour le ducking et les crescendos, pas pour une porte. Une piste ne peut pas se suivre elle-même.

# MIDI et piano roll

Une piste MIDI contient des clips MIDI et un plugin instrument. Armez-la et enregistrez depuis un clavier connecté, ou double-cliquez sur un endroit vide d'une piste MIDI pour créer un clip. **Double-cliquez sur un clip MIDI** pour l'ouvrir dans le piano roll.

![Le piano roll dans le panneau du bas : les notes en haut, les vélocités en dessous.](img/piano-roll.png)

Dans le piano roll :

- **Double-cliquez** sur un endroit vide pour dessiner une note, **double-cliquez sur une note** pour la supprimer, faites glisser pour la déplacer, faites glisser son bord pour la redimensionner. **Faites glisser sur un endroit vide** pour sélectionner les notes dans le rectangle (maintenez <kbd>Shift</kbd> pour ajouter à la sélection) ; les notes sélectionnées se déplacent, se redimensionnent et changent de vélocité ensemble.
- La **voie de vélocité** édite la force avec laquelle chaque note est jouée.
- Les **voies de contrôleurs et de pitch bend** dessinent et effacent des changements de contrôle.
- **Quantize** rapproche les notes de la grille et ouvre une petite boîte : **Strength** (100 % aimante exactement, moins ne déplace les notes qu'en partie, le jeu garde de la vie) et **Swing** (50 % est droit ; 67 % retarde la seconde note de chaque paire de pas vers un feeling de triolet, jusqu'à 75 %). **Apply** agit sur les notes choisies ou sur toutes. Avec une deuxième signature active, le swing n'est pas utilisé.
- **Score** (bouton à droite de la barre d'outils) montre les mêmes notes en partition : clés de sol et de fa, mesures dans la signature rythmique du projet (aussi 5/4, 7/8 et semblables, comptées par groupes, et un changement de signature ou de tempo dans le clip), armure déduite des notes, valeurs et silences calculés pour vous (points, liaisons par-dessus les barres de mesure, triolets, croches et doubles croches liées, altérations une fois par mesure). Lecture seule ; un clic déplace la tête de lecture, qui suit les notes pendant la lecture. Appuyez de nouveau sur **Score** pour revenir au piano roll. Le rythme est arrondi aux doubles croches, triples croches et triolets de croches (chaque temps à part) ; un jeu très libre gagne à passer d'abord par Quantize.
- **Tab** (à côté de **Score**) montre les notes en tablature de guitare : les cordes de la piste en lignes, les numéros de case dessus, le rythme dessous. La corde et la case sont trouvées pour vous, pour que la main bouge le moins possible et qu'un accord tienne en peu de cases ; une note qu'aucune corde n'atteint montre un **?**. La liste au-dessus du bouton est l'accordage de la piste (standard, drop D, un demi-ton plus bas, D standard, open G, DADGAD, 7 cordes, basse 4 et 5 cordes, ukulélé). Une note venue d'un fichier Guitar Pro garde sa corde et sa case.
- La liste **grid** au-dessus des notes propose aussi les triolets (**1/4T**, **1/8T**, **1/16T**, **1/32T** et **1/2T**) : les notes sont dessinées, aimantées et quantifiées sur eux.
- Trois boutons de **forme** (rectangle, triangle, losange) changent la façon dont les notes sélectionnées sont dessinées, ou dont le seront les prochaines notes : sur une piste de batterie, ils distinguent par exemple un charleston ouvert d'un charleston fermé. C'est seulement un aspect (enregistré avec la session), le son ne change pas. La **voie de vélocité** est colorée selon la vélocité, du bleu (doux) au rouge (fort) en passant par le vert et l'ambre.
- **2nd time signature** (à côté de **grid**, et aussi dans la barre de transport) superpose une deuxième signature rythmique à la première, au même tempo : par exemple 4/4 sur 7/8. Ses barres de mesure sont dessinées en sarcelle (ses temps plus clairs), comptées depuis le début du morceau ou du changement de tempo, de sorte que les deux métriques dérivent l'une de l'autre et se retrouvent. C'est un réglage du projet, enregistré avec la session, et il fonctionne aussi sur la timeline. Tant qu'il est activé, les notes et les clips s'aimantent à la ligne la plus proche de l'une ou l'autre grille, et **Quantize** aussi.
- **Humanize** assouplit les notes sélectionnées (toutes si aucune n'est sélectionnée) : un décalage aléatoire de chaque début (jusqu'à la valeur **Timing**, en ms, dans les deux sens) et de chaque vélocité (jusqu'à **Velocity**), puis **Apply**. <kbd>Ctrl</kbd>+<kbd>Z</kbd> annule.
- Des clips MIDI superposés sur une même piste jouent chaque note deux fois ou plus : la partie commune est hachurée en rouge avec un badge **×N**, et dans le piano roll une note écrite deux fois au même endroit a un contour rouge et **×N**.
- <kbd>Ctrl</kbd>+<kbd>C</kbd>, <kbd>Ctrl</kbd>+<kbd>X</kbd> et <kbd>Ctrl</kbd>+<kbd>V</kbd> copient, coupent et collent les notes sélectionnées, aussi dans un autre clip. Elles sont collées à la tête de lecture (au bord gauche de la vue quand la tête de lecture est hors du clip), sur la grille.
- Un clavier à gauche joue l'instrument de la piste pour que vous entendiez ce que vous dessinez.
- Quand l'instrument nomme ses notes (Drums le fait), le clavier montre les noms : grosse caisse, caisse claire, etc.
- <kbd>Shift</kbd> + molette (ou une molette latérale) et la barre du bas font défiler dans le temps, la molette fait défiler vers le haut et le bas, <kbd>Ctrl</kbd> + molette zoome.

![Les mêmes notes en tablature.](img/piano-roll-tab.png)

![Les mêmes notes en partition.](img/piano-roll-score.png)

**Export to a .mid file** est dans le menu clic droit d'un clip MIDI. Plusieurs clips sont écrits à raison d'une piste chacun, placés comme dans le projet, avec la carte de tempo.

**Export the MIDI clips as a score (MusicXML)**, **Save the score as a PDF** et **Print the score** sont dans le même menu. Le MusicXML s'ouvre dans MuseScore, Sibelius, Finale, Dorico et d'autres : une partie par clip, avec portées, armure, liaisons, triolets et tempo comme dans la vue partition. Le PDF a des pages A4 de notes noires sur blanc (le premier clip choisi) ; **Print the score** envoie les mêmes pages à l'imprimante par défaut (il faut la commande `lp` de CUPS). Pour importer une partition, déposez un fichier **.musicxml**, **.xml** ou **.mxl** sur la timeline ou utilisez **Import** : chaque partie devient une piste MIDI posée sur les mesures du projet à partir de l'endroit choisi (le tempo du fichier n'est pas repris ; s'il diffère, on le signale).

**Export the MIDI clips as a tab (Guitar Pro)**, **Save the tab as a PDF** et **Print the tab** sont dans le même menu. Le fichier est un fichier Guitar Pro 7/8 (**.gp**) : une piste par clip, avec l'accordage, cordes et cases, liaisons, triolets, armure, signatures rythmiques et tempo. Guitar Pro 7 et 8 et TuxGuitar le lisent ; les les effets sont écrits aussi (bends, slides, hammer-ons et pull-offs, vibrato, palm mute, notes étouffées et fantômes, harmoniques, let ring, trilles, accents, coups de médiator) ; les notes d'ornement, le tremolo picking et le staccato ne le sont pas (une note d'ornement devient une note courte). Un fichier **.gp** déposé sur la timeline ou ouvert avec **Import** devient une piste MIDI par piste du fichier, cordes, cases et accordage conservés ; Une piste de batterie du fichier reçoit le plugin **Drums** et ses sons deviennent des notes de batterie General MIDI, elle joue donc tout de suite ; les sons que nos kits n'ont pas (surtout les percussions) sont laissés de côté. Un accordage qui n'est pas dans la liste est montré par ses notes. Les anciens **.gp5**, **.gp4**, **.gp3** (et **.gtp** de ces versions) et **.gpx** (Guitar Pro 6) sont lus aussi, reconnus au début du fichier ; pas Guitar Pro 1 et 2. Les reprises et les fins alternatives sont jouées comme elles sonnent ; les bends, slides, hammer-ons, vibrato, palm mute, notes étouffées et fantômes, harmoniques et le reste sont gardés ; **Tab** dessine leurs signes et, à la lecture de la piste, ils deviennent ce que MIDI sait dire : bends et slides en pitch bend (l'instrument doit plier de deux demi-tons, comme les nôtres ; un bend entraîne tout l'accord), hammer-ons, pull-offs et slides legato en notes qui se chevauchent (le plugin **Guitar** joue alors son hammer-on), notes étouffées courtes et douces, harmoniques une octave plus haut ou plus, tremolo picking et trilles en notes répétées, coups de médiator en notes un peu décalées. L'export MIDI sonne pareil. Si le projet est vide, il prend le tempo du fichier ; sinon il garde le sien et un message donne le tempo du fichier.

# Accords

Redwing peut écrire des noms d'accords au-dessus des clips d'une piste.

![Noms d'accords trouvés sur une piste de guitare.](img/chords.png)

- Clic droit sur un en-tête de piste → **Detect chords**. L'audio est lu avec Basic Pitch, le MIDI d'après ses notes ; les accords sont cherchés temps par temps au tempo du projet, réglez donc d'abord le tempo.
- **Remove chords** les retire.
- Double-cliquez sur un nom pour le changer (un nom vide le supprime).
- Clic droit sur un clip → **Add a chord here...** en ajoute un à la main.

!!! note "Vérifiez-les à l'oreille"
    Les noms sont une estimation. Un jeu propre et régulier donne le meilleur résultat.

# Rendu

**File → Render mix to WAV, FLAC or MP3** (<kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>R</kbd>) écrit le résultat sur le disque. Vous choisissez :

- la **partie** : tout le projet, la sélection de temps ou une région (une région peut aussi être rendue depuis son propre menu) ;
- le **format**, selon l'extension du fichier : WAV en 16, 24 ou 32 bits (flottant), FLAC en 16 ou 24 bits (sans perte et plus petit ; 32 bits deviennent 24), ou MP3 ;
- la **fréquence d'échantillonnage** : celle du périphérique, ou n'importe laquelle que vous choisissez ;
- les **stems** : un fichier par piste au lieu du mixage.

Une fenêtre de progression apparaît ; vous pouvez annuler.

!!! note "Le MP3 nécessite ffmpeg"
    L'export MP3 utilise ffmpeg, qui s'installe séparément (sous Ubuntu : `sudo apt install ffmpeg`). **Options → General** indique si Redwing l'a trouvé. L'export WAV fonctionne sans.

# Trouble Spot (point problématique)

Quelque chose gronde ou agresse dans le mixage ? Pendant que le projet joue, maintenez **H** aussi longtemps que vous l'entendez (un appui bref signifie « à l'instant »). La lecture s'arrête et une fenêtre s'ouvre : le spectre de ce passage avec jusqu'à trois points qui ressortent, et une carte pour chacun avec le nom que lui donnent les musiciens (Boom, Mud, Boxy, Honk, Harsh, Sizzle), sa fréquence et les pistes dont il provient, avec leur part. Avec le projet à l'arrêt, sélectionnez un passage de temps et choisissez **File → Trouble Spot (the time selection)**.

![Trouble Spot : le spectre avec trois points, et une carte pour chacun.](img/trouble-spot.png)

- Le bouton **play** d'une carte (ou son point sur le spectre) boucle seulement cette bande du mixage ; le petit bouton sous une piste, seulement la part de cette piste. Le grand au-dessus des cartes boucle tout le passage. Appuyez de nouveau pour arrêter.
- **✂ -4 dB** place une coupure en cloche à cette fréquence sur l'égaliseur de la piste. Le passage est mesuré de nouveau, et **Before** le joue tel qu'il était. **Ctrl+Z** annule la coupure.

Les fréquences sont des candidates, pas un verdict : une simple note forte ressort aussi, laissez donc votre oreille décider.

# Mix doctor et référence

**File → Mix doctor** rend le master et chaque piste et mesure le volume sonore (LUFS), les crêtes, l'écrêtage, la phase, le décalage continu (DC offset) et le spectre, puis liste ce qui semble faux.

- Choisissez un constat et appuyez sur **Apply** pour le corriger : un changement de fader, une coupure d'égaliseur pour une piste qui masque, ou des marqueurs aux endroits écrêtés. Les corrections peuvent être annulées.
- **Auto-balance** règle les faders de toutes les pistes sur un équilibre raisonnable à environ −14 LUFS et garde les crêtes sous −1 dB.
- **Compare with a reference…** (aussi **File → Compare the mix with a reference song**) mesure votre mixage par rapport à un morceau que vous aimez et dessine les deux spectres.
- **Match master EQ** ajoute des coupures et des gains en cloche à l'égaliseur du master jusqu'à ce que le spectre de votre mixage soit proche de celui de la référence.
- **Analyse again** mesure de nouveau après vos changements.

Les coupures d'égaliseur faites sur une piste peuvent être retirées avec **Clear the EQ cuts** dans le menu de son en-tête.

# Stems et audio vers MIDI

Clic droit sur un clip audio :

- **Separate stems: drums, bass, vocals, other** sépare l'enregistrement en quatre parties. **Separate stems: 6, with guitar and piano** en donne six. Les parties apparaissent comme de nouvelles pistes dans un dossier nommé d'après le clip.
- **Audio to MIDI** écrit les notes du clip sur une nouvelle piste MIDI.

Les deux fonctionnent sur votre propre ordinateur ; aucun de vos fichiers audio n'est envoyé nulle part. Les longs fichiers prennent du temps.

!!! note "Le modèle de séparation est téléchargé"
    Le modèle de séparation ne fait pas partie de Redwing. La première fois que vous séparez des stems, Redwing le télécharge une fois (110 ou 170 Mo, dans `Documents/Redwing/Models`) et le vérifie. Cela nécessite le programme `curl`, que Windows 10 et suivants incluent et qu'Ubuntu propose en paquet. Les poids de ce modèle viennent de Demucs de Meta, dont la licence pour eux n'est pas claire ; n'utilisez donc la séparation de stems que pour un travail non commercial.

# Éditeur de hauteur

Pour un enregistrement d'**une seule voix ou d'un seul instrument à la fois** (un chant, un solo, une basse), Redwing trouve les notes et permet de modifier chacune, un peu comme Melodyne. Double-cliquez sur un clip audio ou choisissez dans son menu **Pitch editor (move single notes)...**. Le panneau du bas passe à l'éditeur de hauteur (il a son propre onglet et une entrée dans le menu View, et peut être détaché dans une fenêtre comme les autres panneaux). Il montre une grille de hauteur : chaque note trouvée est un bloc, et la fine ligne au-dessus est la hauteur telle qu'elle a été chantée. L'axe horizontal est le temps du clip. L'éditeur travaille sur une voix à la fois : les accords et les mixages denses ne sont pas lus correctement.

![L'éditeur de hauteur : les notes en blocs sur une grille de hauteur, les modifications montrées par un contour là où la note était.](img/pitch-editor.png)

**Outil Select** (<kbd>V</kbd>)

- Un clic sélectionne une note, <kbd>Maj</kbd> ou <kbd>Ctrl</kbd> ajoutent à la sélection, un rectangle tracé sur le fond vide sélectionne ce qu'il touche. <kbd>Ctrl</kbd>+<kbd>A</kbd> sélectionne tout, <kbd>Échap</kbd> désélectionne. Un clic sur le fond vide y place la tête de lecture.
- **Faites glisser une note vers le haut ou le bas** pour changer sa hauteur ; toutes les notes sélectionnées bougent ensemble. Elle se pose sur une note de la tonalité ; avec <kbd>Alt</kbd> elle bouge librement. Les flèches déplacent la sélection d'un demi-ton (<kbd>Maj</kbd> : une octave). Le contour montre où la note était.
- **Un double-clic** sur une note la ramène à la note la plus proche de la tonalité ; un autre double-clic la remet en place (et rétablit une note supprimée).
- **Faites glisser le bord gauche ou droit** d'une note pour changer où elle commence ou finit. Une note voisine qui la touche suit le bord.
- **Snap** rapproche les notes sélectionnées (toutes, si aucune n'est sélectionnée) de la note la plus proche de la tonalité.

**Key** et **Strength** (deuxième ligne de la barre) règlent vers quoi tirent Snap et le double-clic : une tonique et une gamme (chromatique, majeure, mineure, pentatonique majeure ou mineure) et avec quelle force, de 0 à 100 %. Les lignes hors tonalité sont assombries et les notes déplacées se posent sur des notes de la tonalité. Avec **Audition** activé, un clic sur une note la joue.

**Outil Split** (<kbd>S</kbd>) coupe en deux la note sous le pointeur à l'endroit du clic. **Join** (<kbd>J</kbd>) fait une seule note des notes sélectionnées. **Delete** (<kbd>Suppr</kbd>) rend muettes les notes sélectionnées (elles restent en bloc pointillé ; supprimer de nouveau les rétablit).

**Outil Time** (<kbd>T</kbd>) : faites glisser une note pour la déplacer dans le temps, ou son bord pour l'étirer. Le son autour est étiré pour faire de la place ; cela se fait avec des marqueurs d'étirement, que vous pouvez ensuite ajuster dans la timeline. Avec plusieurs notes sélectionnées, le glissement les déplace toutes.

**Les curseurs** agissent sur les notes sélectionnées : **Vibrato** (100 % comme chanté, 0 % plat, 200 % deux fois plus profond), **Tremolo** (pareil pour la variation de volume), **Drift** (quelle part de la lente dérive de hauteur dans une note est supprimée), **Glide** (combien de temps la note met à glisser vers sa hauteur depuis la précédente, pour qu'une note déplacée ne saute pas) et **Gain**. Un double-clic sur un curseur le réinitialise. **Reset all** annule toutes les modifications des notes du clip.

On déplace la vue avec la molette (hauteur), <kbd>Maj</kbd>+molette (temps), <kbd>Ctrl</kbd>+molette (zoom du temps), <kbd>Alt</kbd>+molette (zoom de la hauteur) ou en faisant glisser avec le bouton central. Chaque modification est une étape d'annulation (<kbd>Ctrl</kbd>+<kbd>Z</kbd>). Le résultat est calculé en arrière-plan, comme l'étirement, et se joue avec le clip. Les notes déplacées gardent leur durée et leur voyelle (les formants sont conservés) ; de très grands décalages sonnent moins naturel.

# Contrôle à distance

Des scripts et des assistants d'IA peuvent piloter Redwing par une API locale. Activez-la dans **Options → General → Remote control (API)**, ou lancez Redwing avec `--api`. Elle n'écoute que sur cet ordinateur, nécessite le secret écrit dans `api.json`, et est désactivée par défaut. Les méthodes sont décrites dans `docs/API.md` du code source.

# Apparence et options

- **Theme** est dans le menu View et dans Options → General : **Light** (par défaut, un thème doux), **Dark**, ou **Follow the system theme**, qui bascule avec le réglage clair/sombre du bureau pendant que Redwing tourne (sous GNOME et Ubuntu : Paramètres → Apparence → Style).
- **Classic light** et **Classic dark** (View → Theme et Options → General) sont les anciens aspects Light et Dark : gris bleutés, boutons ronds clairs avec un arc coloré, une couleur par piste et par module. Light et Dark normaux sont uniquement noir, blanc et gris, avec un seul jeu de commandes pour l'hôte et tous les plugins. Les repères de couleur de ce manuel (une piste gelée teintée de bleu, interrupteurs d'alimentation verts et rouges, lignes de mesure turquoise) se voient dans Classic et dans les skins ; dans l'aspect par défaut ce sont des nuances de gris.
- Les **skins** changent les commandes elles-mêmes, pas seulement les couleurs : **View → Theme → Vatra** (panneau gris façon matériel, boutons et touches gris foncé, un seul accent orange, vumètres à LED), **Lumen** (panneau clair, boutons noirs brillants à capuchon pastel, petit capuchon de fader noir, touches qui s'allument), **Linen** (papier crème, cartes blanches, boutons clairs à fin arc ambré, faders très fins, touches en forme de pilule, vumètres à fines lignes), **Ember** (presque noir, fines lignes orange, boutons sombres mats à fin arc d'accent) et **Porcelain** (blanc et calme, boutons blancs avec un fin anneau de points, fines lignes sombres). Les skins ont leur propre aspect (Ember est sombre, les autres clairs), donc Dark ne s'y applique pas ; choisir Light, Dark ou le thème du système rend l'aspect doux. Dans un skin, la console affiche une échelle en dB à côté du fader, l'étiquette **PAN** et les noms de piste en capitales, et le clavier MIDI virtuel occupe toute la largeur de la fenêtre. Les plugins de Redwing suivent aussi le skin. Le choix est conservé d'une session à l'autre.

![Les huit apparences : Light, Dark, Vatra, Lumen, Linen, Ember, Porcelain et Classic light.](img/skins.png)

- La **barre d'outils** peut être réduite : choisissez quels boutons s'affichent.
- **Snap to grid** est dans le menu View ; maintenez <kbd>Alt</kbd> en faisant glisser pour le contourner le temps d'un déplacement. La liste **grid** de la barre de transport règle le pas de la timeline : **1/2**, **1/4**, **1/8**, **1/16**, **1/32** ou **1/64** de ronde, ou **Auto**, qui suit le zoom. Ses lignes fines apparaissent quand vous zoomez assez. Le piano roll a sa propre liste **grid** avec les mêmes pas.
- **Shortcuts** : les valeurs par défaut de Reaper, toutes réassignables dans **Options → Shortcuts**. Vous pouvez définir une touche, en ajouter une seconde, en retirer une, revenir à la valeur par défaut d'une commande ou tout réinitialiser.

# Effets

Les effets de Redwing sont des plugins VST3 ordinaires : ajoutez-les à une piste comme n'importe quel autre plugin. Chacun a un interrupteur **POWER**. Ensemble, ils forment un rig de guitare : mettez un gate, une saturation, **Amp Sim**, **Cab Sim** et les effets de temps sur une même piste.

![Amp Sim.](img/amp-sim.png)

## Tuner

Un accordeur à deux modes, choisis avec **MODE** : **Chromatic** montre la note la plus proche, **Guitar** montre la corde la plus proche de l'accordage choisi avec **TUNING** (Standard, Drop D, Drop C, Half Step Down, Open G, Open D, Open E, Open A, DADGAD). La guitare passe à travers, ou est coupée avec **MUTE**.

![Tuner.](img/fx-tuner.png)

## Noise Gate

Réduit la guitare au silence entre les notes. Le seuil est dessiné sur le graphique du signal pour que vous puissiez le régler à vue d'œil.

![Noise Gate.](img/fx-noisegate.png)

| Commande | Plage | Par défaut |
|---|---|---|
| **Threshold** | -90 à 0 dB | -60 dB |
| **Attack** | 0,1 à 50 ms | 1 ms |
| **Release** | 5 à 1000 ms | 100 ms |

## Denoiser

Retire le bruit de fond d'une voix : souffle, ventilateurs, bourdonnement d'ordinateur et ambiance de la pièce.

![Denoiser.](img/fx-denoiser.png)

| Commande | Plage | Par défaut |
|---|---|---|
| **Amount** | 0 à 100 % | 70 % |
| **Mode** | AI ou Classic | AI |

**AI** utilise [RNNoise](https://gitlab.xiph.org/xiph/rnnoise), un réseau de neurones entraîné sur la parole et le bruit. **Classic** est un gate spectral qui suit tout seul le plancher de bruit et qui marche mieux sur un bruit stable. Le bouton **Mode** bascule de l'un à l'autre. Plus d'**Amount** est plus propre mais peut rendre la voix fine ou aqueuse ; pour le chant, 25 à 30 % suffisent généralement.

!!! warning "S'écouter en chantant"
    Le Denoiser ajoute un retard d'environ 30 ms dans les deux modes. Redwing recale la piste automatiquement, mais le retard est trop long pour s'écouter à travers lui : activez-le après l'enregistrement.

## Compressor

Un compresseur à deux modes, que l'on change avec les boutons **Simple** et **Full** de l'en-tête. Simple est un compresseur de style Dyna Comp à quatre boutons. Full a tous les réglages, des canaux stéréo liés et une entrée sidechain. Un nouveau Compressor, ou celui d'une ancienne session, s'ouvre en Simple.

### Simple

**Sustain** baisse le seuil et monte le ratio ensemble, avec un gain de compensation automatique. **Blend** mélange le son sec pour une compression parallèle.

![Compressor, mode Simple.](img/fx-compressor.png)

| Commande | Plage | Par défaut |
|---|---|---|
| **Sustain** | 0 à 10 | 5 |
| **Attack** | 1 à 50 ms | 1 ms |
| **Level** | -12 à 12 dB | 0 dB |
| **Blend** | 0 à 100 % | 100 % |

### Full

Le graphique de gauche est la courbe : le niveau de sortie selon le niveau d'entrée. Celui de droite montre les trois dernières secondes : l'entrée, la sortie et la réduction, qui pend du haut, avec sa plus grande valeur en dB.

![Compressor, mode Full.](img/fx-compressor-full.png)

| Commande | Plage | Par défaut | Ce qu'elle fait |
|---|---|---|---|
| **Threshold** | -60 à 0 dB | -24 dB | Le niveau à partir duquel la compression commence. |
| **Ratio** | 1:1 à ∞:1 | 4:1 | La part du niveau au-dessus du seuil qui est retirée. ∞:1 ne le laisse pas dépasser le seuil une fois **Attack** écoulé. |
| **Attack** | 0,1 à 200 ms | 5 ms | La vitesse à laquelle le niveau baisse. |
| **Hold** | 0 à 500 ms | 20 ms | La durée de maintien de la réduction avant le relâchement. |
| **Release** | 10 à 2000 ms | 150 ms | La vitesse à laquelle le niveau revient. |
| **Knee** | 0 à 24 dB | 6 dB | La douceur avec laquelle la compression démarre autour du seuil. |
| **Range** | 0 à 60 dB | Sans limite | La baisse maximale du niveau. À 6 dB, il ne baisse jamais de plus de 6 dB. |
| **Makeup** | -12 à 24 dB | 0 dB | Le gain après la compression. |
| **Auto Makeup** | Oui/Non | Non | Calcule la compensation d'après Threshold, Ratio, Knee et Range. Avec **External**, elle est de 0 dB. |
| **Auto Release** | Oui/Non | Non | Le relâchement suit le signal : les pics brefs reviennent en 30 ms environ, une réduction qui a duré (environ 12 dB pendant 400 ms) en une seconde. **Release** n'est alors pas utilisé. |
| **Mix** | 0 à 100 % | 100 % | La part de son compressé mélangée au son sec. |
| **Stereo Link** | 0 à 100 % | 100 % | À 100 %, les deux canaux baissent ensemble et l'image stéréo reste en place. À 0 %, chacun travaille de son côté. |
| **Detector** | Peak, RMS | Peak | Peak saisit les coups isolés, RMS suit le volume moyen. |
| **Sidechain** | Internal, External | Internal | Ce qu'écoute le détecteur : la piste elle-même ou l'entrée sidechain. |
| **High-pass** | Non, 21 à 1000 Hz | Non | Retire les graves de ce qu'entend le détecteur, pour qu'ils ne pilotent pas la compression. Le son lui-même n'est pas filtré. |
| **Low-pass** | 1000 à 20000 Hz | Non | Retire les aigus de ce qu'entend le détecteur ; avec **High-pass** il reste une bande. Le son lui-même n'est pas filtré. |
| **Lookahead** | 0 à 10 ms | Non | Retarde le son de cette durée, pour que la réduction puisse commencer avant l'arrivée d'un pic et que l'attaque n'en laisse pas passer le début. Le plugin signale le retard à l'hôte, qui y aligne les autres pistes. Non : pas de retard. Simple n'a pas de lookahead. |
| **Listen** | Oui/Non | Non | Fait entendre ce qu'entend le détecteur. |

!!! tip "Baisser une basse sous la grosse caisse"
    Mettez le Compressor sur la piste de basse, allumez-le et choisissez **Full** et **External**. Sur la piste de grosse caisse, ajoutez un envoi vers l'entrée **sidechain** de la piste de basse. Baissez **Threshold** jusqu'à ce que la basse cède à chaque coup, réglez la profondeur avec **Range** et la vitesse du retour avec **Release**.

## De-Esser

Dompte les sons *s* et *ch* agressifs en baissant une bande autour de la fréquence choisie, seulement quand elle est forte.

![De-Esser.](img/fx-deesser.png)

| Commande | Plage | Par défaut |
|---|---|---|
| **Freq** | 3 à 10 kHz | 6,5 kHz |
| **Thresh** | -50 à 0 dB | -28 dB |
| **Range** | 0 à 20 dB (la réduction maximale) | 6 dB |

Réglez **Freq** plus bas pour les voix d'hommes et plus haut pour les voix de femmes.

## Leveler

Remonte lentement les passages faibles et baisse les passages forts vers un volume cible, comme vous le feriez en tirant le fader à la main. Il reste immobile dans les pauses, et il ne change pas le caractère des mots isolés comme le fait un compresseur.

![Leveler.](img/fx-leveler.png)

| Commande | Plage | Par défaut |
|---|---|---|
| **Amount** | 0 à 100 % (jusqu'à ±12 dB) | 50 % |

!!! tip "Une chaîne de voix"
    Pour la parole ou le chant, mettez ceux-ci sur une même piste, dans cet ordre : **High Pass**, **Denoiser**, **Noise Gate**, **De-Esser**, un égaliseur, **Leveler**, **Compressor**, **Saturator**, **Reverb** ou **Delay**, **Limiter**.

## Vocal Rider

Tient le fader de la voix à votre place : amène la voix à un niveau cible, sans sortir de la plage permise. Sous **Floor** (pauses, respirations), le fader ne bouge pas. **Leveler** le fait avec un seul bouton ; ici vous réglez chaque partie. La barre **RIDE** montre où se trouve le fader.

![Vocal Rider.](img/fx-vocalrider.png)

| Commande | Plage | Par défaut |
|---|---|---|
| **Target** | -40 à -6 dB | -18 dB |
| **Above Music** | -12 à 12 dB | 0 dB |
| **Range** | 0 à 12 dB | 6 dB |
| **Speed** | 0 à 100 % | 50 % |
| **Floor** | -70 à -20 dB | -45 dB |
| **Output** | -12 à 12 dB | 0 dB |

**Follow music** tient la voix non pas à un niveau fixe, mais à **Above Music** du niveau de la musique : elle monte donc avec un refrain fort. Envoyez la musique sans la voix vers l'entrée **sidechain** de la piste de voix. Sans rien sur le sidechain, c'est **Target** qui s'applique.

Placez-le avant le compresseur : celui-ci reçoit une voix régulière et travaille moins.

## Overdrive

Une overdrive de style TS808, avec l'écrêtage dans la boucle de contre-réaction.

![Overdrive.](img/fx-overdrive.png)

| Commande | Plage | Par défaut |
|---|---|---|
| **Drive** | 0 à 10 | 5 |
| **Tone** | 0 à 10 | 5 |
| **Level** | 0 à 10 | 5 |

## Amp Sim

Fait tourner des captures Neural Amp Modeler (NAM) de vrais amplis. **AMP MODEL** choisit la capture. **Input**, **Bass**, **Low Mid**, **High Mid** et **High** façonnent le son avant le modèle, **Presence** après lui, et **Output** règle le niveau. Chaque fichier `.nam` de `~/Documents/Redwing/AmpSim` apparaît dans la liste (les sous-dossiers en sous-menus) ; tout autre fichier peut être chargé avec **Choose file…**.

| Commande | Plage | Par défaut |
|---|---|---|
| **Input** | -20 à 20 dB | 0 dB |
| **Bass** | -12 à 12 dB | 0 dB |
| **Low Mid** | -12 à 12 dB | 0 dB |
| **High Mid** | -12 à 12 dB | 0 dB |
| **High** | -12 à 12 dB | 0 dB |
| **Presence** | -12 à 12 dB | 0 dB |
| **Output** | -40 à 12 dB | 0 dB |

## Tube Amp

Un ampli de guitare construit à partir de son circuit, pas d'un enregistrement : des étages de gain 12AX7 (l'un d'eux polarisé à froid, il écrête donc d'abord d'un côté), le réglage de gain avec son condensateur de brillance, un correcteur de tonalité aigus/médiums/basses, le volume master, et un étage de puissance push-pull avec transformateur de sortie, charge de haut-parleur et contre-réaction qui s'affaisse sous la charge. Chaque composant est calculé échantillon par échantillon à quatre fois la fréquence d'échantillonnage. Il n'a pas de haut-parleur, mettez donc **Cab Sim** après lui.

![Tube Amp.](img/fx-tubeamp.png)

**Model** bascule entre quatre amplis, chacun avec les valeurs de composants d'une tête haut gain classique (prises dans des schémas publiés ; quelques valeurs illisibles sont les valeurs habituelles pour cet étage) :

| Modèle | Caractère |
|---|---|
| **Brit Lead** | Une tête lead britannique de 100 W à master volume : trois étages, l'écrêteur à froid avec une cathode de 10k non découplée, le correcteur à pente de 33k. Réagit à la force de votre jeu. |
| **Cascade** | Une tête lead américaine en cascade : quatre étages, charges de plaque de 220k, un écrêteur très froid de 39k, la résistance de pente à 47k. L'étage de puissance reste propre, toute la distorsion est dans le préampli. |
| **Rectified** | Une tête à redresseur à trois canaux (le canal rouge) : quatre étages, de gros atténuateurs et un condensateur de brillance de 2 nF, un correcteur de 680 pF de style Fender. Serré, haut gain, le plus d'affaissement (sag). |
| **Euro Lead** | Une tête haut gain allemande (le canal lead) : quatre étages aux cathodes entièrement découplées, un condensateur de basses de 220 nF et une résistance de pente de 100k dans le correcteur, un potentiomètre d'aigus linéaire. Le plus de gain. |

**Gain** est le volume du préampli : plus il est haut, plus tôt les étages écrêtent, et à bas réglage l'ampli suit la force de votre jeu. **Master** pilote l'étage de puissance : bas, c'est de la marge propre ; haut, c'est de la saturation d'ampli de puissance. **Presence** dérive les aigus de la contre-réaction de l'étage de puissance, de sorte que les aigus et la résonance du haut-parleur ressortent davantage. **Input** est un ajustement du niveau que fournit votre interface (un signal faible fait sonner l'ampli comme si Gain était plus bas). Changer de modèle pendant que vous jouez redémarre le circuit, il claque donc.

| Commande | Plage | Par défaut |
|---|---|---|
| **Model** | Brit Lead, Cascade, Rectified, Euro Lead | Brit Lead |
| **Input** | -20 à 20 dB | 0 dB |
| **Gain** | 0 à 10 | 5 |
| **Bass** | 0 à 10 | 5 |
| **Middle** | 0 à 10 | 6 |
| **Treble** | 0 à 10 | 6 |
| **Presence** | 0 à 10 | 5 |
| **Master** | 0 à 10 | 5 |
| **Output** | -40 à 12 dB | 0 dB |

## Cab Sim

Joue jusqu'à deux réponses impulsionnelles de baffle à la fois, chacune avec son propre niveau. **CABINET IR** et **CABINET IR 2** choisissent les impulsions ; chaque fichier WAV, AIFF ou FLAC de `~/Documents/Redwing/CabSim` est listé (les sous-dossiers en sous-menus), et **Choose file…** prend n'importe quel autre. Utilisez deux baffles ou micros différents et mélangez-les avec les niveaux.

![Cab Sim.](img/fx-cabsim.png)

| Commande | Plage | Par défaut |
|---|---|---|
| **Level A** | -24 à 12 dB | 0 dB |
| **Level B** | -24 à 12 dB | 0 dB |

## Graphic EQ

Un égaliseur graphique de style GE-7 avec sept bandes d'octave de 100 Hz à 6,4 kHz et une commande **Level**, avec un spectre en direct. Chaque bande va de ±15 dB, et chaque bande et le niveau sont à 0 dB par défaut.

![Graphic EQ.](img/fx-graphiceq.png)

| Bande | Plage |
|---|---|
| **100 Hz**, **200 Hz**, **400 Hz**, **800 Hz**, **1.6 kHz**, **3.2 kHz**, **6.4 kHz** | −15 à +15 dB |
| **Level** | −15 à +15 dB |

## High Pass, Low Pass et Band Pass

Trois filtres avec une courbe de réponse dessinée.

![High Pass.](img/fx-highpass.png)

![Band Pass.](img/fx-bandpass.png)

| Filtre | Plage de fréquences | Par défaut |
|---|---|---|
| **High Pass** | 20 Hz à 2 kHz | 80 Hz |
| **Low Pass** | 500 Hz à 20 kHz | 6 kHz |
| **Band Pass** | 100 Hz à 5 kHz | 800 Hz |

**Resonance** va de 0,5 à 10 (par défaut 0,707, et 2 sur le Band Pass). **Slope** sur le High Pass et le Low Pass est de 6, 12, 18, 24, 36 ou 48 dB par octave. Ils ont un ducking par sidechain.

## Bit Crusher

Un effet lo-fi qui réduit la profondeur de bits et la fréquence d'échantillonnage.

![Bit Crusher.](img/fx-bitcrusher.png)

| Commande | Plage | Par défaut |
|---|---|---|
| **Drive** | 0 à 24 dB | 0 dB |
| **Bits** | 1 à 16 | 8 |
| **Rate** | 1000 à 48000 Hz | 12000 Hz |
| **Mix** | 0 à 100 % | 100 % |
| **Level** | -12 à 12 dB | 0 dB |

## Fuzz

Un fuzz de style Big Muff avec deux étages d'écrêtage (suréchantillonné quatre fois).

![Fuzz.](img/fx-fuzz.png)

| Commande | Plage | Par défaut |
|---|---|---|
| **Fuzz** | 0 à 10 | 7 |
| **Tone** | 0 à 10 | 5 |
| **Level** | 0 à 10 | 5 |
| **Bias** | 0 à 10 | 5 |

## Saturator

Une saturation qui ajoute de la chaleur et de la densité harmonique, mélangée en parallèle. **Type** choisit le caractère : **Tube** (asymétrique, chaud), **Tape** (doux, plus sourd quand on pousse) ou **Transistor** (propre jusqu’à une limite nette). **Tone** fait pencher le son saturé vers le sombre ou le brillant. Le niveau reste compensé quand on tourne **Drive** : on entend le caractère, pas le volume.

![Saturator.](img/fx-saturator.png)

| Commande | Plage | Par défaut |
|---|---|---|
| **Type** | Tube, Tape, Transistor | Tube |
| **Drive** | 0 à 100 % | 25 % |
| **Tone** | -100 à 100 % | 0 % |
| **Mix** | 0 à 100 % | 50 % |
| **Output** | -12 à 12 dB | 0 dB |

## Parametric EQ

Quatre bandes : un shelf grave, deux bandes en cloche et un shelf aigu, avec une courbe de réponse.

![Parametric EQ.](img/fx-parametriceq.png)

| Bande | Plage de fréquences | Par défaut | Q par défaut |
|---|---|---|---|
| **Low** | 30 à 400 Hz | 100 Hz | 0,7 |
| **Low Mid** | 100 Hz à 2 kHz | 400 Hz | 1,0 |
| **High Mid** | 500 Hz à 8 kHz | 2 kHz | 1,0 |
| **High** | 2 à 16 kHz | 6 kHz | 0,7 |

Chaque bande a **Gain** (−15 à +15 dB), **Freq** et **Q** (0,2 à 8). **Level** (−12 à +12 dB) règle la sortie.

## Mid-Side EQ

Sépare un son stéréo en **mid** (ce que les deux canaux ont en commun : voix, grosse caisse, basse) et **side** (ce qui les distingue : la largeur des guitares, la réverbération, les cymbales), égalise chacun séparément puis les remet ensemble. Coupez les graves du side pour garder la basse au centre, montez les aigus du side pour ouvrir un mur de guitares, ou creusez le mid là où la voix a besoin de place. Une entrée mono n’a pas de side et ressort comme mid.

![Mid-Side EQ.](img/fx-midsideeq.png)

Chacune des deux voies, **Mid** et **Side**, a un shelf grave, un pic et un shelf aigu, chacun avec **Gain** (−15 à +15 dB) et **Freq**, le pic aussi avec **Q** (0,2 à 8), et un **Level** (−12 à +12 dB). **Side Level** vers le bas rétrécit le son, vers le haut l’élargit. **Mono Below** (20 à 400 Hz, désactivé à 20) retire du side tout ce qui est sous cette fréquence, la basse reste ainsi au centre ; le shelf grave du side agit au-dessus.

## Spectra EQ

Un égaliseur dynamique à 24 bandes sur une courbe interactive, avec un spectre derrière. Ajoutez des bandes sur la courbe, faites-les glisser et choisissez leur type.

![Spectra EQ.](img/fx-spectraeq.png)

| Commande (par bande) | Plage | Ce qu'elle fait |
|---|---|---|
| **On** | | Active la bande. |
| **Type** | Bell, Low Shelf, High Shelf, Low Cut, High Cut, Notch, Band Pass, Tilt Shelf | La forme de la bande. |
| **Freq** | 20 Hz à 20 kHz | La fréquence centrale ou de coupure. |
| **Gain** | −30 à +30 dB | De combien elle accentue ou atténue. |
| **Q** | 0,1 à 30 | La largeur de la bande. |
| **Slope** | 6, 12, 18, 24, 36, 48, 72, 96 dB/oct | La raideur des coupures. |
| **Dynamic** | | Fait réagir la bande au niveau du son. |
| **Threshold** | −60 à 0 dB | Le niveau où l'action dynamique commence. |
| **Range** | 1 à 30 dB | De combien la dynamique déplace le gain de la bande. |
| **Attack** | 1 à 500 ms | La rapidité de réaction. |
| **Release** | 10 à 2000 ms | La rapidité de relâchement. |
| **Band Sidechain** | | La bande écoute l'entrée sidechain au lieu du signal principal. |

**Output** (−24 à +24 dB) règle le niveau final. Le Spectra EQ a aussi un ducking par sidechain.

## Chorus et Flanger

Une ligne à retard oscillante avec un signal traité stéréo. Le Flanger a un retard court et de la réinjection ; le Chorus un retard plus long et aucune par défaut.

![Chorus.](img/fx-chorus.png)

![Flanger.](img/fx-flanger.png)

| Commande | Chorus | Flanger |
|---|---|---|
| **Rate** | 0,05 à 10 Hz (0,8 Hz) | 0,05 à 10 Hz (0,25 Hz) |
| **Depth** | 0 à 100 % (50 %) | 0 à 100 % (70 %) |
| **Delay** | 5 à 30 ms (12 ms) | 0,3 à 8 ms (2 ms) |
| **Feedback** | −90 à +90 % (0 %) | −90 à +90 % (50 %) |
| **Mix** | 0 à 100 % (50 %) | 0 à 100 % (50 %) |

## Doubler

Un doublage de la prise pour les voix et les guitares : deux copies du son, une de chaque côté, chacune un peu en retard et dont le timing fluctue comme dans une seconde interprétation. Elles se placent sous l’original, qui reste au centre. Les deux copies sont toujours en retard, il n’y a donc pas de latence.

![Doubler.](img/fx-doubler.png)

| Commande | Plage | Par défaut |
|---|---|---|
| **Delay** | 10 à 60 ms | 25 ms |
| **Variation** | 0 à 100 % | 50 % |
| **Speed** | 0.1 à 3 Hz | 0.6 Hz |
| **Width** | 0 à 100 % | 100 % |
| **Mix** | 0 à 100 % | 50 % |

**Variation** règle l’ampleur des fluctuations du timing de chaque copie, **Speed** leur rapidité ; à 0, les copies sont de simples échos. **Width** à 0 place les deux copies au centre.

## Phaser

De quatre à douze étages passe-tout.

![Phaser.](img/fx-phaser.png)

| Commande | Plage | Par défaut |
|---|---|---|
| **Rate** | 0,05 à 5 Hz | 0,5 Hz |
| **Depth** | 0 à 100 % | 70 % |
| **Feedback** | -90 à 90 % | 50 % |
| **Stages** | 4, 6, 8, 12 | |
| **Mix** | 0 à 100 % | 100 % |

## Tremolo

Modulation du volume avec une onde sinusoïdale, triangulaire ou carrée.

![Tremolo.](img/fx-tremolo.png)

| Commande | Plage | Par défaut |
|---|---|---|
| **Rate** | 0,5 à 30 Hz | 5 Hz |
| **Depth** | 0 à 100 % | 60 % |
| **Shape** | Sine, Triangle, Square | |

## Ring Mod

Multiplie la guitare par une porteuse pour des sons métalliques, semblables à des cloches.

![Ring Mod.](img/fx-ringmod.png)

| Commande | Plage | Par défaut |
|---|---|---|
| **Freq** | 20 à 5000 Hz | 300 Hz |
| **Wave** | Sine, Square, Saw | |
| **Mix** | 0 à 100 % | 100 % |
| **Level** | -12 à 12 dB | 0 dB |

## Auto-Wah

Un filtre passe-bande résonant qui suit votre jeu : plus l’attaque est forte, plus il va loin de **Bottom** vers **Top** (**Down** fait l’inverse). **Sensitivity** l’adapte au niveau de la guitare.

![Auto-Wah.](img/fx-autowah.png)

| Commande | Plage | Par défaut |
|---|---|---|
| **Sensitivity** | 0 à 100 % | 50 % |
| **Attack** | 1 à 100 ms | 10 ms |
| **Release** | 10 à 1000 ms | 150 ms |
| **Bottom** | 100 à 800 Hz | 300 Hz |
| **Top** | 800 à 5000 Hz | 2200 Hz |
| **Resonance** | 1 à 12 | 4 |
| **Direction** | Up, Down | Up |
| **Mix** | 0 à 100 % | 100 % |

## Clipper

Coupe les crêtes à un plafond, instantanément, sans attaque ni relâchement. Sur un bus de batterie, il enlève la pointe des coups : la batterie devient plus forte sans le pompage d'un limiteur. **Softness** courbe le signal avant le plafond : 0 % est un écrêtage dur ; plus haut, c'est plus rond et cela commence plus tôt.

![Clipper.](img/fx-clipper.png)

| Commande | Plage | Par défaut |
|---|---|---|
| **Drive** | 0 à 24 dB | 0 dB |
| **Ceiling** | -24 à 0 dB | -1 dB |
| **Softness** | 0 à 100 % | 25 % |
| **Output** | -12 à 12 dB | 0 dB |

Le clipper travaille à quatre fois la fréquence d'échantillonnage pour rester propre. **CUT** montre combien est coupé des crêtes. **Match level** retire le drive à la sortie, pour comparer le son et non le volume.

## Limiter

Un limiteur brick-wall avec 1 ms d'anticipation (lookahead).

![Limiter.](img/fx-limiter.png)

| Commande | Plage | Par défaut |
|---|---|---|
| **Input** | 0 à 24 dB | 0 dB |
| **Ceiling** | -12 à 0 dB | -1 dB |
| **Release** | 10 à 1000 ms | 100 ms |

## Multiband Comp

Trois bandes, séparées par des filtres de croisement Linkwitz-Riley. Chaque bande a son propre **Threshold** (−60 à 0 dB, par défaut −24), **Ratio** (1 à 20, par défaut 4:1) et **Gain** (−12 à +12 dB).

![Multiband Comp.](img/fx-multiband.png)

| Commande | Plage | Par défaut |
|---|---|---|
| Croisement **Low / Mid** | 60 à 800 Hz | 200 Hz |
| Croisement **Mid / High** | 800 Hz à 8 kHz | 2,5 kHz |
| **Attack** | 0,5 à 100 ms | 10 ms |
| **Release** | 20 à 1000 ms | 150 ms |
| **Output** | −12 à +12 dB | 0 dB |

## Harmonizer

Ajoute une copie de la guitare décalée en hauteur (avec un vocodeur de phase) et la mélange à la guitare sèche.

![Harmonizer.](img/fx-harmonizer.png)

| Commande | Plage | Par défaut |
|---|---|---|
| **Shift** | −12 à +12 demi-tons | +12 |
| **Level** | 0 à 100 % | 50 % |
| **Dry** | 0 à 100 % | 100 % |

## Delay

Un delay de style analogique : la commande **Tone** assombrit les répétitions dans la boucle de réinjection. Changer **Time** pendant que vous jouez fait glisser la hauteur, comme sur une bande.

![Delay.](img/fx-delay.png)

| Commande | Plage | Par défaut |
|---|---|---|
| **Time** | 20 à 2000 ms | 400 ms |
| **Feedback** | 0 à 95 % | 35 % |
| **Tone** | 0 à 10 | 6 |
| **Mix** | 0 à 100 % | 35 % |
| **Ping-Pong** | Off / On | Off |
| **Sync** | Off / On | Off |
| **Note** | 1/1, 1/2, 1/2., 1/4, 1/4., 1/4T, 1/8, 1/8., 1/8T, 1/16, 1/16., 1/16T | 1/4. |

Avec **Sync** activé, le temps suit le tempo (le tempo du projet dans Redwing) dans la valeur de note choisie. Il y a aussi un tap tempo.

## Reverb

Une réverbération stéréo.

![Reverb.](img/fx-reverb.png)

| Commande | Plage | Par défaut |
|---|---|---|
| **Decay** | 0 à 10 | 5 |
| **Tone** | 0 à 10 | 5 |
| **Mix** | 0 à 10 | 3 |

## Shimmer

Une réverbération dont la queue est décalée d'une octave vers le haut et réinjectée, pour des pads cristallins et ascendants.

![Shimmer.](img/fx-shimmer.png)

| Commande | Plage | Par défaut |
|---|---|---|
| **Decay** | 0 à 10 | 6 |
| **Shimmer** | 0 à 10 | 5 |
| **Tone** | 0 à 10 | 6 |
| **Mix** | 0 à 10 | 4 |

## Pitch Correction

Tire une note chantée vers la note la plus proche de la tonalité. Pour **une seule voix à la fois** : les accords et plusieurs chanteurs sur une même piste ne sont pas corrigés.

![Pitch Correction.](img/fx-pitchcorrection.png)

| Commande | Plage | Par défaut |
|---|---|---|
| **Key** | C à B | C |
| **Scale** | Chromatic (chaque demi-ton), Major, Minor (naturelle) | Chromatic |
| **Speed** | 0 à 400 ms : la rapidité avec laquelle la hauteur est tirée | 40 ms |
| **Amount** | 0 à 100 % : jusqu'où elle est tirée | 100 % |
| **Voice** | Bass, Baritone, Tenor, Alto, Soprano : qui chante | Bass |

**Voice** règle la note la plus grave que le plugin entend : plus la voix est aiguë, plus le retard est court. Une note plus grave passe sans correction.

| Voix | Note la plus grave entendue | Retard |
|---|---|---|
| **Bass** | 75 Hz (environ ré2) | 29 ms |
| **Baritone** | 95 Hz (fa#2) | 23 ms |
| **Tenor** | 125 Hz (si2) | 18 ms |
| **Alto** | 170 Hz (fa3) | 13 ms |
| **Soprano** | 240 Hz (si3) | 9 ms |

Le grand affichage montre la note vers laquelle la voix est tirée et de combien elle en était éloignée, en cents.

- Pour un résultat naturel, gardez **Speed** entre 40 et 150 ms : le vibrato et les glissandos entre les notes survivent.
- **Speed** à 0 donne l'effet dur, robotique.
- Si vous connaissez la tonalité du morceau, réglez-la avec **Major** ou **Minor** : les notes hors de celle-ci ne sont alors jamais choisies.

Il entend les hauteurs jusqu'à 1000 Hz. Les consonnes, les respirations et le silence passent tels quels. Redwing recale le retard à la lecture. Pour vous écouter à travers lui en chantant, choisissez la **Voice** la plus aiguë qui couvre encore votre note la plus grave et gardez petit le tampon de la carte son.

## Utility

Les petits travaux sur n'importe quelle piste ou bus.

![Utility.](img/fx-utility.png)

| Commande | Plage | Par défaut |
|---|---|---|
| **Gain** | -24 à +24 dB | 0 dB |
| **Width** | 0 à 200 % (0 est mono, 100 le laisse tel quel) | 100 % |
| **Balance** | -100 (gauche seulement) à 100 (droite seulement) | 0 |
| **Mono** | activé ou désactivé | désactivé |
| **Invert L**, **Invert R** | inversent la phase d'un côté | désactivé |

La phase est inversée avant Width et Mono, de sorte que vous pouvez réparer un enregistrement en opposition de phase puis le ramener en mono.

## Imager

La largeur stéréo des graves, des médiums et des aigus, chacune à part. 0 % est mono, 100 % laisse la bande telle quelle, 200 % double le signal latéral. Un point de départ courant : graves étroits, aigus plus larges. La somme mono ne change à aucune largeur.

![Imager.](img/fx-imager.png)

| Commande | Plage | Par défaut |
|---|---|---|
| **Low Width** | 0 à 200 % | 100 % |
| **Mid Width** | 0 à 200 % | 100 % |
| **High Width** | 0 à 200 % | 100 % |
| **Low / Mid** | 40 à 800 Hz | 150 Hz |
| **Mid / High** | 1000 à 12000 Hz | 4000 Hz |

**Solo** sous un bouton de largeur fait entendre cette bande seule, ce qui aide à régler les fréquences de coupure. Un second clic ramène les autres.

**CORRELATION** proche de +1 est presque mono, 0 est très large ; sous 0, une grande partie du son disparaît en écoute mono. Sur un enregistrement mono il n'y a rien à élargir : utilisez d'abord **Doubler**.

## Meter

Montre le volume d'une piste, d'un bus ou du master, sans changer le son.

![Meter.](img/fx-meter.png)

- Volume **Momentary** (les 400 dernières ms), **Short term** (les 3 dernières s) et **Integrated** (tout depuis la dernière réinitialisation, pauses exclues) en LUFS, selon l'ITU-R BS.1770.
- **True peak** en dBTP : la crête la plus haute depuis la dernière réinitialisation, y compris les crêtes entre les échantillons.
- **Spectrum** : les fréquences de 20 Hz à 20 kHz.

**Reset** relance le volume intégré et le true peak : appuyez dessus, puis jouez la partie que vous voulez mesurer. Mettez le Meter en dernier dans la chaîne pour mesurer ce qui en sort.

## Ducking par sidechain

Certains effets ont une section **ducking** à utiliser avec une entrée sidechain (quand l'hôte en fournit une). Tant que le signal sidechain est fort, l'effet s'estompe vers le son sec.

| Commande | Plage | Ce qu'elle fait |
|---|---|---|
| **Duck** | 0 à 100 % | À quel point l'effet est retiré. 0 est désactivé. |
| **Duck Threshold** | −60 à 0 dB | Le niveau du sidechain où le ducking commence. |
| **Duck Attack** | 1 à 200 ms | La rapidité avec laquelle il baisse. |
| **Duck Release** | 10 à 1000 ms | La rapidité avec laquelle il revient. |

Les filtres High Pass, Low Pass et Band Pass et les égaliseurs Graphic, Parametric et Spectra ont le ducking.

Le **Compressor** en mode Full a aussi une entrée sidechain : là, le sidechain baisse le son au lieu d'estomper un effet. Voir [Compressor](#compressor).

## Stéréo

Les égaliseurs et les filtres travaillent en stéréo. Les plugins de dynamique (gate, compresseur, limiteur, compresseur multibande), le Denoiser, le De-Esser, le Leveler et le Saturator traitent chaque canal. Utility et Meter travaillent aussi en stéréo. Les autres effets additionnent leur entrée en mono et donnent un résultat stéréo.

Les modèles d'amplis (`.nam`) et les réponses impulsionnelles de baffles ne sont pas fournis : mettez les vôtres dans `~/Documents/Redwing/AmpSim` et `~/Documents/Redwing/CabSim`. Les sous-dossiers deviennent des sous-menus.

# Synth

Synth est un synthétiseur logiciel hybride. Il a un supersaw à sept voix, un oscillateur à tables d'ondes, deux filtres, une matrice de modulation que vous réglez simplement en faisant glisser, un arpégiateur à pas et un trance gate. Ajoutez-le à une piste MIDI, armez la piste et jouez.

![La page SYNTH : deux oscillateurs, deux filtres, l'enveloppe, les sections voix et master.](img/synth.png)

### Points forts

- **133 presets d'usine**, dont 23 Industrial et 45 Metal, Metalcore et Punk : leads, pads, basses, claviers, sons pincés et effets. Ouvrez le navigateur de presets et trouvez un son en une minute.
- **Un son que vous bougez avec les mains.** Prenez une source (un LFO, une enveloppe, la vélocité, une macro) et faites-la glisser sur un bouton. Un anneau de la couleur de la source apparaît autour du bouton et montre la profondeur.
- **Des tables d'ondes sans compromis.** 29 tables prêtes ; vos propres fichiers WAV au format Serum / Vital se glissent simplement dans la fenêtre. Chaque trame est préparée pour chaque octave, donc les notes aiguës n'ont pas de repliement (aliasing).
- **Un arpégiateur pour les métriques inhabituelles.** 16 pas, chacun avec silence, accent, liaison et transposition : le 7/8 et le 13/16 se programment en une minute.
- **Fonctions modernes.** MPE, micro-accordage Scala, jusqu'à 32 voix, un mode High quality avec suréchantillonnage, annulation et rétablissement, comparaison A/B et MIDI learn sur chaque bouton.
- **Vous voyez ce qui se passe.** La forme des oscillateurs, les enveloppes, les LFO en mouvement, un oscilloscope et un spectre.

## Utiliser la fenêtre

La fenêtre a quatre pages, choisies en haut à gauche : **SYNTH** (la source sonore), **MOD** (modulation), **ARP** (arpégiateur et gate) et **FX** (effets). La bande du haut comprend :

- la **barre de presets** : des flèches pour parcourir les presets, le nom (cliquez dessus pour ouvrir le navigateur) et **Save** ;
- **Undo** et **Redo** ;
- les emplacements **A** et **B**, et **A → B** pour copier le son actuel dans l'autre emplacement, afin de comparer deux variantes ;
- le **Tempo** (utilisé quand il n'y a pas de tempo de l'hôte).

En bas se trouvent la **bande des sources de modulation** et un **clavier**.

**Boutons :**

- **Faites glisser** un bouton vers le haut ou le bas pour le changer, ou utilisez la **molette**.
- Maintenez <kbd>Shift</kbd> pour un contrôle dix fois plus fin.
- **Cliquez sur un bouton** (ou sur la valeur dessous) pour taper une valeur exacte.
- **Double-clic** pour remettre le bouton à sa valeur par défaut.
- **Clic droit** sur un bouton pour **MIDI learn** : choisissez-le, puis bougez un bouton de votre contrôleur. Le numéro de contrôleur appris est affiché dans l'étiquette.
- Taille de la fenêtre : faites glisser le coin de la fenêtre, de 70 % à 300 %.

Les cases à pas et à flèches (comme *Octave*, *Semi*, *Unison*) changent en cliquant sur leur moitié gauche ou droite, en glissant ou avec la molette. Tout change en douceur, sans claquements, y compris sous automation.

## Presets

133 presets d'usine : **Industrial** (23), **Metal** (15), **Metalcore** (15), **Punk** (15), **Lead** (13), **Pad** (12), **Bass** (12), **Keys** (10), **Pluck** (9), **FX** (8) et **Init**.

![Le navigateur de presets : recherche, catégories et favoris.](img/synth-browser.png)

Cliquez sur le nom du preset pour ouvrir le **navigateur**. Tapez dans le champ de recherche pour trouver un preset par nom ou catégorie, marquez des favoris avec l'étoile et n'affichez qu'eux avec **Favourites**. Cliquez sur un preset pour le charger ; **Close** ramène à la page où vous étiez.

**Save** enregistre votre propre preset. Choisissez un nom et une catégorie ; il est écrit dans `~/Documents/Redwing/Synth/Presets/<Category>/` et apparaît dans le navigateur. Un preset retient chaque bouton, la modulation, l'arpégiateur et les effets (mais pas le tempo, le MPE ni l'accordage, qui appartiennent au projet).

!!! tip "Comparer avec A/B"
    Faites un changement dont vous n'êtes pas sûr, copiez le son avec **A → B**, continuez à ajuster dans B, et alternez entre A et B pendant qu'un accord est tenu pour entendre lequel est meilleur.

## La page SYNTH

### Oscillateurs

Il y a deux oscillateurs. Chacun peut être une onde **saw**, **square**, **triangle** ou **sine** (PolyBLEP, sans repliement) ou une **table d'ondes**.

| Commande | Ce qu'elle fait |
|---|---|
| **Octave**, **Semi** | La hauteur de l'oscillateur en octaves et demi-tons. |
| **Unison** | Jusqu'à 7 voix par oscillateur, jouées ensemble et légèrement désaccordées. |
| **Detune** | L'écart entre les voix de l'unisson. |
| **Level** | Le niveau de l'oscillateur. |
| **Position** | Pour les tables d'ondes : l'endroit de la table où joue l'oscillateur. Fonctionne aussi comme simple commande pour les autres formes. |
| **Table** | Choisit la table d'ondes (voir ci-dessous). |
| **Free / Sync** (osc 2) | **Sync** synchronise durement l'oscillateur 2 sur l'oscillateur 1, avec le saut adouci pour réduire le repliement. |
| **FM** (osc 2) | Modulation de phase de l'oscillateur 2 par l'oscillateur 1. |

L'affichage à côté de chaque oscillateur montre sa forme d'onde, ou la trame actuelle de la table d'ondes.

### Sub et bruit

**Sub** est une onde sinusoïdale une octave plus bas, et **Noise** est du bruit blanc. Les deux sont mélangés avec leur propre niveau.

### Tables d'ondes

Sept tables sont intégrées au programme (Classic, Pulse, Sync, Vocal, Fold, Drawbar, Steps). Vingt-deux autres sont des tables d'usine faites à partir d'ondes à cycle unique de la collection [AKWF](https://github.com/KristofferKarlAxelEkstrand/AKWF-FREE) (CC0) : Bowed, Choir, FM Spectra, Tonewheel, Tines, Pickup, Low Wire, Chip, Overdrive, Reeds et d'autres.

Le bouton **Position** parcourt en douceur les trames de la table. Chaque trame est préparée pour chaque octave, donc les notes aiguës n'ont pas de repliement. Le grand affichage montre les trames empilées en profondeur avec la trame actuelle en surbrillance ; vous pouvez aussi faire glisser la position à la souris directement sur l'affichage.

**Vos propres tables.** Utilisez des fichiers WAV au format Serum / Vital (trames de 2048 échantillons). Mettez-les dans `~/Documents/Redwing/Synth/Wavetables/` et ils apparaissent dans la liste, ou choisissez **Load file…** pour ouvrir n'importe quel WAV, ou faites simplement glisser un WAV depuis votre gestionnaire de fichiers sur la liste **Table**. Les presets et les projets retiennent le fichier.

### Filtres

**Filter 1** a les types **LP**, **HP**, **BP** (12 dB par octave), **LP24** (une échelle de 24 dB), **HP24** et **Notch**, avec **Cutoff**, **Resonance**, **Env** (de combien l'enveloppe du filtre ouvre la fréquence de coupure) et **Drive** avant le filtre. **Filter 2** a les mêmes types plus **Off**, avec sa propre coupure et sa propre résonance, et fonctionne en **Serial** (après le filtre 1) ou en **Parallel** (à côté). L'anneau orange autour de la coupure montre la quantité de l'enveloppe.

### Enveloppe

Une section ADSR avec trois onglets : **AMP** (le volume), **FILTER** et **MOD** (une enveloppe de réserve pour la matrice de modulation). **Attack**, **Decay**, **Sustain** et **Release** sont les quatre habituels ; **Curve** courbe les segments de lignes droites vers une forme exponentielle (une attaque rapide et une longue queue). L'affichage à droite dessine l'enveloppe.

### Voice

- **Poly**, **Mono** et **Leg** (legato) sont les modes de jeu ; **Glide** glisse entre les notes.
- **Bend Range** règle l'amplitude de la molette de pitch bend, 0–24 demi-tons.
- **Voices** règle la polyphonie, jusqu'à 32. Une voix volée n'est pas coupée : elle glisse vers la nouvelle note.

### Master

- **Velocity** règle à quel point la vélocité de la touche influence le son.
- **Width** règle la largeur stéréo, **Volume** le niveau de sortie.
- Qualité **Normal / High** : High fait tourner les voix à deux fois la fréquence d'échantillonnage, avec moins de repliement dû à la FM, à la synchro et à la résonance, pour environ deux fois la charge du processeur.
- **MPE** (zone basse) : chaque note a son propre pitch bend (48 demi-tons), sa pression et son timbre (CC 74, une source dans la matrice).
- **Tuning** : 12-TET ou une gamme Scala. Mettez les fichiers `.scl` (avec un `.kbm` du même nom, si vous en avez un) dans `~/Documents/Redwing/Synth/Tunings/`. Le MPE et l'accordage appartiennent au projet, pas aux presets.

## La page MOD

![La page MOD : deux LFO, quatre macros et la matrice à 8 emplacements.](img/synth-mod.png)

### LFO

Il y a deux LFO avec les formes sinus, triangle, dent de scie, carré et échantillonneur-bloqueur (sample-and-hold).

| Commande | Ce qu'elle fait |
|---|---|
| **Rate** | La vitesse en hertz, ou en valeurs de notes quand il est synchronisé. |
| **Amount** (LFO 1) | Une quantité directe vers **Cutoff** ou **Pitch**, choisie avec les boutons sous les formes. Le LFO 2 ne fonctionne que par la matrice. |
| **Phase** | L'endroit de son cycle où le LFO démarre. |
| **Delay** | Le LFO apparaît progressivement pendant cette durée après le début de la note. |
| **Free / Sync** | Sync suit le tempo de l'hôte, avec des valeurs de notes de 4 mesures à 1/32, y compris pointées et triolets. |
| **Retrig / Free** | **Retrig** relance le cycle à chaque note ; **Free** fait tourner un cycle pour toutes les voix (sur le temps quand il est synchronisé). |

### Macros

Quatre boutons **macro** sont des sources pour la matrice : un bouton peut bouger plusieurs paramètres à la fois.

### Modulation par glissement

La bande au-dessus du clavier liste les **sources de modulation** : LFO 1, LFO 2, Filter Env, Amp Env, Velocity, Wheel, Pressure, Key, Random, Macro 1–4, Mod Env et Timbre. **Faites glisser une source à la souris sur n'importe quel bouton.** Un anneau de la couleur de la source apparaît autour du bouton et montre la profondeur et la direction ; un petit point à côté vous permet de glisser vers le haut ou le bas pour changer la profondeur, et un double-clic supprime la connexion.

### La matrice de modulation

Les mêmes connexions sont listées dans la **matrice de modulation** : huit emplacements, chacun avec une source, une cible et un curseur de quantité de −1 à +1. Les sources comprennent l'aftertouch, la hauteur de la note et un nombre aléatoire par note. Les cibles comprennent la hauteur, les niveaux, la position dans la table d'ondes, le désaccordage, la FM, le sub, le bruit, la coupure et la résonance des deux filtres, la saturation, le volume, le panoramique et la vitesse du LFO.

!!! note "Une façon rapide d'apprendre"
    Chargez un preset que vous aimez et regardez la matrice sur cette page : elle montre exactement comment le son bouge.

## La page ARP

![La page ARP : arpégiateur, grille de pas et trance gate.](img/synth-arp.png)

### Arpégiateur

Mettez l'arpégiateur sur **On** et tenez un accord. La direction peut être **Up**, **Down**, **U/D** (montant et descendant) ou **Rnd** ; **Octaves** étend le motif sur 1 à 3 octaves ; **Rate** règle la valeur de note, calée sur le tempo de l'hôte ; **Length** règle la durée de chaque note. **Latch** continue à jouer après que vous avez lâché les touches, et un nouvel accord remplace l'ancien.

### Grille de pas

Les 16 **pas** forment le motif. Cliquez sur un pas pour le faire passer par **rest**, **note**, **accent** et **tie** (une liaison le relie au pas précédent). Le nombre sous chaque pas est sa **transposition** en demi-tons, de −12 à +12. **Steps** règle la longueur du motif, de 1 à 16, de sorte que les métriques impaires comme le 7/8 ou le 13/16 sont faciles à programmer.

### Trance gate

Le **gate** hache le son de façon rythmique. Choisissez un **Pattern** (**Straight**, **Gallop**, **Offbeat**, **3-3-2**, **Stutter**) et un **Rate** ; **Depth** règle la profondeur de fermeture du gate (0 est désactivé).

Le graphique **output level** en dessous montre les trois dernières secondes de la sortie, pour que vous voyiez comment l'arpégiateur, le gate et les enveloppes façonnent le son.

## La page FX

![La page FX : la chaîne d'effets, un oscilloscope et un spectre.](img/synth-fx.png)

Les effets s'enchaînent dans cet ordre : **DIST → GATE → MOD FX → DELAY → REVERB → EQ → COMP → LIMITER**.

| Effet | Ce qu'il fait |
|---|---|
| **DIST** | **Off**, **Drive**, **Clip** (avec suréchantillonnage 4×) ou **Crush**. **Amount** et **Tone**. |
| **MOD FX** | **Chorus**, **Flanger** ou **Phaser** avec **Rate**, **Depth** et **Mix**. |
| **LIMITER** | Un limiteur de sécurité en sortie, **On** par défaut. |
| **DELAY** | **Sync** (valeurs de notes d'après le tempo de l'hôte) ou **Time** (millisecondes). **Feedback**, **Tone** (assombrit les répétitions), la quantité (**Delay**), et **Stereo** ou **Ping-Pong**. Changer le temps fait glisser, comme un delay à bande. |
| **REVERB** | Une réverbération sur un réseau de lignes à retard à réinjection : **Pre-Delay**, **Size**, **Decay**, **Damping**, **Width** et la quantité (**Reverb**). |
| **EQ** | Trois bandes : **Low**, une bande **Mid** avec sa **Mid Freq**, et **High**. |
| **COMPRESSOR** | **Off/On**, **Threshold**, **Ratio**, **Attack**, **Release** et **Gain**. |

L'**oscilloscope** et le **spectre** en bas montrent la sortie pendant que vous jouez.

## Conseils de son

- **Leads épais.** Utilisez l'unison 7 sur l'oscillateur 1 avec un désaccordage modéré, un second oscillateur une octave plus bas, et un peu de **Sub**.
- **Du mouvement dans un pad.** Faites glisser le LFO 2 (lent) sur la **Position** de la table d'ondes et sur **Cutoff**, et gardez son **Delay** long pour que le mouvement arrive après le début de l'accord.
- **Expression.** Faites glisser **Wheel** ou **Pressure** sur la coupure pour contrôler le jeu ; **Velocity** sur le volume pour la dynamique.
- **Rythme.** Activez l'arpégiateur, réglez **Latch**, et changez **Steps** à 7 ou 13 pour une métrique impaire.
- **Économiser le processeur.** Baissez **Voices**, gardez **Quality** sur Normal et utilisez moins de voix d'unison.

# Drums

Drums est un échantillonneur de batterie multi-micros. Il est fait pour ce dont un guitariste a besoin chez lui : une batterie crédible, un groove qui sonne déjà comme un groupe, et une console que vous n'avez pas besoin de quitter le plugin pour utiliser. Chargez une batterie, faites glisser un groove sur une piste, enregistrez votre guitare par-dessus.

![La page KIT. Cliquez sur n'importe quel élément pour le jouer.](img/drums-kit.png)

### Ce qui le fait sonner vrai

- **Une batterie qu'on joue, pas des échantillons qu'on déclenche.** Chaque frappe a été enregistrée sur tous les micros à la fois. Drums choisit la frappe selon la vélocité avec un peu d'aléatoire et ne joue jamais deux fois de suite la même, et le charleston s'étouffe tout seul.
- **150 grooves en 9 styles**, avec des breaks de toms toutes les 4 ou 8 mesures. Faites-en glisser un sur une piste en MIDI et écrivez votre riff autour.
- **Une console complète à l'intérieur** : égaliseur, compresseur, panoramique, mute, solo et polarité pour chaque micro, une sortie séparée pour chacun, et un compresseur de bus Glue.
- **Construisez votre propre batterie.** Remplacez n'importe quel élément par un autre d'une batterie installée ; la console et le routage restent comme ils étaient.
- **Joue le MIDI que vous avez déjà**, avec des cartes de batterie pour Superior Drummer 3, Steven Slate Drums 5 et MT Power Drum Kit 2.

Les batteries sont volumineuses : la principale, CrocellKit, utilise plusieurs gigaoctets de mémoire (moins en 16 bits, voir *Settings*). Un ordinateur avec 16 Go de mémoire est recommandé.

## Se procurer des batteries

Les batteries ne font pas partie de Redwing car elles pèsent des gigaoctets. **MENU → Download kits…** télécharge ces batteries DrumGizmo gratuites dans votre dossier de batteries ; un téléchargement interrompu reprend la fois suivante.

| Batterie | Taille | Remarques |
|---|---|---|
| **CrocellKit** | 5,6 Go | Une batterie rock complète et polyvalente avec 27 instruments. |
| **DRSKit** | 2,8 Go | |
| **MuldjordKit** | 2,5 Go | |
| **The Aasimonster** | 2,4 Go | |

Vous pouvez aussi y décompresser une batterie à la main : chaque batterie va dans son propre dossier avec son fichier XML drumkit, ou ses fichiers SFZ. Drums lit le format de batterie DrumGizmo et les batteries SFZ (couches de vélocité, round robin, gain de vélocité). Certaines batteries ont des canaux « trigger » ; ils démarrent coupés.

## La fenêtre Drums

Drums a quatre pages, choisies avec les boutons du haut : **KIT**, **MIXER**, **GROOVES** et **MAP**. L'en-tête contient aussi :

- **MENU** : *Settings…*, *Download kits…*, *Export .drumpack pack…*, *Open kits folder…* et *Window size…*.
- La **liste des batteries** : chaque batterie trouvée dans votre dossier de batteries. La ligne à côté montre ce qui est chargé (par exemple « CrocellKit, 27 instruments, 6.18 GB »).
- **SAVE** : enregistre ce qui joue comme une batterie à part entière, avec ses éléments remplacés, sa console et son feeling. Elle apparaît ensuite dans la liste des batteries sous *My Kits*.

La fenêtre peut être mise à l'échelle de 60 % à 300 % : faites glisser son coin, ou utilisez **MENU → Window size…**. Les boutons se comportent partout de la même façon : **faites glisser** vers le haut ou le bas, maintenez <kbd>Shift</kbd> pour un contrôle dix fois plus fin, utilisez la **molette**, **double-cliquez** pour réinitialiser, et cliquez sur un bouton pour taper sa valeur.

## La page KIT

La page KIT montre la batterie dessinée comme un vrai kit. **Cliquez sur un fût ou une cymbale pour le jouer** (maintenez <kbd>Shift</kbd> pour le jouer doucement). Les frappes qui arrivent par MIDI allument les éléments, pour que vous voyiez ce qui est joué.

### Le panneau PIECE

Cliquez sur un élément et le panneau **PIECE** à droite montre son nom et ses articulations : pour la caisse claire, ce sont *Hit*, *Rest*, *Rim* et *Rim Shot*, chacune avec sa note MIDI (38 D1, 39 D#1, 37 C#1, 40 E1). Cliquez sur l'une pour l'entendre.

La liste en haut du panneau vous permet de **remplacer l'élément** : choisissez une autre caisse claire, un autre tom, une autre grosse caisse ou une autre cymbale de la même batterie ou de n'importe quelle autre batterie installée. Drums garde les notes, les micros et le niveau de crête de l'ancien élément, de sorte que votre console et le routage de votre DAW ne changent pas. Le choix est enregistré avec la session. Un élément apporté d'une autre batterie n'apporte que son son proche. Choisissez *As in the kit* pour remettre l'original.

!!! tip "Construisez une batterie avec les meilleures pièces"
    Prenez la caisse claire d'une batterie, les cymbales d'une autre et gardez le son de salle de la première. Quand cela vous plaît, appuyez sur **SAVE** pour le conserver comme l'une de vos propres batteries.

### Le panneau FEEL

| Bouton | Ce qu'il fait |
|---|---|
| **VEL CURVE** | Comment la force du jeu se traduit en volume (par défaut 0,60). Des valeurs plus basses rendent les notes douces plus fortes. |
| **HUMAN VEL** | Variation aléatoire de la vélocité, pour éviter un rendu mécanique. |
| **HUMAN TIME** | Variation aléatoire du timing, en millisecondes. |
| **BLEED** | À quel volume les micros qui ne visent pas l'élément le captent. 1,00 est la quantité naturelle ; 0 donne des micros proches secs et isolés. |
| **MASTER** | Le niveau de sortie (par défaut −6 dB). |

## La page MIXER

![La page MIXER : une tranche pour chaque micro et la section de sortie à droite.](img/drums-mixer.png)

Chaque micro de la batterie a une tranche de console, depuis la gauche : micros d'ambiance et overheads, charleston, ride, caisse claire dessus et dessous, toms, toms basses et micros de grosse caisse.

| Commande | Ce qu'elle fait |
|---|---|
| **LOW** | Shelf grave à 100 Hz, ±12 dB. |
| **MID** | Cloche à 800 Hz, ±12 dB. |
| **HIGH** | Shelf aigu à 6 kHz, ±12 dB. |
| **COMP** | Un compresseur à un bouton : il règle ensemble le seuil et le ratio et ajoute un gain de compensation. |
| **PAN** | Position du micro dans l'image stéréo. Les valeurs par défaut suivent le point de vue du batteur. |
| **Fader** | Le niveau du micro, en dB. |
| **M / S / Ø** | Mute, solo et inversion de polarité (phase). |
| **Output** | Où va le canal : **Main**, ou **Out 2** à **Out 9** pour mixer dans votre projet. |

À droite, la section **OUT** a le fader **MASTER**, **BLEED** et **GLUE**, un compresseur de bus qui tient toute la batterie ensemble.

Une nouvelle batterie remet la console à ses valeurs par défaut. Une session enregistrée restaure exactement sa console.

### Utiliser des sorties séparées

Dans Redwing, réglez la sortie d'un canal de micro sur *Out 2* (ou plus) et donnez à cette sortie sa propre piste dans Redwing (clic droit sur la piste Drums → **New track for an instrument output**). Le canal arrive alors sur cette piste, prêt pour votre propre égaliseur, compression et effets. Si une sortie n'est pas activée dans l'hôte, son canal joue sur **Main** à la place, de sorte que rien ne devient silencieux. Pour utiliser une piste que vous avez déjà, faites un clic droit dessus → **Play an instrument output on this track**.

## La page GROOVES

![La page GROOVES : styles et motifs à gauche, la grille du motif à droite.](img/drums-grooves.png)

Drums a 150 grooves intégrés en neuf styles : **Rock**, **Metal**, **Metalcore**, **Punk**, **Industrial**, **Shuffle**, **Funk**, **Odd** (métriques impaires) et **Ballad**. Choisissez un style en haut à gauche, puis un groove dans la liste en dessous. La grille montre le motif, une ligne par élément et une colonne par pas. La partie bleu clair est la **mesure de fill**, une envolée de toms qui remplace la dernière mesure d'un cycle, suivie d'une crash. Les métriques impaires montrent leur propre longueur de mesure (par exemple 7/8).

### Jouer un groove

- Appuyez sur **PLAY** et le groove joue au tempo du projet. Tant que le transport tourne, il reste synchronisé avec les mesures ; tant qu'il est arrêté, le groove continue à jouer seul, jusqu'à ce que vous appuyiez sur **STOP** dans Drums.
- La liste à côté de PLAY choisit la fréquence des fills (par exemple *Fill every 4 bars*).
- **HUMAN VEL** et **HUMAN TIME** agissent aussi ici.

### Mettre un groove sur une piste

La zone marquée **DRAG MIDI TO DAW** contient un cycle du groove en MIDI dans la carte de batterie actuelle. Faites-la glisser sur une piste, et la batterie devient un clip MIDI ordinaire que vous pouvez éditer, copier et arranger. **SAVE MIDI…** écrit le même cycle dans un fichier MIDI standard à la place.

## La page MAP

![La page MAP : chaque note entrante et l'élément qu'elle joue.](img/drums-map.png)

Une carte de batterie dit à Drums quelle note MIDI entrante joue quel élément. C'est ainsi que vous jouez du MIDI écrit pour un autre plugin de batterie.

- La liste **Drum map** en haut à droite choisit une carte toute faite : **Drums / General MIDI** (par défaut), et des cartes qui suivent les cartes de notes publiées de **MT Power Drum Kit 2**, **Steven Slate Drums 5** et **Superior Drummer 3**.
- Chaque ligne montre une note entrante à gauche et l'élément de Drums qu'elle joue à droite. Changez une ligne avec sa liste, ou appuyez sur **X** pour rendre la note silencieuse.
- **Last note in** montre la dernière note reçue par Drums. Jouez sur votre contrôleur ou une piste avec du MIDI, puis appuyez sur **+ ADD LAST NOTE** pour créer une ligne pour elle.
- Éditer une ligne quelconque fait passer la carte en **Custom**. Elle est enregistrée avec la session.

Le MIDI glissé hors de la page GROOVES est écrit dans la carte actuelle, il pilote donc aussi d'autres plugins qui utilisent la même carte.

## Réglages et packs

Ouvrez **MENU → Settings…** :

- **Language** : anglais, russe ou roumain.
- **Kits folder** : où Drums cherche les batteries (par défaut `~/Documents/Redwing/DrumKits`).
- **Samples in memory** : 16 ou 24 bits. 16 bits demande moins de mémoire ; 24 bits garde chaque détail des enregistrements.

Quand vous utilisez plusieurs plugins Drums dans un projet, ils partagent une seule copie de la batterie en mémoire.

**Packs.**

**MENU → Export .drumpack pack…** écrit la batterie actuelle, avec ses échantillons en 24 bits, ses micros, ses remplacements et sa console, dans un seul fichier `.drumpack`. C'est un unique fichier chiffré, pratique à copier sur un autre ordinateur.

## Conseils pour Drums

- **Mixer dans le plugin.** Commencez par l'équilibre propre de la batterie. Montez les overheads et les micros d'ambiance pour l'espace, les micros proches pour l'impact. Baissez **BLEED** pour une batterie plus serrée et plus sèche.
- **Une grosse caisse plus serrée.** Coupez le micro extérieur de la grosse caisse ou baissez son fader, et ajoutez un peu de **COMP** au micro intérieur.
- **Un toucher plus fort ou plus doux.** Utilisez **VEL CURVE** : l'abaisser relève les frappes douces, l'augmenter rend le jeu plus dynamique.
- **Programmer à la main.** Cliquez sur les éléments de la page KIT pendant que votre projet enregistre, ou jouez sur un clavier MIDI ou des pads.
- **Votre propre MIDI venu d'autres plugins.** Choisissez d'abord la bonne carte de batterie. Si un élément joue la mauvaise pièce, changez cette ligne.
- **Plusieurs sorties.** Envoyez la grosse caisse et la caisse claire vers leurs propres sorties pour une compression parallèle dans votre projet.

# Bass, Guitar et Piano

**Bass**, **Guitar** et **Piano** sont des lecteurs d'échantillons. Leurs échantillons sont libres (CC0 et similaires) et ne font pas partie de Redwing : ajoutez le plugin à une piste MIDI et appuyez sur **GET SAMPLES**, choisissez une bibliothèque et attendez le téléchargement. **FOLDER** dirige le plugin vers des échantillons que vous avez déjà. Sous Linux, le téléchargement nécessite `curl`, et les bibliothèques de piano empaquetées en 7z nécessitent `7zip` ; ce sont deux paquets Ubuntu.

![Guitar avec une bibliothèque d'échantillons chargée.](img/guitar.png)

## Bass

Basses électriques et contrebasses de Karoryfer Lecolds et D. Smolken : Growlybass, Fashionbass, Pastabass, Swagbass, Black And Blue Basses, Big Little Bass, Sneakybass, Meatbass et la contrebasse de D. Smolken (de 137 à 961 Mo chacune). La première liste choisit la bibliothèque, la seconde son preset. **DRIVE**, **TONE** et **LEVEL** façonnent le son. Les bibliothèques se trouvent dans `~/Documents/Redwing/Bass/Libraries`.

## Guitar

Deux guitares électriques de Karoryfer, une Gretsch (verte) et une Hofner (noire), avec les articulations **Sustain**, **Staccato** et **Hammer-on**.

| Commande | Ce qu'elle fait |
|---|---|
| **Legato hammer-on** | Les notes jouées legato sont jouées en hammer-on. |
| **String noise** | À quel volume sont les bruits des cordes. |
| **Cabinet** | Un baffle de haut-parleur après l'ampli. |
| **Crunch** | Saturation de l'ampli. |
| **Tone** | Plus sombre ou plus clair. |
| **Level** | Le niveau de sortie (−24 à +6 dB). |

Les échantillons se trouvent dans `~/Documents/Redwing/Guitar/Library`.

## Piano

Upright Piano KW (complet et petit), Old Piano FB (honky-tonk), deux pianos électriques FM et Scarypiano. La fenêtre fonctionne comme celle de Bass : bibliothèque, preset, **DRIVE**, **TONE**, **LEVEL**. Les bibliothèques se trouvent dans `~/Documents/Redwing/Piano/Libraries`.

# Lo-Fi et Transient Shaper

## Lo-Fi

Un disque usé et une bande cassée.

![Lo-Fi.](img/lo-fi.png)

| Commande | Ce qu'elle fait |
|---|---|
| **Vinyl**, **Crackle** | Bruit et craquements de disque. |
| **Wow**, **Warp** | Hauteur instable. |
| **Tone** | Plus sombre ou plus clair. |
| **Glitch** | À quelle fréquence quelque chose se casse. |
| **Chaos** | À quel point les glitchs sont sauvages. |
| **Mix**, **Level** | Équilibre sec/traité et niveau de sortie. |

Les boutons **Stutter**, **Reverse**, **Bit crush**, **Tape stop** et **Gate** choisissent quels glitchs peuvent se produire. Les glitchs sont décidés une fois par temps à partir de la **seed**, de sorte qu'une même seed donne les mêmes glitchs aux mêmes endroits du morceau ; **Reroll** choisit une autre seed. **Sync** suit le tempo du projet.

## Transient Shaper

Rend les frappes plus nettes ou plus douces et les queues plus longues ou plus courtes, sans seuil à régler : le niveau du signal n'a pas d'importance.

![Transient Shaper.](img/transient-shaper.png)

| Commande | Ce qu'elle fait |
|---|---|
| **Attack** | Monte ou baisse le début de chaque frappe. |
| **Sustain** | Monte ou baisse ce qui suit. |
| **Fast**, **Normal**, **Slow** | La rapidité de réaction. |
| **Soft clip** | Arrondit les crêtes en sortie. |
| **Output**, **Mix** | Niveau de sortie et équilibre sec/traité. |

Il n'ajoute aucun retard.

# Raccourcis clavier

Ce sont les valeurs par défaut. Chacune peut être changée dans **File → Options → Shortcuts**.

### Transport

| Action | Touche |
|---|---|
| Lecture / arrêt | <kbd>Enter</kbd> |
| Lecture / pause | <kbd>Space</kbd> |
| Enregistrement | <kbd>Ctrl</kbd>+<kbd>R</kbd> |
| Répétition (boucle) | <kbd>R</kbd> |
| Punch in/out | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>R</kbd> |
| Métronome | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>M</kbd> |
| Insérer un marqueur | <kbd>M</kbd> |
| Insérer une région à partir de la sélection de temps | <kbd>Shift</kbd>+<kbd>R</kbd> |
| Marqueur suivant / précédent | <kbd>Ctrl</kbd>+<kbd>→</kbd> / <kbd>Ctrl</kbd>+<kbd>←</kbd> |
| Aller au début / à la fin | <kbd>Home</kbd> / <kbd>End</kbd> |

### Édition

| Action | Touche |
|---|---|
| Annuler / rétablir | <kbd>Ctrl</kbd>+<kbd>Z</kbd> / <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>Z</kbd> ou <kbd>Ctrl</kbd>+<kbd>Y</kbd> |
| Couper / copier / coller | <kbd>Ctrl</kbd>+<kbd>X</kbd> / <kbd>C</kbd> / <kbd>V</kbd> |
| Dupliquer | <kbd>Ctrl</kbd>+<kbd>D</kbd> |
| Supprimer | <kbd>Delete</kbd> ou <kbd>Backspace</kbd> |
| Couper au curseur | <kbd>S</kbd> |
| Coller / réparer les coupes (glue / heal) | <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>G</kbd> / <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>H</kbd> |
| Tout sélectionner | <kbd>Ctrl</kbd>+<kbd>A</kbd> |
| Item properties (vitesse, hauteur) | <kbd>F2</kbd> |
| Faire défiler l'édition en cascade (ripple) | <kbd>Alt</kbd>+<kbd>P</kbd> |
| Ajouter un marqueur d'étirement | <kbd>W</kbd> |
| Prise suivante / précédente | <kbd>T</kbd> / <kbd>Shift</kbd>+<kbd>T</kbd> |
| Normaliser | <kbd>Shift</kbd>+<kbd>N</kbd> |
| Changement de tempo / de signature rythmique | <kbd>Shift</kbd>+<kbd>C</kbd> |

### Piste, fichier et affichage

| Action | Touche |
|---|---|
| Nouvelle piste | <kbd>Ctrl</kbd>+<kbd>T</kbd> |
| Retirer la piste sélectionnée | <kbd>Ctrl</kbd>+<kbd>Delete</kbd> |
| Dupliquer les pistes sélectionnées | <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>D</kbd> |
| Nouvelle / ouvrir / enregistrer la session | <kbd>Ctrl</kbd>+<kbd>N</kbd> / <kbd>O</kbd> / <kbd>S</kbd> |
| Rendre le mixage | <kbd>Ctrl</kbd>+<kbd>Alt</kbd>+<kbd>R</kbd> |
| Options | <kbd>Ctrl</kbd>+<kbd>P</kbd> ou <kbd>Ctrl</kbd>+<kbd>,</kbd> |
| Afficher / masquer la console | <kbd>Alt</kbd>+<kbd>M</kbd> |
| Zoom avant / arrière | <kbd>+</kbd> / <kbd>-</kbd> |
| Zoom pour tout afficher | <kbd>F</kbd> ou <kbd>Ctrl</kbd>+<kbd>0</kbd> |

Les commandes sans touche par défaut (Smart Tempo, Auto stretch markers, Reverse as a new take, la liste des marqueurs et d'autres) peuvent recevoir une touche dans la page Shortcuts.

## Contrôleurs MIDI

Un contrôleur MIDI (potentiomètres, faders, pads, une pédale) peut piloter Redwing. Activez d'abord l'appareil dans **File → Options → Audio and MIDI**.

- **Toute action.** Ouvrez **Options → Shortcuts**, choisissez l'action, appuyez sur **MIDI learn** et tournez un potentiomètre ou appuyez sur une touche ou un pad. L'action affiche alors une seconde pastille, par exemple *CC 64* ou *Note 36*. Une touche ou un pad la lance à l'appui ; un potentiomètre ou une pédale la lance une fois à chaque passage par le milieu. **Remove MIDI** retire l'association.
- **Faders, pan, mute et solo.** Faites un clic droit sur une tranche du mixeur (son nom ou l'espace vide) et choisissez **MIDI learn: volume**, **pan**, **mute** ou **solo**, puis bougez la commande. Un potentiomètre fixe la valeur (le fader va de −∞ à +12 dB, le pan de gauche à droite) ; une touche ou un pad bascule mute et solo. La tranche master a le volume.
- **Tout paramètre de tout plugin.** Bougez la commande dans la fenêtre du plugin, puis faites un clic droit sur le plugin dans la tranche du mixeur ou dans la liste des plugins : le dernier paramètre touché a sa propre ligne **MIDI learn: …**. Le sous-menu **MIDI learn** contient tous les paramètres, aussi ceux des plugins qui ne signalent pas leurs mouvements. Bougez ensuite le potentiomètre. Il couvre toute la plage du paramètre ; une touche ou un pad le bascule entre les extrêmes. En Touch, Latch et Write, les mouvements sont écrits dans l'enveloppe. **Remove the MIDI controls of this plugin** retire les associations.
- Une commande n'est liée qu'à une chose : la lier de nouveau la déplace. Une association faite sur un canal MIDI n'entend que ce canal ; en apprenant depuis le contrôleur, on retient le canal d'envoi.
- Les associations sont enregistrées dans les réglages du programme, pas dans la session. La télécommande offre les méthodes `midi.control.*`.

# Dossiers et fichiers

| Emplacement | Ce qu'il contient |
|---|---|
| `~/Music/Redwing` | Les sessions et les modèles de pistes. |
| `~/Redwing` | Les réglages de Redwing et `api.json`. |
| `~/.vst3/Redwing` | Les plugins de Redwing. |
| `~/Documents/Redwing/AmpSim`, `CabSim` | Vos modèles d'amplis et réponses impulsionnelles de baffles. |
| `~/Documents/Redwing/Synth` | Les presets, tables d'ondes et accordages de Synth. |
| `~/Documents/Redwing/DrumKits`, `DrumMidi` | Les batteries de Drums et le MIDI enregistré (le dossier des batteries peut être changé dans Settings). |
| `~/.config/Redwing/Drums` | Les réglages de Drums. |
| `~/Documents/Redwing/Bass`, `Guitar`, `Piano` | Les bibliothèques d'échantillons. |

# Dépannage

| Problème | Ce qu'il faut essayer |
|---|---|
| Pas de son | Vérifiez le périphérique dans **Options → Audio and MIDI** ; vérifiez le mute, le solo et les interrupteurs POWER des plugins. |
| Claquements ou crépitements | Augmentez la taille du tampon. |
| Les plugins de Redwing ne sont pas dans la liste | Lancez l'analyse dans **Options → Plugins** ; ils sont dans `~/.vst3/Redwing`. |
| Pas de batteries dans Drums | Utilisez **MENU → Download kits…**, ou vérifiez le dossier des batteries dans **MENU → Settings…**. |
| Une batterie met longtemps à charger ou la mémoire manque | Choisissez des échantillons 16 bits, ou une batterie plus petite comme MuldjordKit. |
| Le MIDI joue les mauvais éléments | Choisissez la carte de batterie correspondante dans la page **MAP**. |
| La voix sonne mince ou aqueuse | Baissez **Amount** dans le Denoiser, ou essayez le mode **Classic**. |
| Pas de son de Synth, Bass, Guitar ou Piano | La piste doit être armée ou contenir un clip MIDI ; Bass, Guitar et Piano ont aussi besoin de leurs échantillons. |

# Mastering

Mastering est le dernier plugin du master : il façonne le timbre, la dynamique et la largeur du mixage terminé, et l'amène au volume souhaité sans dépasser le plafond. Mettez-le à la fin de la chaîne de plugins du master, après tout le reste.

Le signal traverse les étages dans cet ordre : **Input trim → EQ → Multiband compressor → Imager → Limiter gain → Saturator → True-peak limiter → Dither**. Chaque étage a son propre interrupteur. Le plugin est stéréo en entrée, stéréo en sortie.

## La fenêtre Mastering

Les onglets du haut ouvrent chacun un étage :

- **EQ** : six bandes. La bande 1 est un shelf grave et la bande 6 un shelf aigu ; chacune peut être changée en coupure (12 ou 24 dB par octave). Les bandes 2 à 5 sont des cloches. Chaque bande a **Frequency**, **Gain** (−12 à +12 dB), **Q** et un **Placement** : tout le signal stéréo, seulement le **Mid** ou seulement le **Side**. Faites glisser les points sur le spectre ; la molette au-dessus d'un point change son **Q**.
- **MULTIBAND** : quatre bandes avec trois croisements. Chaque bande a **Threshold**, **Ratio**, **Attack**, **Release** et **Gain**, avec **Solo** et **Bypass** pour écouter une bande.
- **IMAGER** : la largeur stéréo de trois bandes (graves, médiums, aigus), 0 à 200 %. 100 % laisse la largeur telle quelle ; 0 % rend cette bande mono.
- **SATURATOR** : saturation chaude avec **Drive** (0 à 18 dB) et **Mix**, avec un suréchantillonnage ×4.
- **ASSISTANT** : voir ci-dessous.

La section du **limiteur** : **Gain** (0 à 24 dB) pousse le niveau dans le limiteur, **Ceiling** (−6 à 0 dBTP, par défaut −1) est le niveau true peak que le son ne dépasse jamais, **Release** règle la rapidité de relâchement, et **Dither** (désactivé, 16 ou 24 bits) est ajouté en dernier. **TRIM** règle le niveau d'entrée.

Les indicateurs montrent le volume selon l'EBU R128 et l'ITU BS.1770 : LUFS momentané, à court terme et intégré, et le true peak. Le spectre derrière l'égaliseur montre l'entrée.

## Écouter et comparer

- **A** et **B** sont deux jeux de réglages ; **A > B** copie l'un vers l'autre. **UNDO** et **REDO** parcourent vos changements.
- **BYPASS** joue le son sans le traitement. **MATCH** baisse le son traité au volume de l'original, pour qu'une version plus forte ne vous trompe pas. **DELTA** ne joue que ce que le plugin change (sans le **Gain** du limiteur).
- **LOAD...** et **REF** : chargez un morceau terminé, puis alternez entre lui et votre mixage au même volume. Un curseur parcourt le morceau.

Ces interrupteurs ne changent que ce que vous entendez. Ils sont ignorés quand Redwing rend un fichier.

## L'assistant

**ASSISTANT** écoute une partie de votre mixage (jusqu'à 20 secondes, pendant qu'elle joue) et règle toute la chaîne pour vous : l'égaliseur sur une courbe cible, la compression de chaque bande, la largeur (une basse mono, des aigus plus larges), une saturation légère si elle soulage le limiteur, et le gain du limiteur qui atteint le volume choisi. Choisissez un **Style** (**Balanced**, **Warm** ou **Bright**) et un objectif de volume (**Streaming** −14 LUFS, **Loud** −11 LUFS ou **Club** −8 LUFS), lancez-le, puis appuyez sur lecture. **SOUND LIKE A TRACK...** fait la même chose avec un morceau de référence : il fait correspondre à la place le timbre, la dynamique, la largeur et le volume de ce morceau. **REVERT** annule le résultat.

Mastering ajoute un retard de quelques millisecondes (l'anticipation du limiteur et le saturateur), qu'il signale à Redwing, de sorte que les pistes restent alignées.

# Licences

- **JUCE 8** (AGPLv3 ou licence commerciale), qui comprend le **VST3 SDK** (MIT).
- **ONNX Runtime** (MIT), avec les modèles **Basic Pitch** (Apache 2.0) et **Demucs** (MIT).
- **NeuralAmpModelerCore** (MIT), Eigen (MPL2), nlohmann/json (MIT).
- **RNNoise** (BSD 3-clause), par la Xiph.Org Foundation et ses contributeurs.
- **pugixml** (MIT), **dr_flac** (domaine public / MIT-0).
- Les tables d'ondes d'usine de Synth sont faites à partir des ondes à cycle unique d'**AKWF** (CC0).
- Batteries par l'équipe **DrumGizmo** (Creative Commons Attribution 4.0) ; MuldjordKit demande « Drum samples provided by DrumGizmo.org » dans les crédits d'album. CrocellKit : configuration de la batterie par Andreas (Crocell), configuration des micros par Jacob Olsen de JBOSound, préparée par Lars Muldjord.
