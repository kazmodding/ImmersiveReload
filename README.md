<div align="center">

![IMMERSIVE RELOAD: Lucia kneels beside a truck and loads a magazine into her rifle at sunset](docs/title.jpg)

# Immersive Reload

**Set how fast each gun reloads in GTA VI story mode, and let a reload go wrong now and then.**

A ViceHook plugin with its own page in [Kerosene](https://kerosene.gg)'s menu · offline only

![Version](https://img.shields.io/badge/version-0.5.0-blue)
![Game](https://img.shields.io/badge/game-1.0.2.1-lightgrey)
![Runs on](https://img.shields.io/badge/runs_on-LarpCity_|_CNF_2.0-purple)
![Kerosene](https://img.shields.io/badge/Kerosene-0.15.0-orange)
![License](https://img.shields.io/badge/license-GPL--3.0-green)

</div>

---

## Features

- **A slider for each gun:** 56 guns, from 25% to 300% of the game's own reload speed. **All Guns** changes them together. Out of the
  box every gun reloads as it does in the game.
- **Fumbled reloads:** a chance, 10% by default, that the magazine catches on the edge just before it goes in. The hand comes back
  out, turns softly and tries again. It costs about 0.7 seconds. The reload still finishes and the gun is loaded.
- **Combat Stress:** another chance, 25% by default, while somebody is fighting you and for 5 seconds after.
- **Automatic Reload:** switch it off, and an empty gun waits until you press reload.
- **NPCs:** a reload speed of their own, and a chance that theirs take longer. Both are as in the game out of the box.
- **Changes while you play**, in memory only. No game file or save is touched.
- **No hotkeys**, so it can't clash with other mods' keys.

## Requirements

| | Version | Notes |
|---|---|---|
| GTA VI | Xbox Series build **1.0.2.1** | Story mode only. With any other build the mod changes nothing |
| LarpCity **or** CNF 2.0 | LarpCity: tested on 1.4.0 and 1.4.3. CNF: 2.0, [new in 0.5.0](#what-was-tested) | The same files work on both. Anything else is untested |
| [ViceHook](https://github.com/0x000NULL/vicehook) | LarpCity: tested on 0.33.0. CNF 2.0: **0.40.1 or newer** | It loads the mod. CNF has no mod loader of its own |
| [Kerosene](https://kerosene.gg) | tested on 0.15.0 | For the menu page. Without it, you change the settings in `ImmersiveReload.ini` |

It works beside [FireRate](https://github.com/kazmodding/FireRate).

## Install

1. Close the game.
2. Download the [latest release](https://github.com/kazmodding/ImmersiveReload/releases/latest) and copy what is in its `mods` folder,
   `ImmersiveReload.asi` and `ImmersiveReload.ini`, into your `mods` folder, the one with `ViceHook.dll` in it. Don't put them in a subfolder.
   On CNF 2.0 that is usually `%LOCALAPPDATA%\cnf\mods`. You can also [build it yourself](#build-from-source).
3. Start the game and load your save.
4. Open Kerosene's menu with **F4** and go to **Addons > Immersive Reload**. Draw a gun: **Gun** should show its name.
5. Choose **Fumble the Next Reload** and reload, to see a fumble.

**To update,** close the game and replace only `ImmersiveReload.asi`. Your settings are in `ImmersiveReload.ini`, so keep that file.

## Uninstall

1. Close the game.
2. Delete `ImmersiveReload.asi` and `ImmersiveReload.ini` from `mods`.

Every gun goes back to the game's own reload.

## The menu

**F4 > Addons > Immersive Reload**

| Row | What it does |
|---|---|
| Change Reload Speeds | The switch for the speeds. Off: the game's own. Fumbles have their own switch |
| All Guns | The speed of every reload, on top of each gun's own number |
| Automatic Reload | On: an empty gun reloads by itself, as in the game. Off: it waits until you press reload |
| Assault Rifles, SMGs, Pistols and so on | A page for each group, with a slider for each gun |
| Fumbled Reloads | The switch for fumbles |
| Chance | How many reloads in a hundred go wrong |
| Combat Stress, Chance in Combat | Another chance during a fight. It can be higher or lower |
| Chance Now | The chance your next reload has |
| Time Lost | About how long a fumble costs. It varies by a third, up and down |
| Fumble the Next Reload | To try it |
| NPC Reload Speed | How fast everybody else reloads, friends too |
| NPC Fumble Chance | How many of their reloads in a hundred take longer, by about the Time Lost |
| Gun, Speed, Last Reload | The gun in your hand, its speed, and how long the last reload took |
| Advanced: Fumble Motion | **Tries Again**: the hand comes out and tries again. **Stops Short**: it only waits |
| Advanced: Pull Back | How far the hand should come out, 1 to 10 cm |
| Advanced: Fumble Starts Early | Raise it if the magazine is already in when the fumble starts |
| Advanced: Log Reloads | Writes every reload to `ViceHook.log` |

Changes are written to `ImmersiveReload.ini` a second later. Kerosene's **Turn Everything Off** also switches the mod off, for that session
only.

## Good to know

- **Your sliders only change the gun in your hand.** NPCs have one speed for all their guns, and it doesn't change yours.
- **An NPC's fumble** makes the step with the magazine slower. Their hand doesn't come back out as yours does.
- **A slider moved during a reload** counts from the next one.
- **Guns that are loaded round by round** fumble in the first step only.
- **The hand often comes out further than Pull Back says:** 3 to 12 cm in most fumbles, and once 22 cm, with 4 cm set.
- **What counts as combat:** somebody nearby who is fighting you. A wanted level, or shooting when nobody fights back, doesn't.

## What was tested

**On CNF 2.0** (with ViceHook 0.40.1 and Kerosene 0.15.0) reloads and fumbles work: five reloads with the Duke 556 and the
Vom Feuer VF5, four of them fumbled, all finished with a full magazine. Every gun was at 100% there. Other speeds, Automatic Reload
and the NPC settings haven't been tried on it yet.

**On LarpCity,** Automatic Reload and the NPC settings are new in 0.5.0 and haven't been tried in the game yet. Everything else above
was used in the game, but not with every gun. The tests outside the game, in `test\`, last ran in full with 0.2.1. They are written for 0.5 too, but
haven't been run with it yet.

## If something is wrong

Open `ViceHook.log` in your `mods` folder and look for the lines with `[ImmersiveReload]`.

| You see | What it means |
|---|---|
| No `ViceHook.log` on CNF 2.0 | ViceHook isn't loaded. Set up ViceHook 0.40.1 or newer first |
| No `[ImmersiveReload]` lines | `ImmersiveReload.asi` isn't in `mods`. Copy it there and restart the game |
| `this game version isn't known` | This game build isn't supported |
| Speed says `not found for this gun` or `can't be changed` | Another mod may have changed the same thing |
| `automatic reload can't be switched off` | ViceHook refused that part. Guns reload by themselves as in the game |
| `the hand can't go backwards` | ViceHook refused part of the mod. A fumble only waits |

If that doesn't help, [open an issue](https://github.com/kazmodding/ImmersiveReload/issues). Look through the log first and take out
anything personal, such as your user name in a folder's path.

## How it works

The game has a time in seconds for every step of a gun's reload. For the AdB FRA with an empty magazine that is 1.55 seconds until
the new magazine is in, and 0.76 to finish. The gun's animation, the hands and the game's own clock are all stretched to those
times. When a step begins, the game looks its time up in a table. The mod answers for the gun in your hand with the time you set,
from a copy of its own. For a gun that an NPC holds it answers with the NPCs' speed. The table itself stays as it is, so other mods see
the game's own times.

The game also asks on every frame whether your character should reload, and an empty gun is one reason to say yes. With Automatic
Reload off, the mod leaves that reason out.

In a fumble the mod sets the pace of the first of those steps on every frame. During a reload it notes where the left hand is as
seen from the right one, which holds the gun. The hand and the gun then go back along the reload's own movement until the hand is
as far out as you asked, and come forward again. The left wrist turns by up to 6 degrees through ViceHook, only while the hand is
out, and it is let go at once when the reload is cancelled. The hands only look at a new pace when the pace of your character's
animations changes, so that changes by 0.05 to 0.1% during a fumble, and goes back after it.

## Measured in the game

With 0.2.0 and 0.2.1, empty magazine:

| Gun | Speed | Reload | Planned |
|---|---|---|---|
| AdB FRA | 100% | 2.27 to 2.43 s | 2.31 s |
| AdB FRA | 60% | 3.66 to 3.99 s | 3.86 s |
| AdB FRA | 30% | 7.05 and 7.07 s | 7.71 s |
| AdB FRA, fumbled | 100% | 2.92 and 3.54 s | 2.94 and 3.58 s |
| AdB FRA, fumbled | 55% | 4.49 and 4.88 s | 4.70 and 5.10 s |
| Schlamm DRX, fumbled | 100% | 2.48 and 2.51 s | 2.34 and 2.39 s |

`ViceHook.log` has the same numbers for every reload (lines with `[ImmersiveReload]`). At low speeds the game calls a reload finished a
little before its last step is over.

## Build from source

Windows, with Visual Studio Build Tools 2022 (*Desktop development with C++*). Run `build.cmd`. It writes `ImmersiveReload.asi` and
`ImmersiveReload.ini` to `build\`. Nothing else is needed.

- `src\ImmersiveReload.cpp`: settings, script and menu
- `src\times.inc`: finds the times of a gun's reload, answers with yours, and sees which step is running
- `src\fumble.inc`: the fumble
- `src\npc.inc`: the NPCs' reloads
- `src\manual.inc`: Automatic Reload
- `src\combat.inc`: sees whether somebody is fighting you
- `src\guns.inc`: the guns
- `test\`: plays whole reloads outside the game

## Credits

- [Kerosene](https://github.com/ACDevkit/Kerosene) by ACDevkit and its contributors, for the menu and for the way to a weapon's
  record.
- [ViceHook](https://github.com/0x000NULL/vicehook) for loading the mod, and LarpCity and CNF, which run the game.

## License

[GPL-3.0-or-later](LICENSE). Kerosene's addon header in `include\` keeps its own [MIT licence](include/LICENSE-kerosene_addon.txt).

A fan project for story mode, not affiliated with Rockstar Games or Take-Two Interactive. No game files are included.
