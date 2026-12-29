// SPDX-License-Identifier: GPL-2.0-or-later
// d1native: from a social space or a patrol straight to a destination, and the Director there (d1travel.c).
#pragma once
#include "d1.h"

void d1_travel_frame(void);        // Game:Main, once a frame
// Any thread. The game is only looked at while somebody keeps asking the first of these.
int d1_travel_here(void);          // 1: in a social space (the Tower ...) or on patrol, and it is the player who takes the fireteam somewhere
int d1_travel_may(int activity);   // whether the game would let them in: 1 yes, 0 no, -1 not known yet (ask again)
int d1_travel_go(int activity);    // 1: asked for; d1_travel_state and the log say what came of it
int d1_travel_director(void);      // 1: asked for the game's Director; when it is up, to close it. What is chosen there is where they go

// What came of the last thing asked for
enum {
    D1_TRAVEL_NOTHING, D1_TRAVEL_LOADING, D1_TRAVEL_DIRECTOR,  // the Director loads, it is up
    D1_TRAVEL_REFUSED, D1_TRAVEL_FAILED,                       // the game wouldn't let them in; it can't be done now
    D1_TRAVEL_TO = 16,                                         // and the activity: on the way there
};
int d1_travel_state(void);
