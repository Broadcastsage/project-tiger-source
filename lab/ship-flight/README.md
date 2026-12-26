<!-- SPDX-License-Identifier: GPL-2.0-or-later -->

# Ship flight

Fly your ship over a patrol. Take out your Ghost, **hold crouch**, and you are in the air. Look where you want to go and push the stick. **Hold crouch
again** and you are on the ground near where you were.

> **Early: nobody has flown with it yet.** What it does is tested against a made-up world; what is open is listed under "Not seen in the game yet".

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

If the program ends or hangs, the flight ends by itself after a few seconds: down to the ground, or back to where it began.

The ship itself is the game's own object for showing a player's ship (`hop_on_gear_ship`, in the global packages), dressed with yours the way the game does it.
Where the game does not make it you fly without seeing a ship.

`src/build.sh` makes `src/ship.hex` from `src/ship.c`.

## Not seen in the game yet

- Seen in a patrol (emulator, Windows): it goes in, knows the patrol, and the record shows the Ghost coming out and going away.
- The flight itself. First of all: whether the game makes the ship object in a patrol, and how it looks in front of you.
- Your own Guardian stays visible to others, and they do not see your ship.
- Areas load as you come near; how that keeps up with 40 metres a second is open. So is what the game does with you in its out-of-bounds areas.
- It starts with a hold of crouch because that bit of the action is known. A button of its own in the Ghost's menu, drawn by the game, is not possible this way: the line of text stands in for it.
