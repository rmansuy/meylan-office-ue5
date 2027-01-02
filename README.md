# Meylan Office

A first person shooter in C++, on Unreal Engine 5.9.

Hackers want the passwords of Lolo, the head of IT. They come in trucks, one for each of the four waves, enter the building,
and try to carry Lolo away. You jump from a helicopter to stop them: beat the four waves, and never let a truck leave with Lolo.

- [How to play](#how-to-play)
- [Start the game on a Mac](#start-the-game-on-a-mac)
- [Make the game on a Windows PC](#make-the-game-on-a-windows-pc)
- [Make the game on Linux](#make-the-game-on-linux)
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
| G | Throw a grenade |
| Escape or P | Pause and options |
| Backspace | Start again at any time |
| Cmd+Q on a Mac, Alt+F4 on Windows and Linux | Quit, as QUIT in the menu does |

The game begins with a menu. Its options are kept for the next time:

- Difficulty: a shot of the hackers hurts half as much (easy) or a third more (hard) than in the tables below; they aim
  longer or less, and walk slower or faster. See `difficulty.cpp`.
- Music, voices, noises, speed of the mouse.
- Image: how many lines are drawn, then enlarged to the window. **If the game is slow, lower this first.**
- Full screen.

### Play with friends

Up to eight players, on computers of the same network (the same Wi-Fi, for example), protect Lolo together, fight each
other in a deathmatch, or hunt the one who plays Lolo, whom Roro may come to help:

1. One player chooses MULTIPLAYER, the MODE, then HOST A GAME. Their address is written at the top of the screen, for example
   `192.168.1.12`.
2. The others choose MULTIPLAYER, type this address (or paste it with Cmd+V or Ctrl+V), then JOIN. They can come at
   any time. To protect Lolo, they arrive under a parachute.

- Everybody needs **the same version of the game**, with the same map.
- The first time, the system may ask whether the game can use the network: accept, on the computer of the host above
  all. If nobody can join, look at its firewall: the game uses the port 7777 (UDP).
- When you protect Lolo, a player who is down comes back with the next truck. When all are down, the hackers have won.
- The game never stops, even when a player opens the menu. When the host leaves, it is over for everybody.
- The address is only good on this network: playing through the Internet does not exist yet.

**Deathmatch.** Everyone against everyone for 10 minutes: whoever has the most kills wins.

- Everyone starts with the pistol only. The shotguns, the machine guns, the axe, the grenades, the ammunition, the vests and
  the first aid kits are in the building and the car park. Each one is there again 20 seconds to one minute after it is taken.
- A player who is down comes back 3 seconds later, far from the others, with the pistol. Nothing hurts them for 2 seconds, or
  until they attack.
- Weapons hurt players less than hackers (65%). Hold Tab to see the scores.
- The time waits while there is only one player, and everything starts again when the second one comes.
- At the end, the scores stay for 5 seconds; then any player can press R to play again.

**Lolo against the hackers.** One player is Lolo, alone; the others are the hackers, who have 8 minutes to carry Lolo to their
truck. The host is Lolo first, then another player at each round.

- Lolo has all the weapons, the axe included, and is three times harder to hurt than a player in a deathmatch.
- The hackers start next to the truck with the pistol, and find the other weapons in the building. They are at least five:
  the game plays the missing ones. They do not hurt each other, and come back 5 seconds after a fall.
- When a hacker sees Lolo, all of them know where Lolo is.
- Once Lolo is down, a hacker who stays close for a second lifts them, then walks slowly and cannot shoot.
- Lolo clicks as fast as possible to break free, with half of their health. Each time, it is a little harder.
- Lolo wins at the end of the 8 minutes. If Lolo is down at that moment, the round goes on until they are free or in the truck.
- After the round, any player can press R for the next one. The table shows how long each player held as Lolo.
- It also works alone, against five hackers played by the game.

**Lolo and Roro.** The same, but Lolo has a friend: Roro, in orange with a white helmet. It is best from three players: Lolo,
Roro and a hacker. With only two, they are both against the hackers played by the game.

- The host is Lolo first and the next player is Roro. Both change at each round.
- Lolo is alone for the first minute. Roro waits in the helicopter, looks at the building from above, then jumps with the pistol.
  The other weapons are in the building.
- Nothing hurts Roro under the parachute. On the ground, they are as easy to hurt as a hacker.
- Roro always knows where Lolo is. Standing next to Lolo helps them up, without a click; shooting the one who carries Lolo frees them.
- Once down, Roro jumps again 20 seconds later.
- The hackers are at least seven while Roro is there, and five otherwise.
- Lolo and Roro win or lose together, and do not hurt each other.

**Host without playing.** In the MULTIPLAYER page, THE HOST can be `ONLY WATCHES`. This computer then opens the game, in any mode,
and shows what the others do. The game waits for the first player.

- A table shows each player live: health, weapon, room, kills and falls, and how long they held as Lolo.
- Click for the next player, or 1 to 8 for one of them. V changes the view: through their eyes, from behind, or a free camera
  (the same keys as to walk, and Shift to fly faster).
- At the end, R starts another game.

### Weapons

| Weapon | Shots | Reload | Damage, out of 100 |
|---|---|---|---|
| Pistol | 7 | R, 1.3 s | 50, 100 in the head |
| Shotgun | 1 | alone after each shot, 0.95 s | 9 pellets of 18, 34 in the head; less and less after 4 m |
| Machine gun | 100, trigger held, once the barrels turn (0.45 s) | R, 2.8 s | 22, 60 in the head |
| Axe | no need | never | 100, 200 in the head, up to 2.2 m |

They are described in `Source/MeylanOffice/Rules/game/arsenal.cpp`.

There are three grenades for each wave (`grenades.cpp`). They bounce, go through the windows, and blow up after 2.2 s: 320 up to 2 m,
then less and less until 7 m, for whoever no wall protects. The player too, 80 at most: throw them far. They never hurt Lolo.

The axe is a secret: it is hidden somewhere in the building, and key 4 only works once it is found. Lolo has another one near the desk,
takes it when the hackers come, and hits with it (35) instead of punching (8). Both are `axe` entities of the map, with `owner` `lolo` for the second.

The hackers bleed on the walls, the floors and the ceilings (`blood.cpp`), scream, and lose their head to the axe or the shotgun.
Lolo and the player never bleed.

The toilets of both floors overflow. The water spreads during the game, around the walls and out through the doors (`flood.cpp`).
It is heard, and so are the feet of who walks in it: listen for the hackers. It slows nobody down.

### What breaks

Screens, lamps, chairs, desks, shelves, sofas, plants, toilets, mugs: bullets, the axe and grenades break them, and so do the
shots of the hackers. `fragile.cpp` says how strong each kind is, `wreckage.cpp` what is broken. What stood on a desk falls with
it, a room without its lamps gets dark, and the ceiling comes down above a blast. All is new again in the next game.

### Around the building

The cars of the car park come from `OutdoorLibrary.cpp`: eleven kinds, in many colors. Birds and paragliders fly around
until the evening (`sky_life.cpp`). When the night falls, the street lamps come on, and windows of the neighbours too. In the map, a
`street_lamp` has an `origin` and a `height`. `scenery` may have a `model` too: `clock`, `camera`, `extinguisher` or `stationery`.

### The night

The game begins in the afternoon, and each wave comes later: the sun goes down, and the last wave fights at dusk, under
the moon. Once the game is won, there is a moment to enjoy it, then the picture fades and the player and Lolo leave on a motorbike
(`ride.cpp`), and the night is black, with a full moon. See `daylight.cpp`; `SkyView.cpp` shows it.

### Hackers

They come in by the entrance, or by the emergency exit: a small red door under the building, that leads to the west stairs
(the `back_door` of the map). Then they search both floors, room after room, and tell each other when one of them sees Lolo.

Some of them are armed: two in the first wave, three in the second, four in the third, five in the last
(the boss included). They only shoot at the player, never at Lolo, and aim first: a click is heard, then there
is about a second to hide.

- After they shoot, or when they are hit, they run for cover: behind a corner, or crouched behind a desk (`cover.cpp`).
  Then they come out and shoot again. The boss never hides.
- If you hide while they aim, they may shoot there all the same.
- They hear your shots, and come to look for you.
- When one of them carries Lolo, the others stop hiding and protect them (`escort.cpp`): one stands between you and the kidnapper,
  the others walk around and shoot. A grenade would not hurt Lolo.

| Hacker | Weapon | Range | Damage, out of 100 |
|---|---|---|---|
| Hacker | Pistol, 2 shots | 20 m | 14 |
| Firewall | Shotgun | 11 m | 7 pellets of 8 |
| The Root | Machine gun, 14 shots | 22 m | 6 |

The health of the player comes back after 4 seconds without a wound, but only up to the half. At zero, the game is lost.

Some things help, in the offices and under the building (`pickups.cpp`, and the `pickup` entities of the map). Walk over them, or up to
the table where they are; each one is there again two waves later:

- a first aid kit gives all the health back;
- a vest takes the next 75 points of damage;
- a box of ammunition gives 12 shots to the shotgun and 100 to the machine gun. Only the pistol never runs out;
- two grenades, up to six in all.

See `hacker_gun.cpp` and `health.cpp` in the same folder.

## Start the game on a Mac

It needs Xcode, and Unreal Engine 5.9 installed with the Epic Games Launcher.

    tools/run.sh            compiles, then starts the game
    tools/make_assets.sh    makes the textures, sounds, furniture, trees, car, weapons, pickups, materials and level again (after a change in Import)

If Unreal is not in `/Users/Shared/Epic Games/UE_5.9`, give its folder in `UNREAL_ENGINE`.

## Make the game on a Windows PC

This guide is for someone who has never used Unreal. There is nothing to program: install two programs, double-click on a file,
and the game is made. It takes long, but most of the time the PC works alone. Only one PC has to do it: the others receive the result.
From a Mac, Unreal cannot make the Windows version.

**You need**: Windows 10 or 11 (64 bits), about 100 GB free on the disk, a good connection, the right to install programs, and, to play,
a graphics card with DirectX 12 and Shader Model 6.

### 1. Install Unreal Engine 5.9

1. Install the [Epic Games Launcher](https://store.epicgames.com/download) and sign in (the account is free).
2. Open **Unreal Engine** on the left, then **Library** at the top.
3. Click on **+** next to "Engine versions", choose **5.9**, then **Install**. Keep the folder it proposes.

### 2. Install Visual Studio 2022

Right-click on the Start menu, then **Terminal** (or **PowerShell**). Paste this line and press Enter:

```powershell
winget install Microsoft.VisualStudio.2022.Community --override "--wait --passive --includeRecommended --add Microsoft.VisualStudio.Workload.NativeDesktop --add Microsoft.VisualStudio.Workload.NativeGame --add Microsoft.VisualStudio.Component.VC.14.44.17.14.x86.x64 --add Microsoft.VisualStudio.Component.Windows11SDK.26100"
```

If this line does not work, or if Visual Studio 2022 is already there: open **Visual Studio Installer**, click on **Modify**, then tick
"Desktop development with C++" and "Game development with C++". Unreal needs version 17.14 or later.

Restart the PC at the end.

### 3. Download the project

1. Download [the project as a zip](https://github.com/rmansuy/meylan-office-ue5/archive/refs/heads/dev.zip).
   If GitHub answers "404", the project is private: ask its owner for an invitation.
2. Right-click on the zip, **Extract All**, and choose the folder `C:\meylan`. A short name matters: Windows refuses paths that are too long.

### 4. Make the game

1. In `C:\meylan`, open `meylan-office-ue5-dev`, then `tools`.
2. Double-click on **package_windows.bat**. If Windows shows a warning: "More info", then "Run anyway".
3. Leave the black window open. The first time is long, and the PC may be slow meanwhile.
4. At the end, the window says **Done** and where the zip is.

If it says **The game was not made**, take a picture of the first line with `error` in it and send it to the owner of the project.
This script was written on a Mac and has not run on Windows yet; the same steps were checked on a Mac.

If Unreal is in another folder than `C:\Program Files\Epic Games\UE_5.9`, open a **Command Prompt** (not PowerShell) and give it first:

```bat
set UNREAL_ENGINE=D:\Epic Games\UE_5.9
C:\meylan\meylan-office-ue5-dev\tools\package_windows.bat
```

### 5. Play

1. The game is in `C:\meylan\meylan-office-ue5-dev\Saved\Share\Windows`: start `MeylanOffice.exe`.
2. If it is slow, lower **Image** in the options.

The keys are in [How to play](#how-to-play). The game is violent, with a lot of blood.

### 6. Share it

Send `MeylanOffice-Windows.zip`, in the `Share` folder. Who receives it installs nothing:

1. Extract the whole zip: the game does not start from inside it.
2. Start `MeylanOffice.exe`.
3. Windows may show "Windows protected your PC", because the game is not signed. If the file does come from someone you know:
   "More info", then "Run anyway".

## Make the game on Linux

**You need**: a 64-bit Linux, best Ubuntu 22.04, with glibc 2.28 and a kernel 4.18 or later; about 100 GB free on the disk; 32 GB of memory are
advised. To play: a graphics card with 8 GB of its own memory (RTX 2000, RX 6000 or later) and a recent Vulkan driver: 570 or later
for NVIDIA, Mesa 25 for AMD.

1. Download **Unreal Engine 5.9** from [Unreal Engine for Linux](https://www.unrealengine.com/en-US/linux) (the account is free), and extract it (the name of the file may differ):

   ```bash
   mkdir -p ~/UnrealEngine && unzip ~/Downloads/Linux_Unreal_Engine_5.9*.zip -d ~/UnrealEngine
   ```

2. Install the compiler of Unreal, clang 20.1.8, if it is not already in the engine:

   ```bash
   bash ~/UnrealEngine/Engine/Build/BatchFiles/Linux/SetupToolchain.sh
   ```

3. Download the project:

   ```bash
   git clone https://github.com/rmansuy/meylan-office-ue5.git ~/meylan-office-ue5
   ```

4. Make the game. The first time is long:

   ```bash
   ~/meylan-office-ue5/tools/package_linux.sh
   ```

   If Unreal is in another folder, give it first: `UNREAL_ENGINE=/opt/UnrealEngine ~/meylan-office-ue5/tools/package_linux.sh`.

5. Play:

   ```bash
   ~/meylan-office-ue5/Saved/Share/Linux/MeylanOffice.sh
   ```

To share it, send `Saved/Share/MeylanOffice-Linux.tar.gz`. Who receives it installs nothing: `tar -xzf MeylanOffice-Linux.tar.gz`, then
`MeylanOffice/MeylanOffice.sh`.

This script was written on a Mac and has not run on Linux yet. What Linux needs comes from
[the guide of Unreal](https://dev.epicgames.com/documentation/en-us/unreal-engine/linux-development-requirements-for-unreal-engine).

## A version to share, for Mac

    tools/package.sh        makes Saved/Share/Mac/MeylanOffice.app

It is not signed by Apple: on another Mac, the first start has to be allowed in System Settings, Privacy & Security.

## Tests

    tools/test.sh           all the unit tests
    tools/test.sh rules     only the ones of the rules, without Unreal
    tools/test.sh window    the real game for 20 seconds: it must take the keys and the mouse again when it loses them

To check the pictures without playing,
`tools/run.sh -MeylanAdvance=24 -MeylanFreeze -MeylanTour="player;lolo;hacker;4 5.2 6.7 100 -8"`
takes a picture of each view in `Saved/Tour` and writes how long it takes to draw (see `ScreenTour.h`).
`-MeylanMenu=title`, `multiplayer`, `pause` or `options` shows that page of the menu.
`-MeylanDeathmatch -MeylanPlayers=3` shows a deathmatch with three players, who only stand there. `-MeylanHunt` does the same
with Lolo against the hackers, `-MeylanRoro` with Roro too, and `-MeylanMe=1` shows it from the second player. `-MeylanWatch=eyes`, `behind` or `free` shows it as the host who only watches.
`-MeylanNight=0.8` shows another time, from 0, the afternoon, to 1, the middle of the night.
`-MeylanRide=6` shows the end of a game that is won, 6 seconds after the motorbike is seen.

To try two players on one computer, start the game twice, the second time once the first one is open:

    tools/run.sh "/Game/Maps/Meylan?listen"
    tools/run.sh 127.0.0.1 -PktLag=60 -PktLoss=2     with a slow network, that loses packets

## Folders

How the code works, and where to change what: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

- `Content/Data`: the TrenchBroom map, its materials and its models. The office is built from them each
  time the level opens.
- `Import`: the pictures and the sounds, as files. `tools/make_assets.py`, with `tools/assets`, brings them into `Content`.
- `Source/MeylanOffice/Rules`: the rules, that come from the first game. They know nothing about Unreal.
- `Source/MeylanOffice/Stage`: what shows the rules with Unreal.
- `Content/Data/voices.txt`: what Lolo and the player say. `tools/make_voices.py` records it with a voice model; the game shows the words.
- `tools/cut_sounds.py`: makes the noises and the screams from real recordings. `tools/make_sounds.py`: the motor of the machine gun. `tools/cut_music.cpp`: cuts the music out of the songs.
- `Import/menu`: the poster of the first screen, made by `tools/make_poster.swift` from the picture of the face.
- `Tests` and `Source/MeylanOffice/Tests`: the unit tests of the rules, and of the stage.

## Where the models and the sounds come from

- `Import/sounds`: the noises and the screams are real recordings in the public domain (CC0); the voices come from a voice model.
  The list is in their `LICENSE.txt`.
- `Import/music`: parts of "The Recon Mission", "Fight Them Until We Can't" and "Dragged Through Hellfire", by
  [Zander Noriega](https://opengameart.org/users/zander-noriega), under the CC-BY 3.0 licence.
  The music of the end is "Serenade Guitar" by [Pro Sensory](https://opengameart.org/content/serenade-guitar), in the public domain (CC0).
- `Import/furniture`, `Import/trees`, and four pictures of `Import/surfaces`: mostly from Poly Haven, in the public domain (CC0). The list is in their `LICENSE.txt`.
  The screens are by [Sousinho](https://sketchfab.com/sousinho), the server racks by [Spellkaze](https://sketchfab.com/Spellkaze), the desks by [Blaž Mraz](https://sketchfab.com/Mraz3D)
  and the TVs by [HippoStance](https://sketchfab.com/hippostance), under the CC-BY 4.0 licence.
- `Import/cars`: based on ["Generic passenger car pack"](https://sketchfab.com/3d-models/generic-passenger-car-pack-20f9af9b8a404d5cb022ac6fe87f21f5)
  by [Comrade1280](https://sketchfab.com/comrade1280), under the [CC-BY 4.0](http://creativecommons.org/licenses/by/4.0/) licence, with other colors.
  The truck is by [Daniel Zhabotinsky](https://sketchfab.com/DanielZhabotinsky), under the same licence.
- `Content/Data/models`: from the Furniture Kit of Kenney, in the public domain (CC0).
- `Import/arsenal`: the weapons, by [javadbayat](https://sketchfab.com/javadbayat), [8sianDude](https://sketchfab.com/haoliu95), [Nik Vega](https://sketchfab.com/nik_vega),
  [Everton Bohnenberger](https://sketchfab.com/BOHNEN) and [FJH](https://sketchfab.com/FJH), under the [CC-BY 4.0](http://creativecommons.org/licenses/by/4.0/) licence. They were changed a little: see `LICENSE.txt`.
- `Import/pickups`: the first aid kit by [Brandon Baldwin](https://sketchfab.com/Fecalmancer) and the vest by [Santeri Riikonen](https://sketchfab.com/eKross), under CC Attribution 4.0; the ammunition box from Poly Haven (CC0).
- `Content/Vehicles`: a sports car that comes with Unreal Engine, under the licence of Epic.
- `Import/people`: the bodies of Lolo and of the hackers, from the Microsoft Rocketbox library, under the MIT licence of their `LICENSE.txt`.
  Their pictures are smaller than the originals, and some were repainted: dark clothes, masks and gloves, a red jacket, "FIREWALL" labels.
- `Content/Characters`: these bodies, and the mannequins that come with Unreal, only to be used with Unreal: they are the arms of the player
  and their animations are made to fit the bodies (`tools/make_assets.sh people`).

A shared version carries these licences in its `Licences` folder.
