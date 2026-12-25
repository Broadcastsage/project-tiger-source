# SPDX-License-Identifier: GPL-2.0-or-later
# ADDRESS PROVENANCE: build 56578 (the 01.33 eboot), read from the client's own code; what together.c does with them was run
# against that code on made-up sessions (tests/test_crucible_bots_together.py), not in a running game yet.
"""Bots every player sees: they join the fireteam's session as players of the console that holds it.

  python together.py 3      three bots play along with the fireteam (in an activity, on the PC of whoever holds the session)
  python together.py 0      they leave
  python together.py look   who is on the session's list

phantom.add_bot makes a player inside one game, whom no other game knows. Here two things happen instead:

1. The activity host lists the bots as members of the activity (`fireteam-bots N` in its control file). No game makes a
   player of somebody it does not list.
2. The console that holds the session puts them on the session's player list (together.c). The game sends the list to the
   others by itself, and every game makes the players and shows their Guardians; the responder tells them what the bots wear.

The brains (brainsrun.py) drive them like the others: they are players of this game too, and their bodies move here."""
import os
import struct
import sys
import time

import phantom

MAKE = 0xB82FB0                                              # (the list, the list + 8, what the other has, the message)
SITES = (0xB71E29, 0xB71E6A)                                 # the two calls of it (0xB71C70 sends the message)
TRAMP = 0x18D4740                                            # code padding behind the guards' (guardcac.py has 0x18D4700)
ADD, OUT, LOOK, MOST = 1, 2, 3, 20
MANY = 6                                                     # bots of one console (together.c: CONTROLLERS)
WHY = {0: 'done', 1: 'there is no session: load into an activity first', 2: 'another console holds the session: run this on the PC of whoever does',
       3: 'you are not in the activity yet', 4: 'the activity is full'}
# together.c, compiled as it says; tell at 0, together at ENTRY.
CODE = bytes.fromhex(
    '41544989f94989f24989d3554989cc538bbf0c5d000083ff13775d4863c7498db1541c0000498d91641c00004869c068010000498d9c018c01000031c08b2b908b0e0fa3c173'
    '098b0a39f9750389039083c0014881c2e800000083f81475e14c89e14c89da4c89d64c89cf41ffd0892b5b5d415cc30f1f005b4c89cf5d415c41ffe066662e0f1f8400000000'
    '000f1f004157415641554154554889f5534881ec28010000488b06488b901815800248894424084885d2743448638280b1050083f8ff74284869c058820100488d8402882a01'
    '00488b38488b442408480530f17500ffd04885c00f85300200004531ffc7451cffffffff660f76c04c8d6570488d453048c74514ffffffff0f1145200f11004883c0200f1140'
    'f04c39e075f04d85ff0f8401020000458b870c5d00004d8db7541c000044894518418b87541c0000894514498d87641c0000418b8f541c000048894424484889c231c0eb160f'
    '1f0083c0014881c2e800000083f8140f84df0100000fa3c173e88b324139f075e1488b72f86683fe010f84ac01000089451cc7451000000000418b972886000083fa057f1fba'
    '02000000b8020000008955104881c4280100005b5d415c415d415e415fc3418b972886000083fa097fd54183f81377cf83f8ff0f84d20300004c63e8498d875c1c0000c74424'
    '380000000031db4d69ede800000048890424488b4424084805402ab8004d01fd4889442420488d4424604c89ef48894424284c29e848f7df488944243048897c24400f1f4000'
    '498b3c24418b1631f6488b04240f1f000fa3f2730c488b084839cf0f840f01000083c6014805e800000083fe1475e14885ffbeffffffff0f94c2837d08010f842c0100008974'
    '9d204883c3014983c4184883fb1475aa48634518418b16488b4c24484889c64869c0680100004d8d84078c01000031c0eb1b0f1f84000000000083c0014881c1e800000083f8'
    '140f84bd0200000fa3c273e88b3939fe75e2488b79f86683ff010f848b0200008b542438418900498dbf24620000498d87245d000085d274190f1f00c700ffffffff4883e880'
    'c740c0ffffffff4839f875ea418b068945148b4510e994feffff4c8db820060000e9c7fdffffc7451001000000b801000000e977feffff4881ee0000070b4881feffff13000f'
    '8740feffffe90efeffffb8ffffffffe931feffff0f1f40008b45084885ff0f94c283f801743283f8030f94c008d00f85f8feffff83feff0f84effeffff488b4424204c89ffff'
    'd0c744243801000000e9dcfeffff0f1f40004189da395d0c760583fb057e07b801000000ebba83feff0f859901000084d20f8591010000418b063dffff0f000f84d001000048'
    '8b742430498d85a01c0000498d8dd01c0000662e0f1f840000000000488b104889940660e3ffff4883c0084839c875ec488b7c24404c8d9c2490000000498d85781c0000498d'
    'b5081d0000498d0c3b0f1f4400000fb61088940188e3ffff4883c0014839f075ed498b442408448954241c4c89e14c895c241048898424f8000000498b442410488984240001'
    '0000498b85301d00004889442450498b85381d0000450fb78dd01c00004889442458486345184869c068010000498d84078c0100008b38c700ffffffff410fb695701c000048'
    '8b442408897c243c8b75184c89ff524489ca48057026b80066c1ea0383e201524489ca66c1ea0283e201524489ca4183e10166c1ea0483e2015231d24c8b442448ffd04c8b5c'
    '2430448b54243c4883c42085c00f888b0000004883ec08418d4a014d89d94983c418488d742458488b7c2410418b95581c000041b8ff01000056beffffffff564c8d97602bb8'
    '0089c64c89ff6a008944243041ffd28b4424304883c42089449d204883c301e9dafcffff89749d204983c4184883c301e9c9fcffff4881ef0000070b4881ffffff13000f8761'
    'fdffffe930fdffffb8ffffffffe952fdffff486345188b5c243c4869c068010000498d84078c0100008918c7451004000000e9d7fcffffba03000000b803000000e9effbffff')
ENTRY = 0x90


def bot_ids(n):
    """(player, account, character) of bot n, as the servers have them (d1_mp::identity::bot_ids)."""
    return tuple(first + (n << 16) for first in (0x0B070001, 0xD1B0700000001001, 0xD1B0700000001501))


def order(base, what, count):
    """The page together.c works on: what to do, room for its answer, and the bots' ids."""
    return struct.pack('<QII', base, what, count) + struct.pack('<4i', 0, 0, -1, -1) + struct.pack(f'<{MOST}i', *[-1] * MOST) \
        + b''.join(struct.pack('<3Q', *bot_ids(n)) for n in range(MOST))


def answer(page):
    """{why, players (a bit each), console, me, bots: [player index]} out of the page."""
    why, there, console, me = struct.unpack_from('<iIii', page, 16)
    return {'why': why, 'players': there, 'console': console, 'me': me, 'bots': [i for i in struct.unpack_from(f'<{MOST}i', page, 32) if i >= 0]}


def call_to(site, target):
    return b'\xe8' + struct.pack('<i', target - (site + 5))


def way(base, code):
    """What the two calls reach: on to tell(.., MAKE)."""
    return b'\x49\xb8' + struct.pack('<Q', base + MAKE) + b'\x48\xb8' + struct.pack('<Q', code) + b'\xff\xe0'   # mov r8, MAKE; mov rax, tell; jmp rax


class Together:
    def __init__(self, game, say=print):
        self.game, self.say, self.p, self.base = game, say, game.p, game.base
        self.code = self._installed() or self._install()

    def _installed(self):
        """Our code from an earlier call in this game: the two calls go to the padding, and that names it."""
        if any(self.p.read(self.base + s, 5) != call_to(s, TRAMP) for s in SITES):
            return 0
        code = struct.unpack('<Q', self.p.read(self.base + TRAMP, 22)[12:20])[0]
        return code if self.p.read(code, len(CODE)) == CODE else 0

    def _install(self):
        p, base = self.p, self.base
        pad = p.read(base + TRAMP, 22)
        if any(p.read(base + s, 5) != call_to(s, MAKE) for s in SITES) or any(pad):
            raise OSError('the game\'s code is not as expected (another version of this tool ran in this game?); nothing changed')
        code = p.alloc(0x1000, code=True)
        if not code:
            raise OSError('no memory in the game')
        p.write(code, CODE)
        patch = self.game.g['patch_code']
        patch(p, base + TRAMP, way(base, code))
        for s in SITES:
            patch(p, base + s, call_to(s, TRAMP))
        return code

    def ask(self, what, count=0):
        """Have the game do it, once, on the thread that owns the session."""
        page = self.p.alloc(0x1000)
        if not page:
            raise OSError('no memory in the game')
        blank = order(self.base, what, count)
        self.p.write(page, blank)
        phantom.call_live(self.game, self.code + ENTRY, 0, self.say, rsi=page, absolute=True)
        return answer(self.p.read(page, len(blank)))


def tell_host(control, count, wait=60.0):
    """Has the server list them. It takes the file when it gets to it (that can be many seconds), and a game puts nobody in its
    world whom the server does not list."""
    with open(control, 'a', encoding='utf-8') as f:
        f.write(f'fireteam-bots {count}\n')
    end = time.time() + wait
    while os.path.exists(control):
        if time.time() > end:
            raise OSError('the server did not take the order')
        time.sleep(0.2)
    time.sleep(3)                                        # and the games are told by it


def bodies(game, indices):
    """{player index: has a body} of those players."""
    there = {r['i']: r for r in phantom.players(game)['players']}
    return {i: i in there and there[i]['active'] and there[i]['unit_644'] not in (0, 0xFFFFFFFF) for i in indices}


def play_along(game, control, count, say=print, wait=30.0, build=True):
    """`count` bots in the fireteam. Returns their player indices, with bodies as far as they came. A bot who has no body
    `wait` seconds after the game made him a player is built one like phantom's bots (`build`)."""
    t = Together(game, say)
    now = t.ask(LOOK)
    if now['why']:
        raise OSError(WHY.get(now['why'], now['why']))
    tell_host(control, count)
    got = t.ask(ADD if count else OUT, count)
    say(f"{len(got['bots'])} bots on the session's list (players {got['players']:#b}, you are {got['me']}): {WHY.get(got['why'], got['why'])}")
    end = time.time() + wait
    while got['bots'] and time.time() < end and not all(bodies(game, got['bots']).values()):
        time.sleep(1)
    if not got['bots']:
        return []
    still = t.ask(LOOK)
    say(f"still on the list: {still['bots']}, you are {still['me']}")
    for i, there in bodies(game, still['bots']).items():
        rec = next((r for r in phantom.players(game)['players'] if r['i'] == i), None)
        say(f'  player {i}: ' + ('a body' if there else 'no body' if rec and rec['active'] else 'not a player of this world'))
        if build and not there and rec and rec['active']:
            phantom.dress(game, i, say)
            phantom.spawn_body(game, i, say)
    return still['bots']


def main():
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'lab'))
    import lab
    what = sys.argv[1] if len(sys.argv) > 1 else 'look'
    if what != 'look' and not (what.isdigit() and int(what) <= MANY):
        sys.exit(__doc__)
    try:
        game = lab.Game()
        if what == 'look':
            got = Together(game).ask(LOOK)
            print(WHY.get(got['why'], got['why']), got)
        else:
            play_along(game, lab.run_folder()[1], int(what))
    except OSError as e:
        sys.exit(f'bots: {e}')


if __name__ == '__main__':
    main()
