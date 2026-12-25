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

SEAT, SEAT_CODE = 0xB74C0F, bytes.fromhex('8bb488ac070000')  # mov esi, [rax+rcx*4+0x7AC]: the player this console's seat names
TRAMP = 0x18D4740                                            # code padding behind the guards' (guardcac.py has 0x18D4700)
ADD, OUT, LOOK, MOST = 1, 2, 3, 20
WHY = {0: 'done', 1: 'there is no session: load into an activity first', 2: 'another console holds the session: run this on the PC of whoever does',
       3: 'you are not in the activity yet', 4: 'the activity is full'}
# together.c, compiled as it says; my_player at 0, together at ENTRY.
CODE = bytes.fromhex(
    '8b97541c000031c04881c75c1c0000eb160f1f800000000083c0014881c7e800000083f81474380fa3c273ec8b4f0839ce75e5488b0f6683f9017404c30f1f004881e9000007'
    '0b4881f9ffff130077ec83c0014881c7e800000083f81475c8b8ffffffffc366662e0f1f8400000000004157415641554154554889f5534881ec280100004c8b06498b901815'
    '80024885d2743a48638280b1050083f8ff742e4869c0588201004c89442408488d8402882a0100488b38498d8030f17500ffd04c8b4424084885c00f852f02000031d2c7451c'
    'ffffffff660f76c04c8d6570488d453048c74514ffffffff0f1145200f11004883c0200f1140f04c39e075f04885d20f8401020000448b920c5d0000488d9a641c00004c8db2'
    '541c00004889de448955188b82541c000089451431c08bba541c0000eb1d662e0f1f84000000000083c0014881c6e800000083f8140f84df0100000fa3c773e88b0e4139ca75'
    'e1488b4ef86683f9010f84ac01000089451cc74510000000008bb22886000083fe057f1fba02000000b8020000008955104881c4280100005b5d415c415d415e415fc38bb228'
    '8600004183fa1377d583fe097fd083f8ff0f84990300004c63e8488d825c1c00004c894424184531ff4d69ede80000004889442408498d80402ab8004889442428488d442460'
    'c7442438000000004901d548895424104c89ef48894424304c29e848f7df48895c24484889c348897c24400f1f00498b3c24418b1631f6488b442408662e0f1f840000000000'
    '0fa3f2730c488b084839cf0f84ff00000083c6014805e800000083fe1475e14885ffbeffffffff0f94c2837d08010f841c010000428974bd204983c7014983c4184983ff1475'
    'a1488b5c2448488b54241031c00f1f440000418b0e0fa3c1732048630b3b4d1875184869c968010000488d8c0a8c01000089010f1f800000000083c0014881c3e800000083f8'
    '1475c98b4c2438488d82245d00004881c22462000085c974190f1f00c700ffffffff4883e880c740c0ffffffff4839c275ea418b068945148b4510e993feffff488d90200600'
    '00e9c7fdffffc7451001000000b801000000e976feffff4881e90000070b4881f9ffff13000f8740feffffe90efeffffb8ffffffffe931feffff0f1f40008b45084885ff0f94'
    'c283f801743283f8030f94c008d00f8508ffffff83feff0f84fffeffff488b7c2410488b442428ffd0c744243801000000e9ebfeffff6690443b7d0c7207b801000000ebc183'
    'feff0f85cefeffff84d20f85c6feffff418b063dffff0f000f8463010000498d85a01c0000498d8dd01c0000660f1f440000488b104889940360e3ffff4883c0084839c875ec'
    '488b7c24404c8d942490000000498d85781c0000498db5081d0000498d0c3a0f1f4400000fb61088940188e3ffff4883c0014839c675ed498b442408488b7c24104c89542420'
    '48898424f8000000498b4424104889842400010000498b85301d00004889442450498b85381d0000450fb78dd01c00004889442458486345184869c068010000488d84078c01'
    '00008b08c700ffffffff410fb695701c0000488b442418894c243c8b75184c89e1524489ca48057026b80066c1ea0383e201524489ca66c1ea0283e201524489ca4183e10166'
    'c1ea0483e2015231d24c8b442450ffd04c8b54244089c64883c42085c078604883ec08bfffffffff418b95581c00004d89d1488d4c2458488b44242041b8ff01000051b9ffff'
    'ffff574805602bb8006a00488b7c243089742440ffd04883c4208b742420e955fdffffc7451004000000488b5c2448488b542410e95cfdffff48634518488b5424108b7c243c'
    '488b5c24484869c068010000488d84028c0100008938c7451004000000e92dfdffffba03000000b803000000e929fcffff')
ENTRY = 0x70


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


def seat_cave(my_player):
    """In place of SEAT_CODE: esi = my_player(the session's list, this console), everything else as it was. rbx is the session."""
    keep = b'\x50\x51\x52\x57\x41\x50\x41\x51\x41\x52\x41\x53'                          # push rax rcx rdx rdi r8 r9 r10 r11
    back = b'\x41\x5b\x41\x5a\x41\x59\x41\x58\x5f\x5a\x59\x58'
    return (b'\x55\x48\x89\xe5' + keep + b'\x48\x83\xe4\xf0'                             # push rbp; mov rbp, rsp; ..; and rsp, -16
            + b'\x48\x8d\xbb\x20\x06\x00\x00' + b'\x8b\xb3\x2c\x63\x00\x00'              # lea rdi, [rbx+0x620]; mov esi, [rbx+0x632C]
            + b'\x48\xb8' + struct.pack('<Q', my_player) + b'\xff\xd0' + b'\x89\xc6'     # call; mov esi, eax
            + b'\x48\x8d\x65\xc0' + back + b'\x5d\xc3')                                  # lea rsp, [rbp-0x40]; ..; pop rbp; ret


class Together:
    def __init__(self, game, say=print):
        self.game, self.say, self.p, self.base = game, say, game.p, game.base
        self.code = self._installed() or self._install()

    def _installed(self):
        """Our code from an earlier call in this game: the seat goes through the padding to its cave."""
        if self.p.read(self.base + SEAT, 5) != b'\xe8' + struct.pack('<i', TRAMP - (SEAT + 5)):
            return 0
        jump = self.p.read(self.base + TRAMP, 14)
        code = struct.unpack('<Q', jump[6:])[0] - 0x800
        return code if self.p.read(code, len(CODE)) == CODE else 0

    def _install(self):
        p, base = self.p, self.base
        was, pad = p.read(base + SEAT, len(SEAT_CODE)), p.read(base + TRAMP, 14)
        if was != SEAT_CODE or any(pad):
            raise OSError(f'the game\'s code at {SEAT:#x} is not as expected ({was.hex()}, {pad.hex()}); nothing changed')
        code = p.alloc(0x1000, code=True)
        if not code:
            raise OSError('no memory in the game')
        p.write(code, CODE)
        p.write(code + 0x800, seat_cave(code))
        patch = self.game.g['patch_code']
        patch(p, base + TRAMP, b'\xff\x25\x00\x00\x00\x00' + struct.pack('<Q', code + 0x800))
        patch(p, base + SEAT, b'\xe8' + struct.pack('<i', TRAMP - (SEAT + 5)) + b'\x66\x90')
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


def tell_host(control, count):
    with open(control, 'a', encoding='utf-8') as f:
        f.write(f'fireteam-bots {count}\n')


def bodies(game, indices):
    """{player index: has a body} of those players."""
    there = {r['i']: r for r in phantom.players(game)['players']}
    return {i: i in there and there[i]['active'] and there[i]['unit_644'] not in (0, 0xFFFFFFFF) for i in indices}


def play_along(game, control, count, say=print, wait=45.0):
    """`count` bots in the fireteam. Returns their player indices, with bodies as far as they came within `wait` seconds."""
    t = Together(game, say)
    now = t.ask(LOOK)
    if now['why']:
        raise OSError(WHY.get(now['why'], now['why']))
    tell_host(control, count)
    time.sleep(3)                                        # the games are told of the new members first
    got = t.ask(ADD if count else OUT, count)
    say(f"{len(got['bots'])} bots on the session's list (players {got['players']:#b}, you are {got['me']}): {WHY.get(got['why'], got['why'])}")
    end = time.time() + wait
    while got['bots'] and time.time() < end and not all(bodies(game, got['bots']).values()):
        time.sleep(1)
    if got['bots']:
        say('in the world: ' + ', '.join(f'{i}: {"yes" if b else "not yet"}' for i, b in bodies(game, got['bots']).items()))
    return got['bots']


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
