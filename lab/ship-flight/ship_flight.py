# SPDX-License-Identifier: GPL-2.0-or-later
# ADDRESS PROVENANCE: every eboot address in this file and in src/ship.c is for build 56578 (the 01.33 eboot).
"""Fly your ship in the running game (README.md): Ghost out, hold the button, fly; hold it again to land near there.

  python3 ship_flight.py            wait for the game, put the flight in, stay until it is closed (Ctrl+C takes it out)
  python3 ship_flight.py --check    say what it finds, change nothing

What happens in the game is src/ship.c, called once per simulation tick. This program puts it there, says where it may be used
(patrols, unless mod.json says "anywhere"), and shows the line of text. The way into the game is the bots' guest.py, which knows
Windows, Linux and macOS and both clients; the text over the game and the world tables are the explorer's.
"""
import json
import os
import struct
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path[1:1] = [os.path.join(ROOT, 'lab', 'crucible-bots', 'bodylab'), os.path.join(ROOT, 'lab', 'explorer', 'explorer')]
import client as explorer  # noqa: E402
import guest  # noqa: E402
import worlds  # noqa: E402

SITE, TARGET, THUNK = guest.SITE, 0x914A80, guest.SHIP_THUNK
ZONE, ZONE_START = 0x113B10, bytes.fromhex('554889e54157')      # "has come into a kill zone", and its first three instructions
DEATH, DEATH_START = 0x2400E0, bytes.fromhex('89f289f9488d05adc64002')      # "kill what stands at ...", the way the world does it
# where the game asks src/ship.c first: the place, what stands there, the jump in the free tail, which of the ways in the lines' own list
ASKS = ((ZONE, ZONE_START, THUNK + 0x10, 0), (DEATH, DEATH_START, THUNK + 0x20, 1))
JUMP = b'\xff\x25\0\0\0\0'                      # jmp [rip+0], the address behind it
MAGIC = b'D1SHIPFL'
NOBODY, FOOT, GHOST, FLY, OTHER = range(5)
BUTTONS = {'crouch': 0x01, 'jump': 0x10}        # bits of the action flags (update +0x24), as in the explorer's flight
KEYS = {'crouch': 0xA2, 'jump': 0x20}           # Left Ctrl and Space, by Windows' numbers
NONE = 0xFFFFFFFF
# The definition the game shows a player's ship with: the object definition of type 22 ("hop_on_gear_ship" in the game's own list of types, which
# starts at 1) in build 56578's packages (ps4_globals_0154, entry 6051). 0 = fly without seeing one.
SHIP_DEFINITION = 0x80AA97A3


class Problem(Exception):
    """Something the player should read."""


def settings():
    with open(os.path.join(HERE, 'mod.json'), encoding='utf-8') as f:
        s = json.load(f)
    if s.get('button') not in BUTTONS:
        raise Problem(f'mod.json: "button" is one of {", ".join(BUTTONS)}')
    for key, lo, hi in (('hold_seconds', 0.2, 5), ('speed', 1, 100), ('ahead', 0, 200), ('below', -50, 50)):
        if not isinstance(s.get(key), (int, float)) or not lo <= s[key] <= hi:
            raise Problem(f'mod.json: "{key}" is a number from {lo} to {hi}')
    return s


def patrol_worlds(folder=os.path.join(ROOT, 'ps4', 'fixtures', '56578', 'worlds')):
    """The scenario tags of the worlds that a patrol uses."""
    w = worlds.Worlds(folder)
    names = {r['world'] for r in w.activities[2] if r['type'] == 'ACTIVITY_TYPE_EXPLORE'}
    return {int(w.worlds[n]['scenario_tag'], 16) for n in names if n in w.worlds}


class Flight:
    """The lines of src/ship.c in the game, and their block."""

    def __init__(self, p, base):
        self.p, self.base, self.block, self.code, self.next = p, base, None, None, None

    def called(self):
        return SITE + 5 + self.p.u(self.base + SITE + 1, 'i')

    def install(self):
        p, base = self.p, self.base
        if p.read(base + SITE, 1) != b'\xe8':
            raise Problem('the game\'s code does not look the way build 56578 has it')
        there, called = p.read(base + THUNK, 14), self.called()
        if there[:6] == JUMP and self.block is None:                          # an earlier run of this program: take its lines over
            code = struct.unpack_from('<Q', there, 6)[0]
            old = p.some(code, len(CODE))
            if len(old) == len(CODE) and same(old):
                block = struct.unpack_from('<Q', old, SLOTS[0])[0]
                if p.some(block, 8) == MAGIC:
                    self.code, self.block = code, block
                    self.next = struct.unpack_from('<Q', old, SLOTS[2])[0]
        if self.block is None:
            if called == THUNK:                                               # another version, and in use
                called = self.left_behind(struct.unpack_from('<Q', there, 6)[0])
            if any(there) and there[:6] != JUMP:                              # (a jump that nothing calls is an earlier version's)
                raise Problem('something else sits where the flight goes in')
            block, at = p.alloc(0x1000), p.alloc(0x4000, code=True)
            p.write(block, MAGIC.ljust(0x100, b'\0'))
            code = bytearray(CODE)
            self.next = base + called
            for s, v in zip(SLOTS, (block, base, self.next, base + ZONE + len(ZONE_START))):
                struct.pack_into('<Q', code, s, v)
            p.write(at, bytes(code))
            p.patch(base + THUNK, JUMP + struct.pack('<Q', at))
            self.block, self.code = block, at
        if self.called() != THUNK:                                            # first time, or somebody else hung himself there meanwhile
            self.next = base + self.called()
            p.write(self.code + SLOTS[2], struct.pack('<Q', self.next))
            p.patch(base + SITE + 1, struct.pack('<i', THUNK - (SITE + 5)))
        self.zones(True)

    def zones(self, on):
        """Kill zones and the world's own sudden death ask first (src/ship.c, passes and lives), or no longer."""
        p, todo = self.p, []
        for site, start, thunk, way in ASKS:
            ours = (b'\xe9' + struct.pack('<i', thunk - (site + 5))).ljust(len(start), b'\x90')
            now, there = p.read(self.base + site, len(start)), p.read(self.base + thunk, 14)
            if now not in (ours, start) or any(there) and there[:6] != JUMP:
                raise Problem('the game\'s kill zones do not look the way build 56578 has them')
            todo.append((site, thunk, way, now, ours if on else start))
        for site, thunk, way, now, then in todo:
            if on:
                guard = struct.unpack_from('<Q', CODE, SLOTS[3] + 8 + 8 * way)[0]
                p.patch(self.base + thunk, JUMP + struct.pack('<Q', self.code + guard))
            if now != then:
                p.patch(self.base + site, then)

    def left_behind(self, code, wait=15.0):
        """Another version of these lines hangs in the game. Once its program is gone (its window was closed), where its call went on to."""
        words = struct.unpack('<2048Q', self.p.read(code, 0x4000))
        block, on = next(((a, c) for a, b, c in zip(words, words[1:], words[2:]) if b == self.base and self.p.some(a, 8) == MAGIC), (0, 0))
        end = time.monotonic() + wait
        while block and 0 < on - self.base < 0x18D8000:
            idle = self.p.u(block + 0x3C, 'I')                                # ticks since it was heard of; from 300 on its flight is over
            if idle >= 300:
                return on - self.base
            if idle < 30 and time.monotonic() > end - wait + 3 or time.monotonic() > end:
                break
            time.sleep(0.1)
        raise Problem('another version of the ship flight is in the game: close its window first (or restart the game)')

    def put(self, at, fmt, *v):
        self.p.write(self.block + at, struct.pack('<' + fmt, *v))

    def set(self, s, ticks):
        """The settings in the game's own steps; `ticks` = simulation ticks in a second."""
        self.put(0x14, 'I', BUTTONS[s['button']])
        self.put(0x18, 'I', max(2, round(s['hold_seconds'] * ticks)))
        self.put(0x20, '6f', s['speed'] / ticks, min(1.0, 3.0 / ticks), s['ahead'], s['below'], 2.0, 8.0)
        self.put(0x40, 'I', SHIP_DEFINITION)

    def allow(self, on):
        self.put(0x10, 'I', int(on))

    def beat(self):
        self.put(0x38, 'I', 1)

    def seen(self):
        b = self.p.read(self.block, 0xC4)
        ticks, state = struct.unpack_from('<2I', b, 8)
        ship, flights, refused = struct.unpack_from('<3I', b, 0x44)
        return {'ticks': ticks, 'state': state, 'ship': ship, 'flights': flights, 'refused': refused, 'flags': struct.unpack_from('<I', b, 0x90)[0],
                'held': struct.unpack_from('<I', b, 0x1C)[0], 'saw': struct.unpack_from('<2I', b, 0xA0), 'spared': struct.unpack_from('<I', b, 0xB4)[0],
                'calmed': struct.unpack_from('<I', b, 0xB8)[0], 'lived': struct.unpack_from('<2I', b, 0xBC)}

    def remove(self, wait=2.0):
        """Land, then take the lines off the call. They stay behind unused: a tick may just be in them."""
        if not self.block:
            return
        self.allow(False)
        end = time.monotonic() + wait
        while self.seen()['state'] == FLY and time.monotonic() < end:
            time.sleep(0.05)
        self.zones(False)
        if self.called() == THUNK and 0 < self.next - self.base < 0x18D8000:
            self.p.patch(self.base + SITE + 1, struct.pack('<i', self.next - self.base - (SITE + 5)))


def _code():
    with open(os.path.join(HERE, 'src', 'ship.hex'), encoding='ascii') as f:
        code = bytes.fromhex(''.join(f.read().split()))
    return code, [code.index(struct.pack('<Q', v)) for v in (0x1111111111111111, 0x2222222222222222, 0x3333333333333333, 0x4444444444444444)]


CODE, SLOTS = _code()


def same(there):
    out = bytearray(there)
    for s in SLOTS:
        out[s:s + 8] = CODE[s:s + 8]
    return bytes(out) == CODE


def line(state, s, landing):
    """The text over the game."""
    name = {'crouch': 'crouch (Left Ctrl)', 'jump': 'jump (Space)'}[s['button']] if os.name == 'nt' else s['button']
    if state == GHOST:
        return f'Hold {name}: summon ship'
    if state == FLY:
        return 'No ground to land on here' if landing else f'Hold {name}: land'
    return ''


def overlay(s):
    """The explorer's line of text over the game; None where it has none (macOS) or it cannot be made: the text goes to this window then."""
    if not s.get('overlay') or sys.platform == 'darwin':
        return None
    try:
        module = __import__('overlay' if os.name == 'nt' else 'overlay_x11')
        return module.Overlay()
    except Exception:
        return None


def notes(say, most=200_000):
    """ship-flight.log beside this file: what it saw, for when something does not work. Numbers only, new with every start."""
    try:
        f = open(os.path.join(HERE, 'ship-flight.log'), 'w', encoding='utf-8')
    except OSError as e:
        say(f'no log: {e}')
        return lambda text: None

    def note(text):
        if f.tell() < most:
            f.write(f'{time.strftime("%H:%M:%S")} {text}\n')
            f.flush()
    return note


def measure(flight, seconds=1.0):
    """Simulation ticks in a second, or None while the game does not run its players."""
    a, t = flight.seen()['ticks'], time.monotonic()
    time.sleep(seconds)
    n = (flight.seen()['ticks'] - a) / (time.monotonic() - t)
    return n if 10 < n < 400 else None


def run(client, s, say):
    p, base = guest.attach(client)
    game, patrols, flight, text = explorer.Client(p, base), patrol_worlds(), Flight(p, base), overlay(s)
    while p.alive() and game.state() not in (explorer.ORBIT, explorer.IN_WORLD):      # not while it is still starting
        time.sleep(1)
    flight.install()
    say('The flight is in. In a patrol: take out your Ghost and hold ' + s['button'] + '.')
    ticks, last, shown, refused, until, noted = None, None, '', 0, 0.0, None
    note = notes(say)
    try:
        while p.alive():
            if ticks is None:
                ticks = measure(flight)
                if ticks is None:
                    if flight.called() != THUNK:
                        flight.install()
                    continue
                flight.set(s, ticks)
            allowed = game.state() == explorer.IN_WORLD and (s.get('anywhere') is True or game.scenario() in patrols)
            flight.allow(allowed)
            flight.beat()
            key = bool(text and os.name == 'nt' and text.in_front(p.pid) and text.pressed(KEYS[s['button']]))
            flight.put(0x9C, 'I', int(key))
            now = flight.seen()
            what = (now['state'], allowed, key, now['held'] > 0, now['flights'], now['refused'], hex(now['ship']), now['spared'], now['calmed'] > 0, (now['lived'][0] > 0, hex(now['lived'][1])), [hex(v) for v in now['saw']])
            if what != noted:
                note(f'state {what[0]} allowed {what[1]} key {what[2]} held {what[3]} flights {what[4]} refused {what[5]} ship {what[6]} spared {what[7]} turn back held off {what[8]} sudden death {what[9]} saw {what[10]}')
                noted = what
            if last == NOBODY and now['state'] != NOBODY:             # back in a world: how fast the game runs now
                flight.set(s, measure(flight) or ticks)
            if now['refused'] != refused:
                refused, until = now['refused'], time.monotonic() + 3
            wanted = line(now['state'], s, time.monotonic() < until)
            if text:
                text.in_front(p.pid)
                if wanted != shown or wanted:
                    text.show(wanted, 1)
                text.pump()
            if wanted != shown and wanted:
                say(wanted)
            if now['state'] == FLY and last != FLY:
                say('Flying.')
            elif now['state'] != FLY and last == FLY:
                say('Landed.')
            if now['ship'] == NONE and last == FLY and 'ship' not in vars(flight):
                flight.ship = False
                say('The game has no ship to show here; you fly without seeing it.')
            last, shown = now['state'], wanted
            time.sleep(0.05)
    except KeyboardInterrupt:
        pass
    except (OSError, explorer.GameError):
        if p.alive():
            raise
    finally:
        if text:
            text.close()
        if p.alive():
            flight.remove()
            say('The flight is out again.')
    if not p.alive():
        say('The game was closed.')


def main(argv, say=lambda t: print(t, flush=True)):
    try:
        s = settings()
        client = guest.find()
        if '--check' in argv:
            say(f'patrol worlds: {len(patrol_worlds())}; lines: {len(CODE)} bytes; text over the game: {"yes" if overlay(s) else "in this window"}')
            if client:
                p, base = guest.attach(client)
                game = explorer.Client(p, base)
                say(f'game: {client.exe}, state {game.state_name(game.state())}, patrol {game.scenario() in patrol_worlds()}')
            else:
                say('the game is not running')
            return 0
        if not client:
            say('Waiting for the game (Ctrl+C ends this) ...')
        while True:
            while not (client := guest.find()):
                time.sleep(2)
            try:
                run(client, s, say)
                return 0
            except guest.GuestError as e:
                if 'not in memory yet' not in str(e):
                    raise
                time.sleep(3)
    except KeyboardInterrupt:
        return 0
    except (Problem, guest.GuestError, explorer.GameError, OSError) as e:
        say(f'Ship flight: {e}')
        return 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
