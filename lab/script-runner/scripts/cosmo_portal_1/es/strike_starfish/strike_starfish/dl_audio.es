# SPDX-License-Identifier: GPL-2.0-or-later
# 17 Dec: The Devils' Lair's audio bundle (cosmo_portal1_audio, 0xc65adeef): its two dialogue triggers and the alarm.
# The live capture shows its triggers 37 (dt_play_s01_xx45t, at 169.9 s, in the refinery) and 36 (dt_play_m04_x10t,
# at 1303.6 s, before the boss area) entered; each plays its own dialogue sequence (dl_dialog_trigger.esu).
@activity_bundle("dl_audio")
dl_dialog_trigger dt_play_s01_xx45t
dl_dialog_trigger dt_play_m04_x10t
sequence m02_alarm
# 17 Dec 19:10: the lines the mission bundle's dialogue triggers name (pt_play_s01_x100_s01_x110, pt_play_s01_x120)
sequence s01_x100
sequence s01_x110
sequence s01_x120

def arm_dialogue():
    dt_play_s01_xx45t.arm()
    dt_play_m04_x10t.arm()
    sc_xx45.wake()
    sc_x10.wake()

script sc_xx45():
    dt_play_s01_xx45t.play_when_entered()

script sc_x10():
    dt_play_m04_x10t.play_when_entered()

def play_alarm():
    m02_alarm.start()

# the blast's trigger plays two lines: the second starts when the first is done (no overlap)
def play_x100_x110():
    s01_x100.start()
    sleep_until(s01_x100.is_done())
    s01_x110.start()

def play_x120():
    s01_x120.start()
