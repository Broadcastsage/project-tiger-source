# SPDX-License-Identifier: GPL-2.0-or-later
"""Tags out of YOUR packages, through the project's own d1-oracle (`d1-oracle serve`): Oracle(EXE, PKGDIR, EBOOT, CACHE).tag(TAG).
GAME DATA: the cache folder stays outside any repository."""
import json, os, subprocess


class Oracle:
    def __init__(self, exe, pkgdir, eboot, cache):
        env = dict(os.environ, D1_PKGDIR=pkgdir, D1_EBOOT=eboot)
        self.p = subprocess.Popen([exe, 'serve'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, env=env, text=True)
        self.cache = cache

    def tag(self, t):
        out = os.path.join(self.cache, f'{t:08x}.bin')
        if not os.path.exists(out):
            self.p.stdin.write(json.dumps({'args': ['oodle', 'entry', '--tag', f'{t:#x}', '-o', out, '--hex', '0'], 'cwd': None}) + '\n')
            self.p.stdin.flush()
            while True:
                line = self.p.stdout.readline()
                if not line or line.startswith('\x01D1-ORACLE-END'):
                    break
        if not os.path.exists(out):
            return None
        with open(out, 'rb') as f:
            return f.read()
