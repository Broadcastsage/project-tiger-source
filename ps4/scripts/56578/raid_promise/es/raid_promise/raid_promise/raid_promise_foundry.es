# SPDX-FileCopyrightText: Copyright 2026 Destiny 1 Preservation Project
# SPDX-License-Identifier: GPL-2.0-or-later
#
# es\raid_promise\raid_promise\raid_promise_foundry.es
#
# The Foundry: the encounter of foundry_phase, in bundle 2454209309
# (fnv1("raid_promise_foundry")). Vosik cannot be killed here. The party picks
# up Voltage at the beacons and brings it to the three foundries: four deliveries
# fill one, the first brings Vosik down into the yard. Three full ones make SIVA
# charges. Damage to Vosik drives his retreat. The approximate 15 percent
# threshold is from the Gameranx boss guide and needs native confirmation.
# Project Tiger's previous notes attribute the incident mappings to public
# guides and Project Golden Age's lab observations. The pickups, the
# charges and their events are the game's own. Station objects are mapped
# by containment in the three exported volumes. Unlocated deliveries retain
# the sequential fallback. Voltage expiry needs native verification.
# A filtered Shank entry drains one delivery from its station (provisional).

@activity_bundle("raid_promise_foundry")
objective obj_machine
static_array<objective, 3> obj_grunts_side
objective obj_shank
squad sq_machine
squad_member sq_machine__boss
static_array<squad, 4> sq_grunts_center
static_array<squad, 4> sq_grunts_right
static_array<squad, 4> sq_grunts_left
squad sq_shank_center
squad sq_shank_right
squad sq_shank_left
static_array<object, 3> station
static_array<object, 10> station_zero_beacon
static_array<object, 10> station_one_beacon
static_array<object, 10> station_two_beacon
static_array<object, 10> station_three_beacon
device d_door
device d_station0
device d_station1
device d_station2
hop_on ho_fallen_shield
hop_on ho_invincibility
hop_on ho_death_prevention_pre_req
object_filter of_boss
object_filter of_clear
action_point ps_boss_teleport
action_point ps_boss_leave
incident_listener il_delivery
incident_listener il_thrown
incident_listener il_shield_down
trigger_volume tv_station_zero
trigger_volume tv_station_one
trigger_volume tv_station_two
safe_zone om_station_zero bind(tv_station_zero)
safe_zone om_station_one bind(tv_station_one)
safe_zone om_station_two bind(tv_station_two)
object_filter of_station_zero
object_filter of_station_one
object_filter of_station_two
static_array<int, 3> voltage
static_array<bool, 3> occupied
int spot = 0
bool charging = false
bool boss_gone = false

command_script cs_jump(points, place):
    point_targeted_ability("teleport", "command_script", points, place)

# Tasks of obj_shank by their names' hashes: 0 fallback (where they come in), 1/2 center and center_1, 3/4 right, 5/6 left
def send_eaters():
    out = eaters()
    for i in range(0, 3):
        out[i].set_objective(obj_shank)
        out[i].set_task(1 + 2 * i)
        out[i].respawn()

def beacons():
    return [station_zero_beacon, station_one_beacon, station_two_beacon, station_three_beacon]

def eaters():
    return [sq_shank_center, sq_shank_right, sq_shank_left]

incident_listener feed

def begin():
    feed.announce("0x62BD5A04")  # The Devil Splicers control the Foundry
    sc_foundry.wake()

def fill_foundries():
    d_station0.set_device_position(level(0))
    d_station1.set_device_position(level(1))
    d_station2.set_device_position(level(2))
    digits = ["0", "1", "2", "3", "4"]
    print("raid_promise: voltage meters " + digits[voltage[0]] + " " + digits[voltage[1]] + " " + digits[voltage[2]])

# Four deliveries per foundry.
def level(n):
    return voltage[n] * 0.25

def start_stations():
    filters = [of_station_zero, of_station_one, of_station_two]
    zones = [om_station_zero, om_station_one, om_station_two]
    for i in range(0, 3):
        voltage[i] = 0
        occupied[i] = false
        filters[i].clear()
        for eater in eaters():
            filters[i].add(eater)
        zones[i].set_filter(filters[i])

def credit(i):
    if voltage[i] < 4:
        voltage[i] = voltage[i] + 1

def deposit_at_station():
    source = il_delivery.next_source()
    if source == "station[0]":
        credit(1)
        return true
    if source == "station[1]":
        credit(0)
        return true
    if source == "station[2]":
        credit(2)
        return true
    return false

def deposit_unlocated():
    for i in range(0, 3):
        if voltage[i] < 4:
            voltage[i] = voltage[i] + 1
            return

def full():
    return voltage[0] + voltage[1] + voltage[2] == 12

def check_eaters():
    zones = [om_station_zero, om_station_one, om_station_two]
    for i in range(0, 3):
        inside = zones[i].any_objects_are_inside()
        if inside and not occupied[i] and voltage[i] > 0:
            voltage[i] = voltage[i] - 1
            fill_foundries()
        occupied[i] = inside

def shield_on():
    ho_fallen_shield.set_filter(of_clear)
    ho_fallen_shield.set_filter(of_boss)

# His four places in the yard, in turn: a task of his objective and the point he jumps to
def next_spot():
    tasks = [7, 0, 8, 9]
    points = [3, 1, 0, 2]
    sq_machine.set_task(tasks[spot])
    sq_machine__boss.execute(cs_jump(ps_boss_teleport, points[spot]))
    spot = spot + 1
    if spot > 3:
        spot = 0

# Voltage lies in the yard while the foundries are being filled: a beacon somebody took comes back after 8 s (ours). One that is picked up
# again at once was never reported as standing and would stay dark, so every time one of the four sets is lit afresh as well.
script sc_beacons():
    turn = 0
    while not boss_gone:
        sleep(8)
        for i in range(0, 4):
            for b in beacons()[i]:
                if charging and (i == turn or not b.is_alive()):
                    b.delete_object()
                    b.create()
        turn = turn + 1
        if turn > 3:
            turn = 0

script sc_foundry():
    il_delivery.bind_incident_name_hash("0x06FBB745")  # Voltage brought to a foundry
    il_thrown.bind_incident_name_hash("0x7F697195")  # a SIVA charge thrown
    il_shield_down.bind_incident_name_hash("0x5A92ABAE")  # his shield is broken
    start_stations()
    for s in station:
        s.create()
    fill_foundries()
    charging = true
    sc_beacons.wake()
    # One lane group on arrival. Reinforcements follow the party's progress.
    wave(0)
    # he waits on his ledge above the yard
    side(sq_machine, obj_machine, 5)
    of_boss.add(sq_machine)
    ho_death_prevention_pre_req.set_filter(of_boss)
    shield_on()
    window = 0
    while true:
        charge(window)
        feed.announce("0x7D2CBE0E")  # Foundry spinners producing SIVA Charges
        damage_window()
        if retreat_ready():
            break
        shield_on()
        for i in range(0, 3):
            voltage[i] = 0
            occupied[i] = false
        window = window + 1
        if window >= 3:
            window = 0
    leave()
    d_door.set_device_position(1)
    boss_gone = true

def wave(i):
    side(sq_grunts_center[i], obj_grunts_side[0], i)
    side(sq_grunts_right[i], obj_grunts_side[1], i)
    side(sq_grunts_left[i], obj_grunts_side[2], i)

def side(sq, objective_row, task):
    # Reopen a cleared wave only after a sustained zero. Leave surviving lanes alone.
    cleared_wave = objective_row != obj_machine and sq.held_down(3)
    if cleared_wave:
        sq.remove()
    if objective_row == obj_machine or cleared_wave or not sq.was_reported_alive():
        sq.set_objective(objective_row)
        sq.set_task(task)
        sq.place()

# The foundries are filled: every delivery is a quarter of one
def charge(window):
    # damage_window removes every beacon. Rebuild all four routes on the
    # same tick as the meters, independent of the rotating refresh timer.
    for group in beacons():
        for b in group:
            b.create()
    charging = true
    fill_foundries()
    il_delivery.reset()
    il_delivery.listen_for("0x06FBB745")
    received = 0
    while not full():
        sleep(0.25)
        check_eaters()
        total = il_delivery.get_count()
        if total > received:
            if received == 0:
                wave(window + 1)
                next_spot()
                send_eaters()
            # Reserve capacity for known stations before assigning the
            # unlocated deliveries from this update. Never spill over a
            # confirmed delivery at an already full station.
            unlocated = 0
            while received < total and not full():
                if not deposit_at_station():
                    unlocated = unlocated + 1
                received = received + 1
            while unlocated > 0 and not full():
                deposit_unlocated()
                unlocated = unlocated - 1
            fill_foundries()
    charging = false

# Damage, not the number of rounds, determines whether he retreats.
def retreat_ready():
    return sq_machine__boss.get_health_fraction() <= 0.15

def damage_window():
    starting_health = sq_machine__boss.get_health_fraction()
    previous_breaks = sq_machine__boss.get_shield_break_count()
    il_thrown.reset()
    il_shield_down.reset()
    for sq in eaters():
        sq.kill()
    for group in beacons():
        for b in group:
            b.delete_object()
    # A throw can miss. A fall in his own health after a throw is also
    # evidence of a broken shield if the incident itself was missed.
    sleep_until(il_shield_down.get_count() > 0 or sq_machine__boss.get_shield_break_count() > previous_breaks or (il_thrown.get_count() > 0 and sq_machine__boss.get_health_fraction() < starting_health))
    ho_fallen_shield.set_filter(of_clear)
    for i in range(0, 4):
        sleep_until_timeout(retreat_ready(), 10)
        if retreat_ready():
            return
        next_spot()

# He climbs out of the yard and is gone
def leave():
    feed.announce("0xC1A7E71C")  # Vosik retreats
    ho_invincibility.set_filter(of_boss)
    tasks = [1, 4, 5, 6]
    for i in range(0, 4):
        sq_machine.set_task(tasks[i])
        sq_machine__boss.execute(cs_jump(ps_boss_leave, i + 1))
        sleep(4)
    sq_machine.remove()
    for sq in eaters():
        sq.kill()
    for hop in [ho_fallen_shield, ho_invincibility, ho_death_prevention_pre_req]:
        hop.set_filter(of_clear)

def cleared():
    return boss_gone
