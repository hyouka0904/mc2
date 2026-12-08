// SPDX-License-Identifier: GPL-3.0-only
// Gamepad play (F10): reads the pads through SDL and hands the mouse and
// keyboard state they stand for to gos_input.cpp. The layout is in
// utils/gamepad_map.h.
#include <SDL3/SDL.h>
#include <stdio.h>
#include <vector>

#include "gos_input.h"
#include "platform_clock.h"
#include "utils/gamepad_map.h"

extern SDL_Window* g_sdl_window;

namespace {

bool g_enabled = true;
bool g_subsystem = false;
gamepad::Settings g_settings;
gamepad::State g_scripted_state;
gamepad::Output g_output;
bool g_keys[SDL_SCANCODE_COUNT] = {};
uint64_t g_last_ns = 0;
std::vector<SDL_Gamepad*> g_pads;

const SDL_Scancode kKeyScancodes[gamepad::KEY_COUNT] = {
    SDL_SCANCODE_D,        // attack
    SDL_SCANCODE_SPACE,    // run
    SDL_SCANCODE_LSHIFT,   // add to the selection
    SDL_SCANCODE_E,        // select all on screen
    SDL_SCANCODE_G,        // guard
    SDL_SCANCODE_J,        // jump
    SDL_SCANCODE_F,        // force fire
    SDL_SCANCODE_C,        // fire from position
    SDL_SCANCODE_ESCAPE,   // menu
    SDL_SCANCODE_PAUSE,    // pause
    SDL_SCANCODE_KP_MINUS, // zoom out
    SDL_SCANCODE_KP_PLUS,  // zoom in
    SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT,
};

const SDL_GamepadButton kButtons[gamepad::BTN_COUNT] = {
    SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST,
    SDL_GAMEPAD_BUTTON_NORTH, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,
    SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_BUTTON_BACK, SDL_GAMEPAD_BUTTON_START,
    SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_LEFT,
    SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
};

const SDL_GamepadAxis kAxes[gamepad::AXIS_COUNT] = {
    SDL_GAMEPAD_AXIS_LEFTX, SDL_GAMEPAD_AXIS_LEFTY, SDL_GAMEPAD_AXIS_RIGHTX,
    SDL_GAMEPAD_AXIS_RIGHTY, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,
};

void close_all()
{
    for (SDL_Gamepad* p : g_pads)
        SDL_CloseGamepad(p);
    g_pads.clear();
}

// Every connected pad counts, so a second pad simply adds to the first
gamepad::State read_pads()
{
    gamepad::State s;
    for (SDL_Gamepad* p : g_pads) {
        for (int b = 0; b < gamepad::BTN_COUNT; ++b)
            s.buttons[b] |= SDL_GetGamepadButton(p, kButtons[b]);
        for (int a = 0; a < gamepad::AXIS_COUNT; ++a) {
            const float v = SDL_GetGamepadAxis(p, kAxes[a]) / 32767.0f;
            if (v * v > s.axes[a] * s.axes[a])
                s.axes[a] = v;
        }
    }
    return s;
}

} // namespace

namespace input {

void setGamepadEnabled(bool enabled)
{
    if (g_enabled == enabled)
        return;
    g_enabled = enabled;
    if (!enabled)
        close_all();
    else if (g_subsystem) {
        // pads already connected send no new "added" event
        int count = 0;
        if (SDL_JoystickID* ids = SDL_GetGamepads(&count)) {
            for (int i = 0; i < count; ++i)
                if (SDL_Gamepad* p = SDL_OpenGamepad(ids[i]))
                    g_pads.push_back(p);
            SDL_free(ids);
        }
    }
    g_output = gamepad::Output();
}

void setGamepadCursorSpeed(float speed)
{
    g_settings.cursor_speed = speed;
}

void handleGamepadEvent(const SDL_Event* event)
{
    if (!g_enabled || isScriptedInput())
        return;
    if (event->type == SDL_EVENT_GAMEPAD_ADDED) {
        // a pad opened when the option was switched on still sends its
        // "added" event; opening it again would list it twice
        for (SDL_Gamepad* p : g_pads)
            if (SDL_GetGamepadID(p) == event->gdevice.which)
                return;
        if (SDL_Gamepad* p = SDL_OpenGamepad(event->gdevice.which)) {
            g_pads.push_back(p);
            fprintf(stderr, "[gamepad] connected: %s\n", SDL_GetGamepadName(p));
        }
    } else if (event->type == SDL_EVENT_GAMEPAD_REMOVED) {
        for (size_t i = 0; i < g_pads.size(); ++i) {
            if (SDL_GetGamepadID(g_pads[i]) == event->gdevice.which) {
                fprintf(stderr, "[gamepad] disconnected\n");
                SDL_CloseGamepad(g_pads[i]);
                g_pads.erase(g_pads.begin() + i);
                break;
            }
        }
    }
}

void initGamepads()
{
    // the "added" events of pads already plugged in arrive with the next
    // events; scripted runs (tests) leave the real pads alone
    if (g_subsystem || isScriptedInput())
        return;
    g_subsystem = SDL_InitSubSystem(SDL_INIT_GAMEPAD);
    if (!g_subsystem)
        fprintf(stderr, "[gamepad] SDL_InitSubSystem: %s\n", SDL_GetError());
}

void scriptedPadButton(int button, bool down)
{
    if (button >= 0 && button < gamepad::BTN_COUNT)
        g_scripted_state.buttons[button] = down;
}

void scriptedPadAxis(int axis, float value)
{
    if (axis >= 0 && axis < gamepad::AXIS_COUNT)
        g_scripted_state.axes[axis] = value;
}

void updateGamepad(float screen_height)
{
    const uint64_t now = platform_clock::now_ns();
    float dt = g_last_ns ? (float)((now - g_last_ns) / 1e9) : 0.0f;
    g_last_ns = now;
    if (dt > 0.1f)
        dt = 0.1f;  // a stall (loading) must not throw the cursor across the screen

    for (int i = 0; i < gamepad::KEY_COUNT; ++i)
        g_keys[kKeyScancodes[i]] = false;
    if (!g_enabled) {
        g_output = gamepad::Output();
        return;
    }
    const gamepad::State s = isScriptedInput() ? g_scripted_state : read_pads();
    g_output = gamepad::map(s, g_settings, screen_height, dt);
    for (int i = 0; i < gamepad::KEY_COUNT; ++i)
        g_keys[kKeyScancodes[i]] |= g_output.keys[i];
}

bool gamepadMouseButton(int index)
{
    return index >= 0 && index < 3 && g_output.mouse[index];
}

void gamepadCursorDelta(float* dx, float* dy)
{
    *dx = g_output.cursor_dx;
    *dy = g_output.cursor_dy;
}

bool gamepadKey(int scancode)
{
    return scancode >= 0 && scancode < SDL_SCANCODE_COUNT && g_keys[scancode];
}

} // namespace input
