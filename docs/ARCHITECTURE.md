# Architecture

How the game is made, where to change what, and what could be better. To play it or to build it, see the
[README](../README.md).

## In one minute

The game is in two halves:

- **The rules** (`Source/MeylanOffice/Rules`) decide everything: who walks where, what a bullet hits, when
  a wave comes, which sound is heard. They are plain C++20 and know nothing about Unreal.
- **The stage** (`Source/MeylanOffice/Stage`) shows what the rules say, with Unreal: meshes, lights, sounds,
  the keyboard and the mouse. It decides nothing that changes the game.

```mermaid
flowchart LR
    map["meylan.map<br/>materials.txt<br/>voices.txt"] --> rules
    keys["Keyboard, mouse"] --> stage
    stage -- "Controls" --> rules
    rules -- "Game, read only" --> stage
    stage --> screen["Pictures, sounds"]
    subgraph rules ["Rules: plain C++"]
        core --> game --> looks
    end
    subgraph stage ["Stage: Unreal"]
        actor["AMissionActor"] --> views["Views, libraries, sound and music boxes"]
    end
```

Why: the rules are tested in a few seconds without opening Unreal, a whole game can be played by a test,
and the same seed always gives the same story.

## The rules

Three folders. The arrows of the drawing above go from what is used to what uses it.

| Folder | What is in it |
| --- | --- |
| `core` | Vectors, matrices, the camera, the paths of files |
| `game` | What happens, and what is heard |
| `looks` | The shape of what is made by the code, and where the parts of a model are |

The main classes of `game`:

| Class | What it does |
| --- | --- |
| `Game` | The world: up to eight players, what they do to the building and to the hackers, and all the rest. `play(controls of each player, seconds)` runs one frame; `update(Controls, seconds)` does it for the one who plays on this computer |
| `Player` | Somebody who plays: where they are, how they move and collide, their health, weapons and grenades |
| `Mission` | The story: the waves, the hackers, Lolo, the truck, who wins |
| `Level` | The map once it is read: walls, furniture, places, what can break |
| `NavGrid`, `Route` | Where somebody can walk, and the way to a place |
| `Cover`, `Escort`, `HackerGun` | How the hackers hide, protect the one who carries Lolo, and shoot |
| `HackerSpec`, `Arsenal`, `DifficultySpec` | The numbers that balance the game |
| `Wreckage`, `Fragile`, `Flood` | What breaks, and the water of the toilets |
| `Debris`, `Blood`, `Daylight` | What is only seen: they follow the game and never change it |
| `SoundDirector`, `MusicDirector` | Compare the game with the frame before, and say what to play |
| `Host`, `Guest` | Play the same game on several computers, see below |
| `Archive`, `Command`, `Events`, `Glide` | The packets between them: the bytes, what a player asks for, what lasts one frame, and smooth moves between two packets |
| `Menu`, `Settings` | The pages of the menu, and what the player chooses |

## The stage

`AMeylanGameMode` creates one `AMissionActor`, which owns the `Game`. Each frame, in `AMissionActor::Tick`:

1. `UMenuDesk` runs the menu, when it is open.
2. `APlayerPawn::ReadControls` turns the keys and the mouse into `Controls`.
3. `Game::update` plays the frame. `Debris` and `Blood` follow it.
4. Each view shows its part: `UCharacterView` the people, `UPartsView` the vehicles, `UDebrisView`, `UBloodView`,
   `UFloodView`, `UGrenadeView`, `USkyView`, `URideView`...
5. `USoundBox` and `UMusicBox` play what the two directors ask for.

`AOfficeActor` builds the building and the land from the map, in the editor too. The libraries
(`FFurnitureLibrary`, `FOutdoorLibrary`, `USurfaceLibrary`) find the mesh or the material for a name of the rules.
`AMissionHud` writes on the screen.

### Several computers

One computer decides, the one of the host. The others send what their player does, and show what it says.

```mermaid
flowchart LR
    guest["Guest: a copy of the Game"] -- "commands not done yet, each frame" --> host["Host: the Game"]
    host -- "the state and the events, 20 times a second" --> guest
```

- What the player of a guest does is seen at once: `Game::predict` does it on the copy. Each packet of the host says
  where this player really is and which commands are done; the other commands are done again from there.
- The other players, Lolo and the hackers go smoothly from one packet to the next (`Glide`).
- Shots, damage and things taken are only decided by the host: a guest sees what they hit a little later.
- Any packet may be lost: a packet of the host has the whole state, and the events of the packet before.
- Nothing that comes from the network is trusted: `Archive` refuses what makes no sense, and a guest cannot play faster
  than the clock of the host.
- **After a change of a `sync` function, add one to `Host::kVersion`**: two versions then tell it, instead of
  showing nonsense.

`Host` and `Guest` know nothing of Unreal: `Tests/network_tests.cpp` plays whole waves with a slow network that loses
packets. In `Source/MeylanOffice/Network`, `AMeylanPlayerController` carries the packets, `UNetworkLink` joins it
to the rules, and `UNetworkNews` opens, joins and leaves a game. On a guest there is no game mode: the controller creates
the `AMissionActor`.

### A host who does not play

`?watch` in the address of the level opens it. `Game::only_watch()` makes the first player leave and keeps their number free;
while everybody is gone, `Game::play()` does nothing, and the first guest starts the game again. `Spectator` chooses whom to look
at with `Game::watch()`, so all that shows "the player of this computer" (weapon, sounds) shows the one who is watched;
`AMissionActor::Seer()` is nobody when the picture is not taken from their eyes. `Game::tally()` counts kills and falls: only the
host has it, it is in no packet.

### Four modes

`Game` is made for a `Mode`, which the packets of the host tell to the guests. To protect Lolo, it has a `Mission`; in a
deathmatch it has a `Deathmatch` instead, with the time, the scores and who must come back. **Whoever reads `Game::mission()`
or `Game::match()` must expect that there is none.** In a deathmatch, `Trail` remembers where each player was for the last
0.4 second, so that a guest hits what they see, and `Pickups` counts in seconds instead of waves. The mode is in the address
of the level that the host opens (`?deathmatch`, `?hunt`, `?roro`).

When a player is Lolo, the game has both a `Hunt` and a `Mission`. `Hunt` has the time, the roles, who comes back and how Lolo
breaks free. `Mission`, made with `Kind::Hunt`, has no waves: it keeps the hackers that nobody plays, who search, shoot and
carry as usual, and its Lolo only follows the player (`Mission::follow`). **`Game::mission()` is therefore not enough to know
that Lolo must be protected: look at `Game::hunt()` first.**

`Mode::Rescue` is a `Hunt` with one more role, Roro. Ask `Hunt::with_lolo()` which side a player is on, not `is_lolo()`. Until
they jump, Roro is `Player::aloft()`: they look from far above, count as down, and nobody sees or hits them. To come back,
they are a new `Player` with an `Arrival`, as at the start of a mission.

### Two spaces

| | Rules | Unreal |
| --- | --- | --- |
| Unit | metre | centimetre |
| Up | +Y | +Z |
| North | −Z | +X |
| East | +X | +Y |

`FUnits` is the only place that goes from one to the other. In the map, 64 units are one metre.

## The data

`Content/Data/meylan.map` is made with TrenchBroom. What the rules read in it:

| Class of entity | What it is |
| --- | --- |
| `worldspawn`, `func_group` | Walls, floors, stairs |
| `furniture` | In the building; `model` names a detailed mesh |
| `scenery` | Only to be seen |
| `outside` | Around the building; `looks` says what to draw: a car, a tree, a building |
| `walk_area` | Where people can walk outside |
| `lolo`, `hiding_place`, `back_door`, `axe` | The places of the story |
| `pickup` | Something to take; `item` is `first_aid`, `ammo`, `vest` or `grenades`; `shotgun` and `machine_gun` are only there in a deathmatch |
| `truck_path` | The way of the truck, by `step` |
| `info_player_start`, `landscape`, `street_lamp`, `floor_text` | The start, the land, the lamps, the names of the rooms |

A mistake in the map stops the reading with a message that says what is wrong.

Models, pictures and sounds go through two folders: `Import` has the files as they came, or as the tools cut them;
`tools/make_assets.sh` brings them into `Content`, where Unreal reads them. Change the first, never only the second.

## Where to change what

| To change | Look at |
| --- | --- |
| Who comes in each wave | `kWaves` in `game/mission.cpp` |
| How strong a hacker is | `kSpecs` in `game/hacker_spec.cpp` |
| How strong a weapon is, and its ammunition | `game/arsenal.cpp` |
| What a first aid kit or a vest gives | `game/health.h` |
| How hard each difficulty is | `game/difficulty.cpp` |
| How the hackers think | `game/mission.cpp`, `cover.cpp`, `escort.cpp`, `hacker_gun.cpp` |
| What somebody says | `Content/Data/voices.txt`, then `tools/make_voices.py` |
| When a sound or a music is heard | `game/sound_director.cpp`, `game/music_director.cpp` |
| The rooms, the furniture, the cars | `Content/Data/meylan.map`, with TrenchBroom |
| What breaks, and how | `game/fragile.cpp`, `game/wreckage.cpp`, `game/debris.cpp` |
| How dark each wave is | `game/daylight.cpp` |
| The menu | `game/menu.cpp` for the words and the choices, `Stage/MenuView.cpp` for the drawing |

To add something to the game: write the rule and its test first, then the view that shows it.

## The tests

| Tests | Where | What they check |
| --- | --- | --- |
| Of the rules | `Tests` | The rules alone, whole games included, with the checks of memory of the compiler |
| Of the stage | `Source/MeylanOffice/Tests` | That Unreal shows what the rules say, without a window |
| Of the pictures | `-MeylanTour`, see the README | Pictures to look at, and the time to draw them |

`tools/test.sh` runs the first two. Nothing checks by itself that the game opens from its menu: start it once before
you share it.

## State of the code, January 2027

About 21,000 lines: 8,200 for the rules, 4,600 for the stage, 6,100 for the tests, 2,000 for the tools. All the tests
pass. A picture takes from 20 to 26 ms on a Mac with an M5 chip, in the office and at the front.

**What is good.** The two halves are really apart. Almost nothing is unused: no function of the game, and only four small
files of the sports car and of the mannequin seem to be (0.5 MB). There is no work left half done in the comments.

**What to refactor, the most useful first.**

| What | Why | Size |
| --- | --- | --- |
| `Mission` (624 lines) | It has the waves, what the hackers know, and how they think. The way they think should be a class of its own, before the multiplayer and before any new kind of hacker | Large |
| `Level::build` (95 lines) | One function reads every class of entity. One small function for each would be easier to read | Small |
| `Debris::break_fragile` (96 lines) | The pieces of each thing are numbers in the code. They could be a table | Small |
| `StageTests.cpp` (704 lines) | One file for 18 tests. One file for each, as for the rules | Small |
| `OfficeActor` (415 lines) | Builds the office, and also shows what breaks. Two classes | Medium |

**What to clean.**

- The repository weighs about 490 MB to download with its history, because each model is there twice, in `Import` and in
  `Content`. Git LFS would help, but would make the download harder for those who only want to play.
- The cars are only solid up to about 1.1 m: a bullet goes through their roof.
- The build for Windows and the build for Linux are not checked by a machine. A mistake is only seen by the person who
  builds there.
