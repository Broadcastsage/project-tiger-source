# SPDX-License-Identifier: GPL-2.0-or-later
"""Which byte of a player's action is the grenade, the super and the melee (lab/crucible-bots/bodylab/brain.py: ABILITIES). Offline.

WhatTheyPress plays the whole step of one bot with a made-up player before it. TheGamesOwn runs the pieces of your own 56578 executable (D1_EBOOT; unicorn and capstone)
that write and read those bytes."""
import contextlib
import importlib.util
import math
import os
import random
import struct
import sys
import types
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
BODYLAB = ROOT / 'lab' / 'crucible-bots' / 'bodylab'
with mock.patch.object(sys, 'path', [str(BODYLAB), str(BODYLAB.parent / 'lab'), *sys.path]):
    import actions
    import brain
    import firetest
    import goto
SLOTS = ('grenade', 'super', 'melee', 'jump', 'sprint')
DT = 1 / 15


class TheWord(unittest.TestCase):
    def test_each_ability_has_its_byte(self):
        word = brain.Brain.ability_word
        self.assertEqual([word(0, 0)[0], word(1, 0)[0], word(0, 1)[0], word(0, 0, 0.0)[0]], [0, 1, 0x10000, 0x100])
        for since in (0.0, 0.05, 0.1, 0.15):
            self.assertEqual(word(1, 1, since)[0], 0x100, 'a super is that and nothing else')
        self.assertEqual(word(0, 1, 0.2)[0], 0x10000, 'the tap is over')
        self.assertEqual([word(0, 0)[1], word(0, 1)[1], word(0, 0, 0.1)[1]], [False, True, True])

    def test_and_as_it_was_when_somebody_asks_for_that(self):
        with mock.patch.object(brain, 'OLD_ABILITY_BYTES', True):
            word = brain.Brain.ability_word
            self.assertEqual([word(1, 0)[0], word(0, 1)[0], word(0, 0, 0.0)[0], word(0, 0, 0.1)[0]], [1, 0x100, 1, 0x100])


class WhatTheyPress(unittest.TestCase):
    def words(self, metres, secs, old=False):
        """What a bot pressed at +0x34 with an enemy that far before it, who does not fall."""
        now, view, said, action = [1000.0], [0.0], set(), {}
        me, foe = [0.0, 0.0, 0.0], [metres, 0.0, 0.0]
        look = lambda at, n: struct.pack('<3f', math.cos(view[0]), math.sin(view[0]), 0.0) if n == 12 else bytes(n)
        game = types.SimpleNamespace(p=types.SimpleNamespace(read=look, u=lambda *a: 5, write=lambda *a: None), base=0, g={})
        act = types.SimpleNamespace(set=lambda i, w: action.update(w), action=lambda i: bytes(0xE0))
        clock = types.SimpleNamespace(time=lambda: now[0], sleep=lambda s: None, strftime=lambda *a: '')
        with contextlib.ExitStack() as stack:
            for patch in (mock.patch.multiple(brain, NAV=None, GODAIM=None, FOLLOW=False, PVE=False, STRIKE_ROUTE=[], ENEMIES={}, POSES={}, time=clock, OLD_ABILITY_BYTES=old,
                                              body_object=lambda g, i: 0),
                          mock.patch.object(actions, 'pose', lambda g, i: (list(me if i == 1 else foe), [0, 0, 0, 1]) if i in (1, 2) else None),
                          mock.patch.object(actions, 'unit_record', lambda g, i: (0, 1)), mock.patch.object(goto, '_object', lambda p, base, h: 0),
                          mock.patch.object(firetest, 'held_weapon', lambda g, i: 0), mock.patch.object(firetest, 'held_handle', lambda g, i: 0)):
                stack.enter_context(patch)
            random.seed(1)
            bot = brain.Brain(game, 1, act, {})
            for _ in range(int(secs / DT)):
                now[0] += DT
                brain.POSES.update({1: tuple(me), 2: tuple(foe)})
                bot.los_seen[2] = 1, now[0]
                bot.step(now[0])
                view[0] = action.get(0x08, view[0])
                said.add(action[brain.ABILITIES])
        return said

    def test_a_punch_spends_no_super(self):
        self.assertEqual({w & 0xFFFF00 for w in self.words(2.0, 6.0)}, {0, 0x10000})
        self.assertEqual({w & 0xFFFF00 for w in self.words(2.0, 6.0, old=True)}, {0, 0x100})


class TheGamesOwn(unittest.TestCase):
    MAP, MAPPED = 0x748C8E, 0x748E03                             # an ability's control was pressed: which byte; and done
    FALLS_BACK, FELL_BACK = 0x5AB8EB, 0x5AB90F                   # a slot whose ability cannot start: is it the super?
    BASE, STACK, HEAP = 0x400000, 0x20000000, 0x30000000

    @classmethod
    def setUpClass(cls):
        if not os.environ.get('D1_EBOOT'):
            raise unittest.SkipTest('D1_EBOOT (the owned 56578 executable) is not set')
        for needed in ('capstone', 'unicorn'):
            if importlib.util.find_spec(needed) is None:
                raise unittest.SkipTest(f'{needed} is not installed')
        spec = importlib.util.spec_from_file_location('d1_eboot_ps4', ROOT / 'scripts' / 'd1_eboot_ps4.py')
        reader = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(reader)
        cls.program = reader.Eboot(os.environ['D1_EBOOT'])

    def run_it(self, start, end, registers, memory):
        """What is pressed in the action at HEAP + 0x2000 after that piece of the code."""
        import unicorn
        from unicorn import x86_const as x
        uc = unicorn.Uc(unicorn.UC_ARCH_X86, unicorn.UC_MODE_64)
        for at, size in ((self.BASE, 0x2C00000), (self.STACK, 0x100000), (self.HEAP, 0x10000)):
            uc.mem_map(at, size)
        for at, _, size, _ in self.program.segments:
            uc.mem_write(self.BASE + at, bytes(self.program.read(at, size)))
        for at, data in memory:
            uc.mem_write(at, data)
        for name, value in registers.items():
            uc.reg_write(getattr(x, 'UC_X86_REG_' + name), value)
        uc.emu_start(self.BASE + start, self.BASE + end, count=1000)
        self.assertEqual(uc.reg_read(x.UC_X86_REG_RIP), self.BASE + end)
        return [off for off, b in enumerate(uc.mem_read(self.HEAP + 0x2000, 0xE0)) if b]

    def test_the_control_map_writes_a_byte_for_each_slot(self):
        event, action = self.HEAP + 0x1000, self.HEAP + 0x2000
        for n, slot in enumerate(SLOTS, 1):
            pressed = self.run_it(self.MAP, self.MAPPED, {'RBX': action, 'R15': event, 'R13': 0}, [(event + 4, struct.pack('<I', n))])
            self.assertEqual(pressed, [0x34 + n - 1], slot)

    def test_a_super_that_cannot_start_presses_the_melee(self):
        what, action, frame = self.HEAP + 0x1000, self.HEAP + 0x2000, self.STACK + 0x80000
        for is_super, pressed, end in ((1, [0x36], self.FELL_BACK), (0, [], 0x5ABA1E)):
            memory = [(what + 0x61, bytes([is_super]))] + [(frame + off, struct.pack('<Q', v)) for off, v in ((-0xB0, what), (-0xA8, 0), (-0xB8, action))]
            self.assertEqual(self.run_it(self.FALLS_BACK, end, {'RBP': frame, 'R12': self.HEAP + 0x3000}, memory), pressed)


if __name__ == '__main__':
    unittest.main()
