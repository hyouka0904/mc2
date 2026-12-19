// SPDX-License-Identifier: GPL-3.0-only
#include "foggrid.h"

#include <algorithm>
#include <cstring>

namespace coop {

void FogGrid::reset (int side) {

	side_ = std::max(0, std::min(side, kMaxSide));
	bits_.assign((size_t)side_ * side_, 0);
	dirty_.assign((size_t)side_, 0);
	count_ = 0;
}

void FogGrid::clear () {

	std::fill(bits_.begin(), bits_.end(), 0);
	std::fill(dirty_.begin(), dirty_.end(), 0);
	count_ = 0;
}

bool FogGrid::get (int x, int y) const {

	if ((x < 0) || (y < 0) || (x >= side_) || (y >= side_))
		return false;
	return bits_[(size_t)y * side_ + x] != 0;
}

int FogGrid::markDisc (int cx, int cy, int r) {

	if (r < 0)
		return 0;
	int added = 0;
	const int y0 = std::max(0, cy - r), y1 = std::min(side_ - 1, cy + r);
	for (int y = y0; y <= y1; y++) {
		const int dy = y - cy;
		// widest dx with dx*dx + dy*dy <= r*r
		int w = 0;
		while ((w + 1) * (w + 1) + dy * dy <= r * r)
			w++;
		const int x0 = std::max(0, cx - w), x1 = std::min(side_ - 1, cx + w);
		uint8_t* row = bits_.data() + (size_t)y * side_;
		bool changed = false;
		for (int x = x0; x <= x1; x++) {
			if (!row[x]) {
				row[x] = 1;
				added++;
				changed = true;
			}
		}
		if (changed)
			dirty_[y] = 1;
	}
	count_ += added;
	return added;
}

void FogGrid::packRow (int y, uint8_t* out) const {

	memset(out, 0, rowBytes());
	if ((y < 0) || (y >= side_))
		return;
	const uint8_t* row = bits_.data() + (size_t)y * side_;
	for (int x = 0; x < side_; x++)
		if (row[x])
			out[x >> 3] |= (uint8_t)(1 << (x & 7));
}

bool FogGrid::unpackRow (int y, const uint8_t* in) {

	if ((y < 0) || (y >= side_))
		return false;
	uint8_t* row = bits_.data() + (size_t)y * side_;
	bool changed = false;
	for (int x = 0; x < side_; x++) {
		const uint8_t v = (in[x >> 3] >> (x & 7)) & 1;
		if (row[x] != v) {
			count_ += v ? 1 : -1;
			row[x] = v;
			changed = true;
		}
	}
	return changed;
}

} // namespace coop
