#ifndef GOS_INPUT_H
#define GOS_INPUT_H

#include <stdint.h>

union SDL_Event;

namespace input {

enum KeyState {
    KS_FREE = 0, // in not pressed state
    KS_PRESSED, // just pressed
    KS_HELD,    // in pressed state 
    KS_RELEASED // just released
};

struct MouseInfo {
    MouseInfo();

    static const int NUM_BUTTONS = 5;
    float x_;
    float y_;
    float rel_x_;
    float rel_y_;
    float wheel_vert_;
    float wheel_hor_;
    KeyState button_state_[NUM_BUTTONS];
};

struct KeyboardInfo {
    KeyboardInfo();
    bool key_pressed_;
    bool key_released_;
    uint32_t first_pressed_;
    uint8_t last_state_[512];
};

const MouseInfo* getMouseInfo();
const KeyboardInfo* getKeyboardInfo();

void handleMouseMotion(const SDL_Event* event);
void handleMouseButton(const SDL_Event* event);
void handleMouseWheel(const SDL_Event* event);
void beginUpdateMouseState();
void updateMouseState();

void handleKeyEvent(const SDL_Event* event);
void updateKeyboardState();

void resetKeypress();

// Text input (input methods, keyboard layouts with non-ASCII characters).
// beginTextFrame() runs at the start of each frame: it drops last frame's
// text and stops text input when nobody asked for it during that frame.
void beginTextFrame();
void handleTextInput(const char* utf8);
// x, y, w, h and cursor (x offset in the rectangle) are fractions of the
// window, so the input method's window shows next to the edit box.
void requestTextInput(float x, float y, float w, float h, float cursor);
bool textInputActive();
// Characters committed since the frame began; ASCII is left out because
// keys already give it (gos_GetKey). Each call takes the text.
const char* takeTextInput();

// Scripted input for automated tests (-input-script). While enabled, the real
// mouse position, mouse buttons and keyboard are ignored and these calls
// define the state instead. Take effect on the next update*State().
void setScriptedInput(bool enabled);
bool isScriptedInput();
void scriptedMouseMove(int x, int y);
void scriptedMouseButton(int index, bool down); // 0 left, 1 middle, 2 right
void scriptedKey(int scancode, bool down);

// Gamepads (F10, gos_gamepad.cpp; layout in utils/gamepad_map.h). The pad
// presses the mouse buttons and keys of its layout and moves the cursor;
// updateGamepad() runs before update*State() each frame.
void initGamepads();
void handleGamepadEvent(const SDL_Event* event);
void updateGamepad(float screen_height);
void setGamepadEnabled(bool enabled);
void setGamepadCursorSpeed(float speed);
bool gamepadMouseButton(int index);
void gamepadCursorDelta(float* dx, float* dy);
bool gamepadKey(int scancode);
void scriptedPadButton(int button, bool down);
void scriptedPadAxis(int axis, float value);

}

#endif //GOS_INPUT_H
