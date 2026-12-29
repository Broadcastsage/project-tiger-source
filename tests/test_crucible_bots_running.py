# SPDX-License-Identifier: GPL-2.0-or-later
"""The bots run between the fights of the Crucible (lab/crucible-bots/bodylab/brain.py: Brain.may_run, CB_RUN=1). Offline: the whole step of one bot, alone on
an endless floor of a made-up game."""
import contextlib
import math
import random
import struct
import sys
import types
import unittest
from pathlib import Path
from unittest import mock

BODYLAB = Path(__file__).resolve().parents[1] / 'lab' / 'crucible-bots' / 'bodylab'
with mock.patch.object(sys, 'path', [str(BODYLAB), str(BODYLAB.parent / 'lab'), *sys.path]):
    import actions
    import brain
    import firetest
    import goto
DT, WALK, SPRINT = 1 / 15, 5.0, 7.5


class Alone:
    """One bot, whose moves carry it over the floor."""

    def __init__(self, **own):
        self.now, self.at, self.yaw, self.action = 1000.0, [0.0, 0.0, 0.0], 0.0, {}
        look = lambda at, n: struct.pack('<3f', math.cos(self.yaw), math.sin(self.yaw), 0.0) if n == 12 else bytes(n)
        self.game = types.SimpleNamespace(p=types.SimpleNamespace(read=look, u=lambda *a: 0, write=lambda *a: None), base=0, g={})
        self.act = types.SimpleNamespace(set=lambda i, words: setattr(self, 'action', dict(words)), action=lambda i: bytes(0xE0))
        clock = types.SimpleNamespace(time=lambda: self.now, sleep=lambda s: None, strftime=lambda *a: '')
        self.world = [mock.patch.multiple(brain, NAV=None, GODAIM=None, FOLLOW=False, PVE=False, STRIKE_ROUTE=[], ENEMIES={}, POSES={}, time=clock,
                                          body_object=lambda g, i: 0, **{'RUN': True, **own}),
                      mock.patch.object(actions, 'pose', lambda g, i: (list(self.at), [0, 0, 0, 1]) if i == 1 else None),
                      mock.patch.object(actions, 'unit_record', lambda g, i: (0, 1)), mock.patch.object(goto, '_object', lambda p, base, h: 0),
                      mock.patch.object(firetest, 'held_weapon', lambda g, i: 0), mock.patch.object(firetest, 'held_handle', lambda g, i: 0)]

    def walks(self, secs=30.0):
        """(steps straight on, how many of them it ran)"""
        straight = ran = 0
        with contextlib.ExitStack() as stack:
            for w in self.world:
                stack.enter_context(w)
            random.seed(3)
            bot = brain.Brain(self.game, 1, self.act, {})
            for _ in range(int(secs / DT)):
                self.now += DT
                brain.POSES[1] = tuple(self.at)
                bot.step(self.now)
                a = self.action
                self.yaw = a.get(0x08, self.yaw)
                forward, sideways, run = a.get(0x20, 0.0), a.get(0x24, 0.0), a.get(0x38, 0) & 1
                straight += forward >= 0.7 and abs(sideways) < 0.4
                ran += run
                for k, d in enumerate((math.cos(self.yaw), math.sin(self.yaw))):
                    self.at[k] += d * forward * (SPRINT if run else WALK) * DT
        return straight, ran


class Running(unittest.TestCase):
    def test_who_is_only_getting_somewhere_runs(self):
        straight, ran = Alone().walks()
        self.assertGreater(straight, 60, 'it goes somewhere at all')
        self.assertGreater(ran, 0.8 * straight)

    def test_and_walks_as_before_without_the_switch(self):
        self.assertEqual(Alone(RUN=False).walks()[1], 0)

    def bot(self, **own):
        b = brain.Brain.__new__(brain.Brain)
        b.saw_t, b.reload_until = -9.0, 0.0
        b.__dict__.update(own)
        return b

    def test_only_straight_on(self):
        runs = self.bot().may_run
        self.assertEqual([runs(1.0, 0.0, False, 5.0), runs(0.6, 0.0, False, 5.0), runs(1.0, -0.5, False, 5.0), runs(-1.0, 0.0, False, 5.0)], [True, False, False, False])

    def test_not_with_somebody_in_sight_nor_right_after(self):
        runs = self.bot().may_run
        self.assertFalse(runs(1.0, 0.0, True, 5.0))
        self.assertFalse(runs(1.0, 0.0, False, 5.4))
        self.assertTrue(runs(1.0, 0.0, False, 5.6))

    def test_a_reload_is_not_broken_off(self):
        runs = self.bot(reload_until=7.0).may_run
        self.assertFalse(runs(1.0, 0.0, False, 6.9))
        self.assertTrue(runs(1.0, 0.0, False, 7.0))


if __name__ == '__main__':
    unittest.main()
