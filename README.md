# The Realm

A keep in the middle of a wide, dark land, and four heroes. Three enemy bases out there grow with every turn and send raids. You
give your heroes their ways without knowing what they will meet, and play the turn second by second. What was acted is done.
Between turns they learn, the town works, and the next raid is already on its way.

![A raid on its way to the keep: the Ranger holds the first of it, and the Arcanist lets loose its two beams](pictures/realm.png)

Four classes, each with stages and trees of skills, and items to make, to improve and to find. Camps, shrines, quests
and dungeons. Night, when everybody sees less. It takes its time, and gives you yours: nothing moves until you say so.

## Play it

It runs in [WeaverOS](https://github.com/Krealsion/WeaverOS), on Windows and on Linux. In WeaverOS's list of applications,
choose The Realm and say yes. Or get `realm.zip` from the [releases](https://github.com/Krealsion/realm/releases), and type this in
WeaverOS's terminal, with the place where you saved it:

```text
take "C:\Users\you\Downloads\realm.zip"
```

It is **boxed**: it has its window and what it keeps, and can read none of your files, reach no network and start no program.
`close realm` closes it, `launch realm` opens it where you left it, and `drop realm` takes it out.

**In your first four turns** the game says what to do next, and `F1` has all of it on a page. In short: click a hero,
right-click where it is to go, and press `Space`. Do not send all four: somebody has to be at the keep when a raid comes.

![The first turn: the Scout, its way into the dark, and what to do next](pictures/first-turn.png)

| Key | What it does |
|---|---|
| click, or a box drawn round them | choose heroes; Shift adds one, `E` is the next |
| right-click | where they go; with Shift, where they go after that. On a camp: clear it |
| hold `C` | the chosen ones act for as long as you hold, a second at a time, and whatever is out there with them |
| `Space` | play the turn to its end; again, hold it still |
| `Q`, `W` | aim an ability, and a click places it |
| `X`, `Z`, `V` | look round by themselves; stay; raise a watch post |
| `K`, `H`, `T`, `M` | skills, the hero and its items, the town, the map |
| `Ctrl` + a number, a number | make a group of the chosen ones; choose it |
| wheel, arrows, `Home`, `F` | zoom, look round, back to the keep; faster |

The realm is free when all three bases are broken, and lost when the keep falls. It is kept when you close it, in the middle of a
turn too, and goes on in a newer version. **Begin a new realm** is in the town (`T`).

## Build it

You need the source of WeaverOS, which its installer for builders brings along, and Python. In the folder of WeaverOS, with the
folder of this game:

```powershell
python weaveros.py needs applications
```
```powershell
python weaveros.py make C:\src\realm
```

The first shows what is missing for building applications, and gets it after one yes. The second builds the game for the box in a
minute or two, and says how it is loaded, and where `realm.zip` is. No Visual Studio is wanted. What the game stands on is
fetched: [stands-on.json](stands-on.json) names [zengine-parts](https://github.com/Krealsion/zengine-parts) at one commit, which names Zengine,
which names Loom.

## Change it

| File | What is in it |
|---|---|
| [content.cpp](content.cpp) | what there is, as text and tables: classes, trees, items, foes, camps, sites, the map |
| [sim.cpp](sim.cpp), with `attacks`, `minds`, `growth`, `town` and `sites` | the world, moved on by one fixed step of a thirtieth of a second. No drawing, no clock: the same world with the same orders comes to the same end |
| [plan.cpp](plan.cpp), [timeline.hpp](timeline.hpp) | the turn: each hero's way, and the seconds committed. With each commitment the turn is played again from its start |
| [realm.cpp](realm.cpp), with `draw`, `menus` and `camera` | what the player sees and does |

Load what `make` built once, with the line it says, and the window changes each time you `make` it again.

- **What is kept is found by names:** `realm`, under which it is loaded, the class `Realm`, and every name under a `ZEN_KEEP`.
  Leave them, or the realms that people are in are lost.
- **A box ends an update after 200 million steps.** So a turn that has to be played again is played in parts, over several updates.
- **Its tests** play it without a window. They want a compiler of their own: Visual Studio's C++ tools, or on Linux GCC 14, which
  WeaverOS's `weaveros.py needs build` gets and `weaveros.py needs --shell` names for CMake. `cmake -S . -B build -DWEAVEROS_DIR=C:\src\WeaverOS`,
  `cmake --build build --config Release --parallel`, and `ctest --test-dir build -C Release -L realm --output-on-failure`. Then
  `python tests/in_a_session.py C:\src\WeaverOS build` tries the boxed one too, where `-DLIVING_WASI_SDK` was given, in a session of its own.
- **Is it too hard now, or too easy?** `realm-balance` plays whole realms by a plain policy, a line for each day.

## What is in it, and from whom

The game and its drawings are its own: everything on the screen is drawn by the code. It has no sound yet. There is no picture or
font from anywhere else in this repository. The letters are Zengine's font, Basic, by Sorkin Type Co, under the SIL Open Font
License, whose text is in the .zip. The pictures on this page were taken of the game.

Copyright (c) 2026 Joshua DeMoss. Licensed under the [AGPL-3.0-only](LICENSE), as WeaverOS, Zengine and Loom are: you may play,
change and hand it on, and whoever gets it from you gets the source too.
