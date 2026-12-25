# SPDX-License-Identifier: GPL-2.0-or-later
"""The Forge editor (lab/forge), offline: its samples, its folders and its server. No game, no emulator, no private input. Needs node and skips without it."""
import json
import os
from pathlib import Path
import shutil
import socket
import subprocess
import tempfile
import time
import unittest
import urllib.error
import urllib.request

ROOT = Path(__file__).resolve().parents[1]
FORGE = ROOT / 'lab' / 'forge'
NODE = shutil.which('node')
TABLE = [line.split() for line in (ROOT / 'tests' / 'folder_states.txt').read_text().splitlines() if not line.startswith('#')]


def node(code, **env):
    r = subprocess.run([NODE, '--input-type=module', '-e', code], capture_output=True, text=True, timeout=60, env={**os.environ, **env}, cwd=FORGE)
    if r.returncode:
        raise AssertionError(r.stderr)
    return json.loads(r.stdout.strip().splitlines()[-1])


@unittest.skipUnless(NODE, 'node is not installed')
class Offline(unittest.TestCase):
    def test_every_module_parses(self):
        for f in [FORGE / 'server.mjs', *(FORGE / 'lib').glob('*.mjs'), *(FORGE / 'web' / 'shared').glob('*.mjs')]:
            r = subprocess.run([NODE, '--check', str(f)], capture_output=True, text=True, timeout=60)
            self.assertEqual(r.returncode, 0, r.stderr)

    def test_the_samples_are_whole(self):
        found = node('''import { check } from "./web/shared/format.mjs"; import { readdirSync, readFileSync } from "node:fs";
const out = {}; for (const n of readdirSync("samples")) out[n] = check(JSON.parse(readFileSync("samples/" + n, "utf8"))).filter(x => x.level === "stop").map(x => x.text);
console.log(JSON.stringify(out));''')
        self.assertEqual(len(found), 5)
        self.assertEqual({k: v for k, v in found.items() if v}, {})

    @unittest.skipIf(os.name == 'nt', 'makes links')
    def test_the_data_folder_follows_the_table(self):
        with tempfile.TemporaryDirectory() as t:
            t = Path(t)
            (t / 'elsewhere').mkdir()
            cases = []
            for n, (old, new, used) in enumerate(TABLE):
                base = t / str(n)
                base.mkdir()
                for name, state in (('d1reimagined', old), ('ProjectTiger', new)):
                    p = base / name
                    if state == 'folder':
                        p.mkdir()
                    elif state == 'file':
                        p.write_text('')
                    elif state != 'absent':
                        p.symlink_to({'live': t / 'elsewhere', 'dead': t / 'gone', 'ours': base / 'ProjectTiger'}[state])
                cases.append([str(base), {'old': 'd1reimagined', 'new': 'ProjectTiger'}[used]])
            got = node(f'''import {{ userFolder }} from "./lib/project.mjs"; import {{ basename }} from "node:path";
console.log(JSON.stringify({json.dumps([c[0] for c in cases])}.map(b => basename(userFolder(b)))));''')
            self.assertEqual([(TABLE[i], g) for i, g in enumerate(got) if g != cases[i][1]], [])

    def test_the_server_shows_the_editor_to_this_pc_only(self):
        with socket.socket() as s:
            s.bind(('127.0.0.1', 0))
            port = s.getsockname()[1]
        with tempfile.TemporaryDirectory() as home:
            p = subprocess.Popen([NODE, 'server.mjs'], cwd=FORGE, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                                 env={**os.environ, 'FORGE_PORT': str(port), 'FORGE_NO_BROWSER': '1', 'FORGE_HOME': home, 'FORGE_CREATIONS': home, 'D1_GAME': home})
            try:
                def get(path, **headers):
                    try:
                        with urllib.request.urlopen(urllib.request.Request(f'http://127.0.0.1:{port}{path}', headers=headers), timeout=10) as r:
                            return r.status, r.read()
                    except urllib.error.HTTPError as e:
                        return e.code, e.read()
                until = time.time() + 30
                while True:
                    try:
                        status, page = get('/')
                        break
                    except OSError:
                        if time.time() > until:
                            raise
                        time.sleep(0.2)
                self.assertEqual((status, b'js/main.js' in page), (200, True))
                self.assertEqual(get('/vendor/three.module.js')[0], 200)
                self.assertEqual(get('/vendor/TransformControls.js')[0], 200)
                self.assertEqual(len(json.loads(get('/api/creations')[1])), 5)
                self.assertEqual(get('/', Host='example.com')[0], 403)
                self.assertNotEqual(get('/../package.json')[0], 200)
                self.assertNotEqual(get('/..%2fpackage.json')[0], 200)
            finally:
                p.kill()
                p.wait()


if __name__ == '__main__':
    unittest.main()
