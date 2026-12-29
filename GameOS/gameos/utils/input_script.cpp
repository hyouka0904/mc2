// SPDX-License-Identifier: GPL-3.0-only
#include "input_script.h"

#include <cstdio>
#include "gamepad_map.h"
#include "gos_script.h"

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace input_script {

namespace {

bool to_int(const std::string& s, long min_v, long max_v, long& out)
{
    if (s.empty())
        return false;
    errno = 0;
    char* end = nullptr;
    long v = strtol(s.c_str(), &end, 10);
    if (errno || *end || v < min_v || v > max_v)
        return false;
    out = v;
    return true;
}

int button_index(const std::string& name)
{
    if (name == "left") return 0;
    if (name == "middle") return 1;
    if (name == "right") return 2;
    return -1;
}

} // namespace

bool parse(const std::string& text, std::vector<Event>& out, std::string* error)
{
    std::istringstream in(text);
    std::string line;
    int line_no = 0;
    std::vector<Event> events;

    auto fail = [&](const std::string& why) {
        if (error)
            *error = "line " + std::to_string(line_no) + ": " + why;
        return false;
    };

    while (std::getline(in, line)) {
        ++line_no;
        const size_t hash = line.find('#');
        if (hash != std::string::npos)
            line.erase(hash);
        std::istringstream ls(line);
        std::vector<std::string> tok;
        for (std::string t; ls >> t;)
            tok.push_back(t);
        if (tok.empty())
            continue;
        if (tok.size() < 2)
            return fail("expected '<frame> <action> ...'");

        long frame = 0;
        if (!to_int(tok[0], 1, 0x7FFFFFFF, frame))
            return fail("bad frame number '" + tok[0] + "'");
        const std::string& action = tok[1];
        Event e;
        e.frame = (uint32_t)frame;

        if (action == "move") {
            long x, y;
            if (tok.size() != 4 || !to_int(tok[2], 0, 65535, x) || !to_int(tok[3], 0, 65535, y))
                return fail("expected 'move <x> <y>'");
            e.type = Type::Move;
            e.x = (int)x;
            e.y = (int)y;
            events.push_back(e);
        } else if (action == "down" || action == "up" || action == "click") {
            if (tok.size() != 3 || (e.button = button_index(tok[2])) < 0)
                return fail("expected '" + action + " left|middle|right'");
            e.type = action == "up" ? Type::ButtonUp : Type::ButtonDown;
            events.push_back(e);
            if (action == "click") {
                e.type = Type::ButtonUp;
                e.frame += 2;
                events.push_back(e);
            }
        } else if (action == "wheel") {
            char* end = nullptr;
            if (tok.size() != 3 || (e.value = strtof(tok[2].c_str(), &end)) == 0 || *end)
                return fail("expected 'wheel <notches>'");
            e.type = Type::Wheel;
            events.push_back(e);
        } else if (action == "keydown" || action == "keyup" || action == "key") {
            if (tok.size() < 3)
                return fail("expected '" + action + " <key name>'");
            // SDL key names may contain spaces ("Left Shift")
            e.key = tok[2];
            for (size_t i = 3; i < tok.size(); ++i)
                e.key += " " + tok[i];
            e.type = action == "keyup" ? Type::KeyUp : Type::KeyDown;
            events.push_back(e);
            if (action == "key") {
                e.type = Type::KeyUp;
                e.frame += 2;
                events.push_back(e);
            }
        } else if (action == "paddown" || action == "padup" || action == "pad") {
            if (tok.size() != 3 || (e.button = gamepad::button_from_name(tok[2].c_str())) < 0)
                return fail("expected '" + action + " <gamepad button>'");
            e.type = action == "padup" ? Type::PadUp : Type::PadDown;
            events.push_back(e);
            if (action == "pad") {
                e.type = Type::PadUp;
                e.frame += 2;
                events.push_back(e);
            }
        } else if (action == "padaxis") {
            char* end = nullptr;
            if (tok.size() != 4 || (e.button = gamepad::axis_from_name(tok[2].c_str())) < 0)
                return fail("expected 'padaxis <axis> <value>'");
            e.value = strtof(tok[3].c_str(), &end);
            if (*end || e.value < -1.0f || e.value > 1.0f)
                return fail("bad axis value '" + tok[3] + "'");
            e.type = Type::PadAxis;
            events.push_back(e);
        } else if (action == "text") {
            if (tok.size() < 3)
                return fail("expected 'text <text>'");
            e.key = tok[2];
            for (size_t i = 3; i < tok.size(); ++i)
                e.key += " " + tok[i];
            e.type = Type::Text;
            events.push_back(e);
        } else if (action == "wait") {
            if (tok.size() < 3)
                return fail("expected 'wait <text>'");
            e.key = tok[2];
            for (size_t i = 3; i < tok.size(); ++i)
                e.key += " " + tok[i];
            e.type = Type::Wait;
            events.push_back(e);
        } else if (action == "quit") {
            if (tok.size() != 2)
                return fail("expected 'quit'");
            e.type = Type::Quit;
            events.push_back(e);
        } else if (action == "buttons") {
            if (tok.size() != 2)
                return fail("expected 'buttons'");
            e.type = Type::ListButtons;
            events.push_back(e);
        } else if (action == "point") {
            long unit = -1;
            const bool enemy = tok.size() == 3 && tok[2] == "enemy";
            if (!enemy && !(tok.size() == 4 && tok[2] == "unit" && to_int(tok[3], 0, 9999, unit)))
                return fail("expected 'point enemy' or 'point unit <index>'");
            e.type = Type::PointAtButton;
            e.button = (int)(enemy ? kScriptEnemyId : kScriptUnitId + unit);
            events.push_back(e);
        } else if (action == "button" || action == "button?") {
            long id;
            if (tok.size() != 3 || !to_int(tok[2], 0, 0x7FFFFFFF, id))
                return fail("expected 'button <id>'");
            e.type = Type::PointAtButton;
            e.button = (int)id;
            static int optionals = 0;
            if (action == "button?")
                e.optional = ++optionals;
            events.push_back(e);
            Event press;
            press.optional = e.optional;
            press.frame = e.frame + 10;
            press.type = Type::ButtonDown;
            events.push_back(press);
            press.frame += 2;
            press.type = Type::ButtonUp;
            events.push_back(press);
        } else {
            return fail("unknown action '" + action + "'");
        }
    }

    std::stable_sort(events.begin(), events.end(),
                     [](const Event& a, const Event& b) { return a.frame < b.frame; });
    int waits = 0;
    for (Event& e : events)
        if (e.type == Type::Wait)
            e.button = waits++;   // its number among the waits
    out.swap(events);
    return true;
}

bool load_file(const std::string& path, std::vector<Event>& out, std::string* error)
{
    std::ifstream f(path.c_str(), std::ios::binary);
    if (!f) {
        if (error)
            *error = "cannot open " + path;
        return false;
    }
    std::stringstream ss;
    ss << f.rdbuf();
    if (!parse(ss.str(), out, error)) {
        if (error)
            *error = path + ": " + *error;
        return false;
    }
    return true;
}

std::vector<Event> Player::take(uint32_t frame, Ready ready)
{
    std::vector<Event> due;
    held_ = false;
    while (next_ < events_.size() && events_[next_].frame + delay_ <= frame) {
        Event& e = events_[next_];
        if (e.optional && e.optional == skip_) {	// the rest of a click given up
            ++next_;
            continue;
        }
        if (e.type == Type::Wait || e.type == Type::PointAtButton) {
            if (ready && !ready(e)) {
                if (e.optional) {
                    if (holdIndex_ != next_) {
                        holdIndex_ = next_;
                        holdSince_ = frame;
                    }
                    if (frame - holdSince_ >= kOptionalButtonFrames) {
                        fprintf(stderr, "[input] no button %d: skipped\n", e.button);
                        skip_ = e.optional;
                        delay_ = frame - e.frame;
                        ++next_;
                        continue;
                    }
                }
                // held: everything after it moves back a frame
                delay_ = frame - e.frame + 1;
                held_ = true;
                break;
            }
            delay_ = frame - e.frame;
        }
        due.push_back(e);
        ++next_;
    }
    return due;
}

const Event* Player::nextWait(size_t* index) const
{
    for (size_t i = next_; i < events_.size(); ++i)
        if (events_[i].type == Type::Wait) {
            *index = i;
            return &events_[i];
        }
    return nullptr;
}

bool Player::hasHolds() const
{
    for (const Event& e : events_)
        if (e.type == Type::Wait || e.type == Type::PointAtButton)
            return true;
    return false;
}

} // namespace input_script
