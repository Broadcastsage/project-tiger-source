# SPDX-License-Identifier: GPL-2.0-or-later
"""The bots' watcher (lab/crucible-bots/bodylab/matchbots.py) stays, says why something ended, and opens no windows. Offline: no game, no
emulator, no process is started or ended."""
import ast
import contextlib
import io
import sys
import tempfile
import types
import unittest
from pathlib import Path
from unittest import mock

LAB = Path(__file__).resolve().parents[1] / 'lab' / 'crucible-bots' / 'bodylab'
sys.path.insert(0, str(LAB))
import matchbots  # noqa: E402


class Watcher(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.log = Path(folder.name) / 'matchbots.txt'
        for name, value in (('OUT', str(self.log)), ('HERE', folder.name)):
            p = mock.patch.object(matchbots, name, value)
            p.start()
            self.addCleanup(p.stop)
        self.folder = Path(folder.name)

    def test_no_helper_opens_a_window(self):
        calls = [n for n in ast.walk(ast.parse((LAB / 'matchbots.py').read_text(encoding='utf-8')))
                 if isinstance(n, ast.Call) and isinstance(n.func, ast.Attribute) and getattr(n.func.value, 'id', '') == 'subprocess' and n.func.attr in ('run', 'Popen')]
        self.assertGreater(len(calls), 3)
        for c in calls:
            with self.subTest(line=c.lineno):
                self.assertIn('NO_WINDOW', [getattr(k.value, 'id', '') for k in c.keywords if k.arg is None])

    def test_it_goes_on_without_a_console(self):
        gone = types.SimpleNamespace(write=mock.Mock(side_effect=OSError('no console')), flush=lambda: None)
        with contextlib.redirect_stdout(gone):
            matchbots.say('still here')
        self.assertIn('still here', self.log.read_text(encoding='utf-8'))

    def test_what_goes_wrong_is_written_down_and_it_starts_over(self):
        for wrong in (RuntimeError('a bad round'), SystemExit('no files')):
            with self.subTest(wrong=wrong), contextlib.redirect_stdout(io.StringIO()), mock.patch.object(matchbots.time, 'sleep') as sleep, \
                    mock.patch.object(matchbots, 'main', side_effect=[wrong, 'done']) as main:
                self.assertEqual(matchbots.keep_going(), 'done')
                self.assertEqual(main.call_count, 2)
                sleep.assert_called_once_with(5.0)
                self.assertIn(str(wrong), self.log.read_text(encoding='utf-8'))

    def test_ctrl_c_ends_it(self):
        with contextlib.redirect_stdout(io.StringIO()), mock.patch.object(matchbots, 'main', side_effect=KeyboardInterrupt), self.assertRaises(KeyboardInterrupt):
            matchbots.keep_going()

    def test_a_run_that_ended_with_an_error_says_why(self):
        self.assertEqual(matchbots.ended(0, 'all sorts of things'), 'brains ended (0)')
        got = matchbots.ended(1, 'an early line\n\ntwo\nOSError: the game is gone\n', lines=2)
        self.assertIn('(1)', got)
        self.assertIn('OSError: the game is gone', got)
        self.assertNotIn('early', got)

    def leftovers(self, *found):
        """end_leftovers() with what the process list says each time it is asked -> the programs that were ended by force."""
        ended = []
        with contextlib.redirect_stdout(io.StringIO()), mock.patch.object(matchbots, 'older_runs', side_effect=list(found)), \
                mock.patch.object(matchbots.time, 'sleep'), mock.patch.object(matchbots.subprocess, 'run', side_effect=lambda a, **k: ended.append(a)):
            matchbots.end_leftovers(wait_s=0.0)
        return ended

    def test_a_brain_run_of_an_earlier_game_is_told_to_end_first(self):
        self.assertEqual(self.leftovers([]), [])
        self.assertFalse((self.folder / 'brain-control.txt').exists(), 'nothing is left: nobody is told anything')
        self.assertEqual(self.leftovers([42], []), [], 'it ended by itself')
        self.assertEqual((self.folder / 'brain-control.txt').read_text(encoding='utf-8'), 'stop')
        self.assertEqual(self.leftovers([42], [42]), [['taskkill', '/PID', '42', '/T', '/F']], 'it did not')


if __name__ == '__main__':
    unittest.main()
