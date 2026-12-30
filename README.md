# Meylan Office, on Unreal Engine 5

A trial of the game on Unreal Engine 5.9. The rules are the ones of the first game; Unreal draws
the office, moves the characters and plays the sounds.

    tools/run.sh            compiles, then starts the game
    tools/make_assets.sh    makes the textures, sounds, furniture, trees, car, weapons, materials and level again (after a change in Import)
    tools/test.sh           runs the unit tests; "tools/test.sh rules" only the ones without Unreal

Move with WASD, ZQSD or the arrows, Shift to run, Space to jump, click to shoot, R to reload,
1, 2, 3 or the wheel to change the weapon, Escape or P for the pause, Cmd+Q to quit. R plays again at the end, Backspace at any time.

The game begins with a menu. Its options are kept in `Saved/settings.txt`:

- Difficulty: a shot of the hackers hurts half as much (easy) or half more (hard) than in the tables below; they aim
  longer or less, and walk slower or faster. See `difficulty.cpp`.
- Music, voices, noises, speed of the mouse.
- Image: how many lines are drawn, then enlarged to the window. Lower is faster.
- Full screen.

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

## Folders

- `Content/Data`: the TrenchBroom map, its materials and its models. The office is built from them each
  time the level opens.
- `Import`: the pictures and the sounds, as files. `tools/make_assets.py`, with `tools/assets`, brings them into `Content`.
- `Source/MeylanOffice/Rules`: the rules, that come from the first game. They know nothing about Unreal.
- `Source/MeylanOffice/Stage`: what shows the rules with Unreal.
- `Content/Data/voices.txt`: what Lolo and the player say. `tools/make_voices.py` records it, and the screams; the game shows the words.
- `tools/make_sounds.py`: makes the sounds of the weapons and of the blows. `tools/make_music.cpp`: the music of the menu.
- `Import/menu`: the poster of the first screen.
- `Import/furniture`, `Import/trees`: the furniture and the trees; where they come from is in their `LICENSE.txt`.
- `Content/Vehicles`, `Content/Weapons`: the car and the pistol that come with Unreal Engine, under the licence of Epic.
- `Tests` and `Source/MeylanOffice/Tests`: the unit tests of the rules, and of the stage.
- `Import/people`: the bodies of Lolo and of the hackers, from the Microsoft Rocketbox library, under the MIT licence of their `LICENSE.txt`.
  Their pictures are smaller than the originals, and some were repainted: dark clothes, masks and gloves, a red jacket, "FIREWALL" labels.
- `Content/Characters`: these bodies, and the mannequins that come with Unreal, only to be used with Unreal: they are the arms of the player
  and their animations are made to fit the bodies (`tools/make_assets.sh people`).

## Checking without playing

`tools/run.sh -MeylanAdvance=24 -MeylanFreeze -MeylanTour="player;lolo;hacker;4 5.2 6.7 100 -8"`
takes a picture of each view in `Saved/Tour` and writes how long it takes to draw (see `ScreenTour.h`).
`-MeylanMenu=title`, `pause` or `options` shows that page of the menu.
