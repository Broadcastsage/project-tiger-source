# SPDX-FileCopyrightText: Copyright 2026 Destiny 1 Preservation Project
# SPDX-License-Identifier: GPL-2.0-or-later
#
# es\strike_starfish\strike_starfish\enc_refinery_starfish.es
#
# The refinery: the encounter of phase01 and phase02, in the bundle enc_refinery_starfish (slice
# set 104). The playfight (two Fallen and two Hive squads), the trash (four squads at the first
# volume and three at the second) and the objective's rounds (fifteen Fallen squads in three
# rounds with a captain major, four Hive squads and five suppressor squads). Every squad also
# exists as an _althive variant (the same fight with the Hive standing in): which a run gets is
# not in the rows, and the variants are not written. Authored from the row names; the order, and
# which squads belong to which phase, are ours (the number in a name is the round). Not written:
# the laser webs, the ghost scan cage, the Hive objects and bone traps, the tendril clouds, the
# six seraph turrets, the doors (devices), the ammo drops, the AI objectives and the squad groups
# (the rows list no children).

@activity_bundle("enc_refinery_starfish")
bool trash_done = false
bool playfight_done = false
bool objective_done = false
squad_member sq_objective_fallen03c__captain_major
# 17 Dec 04:30 (2014 Devil's Lair, from your playthrough: the big Fallen/Hive room SEALS you in, the Ghost says so,
# you deploy your Ghost, fight the waves, then it UNSEALS and you go on to the tank). These are the 2014 rows: the
# Fallen laser webs (the seal) and the ghost scan cage. Which web blocks which way is not known: all go up and down together.
object o_laserweb01
object o_laserweb02
object o_laserweb03
object o_laserweb_pusher01
object o_laserweb_nutblock0101
object o_laserweb_nutblock0102
object o_laserweb_nutblock0201
object o_laserweb_nutblock0202
object o_laserweb_nutblock0203
object o_laserweb_nutblock0301
object o_laserweb_nutblock0302
object o_laserweb_behavior0101
object o_laserweb_behavior0102
object o_laserweb_behavior0201
object o_laserweb_behavior0202
object o_laserweb_behavior0203
object o_laserweb_behavior0301
object o_laserweb_behavior0302
objective obj_refinery_trash
objective obj_refinery_playfight
objective obj_refinery_objective
strike_starfish_interact sp_placement_array
object o_ghost_scan_cage_orb
object o_ghost_scan_cage_cyln
int objective_wave = 0

squad sq_trash01_hive01
squad sq_trash01_hive02
squad sq_trash01_hive03
squad sq_trash01_fallen01
squad sq_trash02_fallen01
squad sq_trash02_fallen02
squad sq_trash02_fallen03
squad sq_playfight_fallen01
squad sq_playfight_fallen02
squad sq_playfight_hive01
squad sq_playfight_hive02
squad sq_objective_fallen01a
squad sq_objective_fallen01b
squad sq_objective_fallen01c
squad sq_objective_fallen01d
squad sq_objective_fallen01e
squad sq_objective_fallen02a
squad sq_objective_fallen02b
squad sq_objective_fallen02c
squad sq_objective_fallen02d
squad sq_objective_fallen02e
squad sq_objective_fallen03a
squad sq_objective_fallen03b
squad sq_objective_fallen03c
squad sq_objective_hive01
squad sq_objective_hive02
squad sq_objective_hive03
squad sq_objective_hive04
squad sq_objective_suppressors01
squad sq_objective_suppressors02
squad sq_objective_suppressors03
squad sq_objective_suppressors04
squad sq_objective_suppressors05
strike_starfish_squadwait cw_0
strike_starfish_squadwait cw_1
strike_starfish_squadwait cw_2
strike_starfish_squadwait cw_3
strike_starfish_squadwait cw_4
strike_starfish_squadwait cw_5
strike_starfish_squadwait cw_6
strike_starfish_squadwait cw_7
strike_starfish_squadwait cw_8
strike_starfish_squadwait cw_9
strike_starfish_squadwait cw_10
strike_starfish_squadwait cw_11
strike_starfish_squadwait cw_12
strike_starfish_squadwait cw_13
strike_starfish_squadwait cw_14
strike_starfish_squadwait cw_15
strike_starfish_squadwait cw_16
strike_starfish_squadwait cw_17
strike_starfish_squadwait cw_18
strike_starfish_squadwait cw_19
strike_starfish_squadwait cw_20
strike_starfish_squadwait cw_21
strike_starfish_squadwait cw_22
strike_starfish_squadwait cw_23
strike_starfish_squadwait cw_24
strike_starfish_squadwait cw_25
strike_starfish_squadwait cw_26
strike_starfish_squadwait cw_27
strike_starfish_squadwait cw_28
strike_starfish_squadwait cw_29
strike_starfish_squadwait cw_30
strike_starfish_squadwait cw_31
strike_starfish_squadwait cw_32

def arm_squad(sq):
    pass

# The wait on a squad (ours, see strike_starfish_squadwait.esu): a squad named in a squads_dead() list has a wait instance; any other squad keeps the plain count.
def carry_mark(sq):
    if sq == sq_trash01_hive01:
        cw_0.mark()
    if sq == sq_trash01_hive02:
        cw_1.mark()
    if sq == sq_trash01_hive03:
        cw_2.mark()
    if sq == sq_trash01_fallen01:
        cw_3.mark()
    if sq == sq_trash02_fallen01:
        cw_4.mark()
    if sq == sq_trash02_fallen02:
        cw_5.mark()
    if sq == sq_trash02_fallen03:
        cw_6.mark()
    if sq == sq_playfight_fallen01:
        cw_7.mark()
    if sq == sq_playfight_fallen02:
        cw_8.mark()
    if sq == sq_playfight_hive01:
        cw_9.mark()
    if sq == sq_playfight_hive02:
        cw_10.mark()
    if sq == sq_objective_fallen01a:
        cw_11.mark()
    if sq == sq_objective_fallen01b:
        cw_12.mark()
    if sq == sq_objective_fallen01c:
        cw_13.mark()
    if sq == sq_objective_fallen01d:
        cw_14.mark()
    if sq == sq_objective_fallen01e:
        cw_15.mark()
    if sq == sq_objective_fallen02a:
        cw_16.mark()
    if sq == sq_objective_fallen02b:
        cw_17.mark()
    if sq == sq_objective_fallen02c:
        cw_18.mark()
    if sq == sq_objective_fallen02d:
        cw_19.mark()
    if sq == sq_objective_fallen02e:
        cw_20.mark()
    if sq == sq_objective_fallen03a:
        cw_21.mark()
    if sq == sq_objective_fallen03b:
        cw_22.mark()
    if sq == sq_objective_fallen03c:
        cw_23.mark()
    if sq == sq_objective_hive01:
        cw_24.mark()
    if sq == sq_objective_hive02:
        cw_25.mark()
    if sq == sq_objective_hive03:
        cw_26.mark()
    if sq == sq_objective_hive04:
        cw_27.mark()
    if sq == sq_objective_suppressors01:
        cw_28.mark()
    if sq == sq_objective_suppressors02:
        cw_29.mark()
    if sq == sq_objective_suppressors03:
        cw_30.mark()
    if sq == sq_objective_suppressors04:
        cw_31.mark()
    if sq == sq_objective_suppressors05:
        cw_32.mark()
    pass

def squad_gone(sq):
    if sq == sq_trash01_hive01:
        return cw_0.gone(sq_trash01_hive01, "sq_trash01_hive01", false, "")
    if sq == sq_trash01_hive02:
        return cw_1.gone(sq_trash01_hive02, "sq_trash01_hive02", false, "")
    if sq == sq_trash01_hive03:
        return cw_2.gone(sq_trash01_hive03, "sq_trash01_hive03", false, "")
    if sq == sq_trash01_fallen01:
        return cw_3.gone(sq_trash01_fallen01, "sq_trash01_fallen01", false, "")
    if sq == sq_trash02_fallen01:
        return cw_4.gone(sq_trash02_fallen01, "sq_trash02_fallen01", false, "")
    if sq == sq_trash02_fallen02:
        return cw_5.gone(sq_trash02_fallen02, "sq_trash02_fallen02", false, "")
    if sq == sq_trash02_fallen03:
        return cw_6.gone(sq_trash02_fallen03, "sq_trash02_fallen03", false, "")
    if sq == sq_playfight_fallen01:
        return cw_7.gone(sq_playfight_fallen01, "sq_playfight_fallen01", false, "")
    if sq == sq_playfight_fallen02:
        return cw_8.gone(sq_playfight_fallen02, "sq_playfight_fallen02", false, "")
    if sq == sq_playfight_hive01:
        return cw_9.gone(sq_playfight_hive01, "sq_playfight_hive01", false, "")
    if sq == sq_playfight_hive02:
        return cw_10.gone(sq_playfight_hive02, "sq_playfight_hive02", false, "")
    if sq == sq_objective_fallen01a:
        return cw_11.gone(sq_objective_fallen01a, "sq_objective_fallen01a", false, "")
    if sq == sq_objective_fallen01b:
        return cw_12.gone(sq_objective_fallen01b, "sq_objective_fallen01b", false, "")
    if sq == sq_objective_fallen01c:
        return cw_13.gone(sq_objective_fallen01c, "sq_objective_fallen01c", false, "")
    if sq == sq_objective_fallen01d:
        return cw_14.gone(sq_objective_fallen01d, "sq_objective_fallen01d", false, "")
    if sq == sq_objective_fallen01e:
        return cw_15.gone(sq_objective_fallen01e, "sq_objective_fallen01e", false, "")
    if sq == sq_objective_fallen02a:
        return cw_16.gone(sq_objective_fallen02a, "sq_objective_fallen02a", false, "")
    if sq == sq_objective_fallen02b:
        return cw_17.gone(sq_objective_fallen02b, "sq_objective_fallen02b", false, "")
    if sq == sq_objective_fallen02c:
        return cw_18.gone(sq_objective_fallen02c, "sq_objective_fallen02c", false, "")
    if sq == sq_objective_fallen02d:
        return cw_19.gone(sq_objective_fallen02d, "sq_objective_fallen02d", false, "")
    if sq == sq_objective_fallen02e:
        return cw_20.gone(sq_objective_fallen02e, "sq_objective_fallen02e", false, "")
    if sq == sq_objective_fallen03a:
        return cw_21.gone(sq_objective_fallen03a, "sq_objective_fallen03a", false, "")
    if sq == sq_objective_fallen03b:
        return cw_22.gone(sq_objective_fallen03b, "sq_objective_fallen03b", false, "")
    if sq == sq_objective_fallen03c:
        return cw_23.gone(sq_objective_fallen03c, "sq_objective_fallen03c", false, "")
    if sq == sq_objective_hive01:
        return cw_24.gone(sq_objective_hive01, "sq_objective_hive01", false, "")
    if sq == sq_objective_hive02:
        return cw_25.gone(sq_objective_hive02, "sq_objective_hive02", false, "")
    if sq == sq_objective_hive03:
        return cw_26.gone(sq_objective_hive03, "sq_objective_hive03", false, "")
    if sq == sq_objective_hive04:
        return cw_27.gone(sq_objective_hive04, "sq_objective_hive04", false, "")
    if sq == sq_objective_suppressors01:
        return cw_28.gone(sq_objective_suppressors01, "sq_objective_suppressors01", false, "")
    if sq == sq_objective_suppressors02:
        return cw_29.gone(sq_objective_suppressors02, "sq_objective_suppressors02", false, "")
    if sq == sq_objective_suppressors03:
        return cw_30.gone(sq_objective_suppressors03, "sq_objective_suppressors03", false, "")
    if sq == sq_objective_suppressors04:
        return cw_31.gone(sq_objective_suppressors04, "sq_objective_suppressors04", false, "")
    if sq == sq_objective_suppressors05:
        return cw_32.gone(sq_objective_suppressors05, "sq_objective_suppressors05", false, "")
    return sq.alive_count() == 0

@startup()
script carry_clock():
    n = 0
    while true:
        sleep(1)
        held = false
        held = cw_0.observe(sq_trash01_hive01, "sq_trash01_hive01", false, "") or held
        held = cw_1.observe(sq_trash01_hive02, "sq_trash01_hive02", false, "") or held
        held = cw_2.observe(sq_trash01_hive03, "sq_trash01_hive03", false, "") or held
        held = cw_3.observe(sq_trash01_fallen01, "sq_trash01_fallen01", false, "") or held
        held = cw_4.observe(sq_trash02_fallen01, "sq_trash02_fallen01", false, "") or held
        held = cw_5.observe(sq_trash02_fallen02, "sq_trash02_fallen02", false, "") or held
        held = cw_6.observe(sq_trash02_fallen03, "sq_trash02_fallen03", false, "") or held
        held = cw_7.observe(sq_playfight_fallen01, "sq_playfight_fallen01", false, "") or held
        held = cw_8.observe(sq_playfight_fallen02, "sq_playfight_fallen02", false, "") or held
        held = cw_9.observe(sq_playfight_hive01, "sq_playfight_hive01", false, "") or held
        held = cw_10.observe(sq_playfight_hive02, "sq_playfight_hive02", false, "") or held
        held = cw_11.observe(sq_objective_fallen01a, "sq_objective_fallen01a", false, "") or held
        held = cw_12.observe(sq_objective_fallen01b, "sq_objective_fallen01b", false, "") or held
        held = cw_13.observe(sq_objective_fallen01c, "sq_objective_fallen01c", false, "") or held
        held = cw_14.observe(sq_objective_fallen01d, "sq_objective_fallen01d", false, "") or held
        held = cw_15.observe(sq_objective_fallen01e, "sq_objective_fallen01e", false, "") or held
        held = cw_16.observe(sq_objective_fallen02a, "sq_objective_fallen02a", false, "") or held
        held = cw_17.observe(sq_objective_fallen02b, "sq_objective_fallen02b", false, "") or held
        held = cw_18.observe(sq_objective_fallen02c, "sq_objective_fallen02c", false, "") or held
        held = cw_19.observe(sq_objective_fallen02d, "sq_objective_fallen02d", false, "") or held
        held = cw_20.observe(sq_objective_fallen02e, "sq_objective_fallen02e", false, "") or held
        held = cw_21.observe(sq_objective_fallen03a, "sq_objective_fallen03a", false, "") or held
        held = cw_22.observe(sq_objective_fallen03b, "sq_objective_fallen03b", false, "") or held
        held = cw_23.observe(sq_objective_fallen03c, "sq_objective_fallen03c", false, "") or held
        held = cw_24.observe(sq_objective_hive01, "sq_objective_hive01", false, "") or held
        held = cw_25.observe(sq_objective_hive02, "sq_objective_hive02", false, "") or held
        held = cw_26.observe(sq_objective_hive03, "sq_objective_hive03", false, "") or held
        held = cw_27.observe(sq_objective_hive04, "sq_objective_hive04", false, "") or held
        held = cw_28.observe(sq_objective_suppressors01, "sq_objective_suppressors01", false, "") or held
        held = cw_29.observe(sq_objective_suppressors02, "sq_objective_suppressors02", false, "") or held
        held = cw_30.observe(sq_objective_suppressors03, "sq_objective_suppressors03", false, "") or held
        held = cw_31.observe(sq_objective_suppressors04, "sq_objective_suppressors04", false, "") or held
        held = cw_32.observe(sq_objective_suppressors05, "sq_objective_suppressors05", false, "") or held
        if held:
            n = n + 1
            if n >= 60:
                n = 0
                print("strike_starfish: no squad report from the game yet in this world: waits hold")

def place_group(squads):
    for sq in squads:
        arm_squad(sq)
        carry_mark(sq)
        sq.place()

def place_arrays(groups):
    for group in groups:
        for sq in group:
            arm_squad(sq)
            carry_mark(sq)
            sq.place()

def place_squads(squads, groups):
    place_group(squads)
    place_arrays(groups)

def group_dead(squads):
    ok = true
    for sq in squads:
        if not squad_gone(sq):
            ok = false
    return ok

def arrays_dead(groups):
    ok = true
    for group in groups:
        for sq in group:
            if not squad_gone(sq):
                ok = false
    return ok

def squads_dead(squads, groups):
    a = group_dead(squads)
    b = arrays_dead(groups)
    return a and b

# Place a group (single squads and arrays of squads) and wait for it to be dead.
def fight(squads, groups):
    place_squads(squads, groups)
    sleep_until(squads_dead(squads, groups))

# A boss killed before it is seen standing must not hang the phase: wait
# briefly for it to stand, then for it to fall.
def wait_fall(boss):
    sleep_until(boss.is_alive())  # 17 Dec 17:45: no timeout (the tester: no bypasses; a boss must stand and fall)
    sleep_until(not boss.is_alive())

def give_orders():
    # 05:20: and its objective's first task with that task's influencer (the project's rule 'first', default_task.mjs;
    # the task names are role names, e.g. hive_disruptor01..04: a per-squad match is next).
    # 17 Dec 04:50: each squad's AI objective (the orders out of its spawn room): your 302 run had them sitting there.
    sq_trash01_hive01.set_objective(obj_refinery_trash)
    sq_trash01_hive01.set_task(0, 2)
    sq_trash01_hive02.set_objective(obj_refinery_trash)
    sq_trash01_hive02.set_task(0, 2)
    sq_trash01_hive03.set_objective(obj_refinery_trash)
    sq_trash01_hive03.set_task(0, 2)
    sq_trash01_fallen01.set_objective(obj_refinery_trash)
    sq_trash01_fallen01.set_task(0, 2)
    sq_trash02_fallen01.set_objective(obj_refinery_trash)
    sq_trash02_fallen01.set_task(0, 2)
    sq_trash02_fallen02.set_objective(obj_refinery_trash)
    sq_trash02_fallen02.set_task(0, 2)
    sq_trash02_fallen03.set_objective(obj_refinery_trash)
    sq_trash02_fallen03.set_task(0, 2)
    sq_playfight_fallen01.set_objective(obj_refinery_playfight)
    sq_playfight_fallen01.set_task(0, 1)
    sq_playfight_fallen02.set_objective(obj_refinery_playfight)
    sq_playfight_fallen02.set_task(0, 1)
    sq_playfight_hive01.set_objective(obj_refinery_playfight)
    sq_playfight_hive01.set_task(0, 1)
    sq_playfight_hive02.set_objective(obj_refinery_playfight)
    sq_playfight_hive02.set_task(0, 1)
    sq_objective_fallen01a.set_objective(obj_refinery_objective)
    sq_objective_fallen01a.set_task(0, 2)
    sq_objective_fallen01b.set_objective(obj_refinery_objective)
    sq_objective_fallen01b.set_task(0, 2)
    sq_objective_fallen01c.set_objective(obj_refinery_objective)
    sq_objective_fallen01c.set_task(0, 2)
    sq_objective_fallen01d.set_objective(obj_refinery_objective)
    sq_objective_fallen01d.set_task(0, 2)
    sq_objective_fallen01e.set_objective(obj_refinery_objective)
    sq_objective_fallen01e.set_task(0, 2)
    sq_objective_fallen02a.set_objective(obj_refinery_objective)
    sq_objective_fallen02a.set_task(0, 2)
    sq_objective_fallen02b.set_objective(obj_refinery_objective)
    sq_objective_fallen02b.set_task(0, 2)
    sq_objective_fallen02c.set_objective(obj_refinery_objective)
    sq_objective_fallen02c.set_task(0, 2)
    sq_objective_fallen02d.set_objective(obj_refinery_objective)
    sq_objective_fallen02d.set_task(0, 2)
    sq_objective_fallen02e.set_objective(obj_refinery_objective)
    sq_objective_fallen02e.set_task(0, 2)
    sq_objective_fallen03a.set_objective(obj_refinery_objective)
    sq_objective_fallen03a.set_task(0, 2)
    sq_objective_fallen03b.set_objective(obj_refinery_objective)
    sq_objective_fallen03b.set_task(0, 2)
    sq_objective_fallen03c.set_objective(obj_refinery_objective)
    sq_objective_fallen03c.set_task(0, 2)
    sq_objective_hive01.set_objective(obj_refinery_objective)
    sq_objective_hive01.set_task(0, 2)
    sq_objective_hive02.set_objective(obj_refinery_objective)
    sq_objective_hive02.set_task(0, 2)
    sq_objective_hive03.set_objective(obj_refinery_objective)
    sq_objective_hive03.set_task(0, 2)
    sq_objective_hive04.set_objective(obj_refinery_objective)
    sq_objective_hive04.set_task(0, 2)
    sq_objective_suppressors01.set_objective(obj_refinery_objective)
    sq_objective_suppressors01.set_task(0, 2)
    sq_objective_suppressors02.set_objective(obj_refinery_objective)
    sq_objective_suppressors02.set_task(0, 2)
    sq_objective_suppressors03.set_objective(obj_refinery_objective)
    sq_objective_suppressors03.set_task(0, 2)
    sq_objective_suppressors04.set_objective(obj_refinery_objective)
    sq_objective_suppressors04.set_task(0, 2)
    sq_objective_suppressors05.set_objective(obj_refinery_objective)
    sq_objective_suppressors05.set_task(0, 2)

def begin_trash():
    give_orders()
    sc_trash.wake()

script sc_trash():
    fight([sq_trash01_hive01, sq_trash01_hive02, sq_trash01_hive03, sq_trash01_fallen01], [])
    fight([sq_trash02_fallen01, sq_trash02_fallen02, sq_trash02_fallen03], [])
    trash_done = true

def trash_cleared():
    return trash_done

def begin_playfight():
    sc_playfight.wake()

script sc_playfight():
    fight([sq_playfight_fallen01, sq_playfight_fallen02, sq_playfight_hive01, sq_playfight_hive02], [])
    playfight_done = true

def playfight_cleared():
    return playfight_done

def begin_objective():
    sc_objective.wake()

# Three Fallen rounds (the captain major is in the last); then the Hive and the suppressors.
# 17 Dec 04:55 (your 302 run): the first Fallen round guards the console; the Ghost is deployed after it, then the alarm
# brings the rest (rounds 2 and 3, the captain major in the last; then the Hive and the suppressors).
bool guards_done = false

def begin_guards():
    sc_guards.wake()

script sc_guards():
    fight([sq_objective_fallen01a, sq_objective_fallen01b, sq_objective_fallen01c, sq_objective_fallen01d, sq_objective_fallen01e], [])
    guards_done = true
    objective_wave = 1

def guards_cleared():
    return guards_done

script sc_objective():
    fight([sq_objective_fallen02a, sq_objective_fallen02b, sq_objective_fallen02c, sq_objective_fallen02d, sq_objective_fallen02e], [])
    objective_wave = 2
    place_squads([sq_objective_fallen03a, sq_objective_fallen03b, sq_objective_fallen03c], [])
    wait_fall(sq_objective_fallen03c__captain_major)
    sleep_until(squads_dead([sq_objective_fallen03a, sq_objective_fallen03b, sq_objective_fallen03c], []))
    objective_wave = 3
    fight([sq_objective_hive01, sq_objective_hive02, sq_objective_hive03, sq_objective_hive04, sq_objective_suppressors01, sq_objective_suppressors02, sq_objective_suppressors03, sq_objective_suppressors04, sq_objective_suppressors05], [])
    objective_done = true

def objective_cleared():
    return objective_done


def seal():
    o_laserweb01.create()
    o_laserweb02.create()
    o_laserweb03.create()
    o_laserweb_pusher01.create()
    o_laserweb_nutblock0101.create()
    o_laserweb_nutblock0102.create()
    o_laserweb_nutblock0201.create()
    o_laserweb_nutblock0202.create()
    o_laserweb_nutblock0203.create()
    o_laserweb_nutblock0301.create()
    o_laserweb_nutblock0302.create()
    o_laserweb_behavior0101.create()
    o_laserweb_behavior0102.create()
    o_laserweb_behavior0201.create()
    o_laserweb_behavior0202.create()
    o_laserweb_behavior0203.create()
    o_laserweb_behavior0301.create()
    o_laserweb_behavior0302.create()

# "Secure the Refinery" counts "Mesh Layers Deactivated" (the objective's own text, notes/strike-the-devils-lair.md)
# over the three waves, and the seal has three webs, each with its nutblocks and behaviours (row-name suffixes 01, 02,
# 03). So one layer goes down per wave cleared. Which web is which layer is the row numbering; not seen in a capture.
# Destroyed as the live host destroys objects: a new incarnation (two live captures; D1S_DELETE_NEW_INCARNATION).
# Not by device position: on the Breach tripwires position 1 turned the beam ON.
def drop_layer(n):
    if n == 1:
        o_laserweb01.delete_object()
        o_laserweb_nutblock0101.delete_object()
        o_laserweb_nutblock0102.delete_object()
        o_laserweb_behavior0101.delete_object()
        o_laserweb_behavior0102.delete_object()
    elif n == 2:
        o_laserweb02.delete_object()
        o_laserweb_nutblock0201.delete_object()
        o_laserweb_nutblock0202.delete_object()
        o_laserweb_nutblock0203.delete_object()
        o_laserweb_behavior0201.delete_object()
        o_laserweb_behavior0202.delete_object()
        o_laserweb_behavior0203.delete_object()
    else:
        o_laserweb03.delete_object()
        o_laserweb_nutblock0301.delete_object()
        o_laserweb_nutblock0302.delete_object()
        o_laserweb_behavior0301.delete_object()
        o_laserweb_behavior0302.delete_object()
        o_laserweb_pusher01.delete_object()

def unseal():
    drop_layer(1)
    drop_layer(2)
    drop_layer(3)

def arm_ghost_scan():
    o_ghost_scan_cage_cyln.create()
    o_ghost_scan_cage_orb.arm()
    sp_placement_array.arm()

def ghost_deployed():
    return sp_placement_array.used() or o_ghost_scan_cage_orb.used()

def ghost_scan_started():
    # after the deploy: the console stops offering the deploy and starts its scan; the scan cage stays up
    sp_placement_array.disarm()
    sp_placement_array.scanning()
    o_ghost_scan_cage_orb.disarm()

def clear_ghost_scan():
    # after the waves: the scan is over
    sp_placement_array.finish()
    o_ghost_scan_cage_orb.delete_object()
    o_ghost_scan_cage_cyln.delete_object()

def wave():
    return objective_wave
