// SPDX-License-Identifier: GPL-3.0-only
#ifndef GAMEOS_INPUT_SCRIPT_H
#define GAMEOS_INPUT_SCRIPT_H

// Scripted input for automated tests (command line -input-script <file>).
//
// One event per line, '#' starts a comment:
//
//   <frame> move <x> <y>          put the mouse cursor at window pixel x,y
//   <frame> down <button>         press  left | middle | right
//   <frame> up <button>           release
//   <frame> click <button>        press now, release two frames later
//   <frame> wheel <notches>       turn the wheel: up is positive
//   <frame> keydown <key>         key names as SDL spells them: Escape,
//   <frame> keyup <key>           Return, Space, A, F1, Left, ...
//   <frame> key <key>             press now, release two frames later
//   <frame> text <utf-8 text>     what an input method commits (only reaches
//                                 an edit box that has asked for text input)
//   <frame> paddown <button>      gamepad button: a b x y lb rb back start
//   <frame> padup <button>                        up down left right (d-pad)
//   <frame> pad <button>          press now, release two frames later
//   <frame> padaxis <axis> <v>    leftx lefty rightx righty (-1..1, down and
//                                 right positive), lt rt (0..1); stays set
//   <frame> wait <text>           hold the script until a line holding text
//                                 is printed (stdout or stderr) after the
//                                 line that met the previous wait (lines
//                                 printed before the script gets there count)
//   <frame> buttons               print the shown buttons' ids and middles
//                                 (for writing scripts)
//   <frame> button <id>           hold the script until a button with that
//                                 GUI id is shown, then point at its middle
//                                 and click it (press 10 frames later,
//                                 release 2 after that)
//   <frame> point unit <number>   hold the script until that unit ([track]
//   <frame> point enemy           number) or an enemy unit is in view, then
//                                 point at it (no click)
//   <frame> quit                  end the run after this frame, as
//                                 -exit-after does (tests: right after a
//                                 wait, so a run takes no longer than it must)
//
// A wait or button that holds the script moves every later event (and
// -exit-after) back by as many frames as it held, so frame numbers after it
// count from the moment the game got there.
//
// While a script is active the real mouse and keyboard are ignored, so a run
// does not depend on where the host's pointer happens to be.

#include <stdint.h>
#include <string>
#include <vector>

namespace input_script {

enum class Type { Move, ButtonDown, ButtonUp, Wheel, KeyDown, KeyUp, Text, PadDown, PadUp, PadAxis, Wait, PointAtButton, ListButtons, Quit };

struct Event {
    uint32_t frame = 0;
    Type type = Type::Move;
    int x = 0, y = 0;   // Move
    int button = 0;     // 0 left, 1 middle, 2 right; gamepad::Button / Axis for pads;
                        // the GUI id for PointAtButton (or a unit id,
                        // gos_script.h); for Wait its number
                        // among the script's waits (from 0)
    float value = 0;    // PadAxis, Wheel
    std::string key;    // KeyDown / KeyUp; the text for Text and Wait
    int optional = 0;   // 'button? <id>': the click's events share this number (from 1);
                        // they are skipped when the button does not come within
                        // kOptionalButtonFrames
};

const uint32_t kOptionalButtonFrames = 60;

// Events are returned sorted by frame (stable for equal frames). On error
// returns false and sets *error to "line N: reason".
bool parse(const std::string& text, std::vector<Event>& out, std::string* error);
bool load_file(const std::string& path, std::vector<Event>& out, std::string* error);

// Hands out the events of each frame in order.
class Player {
public:
    explicit Player(std::vector<Event> events) : events_(std::move(events)) {}
    // Says whether a Wait or PointAtButton event can happen now; may fill
    // in the event (the button's position in x, y).
    typedef bool (*Ready)(Event& e);
    // Events scheduled for `frame` (and any earlier ones not yet returned).
    // Without `ready`, Wait and PointAtButton events never hold.
    std::vector<Event> take(uint32_t frame, Ready ready = nullptr);
    // Frames the script has been held so far
    uint32_t delay() const { return delay_; }
    bool hasHolds() const;
    // The Wait or PointAtButton event holding the script now, or null
    const Event* held() const { return held_ ? &events_[next_] : nullptr; }
    // The next Wait event not yet returned and its index, or null
    const Event* nextWait(size_t* index) const;
    bool finished() const { return next_ >= events_.size(); }
    const std::vector<Event>& events() const { return events_; }
    bool empty() const { return events_.empty(); }

private:
    std::vector<Event> events_;
    size_t next_ = 0;
    uint32_t delay_ = 0;
    bool held_ = false;
    size_t holdIndex_ = (size_t)-1;	// the optional button being waited for
    uint32_t holdSince_ = 0;
    int skip_ = 0;					// the optional click given up
};

} // namespace input_script

#endif
