# Meylan Office

A first person shooter in C++, on Unreal Engine 5.9.

Hackers want the passwords of Lolo, the head of IT. They come in trucks, one for each of the four waves, enter the building,
and try to carry Lolo away. You jump from a helicopter to stop them: beat the four waves, and never let a truck leave with Lolo.

- [How to play](#how-to-play)
- [Start the game on a Mac](#start-the-game-on-a-mac)
- [A version to share, for Windows](#a-version-to-share-for-windows)
- [Fabriquer le jeu sur un PC Windows : le guide en français](#fabriquer-le-jeu-sur-un-pc-windows)
- [A version to share, for Mac](#a-version-to-share-for-mac)
- [Tests](#tests)
- [Folders](#folders)
- [Where the models come from](#where-the-models-come-from)

## How to play

| Key | What it does |
|---|---|
| WASD, ZQSD or the arrows | Move; steer the parachute |
| Mouse, click | Look, shoot |
| Shift, Space | Run, jump |
| R | Reload; play again at the end |
| 1, 2, 3 or the wheel | Change the weapon |
| 4 | The secret weapon, once it is found |
| Escape or P | Pause and options |
| Backspace | Start again at any time |
| Cmd+Q on a Mac, Alt+F4 on Windows | Quit, as QUIT in the menu does |

The game begins with a menu. Its options are kept for the next time:

- Difficulty: a shot of the hackers hurts half as much (easy) or half more (hard) than in the tables below; they aim
  longer or less, and walk slower or faster. See `difficulty.cpp`.
- Music, voices, noises, speed of the mouse.
- Image: how many lines are drawn, then enlarged to the window. **If the game is slow, lower this first.**
- Full screen.

### Weapons

| Weapon | Shots | Reload | Damage, out of 100 |
|---|---|---|---|
| Pistol | 7 | R, 1.3 s | 50, 100 in the head |
| Shotgun | 1 | alone after each shot, 0.95 s | 9 pellets of 18, 34 in the head; less and less after 4 m |
| Machine gun | 100, trigger held, once the barrels turn (0.45 s) | R, 2.8 s | 22, 60 in the head |
| Axe | no need | never | 100, 200 in the head, up to 2.2 m |

They are described in `Source/MeylanOffice/Rules/game/arsenal.cpp`.

The axe is a secret: it is hidden somewhere in the building, and key 4 only works once it is found. Lolo has another one near the desk,
takes it when the hackers come, and hits with it (35) instead of punching (8). Both are `axe` entities of the map, with `owner` `lolo` for the second.

The hackers bleed on the walls, the floors and the ceilings (`blood.cpp`), scream, and lose their head to the axe or the shotgun.
Lolo and the player never bleed.

### Hackers

Some hackers are armed: one in the first wave, two in the second, three in the third, four in the last
(the boss included). They only shoot at the player, never at Lolo, and stop to aim first: a click is heard, then there
is about a second to hide.

| Hacker | Weapon | Range | Damage, out of 100 |
|---|---|---|---|
| Hacker | Pistol, 2 shots | 20 m | 14 |
| Firewall | Shotgun | 11 m | 7 pellets of 8 |
| The Root | Machine gun, 14 shots | 22 m | 6 |

The health of the player comes back after 4 seconds without a wound. At zero, the game is lost.
See `hacker_gun.cpp` and `health.cpp` in the same folder.

## Start the game on a Mac

It needs Xcode, and Unreal Engine 5.9 installed with the Epic Games Launcher.

    tools/run.sh            compiles, then starts the game
    tools/make_assets.sh    makes the textures, sounds, furniture, trees, car, weapons, materials and level again (after a change in Import)

If Unreal is not in `/Users/Shared/Epic Games/UE_5.9`, give its folder in `UNREAL_ENGINE`.

## A version to share, for Windows

Who receives it installs nothing. But it has to be **made on a Windows computer**: from a Mac, Unreal cannot.

### Once: prepare the Windows computer

1. Install the [Epic Games Launcher](https://store.epicgames.com/download), then in it, Unreal Engine **5.9**. It is large: keep about 100 GB free.
2. Install [Visual Studio](https://visualstudio.microsoft.com/downloads/) 2022, version **17.14** or later, with these two workloads:
   "Desktop development with C++" and "Game development with C++". Unreal 5.9 refuses some versions of the compiler: if it says so,
   add "MSVC v143, x64/x86 (v14.44-17.14)" in "Individual components".
3. Install [Git](https://git-scm.com/download/win), then get the project, in a folder with a short name:

       git clone -b dev https://github.com/rmansuy/meylan-office-ue5.git C:\meylan

   If GitHub refuses, the project is private: it needs an account that may see it.

### Each time: make the version

1. Get the last changes: `git pull` in `C:\meylan`.
2. Double-click on `tools\package_windows.bat`. The first time is long, the next ones are shorter.
3. Send `Saved\Share\MeylanOffice-Windows.zip`.

If Unreal is not in `C:\Program Files\Epic Games\UE_5.9`, open a command window and give its folder first:

    set UNREAL_ENGINE=D:\Epic Games\UE_5.9
    C:\meylan\tools\package_windows.bat

### For those who receive it

1. Extract the whole zip: the game does not start from inside it.
2. Start `MeylanOffice.exe`.
3. Windows may show "Windows protected your PC", because the game is not signed. If the file does come from a colleague:
   "More info", then "Run anyway".

It needs Windows 10 or 11, 64 bits, and a graphics card with DirectX 12 and Shader Model 6. If it is slow, lower Image in the options.

This script was written on a Mac and has not run on Windows yet. The same steps were checked on a Mac.

## Fabriquer le jeu sur un PC Windows

Ce guide s'adresse à quelqu'un qui n'a jamais utilisé Unreal. Il n'y a rien à programmer : on installe deux logiciels, on double-clique
sur un fichier, et on obtient le jeu. L'essentiel du temps, c'est le PC qui travaille seul.

**Il faut** : Windows 10 ou 11 (64 bits), environ 100 Go libres sur le disque, une bonne connexion, le droit d'installer des logiciels,
et, pour jouer, une carte graphique compatible DirectX 12.

### 1. Installer Unreal Engine 5.9

1. Installer l'[Epic Games Launcher](https://store.epicgames.com/download) et s'y connecter (le compte est gratuit).
2. Ouvrir **Unreal Engine** à gauche, puis **Bibliothèque** en haut.
3. Cliquer sur **+** à côté de « Versions du moteur », choisir **5.9**, puis **Installer**. Garder le dossier proposé.

### 2. Installer Visual Studio 2022

Clic droit sur le menu Démarrer, puis **Terminal** (ou **PowerShell**). Coller cette ligne et appuyer sur Entrée :

```powershell
winget install Microsoft.VisualStudio.2022.Community --override "--wait --passive --includeRecommended --add Microsoft.VisualStudio.Workload.NativeDesktop --add Microsoft.VisualStudio.Workload.NativeGame --add Microsoft.VisualStudio.Component.VC.14.44.17.14.x86.x64 --add Microsoft.VisualStudio.Component.Windows11SDK.26100"
```

Si cette ligne ne marche pas, ou si Visual Studio 2022 est déjà installé : ouvrir **Visual Studio Installer**, cliquer sur **Modifier**, puis cocher
« Développement Desktop en C++ » et « Développement de jeux en C++ ».

Redémarrer le PC à la fin.

### 3. Télécharger le projet

1. Télécharger [le projet en zip](https://github.com/rmansuy/meylan-office-ue5/archive/refs/heads/dev.zip).
   Si GitHub répond « 404 », le projet est privé : il faut un compte GitHub invité par le propriétaire, et avoir accepté l'invitation reçue par mail.
2. Clic droit sur le zip, **Extraire tout**, et choisir le dossier `C:\meylan`. Un nom court est important : Windows refuse les chemins trop longs.

### 4. Fabriquer le jeu

1. Dans `C:\meylan`, ouvrir `meylan-office-ue5-dev`, puis `tools`.
2. Double-cliquer sur **package_windows.bat**. Si Windows affiche un avertissement : « Informations complémentaires », puis « Exécuter quand même ».
3. Laisser la fenêtre noire ouverte. La première fois est longue, et le PC peut ramer.
4. À la fin, la fenêtre écrit **Done** et l'endroit du zip.

Si elle écrit **The game was not made**, faire une capture de la première ligne qui contient `error` et l'envoyer au propriétaire du projet.

### 5. Jouer

1. Le jeu est dans `C:\meylan\meylan-office-ue5-dev\Saved\Share\Windows` : lancer `MeylanOffice.exe`.
2. Si le jeu rame, baisser **Image** dans les options.
3. Pour le partager, envoyer `MeylanOffice-Windows.zip`, dans le dossier `Share` : les autres n'ont rien à installer.

Les touches sont dans [How to play](#how-to-play). Le jeu est violent, avec beaucoup de sang.

## A version to share, for Mac

    tools/package.sh        makes Saved/Share/Mac/MeylanOffice.app

It is not signed by Apple: on another Mac, the first start has to be allowed in System Settings, Privacy & Security.

## Tests

    tools/test.sh           all the unit tests
    tools/test.sh rules     only the ones of the rules, without Unreal

To check the pictures without playing,
`tools/run.sh -MeylanAdvance=24 -MeylanFreeze -MeylanTour="player;lolo;hacker;4 5.2 6.7 100 -8"`
takes a picture of each view in `Saved/Tour` and writes how long it takes to draw (see `ScreenTour.h`).
`-MeylanMenu=title`, `pause` or `options` shows that page of the menu.

## Folders

- `Content/Data`: the TrenchBroom map, its materials and its models. The office is built from them each
  time the level opens.
- `Import`: the pictures and the sounds, as files. `tools/make_assets.py`, with `tools/assets`, brings them into `Content`.
- `Source/MeylanOffice/Rules`: the rules, that come from the first game. They know nothing about Unreal.
- `Source/MeylanOffice/Stage`: what shows the rules with Unreal.
- `Content/Data/voices.txt`: what Lolo and the player say. `tools/make_voices.py` records it, and the screams; the game shows the words.
- `tools/make_sounds.py`: makes the sounds of the weapons and of the blows. `tools/make_music.cpp`: the music of the menu.
- `Import/menu`: the poster of the first screen.
- `Tests` and `Source/MeylanOffice/Tests`: the unit tests of the rules, and of the stage.

## Where the models come from

- `Import/furniture`, `Import/trees`: mostly from Poly Haven, in the public domain (CC0). The list is in their `LICENSE.txt`.
- `Content/Data/models`: from the Furniture Kit of Kenney, in the public domain (CC0).
- `Content/Vehicles`, `Content/Weapons`: the car and the pistol that come with Unreal Engine, under the licence of Epic.
- `Import/people`: the bodies of Lolo and of the hackers, from the Microsoft Rocketbox library, under the MIT licence of their `LICENSE.txt`.
  Their pictures are smaller than the originals, and some were repainted: dark clothes, masks and gloves, a red jacket, "FIREWALL" labels.
- `Content/Characters`: these bodies, and the mannequins that come with Unreal, only to be used with Unreal: they are the arms of the player
  and their animations are made to fit the bodies (`tools/make_assets.sh people`).

A shared version carries these licences in its `Licences` folder.
