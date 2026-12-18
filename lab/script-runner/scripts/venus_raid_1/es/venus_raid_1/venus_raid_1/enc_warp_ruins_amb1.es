# SPDX-FileCopyrightText: Copyright 2026 Destiny 1 Preservation Project
# SPDX-License-Identifier: GPL-2.0-or-later
#
# es\venus_raid_1\venus_raid_1\enc_warp_ruins_amb1.es
#
# The opening. Occupying each different plate once raises
# the Spire in stages. Keep the project's leader fight and formation time.

@activity_bundle("enc_warp_ruins_amb1")
objective obj_raid_bridge_minotaur_phase00
venus_raid_1_switch_pillar left_switch_pillar
venus_raid_1_switch_pillar right_switch_pillar
venus_raid_1_switch_pillar center_switch_pillar
squad sq_raid_phase00_left
squad sq_raid_phase00_right
squad sq_raid_phase00_center
squad sq_raid_phase00_left_leader
squad sq_raid_phase00_right_leader
squad sq_raid_phase00_center_leader
squad sq_raid_phase00_cloud
squad sq_raid_phase00_left_cloud
squad sq_raid_phase00_right_cloud
venus_raid_1_simple_encounter simple_encounter_1
venus_raid_1_simple_encounter simple_encounter_2
venus_raid_1_simple_encounter simple_encounter_3
venus_raid_1_simple_encounter simple_encounter_4
venus_raid_1_simple_encounter simple_encounter_5
venus_raid_1_simple_encounter simple_encounter_6
object vex_infinity_portal_gate
venus_raid_1_tower venus_raid_warp_ruins_tower
# The public lab displayed all three altars with just their three rows.
# Keep optional scenery out of the opening. Formation time is a placeholder.
int hold_seconds = 300
int plates_captured = 0
bool opening_done = false

def begin():
    sc_opening.wake()
    sc_small.wake()

def place_group(squads, objective_row):
    for sq in squads:
        sq.set_objective(objective_row)
        sq.place()

def leaders_remaining():
    return sq_raid_phase00_left_leader.alive_count() + sq_raid_phase00_right_leader.alive_count() + sq_raid_phase00_center_leader.alive_count()

# The opening waits for every leader to fall, as reported by the client. No timer and no fallback carries
# it on: a leader the client never reports dead holds the opening (a problem to fix, not to skip).
def wait_for_leaders():
    if leaders_remaining() > 0:
        print("VoG | Spire timer finished | Defeat the remaining leaders")
        sleep_until(leaders_remaining() == 0)

def new_plate():
    return left_switch_pillar.ready() or right_switch_pillar.ready() or center_switch_pillar.ready()

def capture_one():
    if left_switch_pillar.ready():
        left_switch_pillar.capture()
        return "Left"
    if right_switch_pillar.ready():
        right_switch_pillar.capture()
        return "Right"
    center_switch_pillar.capture()
    return "Center"

# The six small encounters wake as the party comes near each.
script sc_small():
    simple_encounter_1.arm()
    simple_encounter_2.arm()
    simple_encounter_3.arm()
    simple_encounter_4.arm()
    simple_encounter_5.arm()
    simple_encounter_6.arm()
    sleep_until(simple_encounter_1.reached())
    simple_encounter_1.start()
    sleep_until(simple_encounter_2.reached())
    simple_encounter_2.start()
    sleep_until(simple_encounter_3.reached())
    simple_encounter_3.start()
    sleep_until(simple_encounter_4.reached())
    simple_encounter_4.start()
    sleep_until(simple_encounter_5.reached())
    simple_encounter_5.start()
    sleep_until(simple_encounter_6.reached())
    simple_encounter_6.start()

script sc_opening():
    print("VoG | 0/3 | Step on each of the three sync plates")
    left_switch_pillar.raise()
    right_switch_pillar.raise()
    center_switch_pillar.raise()
    place_group([sq_raid_phase00_left], obj_raid_bridge_minotaur_phase00)
    place_group([sq_raid_phase00_right], obj_raid_bridge_minotaur_phase00)
    place_group([sq_raid_phase00_center], obj_raid_bridge_minotaur_phase00)
    for stage in range(1, 4):
        sleep_until(new_plate())
        print("VoG | " + stage + "/3 | " + capture_one() + " plate captured")
        venus_raid_warp_ruins_tower.grow(stage)
        plates_captured = stage
    place_group([sq_raid_phase00_left_leader, sq_raid_phase00_right_leader, sq_raid_phase00_center_leader], obj_raid_bridge_minotaur_phase00)
    place_group([sq_raid_phase00_cloud, sq_raid_phase00_left_cloud, sq_raid_phase00_right_cloud], obj_raid_bridge_minotaur_phase00)
    # Report against the script clock, including during slow frames.
    for remaining in range(hold_seconds, 0, -60):
        print("VoG | Spire forming |", remaining, "seconds left | Defeat the leaders")
        if remaining < 60:
            sleep(remaining)
        else:
            sleep(60)
    wait_for_leaders()
    vex_infinity_portal_gate.create()
    sleep(1)
    vex_infinity_portal_gate.set_device_position(1)
    opening_done = true
    print("VoG | Gate activation requested | Go through the gate")

def cleared():
    return opening_done
