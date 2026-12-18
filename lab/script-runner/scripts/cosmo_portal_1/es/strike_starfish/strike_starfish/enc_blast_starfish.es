# SPDX-FileCopyrightText: Copyright 2026 Destiny 1 Preservation Project
# SPDX-License-Identifier: GPL-2.0-or-later
#
# es\strike_starfish\strike_starfish\enc_blast_starfish.es
#
# The blast furnace: the encounter of phase04, in the bundle enc_blast_starfish (slice set 0). The
# ground Fallen (left, right, middle, rear and door squads), two shank squads, the anti-cheese
# squad, the tank (squad sq_tank, member __tank) with its dropship and the turret dropship. Every
# squad also exists as an _althive variant (with three ogres, sq_ogre01 to 03): which a run gets
# is not in the rows, and the variants are not written. Authored from the row names; the order is
# ours. Not written: the eighty Hive objects, the bone traps, the tendril clouds, the turret
# prefabs (interact turret and seraph turret), the cheese-test monitor and volumes, the ammo
# drops, the AI objectives and the squad groups (the rows list no children).

@activity_bundle("enc_blast_starfish")
bool blast_done = false
squad_member sq_tank__tank
squad_member sq_dropship_tank__dropship
passenger skiff_passenger
control_path dropship_entry_path
control_path dropship_exit_path
objective obj_tank
objective obj_ground
objective obj_shanks
squad sq_fallen_left01
squad sq_fallen_left02
squad sq_fallen_right01
squad sq_fallen_right02
squad sq_fallen_mid01
squad sq_fallen_mid02
squad sq_fallen_mid03
squad sq_fallen_mid04
squad sq_fallen_mid05
squad sq_fallen_rear01
squad sq_fallen_door01
squad sq_fallen_shanks01
squad sq_fallen_shanks02
squad sq_fallen_anticheese01
player_monitor pm_cheesetest01
squad sq_dropship_turret
squad sq_dropship_tank
squad sq_tank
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

# 17 Dec 14:25 (your 13:45 run: the blast Fallen never left their spawn rooms, as the refinery's did before N21): each
# squad gets its AI objective and its own top-level task. Read from the content (tags 0x80CB93D5..D7, obj_tank /
# obj_ground / obj_shanks): the task list (class 0x8080050B, 0x28-byte records) names each task by an index into the
# role-name list (class 0x80800070, FNV-1 hashes) at record +0x0C, which set_task takes as its second value (as the
# refinery's give_orders does). Role names matched by hash: left01..02, right01..02, mid01..04, rear01, shanks01..02,
# door01, anticheese01, tank. mid05 has no role of its own in the list (five hashes there are not cracked): it gets
# mid04's task (ours).
def arm_squad(sq):
    if sq == sq_fallen_left01:
        sq.set_objective(obj_ground)
        sq.set_task(0, 1)
    if sq == sq_fallen_left02:
        sq.set_objective(obj_ground)
        sq.set_task(1, 2)
    if sq == sq_fallen_right01:
        sq.set_objective(obj_ground)
        sq.set_task(2, 3)
    if sq == sq_fallen_right02:
        sq.set_objective(obj_ground)
        sq.set_task(3, 4)
    if sq == sq_fallen_mid02:
        sq.set_objective(obj_ground)
        sq.set_task(5, 7)
    if sq == sq_fallen_mid01:
        sq.set_objective(obj_ground)
        sq.set_task(6, 8)
    if sq == sq_fallen_mid03:
        sq.set_objective(obj_ground)
        sq.set_task(7, 10)
    if sq == sq_fallen_mid04:
        sq.set_objective(obj_ground)
        sq.set_task(8, 11)
    if sq == sq_fallen_mid05:
        sq.set_objective(obj_ground)
        sq.set_task(8, 11)  # ours: no mid05 role found
    if sq == sq_fallen_rear01:
        sq.set_objective(obj_ground)
        sq.set_task(10, 13)
    if sq == sq_fallen_shanks01:
        sq.set_objective(obj_ground)
        sq.set_task(12, 16)
    if sq == sq_fallen_shanks02:
        sq.set_objective(obj_ground)
        sq.set_task(13, 17)
    if sq == sq_fallen_door01:
        sq.set_objective(obj_ground)
        sq.set_task(14, 18)
    if sq == sq_fallen_anticheese01:
        sq.set_objective(obj_ground)
        sq.set_task(15, 20)
    if sq == sq_tank:
        sq.set_objective(obj_tank)
        sq.set_task(0, 1)

# The wait on a squad (ours, see strike_starfish_squadwait.esu): a squad named in a squads_dead() list has a wait instance; any other squad keeps the plain count.
def carry_mark(sq):
    if sq == sq_fallen_left01:
        cw_0.mark()
    if sq == sq_fallen_left02:
        cw_1.mark()
    if sq == sq_fallen_right01:
        cw_2.mark()
    if sq == sq_fallen_right02:
        cw_3.mark()
    if sq == sq_fallen_mid01:
        cw_4.mark()
    if sq == sq_fallen_mid02:
        cw_5.mark()
    if sq == sq_fallen_mid03:
        cw_6.mark()
    if sq == sq_fallen_mid04:
        cw_7.mark()
    if sq == sq_fallen_mid05:
        cw_8.mark()
    if sq == sq_fallen_rear01:
        cw_9.mark()
    if sq == sq_fallen_door01:
        cw_10.mark()
    if sq == sq_fallen_shanks01:
        cw_11.mark()
    if sq == sq_fallen_shanks02:
        cw_12.mark()
    if sq == sq_fallen_anticheese01:
        cw_13.mark()
    if sq == sq_dropship_turret:
        cw_14.mark()
    if sq == sq_dropship_tank:
        cw_15.mark()
    if sq == sq_tank:
        cw_16.mark()
    pass

def squad_gone(sq):
    if sq == sq_fallen_left01:
        return cw_0.gone(sq_fallen_left01, "sq_fallen_left01", false, "")
    if sq == sq_fallen_left02:
        return cw_1.gone(sq_fallen_left02, "sq_fallen_left02", false, "")
    if sq == sq_fallen_right01:
        return cw_2.gone(sq_fallen_right01, "sq_fallen_right01", false, "")
    if sq == sq_fallen_right02:
        return cw_3.gone(sq_fallen_right02, "sq_fallen_right02", false, "")
    if sq == sq_fallen_mid01:
        return cw_4.gone(sq_fallen_mid01, "sq_fallen_mid01", false, "")
    if sq == sq_fallen_mid02:
        return cw_5.gone(sq_fallen_mid02, "sq_fallen_mid02", false, "")
    if sq == sq_fallen_mid03:
        return cw_6.gone(sq_fallen_mid03, "sq_fallen_mid03", false, "")
    if sq == sq_fallen_mid04:
        return cw_7.gone(sq_fallen_mid04, "sq_fallen_mid04", false, "")
    if sq == sq_fallen_mid05:
        return cw_8.gone(sq_fallen_mid05, "sq_fallen_mid05", false, "")
    if sq == sq_fallen_rear01:
        return cw_9.gone(sq_fallen_rear01, "sq_fallen_rear01", false, "")
    if sq == sq_fallen_door01:
        return cw_10.gone(sq_fallen_door01, "sq_fallen_door01", false, "")
    if sq == sq_fallen_shanks01:
        return cw_11.gone(sq_fallen_shanks01, "sq_fallen_shanks01", false, "")
    if sq == sq_fallen_shanks02:
        return cw_12.gone(sq_fallen_shanks02, "sq_fallen_shanks02", false, "")
    if sq == sq_fallen_anticheese01:
        return cw_13.gone(sq_fallen_anticheese01, "sq_fallen_anticheese01", false, "")
    if sq == sq_dropship_turret:
        return cw_14.skip("sq_dropship_turret")
    if sq == sq_dropship_tank:
        # 17 Dec 17:40 (the tester's run: the tank died, the door stayed shut): the skiff that brings the tank was reported alive,
        # drops the tank and flies off; it is a transport, never killed, so a wait on it never ends (as sq_dropship_turret)
        return cw_15.skip("sq_dropship_tank")
    if sq == sq_tank:
        return cw_16.gone(sq_tank, "sq_tank", false, "")
    return sq.alive_count() == 0

@startup()
script carry_clock():
    n = 0
    while true:
        sleep(1)
        held = false
        held = cw_0.observe(sq_fallen_left01, "sq_fallen_left01", false, "") or held
        held = cw_1.observe(sq_fallen_left02, "sq_fallen_left02", false, "") or held
        held = cw_2.observe(sq_fallen_right01, "sq_fallen_right01", false, "") or held
        held = cw_3.observe(sq_fallen_right02, "sq_fallen_right02", false, "") or held
        held = cw_4.observe(sq_fallen_mid01, "sq_fallen_mid01", false, "") or held
        held = cw_5.observe(sq_fallen_mid02, "sq_fallen_mid02", false, "") or held
        held = cw_6.observe(sq_fallen_mid03, "sq_fallen_mid03", false, "") or held
        held = cw_7.observe(sq_fallen_mid04, "sq_fallen_mid04", false, "") or held
        held = cw_8.observe(sq_fallen_mid05, "sq_fallen_mid05", false, "") or held
        held = cw_9.observe(sq_fallen_rear01, "sq_fallen_rear01", false, "") or held
        held = cw_10.observe(sq_fallen_door01, "sq_fallen_door01", false, "") or held
        held = cw_11.observe(sq_fallen_shanks01, "sq_fallen_shanks01", false, "") or held
        held = cw_12.observe(sq_fallen_shanks02, "sq_fallen_shanks02", false, "") or held
        held = cw_13.observe(sq_fallen_anticheese01, "sq_fallen_anticheese01", false, "") or held
        held = cw_16.observe(sq_tank, "sq_tank", false, "") or held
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

def begin_blast():
    sc_blast.wake()
    sc_cheese.wake()

# 17 Dec 19:40 (your 18:04 run: no Walker. left01, right01 and right02 stood out of reach, and the old order - the rows'
# order - waited for every ground Fallen before sending the Walker). The order now follows the evidence we have:
# - Destinypedia's walkthrough of the strike: "Miniboss: Devil Walker on a hill, with Fallen
#   support ... more Fallen keep spawning while it lives": the Walker fights WITH the ground Fallen, not after them;
# - your video: a skiff drops it off; you recall it coming once the Fallen engage you;
# - the content groups the tank with the shanks (squad group sqg_tank_shanks);
# - the anti-cheese squad has its own player monitor on a cheese volume (pm_cheesetest01 on tv_cheesetest01).
# So: the ground Fallen first; the Walker's skiff and the shanks once the fight has started, taken as the first ground
# squad down (a whole squad: a cloaking Vandal's flicker in a count cannot start it); then every one of them must fall
# for the door ("Cut through the Fallen"). The anti-cheese squad comes only while someone stands in the cheese volume.
# The original's exact moment for the skiff is not in our data (the restored scripts give names only): open.
# The turret skiff (sq_dropship_turret) has no row in this bundle and is left out.
script sc_blast():
    place_squads([sq_fallen_left01, sq_fallen_left02, sq_fallen_right01, sq_fallen_right02, sq_fallen_mid01, sq_fallen_mid02, sq_fallen_mid03, sq_fallen_mid04, sq_fallen_mid05, sq_fallen_rear01, sq_fallen_door01], [])
    sleep_until(any_ground_fell())
    print("strike_starfish: the blast's first Fallen squad is down: the Walker's skiff and the shanks come")
    # 18 Dec 03:30 (the tester: spawns always came for you, ~15 s after you got there; never two Walkers): the skiff that drops
    # the Walker and the shanks come together. 18 Dec 06:30: the skiff and the Walker as the game brings them
    # (sc_walker_drop below), no longer as unnamed squad bodies.
    sc_walker_drop.wake()
    place_squads([sq_fallen_shanks01, sq_fallen_shanks02], [])
    wait_fall(sq_tank__tank)
    sleep_until(squads_dead([sq_tank], []))  # 17:40: not the skiff (a transport)
    sleep_until(squads_dead([sq_fallen_left01, sq_fallen_left02, sq_fallen_right01, sq_fallen_right02, sq_fallen_mid01, sq_fallen_mid02, sq_fallen_mid03, sq_fallen_mid04, sq_fallen_mid05, sq_fallen_rear01, sq_fallen_door01], []))
    sleep_until(squads_dead([sq_fallen_shanks01, sq_fallen_shanks02], []))
    blast_done = true

# 18 Dec 06:30 (the tester: build the real mechanism): the Walker's drop as the 56578 client runs a dropship, read from its code
# (the activity host's dropships, #1152; lab/script-runner/HOW-STRIKES-WORK.md "Dropships"):
# - the skiff is the dropship squad's NAMED member, sq_dropship_tank__dropship, created from its own row (enabled) and
#   put at dropship_entry_path's first marker (the member's placement, client 0x1bcf40);
# - skiff_passenger's definition names that member and a socket: naming the Walker's member (sq_tank__tank) there makes
#   the Walker's unit wait for the skiff and ride it (client 0x408830 / 0x408b80); naming no one lets it go: the drop;
# - the flight is the pilot member's command script: the entry path's markers (content: 0, 2.33, 6.0 s), then the exit
#   path's (0, 4.0 s); the client reports the order it is at (actor_state) and what the seat holds (passenger_state);
# - a disabled member's unit is removed (client 0x1bcd60): the skiff leaves.
# Each step waits for the client's report of the one before. Both squads are placed for their records and orders only
# (no bodies of their own: members_from_actors), or the client makes unnamed skiffs and Walkers as in the earlier runs.
# Not in our data: the original's timing between the steps (the restored script is gone); ours follow the reports.
script sc_walker_drop():
    sq_dropship_tank.members_from_actors()
    sq_tank.members_from_actors()
    place_squads([sq_dropship_tank], [])
    sq_dropship_tank__dropship.activate(dropship_entry_path, 0)
    sleep_until(sq_dropship_tank__dropship.is_alive() or sq_dropship_tank__dropship.creation_failed())
    if sq_dropship_tank__dropship.creation_failed():
        print("strike_starfish: the client could not create the Walker's skiff (its member reports creation failed)")
        return
    print("strike_starfish: the Walker's skiff is at the entry path's start: the Walker boards")
    skiff_passenger.load(sq_tank__tank)
    sleep(1)  # the seat's state goes out before the Walker's own row, so the Walker is made for the skiff
    place_squads([sq_tank], [])
    sq_tank__tank.activate()
    sleep_until(skiff_passenger.holds(sq_tank__tank))
    print("strike_starfish: the Walker is aboard: the skiff flies the entry path")
    cs = command_script()
    cs.follow_path(dropship_entry_path)
    sq_dropship_tank__dropship.execute(cs)
    sleep_until(sq_dropship_tank__dropship.script_done(cs) or not sq_dropship_tank__dropship.is_alive())
    if not sq_dropship_tank__dropship.is_alive():
        print("strike_starfish: the Walker's skiff was lost before the drop")
        return
    print("strike_starfish: the skiff is over the drop: the Walker is let go")
    skiff_passenger.unload()
    sleep_until(skiff_passenger.is_empty())
    print("strike_starfish: the Walker is down: the skiff leaves by the exit path")
    out = command_script()
    out.move_to(dropship_exit_path, 0)
    out.follow_path(dropship_exit_path)
    sq_dropship_tank__dropship.execute(out)
    sleep_until(sq_dropship_tank__dropship.script_done(out) or not sq_dropship_tank__dropship.is_alive())
    sq_dropship_tank__dropship.retire()
    print("strike_starfish: the Walker's skiff has left")

def any_ground_fell():
    hit = false
    for sq in [sq_fallen_left01, sq_fallen_left02, sq_fallen_right01, sq_fallen_right02, sq_fallen_mid01, sq_fallen_mid02, sq_fallen_mid03, sq_fallen_mid04, sq_fallen_mid05, sq_fallen_rear01, sq_fallen_door01]:
        if squad_gone(sq):
            hit = true
    return hit

script sc_cheese():
    sleep_until(pm_cheesetest01.test_any_inside())
    print("strike_starfish: a player is in the blast's cheese volume (pm_cheesetest01): the anti-cheese squad comes")
    place_squads([sq_fallen_anticheese01], [])

def blast_cleared():
    return blast_done
