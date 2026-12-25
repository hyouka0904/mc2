// SPDX-License-Identifier: GPL-3.0-only
// Map generator (ROADMAP M4): see mapgen.h. Integer arithmetic only, and no
// container whose order depends on the standard library's implementation.
#include "gen/mapgen.h"

#include <cstdio>
#include <cstring>
#include <queue>
#include <utility>

namespace gen {

namespace {

// heights are kept in 1/16 world unit
inline int W(int worldUnits) { return worldUnits * 16; }
const int kBaseHeight = 200;

uint32_t Mix(uint32_t x)
{
	x ^= x >> 16;
	x *= 0x7feb352dU;
	x ^= x >> 15;
	x *= 0x846ca68bU;
	x ^= x >> 16;
	return x;
}

uint32_t Hash3(uint32_t seed, int a, int b)
{
	return Mix(seed ^ Mix((uint32_t)a * 0x9E3779B1U ^ Mix((uint32_t)b + 0x632BE5ABU)));
}

struct Rng {
	uint64_t s;
	explicit Rng(uint32_t seed) : s(((uint64_t)seed << 32) ^ 0x853c49e6748fea9bULL) { next(); next(); }
	uint32_t next()
	{
		s = s * 6364136223846793005ULL + 1442695040888963407ULL;
		const uint32_t x = (uint32_t)(((s >> 18) ^ s) >> 27);
		const uint32_t rot = (uint32_t)(s >> 59);
		return (x >> rot) | (x << ((32 - rot) & 31));
	}
	// lo..hi inclusive
	int range(int lo, int hi) { return hi <= lo ? lo : lo + (int)(next() % (uint32_t)(hi - lo + 1)); }
	bool percent(int p) { return (int)(next() % 100) < p; }
};

int Clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
int Abs(int v) { return v < 0 ? -v : v; }
int Max(int a, int b) { return a > b ? a : b; }
int Min(int a, int b) { return a < b ? a : b; }

// --- G1 heights -----------------------------------------------------------------

int Lattice(uint32_t seed, int x, int y) { return (int)(Hash3(seed, x, y) & 8191) - 4096; }

// t 0..4096 -> 0..4096 (3t^2 - 2t^3)
int Smooth(int t) { return (int)((int64_t)t * t * (3 * 4096 - 2 * t) / (4096LL * 4096)); }

int Lerp(int a, int b, int t) { return a + (int)((int64_t)(b - a) * t / 4096); }

// -4096..4096
int ValueNoise(uint32_t seed, int r, int c, int period)
{
	const int lr = r / period, lc = c / period;
	const int tr = Smooth((r % period) * 4096 / period);
	const int tc = Smooth((c % period) * 4096 / period);
	const int top = Lerp(Lattice(seed, lr, lc), Lattice(seed, lr, lc + 1), tc);
	const int bottom = Lerp(Lattice(seed, lr + 1, lc), Lattice(seed, lr + 1, lc + 1), tc);
	return Lerp(top, bottom, tr);
}

// about -8192..8192
int Fbm(uint32_t seed, int r, int c, int period, int octaves)
{
	int sum = 0;
	for (int k = 0; k < octaves; k++) {
		sum += ValueNoise(seed + 101u * (uint32_t)k, r, c, period) / (1 << k);
		period = Max(2, period / 2);
	}
	return sum;
}

// 0..4096, sharp near the top: the crest lines of ridged noise
int Ridge(uint32_t seed, int r, int c, int period)
{
	const int v = 4096 - Abs(ValueNoise(seed, r, c, period));
	return (int)((int64_t)v * v / 4096);
}

// 16 directions, 1000 * (cos, sin)
const int kDirs[16][2] = {{1000, 0}, {924, 383}, {707, 707}, {383, 924}, {0, 1000}, {-383, 924},
	{-707, 707}, {-924, 383}, {-1000, 0}, {-924, -383}, {-707, -707}, {-383, -924}, {0, -1000},
	{383, -924}, {707, -707}, {924, -383}};

struct Shape {
	uint32_t s1, s2, s3, s4;
	int dir;
	int mountains;	// 0..4096: how much of the map the ranges may cover
};

// mountain ranges on every landform: ridged crests where a slow noise
// allows them; their steep cores cannot be walked, the roads go round
int Mountains(const Shape& sh, int r, int c)
{
	const int mask = Clamp(ValueNoise(sh.s4, r, c, 48) + sh.mountains - 2048, 0, 2048);
	if (mask == 0)
		return 0;
	const int ridge = Max(0, Ridge(sh.s3, r, c, 28) - 2600);	// 0..1496
	return (int)((int64_t)ridge * mask / 2048 * W(800) / 1496);
}

int TemplateHeight(int templ, const Shape& sh, int r, int c)
{
	switch (templ) {
	case TEMPLATE_PLAINS:
		return (int)((int64_t)Fbm(sh.s1, r, c, 32, 4) * W(160) / 8192);
	case TEMPLATE_HILLS: {
		const int ridge = Max(0, Ridge(sh.s2, r, c, 40) - 2900);
		return W(120) + (int)((int64_t)Fbm(sh.s1, r, c, 32, 5) * W(700) / 8192)
			+ (int)((int64_t)ridge * W(400) / 1196);
	}
	case TEMPLATE_CANYON: {
		// mesas: high ground cut by low channels
		const int f = Fbm(sh.s1, r, c, 48, 4);
		const int t = Clamp((f - 400) * 4096 / 1400, 0, 4096);
		return (int)((int64_t)Smooth(t) * W(450) / 4096) + (int)((int64_t)Fbm(sh.s2, r, c, 16, 3) * W(80) / 8192);
	}
	case TEMPLATE_VALLEY: {
		// a valley across the map, its sides rising gently
		const int dx = kDirs[sh.dir][0], dy = kDirs[sh.dir][1];
		const int d = Abs((c - kSide / 2) * dy - (r - kSide / 2) * dx) / 1000;
		const int wobble = ValueNoise(sh.s2, r, c, 24) / 512;	// -8..8 vertices
		const int side = Clamp(d + wobble - 7, 0, 40);
		return side * W(14) + (int)((int64_t)Fbm(sh.s1, r, c, 32, 4) * W(300) / 8192);
	}
	case TEMPLATE_PLATEAU:
	default: {
		const int f = Fbm(sh.s1, r, c, 40, 4) + 8192;		// 0..16384
		const int level = Clamp(f / 4096, 0, 3);
		const int frac = f - level * 4096;
		const int ramp = (level < 3 && frac > 3000) ? Smooth((frac - 3000) * 4096 / 1096) : 0;
		return level * W(160) + (int)((int64_t)ramp * W(160) / 4096)
			+ (int)((int64_t)Fbm(sh.s2, r, c, 16, 3) * W(80) / 8192);
	}
	}
}

// --- helpers ----------------------------------------------------------------------

int& H(GeneratedMap& m, int r, int c) { return m.height[r * kSide + c]; }
int Hc(const GeneratedMap& m, int r, int c) { return m.height[Clamp(r, 0, kSide - 1) * kSide + Clamp(c, 0, kSide - 1)]; }

// height (1/16 unit) at a cell's centre, bilinear between the vertices
int CellHeightH(const GeneratedMap& m, int r, int c)
{
	int vr = (2 * r + 1) / 6, vc = (2 * c + 1) / 6;
	int fr = (2 * r + 1) % 6, fc = (2 * c + 1) % 6;
	if (vr >= kSide - 1) { vr = kSide - 2; fr = 6; }
	if (vc >= kSide - 1) { vc = kSide - 2; fc = 6; }
	const int64_t h00 = Hc(m, vr, vc), h01 = Hc(m, vr, vc + 1), h10 = Hc(m, vr + 1, vc), h11 = Hc(m, vr + 1, vc + 1);
	return (int)((h00 * (6 - fc) * (6 - fr) + h01 * fc * (6 - fr) + h10 * (6 - fc) * fr + h11 * fc * fr) / 36);
}

// passable below 33 degrees (tan 33 = 0.6494): the gradient at the cell
// centre, times 6 * 16 * 128 = 12288, against 0.6494 * 12288 = 7980
bool CellWalkable(const GeneratedMap& m, int r, int c)
{
	int vr = (2 * r + 1) / 6, vc = (2 * c + 1) / 6;
	int fr = (2 * r + 1) % 6, fc = (2 * c + 1) % 6;
	if (vr >= kSide - 1) { vr = kSide - 2; fr = 6; }
	if (vc >= kSide - 1) { vc = kSide - 2; fc = 6; }
	const int64_t h00 = Hc(m, vr, vc), h01 = Hc(m, vr, vc + 1), h10 = Hc(m, vr + 1, vc), h11 = Hc(m, vr + 1, vc + 1);
	const int64_t gx = (6 - fr) * (h01 - h00) + fr * (h11 - h10);
	const int64_t gy = (6 - fc) * (h10 - h00) + fc * (h11 - h01);
	return gx * gx + gy * gy <= 7980LL * 7980LL;
}

Point VertexCell(int vr, int vc) { Point p; p.r = vr * kCellsPerVertex + 1; p.c = vc * kCellsPerVertex + 1; return p; }

// world offset (y north) from a cell -> cell
Point Offset(const Point& p, int dx, int dy)
{
	Point q;
	q.r = Clamp(p.r - dy * kCellsPerVertex / kWorldPerVertex, 1, kCellSide - 2);
	q.c = Clamp(p.c + dx * kCellsPerVertex / kWorldPerVertex, 1, kCellSide - 2);
	return q;
}

int Dist2(const Point& a, const Point& b) { return (a.r - b.r) * (a.r - b.r) + (a.c - b.c) * (a.c - b.c); }

// world coordinates times 3 (exact)
int X3(const Point& p) { return -3 * kHalf + (2 * p.c + 1) * 64; }
int Y3(const Point& p) { return 3 * kHalf - (2 * p.r + 1) * 64; }

std::string Thirds(int v3)
{
	// v3 / 3 with six decimals, as %f would print it
	const bool neg = v3 < 0;
	const int a = Abs(v3);
	static const char* const kFrac[3] = {"000000", "333333", "666667"};
	char buf[32];
	snprintf(buf, sizeof(buf), "%s%d.%s", (neg && a != 0) ? "-" : "", a / 3, kFrac[a % 3]);
	return buf;
}

std::string Whole(int v)
{
	char buf[24];
	snprintf(buf, sizeof(buf), "%d.000000", v);
	return buf;
}

// --- G2 pads and roads -----------------------------------------------------------

void Flatten(GeneratedMap& m, int vr, int vc, int radius)
{
	int64_t sum = 0;
	int n = 0;
	for (int r = vr - radius; r <= vr + radius; r++)
		for (int c = vc - radius; c <= vc + radius; c++)
			if ((r - vr) * (r - vr) + (c - vc) * (c - vc) <= radius * radius) {
				sum += Hc(m, r, c);
				n++;
			}
	const int target = (int)(sum / Max(n, 1));
	const int outer = radius + 4;
	for (int r = Max(0, vr - outer); r <= Min(kSide - 1, vr + outer); r++)
		for (int c = Max(0, vc - outer); c <= Min(kSide - 1, vc + outer); c++) {
			const int d2 = (r - vr) * (r - vr) + (c - vc) * (c - vc);
			if (d2 > outer * outer)
				continue;
			int w = 4096;	// weight of the pad height
			if (d2 > radius * radius) {
				// linear in the distance, without a square root: d2 between r^2 and outer^2
				w = (int)((int64_t)(outer * outer - d2) * 4096 / (outer * outer - radius * radius));
				w = Smooth(w);
			}
			H(m, r, c) = Lerp(H(m, r, c), target, w);
		}
}

// A* over the vertices, steep steps cost more: the road follows the land
std::vector<int> RoadPath(const GeneratedMap& m, int fromR, int fromC, int toR, int toC)
{
	const int n = kSide * kSide;
	std::vector<int> cost(n, 0x7fffffff), prev(n, -1);
	typedef std::pair<int, int> Item;	// (estimate, vertex): distinct or equal pairs, so the order is defined
	std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
	const int start = fromR * kSide + fromC, goal = toR * kSide + toC;
	auto estimate = [&](int v) {
		const int dr = Abs(v / kSide - toR), dc = Abs(v % kSide - toC);
		return 10 * Max(dr, dc) + 4 * Min(dr, dc);
	};
	cost[start] = 0;
	open.push(Item(estimate(start), start));
	static const int kStep[8][3] = {{-1, 0, 10}, {1, 0, 10}, {0, -1, 10}, {0, 1, 10},
		{-1, -1, 14}, {-1, 1, 14}, {1, -1, 14}, {1, 1, 14}};
	while (!open.empty()) {
		const Item it = open.top();
		open.pop();
		const int v = it.second;
		if (v == goal)
			break;
		if (it.first - estimate(v) > cost[v])
			continue;
		const int r = v / kSide, c = v % kSide;
		for (const auto& s : kStep) {
			const int nr = r + s[0], nc = c + s[1];
			if (nr < 2 || nc < 2 || nr >= kSide - 2 || nc >= kSide - 2)
				continue;
			const int u = nr * kSide + nc;
			const int climb = Abs(m.height[u] - m.height[v]);
			const int step = s[2] + climb * 25 / W(16);		// 16 units up costs 2.5 flat steps
			if (cost[v] + step < cost[u]) {
				cost[u] = cost[v] + step;
				prev[u] = v;
				open.push(Item(cost[u] + estimate(u), u));
			}
		}
	}
	std::vector<int> path;
	for (int v = goal; v != -1; v = prev[v])
		path.push_back(v);
	if (path.back() != start)
		return std::vector<int>();
	return std::vector<int>(path.rbegin(), path.rend());
}

// the road's own heights: smoothed along the way, no step steeper than
// 0.3 (38 units per vertex); then the road and its shoulders are laid
void LayRoad(GeneratedMap& m, const std::vector<int>& path)
{
	const int n = (int)path.size();
	if (n < 2)
		return;
	std::vector<int> h(n);
	for (int i = 0; i < n; i++) {
		int64_t sum = 0;
		int k = 0;
		for (int j = Max(0, i - 4); j <= Min(n - 1, i + 4); j++, k++)
			sum += m.height[path[j]];
		h[i] = (int)(sum / k);
	}
	const int grade = W(38);
	for (int i = 1; i < n; i++)
		h[i] = Clamp(h[i], h[i - 1] - grade, h[i - 1] + grade);
	for (int i = n - 2; i >= 0; i--)
		h[i] = Clamp(h[i], h[i + 1] - grade, h[i + 1] + grade);
	// shoulders first (half way to the road), then the road itself on top
	for (int pass = 0; pass < 2; pass++)
		for (int i = 0; i < n; i++) {
			const int vr = path[i] / kSide, vc = path[i] % kSide;
			const int rad = pass == 0 ? 2 : 1;
			for (int r = vr - rad; r <= vr + rad; r++)
				for (int c = vc - rad; c <= vc + rad; c++) {
					if (r < 0 || c < 0 || r >= kSide || c >= kSide)
						continue;
					if (pass == 0) {
						if (!m.road[r * kSide + c])
							H(m, r, c) = (H(m, r, c) + h[i]) / 2;
					}
					else {
						H(m, r, c) = h[i];
						m.road[r * kSide + c] = 1;
					}
				}
		}
}

// --- G3 passability ------------------------------------------------------------------

void ComputePassable(GeneratedMap& m)
{
	m.passable.assign(kCellSide * kCellSide, 0);
	for (int r = 1; r < kCellSide - 1; r++)
		for (int c = 1; c < kCellSide - 1; c++)
			m.passable[r * kCellSide + c] = CellWalkable(m, r, c) ? 1 : 0;
}

// cells a building covers in the check (the game marks the real footprint)
int FootprintRadius(int type)
{
	switch (type) {
	case 438: return 4;		// headquarters
	case 32: case 33: return 3;
	default: return 2;
	}
}

std::vector<uint8_t> BlockedByBuildings(const GeneratedMap& m)
{
	std::vector<uint8_t> blocked(kCellSide * kCellSide, 0);
	for (const Building& b : m.buildings) {
		const int rad = FootprintRadius(b.type);
		for (int r = b.cell.r - rad; r <= b.cell.r + rad; r++)
			for (int c = b.cell.c - rad; c <= b.cell.c + rad; c++)
				if (r >= 0 && c >= 0 && r < kCellSide && c < kCellSide)
					blocked[r * kCellSide + c] = 1;
	}
	return blocked;
}

std::vector<uint8_t> Flood(const GeneratedMap& m, const std::vector<uint8_t>& blocked, const Point& from, int* count)
{
	std::vector<uint8_t> seen(kCellSide * kCellSide, 0);
	std::vector<int> stack;
	auto open = [&](int r, int c) {
		const int i = r * kCellSide + c;
		return r >= 0 && c >= 0 && r < kCellSide && c < kCellSide && m.passable[i] && !blocked[i] && !seen[i];
	};
	int n = 0;
	if (open(from.r, from.c)) {
		seen[from.r * kCellSide + from.c] = 1;
		stack.push_back(from.r * kCellSide + from.c);
	}
	while (!stack.empty()) {
		const int i = stack.back();
		stack.pop_back();
		n++;
		const int r = i / kCellSide, c = i % kCellSide;
		static const int kNb[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
		for (const auto& d : kNb)
			if (open(r + d[0], c + d[1])) {
				seen[(r + d[0]) * kCellSide + c + d[1]] = 1;
				stack.push_back((r + d[0]) * kCellSide + c + d[1]);
			}
	}
	if (count)
		*count = n;
	return seen;
}

// a reachable cell near p (spiral out), not too close to cells taken
bool NearestFree(const std::vector<uint8_t>& reach, const std::vector<uint8_t>& taken, const Point& p, int maxRadius, Point& out)
{
	for (int rad = 0; rad <= maxRadius; rad++)
		for (int dr = -rad; dr <= rad; dr++)
			for (int dc = -rad; dc <= rad; dc++) {
				if (Max(Abs(dr), Abs(dc)) != rad)
					continue;
				const int r = p.r + dr, c = p.c + dc;
				if (r < 2 || c < 2 || r >= kCellSide - 2 || c >= kCellSide - 2)
					continue;
				const int i = r * kCellSide + c;
				if (reach[i] && !taken[i]) {
					out.r = r;
					out.c = c;
					return true;
				}
			}
	return false;
}

void Take(std::vector<uint8_t>& taken, const Point& p, int rad)
{
	for (int r = p.r - rad; r <= p.r + rad; r++)
		for (int c = p.c - rad; c <= p.c + rad; c++)
			if (r >= 0 && c >= 0 && r < kCellSide && c < kCellSide)
				taken[r * kCellSide + c] = 1;
}

// --- G4 prefabs and the enemy force ------------------------------------------------------

struct PrefabPart {
	int type, dx, dy, parent;	// parent: index in the prefab, -1 none
};

// world offsets from the site's centre (y north); the centre stays open
const PrefabPart kBase[] = {
	{438, 0, 380, -1},		// 0 headquarters (the target)
	{32, -420, 260, -1},	// 1 power generator
	{32, 420, 260, -1},		// 2 power generator
	{72, -380, -360, -1},	// 3 turret generator
	{71, 380, -360, 3},		// 4 turret control
	{349, -520, -40, 4},	// turrets
	{349, 520, -40, 4},
	{175, 0, -560, 4},
	{19, -200, 640, -1},	// ammo dumps
	{19, 200, 640, -1},
};
const PrefabPart kOutpost[] = {
	{72, -320, -260, -1},	// 0 turret generator (the target)
	{71, 320, -260, 0},		// 1 turret control
	{349, -380, 260, 1},
	{171, 380, 260, 1},
	{19, 0, 420, -1},
};
// M5 K3: an outpost with a radar tower
const PrefabPart kRadar[] = {
	{72, -320, -260, -1},	// 0 turret generator
	{71, 320, -260, 0},		// 1 turret control
	{349, -380, 260, 1},
	{37, 0, 420, -1},		// sensor tower
};
const PrefabPart kPlayerBase[] = {
	{438, 0, 420, -1},		// headquarters (the players', the one to hold)
	{32, -420, 300, -1},
	{33, 420, 300, -1},		// repair bay
};

// M7: a versus side's base
const PrefabPart kVersusBase[] = {
	{438, 0, 420, -1},		// 0 headquarters (the other side's target)
	{33, 420, 300, -1},		// 1 repair bay
	{71, -420, 300, -1},	// 2 turret control
	{349, -420, -300, 2},	// turrets
	{349, 420, -300, 2},
};
const int kVersusBaseParts = (int)(sizeof(kVersusBase) / sizeof(kVersusBase[0]));

struct UnitType {
	int object;
	const char* csv;
	int cost;
	bool mech;
};

const UnitType kUnitTypes[] = {
	{328, "Centipede", 6, false}, {118, "Harasser", 6, false}, {201, "LRMC", 8, false},
	{123, "Vedette", 8, false}, {200, "Storm", 10, false}, {146, "Hunter", 10, false},
	{225, "Hetzer", 12, false}, {48, "Raven", 15, true}, {15, "Uller", 16, true},
	{45, "Werewolf", 18, true}, {16, "Hunchback", 22, true}, {47, "Hollander", 24, true},
	{874, "Bushwacker", 24, true}, {18, "Catapult", 26, true}, {878, "Shootist", 28, true},
	{58, "Zeus", 32, true}, {49, "Highlander", 36, true}, {51, "Atlas", 45, true},
};
const int kNumUnitTypes = (int)(sizeof(kUnitTypes) / sizeof(kUnitTypes[0]));
const int kMaxEnemies = 64;

int MaxUnitCost(int level) { return 16 + 4 * (level - 1); }

const char* PilotFor(int level, bool elite)
{
	if (elite)
		return "PMWElite";
	return level <= 2 ? "PMWGreen" : (level <= 5 ? "PMWRegular" : "PMWVeteran");
}

const UnitType& PickUnit(Rng& rng, int level, int budget)
{
	const int cap = Min(MaxUnitCost(level), budget);
	int n = 0;
	while (n < kNumUnitTypes && kUnitTypes[n].cost <= cap)
		n++;
	return kUnitTypes[rng.range(0, Max(n, 1) - 1)];
}

// --- the whole map --------------------------------------------------------------------

struct Builder {
	GeneratedMap& m;
	Rng rng;
	std::vector<uint8_t> reach, taken;

	Builder(GeneratedMap& map, uint32_t seed) : m(map), rng(seed) {}

	bool FarFrom(int r, int c, const std::vector<Point>& pts, int minVertices)
	{
		for (const Point& p : pts)
			if ((p.r - r) * (p.r - r) + (p.c - c) * (p.c - c) < minVertices * minVertices)
				return false;
		return true;
	}

	int AddPrefab(const PrefabPart* parts, int n, const Point& centre, int rotation, int team)
	{
		const int first = (int)m.buildings.size();
		for (int i = 0; i < n; i++) {
			int dx = parts[i].dx, dy = parts[i].dy;
			for (int k = 0; k < rotation; k++) {	// 90 degrees each
				const int t = dx;
				dx = dy;
				dy = -t;
			}
			Building b;
			b.type = parts[i].type;
			b.cell = Offset(centre, dx, dy);
			b.team = team;
			b.parent = parts[i].parent < 0 ? -1 : first + parts[i].parent;
			m.buildings.push_back(b);
		}
		return first;
	}

	void AddUnit(const UnitType& t, const Point& anchor, int spread, int tier, bool elite, const char* brain, int radius)
	{
		if ((int)m.units.size() >= kMaxEnemies)
			return;
		// one draw per statement: the order of a call's arguments differs between
		// compilers (gcc and MSVC take the last first, clang the first), and every
		// machine must make the same map; this keeps the gcc / MSVC order
		const int dc = rng.range(-spread, spread);
		const int dr = rng.range(-spread, spread);
		Point want = Offset(anchor, dr, dc);
		Point at;
		if (!NearestFree(reach, taken, want, 30, at))
			return;
		Take(taken, at, 2);
		Unit u;
		u.object = t.object;
		u.csv = t.csv;
		u.mech = t.mech;
		u.profile = t.mech ? "PM101100" : "pv20500";
		u.pilot = PilotFor(m.spec.difficulty, elite);
		u.elite = elite;
		u.brain = brain;
		u.cell = at;
		u.tier = tier;
		u.radius = radius;
		m.units.push_back(u);
	}

	// spends budget on squads around the anchor
	void Squads(int budget, const Point& anchor, int spread, int tier, const char* brain, int radius, int trigger, const Point& target)
	{
		const int level = m.spec.difficulty;
		while (budget >= 6 && (int)m.units.size() < kMaxEnemies) {
			const UnitType& t = PickUnit(rng, level, budget);
			budget -= t.cost;
			const size_t before = m.units.size();
			AddUnit(t, anchor, spread, tier, rng.percent(ElitePercent(level)), brain, radius);
			if (m.units.size() > before) {
				m.units.back().trigger = trigger;
				m.units.back().target = target;
			}
		}
	}

	bool Build(std::string& why)
	{
		const MapSpec& spec = m.spec;
		const int level = Clamp(spec.difficulty, 1, 99);
		m.height.assign(kSide * kSide, 0);
		m.road.assign(kSide * kSide, 0);
		m.buildings.clear();
		m.units.clear();
		m.objectives.clear();
		m.sites.clear();

		// G1: the landform, a second one mixed in, more relief later on
		Shape sh;
		sh.s1 = rng.next();
		sh.s2 = rng.next();
		sh.s3 = rng.next();
		sh.s4 = rng.next();
		sh.dir = rng.range(0, 15);
		sh.mountains = 1024 + Min(level - 1, 10) * 150;	// more high ground later on
		m.templ = rng.range(0, NUM_TEMPLATES - 1);
		const int second = (m.templ + rng.range(1, NUM_TEMPLATES - 1)) % NUM_TEMPLATES;
		const int relief = 100 + Min(level - 1, 10) * 6;
		for (int r = 0; r < kSide; r++)
			for (int c = 0; c < kSide; c++) {
				const int a = TemplateHeight(m.templ, sh, r, c), b = TemplateHeight(second, sh, r, c);
				H(m, r, c) = Max(0, W(kBaseHeight) + ((3 * a + b) / 4 + Mountains(sh, r, c)) * relief / 100);
			}

		if (spec.mode == MAP_CAPTURE || spec.mode == MAP_ANNIHILATE)
			return BuildVersus(why);

		// layout: the players in a corner, the extraction in another, the enemy bases apart
		const int corner = rng.range(0, 3);
		auto cornerPoint = [&](int k, int inset) {
			Point v;
			v.r = (k & 1) ? kSide - 1 - inset - rng.range(0, 6) : inset + rng.range(0, 6);
			v.c = (k & 2) ? kSide - 1 - inset - rng.range(0, 6) : inset + rng.range(0, 6);
			return v;
		};
		const Point spawnV = cornerPoint(corner, 12);
		const bool escortMode = spec.mode == MAP_ESCORT;
		const bool hasExtract = spec.mode != MAP_DEFENSE;	// escort: the depot
		const Point extractV = escortMode ? cornerPoint(corner ^ 3, 12)
			: (hasExtract ? cornerPoint(corner ^ (rng.range(0, 1) ? 1 : 2), 12) : spawnV);
		int numSites = spec.mode == MAP_ASSAULT ? Min(4, 2 + (level >= 3) + (level >= 6)) : 2 + (level >= 4);
		if (spec.mode == MAP_RECON)
			numSites = 2 + (level >= 3);
		std::vector<Point> sitesV;
		std::vector<Point> avoid = {spawnV};
		if (hasExtract)
			avoid.push_back(extractV);
		for (int tries = 0; (int)sitesV.size() < numSites && tries < 400; tries++) {
			const int r = rng.range(14, kSide - 15), c = rng.range(14, kSide - 15);
			const int minSpawn = tries < 300 ? 38 : 28;
			if (!FarFrom(r, c, {spawnV}, minSpawn) || !FarFrom(r, c, avoid, 22) || !FarFrom(r, c, sitesV, tries < 300 ? 26 : 20))
				continue;
			Point p;
			p.r = r;
			p.c = c;
			sitesV.push_back(p);
			avoid.push_back(p);
		}
		if ((int)sitesV.size() < numSites) {
			why = "no room for the enemy bases";
			return false;
		}
		// visiting order: nearest first from the players, the farthest is the main base
		std::vector<Point> ordered;
		{
			Point at = spawnV;
			std::vector<Point> left = sitesV;
			while (!left.empty()) {
				size_t best = 0;
				for (size_t i = 1; i < left.size(); i++)
					if (Dist2(left[i], at) < Dist2(left[best], at))
						best = i;
				at = left[best];
				ordered.push_back(at);
				left.erase(left.begin() + (long)best);
			}
		}

		// G2: pads, then roads between them
		Flatten(m, spawnV.r, spawnV.c, 6);
		if (hasExtract)
			Flatten(m, extractV.r, extractV.c, 5);
		for (const Point& s : ordered)
			Flatten(m, s.r, s.c, 7);
		std::vector<std::pair<Point, Point>> links;
		if (hasExtract) {
			Point at = spawnV;
			for (const Point& s : ordered) {
				links.push_back(std::make_pair(at, s));
				at = s;
			}
			links.push_back(std::make_pair(at, extractV));
			if (!escortMode)
				links.push_back(std::make_pair(spawnV, extractV));
		}
		else
			for (const Point& s : ordered)
				links.push_back(std::make_pair(s, spawnV));
		std::vector<int> convoyPath;	// escort: the road from the players to the depot
		for (size_t li = 0; li < links.size(); li++) {
			const auto& l = links[li];
			const std::vector<int> path = RoadPath(m, l.first.r, l.first.c, l.second.r, l.second.c);
			if (path.empty()) {
				why = "no road";
				return false;
			}
			LayRoad(m, path);
			if (escortMode)
				convoyPath.insert(convoyPath.end(), path.begin(), path.end());
		}

		// G3: passability, then the buildings must leave the way open
		ComputePassable(m);
		m.spawn = VertexCell(spawnV.r, spawnV.c);
		m.extract = VertexCell(extractV.r, extractV.c);
		for (const Point& s : ordered)
			m.sites.push_back(VertexCell(s.r, s.c));

		std::vector<int> siteFirst;	// first building of each site
		int playerBase = -1;
		for (size_t i = 0; i < m.sites.size() && !escortMode; i++) {
			const bool main = spec.mode == MAP_ASSAULT && i + 1 == m.sites.size();
			const bool radar = spec.mode == MAP_RECON;
			const PrefabPart* parts = main ? kBase : (radar ? kRadar : kOutpost);
			const int n = main ? (int)(sizeof(kBase) / sizeof(kBase[0]))
				: (radar ? (int)(sizeof(kRadar) / sizeof(kRadar[0])) : (int)(sizeof(kOutpost) / sizeof(kOutpost[0])));
			int placed = -1;
			const int rot0 = rng.range(0, 3);
			for (int k = 0; k < 4 && placed < 0; k++) {
				const size_t keep = m.buildings.size();
				const int first = AddPrefab(parts, n, m.sites[i], (rot0 + k) % 4, kEnemyTeam);
				int count = 0;
				const std::vector<uint8_t> seen = Flood(m, BlockedByBuildings(m), m.spawn, &count);
				if (seen[m.sites[i].r * kCellSide + m.sites[i].c])
					placed = first;
				else
					m.buildings.resize(keep);
			}
			if (placed < 0) {
				why = "a base blocks its own centre";
				return false;
			}
			siteFirst.push_back(placed);
		}
		if (spec.mode == MAP_DEFENSE) {
			for (int k = 0; k < 4 && playerBase < 0; k++) {
				const size_t keep = m.buildings.size();
				const int first = AddPrefab(kPlayerBase, 3, m.spawn, k, 0);
				const std::vector<uint8_t> seen = Flood(m, BlockedByBuildings(m), m.spawn, nullptr);
				bool ok = seen[m.spawn.r * kCellSide + m.spawn.c] != 0;
				for (const Point& s : m.sites)
					ok = ok && seen[s.r * kCellSide + s.c];
				if (ok)
					playerBase = first;
				else
					m.buildings.resize(keep);
			}
			if (playerBase < 0) {
				why = "the players' base blocks the way";
				return false;
			}
		}

		const std::vector<uint8_t> blocked = BlockedByBuildings(m);
		reach = Flood(m, blocked, m.spawn, &m.reachableCells);
		std::vector<Point> must = m.sites;
		must.push_back(m.extract);
		for (const Point& p : must)
			if (!reach[p.r * kCellSide + p.c]) {
				why = "a target cannot be reached";
				return false;
			}
		if (m.reachableCells < kCellSide * kCellSide * 35 / 100) {
			why = "too little open ground";
			return false;
		}

		// G4/G6: the enemy force. Units keep off the buildings and the drop zone.
		taken.assign(kCellSide * kCellSide, 0);
		for (int i = 0; i < kCellSide * kCellSide; i++)
			taken[i] = blocked[i];
		if (escortMode) {
			// the convoy's route: points along the road, about ten vertices apart
			const int len = (int)convoyPath.size();
			const int stride = Max(10, (len + 14) / 15);
			for (int k = 0; k < len; k += stride)
				m.route.push_back(VertexCell(convoyPath[k] / kSide, convoyPath[k] % kSide));
			m.route.push_back(VertexCell(extractV.r, extractV.c));
			PlaceConvoy();
		}
		Take(taken, m.spawn, 24);
		if (hasExtract)
			Take(taken, m.extract, 10);

		// R8: the roguelike defense fights its waves one after another, so it gets more of them
		const int budget = EnemyBudget(level) * (spec.mode == MAP_DEFENSE && spec.rogue ? 2 : 1);
		const int waves = ReinforcementWaves(level);
		int guardShare = spec.mode == MAP_ASSAULT ? 70 : 30;
		if (spec.mode == MAP_ESCORT)
			guardShare = 70;
		else if (spec.mode == MAP_SALVAGE)
			guardShare = 60;
		else if (spec.mode == MAP_RECON)
			guardShare = 50;
		else if (spec.mode == MAP_DEFENSE && spec.rogue)
			guardShare = 15;	// R8: nearly everything comes in waves

		// G5: objectives first (the waves need their indices)
		if (spec.mode == MAP_ASSAULT)
			AssaultObjectives(siteFirst, waves);
		else if (spec.mode == MAP_DEFENSE)
			DefenseObjectives(siteFirst, playerBase, waves);
		else if (spec.mode == MAP_ESCORT)
			EscortObjectives(waves);
		else if (spec.mode == MAP_SALVAGE)
			SalvageObjectives(waves);
		else
			ReconObjectives();

		// guards around the bases, split evenly; each extra player adds half again (tiers)
		for (int tier = 1; tier <= kPlayerSlots; tier++) {
			const int b = tier == 1 ? budget : budget / 2;
			const int perSite = b * guardShare / 100 / (int)m.sites.size();
			for (size_t i = 0; i < m.sites.size(); i++)
				Squads(perSite, m.sites[i], 600, tier, "CoopGuard", 500, -1, Point());
			int totalWeight = 0;
			for (const WaveInfo& wi : waveInfo)
				totalWeight += wi.weight;
			const int share = b * (100 - guardShare) / 100;
			for (int w = 0; w < (int)waveInfo.size(); w++) {
				const WaveInfo& wi = waveInfo[w];
				Squads(share * wi.weight / Max(1, totalWeight), wi.staging, 500, tier, "CoopWave", 500, wi.trigger, wi.target);
			}
		}
		return true;
	}

	// --- M7 versus: everything mirrored through the centre (point symmetry) ---

	// The world's centre is vertex (kSide/2, kSide/2) (a cell's centre lies
	// at (2r+1)/6 vertices): vertex v mirrors to kSide - v. Row and column 0
	// have no twin (kept as they are).
	static int MirrorVertex(int v)
	{
		const int r = v / kSide, c = v % kSide;
		if (r == 0 || c == 0)
			return v;
		return (kSide - r) * kSide + (kSide - c);
	}
	static int MirrorV(int x) { return kSide - x; }
	static Point MirrorCell(const Point& p)
	{
		Point q;
		q.r = kCellSide - 1 - p.r;
		q.c = kCellSide - 1 - p.c;
		return q;
	}

	// a pirate and its twin on the other half
	void PirateSquads(int budget, const Point& anchor, int spread)
	{
		const int level = m.spec.difficulty;
		while (budget >= 6 && (int)m.units.size() + 2 <= kMaxEnemies) {
			const UnitType& t = PickUnit(rng, level, budget);
			budget -= t.cost;
			const bool elite = rng.percent(ElitePercent(level));
			const size_t before = m.units.size();
			AddUnit(t, anchor, spread, 1, elite, "CoopGuard", 500);
			if (m.units.size() == before)
				continue;
			Point twin;
			if (!NearestFree(reach, taken, MirrorCell(m.units.back().cell), 30, twin)) {
				m.units.pop_back();
				continue;
			}
			Take(taken, twin, 2);
			Unit u = m.units.back();
			u.cell = twin;
			m.units.push_back(u);
		}
	}

	// Four 'Mechs near side 0's drop zone and their mirrors for side 1.
	void RivalLance(int level, const Point& anchor, const Point& goal)
	{
		int n = 0;
		while (n < kNumUnitTypes && kUnitTypes[n].cost <= MaxUnitCost(level) + 4)
			n++;
		int first = 0;
		while (first < n && !kUnitTypes[first].mech)
			first++;
		for (int k = 0; k < 4 && first < n && (int)m.units.size() + 2 <= kMaxEnemies; k++) {
			const UnitType& t = kUnitTypes[rng.range(first, n - 1)];
			const size_t before = m.units.size();
			AddUnit(t, anchor, 200, 1, false, "VersusRival", 600);
			if (m.units.size() == before)
				continue;
			Point twin;
			if (!NearestFree(reach, taken, MirrorCell(m.units.back().cell), 30, twin)) {
				m.units.pop_back();
				continue;
			}
			Take(taken, twin, 2);
			m.units.back().rival = 0;
			m.units.back().target = goal;
			Unit u = m.units.back();
			u.cell = twin;
			u.rival = 1;
			u.target = MirrorCell(goal);
			m.units.push_back(u);
		}
	}

	bool BuildVersus(std::string& why)
	{
		const bool capture = m.spec.mode == MAP_CAPTURE;
		const int level = Clamp(m.spec.difficulty, 1, 99);
		// the same ground for both sides: the mean of each vertex and its mirror
		for (int v = 0; v < kSide * kSide; v++) {
			const int w = MirrorVertex(v);
			if (w > v) {
				const int h = (m.height[v] + m.height[w]) / 2;
				m.height[v] = m.height[w] = h;
			}
		}
		// side 0 in a corner, side 1 in the opposite one; the flanks in the other two corners
		const int corner = rng.range(0, 3);
		const int inset = 16 + rng.range(0, 4);
		auto at = [&](int k, int in) {
			Point v;
			v.r = (k & 1) ? kSide - in : in;	// mirrors exactly
			v.c = (k & 2) ? kSide - in : in;
			return v;
		};
		const Point baseV = at(corner, inset);
		const int towards = (inset + kSide / 2) / 2;	// the drop zone: between the base and the centre
		const Point spawnV = at(corner, towards);
		Point centreV;
		centreV.r = centreV.c = kSide / 2;
		const int flankIn = 26 + rng.range(0, 6);
		const Point flankV = at(corner ^ 1, flankIn);
		Flatten(m, baseV.r, baseV.c, 7);
		Flatten(m, MirrorV(baseV.r), MirrorV(baseV.c), 7);
		Flatten(m, spawnV.r, spawnV.c, 5);
		Flatten(m, MirrorV(spawnV.r), MirrorV(spawnV.c), 5);
		Flatten(m, centreV.r, centreV.c, 5);
		Flatten(m, flankV.r, flankV.c, 5);
		Flatten(m, MirrorV(flankV.r), MirrorV(flankV.c), 5);
		// roads from side 0 (and their mirrors from side 1)
		const Point targets[3] = {centreV, flankV, at(corner ^ 2, flankIn)};
		for (const Point& t : targets) {
			const std::vector<int> path = RoadPath(m, baseV.r, baseV.c, t.r, t.c);
			if (path.empty()) {
				why = "no road";
				return false;
			}
			std::vector<int> twin(path.size());
			for (size_t i = 0; i < path.size(); i++)
				twin[i] = MirrorVertex(path[i]);
			LayRoad(m, path);
			LayRoad(m, twin);
		}
		// laying a road changed the ground near the other: even it out again
		for (int v = 0; v < kSide * kSide; v++) {
			const int w = MirrorVertex(v);
			if (w > v) {
				const int h = (m.height[v] + m.height[w]) / 2;
				m.height[v] = m.height[w] = h;
				m.road[v] = m.road[w] = (uint8_t)(m.road[v] | m.road[w]);
			}
		}
		ComputePassable(m);
		m.spawn = VertexCell(spawnV.r, spawnV.c);
		m.spawn2 = MirrorCell(m.spawn);
		m.extract = m.spawn2;
		const Point base0 = VertexCell(baseV.r, baseV.c), base1 = MirrorCell(base0);
		int hq[2] = {-1, -1};
		for (int k = 0; k < 4 && hq[0] < 0; k++) {
			const size_t keep = m.buildings.size();
			const int first0 = AddPrefab(kVersusBase, kVersusBaseParts, base0, k, 0);
			const int first1 = AddPrefab(kVersusBase, kVersusBaseParts, base1, (k + 2) % 4, 1);
			for (int i = first1; i < (int)m.buildings.size(); i++)
				m.buildings[i].rotation = 180;
			const std::vector<uint8_t> seen = Flood(m, BlockedByBuildings(m), m.spawn, nullptr);
			if (seen[base0.r * kCellSide + base0.c] && seen[base1.r * kCellSide + base1.c]
				&& seen[m.spawn2.r * kCellSide + m.spawn2.c]) {
				hq[0] = first0;
				hq[1] = first1;
			}
			else
				m.buildings.resize(keep);
		}
		if (hq[0] < 0) {
			why = "a base blocks the way";
			return false;
		}
		const std::vector<uint8_t> blocked = BlockedByBuildings(m);
		reach = Flood(m, blocked, m.spawn, &m.reachableCells);
		const Point flank0 = VertexCell(flankV.r, flankV.c);
		const Point points[3] = {VertexCell(centreV.r, centreV.c), flank0, MirrorCell(flank0)};
		for (const Point& p : points)
			if (!reach[p.r * kCellSide + p.c]) {
				why = "a capture point cannot be reached";
				return false;
			}
		if (m.reachableCells < kCellSide * kCellSide * 35 / 100) {
			why = "too little open ground";
			return false;
		}
		// the capture points: the bases, then the neutral ones
		m.versusPoints.resize(2);
		m.versusPoints[0].at = base0;
		m.versusPoints[0].base = 0;
		m.versusPoints[1].at = base1;
		m.versusPoints[1].base = 1;
		if (capture)
			for (const Point& p : points) {
				GeneratedMap::VersusPoint vp;
				vp.at = p;
				m.versusPoints.push_back(vp);
			}
		// each side: destroy the other's headquarters
		for (int side = 0; side < 2; side++) {
			Objective o;
			o.team = side;
			o.titleString = 60258;	// IDS_GEN_OBJ_HQ
			o.points = 40000;
			o.conditions.push_back(DestroyBuilding(hq[1 - side]));
			Marker(o, m.buildings[hq[1 - side]].cell);
			o.model = "S_HQ";
			o.modelType = 438;
			m.objectives.push_back(o);
		}
		// pirates (team 7): they fight both sides; more of them in annihilation
		taken.assign(kCellSide * kCellSide, 0);
		for (int i = 0; i < kCellSide * kCellSide; i++)
			taken[i] = blocked[i];
		Take(taken, m.spawn, 24);
		Take(taken, m.spawn2, 24);
		Take(taken, base0, 14);
		Take(taken, base1, 14);
		const int budget = EnemyBudget(level) * (capture ? 1 : 2);
		PirateSquads(budget / 3, points[0], 300);	// each squad is doubled: half the budget
		PirateSquads(budget / 3, points[1], 400);
		if (m.units.empty()) {
			why = "no room for the pirates";
			return false;
		}
		// M7: an AI lance for each side, loaded only when no player has that
		// side; it heads for the centre (capture) or the other headquarters
		const Point goal0 = capture ? points[0] : m.buildings[hq[1]].cell;
		RivalLance(level, m.spawn, goal0);
		return true;
	}

	struct WaveInfo {
		int trigger = -1;
		int weight = 1;			// share of the reinforcement budget
		Point staging, target;
	};
	std::vector<WaveInfo> waveInfo;
	size_t commanderUnit = 0;

	void Marker(Objective& o, const Point& p)
	{
		o.marker = true;
		o.markerAt = p;
	}

	Condition DestroyBuilding(int index)
	{
		Condition c;
		c.kind = Condition::DESTROY_STRUCTURE;
		c.ref = index;
		return c;
	}

	Condition Flag(const char* f)
	{
		Condition c;
		c.kind = Condition::FLAG_SET;
		c.flag = f;
		return c;
	}

	Condition Elapsed(int seconds)
	{
		Condition c;
		c.kind = Condition::ELAPSED_TIME;
		c.seconds = seconds;
		return c;
	}

	void AssaultObjectives(const std::vector<int>& siteFirst, int waves)
	{
		const int n = (int)m.sites.size();
		char flag[32], prev[32] = "";
		for (int i = 0; i < n; i++) {
			const bool main = i == n - 1;
			Objective o;
			const int target = siteFirst[i];		// the headquarters or the turret generator
			static const int kOutpostTitles[3] = {60257, 60267, 60268};	// IDS_GEN_OBJ_OUTPOST1..3
			o.titleString = main ? 60258 : kOutpostTitles[Min(i, 2)];
			o.points = main ? 40000 : 20000;
			o.conditions.push_back(DestroyBuilding(target));
			Marker(o, m.buildings[target].cell);
			o.activateFlag = prev;
			snprintf(flag, sizeof(flag), main ? "hq_done" : "site%d", i);
			o.setFlag = flag;
			o.messageString = main ? 0 : 60266;
			o.model = main ? "S_HQ" : "L_TurretGenerator";
			o.modelType = main ? 438 : 72;
			m.objectives.push_back(o);
			if (!main)
				snprintf(prev, sizeof(prev), "%s", flag);
		}
		// the commander: an elite mech a little heavier than the rest, at the main base
		{
			const int level = m.spec.difficulty;
			int best = 0;
			for (int k = 0; k < kNumUnitTypes; k++)
				if (kUnitTypes[k].mech && kUnitTypes[k].cost <= MaxUnitCost(level) + 4)
					best = k;
			const size_t before = m.units.size();
			AddUnit(kUnitTypes[best], m.sites[n - 1], 150, 1, true, "CoopGuard", 600);
			Objective o;
			o.titleString = 60259;
			o.points = 30000;
			o.activateFlag = prev;
			o.setFlag = "cmd_done";
			if (m.units.size() > before) {
				commanderUnit = m.units.size() - 1;
				Condition c;
				c.kind = Condition::DESTROY_UNIT;
				c.ref = (int)commanderUnit;
				o.conditions.push_back(c);
				Marker(o, m.units[commanderUnit].cell);
			}
			else {
				// no room for it: count the headquarters instead (never happens on a map that passed)
				o.conditions.push_back(DestroyBuilding(siteFirst[n - 1]));
			}
			m.objectives.push_back(o);
		}
		// both done: extraction
		{
			Objective o;
			o.priority = 2;
			o.hidden = true;
			o.activateFlag = prev;
			o.conditions.push_back(Flag("hq_done"));
			o.conditions.push_back(Flag("cmd_done"));
			o.setFlag = "extract";
			o.messageString = 60265;
			m.objectives.push_back(o);
		}
		{
			Objective o;
			o.titleString = 60260;
			o.points = 30000;
			o.activateFlag = "extract";
			Condition c;
			c.kind = Condition::MOVE_MECHS_TO_AREA;
			c.at = m.extract;
			c.radius = 500;
			o.conditions.push_back(c);
			Marker(o, m.extract);
			o.model = "ExtractionMarker";
			o.modelType = 289;
			m.extractObjective = (int)m.objectives.size();
			m.extractSeconds = Max(150, 300 - 15 * (m.spec.difficulty - 1));
			m.objectives.push_back(o);
		}
		{
			Objective o;
			o.titleString = 60261;
			o.priority = 2;
			o.points = 15000;
			for (size_t b = 0; b < m.buildings.size(); b++)
				if (m.buildings[b].type == 19)
					o.conditions.push_back(DestroyBuilding((int)b));
			if (!o.conditions.empty()) {
				Marker(o, m.buildings[o.conditions[0].ref].cell);
				o.model = "AmmoDump";
				o.modelType = 19;
				m.objectives.push_back(o);
			}
		}
		// reinforcements: wave w leaves the main base when target w (of the bases) falls
		for (int w = 0; w < waves; w++) {
			WaveInfo wi;
			wi.trigger = w % n;
			wi.staging = Offset(m.sites[n - 1], kDirs[(w * 5) % 16][0] * 9 / 10, kDirs[(w * 5) % 16][1] * 9 / 10);
			wi.target = wi.trigger == n - 1 ? m.extract : m.sites[wi.trigger];
			waveInfo.push_back(wi);
		}
	}

	Condition AnyInArea(const Point& at, int radius)
	{
		Condition c;
		c.kind = Condition::MOVE_ANY_TO_AREA;
		c.at = at;
		c.radius = radius;
		return c;
	}

	void Extraction(const char* activate)
	{
		Objective o;
		o.titleString = 60260;
		o.points = 30000;
		o.activateFlag = activate;
		Condition c;
		c.kind = Condition::MOVE_MECHS_TO_AREA;
		c.at = m.extract;
		c.radius = 500;
		o.conditions.push_back(c);
		Marker(o, m.extract);
		o.model = "ExtractionMarker";
		o.modelType = 289;
		m.extractObjective = (int)m.objectives.size();
		m.extractSeconds = Max(150, 300 - 15 * (m.spec.difficulty - 1));
		m.objectives.push_back(o);
	}

	// K1: four vehicles a little way down the road from the drop zone
	void PlaceConvoy()
	{
		static const UnitType kConvoy[] = {{150, "CargoTruck", 0, false}, {148, "FuelTruck", 0, false},
			{150, "CargoTruck", 0, false}, {117, "APC", 0, false}};
		const Point& from = m.route[0];
		const Point& to = m.route.size() > 1 ? m.route[1] : m.extract;
		const int dr = to.r - from.r, dc = to.c - from.c;
		const int len = Max(1, Max(Abs(dr), Abs(dc)));
		for (int k = 0; k < 4; k++) {
			const int along = 12 + (k / 2) * 5;		// cells
			const int side = (k % 2) ? 3 : -3;
			Point want;
			want.r = Clamp(from.r + dr * along / len - dc * side / len, 2, kCellSide - 3);
			want.c = Clamp(from.c + dc * along / len + dr * side / len, 2, kCellSide - 3);
			Point at;
			if (!NearestFree(reach, taken, want, 12, at))
				continue;
			Take(taken, at, 2);
			Unit u;
			u.object = kConvoy[k].object;
			u.csv = kConvoy[k].csv;
			u.profile = "pv20500";
			u.pilot = "PMWRegular";
			u.brain = "CoopConvoy";
			u.cell = at;
			u.ally = true;
			m.units.push_back(u);
		}
	}

	void EscortObjectives(int waves)
	{
		int convoy = 0;
		for (const Unit& u : m.units)
			convoy += u.ally;
		m.escortNeeded = Max(1, convoy - 2 + (m.spec.difficulty >= 5));
		{
			Objective o;
			o.titleString = 60275;
			o.points = 50000;
			o.conditions.push_back(Flag("convoy_done"));
			Marker(o, m.extract);
			o.model = "CargoTruck";
			o.modelType = 0;
			m.objectives.push_back(o);
		}
		{
			Objective o;
			o.titleString = 60276;
			o.priority = 2;
			o.points = 20000;
			o.conditions.push_back(Flag("convoy_intact"));
			m.objectives.push_back(o);
		}
		// reinforcements on a clock, each heading for a later stretch of the road
		const int n = (int)m.route.size();
		for (int w = 0; w < waves; w++) {
			Objective o;
			o.priority = 2;
			o.hidden = true;
			o.conditions.push_back(Elapsed(150 + 150 * w));
			o.messageString = 60264;
			WaveInfo wi;
			wi.trigger = (int)m.objectives.size();
			wi.target = m.route[Min(n - 1, (w + 1) * n / (waves + 1))];
			wi.staging = Offset(wi.target, kDirs[(w * 5 + 3) % 16][0] * 2, kDirs[(w * 5 + 3) % 16][1] * 2);
			waveInfo.push_back(wi);
			m.objectives.push_back(o);
		}
	}

	// K2: disabled mechs; the first ones near the enemy outposts, a heavy one at the last
	void SalvageObjectives(int waves)
	{
		const int level = m.spec.difficulty;
		const int count = 4 + (level >= 3) + (level >= 6);
		std::vector<int> wreckUnits;
		auto addWreck = [&](const UnitType& t, const Point& anchor, int spread) {
			const size_t before = m.units.size();
			AddUnit(t, anchor, spread, 1, false, "CoopGuard", 500);
			if (m.units.size() > before) {
				m.units.back().wreck = true;
				wreckUnits.push_back((int)m.units.size() - 1);
			}
		};
		int mechs = 0;
		while (mechs < kNumUnitTypes && !(kUnitTypes[mechs].mech))
			mechs++;
		int top = mechs;
		while (top + 1 < kNumUnitTypes && kUnitTypes[top + 1].cost <= MaxUnitCost(level))
			top++;
		for (int k = 0; k < count; k++) {
			const UnitType& t = kUnitTypes[rng.range(mechs, Max(mechs, top))];
			Point anchor;
			if (k < (int)m.sites.size())
				anchor = Offset(m.sites[k], kDirs[(k * 7) % 16][0] * 8 / 10, kDirs[(k * 7) % 16][1] * 8 / 10);
			else {
				anchor.r = rng.range(20, kCellSide - 21);
				anchor.c = rng.range(20, kCellSide - 21);
			}
			addWreck(t, anchor, 200);
		}
		const int normal = (int)wreckUnits.size();
		addWreck(kUnitTypes[level >= 4 ? kNumUnitTypes - 1 : kNumUnitTypes - 2], m.sites.back(), 300);
		const bool heavy = (int)wreckUnits.size() > normal;
		m.salvageNeeded = Max(1, normal - 1);
		{
			Objective o;
			o.titleString = 60277;
			o.points = 40000;
			o.conditions.push_back(Flag("salvage_done"));	// each wreck has its own marker
			m.objectives.push_back(o);
		}
		std::vector<int> wreckObjective;
		for (size_t k = 0; k < wreckUnits.size(); k++) {
			Objective o;
			const bool isHeavy = heavy && k + 1 == wreckUnits.size();
			o.titleString = isHeavy ? 60279 : 60278;
			o.priority = 2;
			o.points = isHeavy ? 15000 : 5000;
			char flag[32];
			snprintf(flag, sizeof(flag), "wreck%d", (int)k);
			o.conditions.push_back(Flag(flag));
			Marker(o, m.units[wreckUnits[k]].cell);
			wreckObjective.push_back((int)m.objectives.size());
			m.objectives.push_back(o);
		}
		Extraction("salvage_done");
		// recovering the first wrecks calls in reinforcements
		for (int w = 0; w < waves && w < (int)wreckUnits.size(); w++) {
			WaveInfo wi;
			wi.trigger = wreckObjective[w];
			wi.target = m.units[wreckUnits[w]].cell;
			wi.staging = Offset(wi.target, kDirs[(w * 5 + 2) % 16][0] * 22 / 10, kDirs[(w * 5 + 2) % 16][1] * 22 / 10);
			waveInfo.push_back(wi);
		}
	}

	// K3: map a share of the area; the radar towers call reinforcements when someone comes near
	void ReconObjectives()
	{
		m.reconPermille = 240;	// bots reach 27-31% in 20 minutes on rough land
		m.reconSeconds = 1200;
		{
			Objective o;
			o.titleString = 60280;
			o.points = 40000;
			o.conditions.push_back(Flag("scout_done"));
			m.objectives.push_back(o);
		}
		Extraction("scout_done");
		static const int kSurvey[5][2] = {{30, 30}, {30, 90}, {90, 30}, {90, 90}, {60, 60}};
		const std::vector<uint8_t> none(kCellSide * kCellSide, 0);
		for (int k = 0; k < 5; k++) {
			const Point want = VertexCell(Clamp(kSurvey[k][0] + rng.range(-8, 8), 8, kSide - 9),
				Clamp(kSurvey[k][1] + rng.range(-8, 8), 8, kSide - 9));
			Point at;
			if (Dist2(want, m.spawn) < 20 * 20 * 9 || !NearestFree(reach, none, want, 30, at))
				continue;
			Objective o;
			o.titleString = 60281;
			o.priority = 2;
			o.points = 5000;
			o.conditions.push_back(AnyInArea(at, 400));
			Marker(o, at);
			m.objectives.push_back(o);
		}
		for (size_t i = 0; i < m.sites.size(); i++) {
			Objective o;
			o.priority = 2;
			o.hidden = true;
			o.conditions.push_back(AnyInArea(m.sites[i], 1100));
			o.messageString = 60282;
			WaveInfo wi;
			wi.trigger = (int)m.objectives.size();
			wi.target = m.sites[i];
			wi.staging = Offset(m.sites[i], kDirs[(i * 5 + 1) % 16][0] * 18 / 10, kDirs[(i * 5 + 1) % 16][1] * 18 / 10);
			waveInfo.push_back(wi);
			m.objectives.push_back(o);
		}
	}

	// M6 R8: a roguelike defense level fights wave after wave; the next one
	// comes WaveBreak seconds after the last is beaten (code/coop/coopgoals.h)
	void WaveDefenseObjectives(const std::vector<int>& siteFirst, int playerBase)
	{
		const int level = m.spec.difficulty;
		const int waves = RogueDefenseWaves(level);
		for (int k = 0; k < 3; k++)
			m.protect.push_back(playerBase + k);
		{
			Objective o;
			o.titleString = 60386;	// IDS_GEN_OBJ_WAVES
			o.points = 50000;
			o.conditions.push_back(Flag("waves_done"));
			o.failures.push_back(DestroyBuilding(playerBase));
			Marker(o, m.buildings[playerBase].cell);
			o.model = "S_HQ";
			o.modelType = 438;
			m.objectives.push_back(o);
		}
		{
			Objective o;
			o.titleString = 60387;	// IDS_GEN_OBJ_PROTECT
			o.points = 30000;
			o.conditions.push_back(Flag("waves_done"));
			o.failures.push_back(Flag("protect_lost"));
			m.objectives.push_back(o);
		}
		{
			Objective o;
			o.titleString = 60263;
			o.priority = 2;
			o.points = 20000;
			for (int f : siteFirst)
				o.conditions.push_back(DestroyBuilding(f));
			Marker(o, m.buildings[siteFirst[0]].cell);
			o.model = "L_TurretGenerator";
			o.modelType = 72;
			m.objectives.push_back(o);
		}
		// two allied trucks parked by the headquarters, to keep alive as well
		static const UnitType kTrucks[] = {{150, "CargoTruck", 0, false}, {148, "FuelTruck", 0, false}};
		for (int k = 0; k < 2; k++) {
			Point at;
			if (!NearestFree(reach, taken, Offset(m.buildings[playerBase].cell, k ? 300 : -300, -250), 20, at))
				continue;
			Take(taken, at, 2);
			Unit u;
			u.object = kTrucks[k].object;
			u.csv = kTrucks[k].csv;
			u.profile = "pv20500";
			u.brain = "CoopConvoy";
			u.cell = at;
			u.ally = true;
			m.units.push_back(u);
		}
		// later waves are bigger and, from level 5, the third on come from two directions at once
		const int n = (int)m.sites.size();
		for (int w = 0; w < waves; w++) {
			Objective o;
			o.priority = 2;
			o.hidden = true;
			char flag[16];
			snprintf(flag, sizeof(flag), "wave%d", w);
			o.conditions.push_back(Flag(flag));
			m.waveObjectives.push_back((int)m.objectives.size());
			const int directions = (level >= 5 && w >= 2 && n > 1) ? 2 : 1;
			for (int d = 0; d < directions; d++) {
				WaveInfo wi;
				wi.trigger = (int)m.objectives.size();
				wi.weight = (3 + w) * 2 / directions;
				// they gather half way from an outpost to the headquarters: a wave is
				// on the base about a minute and a half after it leaves
				const Point& from = m.sites[(w + d * (n / 2 + 1)) % n];
				const Point& hq = m.buildings[playerBase].cell;
				Point mid;
				mid.r = (from.r + hq.r) / 2;
				mid.c = (from.c + hq.c) / 2;
				wi.staging = Offset(mid, kDirs[(w * 7 + d * 3) % 16][0] * 3 / 10, kDirs[(w * 7 + d * 3) % 16][1] * 3 / 10);
				wi.target = hq;
				waveInfo.push_back(wi);
			}
			m.objectives.push_back(o);
		}
		for (int w = 0; w < waves; w++) {
			Objective o;
			o.priority = 2;
			o.hidden = true;
			char flag[16];
			snprintf(flag, sizeof(flag), "cleared%d", w);
			o.conditions.push_back(Flag(flag));
			m.clearedObjectives.push_back((int)m.objectives.size());
			m.objectives.push_back(o);
		}
	}

	void DefenseObjectives(const std::vector<int>& siteFirst, int playerBase, int waves)
	{
		if (m.spec.rogue) {
			WaveDefenseObjectives(siteFirst, playerBase);
			return;
		}
		const int hold = 180 + 60 * waves;
		{
			Objective o;
			o.titleString = 60262;
			o.points = 50000;
			o.conditions.push_back(Elapsed(hold));
			o.failures.push_back(DestroyBuilding(playerBase));
			Marker(o, m.buildings[playerBase].cell);
			o.model = "S_HQ";
			o.modelType = 438;
			m.objectives.push_back(o);
		}
		{
			Objective o;
			o.titleString = 60263;
			o.priority = 2;
			o.points = 20000;
			for (int f : siteFirst)
				o.conditions.push_back(DestroyBuilding(f));
			Marker(o, m.buildings[siteFirst[0]].cell);
			o.model = "L_TurretGenerator";
			o.modelType = 72;
			m.objectives.push_back(o);
		}
		for (int w = 0; w < waves; w++) {
			Objective o;
			o.priority = 2;
			o.hidden = true;
			o.conditions.push_back(Elapsed(20 + w * (hold - 60) / waves));
			o.messageString = 60264;
			WaveInfo wi;
			wi.trigger = (int)m.objectives.size();
			const Point& from = m.sites[w % m.sites.size()];
			wi.staging = Offset(from, kDirs[(w * 7) % 16][0] * 7 / 10, kDirs[(w * 7) % 16][1] * 7 / 10);
			wi.target = m.buildings[playerBase].cell;
			waveInfo.push_back(wi);
			m.objectives.push_back(o);
		}
	}
};

// --- writing ------------------------------------------------------------------------------

void Put32(std::vector<uint8_t>& out, uint32_t v)
{
	for (int i = 0; i < 4; i++)
		out.push_back((uint8_t)(v >> (8 * i)));
}

void PutF(std::vector<uint8_t>& out, float f)
{
	uint32_t v;
	memcpy(&v, &f, 4);
	Put32(out, v);
}

uint64_t Fnv(uint64_t h, const void* data, size_t n)
{
	const uint8_t* p = (const uint8_t*)data;
	for (size_t i = 0; i < n; i++) {
		h ^= p[i];
		h *= 0x100000001b3ULL;
	}
	return h;
}

const int kTerrainType = 2;		// the most common type of the original maps

std::vector<uint8_t> TerrainPacket(const GeneratedMap& m)
{
	std::vector<uint8_t> out;
	out.reserve(kSide * kSide * 32);
	for (int i = 0; i < kSide * kSide; i++) {
		// normal, elevation, textureData, localRGBLight, terrainType, selected, water, shadow, highlighted
		PutF(out, 0.0f);
		PutF(out, 0.0f);
		PutF(out, 1.0f);
		PutF(out, (float)m.height[i] / 16.0f);
		Put32(out, 0xffff0000u | kTerrainType);
		Put32(out, 0);
		Put32(out, kTerrainType);
		Put32(out, 0);
	}
	return out;
}

std::vector<uint8_t> ObjectPacket(const GeneratedMap& m)
{
	std::vector<uint8_t> out;
	Put32(out, (uint32_t)m.buildings.size());
	for (const Building& b : m.buildings) {
		Put32(out, (uint32_t)b.type);
		PutF(out, (float)X3(b.cell) / 3.0f);
		PutF(out, (float)Y3(b.cell) / 3.0f);
		PutF(out, (float)CellHeightH(m, b.cell.r, b.cell.c) / 16.0f);
		PutF(out, (float)b.rotation);
		Put32(out, 0);	// damage
		Put32(out, (uint32_t)b.team);
		const int parent = b.parent < 0 ? -1 : ((m.buildings[b.parent].cell.r << 16) | m.buildings[b.parent].cell.c);
		Put32(out, (uint32_t)parent);
		Put32(out, 0);
		Put32(out, 0);
	}
	return out;
}

// colours: grass by height, rock on slopes, dirt on roads, light from the north-west
void VertexColour(const GeneratedMap& m, int r, int c, int rgb[3])
{
	const int h = Hc(m, r, c);
	const int gx = Hc(m, r, c + 1) - Hc(m, r, c - 1);		// over 256 units
	const int gy = Hc(m, r - 1, c) - Hc(m, r + 1, c);
	const int slope = Max(Abs(gx), Abs(gy));					// 1/16 unit per 256 units
	const int rock = Clamp((slope - W(90)) * 256 / W(100), 0, 256);
	const int t = Clamp((h - W(kBaseHeight)) * 256 / W(700), 0, 256);
	int base[3] = {70 + 30 * t / 256, 96 + 20 * t / 256, 52 + 10 * t / 256};
	if (m.road[r * kSide + c]) {
		base[0] = 132;
		base[1] = 116;
		base[2] = 88;
	}
	static const int kStone[3] = {120, 112, 100};
	const int shade = 192 + Clamp((gx - gy) * 64 / W(64), -64, 64);	// 128..256 of 256
	for (int k = 0; k < 3; k++)
		rgb[k] = Clamp((base[k] * (256 - rock) + kStone[k] * rock) / 256 * shade / 256, 0, 255);
}

std::vector<uint8_t> Tga(int side, int bpp, const std::vector<uint8_t>& rgb)
{
	std::vector<uint8_t> out = {0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		(uint8_t)(side & 255), (uint8_t)(side >> 8), (uint8_t)(side & 255), (uint8_t)(side >> 8),
		(uint8_t)bpp, (uint8_t)(0x20 | (bpp == 32 ? 8 : 0))};
	out.reserve(out.size() + (size_t)side * side * (bpp / 8));
	for (size_t i = 0; i + 2 < rgb.size(); i += 3) {
		out.push_back(rgb[i + 2]);
		out.push_back(rgb[i + 1]);
		out.push_back(rgb[i]);
		if (bpp == 32)
			out.push_back(255);
	}
	return out;
}

std::vector<uint8_t> ColourPixels(const GeneratedMap& m, int side, bool grain)
{
	std::vector<int> vc(kSide * kSide * 3);
	for (int r = 0; r < kSide; r++)
		for (int c = 0; c < kSide; c++)
			VertexColour(m, r, c, &vc[(r * kSide + c) * 3]);
	std::vector<uint8_t> px((size_t)side * side * 3);
	for (int y = 0; y < side; y++) {
		// pixel centre in vertex units, times 4096
		const int64_t fy = ((int64_t)(2 * y + 1) * kSide * 4096) / (2 * side);
		const int vr = Min((int)(fy / 4096), kSide - 2), ty = Min((int)(fy - (int64_t)vr * 4096), 4096);
		for (int x = 0; x < side; x++) {
			const int64_t fx = ((int64_t)(2 * x + 1) * kSide * 4096) / (2 * side);
			const int vcol = Min((int)(fx / 4096), kSide - 2), tx = Min((int)(fx - (int64_t)vcol * 4096), 4096);
			const int noise = grain ? (int)(Hash3(m.spec.seed, x, y) % 13) - 6 : 0;
			for (int k = 0; k < 3; k++) {
				const int a = vc[(vr * kSide + vcol) * 3 + k], b = vc[(vr * kSide + vcol + 1) * 3 + k];
				const int c = vc[((vr + 1) * kSide + vcol) * 3 + k], d = vc[((vr + 1) * kSide + vcol + 1) * 3 + k];
				const int top = Lerp(a, b, tx), bottom = Lerp(c, d, tx);
				px[((size_t)y * side + x) * 3 + k] = (uint8_t)Clamp(Lerp(top, bottom, ty) + noise, 0, 255);
			}
		}
	}
	return px;
}

std::vector<uint8_t> PakWithGuid(const GeneratedMap& m, const uint8_t guid[16])
{
	std::vector<std::vector<uint8_t>> packets;
	packets.push_back(TerrainPacket(m));
	packets.push_back(ObjectPacket(m));
	packets.push_back(std::vector<uint8_t>(4, 0));	// tactical map buildings: none
	packets.push_back(Tga(kTacMapSide, 32, ColourPixels(m, kTacMapSide, false)));
	packets.push_back(std::vector<uint8_t>());		// movement data: built at load
	packets.push_back(std::vector<uint8_t>(guid, guid + 16));
	const uint32_t kRaw = 0, kNul = 7;
	std::vector<uint8_t> out;
	Put32(out, 0xFEEDFACEu);
	const uint32_t first = (uint32_t)(packets.size() + 2) * 4;
	Put32(out, first);
	uint32_t offset = first;
	for (size_t i = 0; i < packets.size(); i++) {
		Put32(out, offset | ((i == 4 ? kNul : kRaw) << 29));
		offset += (uint32_t)packets[i].size();
	}
	for (const auto& p : packets)
		out.insert(out.end(), p.begin(), p.end());
	return out;
}

struct Fit {
	std::string s;
	void line(const std::string& l) { s += l; s += "\r\n"; }
	void block(const char* name) { s += "["; s += name; s += "]\r\n"; }
	void blockf(const char* fmt, int a, int b = 0)
	{
		char buf[96];
		snprintf(buf, sizeof(buf), fmt, a, b);
		block(buf);
	}
	void kv(const char* type, const char* key, const std::string& value) { line(std::string(type) + " " + key + " = " + value); }
	void kl(const char* type, const char* key, long v) { kv(type, key, std::to_string(v)); }
	void ks(const char* key, const std::string& v) { kv("st", key, "\"" + v + "\""); }
	void kb(const char* key, bool v) { kv("b", key, v ? "TRUE" : "FALSE"); }
	void end() { s += "\r\n"; }
};

void ConditionLines(Fit& f, const GeneratedMap& m, const Condition& c, const char* speciesKey)
{
	switch (c.kind) {
	case Condition::DESTROY_STRUCTURE: {
		const Point& p = m.buildings[c.ref].cell;
		f.ks(speciesKey, "DestroySpecificStructure");
		f.kv("f", "PositionX", Thirds(X3(p)));
		f.kv("f", "PositionY", Thirds(Y3(p)));
		f.kl("ul", "CellX", p.r);
		f.kl("ul", "CellY", p.c);
		f.kl("ul", "Commander", -1);
		break;
	}
	case Condition::DESTROY_UNIT: {
		const Point& p = m.units[c.ref].cell;
		f.ks(speciesKey, "DestroySpecificEnemyUnit");
		f.kv("f", "PositionX", Thirds(X3(p)));
		f.kv("f", "PositionY", Thirds(Y3(p)));
		break;
	}
	case Condition::MOVE_MECHS_TO_AREA:
		f.ks(speciesKey, "MoveAllSurvivingMechsToArea");
		f.kv("f", "TargetCenterX", Thirds(X3(c.at)));
		f.kv("f", "TargetCenterY", Thirds(Y3(c.at)));
		f.kv("f", "TargetRadius", Whole(c.radius));
		break;
	case Condition::MOVE_ANY_TO_AREA:
		f.ks(speciesKey, "MoveAnyUnitToArea");
		f.kv("f", "TargetCenterX", Thirds(X3(c.at)));
		f.kv("f", "TargetCenterY", Thirds(Y3(c.at)));
		f.kv("f", "TargetRadius", Whole(c.radius));
		break;
	case Condition::FLAG_SET:
		f.ks(speciesKey, "BooleanFlagIsSet");
		f.ks("FlagID", c.flag);
		break;
	case Condition::ELAPSED_TIME:
		f.ks(speciesKey, "ElapsedMissionTime");
		f.kv("f", "Time", Whole(c.seconds));
		break;
	}
}

void ObjectiveBlocks(Fit& f, const GeneratedMap& m)
{
	f.block("Objectives Version");
	f.kl("ul", "Version", 3);
	f.end();
	for (int team = 0; team < 8; team++) {
		std::vector<const Objective*> list;	// M7: each versus side has its own
		for (const Objective& o : m.objectives)
			if (o.team == team)
				list.push_back(&o);
		const size_t count = list.size();
		f.blockf("Team%dObjectives", team);
		f.kl("ul", "NumObjectives", (long)count);
		f.end();
		for (size_t i = 0; i < count; i++) {
			const Objective& o = *list[i];
			char head[64];
			snprintf(head, sizeof(head), "Team%dObjective%d", team, (int)i);
			f.block(head);
			const std::string id = "objective" + std::to_string(i);
			f.ks("Title", id);
			f.kb("TitleUseResourceString", o.titleString != 0);
			f.kl("ul", "TitleResourceStringID", o.titleString);
			f.ks("Description", id);
			f.kb("DescriptionUseResourceString", o.titleString != 0);
			f.kl("ul", "DescriptionResourceStringID", o.titleString);
			f.kl("ul", "Priority", o.priority);
			f.kl("ul", "ResourcePoints", o.points);
			f.kb("PreviousPrimaryObjectiveMustBeComplete", false);
			f.kb("AllPreviousPrimaryObjectivesMustBeComplete", false);
			f.kb("DisplayMarker", o.marker);
			f.kv("f", "MarkerX", o.marker ? Thirds(X3(o.markerAt)) : Whole(0));
			f.kv("f", "MarkerY", o.marker ? Thirds(Y3(o.markerAt)) : Whole(0));
			f.kb("HiddenTrigger", o.hidden);
			f.kb("ActivateOnFlag", !o.activateFlag.empty());
			f.ks("ActivateFlagID", o.activateFlag.empty() ? "0" : o.activateFlag);
			f.kb("ResetStatusOnFlag", false);
			f.ks("ResetStatusFlagID", "");
			std::vector<std::string> actions;
			if (!o.setFlag.empty())
				actions.push_back(o.setFlag);
			const int numActions = (int)actions.size() + (o.messageString ? 1 : 0);
			f.kl("ul", "NumConditions", (long)o.conditions.size());
			f.kl("ul", "NumActions", numActions);
			f.kl("ul", "NumFailureConditions", (long)o.failures.size());
			f.kl("ul", "NumFailureActions", 0);
			f.ks("ObjectiveModel", o.model);
			f.kl("l", "ModelType", o.model.empty() ? 0 : 14);
			f.kl("l", "BaseColor", -1);
			f.kl("l", "HighlightColor", -1);
			f.kl("l", "HighlightColor2", -1);
			f.kl("ul", "ModelID Version", 2);
			f.kl("l", "ModelID", o.modelType);
			f.kv("f", "ModelScale", "0.400000");
			f.end();
			for (size_t j = 0; j < o.conditions.size(); j++) {
				f.block((std::string(head) + "Condition" + std::to_string(j)).c_str());
				ConditionLines(f, m, o.conditions[j], "ConditionSpeciesString");
				f.end();
			}
			for (size_t j = 0; j < o.failures.size(); j++) {
				f.block((std::string(head) + "FailureCondition" + std::to_string(j)).c_str());
				ConditionLines(f, m, o.failures[j], "FailureConditionSpeciesString");
				f.end();
			}
			int a = 0;
			for (const std::string& flag : actions) {
				f.block((std::string(head) + "Action" + std::to_string(a++)).c_str());
				f.ks("ActionSpeciesString", "SetBooleanFlag");
				f.ks("FlagID", flag);
				f.kb("Value", true);
				f.end();
			}
			if (o.messageString) {
				f.block((std::string(head) + "Action" + std::to_string(a++)).c_str());
				f.ks("ActionSpeciesString", "DisplayResourceTextMessage");
				f.kl("ul", "ResourceStringID", o.messageString);
				f.end();
			}
		}
	}
}

} // namespace

// --- public -------------------------------------------------------------------------------

std::string MapName(const MapSpec& spec)
{
	char buf[32];
	static const char kLetters[NUM_MAP_MODES + 1] = "adesrvw";
	char letter = kLetters[Clamp(spec.mode, 0, NUM_MAP_MODES - 1)];
	if (spec.rogue && (spec.mode == MAP_ASSAULT || spec.mode == MAP_DEFENSE))
		letter = spec.mode == MAP_ASSAULT ? 'x' : 'z';	// file names are lower case
	snprintf(buf, sizeof(buf), "gen1_%c%08x_%02d", letter, spec.seed, Clamp(spec.difficulty, 1, 99));
	return buf;
}

bool ParseMapName(const char* name, MapSpec& spec)
{
	if (!name || strlen(name) != 17 || strncmp(name, "gen1_", 5) != 0 || name[14] != '_')
		return false;
	static const char kLetters[NUM_MAP_MODES + 1] = "adesrvw";
	const bool rogue = name[5] == 'x' || name[5] == 'z';
	const char* letter = strchr(kLetters, rogue ? (name[5] == 'x' ? 'a' : 'd') : name[5]);
	if (!name[5] || !letter)
		return false;
	uint32_t seed = 0;
	for (int i = 6; i < 14; i++) {
		const char ch = name[i];
		int v;
		if (ch >= '0' && ch <= '9')
			v = ch - '0';
		else if (ch >= 'a' && ch <= 'f')
			v = ch - 'a' + 10;
		else
			return false;
		seed = (seed << 4) | (uint32_t)v;
	}
	if (name[15] < '0' || name[15] > '9' || name[16] < '0' || name[16] > '9')
		return false;
	const int difficulty = (name[15] - '0') * 10 + (name[16] - '0');
	if (difficulty < 1)
		return false;
	spec.seed = seed;
	spec.mode = (int)(letter - kLetters);
	spec.difficulty = difficulty;
	spec.rogue = rogue;
	return true;
}

int EnemyBudget(int level)
{
	int64_t b = 6000;	// 60 points, in hundredths
	for (int i = 1; i < Clamp(level, 1, 30); i++)
		b = b * 118 / 100;
	return (int)(b / 100);
}

int ElitePercent(int level) { return Min(5 + 4 * (Max(level, 1) - 1), 45); }
int ReinforcementWaves(int level) { return 1 + (Max(level, 1) - 1) / 2; }
int RogueDefenseWaves(int level) { return Clamp(3 + Max(level, 1) / 2, 3, 7); }

bool Generate(const MapSpec& spec, GeneratedMap& out, std::string* error)
{
	std::string why;
	for (int attempt = 0; attempt < 8; attempt++) {
		out = GeneratedMap();
		out.spec = spec;
		out.spec.difficulty = Clamp(spec.difficulty, 1, 99);
		out.name = MapName(out.spec);
		const uint32_t seed = attempt == 0 ? spec.seed : Mix(spec.seed + 0x9E3779B9u * (uint32_t)attempt);
		Builder b(out, Hash3(seed, out.spec.mode, out.spec.difficulty));
		if (b.Build(why)) {
			out.attempts = attempt + 1;
			uint8_t zero[16] = {};
			const std::vector<uint8_t> pak = PakWithGuid(out, zero);
			const std::vector<uint8_t> pass = PassabilityFile(out);
			const std::string fit = FitFile(out);
			uint64_t a = 0xcbf29ce484222325ULL, c = 0x84222325cbf29ce4ULL;
			for (uint64_t* h : {&a, &c}) {
				*h = Fnv(*h, pak.data(), pak.size());
				*h = Fnv(*h, pass.data(), pass.size());
				*h = Fnv(*h, fit.data(), fit.size());
			}
			for (int i = 0; i < 8; i++) {
				out.guid[i] = (uint8_t)(a >> (8 * i));
				out.guid[8 + i] = (uint8_t)(c >> (8 * i));
			}
			return true;
		}
	}
	if (error)
		*error = why;
	return false;
}

float CellX(const Point& p) { return (float)X3(p) / 3.0f; }
float CellY(const Point& p) { return (float)Y3(p) / 3.0f; }
float CellHeight(const GeneratedMap& map, const Point& p) { return (float)CellHeightH(map, p.r, p.c) / 16.0f; }

uint32_t ContentHash(const GeneratedMap& m)
{
	uint64_t h = 0xcbf29ce484222325ULL;
	for (int v : m.height) {
		const uint32_t u = (uint32_t)v;
		const uint8_t b[4] = {(uint8_t)u, (uint8_t)(u >> 8), (uint8_t)(u >> 16), (uint8_t)(u >> 24)};
		h = Fnv(h, b, 4);
	}
	h = Fnv(h, m.passable.data(), m.passable.size());
	auto add = [&](int v) {
		const uint32_t u = (uint32_t)v;
		const uint8_t b[4] = {(uint8_t)u, (uint8_t)(u >> 8), (uint8_t)(u >> 16), (uint8_t)(u >> 24)};
		h = Fnv(h, b, 4);
	};
	for (const Building& b : m.buildings) {
		add(b.type); add(b.cell.r); add(b.cell.c); add(b.team); add(b.parent);
	}
	for (const Unit& u : m.units) {
		add(u.object); add(u.cell.r); add(u.cell.c); add(u.tier); add(u.trigger); add(u.elite);
		h = Fnv(h, u.pilot, strlen(u.pilot));
		h = Fnv(h, u.brain, strlen(u.brain));
	}
	for (const Objective& o : m.objectives) {
		add(o.titleString); add(o.priority); add((int)o.conditions.size()); add((int)o.failures.size());
		for (const Condition& c : o.conditions) {
			add(c.kind); add(c.ref); add(c.seconds);
		}
	}
	return (uint32_t)(h ^ (h >> 32));
}

std::vector<uint8_t> PakFile(const GeneratedMap& map) { return PakWithGuid(map, map.guid); }

std::vector<uint8_t> ColorMapTga(const GeneratedMap& map) { return Tga(kColorMapSide, 24, ColourPixels(map, kColorMapSide, true)); }

std::vector<uint8_t> PassabilityFile(const GeneratedMap& map)
{
	std::vector<uint8_t> out = {'M', 'C', '2', 'P', 'A', 'S', 'S', '1'};
	Put32(out, (uint32_t)kCellSide);
	out.insert(out.end(), map.passable.begin(), map.passable.end());
	return out;
}

// --- M6 R3: a roguelike level's shop ---------------------------------------------

namespace {
// Rarity tiers; a tier's weight grows with the level (ShopWeight).
const char* const kShopMechs[4][8] = {
	{"Flea", "Raven", "UrbanMech", "Wolfhound", "Hunchback", "Hollander", "Enfield", "Catapult"},
	{"Bushwacker", "Jaegermech", "Cougar", "Uller", "Shadowcat", "Menshen", "Werewolf", nullptr},
	{"Madcat", "Ryoken", "Thor", "Vulture", "Zeus", "Starslayer", "Cyclops", "Bloodasp"},
	{"Atlas", "Highlander", "Anubis", "Shootist", "LaoHu", "ShaYu", nullptr, nullptr},
};
// the co-op shop's Inner Sphere weapons and equipment (data/missions/coop01purchase.fit)
const int kShopComponents[] = {7, 10, 25, 156, 145, 140, 155, 100, 101, 102, 114, 125, 120, 144, 142, 143, 141, 104};
// and its pilots (a purchase file without pilots leaves the pilot list empty)
const char* const kShopPilots[] = {"Chopper", "Claymore", "Creep", "Flash", "Hacksaw", "Hammer", "Jinx",
	"Longshot", "Psycho", "Shadow", "Cobra", "Dagger", "Palerider", "Payback", "Nuke", "Twitch", "Worm",
	"Bubba", "Scooter", "Steel", "Venom", "Wicked", "Ghost", "Meat", "Mother", "Rooster"};
}

int ShopWeight(int tier, int level)
{
	switch (tier) {
	case 0: return 100;
	case 1: return 20 + 10 * level;
	case 2: return Max(0, (level - 3) * 12);
	default: return Max(0, (level - 7) * 10);
	}
}

std::vector<std::string> ShopMechs(const MapSpec& spec, int salt)
{
	Rng rng(Hash3(spec.seed, 0x5409 + salt * 0x10000, spec.difficulty));
	std::vector<std::string> out;
	bool taken[4][8] = {};
	// two common 'Mechs in every shop, so a drop can always be bought
	for (int i = 0; i < kShopSize; i++) {
		int tier = 0;
		if (i >= 2) {
			int total = 0;
			for (int t = 0; t < 4; t++)
				total += ShopWeight(t, spec.difficulty);
			int roll = rng.range(0, total - 1);
			while (tier < 3 && roll >= ShopWeight(tier, spec.difficulty))
				roll -= ShopWeight(tier++, spec.difficulty);
		}
		int count = 0;
		while (count < 8 && kShopMechs[tier][count])
			count++;
		int pick = rng.range(0, count - 1);
		for (int tries = 0; tries < count && taken[tier][pick]; tries++)
			pick = (pick + 1) % count;
		if (taken[tier][pick])
			continue;
		taken[tier][pick] = true;
		out.push_back(kShopMechs[tier][pick]);
	}
	return out;
}

std::string ShopName(const std::string& mapName, int salt)
{
	if (salt <= 0)
		return mapName + "shop";
	char hex[8];
	snprintf(hex, sizeof(hex), "%02x", salt & 0xff);
	return mapName + "shop" + hex;
}

std::string ShopName(const GeneratedMap& m)
{
	return ShopName(m.name, 0);
}

std::string ShopFile(const GeneratedMap& m, int salt)
{
	std::string s = "FITini\n\n// The shop of a roguelike level (code/gen/mapgen.cpp ShopMechs): made with the map.\n\n[Components]\n\nb AllComponents = FALSE\n\n";
	char line[96];
	int n = 0;
	for (int c : kShopComponents) {
		snprintf(line, sizeof(line), "l Component%d = %d\n", n++, c);
		s += line;
	}
	s += "\n[Mechs]\n\n";
	n = 0;
	for (const std::string& mech : ShopMechs(m.spec, salt)) {
		snprintf(line, sizeof(line), "st Mech%d = \"%s\"\n", n++, mech.c_str());
		s += line;
	}
	s += "\n[Pilots]\n\n";
	n = 0;
	for (const char* pilot : kShopPilots) {
		snprintf(line, sizeof(line), "st Pilot%d = \"pmp_%s\"\n", n++, pilot);
		s += line;
	}
	return s + "\nFITend\n";
}

std::string FitFile(const GeneratedMap& m)
{
	Fit f;
	f.line("FITini");
	f.end();
	// light and camera: mc2_m01's
	f.block("Cameras");
	static const char* const kCamera[] = {"f ProjectionAngle = 35.000000", "f PositionZ = 0.000000", "b Ready = TRUE",
		"uc LightRed = 255", "uc LightGreen = 242", "uc LightBlue = 218", "uc AmbientBlue = 90", "uc AmbientGreen = 75",
		"uc AmbientRed = 66", "uc TerrainShadowColorEnabled = 0", "uc TerrainShadowBlue = 90",
		"uc TerrainShadowGreen = 75", "uc TerrainShadowRed = 66", "uc DayLightRed = 255", "uc DayLightGreen = 242",
		"uc DayLightBlue = 218", "uc DayAmbientBlue = 90", "uc DayAmbientGreen = 75", "uc DayAmbientRed = 66",
		"uc SunsetLightRed = 205", "uc SunsetLightGreen = 84", "uc SunsetLightBlue = 31", "uc NightLightRed = 64",
		"uc NightLightGreen = 64", "uc NightLightBlue = 64", "uc NightAmbientBlue = 32", "uc NightAmbientGreen = 32",
		"uc NightAmbientRed = 32", "uc SeenBlue = 255", "uc SeenGreen = 0", "uc SeenRed = 0", "uc BaseBlue = 47",
		"uc BaseGreen = 47", "uc BaseRed = 47", "f LightDirPitch = 37.000000", "f DayLightPitch = 37.000000",
		"f DayToNightTime = -1.000000", "f LightDirYaw = 172.000000", "f NewScale = 0.579517",
		"f StartRotation = -170.000000", "f[3] LODScales = 1.00, 0.50, 0.30,", "f ElevationAdjustFactor = 150.000000",
		"f ZoomMax = 1.000000", "f ZoomMin = 0.100000", "f FOVMax = 0.000000", "f FOVMin = 0.000000",
		"f FogStart = -1000.000000", "f FogFull = -1001.000000", "ul FogColor = 13559807",
		"f FogTransparency = 1.000000", "l UserMin = 0", "l UserMax = 500", "l BaseTerrain = 2"};
	f.kv("f", "PositionX", Thirds(X3(m.spawn)));
	f.kv("f", "PositionY", Thirds(Y3(m.spawn)));
	for (const char* l : kCamera)
		f.line(l);
	f.end();
	f.block("Water");
	for (const char* l : {"f Elevation = -1000.000000", "f Frequency = 4.000000", "f Ampliture = 2.000000",
			"ul AlphaShallow = 1677721600", "ul AlphaMiddle = -1358954496", "ul AlphaDeep = -16777216",
			"f AlphaDepth = 15.000000", "f ShallowDepth = 15.000000"})
		f.line(l);
	f.end();
	f.block("Terrain");
	for (const char* l : {"l UserMin = 0", "l UserMax = 500", "f TerrainMinX = -7680.000000", "f TerrainMinY = 7680.000000",
			"uc Noise = 0", "uc Threshold = 1", "f DetailTextureTilingFactor = 30.000000",
			"f WaterTextureTilingFactor = 48.000000", "f WaterDetailTilingFactor = 45.000000"})
		f.line(l);
	f.end();

	const bool versus = m.spec.mode == MAP_CAPTURE || m.spec.mode == MAP_ANNIHILATE;
	// parts: the players' four drop zones, then the enemy force
	const int numParts = kPlayerSlots + (int)m.units.size();
	f.block("Warriors");
	f.kl("ul", "NumWarriors", numParts);
	f.end();
	for (int i = 1; i <= numParts; i++) {
		const Unit* u = i > kPlayerSlots ? &m.units[i - kPlayerSlots - 1] : nullptr;
		f.blockf("Warrior%d", i);
		f.ks("Profile", u ? u->pilot : "pmp_chopper");
		f.ks("Brain", u ? u->brain : "PBrain");
		f.kl("l", "NumCells", u ? 3 : 0);
		const bool wave = u && u->trigger >= 0;
		const bool rival = u && u->rival >= 0;
		f.kl("l", "NumStaticVars", wave ? 3 : rival ? 2 : 0);
		f.end();
		if (!u)
			continue;
		const int cells[3][3] = {{2, 1, u->radius}, {9, 0, 1}, {28, 0, 0}};
		for (int j = 0; j < 3; j++) {
			f.blockf("Warrior%dCell%d", i, j);
			f.kl("l", "Cell", cells[j][0]);
			f.kl("l", "MemType", cells[j][1]);
			if (cells[j][1] == 1)
				f.kv("f", "Value", Whole(cells[j][2]));
			else
				f.kl("l", "Value", cells[j][2]);
			f.end();
		}
		if (rival) {
			f.blockf("Warrior%dStatic%d", i, 0);
			f.kl("l", "type", 1);
			f.ks("Name", "TargetX");
			f.kv("f", "Value", Thirds(X3(u->target)));
			f.end();
			f.blockf("Warrior%dStatic%d", i, 1);
			f.kl("l", "type", 1);
			f.ks("Name", "TargetY");
			f.kv("f", "Value", Thirds(Y3(u->target)));
			f.end();
		}
		if (wave) {
			f.blockf("Warrior%dStatic%d", i, 0);
			f.kl("l", "type", 0);
			f.ks("Name", "Trigger");
			f.kl("l", "Value", u->trigger);
			f.end();
			f.blockf("Warrior%dStatic%d", i, 1);
			f.kl("l", "type", 1);
			f.ks("Name", "TargetX");
			f.kv("f", "Value", Thirds(X3(u->target)));
			f.end();
			f.blockf("Warrior%dStatic%d", i, 2);
			f.kl("l", "type", 1);
			f.ks("Name", "TargetY");
			f.kv("f", "Value", Thirds(Y3(u->target)));
			f.end();
		}
	}
	f.block("Parts");
	f.kl("ul", "NumParts", numParts);
	f.end();
	for (int i = 1; i <= numParts; i++) {
		const Unit* u = i > kPlayerSlots ? &m.units[i - kPlayerSlots - 1] : nullptr;
		const int slot = i - 1;
		Point at = u ? u->cell : Offset(m.spawn, (slot % 2) * 256 - 128, (slot / 2) * 256 - 128);
		if (!u && versus)	// M7: even slots drop at side 0, odd ones at side 1
			at = Offset(slot % 2 ? m.spawn2 : m.spawn, (slot / 2) * 256 - 128, 0);
		const long colour = u ? -65536 : -16711936;
		f.blockf("Part%d", i);
		f.kl("ul", "ObjectNumber", u ? u->object : 45);
		f.kl("ul", "ControlType", 2);
		f.kb("PlayerPart", !u);
		f.kl("c", "MyIcon", 0);
		const bool rivalPart = u && u->rival >= 0;
		f.kl("c", "TeamID", u ? (rivalPart ? u->rival : u->ally ? 0 : kEnemyTeam) : slot);
		f.kl("c", "CommanderID", u ? (rivalPart ? kRivalCommander : u->ally ? kAllyCommander : kEnemyTeam) : slot);
		if (u && u->ally)
			f.kl("l", "CoopAlly", 1);
		if (rivalPart)
			f.kl("l", "VersusRival", u->rival);
		f.kl("ul", "Pilot", i);
		f.kv("f", "PositionX", Thirds(X3(at)));
		f.kv("f", "PositionY", Thirds(Y3(at)));
		f.kv("f", "Rotation", Whole(0));
		f.kl("l", "Active", 1);
		f.kl("l", "Exists", 1);
		f.kl("l", "CoopTier", u ? u->tier : 1);
		f.kv("f", "Damage", Whole(u && u->wreck ? 1 : 0));
		f.kl("ul", "BaseColor", colour);
		f.kl("ul", "HighlightColor1", colour);
		f.kl("ul", "HighlightColor2", colour);
		f.kl("ul", "SelfRepairBehavior", 1);
		f.kl("ul", "ControlDataType", 1);
		f.ks("ObjectProfile", u ? u->profile : "PM207300");
		f.ks("CSVFile", u ? u->csv : "Werewolf");
		f.kl("ul", "VariantNumber", 0);
		f.kl("ul", "SquadNum", i);
		f.kl("ul", "NumAlternatives", 0);
		f.kl("ul", "AlternativeStartIndex", 0);
		f.line("l[15] IndicesOfAlternatives = -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,");
		f.end();
	}
	f.block("Teams");
	f.end();
	for (int i = 0; i < kPlayerSlots; i++) {
		f.blockf("Commander%dGroup:%d", i, 0);
		f.line("l[12] Mates = " + std::to_string(i + 1) + ",0,0,0,0,0,0,0,0,0,0,0,");
		f.end();
	}
	for (int side = 0; side < 3; side++) {
		std::vector<int> members;	// part numbers: the enemy, the allies, the versus rivals
		for (int k = 0; k < (int)m.units.size(); k++)
			if ((m.units[k].rival >= 0) ? side == 2 : (side < 2 && m.units[k].ally == (side == 1)))
				members.push_back(kPlayerSlots + 1 + k);
		static const int kGroupCommander[3] = {kEnemyTeam, kAllyCommander, kRivalCommander};
		for (int k = 0, g = 0; k < (int)members.size(); k += 12, g++) {
			f.blockf("Commander%dGroup:%d", kGroupCommander[side], g);
			std::string mates = "l[12] Mates = ";
			for (int j = 0; j < 12; j++)
				mates += std::to_string(k + j < (int)members.size() ? members[k + j] : 0) + ",";
			f.line(mates);
			f.end();
		}
	}
	f.block("Artillery");
	for (const char* l : {"l NumLargeStrikes = 0", "l NumSmallStrikes = 0", "l NumSensorStrikes = 0", "l NumCameraStrikes = 0"})
		f.line(l);
	f.end();

	// IDS_GEN_NAME_* and IDS_GEN_BLURB_* by mode
	static const int kNames[NUM_MAP_MODES] = {60253, 60254, 60269, 60270, 60271, 60370, 60371};
	static const int kBlurbs[NUM_MAP_MODES] = {60255, 60256, 60272, 60273, 60274, 60372, 60373};
	const int mode = Clamp(m.spec.mode, 0, NUM_MAP_MODES - 1);
	const bool rogue = m.spec.rogue && (mode == MAP_ASSAULT || mode == MAP_DEFENSE);
	f.block("MissionSettings");
	f.ks("MissionName", m.name);
	f.kb("MissionNameUseResourceString", true);
	f.kl("ul", "MissionNameResourceStringID", rogue ? 60300 + mode : kNames[mode]);	// IDS_GEN_NAME_ROGUE_*
	f.ks("Author", "MechCommander 2 source port map generator");
	f.ks("Blurb", m.name);
	f.kb("BlurbUseResourceString", true);
	f.kl("ul", "BlurbResourceStringID", rogue ? 60302 + mode : kBlurbs[mode]);	// IDS_GEN_BLURB_ROGUE_*
	f.ks("Blurb2", "");
	f.kb("Blurb2UseResourceString", false);
	f.kl("ul", "Blurb2ResourceStringID", 0);
	f.kv("f", "TimeLimit", "3600.000000");
	f.kv("f", "DropWeightLimit", "400.000000");
	f.kl("l", "ResourcePoints", 0);
	f.kl("ul", "IsSinglePlayer", 0);
	f.kl("ul", "MaximumNumberOfTeams", versus ? 2 : 1);
	f.kl("ul", "MaximumNumberOfPlayers", versus ? 2 : kPlayerSlots);
	f.kl("uc", "scenarioTuneNum", 0);
	f.ks("AVIFilename", "");
	f.kl("l", "AdditionalCBills", 0);
	f.kl("ul", "NumRandomRPbuildings", 0);
	f.ks("DownloadURL", "");
	f.kl("ul", "MissionType", 0);
	f.kb("AirStrikesEnabledDefault", true);
	f.kb("MineLayersEnabledDefault", true);
	f.kb("ScoutCoptersEnabledDefault", true);
	f.kb("SensorProbesEnabledDefault", true);
	f.kb("UnlimitedAmmoEnabledDefault", false);
	f.kb("AllTechEnabledDefault", false);
	f.kb("RepairVehicleEnabledDefault", true);
	f.kb("SalvageCraftEnabledDefault", true);
	f.kb("ResourceBuildingsEnabledDefault", false);
	f.kb("NoVariantsEnabledDefault", false);
	f.kb("ArtilleryPieceEnabledDefault", true);
	f.kb("RPsForMechsEnabledDefault", false);
	f.ks("GameMode", versus ? "versus" : !rogue ? "coop" : mode == MAP_ASSAULT ? "rogue_assault" : "rogue_defense");
	f.ks("PurchaseFile", rogue ? ShopName(m) : std::string("coop01purchase"));	// M6 R3: each level its own shop
	f.kb("GeneratedMap", true);
	f.kb("FogOfWar", true);  // M4 G9: generated maps always have fog of war
	f.end();
	f.block("Weather");
	for (const char* l : {"ul MaxRainDrops = 0", "f StartingRainLevel = 0.000000", "l ChanceOfRain = 0", "f BaseLighteningChance = 0.000000"})
		f.line(l);
	f.end();
	f.block("TheSky");
	f.line("l SkyNumber = 19");
	f.end();
	f.block("Music");
	f.line("uc scenarioTuneNum = 0");
	f.end();
	f.block("NavMarkers");
	f.line("ul NumNavMarkers = 0");
	f.end();
	f.block("ColorMap");
	f.ks("ColorMapName", m.name);
	f.end();
	if (versus) {
		// M7: code/coop/versus.h
		f.block("Versus");
		f.ks("Mode", mode == MAP_CAPTURE ? "capture" : "annihilate");
		f.kl("l", "NumPoints", (long)m.versusPoints.size());
		for (size_t i = 0; i < m.versusPoints.size(); i++) {
			const GeneratedMap::VersusPoint& p = m.versusPoints[i];
			f.kv("f", ("Point" + std::to_string(i) + "X").c_str(), Thirds(X3(p.at)));
			f.kv("f", ("Point" + std::to_string(i) + "Y").c_str(), Thirds(Y3(p.at)));
			f.kl("l", ("Point" + std::to_string(i) + "Base").c_str(), p.base);
		}
		f.end();
	}
	else {
		f.block("CoopMission");
		f.kl("l", "ExtractionObjective", m.extractObjective);
		f.kv("f", "ExtractionTime", Whole(m.extractSeconds));
		f.kl("l", "ResupplyObjective", -1);
		if (m.escortNeeded > 0) {
			f.kl("l", "EscortNeeded", m.escortNeeded);
			f.kv("f", "EscortRadius", Whole(600));
			f.kl("l", "EscortPoints", (long)m.route.size());
			for (size_t i = 0; i < m.route.size(); i++) {
				f.kv("f", ("EscortX" + std::to_string(i)).c_str(), Thirds(X3(m.route[i])));
				f.kv("f", ("EscortY" + std::to_string(i)).c_str(), Thirds(Y3(m.route[i])));
			}
		}
		if (m.salvageNeeded > 0) {
			f.kl("l", "SalvageNeeded", m.salvageNeeded);
			f.kv("f", "SalvageRadius", Whole(250));
			f.kv("f", "SalvageSeconds", Whole(6));
		}
		if (m.reconPermille > 0) {
			f.kl("l", "ReconPermille", m.reconPermille);
			f.kv("f", "ReconTime", Whole(m.reconSeconds));
		}
		if (!m.waveObjectives.empty()) {
			f.kl("l", "WaveCount", (long)m.waveObjectives.size());
			f.kv("f", "WaveFirst", Whole(kWaveFirst));
			f.kv("f", "WaveBreak", Whole(kWaveBreak));
			f.kv("f", "WaveLimit", Whole(kWaveLimit));
			for (size_t w = 0; w < m.waveObjectives.size(); w++) {
				f.kl("l", ("WaveObjective" + std::to_string(w)).c_str(), m.waveObjectives[w]);
				f.kl("l", ("ClearedObjective" + std::to_string(w)).c_str(), m.clearedObjectives[w]);
			}
		}
		if (!m.protect.empty()) {
			// the buildings and the allied units together; half of them must stand
			int allies = 0;
			for (const Unit& u : m.units)
				allies += u.ally;
			const int total = (int)m.protect.size() + allies;
			f.kl("l", "ProtectNeeded", (total + 1) / 2);
			f.kl("l", "ProtectBuildings", (long)m.protect.size());
			for (size_t i = 0; i < m.protect.size(); i++) {
				f.kv("f", ("ProtectX" + std::to_string(i)).c_str(), Thirds(X3(m.buildings[m.protect[i]].cell)));
				f.kv("f", ("ProtectY" + std::to_string(i)).c_str(), Thirds(Y3(m.buildings[m.protect[i]].cell)));
			}
		}
		f.end();
	}
	ObjectiveBlocks(f, m);
	for (int i = 0; i < 8; i++) {
		f.blockf("Player%d", i);
		f.kl("ul", "DefaultTeam", versus ? i % 2 : 0);
		f.end();
	}
	f.block("Script");
	f.ks("ScenarioScript", "multiplayer");
	f.line("FITend");
	return f.s;
}

} // namespace gen
