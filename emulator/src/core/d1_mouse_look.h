// SPDX-FileCopyrightText: Copyright 2026 Project Tiger contributors
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <mutex>
#include <utility>

namespace Core::D1NativeMouse {

// D1: the mouse's share of player 0's look rates at the 56578 look site (d1_native_mouse.cpp).
// The game turns by rate x dt each frame, so adding counts x k / dt turns the camera by counts x k
// whatever the frame rate: the same flick turns the same angle at 30, 60 or 240.
constexpr float StickSecondsPerCount = 0.00025f; // 01.29 BaseStickSecondsPerCount
// Only a guard against garbage: a fast 8000 DPI flick over a 100 ms frame stays well inside it.
constexpr float MaxCountsPerLook = 16384.0f;

struct LookAdd {
    float yaw;
    float pitch;
};

/// A frame time the look site can use; with any other the counts wait for the next frame.
inline bool ValidLookDt(float dt) {
    return dt > 0.0001f && dt <= 0.25f;
}

/// The yaw and pitch rates to add for dx, dy counts over a frame of dt seconds.
inline LookAdd LookRates(float dx, float dy, float dt, float sensitivity, bool invert_y) {
    dx = std::clamp(dx, -MaxCountsPerLook, MaxCountsPerLook);
    dy = std::clamp(dy, -MaxCountsPerLook, MaxCountsPerLook);
    const float gain = StickSecondsPerCount * sensitivity / dt;
    return {-dx * gain, (invert_y ? -dy : dy) * gain};
}

/// Direct mouse look: the turn of one count, in radians, on both axes. It is what a count turned
/// sideways at the game's default stick speed (120 degrees a second), so sensitivities carry over.
constexpr float RadiansPerCount = StickSecondsPerCount * 2.0943952f;

/// The yaw and pitch angles to turn by for dx, dy counts. zoom is the game's own slowdown of the
/// look while a scope magnifies (1 without one).
inline LookAdd LookAngles(float dx, float dy, float sensitivity, float zoom, bool invert_y) {
    dx = std::clamp(dx, -MaxCountsPerLook, MaxCountsPerLook);
    dy = std::clamp(dy, -MaxCountsPerLook, MaxCountsPerLook);
    const float gain = RadiansPerCount * sensitivity * (zoom > 0.01f && zoom <= 4.0f ? zoom : 1.0f);
    return {-dx * gain, (invert_y ? -dy : dy) * gain};
}

/// What to multiply the mouse's pitch rate by so a count turns as far up as sideways: the game
/// then multiplies each axis by its own stick turn speed. 1 when the speeds make no sense.
inline float PitchMatch(float yaw_speed, float pitch_speed) {
    const float ratio = yaw_speed / pitch_speed;
    return ratio >= 0.1f && ratio <= 10.0f ? ratio : 1.0f; // false for NaN too
}

/// The look sensitivity for a frame: the hip rate, times the ADS multiplier while aim is held.
inline float EffectiveSensitivity(float hip, float ads_multiplier, bool aiming) {
    return aiming ? hip * ads_multiplier : hip;
}

/// Raw mouse counts from the window's event thread, taken by the game thread once a frame.
class MotionAccumulator {
public:
    void Add(float dx, float dy) {
        std::scoped_lock lock{mutex};
        x += dx;
        y += dy;
    }
    std::pair<float, float> Take() {
        std::scoped_lock lock{mutex};
        const std::pair<float, float> out{x, y};
        x = y = 0.0f;
        return out;
    }
    void Clear() {
        Take();
    }

private:
    std::mutex mutex;
    float x = 0.0f;
    float y = 0.0f;
};

} // namespace Core::D1NativeMouse
