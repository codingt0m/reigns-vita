# Reigns (PS Vita) – Portage non officiel

**Français** · [English](README.en.md)

Portage non officiel et gratuit de *Reigns*, le jeu de cartes de Nerial édité par Devolver Digital, pour PS Vita. Le jeu ne tourne pas dans un émulateur : son moteur a été réécrit pour la console, et il lit les images, les sons et les textes de **votre** copie Android.

### [⬇ Télécharger Reigns-Vita-v1.1.1.vpk](https://github.com/codingt0m/reigns-vita/releases/download/v1.1.1/Reigns-Vita-v1.1.1.vpk)

Il vous faut ce fichier et **votre propre APK** de *Reigns* pour Android, version 2.0.88. L'APK n'est pas fourni. Rien à compiler, rien à préparer sur PC. [Voir l'installation](#installation).

**Version 1.1.1** : **le jeu a été joué et testé sur une vraie PS Vita**, au fil de plusieurs séances : rendu, son, tactile, boutons, sauvegarde, menus et trophées. Il y tourne à 60 images par seconde. L'installation à partir de votre APK y a été testée aussi. Si vous voyez un défaut, signalez-le.

| Une carte | Le choix |
|---|---|
| ![Une carte et sa question](docs/captures/carte.png) | ![La carte inclinée montre la réponse](docs/captures/choix.png) |
| **Le menu du royaume** | **Les paramètres** |
| ![Le menu du royaume](docs/captures/royaume.png) | ![Les volumes, les voix et la langue](docs/captures/parametres.png) |
| **La préparation, au premier lancement** | **La bulle** |
| ![La préparation des données](docs/captures/installation.png) | ![L'écran de la bulle](docs/captures/livearea.png) |

*Captures faites sur une vraie PS Vita. Images du jeu © Nerial, Devolver Digital.*

## Ce qui marche
- Le jeu du début à la fin : les cartes, les règnes, les duels, les effets, le donjon et les fins.
- La musique, les bruitages et les voix.
- Le tactile et les boutons, y compris dans les menus.
- Les 12 langues du jeu. Il démarre dans celle de la console.
- La sauvegarde automatique, à chaque carte. À la relance, vous retrouvez la même carte.
- 63 trophées, avec le greffon NoTrpDrm (voir plus bas).

En français, une centaine de textes du jeu mobile sont corrigés : contresens, incohérences et fautes.

Ce qui manque par rapport au jeu mobile : la vidéo d'avertissement au démarrage, le halo lumineux de la visite du diable, quelques filtres sonores et le classement en ligne.

## Installation
**Aucun fichier du jeu n'est fourni.** Il faut votre propre copie de *Reigns* pour Android, **version 2.0.88**, sous forme d'APK. Sans elle, le portage affiche un message et s'arrête là.

Il faut aussi :
- une PS Vita avec HENkaku, h-encore ou Ensō, et [VitaShell](https://github.com/TheOfficialFloW/VitaShell) ;
- l'option « Activer les homebrews non sûrs » (*Enable Unsafe Homebrew*) cochée dans les réglages HENkaku ;
- `libshacccg.suprx` dans `ur0:data/`, comme pour la plupart des portages. [ShaRKBR33D](https://github.com/Rinnegatamante/ShaRKBR33D) l'installe depuis la console.

1. Téléchargez `Reigns-Vita-v1.1.1.vpk` dans les [Releases](../../releases) et installez-le avec VitaShell.
2. Copiez votre APK dans `ux0:data/Reigns/` (créez le dossier s'il n'existe pas). Son nom n'a pas d'importance. Si votre copie est en plusieurs fichiers `.apk`, copiez-les tous.
3. Gardez 80 Mo libres sur la carte mémoire, puis lancez le jeu. Au premier démarrage, il prépare ses données et affiche l'avancement : comptez environ 45 secondes. Il ne le fait qu'une fois.
4. Quand le jeu a démarré, vous pouvez supprimer l'APK de la console.

### Récupérer l'APK de votre téléphone
Si *Reigns* est installé sur votre téléphone Android, vous pouvez en tirer l'APK depuis un PC avec [adb](https://developer.android.com/tools/adb), une fois le débogage USB activé :

```
adb shell pm path com.devolver.reigns
```

La commande affiche un ou plusieurs chemins. Récupérez chaque fichier avec `adb pull`, suivi du chemin sans le mot `package:`. La version du jeu se lit dans les paramètres Android, à la page de l'application : il faut la 2.0.88.

### En cas de problème
- **Un message s'affiche** : il dit ce qui manque (APK absent, mauvaise version, copie incomplète ou carte pleine). Corrigez, puis appuyez sur Croix pour réessayer.
- **Le jeu se ferme avant d'afficher quoi que ce soit** : vérifiez `libshacccg.suprx` et l'option des homebrews non sûrs.
- **L'APK est refusé** : ouvrez-le sur PC avec 7-Zip, allez dans `assets/bin/Data` et comparez ces trois fichiers. La taille de l'APK entier peut changer d'une copie à l'autre, même avec un contenu identique.

   | Fichier | Taille | CRC32 |
   |---|---|---|
   | `data.unity3d` | 18 404 701 octets | `4FB19BBF` |
   | `sharedassets0.resource` | 36 171 237 octets | `B196493C` |
   | `resources.resource` | 9 969 472 octets | `DBE18E11` |

### Mise à jour et sauvegarde
Pour passer à une nouvelle version, installez son VPK par-dessus l'ancien : la sauvegarde est gardée. Si une version demande de préparer les données de nouveau, remettez l'APK dans le dossier.

La sauvegarde est le fichier `ux0:data/Reigns/save.json`. Gardez-en une copie avant de supprimer ce dossier. Pour tout désinstaller, supprimez la bulle, puis le dossier `ux0:data/Reigns/`.

### Trophées
Ils demandent le greffon [NoTrpDrm](https://github.com/Rinnegatamante/NoTrpDrm). Sans lui, le jeu fonctionne, mais sans trophées.

1. Copiez `NoTrpDrm.suprx` dans `ur0:tai/`.
2. Ajoutez la ligne `ur0:tai/NoTrpDrm.suprx` sous `*main` dans `ur0:tai/config.txt`.
3. Redémarrez la console, puis lancez le jeu.

Les trophées ont été testés sur une vraie PS Vita et fonctionnent.

## Commandes
| | En jeu | Dans les menus |
|---|---|---|
| **Tactile** | Glisser la carte à gauche ou à droite ; toucher les jauges ouvre le menu | Toucher, faire glisser les listes |
| **← →** ou stick gauche | Incliner la carte ; un second appui valide | Se déplacer, régler |
| **↑ ↓** | | Se déplacer, faire défiler |
| **Croix** | Valider la réponse | Valider |
| **Rond** | Remettre la carte au centre | Fermer |
| **START** | Ouvrir le menu | Fermer le menu |
| **L / R** | | Changer d'onglet |

Les volumes, les voix, la langue et la remise à zéro de la partie sont dans les paramètres.

## Construction
Inutile pour jouer. Il faut CMake et le [VitaSDK](https://vitasdk.org) avec ses bibliothèques (dont vitaGL, vitaShaRK, SceShaccCgExt, SDL2, math-neon et taiHEN), et la variable `VITASDK` définie. Aucun fichier du jeu n'est nécessaire.

```
cmake -S . -B build
cmake --build build
```

Le paquet est `build/Reigns-Vita.vpk`.

## Signaler une erreur
Ouvrez une [issue](../../issues) avec ce que vous faisiez et, si possible, une photo de l'écran. Joignez `ux0:data/Reigns/journal.txt` : il indique où le démarrage s'est arrêté. Ne joignez jamais votre APK ni le dossier `jeu`.

## Crédits
- ***Reigns*** : Nerial, édité par Devolver Digital. Si vous n'avez pas le jeu, achetez-le.
- **Portage** : codingt0m, avec l'aide d'une IA (Claude).
- **Bibliothèques** : [VitaSDK](https://vitasdk.org), [vitaGL et vitaShaRK](https://github.com/Rinnegatamante) de Rinnegatamante, SDL2, et les bibliothèques [stb](https://github.com/nothings/stb) de Sean Barrett.
- **Trophées** : NoTrpDrm, de Rinnegatamante.
- **Sons** : tables d'en-têtes Vorbis de [vgmstream](https://github.com/vgmstream/vgmstream).
- **Police** des premiers écrans d'installation : [Share Tech Mono](https://fonts.google.com/specimen/Share+Tech+Mono), de Carrois Type Design, sous licence SIL Open Font License.

L'icône, le fond et les trophées livrés dans le VPK sont des dessins originaux. Au premier lancement, l'icône, le fond et l'écran de chargement sont remplacés par ceux que le programme compose avec les dessins de votre APK. La nouvelle icône peut demander un redémarrage de la console pour apparaître sur l'écran d'accueil.

## Pour les curieux
- `src/import/` : la lecture de l'APK et la préparation des données ;
- `src/core/` : les règles du jeu ;
- `src/engine/` : l'affichage, le texte et le son ;
- `src/game/` : les écrans, les menus et les trophées ;
- `donnees/` et `vita/` : les fichiers livrés dans le VPK ;
- `licences/` : le texte des licences des bibliothèques.

## Licence
Le code de ce dépôt est sous licence MIT (voir [LICENSE](LICENSE)). Elle ne couvre ni le jeu, ses images, ses sons et ses textes, ni les captures. Les bibliothèques et la police gardent leurs propres licences (voir [LICENCES.md](LICENCES.md)).

## Avertissement
Projet de fan, sans lien avec Nerial ni Devolver Digital. Ce portage est gratuit et ne doit pas être vendu. Merci de ne pas distribuer les fichiers du jeu : ni l'APK, ni les données préparées, ni un VPK qui les contiendrait.
