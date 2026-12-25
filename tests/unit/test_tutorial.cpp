// SPDX-License-Identifier: GPL-3.0-only
// Mode tutorial data (code/coop/tutorial.h): data/tutorial/*.fit.
#include "mc2test.h"
#include "tutorial.h"

#include <cstdio>
#include <cstring>
#include <string>

using namespace coop;

static std::string ReadRepoFile(const char* rel)
{
	std::string path = std::string(MC2_SOURCE_DIR) + "/" + rel;
	std::string out;
	if (FILE* f = std::fopen(path.c_str(), "rb")) {
		char buf[4096];
		size_t n;
		while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0)
			out.append(buf, n);
		std::fclose(f);
	}
	return out;
}

TEST(steps_in_block_order)
{
	const char text[] =
		"FITini\r\n"
		"[Step1]\r\n"
		"l Text = 200\r\n"
		"st Screen = \"room\"   // a comment\r\n"
		"[Step0]\r\n"
		"l X = 10\r\nl Y = 20\r\nl W = 30\r\nl H = 40\r\n"
		"l Text = 100\r\n"
		"st Next = \"click\"\r\n"
		"FITend\r\n";
	Tutorial t;
	CHECK(ParseTutorial(text, sizeof(text) - 1, t));
	CHECK_EQ(t.count, 2);
	CHECK_EQ(t.steps[0].textId, 100);
	CHECK_EQ(t.steps[0].x, 10);
	CHECK_EQ(t.steps[0].h, 40);
	CHECK_EQ(std::string(t.steps[0].screen), std::string("room"));	// default
	CHECK_EQ(t.steps[1].textId, 200);
	CHECK_EQ((int)t.steps[1].next, (int)NEXT_CLICK);
}

TEST(next_conditions_and_screens)
{
	const char text[] =
		"FITini\n"
		"[Step0]\nl Text = 1\nst Next = \"time 12\"\nst Screen = \"mission\"\n"
		"[Step1]\nl Text = 2\nst Next = \"event stats 25\"\nst Screen = \"mission\"\n"
		"[Step2]\nl Text = 3\nst Next = \"event supply\"\n"
		"[Step3]\nl Text = 4\nst Next = \"time\"\n"
		"[Step4]\nl Text = 5\nst Next = \"time 0\"\nst Screen = \"mission\"\n"
		"[Step5]\nl Text = 6\nst Next = \"later\"\n"
		"FITend\n";
	Tutorial t;
	CHECK(ParseTutorial(text, sizeof(text) - 1, t));
	CHECK_EQ(t.count, 6);
	CHECK_EQ((int)t.steps[0].next, (int)NEXT_TIME);
	CHECK_EQ(t.steps[0].seconds, 12);
	CHECK_EQ((int)t.steps[1].next, (int)NEXT_EVENT);
	CHECK_EQ(std::string(t.steps[1].event), std::string("stats"));
	CHECK_EQ(t.steps[1].seconds, 25);
	CHECK_EQ((int)t.steps[2].next, (int)NEXT_EVENT);
	CHECK_EQ(t.steps[2].seconds, 0);			// waits for the event alone
	CHECK_EQ((int)t.steps[3].next, (int)NEXT_CLICK);	// "time" without seconds
	CHECK_EQ(t.steps[4].seconds, kMissionStepSeconds);
	CHECK_EQ((int)t.steps[5].next, (int)NEXT_CLICK);
	const Tutorial room = TutorialOnScreen(t, "room"), mission = TutorialOnScreen(t, "mission");
	CHECK_EQ(room.count, 3);
	CHECK_EQ(room.steps[0].textId, 3);
	CHECK_EQ(mission.count, 3);
	CHECK_EQ(mission.steps[2].textId, 5);
	CHECK_EQ(TutorialOnScreen(t, "logistics").count, 0);
}

TEST(gap_ends_the_list_and_textless_steps_drop)
{
	const char text[] =
		"FITini\n[Step0]\nl Text = 1\n[Step1]\nl X = 5\n[Step2]\nl Text = 3\n[Step4]\nl Text = 5\nFITend\n";
	Tutorial t;
	CHECK(ParseTutorial(text, sizeof(text) - 1, t));
	CHECK_EQ(t.count, 2);		// step 1 has no text, step 4 follows a gap
	CHECK_EQ(t.steps[1].textId, 3);
}

TEST(frame_kept_inside_the_window)
{
	const char text[] = "FITini\n[Step0]\nl X = -5\nl Y = 590\nl W = 900\nl H = 50\nl Text = 7\n";
	Tutorial t;
	CHECK(ParseTutorial(text, sizeof(text) - 1, t));
	CHECK_EQ(t.count, 1);
	CHECK_EQ(t.steps[0].x, 0);
	CHECK_EQ(t.steps[0].w, 800);
	CHECK_EQ(t.steps[0].y + t.steps[0].h, 600);
}

TEST(not_a_fit_file)
{
	Tutorial t;
	CHECK(!ParseTutorial("hello", 5, t));
	CHECK_EQ(t.count, 0);
	CHECK(!ParseTutorial(nullptr, 0, t));
}

TEST(shipped_rogue_tutorials)
{
	const std::string table = ReadRepoFile("res/strings/strings.res.h");
	for (const char* name : {"data/tutorial/rogue_assault.fit", "data/tutorial/rogue_defense.fit"}) {
		const std::string text = ReadRepoFile(name);
		Tutorial t;
		CHECK(ParseTutorial(text.data(), text.size(), t));
		CHECK_EQ(t.count, 7);
		for (int i = 0; i < t.count; ++i)
			CHECK(table.find("= " + std::to_string(t.steps[i].textId) + ",") != std::string::npos);
	}
}

TEST(shipped_coop_tutorial)
{
	const std::string text = ReadRepoFile("data/tutorial/coop.fit");
	CHECK(!text.empty());
	Tutorial t;
	CHECK(ParseTutorial(text.data(), text.size(), t));
	CHECK_EQ(t.count, 9);
	// the strings exist in the English table; the first five frame part of
	// the room, the rest are cards in the middle
	const std::string table = ReadRepoFile("res/strings/strings.res.h");
	for (int i = 0; i < t.count; ++i) {
		CHECK((t.steps[i].w > 0 && t.steps[i].h > 0) == (i < 5));
		CHECK(table.find("= " + std::to_string(t.steps[i].textId) + ",") != std::string::npos);
	}
	// six in the room, three in the first mission (by time or event)
	CHECK_EQ(TutorialOnScreen(t, "room").count, 6);
	const Tutorial mission = TutorialOnScreen(t, "mission");
	CHECK_EQ(mission.count, 3);
	for (int i = 0; i < mission.count; ++i)
		CHECK(mission.steps[i].next != NEXT_CLICK);
}

