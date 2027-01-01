// How a picture is cut in nine to fill a box (gui/nineslice.h).

#include "mc2test.h"
#include "nineslice.h"

using nineslice::Cut;
using nineslice::Cuts;

static void CheckCuts(const Cuts& cuts, float s0, float s1, float s2, float s3, float p1, float p2)
{
	const float screen[4] = {s0, s1, s2, s3}, picture[4] = {0.0f, p1, p2, 1.0f};
	for (int i = 0; i < 4; i++) {
		CHECK_NEAR(cuts.screen[i], screen[i], 0.001f);
		CHECK_NEAR(cuts.picture[i], picture[i], 0.001f);
	}
}

TEST(corners_keep_their_size)
{
	CheckCuts(Cut(100, 300, 40, 10, 8, 1), 100, 110, 292, 300, 0.25f, 0.8f);
	// a picture in double resolution: half as large on the screen
	CheckCuts(Cut(100, 300, 40, 10, 8, 0.5f), 100, 105, 296, 300, 0.25f, 0.8f);
}

TEST(no_margins_stretch_the_whole_picture)
{
	CheckCuts(Cut(0, 50, 40, 0, 0, 1), 0, 0, 50, 50, 0, 1);
}

TEST(small_box_shrinks_the_corners_in_proportion)
{
	CheckCuts(Cut(0, 9, 40, 12, 6, 1), 0, 6, 6, 9, 0.3f, 0.85f);
}

