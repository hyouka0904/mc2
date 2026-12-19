// SPDX-License-Identifier: GPL-3.0-only
// Fog of war grid (M4 G9): one bit per terrain vertex. Pure data, no game
// objects, so it can be tested alone (unit_foggrid). The explored grids are
// the host's (code/coop/fog.cpp marks them and sends changed rows); the
// visible grid is each machine's own, for drawing only.
#ifndef COOP_FOGGRID_H
#define COOP_FOGGRID_H

#include <cstdint>
#include <vector>

namespace coop {

class FogGrid {
public:
	static constexpr int kMaxSide = 256;  // vertices per side (the largest map is 120)

	void reset (int side);
	void clear ();
	int side () const { return side_; }
	int rowBytes () const { return (side_ + 7) / 8; }

	bool get (int x, int y) const;
	// sets every vertex within r of (cx, cy), in vertex units; returns how
	// many were new
	int markDisc (int cx, int cy, int r);

	// rows changed since the last takeDirtyRows
	bool rowDirty (int y) const { return (y >= 0) && (y < side_) && dirty_[y]; }
	void clearDirty (int y) { if ((y >= 0) && (y < side_)) dirty_[y] = 0; }

	void packRow (int y, uint8_t* out) const;  // rowBytes() bytes
	// a row from the host; bits beyond side are ignored; returns whether it changed
	bool unpackRow (int y, const uint8_t* in);

	int count () const { return count_; }
	// explored share in thousandths
	int permille () const { return side_ ? (int)((int64_t)count_ * 1000 / ((int64_t)side_ * side_)) : 0; }

private:
	int side_ = 0;
	int count_ = 0;
	std::vector<uint8_t> bits_;   // side_ * side_, one byte per vertex (0/1)
	std::vector<uint8_t> dirty_;  // per row
};

} // namespace coop

#endif
