/* SPDX-License-Identifier: GPL-2.0-or-later */
/* ship.c - flying your ship, inside the running game (build 56578), called once per simulation tick just before the game updates its
 * players (the call at 0x74C092). It touches the local player's own Guardian and one ship object it made itself, and nothing while the
 * helper's `on` is 0. Handles are looked up again on every tick and checked the way the game checks them.
 *
 *   on foot, Ghost out, button held   -> fly
 *   flying, button held               -> down to the ground near there; without ground to stand on it goes on flying
 *   the helper is gone, or `on` is 0  -> the same landing, else back to where the flight began
 *
 * Moving the Guardian: his transform (+0xC0, +0xE0) and his rigid body (+0x1C0, velocity +0x230) go together, as in lab/explorer's fly.c.
 * Walls and ground: the game's own ray query 0x20FAE0 (as in lab/crucible-bots/bodylab/actions.py), so the flight stays inside the world.
 */
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32; typedef unsigned long long u64; typedef int i32; typedef long long i64;

struct block {
    u64 magic;                 /* 00 "D1SHIPFL" */
    u32 ticks, state;          /* 08 out: ticks seen; NOBODY, FOOT, GHOST (out: the prompt), FLY, OTHER (on a sparrow, carried) */
    u32 on, button;            /* 10 in: 1 = the mod is on here; the button's bit in the action flags */
    u32 need, held;            /* 18 in: ticks to hold; 20 - for how many it is held now */
    float speed, turn;         /* 20 in: metres per tick at full stick; how fast the speed follows the stick, 0..1 per tick */
    float ahead, below;        /* 28 in: where the ship is seen: metres in front of you and below your eyes */
    float gap, rise;           /* 30 in: metres kept from walls; metres to climb when it starts */
    u32 beat, idle;            /* 38 in: the helper sets it to 1 again and again; 3C ticks since then */
    u32 ship_def, ship;        /* 40 in: the ship object's definition, 0 = none; 44 out: the object, 0 = none, NONE = the game would not make it */
    u32 flights, refused;      /* 48 out: flights begun; landings refused for want of ground */
    float at[4];               /* 50 where he is held (the feet) */
    float home[4];             /* 60 where the flight began */
    float v[4];                /* 70 metres per tick now */
    float climbed, roll;       /* 80 */
    u32 armed, unit;           /* 88 the button was let go since the last change; whose flight that is */
    u32 flags; float forward;  /* 90 out: the buttons and the stick, for finding out which bit is which */
    float left; u32 key;       /* 98; 9C in: 1 = the helper sees the button's key down on the keyboard */
    u32 saw, controls;         /* A0 out: every action flag and every control (a bit each) seen since the Ghost came out, for finding out what gets through */
    u32 begun, since;          /* A8 this press began with the Ghost out; ticks since the Ghost was out */
    u32 place, spared;         /* B0 his place in the world; B4 out: how many kill zones let him pass while he flew */
    u32 calmed;                /* B8 out: ticks on which the "Turn back" countdown was running or about to, and was put back */
    u32 lived, killer;         /* BC out: how many times the world's own sudden death (0x2400E0) let him live; C0: from where in the game the last one came */
};
enum { NOBODY, FOOT, GHOST, FLY, OTHER };

#define AT(t, p) (*(t *)(p))
#define NONE 0xFFFFFFFFu
#define QUIET 300u             /* ticks without the helper after which a flight ends by itself */
#define JUMP 0x10u
#define CONTROLS 0x273EFE0     /* the game's own list of the player's controls, 21 of 20 bytes: how long it is held, for how many frames */
#define FILTER 0x20000080u     /* what stops a look also stops the ship */

struct query { float from[4], to[4]; u32 plain, filter, ignore, pad; } __attribute__((aligned(16)));
struct result { float point[4], normal[4]; u8 rest[0x100]; } __attribute__((aligned(16)));
typedef u8 (*ray_fn)(struct query *, struct result *);

static inline float root(float x) { return __builtin_sqrtf(x > 0 ? x : 0); }
static inline float size(const float *v) { return root(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }
static inline float unit_range(float x) { return x > -1.01f && x < 1.01f ? x : 0; }

static inline int sane(const float *v)
{
    for (int i = 0; i < 3; i++) if (!(v[i] > -100000.0f && v[i] < 100000.0f)) return 0;
    return 1;
}

/* the game's object table: handle -> object, or 0 when the handle is not the one that lives there */
static inline u8 *object(u8 *base, u32 h)
{
    u8 *table = base + 0x26897F0, *entries = AT(u8 *, table + 8), *e, *o;
    if (h == 0 || h == NONE || !entries || AT(u32, table + 0x10) != 32) return 0;
    e = entries + (h & 0x1FFF) * 32;
    o = e - ((u64)(i64)AT(i32, table + 0x28) & AT(u64, e + 8));
    return o && AT(u32, o + 0x24) == h ? o : 0;
}

/* A record in the pools at 0x1A238A0, found the way 0x742820 and 0x7420F0 do it. */
static u8 *record(u8 *base, u32 h)
{
    u32 n = (u32)((i32)h >> 13);
    u8 *pools, *pool, *o;
    if (h == 0 || h == NONE || !(pools = AT(u8 *, base + 0x1A238A0)) || !(pools = AT(u8 *, pools))) return 0;
    pool = pools + (u64)(((n >> 18) | 0x3FF) & n) * 64;
    if (!(o = AT(u8 *, pool + 0x10))) return 0;
    o += (u64)(h & 0x1FFF) * AT(u32, pool + 0x30);
    return o - ((u64)(i64)AT(i32, pool + 0x34) & AT(u64, o + 8));
}

/* What the game keeps of the Guardian's own (his Ghost, his vehicle ...) is another record than the object that stands in the world: the
 * player's +0x2708 names it. */
static u8 *character(u8 *base, u8 *player)
{
    u32 h = AT(u32, player + 0x2708);
    u8 *o = record(base, h);
    return o && AT(u32, o + 0x24) == h ? o : 0;
}

/* "Turn back": a record on the Guardian counts (0x230650) while he is in a zone that says so (+0xAF), or has for some ticks (+0xAC) been outside
 * all the volumes one may play in; at the end of the count (+0x54 of +0xA8 ticks) the game kills him. In flight it never gets that far. What
 * is already counted goes down to its last tick and no further: with that one the game takes its warning off the screen itself. */
static void calm(struct block *b, u8 *base)
{
    u8 *r = record(base, ((u32 (*)(u32))(base + 0x100E2E0))(b->place));
    if (!r || AT(u32, r + 0x2C) != b->place) return;
    if (r[0xAF] || AT(i32, r + 0x54) > 0) b->calmed++;
    r[0xAF] = 0; AT(u16, r + 0xAC) = 0;
    if (AT(i32, r + 0x54) > 1) AT(i32, r + 0x54) = 1;
}

/* Is it pressed? From the action, or from the list of controls: the action may leave a button out
 * while the Ghost is. */
static int down(u8 *base, u32 flags, u32 button)
{
    const u8 *c = base + CONTROLS + 0x14 * (button == JUMP ? 10 : 11);
    return (flags & button) != 0 || AT(const u16, c) != 0 || c[2] != 0;
}

/* What stands in the world: its place, by the handle the makers of things give back (0x32DBF0); 0 when that one is gone. */
static u8 *standing(u8 *base, u32 h)
{
    u8 *all = AT(u8 *, base + 0x2692228), *t;
    if (!all || h == 0 || h == NONE) return 0;
    t = all + (u64)(h & 0x1FFF) * AT(u32, base + 0x2692230);
    return AT(u32, t + 0xC) == h ? t : 0;
}

/* Is there something on the way from a to b? Then where, and which way it faces. */
static int hit(u8 *base, u32 ignore, const float *a, const float *b, float *point, float *normal)
{
    struct query q; struct result r;
    for (int i = 0; i < 3; i++) { q.from[i] = a[i]; q.to[i] = b[i]; }
    q.from[3] = q.to[3] = 1.0f; q.plain = 1; q.filter = FILTER; q.ignore = ignore; q.pad = 0;
    for (u32 i = 0; i < sizeof r / 8; i++) ((u64 *)&r)[i] = 0;
    if (!((ray_fn)(base + 0x20FAE0))(&q, &r) || !sane(r.point)) return 0;
    for (int i = 0; i < 3; i++) { point[i] = r.point[i]; normal[i] = r.normal[i]; }
    return 1;
}

/* One step of the flight: up to a wall, then once along it. */
static void go(struct block *b, u8 *base, u32 ignore, float *step)
{
    for (int turn = 0; turn < 2; turn++) {
        float n = size(step), to[3], p[3], f[3], room, into;
        if (n < 0.0001f) return;
        for (int i = 0; i < 3; i++) to[i] = b->at[i] + step[i] / n * (n + b->gap);
        if (!hit(base, ignore, b->at, to, p, f)) { for (int i = 0; i < 3; i++) b->at[i] += step[i]; return; }
        for (int i = 0; i < 3; i++) to[i] = p[i] - b->at[i];
        room = size(to) - b->gap;
        if (room > n) room = n;
        if (room > 0) for (int i = 0; i < 3; i++) { b->at[i] += step[i] / n * room; step[i] -= step[i] / n * room; }
        into = step[0] * f[0] + step[1] * f[1] + step[2] * f[2];
        if (into < 0) for (int i = 0; i < 3; i++) { step[i] -= into * f[i]; b->v[i] *= 0.9f; }
        else return;
    }
}

/* Would he die there, at once or after "Turn back"? The game's own question before it lets anybody come back to life at a spot (0x415170). */
static int deadly(u8 *base, const float *p)
{
    float at[4] __attribute__((aligned(16))) = {p[0], p[1], p[2] + 0.1f, 1}, above[4] __attribute__((aligned(16))) = {p[0], p[1], p[2] + 1.5f, 1};
    return ((u8 (*)(float *, float *))(base + 0x113FB0))(above, at);
}

/* Ground to stand on under the ship or near there: not steep, with room for a Guardian, in no kill zone. Nearest first. */
static int ground(struct block *b, u8 *base, u32 ignore, float *spot)
{
    static const signed char way[8][2] = {{5, 0}, {0, 5}, {-5, 0}, {0, -5}, {4, 4}, {-4, 4}, {4, -4}, {-4, -4}};
    for (int k = 0; k < 25; k++) {
        float out = k == 0 ? 0 : k < 9 ? 0.4f : k < 17 ? 1.0f : 2.0f;       /* 2, 5 and 10 metres */
        float from[3] = {b->at[0], b->at[1], b->at[2] + 1.0f}, to[3], p[3], f[3], up[3], q[3], g[3];
        if (k) {
            to[0] = from[0] + way[(k - 1) & 7][0] * out; to[1] = from[1] + way[(k - 1) & 7][1] * out; to[2] = from[2];
            if (hit(base, ignore, from, to, p, f)) continue;                /* behind a wall */
            from[0] = to[0]; from[1] = to[1];
        }
        to[0] = from[0]; to[1] = from[1]; to[2] = from[2] - 400.0f;
        if (!hit(base, ignore, from, to, p, f) || f[2] < 0.75f) continue;
        for (int i = 0; i < 2; i++) up[i] = q[i] = p[i];
        up[2] = p[2] + 0.2f; q[2] = p[2] + 2.4f;
        if (from[2] < q[2]) { if (hit(base, ignore, up, q, from, g)) continue; }
        if (deadly(base, p)) continue;
        spot[0] = p[0]; spot[1] = p[1]; spot[2] = p[2] + 0.15f;
        return 1;
    }
    return 0;
}

/* Which way the ship points: yaw and pitch from the look, a little roll into a turn. No trigonometry library in here: half angles by roots. */
static void face(const float *look, float roll, float *q)
{
    float flat = root(look[0] * look[0] + look[1] * look[1]), cy, sp, a, b, c, d, e, f;
    cy = flat > 0.001f ? look[0] / flat : 1.0f; sp = look[2] > 1 ? 1 : look[2] < -1 ? -1 : look[2];
    a = root((1 + cy) * 0.5f); b = root((1 - cy) * 0.5f); if (look[1] < 0) b = -b;                 /* about z */
    c = root((1 + root(1 - sp * sp)) * 0.5f); d = -sp / (2 * c);                                   /* about y: nose up is negative */
    f = roll * 0.5f; e = root(1 - f * f);                                                          /* about x */
    {   /* z * y * x */
        float w = a * c, x = -b * d, y = a * d, z = b * c;
        q[0] = w * f + x * e; q[1] = y * e + z * f; q[2] = z * e - y * f; q[3] = w * e - x * f;
    }
}

static void place(struct block *b, const float *eye, const float *look, float *rot, float *pos)
{
    face(look, b->roll, rot);
    for (int i = 0; i < 3; i++) pos[i] = eye[i] + look[i] * b->ahead;
    pos[2] -= b->below; pos[3] = 1.0f;
}

/* Your ship, the way the game's own "gear" objects are made (0x4E5B50, kind 2) and dressed (0x4EE350). The definition has to be loaded where
 * you are; if it is not, the game says no and you fly without seeing one. */
static u32 make(struct block *b, u8 *base, u8 *unit, const float *rot, const float *pos)
{
    u8 desc[0x900] __attribute__((aligned(32))); float where[8] __attribute__((aligned(32))); u8 *p, *gear; u32 h;
    u32 tag = b->ship_def;
    for (u32 i = 0; i < sizeof desc / 8; i++) ((volatile u64 *)desc)[i] = 0;
    AT(u32, desc + 0x10) = NONE; AT(u64, desc + 0x18) = 0x800; AT(u64, desc + 0x20) = 0x10;
    if (!((u8 (*)(u8 *, u32))(base + 0x308CA0))(desc, tag)) return NONE;
    p = ((u8 *(*)(u8 *))(base + 0x100FD30))(desc);
    if (!p) return NONE;
    for (int i = 0; i < 4; i++) { where[i] = rot[i]; where[4 + i] = pos[i]; }
    p[0x78] |= 0x69; AT(u32, p + 0x44) = AT(u32, unit + 0x2C);
    ((void (*)(u8 *, float *))(base + 0x308960))(p, where);
    AT(float, p + 0x6C) = 500.0f;
    h = ((u32 (*)(u8 *))(base + 0x32DBF0))(p);
    if (h == NONE || h == 0) return NONE;
    gear = AT(u8 *, base + 0x26AFEF0);
    if (gear) ((void (*)(u8 *, u32))(base + 0x4EE350))(gear, h);
    return h;
}

static void unmake(struct block *b, u8 *base)
{
    if (standing(base, b->ship)) ((void (*)(u32))(base + 0x32E340))(b->ship);
    b->ship = 0;
}

__attribute__((used, noinline, section(".text.tick"))) void tick(struct block *b, u8 *base, u8 *update)
{
    u8 *pool = AT(u8 *, base + 0x273EA80), *player, *unit, *T, *pe, *ents, *bodies, *rb, *self;
    u32 uh, th, ignore, pressed, ghost; i32 idx;
    b->ticks++;
    if (b->beat) { b->beat = 0; b->idle = 0; } else if (b->idle < QUIET) b->idle++;
    if (!pool || !(player = AT(u8 *, pool + 8))) goto nobody;
    uh = AT(u32, player + 0x644);
    if (!(unit = object(base, uh)) || !(T = standing(base, AT(u32, unit + 0x2C))) || !(bodies = AT(u8 *, base + 0x2647B88))) goto nobody;
    th = AT(u32, unit + 0x2C);
    if (!(pe = object(base, AT(u32, bodies + (u64)(th & 0x1FFF) * 4))) || AT(u32, pe + 0x2C) != th || pe[0x220]) goto nobody;
    ents = AT(u8 *, pe + 0x180); idx = AT(i32, pe + 0x1F0);
    if (!ents || idx < 0 || idx >= AT(i32, pe + 0x188) || !(rb = AT(u8 *, ents + 0x20 + (u64)idx * 0x40))) goto nobody;
    {
        float *here = (float *)(T + 0xC0), *world = (float *)(T + 0xE0), *body = (float *)(rb + 0x1C0), *speed = (float *)(rb + 0x230);
        const float *look = (const float *)(unit + 0x150);
        float d[3], spot[3]; int wanted, stop;
        if (!sane(world) || !sane(body) || !sane(look)) goto nobody;
        b->flags = AT(u32, update + 0x24); b->forward = unit_range(AT(float, update + 0x40)); b->left = unit_range(AT(float, update + 0x44));
        ignore = 0x02FFF000u | (AT(u32, pe + 0x1F4) & 0xFFF);
        if (b->state == FLY && b->unit != uh) { unmake(b, base); b->state = NOBODY; }       /* he died and came back: that flight is over */
        b->unit = uh; b->place = th;
        for (int i = 0; i < 3; i++) d[i] = here[i] - world[i];
        if (size(d) > 0.05f) { unmake(b, base); b->state = OTHER; b->held = 0; return; }        /* he hangs on something else: hands off */
        self = character(base, player);
        ghost = self ? AT(u32, self + 0x140C) : NONE;           /* the tick his Ghost came out, -1 while it is away */
        ghost = ghost != 0 && ghost != NONE;
        stop = b->on != 1 || b->idle >= QUIET;
        pressed = b->key == 1 || down(base, b->flags, b->button);
        if (ghost && b->since) b->saw = b->controls = 0;
        b->since = ghost ? 0 : b->since < 1000 ? b->since + 1 : b->since;
        if (b->since < 60) {
            b->saw |= b->flags;
            for (u32 i = 0; i < 21; i++) if (AT(u16, base + CONTROLS + 0x14 * i) || base[CONTROLS + 0x14 * i + 2]) b->controls |= 1u << i;
        }
        /* The button may be the one that puts the Ghost away: a press that began while he was out, or just after, goes on counting. */
        if (!pressed) { b->held = b->begun = 0; b->armed = 1; }
        else if (b->armed && (b->state == FLY || ((b->begun || b->since < 10) && !stop))) { b->held++; b->begun = 1; }
        else b->held = 0;
        wanted = b->need && b->held >= b->need;
        if (wanted) { b->held = 0; b->armed = 0; }

        if (b->state != FLY) {
            b->state = ghost && !stop ? GHOST : FOOT;
            if (!wanted || stop) return;
            for (int i = 0; i < 3; i++) { b->at[i] = b->home[i] = world[i]; b->v[i] = 0; }
            b->climbed = b->roll = 0; b->state = FLY; b->flights++;
        } else if (wanted || stop) {
            if (!ground(b, base, ignore, spot)) {
                b->refused++;
                if (!stop) goto fly;
                for (int i = 0; i < 3; i++) spot[i] = b->home[i];
            }
            for (int i = 0; i < 3; i++) b->at[i] = spot[i];
            b->state = FOOT;
            goto put;
        }
    fly:
        calm(b, base);
        {
            float flat = root(look[0] * look[0] + look[1] * look[1]), want[3], step[3], most = b->speed > 0 && b->speed < 20 ? b->speed : 0;
            float ease = b->turn > 0 && b->turn <= 1 ? b->turn : 1, n;
            if (flat < 0.001f) flat = 0.001f;
            if (pressed) { most = 0; ease = ease * 2 < 1 ? ease * 2 : 1; }          /* about to land: slow down over the place */
            want[0] = look[0] * b->forward - look[1] / flat * b->left * 0.5f;
            want[1] = look[1] * b->forward + look[0] / flat * b->left * 0.5f;
            want[2] = look[2] * b->forward + (down(base, b->flags, JUMP) ? 0.5f : 0);
            n = size(want); n = n > 1 ? 1 / n : 1;
            for (int i = 0; i < 3; i++) { b->v[i] += (want[i] * n * most - b->v[i]) * ease; step[i] = b->v[i]; }
            if (b->climbed < b->rise) { float c = b->rise * 0.03f; step[2] += c; b->climbed += c; }
            b->roll += (-b->left * 0.5f - b->roll) * 0.05f;
            go(b, base, ignore, step);
        }
        if (b->ship_def && b->ship != NONE) {
            float rot[4], pos[4], eye[3] = {b->at[0], b->at[1], b->at[2] + 1.6f}; u8 *S;
            place(b, eye, look, rot, pos);
            if (!b->ship) b->ship = make(b, base, unit, rot, pos);
            else if (!(S = standing(base, b->ship))) b->ship = 0;          /* the game took it away (another area): a new one with the next tick */
            else for (int i = 0; i < 4; i++) {
                if (i < 3) AT(float, S + 0xC0 + 4 * i) = AT(float, S + 0xE0 + 4 * i) = pos[i];
                AT(float, S + 0xB0 + 4 * i) = AT(float, S + 0xD0 + 4 * i) = rot[i];
            }
        }
    put:
        if (sane(b->at)) for (int i = 0; i < 3; i++) {
            float m = b->at[i] - world[i];
            here[i] += m; world[i] += m; body[i] += m; speed[i] = 0;
        }
        if (b->state != FLY) unmake(b, base);
        if (b->state != FLY) b->ship = 0;
    }
    return;
nobody:
    unmake(b, base);
    b->state = NOBODY; b->held = 0; b->armed = 0; b->since = 1000;
}

/* The game says that `who` has come into a kill zone (0x113B10; the zone's +0x30 says at once or after "Turn back"). Is it him, in flight? */
__attribute__((used, noinline)) int passes(struct block *b, u8 *base, u32 who)
{
    if (b->state != FLY) return 0;
    if (((u32 (*)(void *))(base + 0x71F60))(((void *(*)(u32))(base + 0x3283F0))(who)) != b->place) return 0;
    b->spared++;
    return 1;
}

/* "Kill what stands at `who`", the way the world does it (0x2400E0 with 1): at the end of "Turn back", and at once (0x230814) where the edge of the
 * play area pushes harder than anybody could stand. Not him, in flight. Weapons and enemies do not come this way. */
__attribute__((used, noinline)) int lives(struct block *b, u8 *base, u32 who, u8 *from)
{
    if (b->state != FLY || who != b->place) return 0;
    b->lived++; b->killer = (u32)(from - base);
    return 1;
}

/* The entry the game's call lands on: everything the call carries is kept, then the call goes on to where it went before. */
__asm__(
    ".section .text.entry,\"ax\"\n"
    ".globl entry\n"
    "entry:\n"
    "  push %rbp\n  mov %rsp,%rbp\n"
    "  push %rax\n  push %rdi\n  push %rsi\n  push %rdx\n  push %rcx\n  push %r8\n  push %r9\n  push %r10\n  push %r11\n"
    "  sub $0x110,%rsp\n  and $-32,%rsp\n"
    "  vmovups %ymm0,0x00(%rsp)\n  vmovups %ymm1,0x20(%rsp)\n  vmovups %ymm2,0x40(%rsp)\n  vmovups %ymm3,0x60(%rsp)\n"
    "  vmovups %ymm4,0x80(%rsp)\n  vmovups %ymm5,0xa0(%rsp)\n  vmovups %ymm6,0xc0(%rsp)\n  vmovups %ymm7,0xe0(%rsp)\n"
    "  mov %rdi,%rdx\n  mov the_block(%rip),%rdi\n  mov the_base(%rip),%rsi\n"
    "  call tick\n"
    "  vmovups 0x00(%rsp),%ymm0\n  vmovups 0x20(%rsp),%ymm1\n  vmovups 0x40(%rsp),%ymm2\n  vmovups 0x60(%rsp),%ymm3\n"
    "  vmovups 0x80(%rsp),%ymm4\n  vmovups 0xa0(%rsp),%ymm5\n  vmovups 0xc0(%rsp),%ymm6\n  vmovups 0xe0(%rsp),%ymm7\n"
    "  lea -0x48(%rbp),%rsp\n"
    "  pop %r11\n  pop %r10\n  pop %r9\n  pop %r8\n  pop %rcx\n  pop %rdx\n  pop %rsi\n  pop %rdi\n  pop %rax\n  pop %rbp\n"
    "  jmp *the_next(%rip)\n"
    "  .balign 8\nthe_block: .quad 0x1111111111111111\nthe_base:  .quad 0x2222222222222222\nthe_next:  .quad 0x3333333333333333\n"
    "the_rest:  .quad 0x4444444444444444\n.quad guard-entry\n.quad death-entry\n"
    /* 0x113B10 jumps here instead of doing its first three instructions */
    "guard:\n  push %rdi\n  push %rsi\n  sub $8,%rsp\n  mov %esi,%edx\n  mov the_block(%rip),%rdi\n  mov the_base(%rip),%rsi\n  call passes\n"
    "  add $8,%rsp\n  pop %rsi\n  pop %rdi\n  test %eax,%eax\n  je 1f\n  mov $1,%al\n  ret\n"
    "1:  push %rbp\n  mov %rsp,%rbp\n  push %r15\n  jmp *the_rest(%rip)\n"
    /* and 0x2400E0 here, instead of its first three */
    "death:\n  cmp $1,%esi\n  jne 2f\n  push %rdi\n  push %rsi\n  mov 16(%rsp),%rcx\n  sub $8,%rsp\n  mov %edi,%edx\n  mov the_block(%rip),%rdi\n"
    "  mov the_base(%rip),%rsi\n  call lives\n  add $8,%rsp\n  pop %rsi\n  pop %rdi\n  test %eax,%eax\n  je 2f\n  ret\n"
    "2:  mov %esi,%edx\n  mov %edi,%ecx\n  mov the_base(%rip),%r11\n  lea 0x264C798(%r11),%rax\n  add $0x2400EB,%r11\n  jmp *%r11\n"
);
