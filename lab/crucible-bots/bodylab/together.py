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
WHY = {0: 'done', 1: 'there is no session: load into an activity first', 2: 'another console holds the session: run this on the PC of whoever does',
       3: 'you are not in the activity yet', 4: 'the activity is full'}
# together.c, compiled as it says; tell at 0, together at ENTRY.
CODE = bytes.fromhex(
    '41544989f94989f24989d3554989cc538bbf0c5d000083ff13775d4863c7498db1541c0000498d91641c00004869c068010000498d9c018c01000031c08b2b908b0e0fa3c173'
    '098b0a39f9750389039083c0014881c2e800000083f81475e14c89e14c89da4c89d64c89cf41ffd0892b5b5d415cc30f1f005b4c89cf5d415c41ffe066662e0f1f8400000000'
    '000f1f00415741564989f64155415455534881ec280100004c8b06498b88181580024885c9743a48638180b1050083f8ff742e4869c0588201004c89442408488d8401882a01'
    '00488b38498d8030f17500ffd04c8b4424084885c00f854902000031c941c7461cffffffff660f76c0498d6e70498d463049c74614ffffffff410f1146200f11004883c0200f'
    '1140f04839e875f04885c90f8419020000448b990c5d0000488d99641c00004c8db9541c00004889de45895e188b81541c00004189461431c08bb9541c0000eb1a0f1f800000'
    '000083c0014881c6e800000083f8140f84fa0100000fa3c773e88b164139d375e1488b56f86683fa010f84c70100004189461c41c74610000000008bb12886000083fe057f20'
    'b902000000b80200000041894e104881c4280100005b5d415c415d415e415fc38bb12886000083fe097fd54183fb1377cf83f8ff0f84df0300004c63e0488d815c1c00004c89'
    '4424184531ed4d69e4e80000004889442408498d80402ab8004889442428488d442460c7442438000000004901cc48894c24104c89e748894424304c29e048f7df48895c2448'
    '4889c348897c24400f1f840000000000488b7d00418b1731f6488b44240866900fa3f2730c488b084839cf0f841f01000083c6014805e800000083fe1475e14885ffbeffffff'
    'ff0f94c241837e08010f843b010000438974ae204983c5014883c5184983fd1475a8488b4c2410488b5c244849634618418b374989c04869c0680100004c8d8c018c01000031'
    'c0eb149083c0014881c3e800000083f8140f84990200000fa3c673e88b134139d075e1488b53f86683fa010f84660200008b542438418901488d81245d00004881c124620000'
    '85d27420662e0f1f840000000000c700ffffffff4883e880c740c0ffffffff4839c875ea418b0741894614418b4610e97cfeffff488d8820060000e9adfdffff41c746100100'
    '0000b801000000e95efeffff4881ea0000070b4881faffff13000f8725feffffe9f3fdffffb8ffffffffe916feffff660f1f840000000000418b46084885ff0f94c283f80174'
    '3183f8030f94c008d00f85e8feffff83feff0f84dffeffff488b7c2410488b442428ffd0c744243801000000e9cbfeffff90453b6e0c7207b801000000ebc283feff0f85affe'
    'ffff84d20f85a7feffff418b073dffff0f000f84ba010000498d8424a01c0000498d8c24d01c00000f1f4000488b104889940360e3ffff4883c0084839c875ec488b7c24404c'
    '8d942490000000498d8424781c0000498db424081d0000498d0c3a0f1f000fb61088940188e3ffff4883c0014839f075ed488b4508488b7c24104c8954242048898424f80000'
    '00488b45104889842400010000498b8424301d00004889442450498b8424381d0000450fb78c24d01c00004889442458496346184869c068010000488d84078c0100008b08c7'
    '00ffffffff410fb69424701c0000488b442418894c243c418b76184889e9524489ca48057026b80066c1ea0383e201524489ca66c1ea0283e201524489ca4183e10166c1ea04'
    '83e2015231d24c8b442450ffd04c8b54244089c64883c42085c0786e4883ec084d89d1418b9424581c000041b8ff010000488d4c2458488b44242051b9ffffffff514805602b'
    'b800b9ffffffff6a00488b7c243089742440ffd04883c4208b742420e932fdffff4881ea0000070b4881faffff13000f8786fdffffe954fdffffb8ffffffffe977fdffff4963'
    '4618488b4c24108b7c243c488b5c24484869c068010000488d84018c010000893841c7461004000000e9fcfcffff41c7461004000000488b4c2410488b5c2448e9e5fcffffb9'
    '03000000b803000000e9e2fbffff')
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
    if what != 'look' and not (what.isdigit() and int(what) < MOST):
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
