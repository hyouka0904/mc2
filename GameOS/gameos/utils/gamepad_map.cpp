// SPDX-License-Identifier: GPL-3.0-only
#include "gamepad_map.h"

#include <cmath>
#include <cstring>

namespace gamepad {

float apply_deadzone(float v, float deadzone)
{
    const float a = std::fabs(v) > 1.0f ? 1.0f : std::fabs(v);
    if (a <= deadzone)
        return 0.0f;
    const float scaled = (a - deadzone) / (1.0f - deadzone);
    return v < 0 ? -scaled : scaled;
}

Output map(const State& s, const Settings& settings, float screen_height, float dt)
{
    Output o;
    // squared response: small deflections move the cursor slowly enough to
    // hit a button, full deflection still crosses the screen quickly
    const float lx = apply_deadzone(s.axes[AXIS_LX], kStickDeadzone);
    const float ly = apply_deadzone(s.axes[AXIS_LY], kStickDeadzone);
    const float pixels = settings.cursor_speed * screen_height * dt;
    o.cursor_dx = lx * std::fabs(lx) * pixels;
    o.cursor_dy = ly * std::fabs(ly) * pixels;

    o.mouse[0] = s.buttons[BTN_A];
    o.mouse[2] = s.buttons[BTN_B];

    o.keys[KEY_ATTACK] = s.buttons[BTN_X];
    o.keys[KEY_RUN] = s.buttons[BTN_Y];
    o.keys[KEY_SHIFT] = s.buttons[BTN_LB];
    o.keys[KEY_SELECT_VISIBLE] = s.buttons[BTN_RB];
    o.keys[KEY_GUARD] = s.buttons[BTN_UP];
    o.keys[KEY_JUMP] = s.buttons[BTN_DOWN];
    o.keys[KEY_FORCE_FIRE] = s.buttons[BTN_LEFT];
    o.keys[KEY_FIRE_FROM_POSITION] = s.buttons[BTN_RIGHT];
    o.keys[KEY_MENU] = s.buttons[BTN_START];
    o.keys[KEY_PAUSE] = s.buttons[BTN_BACK];
    o.keys[KEY_ZOOM_OUT] = s.axes[AXIS_LT] >= kTriggerThreshold;
    o.keys[KEY_ZOOM_IN] = s.axes[AXIS_RT] >= kTriggerThreshold;
    o.keys[KEY_SCROLL_UP] = s.axes[AXIS_RY] <= -kScrollThreshold;
    o.keys[KEY_SCROLL_DOWN] = s.axes[AXIS_RY] >= kScrollThreshold;
    o.keys[KEY_SCROLL_LEFT] = s.axes[AXIS_RX] <= -kScrollThreshold;
    o.keys[KEY_SCROLL_RIGHT] = s.axes[AXIS_RX] >= kScrollThreshold;
    return o;
}

int button_from_name(const char* name)
{
    static const char* names[BTN_COUNT] = {"a", "b", "x", "y", "lb", "rb", "back", "start",
                                           "up", "down", "left", "right"};
    for (int i = 0; i < BTN_COUNT; ++i)
        if (!strcmp(name, names[i]))
            return i;
    return -1;
}

int axis_from_name(const char* name)
{
    static const char* names[AXIS_COUNT] = {"leftx", "lefty", "rightx", "righty", "lt", "rt"};
    for (int i = 0; i < AXIS_COUNT; ++i)
        if (!strcmp(name, names[i]))
            return i;
    return -1;
}

} // namespace gamepad
