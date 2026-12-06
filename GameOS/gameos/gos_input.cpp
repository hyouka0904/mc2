#include <SDL3/SDL.h>
#include <string.h> // memset
#include <assert.h>
#include "gos_input.h"

#include <string>

static input::MouseInfo g_mouse_info;
static input::KeyboardInfo g_keyboard_info;

extern SDL_Window* g_sdl_window;

static bool g_scripted = false;
static bool g_scripted_buttons[input::MouseInfo::NUM_BUTTONS] = {};
static bool g_scripted_keys[SDL_SCANCODE_COUNT] = {};

namespace input {

MouseInfo::MouseInfo()
    : x_(0), y_(0), rel_x_(0), rel_y_(0),
     wheel_vert_(0), wheel_hor_(0)
{
    memset(button_state_, 0 ,sizeof(button_state_));
}

KeyboardInfo::KeyboardInfo():
    key_pressed_(false),
    key_released_(false),
    first_pressed_(-1)
{
    memset(last_state_, 0, sizeof(last_state_));
}

const MouseInfo* getMouseInfo() {
    return &g_mouse_info;
}

const KeyboardInfo* getKeyboardInfo() {
    return &g_keyboard_info;
}

void resetKeypress() {
    g_keyboard_info.key_pressed_ = g_keyboard_info.key_released_ = false;
}

////////////////////////////////////////////////////////////////////////////////
static bool g_text_active = false;
static bool g_text_wanted = false;
static SDL_Rect g_text_rect = {-1, -1, -1, -1};
static int g_text_cursor = -1;
static std::string g_text;
static std::string g_text_taken;

void beginTextFrame() {
    g_text.clear();
    if (g_text_active && !g_text_wanted) {
        if (g_sdl_window)
            SDL_StopTextInput(g_sdl_window);
        g_text_active = false;
    }
    g_text_wanted = false;
}

void handleTextInput(const char* utf8) {
    if (!g_text_active || !utf8)
        return;
    const unsigned char* s = (const unsigned char*)utf8;
    while (*s) {
        if (*s < 0x80) {
            ++s;
            continue;
        }
        const size_t n = *s >= 0xF0 ? 4 : *s >= 0xE0 ? 3 : *s >= 0xC0 ? 2 : 1;
        size_t k = 1;
        while (k < n && (s[k] & 0xC0) == 0x80)
            ++k;
        if (n > 1 && k == n)
            g_text.append((const char*)s, n);
        s += k;
    }
}

void requestTextInput(float x, float y, float w, float h, float cursor) {
    g_text_wanted = true;
    if (!g_text_active) {
        if (g_sdl_window)
            SDL_StartTextInput(g_sdl_window);
        g_text_active = true;
        g_text_rect.w = -1; // set the area again
    }
    if (!g_sdl_window)
        return;
    int ww = 0, wh = 0;
    SDL_GetWindowSize(g_sdl_window, &ww, &wh);
    SDL_Rect r = {(int)(x * ww), (int)(y * wh), (int)(w * ww), (int)(h * wh)};
    const int c = (int)(cursor * ww);
    if (r.x != g_text_rect.x || r.y != g_text_rect.y || r.w != g_text_rect.w || r.h != g_text_rect.h || c != g_text_cursor) {
        g_text_rect = r;
        g_text_cursor = c;
        SDL_SetTextInputArea(g_sdl_window, &r, c);
    }
}

bool textInputActive() { return g_text_active; }

const char* takeTextInput() {
    g_text_taken.swap(g_text);
    g_text.clear();
    return g_text_taken.c_str();
}

////////////////////////////////////////////////////////////////////////////////
static int sdl2idx(int button) {
    switch(button) {
        case SDL_BUTTON_LEFT: return 0;
        case SDL_BUTTON_MIDDLE: return 1;
        case SDL_BUTTON_RIGHT: return 2;
        case SDL_BUTTON_X1: return 3;
        case SDL_BUTTON_X2: return 4;
        default: return -1;
    }
}

void setScriptedInput(bool enabled) { g_scripted = enabled; }
bool isScriptedInput() { return g_scripted; }

void scriptedMouseMove(int x, int y) {
    MouseInfo* mi = &g_mouse_info;
    mi->rel_x_ = (float)x - mi->x_;
    mi->rel_y_ = (float)y - mi->y_;
    mi->x_ = (float)x;
    mi->y_ = (float)y;
}

void scriptedMouseButton(int index, bool down) {
    if(index >= 0 && index < MouseInfo::NUM_BUTTONS)
        g_scripted_buttons[index] = down;
}

void scriptedKey(int scancode, bool down) {
    if(scancode > 0 && scancode < SDL_SCANCODE_COUNT)
        g_scripted_keys[scancode] = down;
}

void handleMouseMotion(const SDL_Event* event) {
    assert(event);
    if(g_scripted)
        return;

    MouseInfo* mi = &g_mouse_info;
    mi->x_ = (float)event->motion.x;
    mi->y_ = (float)event->motion.y;
    mi->rel_x_ = (float)event->motion.xrel;
    mi->rel_y_ = (float)event->motion.yrel;
}

void handleMouseButton(const SDL_Event* event) {
    assert(event);

    MouseInfo* mi = &g_mouse_info;
    int idx = sdl2idx(event->button.button);
    if(idx != -1 && idx < MouseInfo::NUM_BUTTONS) {
        mi->button_state_[idx] = event->type == SDL_EVENT_MOUSE_BUTTON_UP ? KS_PRESSED : KS_RELEASED;
    }
}

void handleMouseWheel(const SDL_Event* event) {
    assert(event);
    
    MouseInfo* mi = &g_mouse_info;
    mi->wheel_vert_ = (float)event->wheel.y;
    mi->wheel_hor_ = (float)event->wheel.x;

    if(event->wheel.direction == SDL_MOUSEWHEEL_FLIPPED) {
        mi->wheel_vert_ *= -1;
        mi->wheel_hor_ *= -1;
    }
}

void beginUpdateMouseState() {
    MouseInfo* mi = &g_mouse_info;
    mi->rel_x_ = mi->rel_y_ = 0.0f;
    mi->wheel_hor_ = mi->wheel_vert_ = 0.0f;
}

void updateMouseState() {
    MouseInfo* mi = &g_mouse_info;

    float pad_dx = 0, pad_dy = 0;
    gamepadCursorDelta(&pad_dx, &pad_dy);
    if (pad_dx != 0 || pad_dy != 0) {
        int w = 0, h = 0;
        if (g_sdl_window)
            SDL_GetWindowSize(g_sdl_window, &w, &h);
        const float nx = mi->x_ + pad_dx, ny = mi->y_ + pad_dy;
        mi->x_ = nx < 0 ? 0 : (w > 0 && nx > w - 1 ? (float)(w - 1) : nx);
        mi->y_ = ny < 0 ? 0 : (h > 0 && ny > h - 1 ? (float)(h - 1) : ny);
        mi->rel_x_ += pad_dx;
        mi->rel_y_ += pad_dy;
        // the system pointer follows, so a mouse picks up where the pad left
        if (!g_scripted && g_sdl_window)
            SDL_WarpMouseInWindow(g_sdl_window, mi->x_, mi->y_);
    }

    SDL_MouseButtonFlags button_state = SDL_GetMouseState(NULL, NULL);
    int buttons[] = {SDL_BUTTON_LEFT, SDL_BUTTON_MIDDLE, SDL_BUTTON_RIGHT, SDL_BUTTON_X1, SDL_BUTTON_X2 };

    for(unsigned int b=0; b < sizeof(buttons)/sizeof(buttons[0]); ++b) {

        int idx = sdl2idx(buttons[b]);
        if(idx == -1 || idx >= MouseInfo::NUM_BUTTONS)
            continue;

        KeyState prev_ks = mi->button_state_[idx];

        const bool down = (g_scripted ? g_scripted_buttons[idx]
                                      : (button_state & SDL_BUTTON_MASK(buttons[b])) != 0) ||
                          gamepadMouseButton(idx);
        if(down) {
            mi->button_state_[idx] = 
                (prev_ks==KS_FREE||prev_ks==KS_RELEASED) ? KS_PRESSED : KS_HELD;
        } else {
            mi->button_state_[idx] = 
                (prev_ks==KS_HELD||prev_ks==KS_PRESSED) ? KS_RELEASED : KS_FREE;
        }
    }
}

////////////////////////////////////////////////////////////////////////////////
// Keyboard
//

void handleKeyEvent(const SDL_Event* event) {
    KeyboardInfo* ki = &g_keyboard_info;
    if(event->key.down) {
        ki->key_pressed_ = true;
    } else {
        ki->key_released_ = true;
    }
}

void updateKeyboardState() {
    KeyboardInfo* ki = &g_keyboard_info;

    int array_len;
    const bool* state = SDL_GetKeyboardState(&array_len);
    if(g_scripted) {
        state = g_scripted_keys;
        array_len = SDL_SCANCODE_COUNT;
    }
    assert(array_len <= (int)(sizeof(ki->last_state_)/sizeof(ki->last_state_[0])));

    ki->first_pressed_ = -1;

    for(int i=0; i<array_len; ++i) {

        uint8_t ls = ki->last_state_[i];

        if(state[i] || gamepadKey(i)) {
           ls = (ls==KS_FREE||ls==KS_RELEASED) ? KS_PRESSED : KS_HELD;
        } else {
           ls = (ls==KS_HELD||ls==KS_PRESSED) ? KS_RELEASED : KS_FREE;
        }
        ki->last_state_[i] = ls;


        if(ki->first_pressed_==-1 && ls==KS_PRESSED) {
            ki->first_pressed_ = i;
        }
    }
}

} // namespace
