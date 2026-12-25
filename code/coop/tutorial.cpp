// SPDX-License-Identifier: GPL-3.0-only
#include "tutorial.h"
#include "fittext.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace coop {

static int ToInt(const std::string& v)
{
	return (int)std::strtol(v.c_str(), nullptr, 10);
}

// "click", "time 12", "event stats 25"; anything else is a click
static void ParseNext(const std::string& value, TutorialStep& s)
{
	s.next = NEXT_CLICK;
	s.seconds = 0;
	s.event[0] = 0;
	char word[16] = "", name[16] = "";
	int seconds = 0;
	const int n = std::sscanf(value.c_str(), "%15s %15s %d", word, name, &seconds);
	if (n >= 2 && std::strcmp(word, "time") == 0) {
		s.next = NEXT_TIME;
		s.seconds = ToInt(name);
		if (s.seconds <= 0)
			s.seconds = kMissionStepSeconds;
	}
	else if (n >= 2 && std::strcmp(word, "event") == 0) {
		s.next = NEXT_EVENT;
		std::strncpy(s.event, name, sizeof(s.event) - 1);
		s.seconds = (n >= 3 && seconds > 0) ? seconds : 0;
	}
}

Tutorial TutorialOnScreen(const Tutorial& all, const char* screen)
{
	Tutorial out;
	std::memset(&out, 0, sizeof(out));
	for (int i = 0; i < all.count; ++i)
		if (std::strcmp(all.steps[i].screen, screen) == 0)
			out.steps[out.count++] = all.steps[i];
	return out;
}

bool ParseTutorial(const char* text, size_t len, Tutorial& out)
{
	std::memset(&out, 0, sizeof(out));
	if (!text || len < 6 || std::strncmp(text, "FITini", 6) != 0)
		return false;
	Tutorial all;
	std::memset(&all, 0, sizeof(all));
	bool present[kMaxTutorialSteps] = {};
	TutorialStep* cur = nullptr;
	ForEachLine(text, len, [&](const std::string& line) {
		if (line.empty() || line == "FITini" || line == "FITend")
			return;
		const std::string block = BlockName(line);
		if (!block.empty()) {
			cur = nullptr;
			if (block.compare(0, 4, "Step") == 0 && block.size() > 4) {
				const int i = ToInt(block.substr(4));
				if (i >= 0 && i < kMaxTutorialSteps) {
					cur = &all.steps[i];
					present[i] = true;
				}
			}
			return;
		}
		std::string key, value;
		if (!cur || !KeyValue(line, key, value))
			return;
		if (key == "Screen") {
			std::strncpy(cur->screen, value.c_str(), sizeof(cur->screen) - 1);
		} else if (key == "X") cur->x = ToInt(value);
		else if (key == "Y") cur->y = ToInt(value);
		else if (key == "W") cur->w = ToInt(value);
		else if (key == "H") cur->h = ToInt(value);
		else if (key == "Text") cur->textId = ToInt(value);
		else if (key == "Next") ParseNext(value, *cur);
	});
	for (int i = 0; i < kMaxTutorialSteps && present[i]; ++i) {
		TutorialStep s = all.steps[i];
		if (s.textId <= 0)
			continue;
		if (!s.screen[0])
			std::strcpy(s.screen, "room");
		// keep the frame inside the 800x600 window
		if (s.x < 0) s.x = 0;
		if (s.y < 0) s.y = 0;
		if (s.w < 0) s.w = 0;
		if (s.h < 0) s.h = 0;
		if (s.x > 800) s.x = 800;
		if (s.y > 600) s.y = 600;
		if (s.x + s.w > 800) s.w = 800 - s.x;
		if (s.y + s.h > 600) s.h = 600 - s.y;
		out.steps[out.count++] = s;
	}
	return true;
}

} // namespace coop
