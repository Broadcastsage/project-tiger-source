# SPDX-License-Identifier: GPL-2.0-or-later
"""Flying your ship (lab/ship-flight), offline: its lines run in a made-up world with one Guardian, a floor, a wall and an edge, and go into a
stand-in for the game's memory. No game, no emulator."""
import ctypes
import json
import mmap
import os
import platform
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
MOD = ROOT / 'lab' / 'ship-flight'
BORROWED = ('client', 'worlds', 'overlay', 'overlay_x11')


def load():
    """The mod, without leaving the short names of the explorer's files behind for other tests."""
    before, path = {n: sys.modules.pop(n, None) for n in BORROWED}, list(sys.path)
    try:
        sys.path.insert(0, str(MOD))
        import ship_flight
        return ship_flight
    finally:
        sys.path[:] = path
        for n, m in before.items():
            sys.modules.pop(n, None)
            if m:
                sys.modules[n] = m


sf = load()
RUNS = sys.platform == 'linux' and platform.machine() == 'x86_64'       # the game's code calls the way Linux does
CROUCH, JUMP = 1, 0x10
UNIT, BODY, SHIP, OWN, COUNT = 0x20001, 0x20002, 0x5BFB8002, 0x1FFAC02E, 0x6003


@unittest.skipUnless(RUNS, 'runs the lines themselves: x86-64 Linux only')
class InAWorld(unittest.TestCase):
    """The floor is z = 0 up to x = 100 and an edge there; a wall at x = 60 between y = -5 and 5; a slope too steep to stand on for y > 40."""

    def setUp(self):
        self.mem = mmap.mmap(-1, 0x2B00000, prot=7)
        self.base = b = ctypes.addressof(ctypes.c_char.from_buffer(self.mem))
        self.heap, self.keep = 0x2A00000, []
        self.code, self.block = self.room(len(sf.CODE)), self.room(0x100)
        code = bytearray(sf.CODE)
        self.after, self.ignored = [], set()
        for s, v in zip(sf.SLOTS, (b + self.block, b, b + 0x1000, b + sf.ZONE + 6)):
            struct.pack_into('<Q', code, s, v)
        self.mem[self.code:self.code + len(code)] = bytes(code)
        self.function(0x1000, None, [ctypes.c_uint64], lambda up: self.after.append(up))
        self.function(0x20FAE0, ctypes.c_uint8, [ctypes.c_uint64, ctypes.c_uint64], self.ray)
        self.tick = ctypes.CFUNCTYPE(None, ctypes.c_uint64)(b + self.code)
        self.zone, self.entered = None, []                      # a kill zone: (x from, x to) at any height
        self.function(0x113FB0, ctypes.c_uint8, [ctypes.c_uint64, ctypes.c_uint64], self.in_zone)
        self.function(0x3283F0, ctypes.c_uint64, [ctypes.c_uint32], lambda who: self.base + who)
        self.function(0x71F60, ctypes.c_uint32, [ctypes.c_uint64], lambda at: self.get(at - self.base, 'I')[0])
        self.mem[sf.ZONE:sf.ZONE + 6] = sf.ZONE_START
        self.function(0x1100, ctypes.c_uint8, [ctypes.c_uint64, ctypes.c_uint32], lambda zone, who: self.entered.append((zone, who)) or 0)
        # what comes after the first three instructions: put the registers back and go to the function above
        self.mem[sf.ZONE + 6:sf.ZONE + 6 + 17] = bytes.fromhex('415f5d') + sf.JUMP + struct.pack('<Q', b + 0x1100)
        self.count = self.room(0x100)                           # his record of "Turn back"
        self.put(self.count + 0x2C, 'I', 0x5BFB8001); self.put(self.count + 0xA8, 'i', 300)
        self.counts = COUNT
        self.function(0x100E2E0, ctypes.c_uint32, [ctypes.c_uint32], lambda place: self.counts if place == 0x5BFB8001 else sf.NONE)
        self.mem[sf.DEATH:sf.DEATH + 11] = sf.DEATH_START          # it goes on with who in ecx, how in edx, and the address its third instruction makes
        self.mem[sf.DEATH + 11:sf.DEATH + 11 + 20] = bytes.fromhex('4889c789ce') + sf.JUMP + struct.pack('<Q', b + 0x1200) + b'\xcc'
        self.killed = []
        self.function(0x1200, None, [ctypes.c_uint64, ctypes.c_uint32, ctypes.c_uint32], lambda way, who, how: self.killed.append((way - self.base, who, how)))
        # one player with a unit, its transform and its body
        self.table, self.transforms, pool, self.player = self.room(0x20 * 8), self.room(0x100 * 8), self.room(0x20), self.room(0x2AF0)
        self.handles, self.entities, self.rigid, self.update = self.room(0x40), self.room(0x80), self.room(0x300), self.room(0x100)
        self.put(0x26897F0 + 8, 'Q', b + self.table); self.put(0x26897F0 + 0x10, 'I', 32); self.put(0x26897F0 + 0x28, 'i', -1)
        self.put(0x2692228, 'Q', b + self.transforms); self.put(0x2692230, 'I', 0x100)
        self.put(0x2647B88, 'Q', b + self.handles); self.put(0x273EA80, 'Q', b + pool); self.put(pool + 8, 'Q', b + self.player)
        self.unit, self.body = self.thing(UNIT, 0x5BFB8001), self.thing(BODY, 0x5BFB8001)
        self.put(self.transforms + 0x100 + 0xC, 'I', 0x5BFB8001)
        self.put(self.player + 0x644, 'I', UNIT); self.put(self.handles + 4, 'I', BODY)
        self.put(self.body + 0x180, 'Q', b + self.entities); self.put(self.body + 0x188, 'i', 1); self.put(self.body + 0x1F4, 'I', 0x1007)
        self.put(self.entities + 0x20, 'Q', b + self.rigid)
        self.own, pools, chain = self.room(0x1500), self.room(0x40 * 0x400), self.room(8)     # his own record: another one than his object
        self.put(self.player + 0x2708, 'I', OWN)
        self.put(0x1A238A0, 'Q', b + chain); self.put(chain, 'Q', b + pools)
        pool = pools + 0x40 * 0x3D6
        self.put(pool + 0x10, 'Q', b + self.own - 0x2E * 0x1500); self.put(pool + 0x30, 'I', 0x1500); self.put(pool + 0x34, 'i', 0)
        self.put(self.own + 0x24, 'I', OWN)
        pool = pools + 0x40 * (COUNT >> 13)
        self.put(pool + 0x10, 'Q', b + self.count - (COUNT & 0x1FFF) * 0x100); self.put(pool + 0x30, 'I', 0x100); self.put(pool + 0x34, 'i', 0)
        self.put(self.own + 0x140C, 'I', sf.NONE)
        self.stand(0, 0, 0)
        self.look(1, 0, 0)
        f = self.flight = sf.Flight(self, b)
        f.block, f.code = b + self.block, b + self.code
        self.patch = self.write
        f.zones(True)
        f.set(dict(sf.settings(), hold_seconds=0.2, speed=30), 30)
        f.allow(True)
        self.assertEqual(self.get(self.block + 0x40, 'I')[0], sf.SHIP_DEFINITION)
        self.put(self.block + 0x40, 'I', 0)                     # a ship only in the tests that have the game's makers of one (self.ship)

    def room(self, n):
        at = self.heap = (self.heap + 63) & ~63
        self.heap += n
        return at

    def put(self, at, fmt, *v):
        struct.pack_into('<' + fmt, self.mem, at, *v)

    def get(self, at, fmt):
        return struct.unpack_from('<' + fmt, self.mem, at)

    def write(self, at, data):                                  # what sf.Flight needs of the game's memory
        self.mem[at - self.base:at - self.base + len(data)] = data

    def read(self, at, n):
        return self.mem[at - self.base:at - self.base + n]

    def function(self, at, result, takes, fn):
        c = ctypes.CFUNCTYPE(result, *takes)(fn)
        self.keep.append(c)
        self.mem[at:at + 14] = sf.JUMP + struct.pack('<Q', ctypes.cast(c, ctypes.c_void_p).value)

    def thing(self, handle, transform):
        o, e = self.room(0x1500), self.table + (handle & 0x1FFF) * 32
        self.put(e + 8, 'Q', (self.base + e - self.base - o) % 2 ** 64)
        self.put(o + 0x24, 'I', handle); self.put(o + 0x2C, 'I', transform)
        return o

    def stand(self, *at):
        for o in (self.transforms + 0x100 + 0xC0, self.transforms + 0x100 + 0xE0, self.rigid + 0x1C0):
            self.put(o, '3f', *at)

    def look(self, *v):
        self.put(self.unit + 0x150, '3f', *v)

    def ghost(self, out):
        self.put(self.own + 0x140C, 'I', 1234 if out else sf.NONE)

    def at(self):
        return self.get(self.transforms + 0x100 + 0xE0, '3f')

    def ray(self, q, r):
        ax, ay, az, _, bx, by, bz = struct.unpack('<7f', ctypes.string_at(q, 28))
        self.ignored.add(struct.unpack('<I', ctypes.string_at(q + 0x28, 4))[0])
        found = []
        if az > 0 >= bz:
            t = az / (az - bz); x, y = ax + (bx - ax) * t, ay + (by - ay) * t
            if x < 100 and self.floor:
                found.append((t, (x, y, 0), (0, 0.8, 0.6) if y > 40 else (0, 0, 1)))
        if (ax - 60) * (bx - 60) < 0:
            t = (60 - ax) / (bx - ax); y = ay + (by - ay) * t
            if abs(y) < 5:
                found.append((t, (60, y, az + (bz - az) * t), (-1 if ax < 60 else 1, 0, 0)))
        if not found:
            return 0
        _, p, n = min(found)
        ctypes.memmove(r, struct.pack('<8f', *p, 1, *n, 0), 32)
        return 1

    def in_zone(self, above, at):
        x = struct.unpack('<f', ctypes.string_at(at, 4))[0]
        return int(self.zone is not None and self.zone[0] <= x <= self.zone[1])

    def enters(self, place):
        """Something at `place` comes into a kill zone, the way the game says it."""
        who = self.room(8)
        self.put(who, 'I', place)
        self.entered.clear()
        ctypes.CFUNCTYPE(ctypes.c_uint8, ctypes.c_uint64, ctypes.c_uint32)(self.base + sf.ZONE)(77, who)
        return self.entered == [(77, who)]

    floor = True

    def run_(self, n=1, flags=0, forward=0.0, left=0.0, beat=True):
        for _ in range(n):
            if beat:
                self.flight.beat()
            self.put(self.update + 0x24, 'I', flags); self.put(self.update + 0x40, '2f', forward, left)
            self.tick(self.base + self.update)
        return self.flight.seen()

    def start(self):
        self.ghost(True)
        self.run_()
        seen = self.run_(6, CROUCH)
        self.assertEqual(seen['state'], sf.FLY)
        self.ghost(False)

    def test_only_with_the_ghost_out_and_held_long_enough(self):
        self.assertEqual(self.run_(60, CROUCH)['state'], sf.FOOT)
        self.ghost(True)
        self.assertEqual(self.run_(60, CROUCH)['state'], sf.GHOST, 'held since before the Ghost came out: let go first')
        self.run_()
        self.assertEqual(self.run_(5, CROUCH)['state'], sf.GHOST)
        self.run_()
        self.assertEqual(self.run_(5, CROUCH)['state'], sf.GHOST, 'two short presses are no long one')
        self.assertEqual(self.at(), (0, 0, 0))
        self.assertEqual(self.run_(1, CROUCH)['state'], sf.FLY)
        self.assertEqual(self.run_(200, CROUCH)['flights'], 1, 'the same press does not land again')
        self.assertEqual(self.flight.seen()['state'], sf.FLY)

    def test_a_button_the_action_leaves_out_counts_too(self):
        self.ghost(True)
        self.run_()
        for control in (12, 11):                                                 # reload, then crouch
            self.put(0x273EFE0 + 0x14 * control, 'HB', 40, 2)
            state = self.run_(6)['state']
            self.assertEqual(state, sf.FLY if control == 11 else sf.GHOST)

    def test_the_press_that_puts_the_ghost_away_counts(self):
        self.ghost(True)
        self.run_()
        self.run_(2, CROUCH)
        self.ghost(False)
        self.assertEqual(self.run_(3, CROUCH)['state'], sf.FOOT)
        self.assertEqual(self.run_(1, CROUCH)['state'], sf.FLY)
        self.assertEqual(self.flight.seen()['saw'][0], CROUCH)

    def test_a_press_long_after_the_ghost_is_no_start(self):
        self.ghost(True)
        self.run_()
        self.ghost(False)
        self.run_(12)
        self.assertEqual(self.run_(60, CROUCH)['state'], sf.FOOT)

    def test_the_key_the_program_sees_counts(self):
        self.ghost(True)
        self.run_()
        self.flight.put(0x9C, 'I', 1)
        self.assertEqual(self.run_(6)['state'], sf.FLY)

    def test_without_a_record_of_his_own_nothing_happens(self):
        self.ghost(True)
        self.put(self.player + 0x2708, 'I', sf.NONE)
        self.run_(12)
        self.assertEqual(self.run_(60, CROUCH)['state'], sf.FOOT)

    def test_not_where_it_is_not_allowed(self):
        self.flight.allow(False)
        self.ghost(True)
        self.run_()
        self.assertEqual(self.run_(60, CROUCH)['state'], sf.FOOT)
        self.assertEqual(self.at(), (0, 0, 0))

    def test_it_climbs_follows_the_look_and_lands_with_the_same_button(self):
        self.start()
        self.run_(60)
        self.assertAlmostEqual(self.at()[2], 8, delta=0.4)
        self.look(0, -1, 0)
        self.run_(90, forward=1.0)
        x, y, z = self.at()
        self.assertTrue(abs(x) < 0.01 and -90 < y < -60, self.at())
        self.assertEqual(self.get(self.rigid + 0x230, '3f'), (0, 0, 0), 'he does not fall meanwhile')
        self.assertEqual(self.get(self.rigid + 0x1C0, '3f'), self.at())
        self.run_(1, JUMP)
        self.assertEqual(self.run_(6, CROUCH)['state'], sf.FOOT)
        self.assertAlmostEqual(self.at()[2], 0.15, places=3)
        self.assertAlmostEqual(self.at()[1], y, delta=6, msg='it slows down over the place')
        self.run_(20)
        self.assertAlmostEqual(self.at()[2], 0.15, places=3)

    def test_kill_zones_let_him_pass_in_flight_only(self):
        self.run_()
        self.assertTrue(self.enters(0x5BFB8001), 'on foot they count')
        self.start()
        self.assertFalse(self.enters(0x5BFB8001))
        self.assertTrue(self.enters(0x5BFB8007), 'an enemy dies as ever')
        self.assertEqual(self.flight.seen()['spared'], 1)
        self.run_(1)
        self.run_(6, CROUCH)
        self.assertTrue(self.enters(0x5BFB8001), 'landed')
        self.flight.zones(False)
        self.assertEqual(self.mem[sf.ZONE:sf.ZONE + 6], sf.ZONE_START)

    def test_turn_back_does_not_count_in_flight(self):
        def outside(counted):
            self.put(self.count + 0x54, 'i', counted); self.put(self.count + 0xAC, 'h', 40); self.mem[self.count + 0xAF] = 1
        now = lambda: (self.get(self.count + 0x54, 'i')[0], self.get(self.count + 0xAC, 'h')[0], self.mem[self.count + 0xAF])
        outside(120)
        self.run_()
        self.assertEqual(now(), (120, 40, 1), 'on foot the game counts')
        self.start()
        self.assertEqual(now(), (1, 0, 0), 'the last tick is left for the game, which takes the warning away with it')
        self.assertGreater(self.flight.seen()['calmed'], 0)
        self.put(self.count + 0x54, 'i', 0)
        before = self.run_()['calmed']
        self.assertEqual((now(), self.run_()['calmed']), ((0, 0, 0), before))
        self.put(self.count + 0x2C, 'I', 0x5BFB8007)
        outside(120)
        self.run_()
        self.assertEqual(now(), (120, 40, 1), 'the record of somebody else is left alone')
        self.counts = sf.NONE
        self.assertEqual(self.run_()['state'], sf.FLY, 'no record, no harm')

    def test_the_worlds_sudden_death_spares_him_in_flight_only(self):
        def kill(who, how=1):
            self.killed.clear()
            ctypes.CFUNCTYPE(None, ctypes.c_uint32, ctypes.c_uint32)(self.base + sf.DEATH)(who, how)
            return self.killed == [(0x264C798, who, how)]
        self.run_()
        self.assertTrue(kill(0x5BFB8001), 'on foot')
        self.start()
        self.assertFalse(kill(0x5BFB8001))
        self.assertEqual((self.killed, self.flight.seen()['lived'][0]), ([], 1))
        self.assertTrue(kill(0x5BFB8007), 'somebody else')
        self.assertTrue(kill(0x5BFB8001, 0), 'taken out of the world, not killed')
        self.flight.zones(False)
        self.assertEqual(self.mem[sf.DEATH:sf.DEATH + 11], sf.DEATH_START)
        self.assertTrue(kill(0x5BFB8001))

    def test_it_does_not_land_where_he_would_die(self):
        self.start()
        self.run_(20)
        self.zone = (-4, 200)
        self.assertEqual(self.run_(6, CROUCH)['state'], sf.FOOT)
        self.assertLess(self.at()[0], -4, 'beside it')
        self.start()
        self.zone = (-900, 900)
        self.run_(20)
        seen = self.run_(6, CROUCH)
        self.assertEqual((seen['state'], seen['refused']), (sf.FLY, 1))

    def test_walls_stop_it(self):
        self.start()
        self.run_(300, forward=1.0)
        self.assertLessEqual(self.at()[0], 58.01)
        self.assertGreater(self.at()[0], 50)
        self.look(0.7071, 0.7071, 0)
        self.run_(200, forward=1.0)
        self.assertGreater(self.at()[0], 60, 'along the wall and past it')
        self.assertEqual(self.ignored, {0x02FFF007}, 'his own body is no wall')

    def test_no_ground_no_landing(self):
        self.start()
        self.look(0, 1, 0)
        self.run_(150, forward=1.0)
        self.assertGreater(self.at()[1], 60)
        seen = self.run_(6, CROUCH)
        self.assertEqual((seen['state'], seen['refused']), (sf.FLY, 1), 'a slope is no place to stand')

    def test_beside_the_edge_it_lands_on_it(self):
        self.start()
        self.run_(40)
        for o in (self.block + 0x50,):
            self.put(o, '3f', 103, 0, 20)
        self.run_()
        self.assertEqual(self.run_(6, CROUCH)['state'], sf.FOOT)
        self.assertLess(self.at()[0], 100)
        self.assertAlmostEqual(self.at()[2], 0.15, places=3)

    def test_without_the_program_he_comes_down_or_goes_back(self):
        self.start()
        self.run_(60, forward=1.0)
        self.assertEqual(self.run_(299, beat=False)['state'], sf.FLY)
        self.assertEqual(self.run_(2, beat=False)['state'], sf.FOOT)
        self.assertAlmostEqual(self.at()[2], 0.15, places=3)
        self.start()
        self.floor = False
        self.run_(60, forward=1.0)
        self.flight.allow(False)
        home = self.get(self.block + 0x60, '3f')
        self.assertEqual(self.run_()['state'], sf.FOOT)
        self.assertEqual(self.at(), home, 'no ground anywhere: back to where it began')

    def test_a_guardian_on_a_sparrow_or_none_is_left_alone(self):
        self.ghost(True)
        self.put(self.transforms + 0x100 + 0xC0, '3f', 0, 0, 1)
        self.assertEqual(self.run_(60, CROUCH)['state'], sf.OTHER)
        self.assertEqual(self.at(), (0, 0, 0))
        self.put(self.player + 0x644, 'I', sf.NONE)
        self.assertEqual(self.run_(60, CROUCH)['state'], sf.NOBODY)
        self.assertEqual(len(self.after), 120, 'the game\'s own call goes on every time')
        self.assertEqual(set(self.after), {self.base + self.update})

    def ship(self, gives=SHIP):
        desc, self.made, self.gone, self.dressed = self.room(0x100), [], [], []
        self.put(self.transforms + 0x200 + 0xC, 'I', SHIP)
        self.function(0x308CA0, ctypes.c_uint8, [ctypes.c_uint64, ctypes.c_uint32], lambda d, tag: int(tag == 0x80ABCDEF))
        self.function(0x100FD30, ctypes.c_uint64, [ctypes.c_uint64], lambda d: self.base + desc)
        self.function(0x308960, None, [ctypes.c_uint64, ctypes.c_uint64], lambda p, w: None)
        self.function(0x32DBF0, ctypes.c_uint32, [ctypes.c_uint64], lambda p: self.made.append(1) or gives)
        self.function(0x4EE350, None, [ctypes.c_uint64, ctypes.c_uint32], lambda g, h: self.dressed.append(h))
        self.function(0x32E340, None, [ctypes.c_uint32], self.gone.append)
        self.put(0x26AFEF0, 'Q', self.base + self.room(0x40))
        self.put(self.block + 0x40, 'I', 0x80ABCDEF)

    def test_the_ship_is_made_moves_along_and_goes_away(self):
        self.ship()
        self.start()
        self.assertEqual((self.made, self.dressed), ([1], [SHIP]))
        self.run_(60, forward=1.0)
        self.assertEqual(self.made, [1], 'one ship')
        x, y, z = self.get(self.transforms + 0x200 + 0xE0, '3f')
        self.assertAlmostEqual(x - self.at()[0], 22, places=2)
        self.assertAlmostEqual(z - self.at()[2], 1.6 - 4, places=2)
        self.look(0, 1, 0)
        self.run_()
        q = self.get(self.transforms + 0x200 + 0xD0, '4f')
        self.assertAlmostEqual(sum(v * v for v in q), 1, places=4)
        self.assertAlmostEqual(q[2], q[3], places=3, msg='a quarter turn to the left')
        self.run_(6, CROUCH)
        self.assertEqual(self.gone, [SHIP])

    def test_without_a_ship_to_show_he_flies_all_the_same(self):
        self.ship(gives=sf.NONE)
        self.start()
        self.assertEqual(self.run_(60, forward=1.0)['ship'], sf.NONE)
        self.assertEqual(self.made, [1], 'asked once')
        self.assertGreater(self.at()[0], 10)
        self.run_(6, CROUCH)
        self.assertEqual(self.gone, [])


class Memory:
    """The game's memory for Flight.install: a program, and what is asked for new."""

    def __init__(self):
        self.base, self.size, self.new = 0x400000, 0x18D8000, 0x10000000
        self.b = {}
        self.write(self.base + sf.SITE, b'\xe8' + struct.pack('<i', sf.TARGET - (sf.SITE + 5)))
        self.write(self.base + sf.ZONE, sf.ZONE_START)
        self.write(self.base + sf.DEATH, sf.DEATH_START)

    def write(self, at, data):
        for i, v in enumerate(data):
            self.b[at + i] = v

    patch = write

    def read(self, at, n):
        return bytes(self.b.get(at + i, 0) for i in range(n))

    some = read

    def u(self, at, fmt):
        return struct.unpack('<' + fmt, self.read(at, struct.calcsize('<' + fmt)))[0]

    def alloc(self, n, code=False):
        self.new += 0x10000
        return self.new


class Program(unittest.TestCase):
    def test_it_goes_in_once_and_out_again(self):
        m = Memory()
        site = m.read(m.base + sf.SITE, 5)
        a = sf.Flight(m, m.base)
        a.install()
        self.assertEqual(a.called(), sf.THUNK)
        self.assertEqual(m.u(a.code + sf.SLOTS[2], 'Q'), m.base + sf.TARGET)
        new = m.new
        b = sf.Flight(m, m.base)
        b.install()
        self.assertEqual((m.new, b.block, b.code), (new, a.block, a.code), 'started again: the same lines')
        b.remove(0)
        self.assertEqual(m.read(m.base + sf.SITE, 5), site)

    def test_it_joins_what_hangs_there_already(self):
        m = Memory()
        m.write(m.base + sf.SITE + 1, struct.pack('<i', 0x18D4300 - (sf.SITE + 5)))
        f = sf.Flight(m, m.base)
        f.install()
        self.assertEqual(m.u(f.code + sf.SLOTS[2], 'Q'), m.base + 0x18D4300)
        m.write(m.base + sf.SITE + 1, struct.pack('<i', sf.TARGET - (sf.SITE + 5)))        # the other one went, and took the call along
        f.install()
        self.assertEqual((f.called(), m.u(f.code + sf.SLOTS[2], 'Q')), (sf.THUNK, m.base + sf.TARGET))

    def test_another_version_makes_room_once_it_is_off(self):
        m = Memory()
        old = sf.Flight(m, m.base)
        old.install()
        m.write(old.code, b'\x90')                                               # not these lines
        with self.assertRaises(sf.Problem), mock.patch.object(sf.time, 'monotonic', side_effect=range(0, 1000, 2)):
            sf.Flight(m, m.base).install()                                       # its program is still there
        m.write(old.block + 0x3C, struct.pack('<I', 300))                        # its window was closed without a word
        over = sf.Flight(m, m.base)
        over.install()
        self.assertNotEqual(over.code, old.code)
        self.assertEqual((over.called(), m.u(m.base + sf.THUNK + 6, 'Q'), m.u(over.code + sf.SLOTS[2], 'Q')), (sf.THUNK, over.code, m.base + sf.TARGET))
        m.write(over.code, b'\x90')
        over.remove(0)
        new = sf.Flight(m, m.base)
        new.install()
        self.assertEqual((new.called(), m.u(new.code + sf.SLOTS[2], 'Q')), (sf.THUNK, m.base + sf.TARGET))

    def test_it_does_not_go_over_something_else(self):
        m = Memory()
        m.write(m.base + sf.THUNK, b'\x90')
        with self.assertRaises(sf.Problem):
            sf.Flight(m, m.base).install()

    def test_the_game_is_known_with_it_in(self):
        self.assertIn(sf.THUNK, sf.guest.TARGETS)
        self.assertLess(sf.THUNK + 14, sf.explorer.TAIL, 'clear of the explorer\'s lines')

    def test_patrols_come_from_the_projects_tables(self):
        tags = sf.patrol_worlds()
        self.assertGreaterEqual(len(tags), 5)
        w = sf.worlds.Worlds(str(ROOT / 'ps4' / 'fixtures' / '56578' / 'worlds'))
        self.assertNotIn(int(w.worlds['venus_raid_1']['scenario_tag'], 16), tags)

    def test_settings(self):
        self.assertFalse(sf.settings()['anywhere'])
        good = json.loads((MOD / 'mod.json').read_text(encoding='utf-8'))
        for wrong in ({'button': 'x'}, {'speed': 0}, {'hold_seconds': '1'}):
            with self.subTest(wrong), tempfile.TemporaryDirectory() as t, mock.patch.object(sf, 'HERE', t):
                Path(t, 'mod.json').write_text(json.dumps({**good, **wrong}), encoding='utf-8')
                with self.assertRaises(sf.Problem):
                    sf.settings()

    def test_it_starts_on_this_system_without_a_game(self):
        said = []
        with mock.patch.object(sf.guest, 'find', return_value=None), mock.patch.object(sf, 'overlay', return_value=None):
            self.assertEqual(sf.main(['--check'], said.append), 0)
        self.assertIn('not running', said[-1])

    @unittest.skipUnless(RUNS and shutil.which('gcc') and shutil.which('objcopy'), 'needs gcc and objcopy on x86-64 Linux')
    def test_the_lines_build_from_their_source(self):
        with tempfile.TemporaryDirectory() as t:
            for n in ('ship.c', 'ship.ld', 'build.sh'):
                shutil.copy(MOD / 'src' / n, t)
            subprocess.run(['sh', os.path.join(t, 'build.sh')], check=True, stdout=subprocess.DEVNULL)
            self.assertGreater(Path(t, 'ship.hex').stat().st_size, 1000)       # not byte for byte: every gcc writes it a little differently


if __name__ == '__main__':
    unittest.main()
