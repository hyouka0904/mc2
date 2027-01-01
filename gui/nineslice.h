//***************************************************************************
// Cuts a picture in nine so that it fills a box of any size: the corners keep
// their size, the edges stretch one way, the middle both ways. Plain maths, no
// drawing (gui/uiskin.cpp draws, tests/unit/test_nineslice.cpp checks).
//***************************************************************************

#ifndef NINESLICE_H
#define NINESLICE_H

namespace nineslice {

// Picture pixels that belong to the corners and edges.
struct Margins {
	float left, top, right, bottom;
};

// Cut lines along one axis: on the screen (pixels) and in the picture (0..1).
struct Cuts {
	float screen[4];
	float picture[4];
};

// from, to: the box on the screen; size: the picture's pixels; scale: screen
// pixels per picture pixel. A box too small for both margins shrinks them.
inline Cuts Cut (float from, float to, float size, float marginA, float marginB, float scale) {
	float a = marginA * scale, b = marginB * scale;
	const float room = to - from;
	if (a + b > room) {
		const float shrink = room / (a + b);
		a *= shrink;
		b *= shrink;
	}
	return Cuts{{from, from + a, to - b, to}, {0.0f, marginA / size, 1.0f - marginB / size, 1.0f}};
}

} // namespace nineslice

#endif
