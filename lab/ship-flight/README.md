<!-- SPDX-License-Identifier: GPL-2.0-or-later -->

# Ship flight

Fly your ship over a patrol. Take out your Ghost, **hold crouch**, and you are in the air. Look where you want to go and push the stick. **Hold crouch
again** and you are on the ground near where you were.

> **Early.** You can fly, but **you do not see a ship yet** ("Seen in the game").

## Start

1. Play as you always do (emulator or native client, any server choice).
2. Start **ship-flight.bat** here (Linux, macOS: `./ship-flight.sh`), before or after the game.
3. Go to a patrol. With your Ghost out, a line of text says which button to hold.

| | |
|---|---|
| hold crouch with the Ghost out | start |
| look, stick | where to, how fast |
| jump | up |
| hold crouch | slow down and land |

Close the window (or Ctrl+C) to end it: you land first. `--check` says what it finds and changes nothing. If you play with the Crucible bots too, start them first.

`mod.json` has the settings: `button` (`crouch` or `jump`), `hold_seconds`, `speed` in metres a second, where the ship is seen (`ahead`, `below`), `overlay`,
and `anywhere`. It works in patrols only, because in a mission, strike or raid flying past everything would break the activity; `anywhere: true` is
for looking around on your own server.

## Systems

| | emulator | native client | text over the game |
|---|---|---|---|
| Windows | yes | yes | yes |
| Linux | yes | yes | yes (X11 or XWayland); else in the terminal |
| macOS | written, never run | there is none | in the terminal |

The way into the game is the Crucible bots' `guest.py`, the text and the world tables are the explorer's. On Linux it says what to do when the system does not let one
program look into another.

## How it works

`src/ship.c` is called once per simulation tick, before the game updates its players. It knows that the Ghost is out from the Guardian's own record (the player's
`+0x2708`; there `+0x140C` is the tick it came out, -1 while it is away) and reads the buttons from the action the game is about to use and from its list of the
player's controls. While you fly it moves the Guardian, body and all, as the
explorer's flight does. The game's own ray query keeps it out of walls and the ground, and finds a place to land: straight below, else
2, 5 and 10 metres around, not steep, with room to stand. Without one you go on flying.

The game's kill zones (at once, or after "Turn back") both begin in one routine, `0x113B10`. While you fly it passes over your Guardian, and nobody else. "Turn back"
has a second cause: being outside every volume one may play in. A record on the Guardian (`0x100E2E0`) counts both (`0x230650`), and while you fly it is put back on
every tick. At the edge the game also pushes back, and where that push gets too strong it kills at once (`0x230814`, through `0x2400E0`, the way the world kills
somebody): that does not take him either while he flies. Weapons and enemies do not come that way. On foot all of it counts as ever, and the landing keeps out of them with the question the game asks before it brings anybody back to life.

If the program ends or hangs, the flight ends by itself after a few seconds: down to the ground, or back to where it began.

The ship itself is the game's own object for showing a player's ship (`hop_on_gear_ship`, in the global packages), dressed with yours the way the game does it.
Where the game does not make it you fly without seeing a ship.

`src/build.sh` makes `src/ship.hex` from `src/ship.c`.

## Seen in the game

In a patrol of the Cosmodrome (56578, emulator 0.1.38, Windows, keyboard): it goes in, shows its line with the Ghost out, takes off, flies, and lands
with the button.

- **There is no ship to see.** The ship object's definition and the ship's own look are not loaded in a patrol, so the game makes none. The code that
  makes, moves and removes one has only run in the tests.
- Crouch puts the Ghost away, and the action the game sends leaves crouch out while he is there: the press is read from the list of controls.
- Leaving the play area brought the game's own "Turn back" countdown and death, also with the kill zones out of the way. With the countdown itself put
  back (above) it no longer came. Landing out there starts it.
- Far out he still died at once, once. Since then the world's sudden death leaves him alone in flight (above); that has not been tried yet.

## Not seen in the game yet

- Flying with a controller, on Linux, and in the native client.
- Your own Guardian stays visible to others, and they would not see your ship.
- How the areas keep up with 40 metres a second.
- A button of its own in the Ghost's menu, drawn by the game, is not possible this way: the line of text stands in for it.
