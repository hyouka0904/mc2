// SPDX-License-Identifier: GPL-3.0-only
#ifndef GAMEOS_GAMEPAD_MAP_H
#define GAMEOS_GAMEPAD_MAP_H

// Gamepad play (F10): the pad stands in for the mouse and keyboard, so the
// game itself needs no change. This part only turns a pad state into what
// the mouse and keys would do; reading the pad (SDL) is in gos_gamepad.cpp.
//
// Fixed layout (Xbox names):
//   left stick   cursor                 right stick  scroll the map (arrows)
//   LT / RT      zoom out / in          A / B        left / right mouse button
//   X (held)     attack (D)             Y (held)     run (Space)
//   LB (held)    Shift (add)            RB           select all on screen (E)
//   d-pad up     guard (G)              d-pad down   jump (J)
//   d-pad left   force fire (F)         d-pad right  fire from position (C)
//   Start        menu (Escape)          Back         pause (Pause)

namespace gamepad {

enum Button {
    BTN_A, BTN_B, BTN_X, BTN_Y, BTN_LB, BTN_RB, BTN_BACK, BTN_START,
    BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT, BTN_COUNT
};
enum Axis { AXIS_LX, AXIS_LY, AXIS_RX, AXIS_RY, AXIS_LT, AXIS_RT, AXIS_COUNT };

// The keys the layout can press (gos_gamepad.cpp turns them into scancodes)
enum Key {
    KEY_ATTACK, KEY_RUN, KEY_SHIFT, KEY_SELECT_VISIBLE, KEY_GUARD, KEY_JUMP,
    KEY_FORCE_FIRE, KEY_FIRE_FROM_POSITION, KEY_MENU, KEY_PAUSE,
    KEY_ZOOM_OUT, KEY_ZOOM_IN, KEY_SCROLL_UP, KEY_SCROLL_DOWN, KEY_SCROLL_LEFT,
    KEY_SCROLL_RIGHT, KEY_COUNT
};

struct State {
    bool buttons[BTN_COUNT] = {};
    float axes[AXIS_COUNT] = {};   // sticks -1..1 (down and right positive), triggers 0..1
};

struct Settings {
    float cursor_speed = 1.0f;     // 1: full deflection crosses the screen height in a second
};

struct Output {
    float cursor_dx = 0, cursor_dy = 0;   // pixels this frame
    bool mouse[3] = {};                   // left, middle, right
    bool keys[KEY_COUNT] = {};
};

// Sticks rest a little off centre: below `deadzone` reads 0, the rest is
// rescaled to start from 0 so slow movement stays possible.
float apply_deadzone(float v, float deadzone);
constexpr float kStickDeadzone = 0.2f;
constexpr float kTriggerThreshold = 0.5f;
constexpr float kScrollThreshold = 0.5f;

// `screen_height` in pixels, `dt` seconds since the last frame.
Output map(const State& s, const Settings& settings, float screen_height, float dt);

// Names used by input scripts ("a", "start", "leftx", ...); -1 if unknown.
int button_from_name(const char* name);
int axis_from_name(const char* name);

} // namespace gamepad

#endif
