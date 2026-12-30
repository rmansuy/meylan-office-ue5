# Meylan Office, on Unreal Engine 5

A trial of the game on Unreal Engine 5.9. The rules are the ones of the first game; Unreal draws
the office, moves the characters and plays the sounds.

    tools/run.sh            compiles, then starts the game
    tools/make_assets.sh    makes the textures, sounds, furniture, trees, car, pistol, materials and level again (after a change in Import)
    tools/test.sh           runs the unit tests; "tools/test.sh rules" only the ones without Unreal

Move with WASD, ZQSD or the arrows, Shift to run, Space to jump, click to shoot, R to play again,
Cmd+Q to quit.

## Folders

- `Content/Data`: the TrenchBroom map, its materials and its models. The office is built from them each
  time the level opens.
- `Import`: the pictures and the sounds, as files. `tools/make_assets.py`, with `tools/assets`, brings them into `Content`.
- `Source/MeylanOffice/Rules`: the rules, that come from the first game. They know nothing about Unreal.
- `Source/MeylanOffice/Stage`: what shows the rules with Unreal.
- `Content/Data/voices.txt`: what Lolo and the player say. `tools/make_voices.py` records it, the game shows it.
- `Import/furniture`, `Import/trees`: the furniture and the trees; where they come from is in their `LICENSE.txt`.
- `Content/Vehicles`, `Content/Weapons`: the car and the pistol that come with Unreal Engine, under the licence of Epic.
- `Tests` and `Source/MeylanOffice/Tests`: the unit tests of the rules, and of the stage.
- `Content/Characters`: the mannequins that come with Unreal, only to be used with Unreal.

## Checking without playing

`tools/run.sh -MeylanAdvance=24 -MeylanFreeze -MeylanTour="player;lolo;hacker;4 5.2 6.7 100 -8"`
takes a picture of each view in `Saved/Tour` and writes how long it takes to draw (see `ScreenTour.h`).
