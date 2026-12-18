<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# script-runner: a mission-script sidecar without BullShcript (lab, 56578)

`tools/script-host` runs the project's mission scripts on Blam Network's BullShcript compiler and VM. That repository
is no longer public, so the script host can no longer be built from source, and CI skips its tests. This folder is a
runner of our own that does BullShcript's part: **d1script**, a parser and interpreter for the same `.es` / `.esp` /
`.esu` scripts, with stand-ins for the 56578 natives the scripts call. It answers `d1-activity-host` over the same
protocol (`tools/script-host/PROTOCOL.md`, version 1), so the host does not know the difference.

It is offered as a lab tool and a starting point, not as a second script host: whether it replaces the BullShcript
layer, or its behaviour is ported into `tools/script-host`, is the maintainers' call (one implementation per format).

## Running it

Python 3 and Node 22. In the session profile:

```env
D1_AH_SCRIPTS=1
D1_AH_SCRIPTS_SIDECAR=node ${REPO}/lab/script-runner/sidecar.mjs
D1_BUNDLES_DIR=<your content exports>
```

`sidecar.mjs` starts `sidecar.py` with the host's stdin and stdout. Scripts come from this folder's `scripts/<world>`
first (a file there replaces the project's file of the same path) and then from `D1_SCRIPTS_DIR` (default:
`ps4/scripts/56578`). The content exports (`<world>.json` and the files beside it, below) are game data: make them
from your own game files and keep them outside the repository.

Offline, with a simulated game (nothing here says anything works in game):

```sh
python3 lab/script-runner/simgame.py lab/script-runner/scripts/cosmo_portal_1 cosmo_portal_1 <D1_BUNDLES_DIR>/cosmo_portal_1.json
python3 -m pytest tests/test_script_runner.py      # the Devil's Lair replay skips without D1_BUNDLES_DIR
```

## What the runner does beyond the scripts (`D1S_*`, set by `sidecar.mjs`; `0` turns one off)

| Setting | Does | Why |
|---|---|---|
| `D1S_DEFAULT_ORDERS` | a placed squad its script gives no orders gets the task its own content names (`<world>.squadmap.json` high/medium answers, else `<world>.orders.json`) | a squad with no AI objective and task stays in its spawn room, where it cannot be hurt, and the phase that waits on it never ends |
| `D1S_ROSTER_NAMED` | a squad whose every cell is a named member (`sq_tank__tank`, a boss) is placed with one body per cell | three Sepiks / two Walkers from a three-body stand-in |
| `D1S_SQUAD_STATE` | a squad the client reports only by record state stands up on state 2/3 and falls on a later 1 | as the script host reads them |
| `D1S_SEQUENCE_CONTENT` | a sequence (a voice line) lasts its own length (`<world>.sequences.json`) | lines that wait for the one before |
| `D1S_OBJECTIVE_PROGRESS` | objectives send `progress: {current, total}` | the counter (#1151) |
| `D1S_DELETE_NEW_INCARNATION` | an object is destroyed as a new incarnation with present 0 | as two live captures do |

Waits have no time caps and nothing carries a script on: a squad the client never reports holds its phase, and the
log says which one. Lab-only settings (on-demand placement, live reload) are off unless set in a `lab.json` beside
`sidecar.mjs`.

Dropships (`members_from_actors`, `activate`, `command_script` with `snap_to` / `move_to` / `follow_path`, `execute`,
`script_done`, `retire`, passenger seats' `load` / `unload` / `holds`) need #1152 with `D1_AH_SCRIPTS_MEMBER_STATES=1`
and `D1_AH_SENSE_SCHEMAS` with `2:0x808005D9` and `0x25:0x8080228D` (lab-base.env lists both), and `<world>.paths.json`.

## Content tools (`tools/`, code only; their output is game data)

| Tool | Writes, beside the export |
|---|---|
| `bundlexport.py` | `<world>.json`: the rows by bundle (an exporter without tiger) |
| `squadcells.py` | `<world>.squads.json`: each squad row's cell count |
| `squadorders.py` | `<world>.orders.json`: every AI objective's tasks |
| `squadmap.py` | `<world>.squadmap.json/.txt`: which squad takes which task, with the evidence (task names, firing areas, spawns) |
| `pathmap.py` | `<world>.paths.json`: every control path's points and marker times |
| `seqdurations.py` | `<world>.sequences.json`: each sequence row's length |
| `volumes.py`, `tagdump.py`, `tagwalk.py`, `interactions.py` | trigger volumes, raw tags, uses in recorded runs |

They read your own packages through `d1-oracle` (paths as arguments). `HOW-STRIKES-WORK.md` is what we learned about
how a strike works, with where each point comes from.

## Scripts

- `scripts/cosmo_portal_1`: **Devil's Lair**, a port of the project's `strike_starfish` (Sepiks Perfected) onto the
  2014 world by row names (`port.py`, `port-report.md`), then rewritten from the 2014 strike: the refinery fight
  behind the laser mesh with its counter, the Walker brought by its skiff (#1152), the ship's guards with their
  content's orders, Sepiks.
- `scripts/venus_raid_1`: the **Vault of Glass opening** (four files over the project's): each plate stood on once
  raises the Spire in stages, then the leaders, then the gate.

## Seen in the game

- Devil's Lair, build 56578, tester release 0.1.24 (emulator 59e7aa8) with #1151 and #1152, run
  20261218-113108-crucible-20261218-063101 (a tester playing, lab bots beside them): phases 0 to 5, the waves, the
  mesh counter, the skiff and the Walker. It stopped before Sepiks: one guard squad
  (`sq_bossbattle_fallen02`) was placed and never spawned by the client, and the sweeper squad has no orders in
  content and kept its room. Voice lines: one of four heard. The skiff stayed in the sky after its exit.
- Vault of Glass opening, build 56578 (17 Dec, a tester playing): the Spire rose, each of the three plates had to
  be stood on once (leaving one does not clear it), and the door opened after about five minutes (the tester's
  estimate; the project's formation time). The plates do not play their rise animation. Since that run a solo-only
  fallback (carry on after 30 s with an unchanged leader count) was taken out: the opening now waits for every
  leader to fall, and that version has not been played yet.

## Files

| File | |
|---|---|
| `sidecar.mjs`, `sidecar.py` | the entry points the host starts |
| `d1script/lang.py`, `interp.py` | the parser and the interpreter |
| `d1script/runtime.py`, `natives.py` | the session (protocol, rows, phases) and the 56578 natives |
| `d1script/port.py`, `port.py` | porting a world's scripts onto another world by row names |
| `fakehost.py`, `simgame.py`, `offline.py` | simulated games for offline replays |
