// SPDX-License-Identifier: GPL-3.0-only
#include "fxcheck.h"

#include <cstdlib>
#include <cstring>
#include <vector>

namespace {

enum { GROUP, PARTICLES, POINTS, SPINNING, SHARDS, PERTS, CARDS, SHAPES, EFFECTS, SINGLE, CARD, SHAPE, TUBE, DEBRIS, LIGHT, KINDS };

// What each kind holds after the common part, as mclib/gosfx/*.cpp read it:
// C L S X curves (constant, line, cubic, points), lower case r after a pair
// of curves = "use the second" byte, b byte, i number, 3 vector, t text,
// e effect number, g shape, d pieces, m most particles, k cross section.
#define PARTICLE "CXLLLCSXXrXSrCLrCLrCLrSLrSLrSLrXXrXLrXLrXLrXLrm"
#define SPIN PARTICLE "CLrXXrbbbb"
#define SOLO "XLrXLrXLrXLrXXrbb"
const char* const kLayout[KINDS] = {
	"", PARTICLE, PARTICLE, SPIN, SPIN "XSrCSr", SPIN "XSrCSrXLrXLrXLrXLri", SPIN "XXrXXrXSrCCCCb", SPIN "gi", SPIN "e",
	SOLO, SOLO "CXrCXrXSrCCCCb", SOLO "gi", "CCLLLCXXSrXSrXLrXLrXLrXLrXSrXSrSSrSSrmkb",
	"CSXXrXSrCLrSLrXXrXLrCLr3d", "XXXXSStb",
};

struct Walk {
	const uint8_t* p;
	size_t size, at = 0;
	std::string why;

	bool bad(const char* what)
	{
		if (why.empty())
			why = std::string(what) + " at byte " + std::to_string(at);
		return false;
	}
	bool skip(uint64_t n)
	{
		if (!why.empty() || n > size - at)
			return bad("the file ends too early");
		at += size_t(n);
		return true;
	}
	uint32_t u32()
	{
		uint32_t v = 0;
		if (skip(4))
			memcpy(&v, p + at - 4, 4);
		return v;
	}
	// numbers gosFX calculates with: one that is not finite spreads until
	// the rotation code calls itself without end
	bool numbers(uint64_t n)
	{
		if (!skip(n * 4))
			return false;
		for (uint64_t i = 0; i < n; ++i) {
			float v;
			memcpy(&v, p + at - (n - i) * 4, 4);
			if (!(v >= -1e6f && v <= 1e6f))
				return bad("a value that is not a number or beyond a million");
		}
		return true;
	}
	uint32_t numberList(uint32_t each)
	{
		const uint32_t n = u32();
		return numbers(uint64_t(n) * each) ? n : 0;
	}
	// a counted list; returns the count, 0 on error
	uint32_t list(size_t each)
	{
		const uint32_t n = u32();
		return skip(uint64_t(n) * each) ? n : 0;
	}
	void text()
	{
		const uint32_t n = u32();
		if (n && why.empty()) {
			if (n > 250)
				bad("too long a name");
			else if (skip(uint64_t(n) + 1) && p[at - 1] != 0)
				bad("a name without an end");
		}
	}
	void curve(char type)
	{
		if (type == 'X') {
			const uint32_t n = numberList(3); // time, slope, value
			if (!n)
				bad("a curve without points");
			float last = -1;
			for (uint32_t i = 0; i < n && why.empty(); ++i) {
				float t;
				memcpy(&t, p + at - size_t(n - i) * 12, 4);
				if (t < 0 || t > 1 || t <= last)
					bad("curve points out of order");
				last = t;
			}
		} else {
			numbers(type == 'C' ? 1 : type == 'L' ? 2 : 4);
		}
	}
	void version()
	{
		const uint32_t magic = u32(), v = u32();
		if (why.empty() && (magic != 0x4D4C5223 || v != 9))
			bad("unknown drawing data");
	}
	void look()
	{
		const uint32_t render = u32(), changes = u32() & 0x3FFF, allows = u32() & 0x3FFF;
		skip(12);
		// a part of the texture's bits would mix two texture numbers
		if ((changes && changes != 0x3FFF) || (allows && allows != 0x3FFF))
			bad("wrong texture mask");
		if (render & 0x3FFF) {
			if ((render & 7) != 1)
				bad("wrong texture number");
			const size_t name = at + 4;
			text();
			if (why.empty() && (at <= name || !p[name]))
				bad("a texture without a name");
			skip(4);
		}
	}
	void shape()
	{
		const uint32_t n = u32();
		for (uint32_t i = 0; i < n && why.empty(); ++i) {
			if (u32() != 102) {
				bad("unknown kind of mesh");
				return;
			}
			const uint32_t corners = numberList(3), uv = numberList(2);
			const uint32_t strips = list(1), mode = u32();
			look();
			const uint32_t index = list(2);
			const size_t first = at - size_t(index) * 2;
			const uint32_t colours = list(4), normals = numberList(3);
			if (!why.empty())
				return;
			if (corners > 1024 || uv != corners || colours != corners || normals != corners || strips || mode != 1 || index % 3)
				bad("a mesh that does not fit together");
			for (uint32_t k = 0; k < index && why.empty(); ++k) {
				uint16_t v;
				memcpy(&v, p + first + k * 2, 2);
				if (v >= corners)
					bad("a mesh with a wrong corner number");
			}
		}
	}
	void effect(std::vector<uint32_t>* starts)
	{
		const uint32_t kind = u32() - 1312;
		// the game's own effects use only these; the others are untested or
		// only the base of another kind
		if (why.empty() && (kind >= KINDS || !strchr("\x0a\x02\x04\x06\x07\x08\x0b\x0c\x0d", int(kind)))) {
			bad("unknown kind of effect");
			return;
		}
		text();
		const uint32_t events = u32();
		for (uint32_t i = 0; i < events && why.empty(); ++i) {
			numbers(1);
			skip(4);
			starts->push_back(u32());
			numbers(12);
		}
		curve('C');
		curve('S');
		curve('S');
		version();
		look();
		for (const char* c = kLayout[why.empty() ? kind : 0]; *c && why.empty(); ++c)
			switch (*c) {
			case 'r':
			case 'b': skip(1); break;
			case 'i': skip(4); break;
			case 'm': {
				// the drawing code has room for 1024 corners (MLR Limits)
				const uint32_t most = u32();
				const uint32_t limit = kind == CARDS ? 256 : kind == SHARDS ? 341 : kind == TUBE ? 128 : 1024;
				if (!most || most > limit)
					bad("max_count is 0 or too high");
				break;
			}
			case 'k':
				if (u32() > 7)
					bad("unknown cross section");
				break;
			case '3': numbers(3); break;
			case 't': text(); break;
			case 'e': starts->push_back(u32()); break;
			case 'g':
				version();
				shape();
				break;
			case 'd': {
				version();
				const uint32_t n = u32();
				for (uint32_t i = 0; i < n && why.empty(); ++i) {
					numbers(7);
					shape();
				}
				break;
			}
			default: curve(*c);
			}
	}
};

std::string lowered(std::string s)
{
	for (char& c : s)
		if (c >= 'A' && c <= 'Z')
			c = char(c - 'A' + 'a');
	return s;
}

std::string trimmed(const std::string& s)
{
	const size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
	return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

} // namespace

bool fxLibraryOk(const uint8_t* data, size_t size, std::string* why)
{
	Walk w;
	w.p = data;
	w.size = size;
	std::vector<std::vector<uint32_t> > starts;
	if (w.u32() != 0x47465823 || w.u32() != 17)
		w.bad("not an effect file of this game");
	const uint32_t n = w.u32();
	if (w.why.empty() && !n)
		w.bad("no effect in the file");
	for (uint32_t i = 0; i < n && w.why.empty(); ++i) {
		starts.emplace_back();
		w.effect(&starts.back());
	}
	if (w.why.empty() && w.at != size)
		w.bad("extra data");
	// every effect starts only effects of the file and never itself
	std::vector<int> state(starts.size(), 0);
	for (size_t i = 0; i < starts.size() && w.why.empty(); ++i) {
		if (state[i])
			continue;
		std::vector<std::pair<uint32_t, size_t> > stack(1, std::make_pair(uint32_t(i), size_t(0)));
		state[i] = 1;
		while (!stack.empty() && w.why.empty()) {
			const uint32_t e = stack.back().first;
			if (stack.back().second == starts[e].size()) {
				state[e] = 2;
				stack.pop_back();
				continue;
			}
			const uint32_t c = starts[e][stack.back().second++];
			if (c >= starts.size()) {
				w.why = "it starts an effect that is not in the file";
			} else if (state[c] == 1) {
				w.why = "an effect starts itself";
			} else if (!state[c]) {
				state[c] = 1;
				stack.push_back(std::make_pair(c, size_t(0)));
			}
		}
	}
	if (!w.why.empty() && why)
		*why = w.why;
	return w.why.empty();
}

bool fxReadWeaponSettings(const std::string& text, FxWeaponSettings* out, std::string* why)
{
	static const char* const known[] = {
		"st effects/flight", "st effects/flash", "st effects/hit", "st effects/miss",
		"ul look/middlergb", "ul look/midedgergb", "ul look/frontrgb", "ul look/backrgb", "uc look/edgealpha",
		"uc look/boltalpha", "f look/bulgewidth", "f look/bulgelength", "f look/projectilelength", "f look/beamwiggle",
		"st look/texturename", "f look/uvanimrate", "f look/uvrepeat", "f look/unitlength", "b look/miptexture",
		"l look/firingsoundfx", "b look/pointlight", "ul look/lightrgb", "f look/maxradius", "f look/outradius",
		"f look/intensity",
	};
	FxWeaponSettings add;
	std::string block;
	int no = 0;
	for (size_t at = 0; at < text.size();) {
		const size_t end = text.find('\n', at) == std::string::npos ? text.size() : text.find('\n', at);
		std::string s = text.substr(at, end - at);
		at = end + 1;
		++no;
		bool quoted = false;
		for (size_t i = 0; i + 1 < s.size(); ++i) {
			if (s[i] == '"')
				quoted = !quoted;
			if (!quoted && s[i] == '/' && s[i + 1] == '/') {
				s.resize(i);
				break;
			}
		}
		s = trimmed(s);
		const std::string low = lowered(s);
		if (low.empty() || low == "fitini" || low == "fitend")
			continue;
		if (s[0] == '[') {
			block = trimmed(low.substr(1, low.find(']') == std::string::npos ? std::string::npos : low.find(']') - 1));
			continue;
		}
		const size_t eq = s.find('=');
		const std::string left = eq == std::string::npos ? std::string() : trimmed(low.substr(0, eq));
		const size_t gap = left.find_first_of(" \t");
		bool ok = false;
		if (gap != std::string::npos) {
			const std::string type = left.substr(0, gap), key = block + "/" + trimmed(left.substr(gap));
			std::string v = trimmed(s.substr(eq + 1));
			if (v.size() >= 2 && v[0] == '"' && v[v.size() - 1] == '"')
				v = v.substr(1, v.size() - 2);
			for (const char* k : known)
				ok = ok || type + " " + key == k;
			char* rest = NULL;
			if (type == "f") {
				const double d = strtod(v.c_str(), &rest);
				ok = ok && !v.empty() && !*rest && d > -1e6 && d < 1e6; // not nan or inf either
			} else if (type == "ul" || type == "uc" || type == "l") {
				const unsigned long n = strtoul(v.c_str(), &rest, 0);
				ok = ok && !v.empty() && !*rest && (type != "uc" || n < 256);
			} else if (type == "st") {
				ok = ok && v.size() < 50; // EffectData, weaponfx.h
			}
			if (ok)
				add[key] = v;
		}
		if (!ok) {
			if (why)
				*why = "line " + std::to_string(no) + ": \"" + s + "\"";
			return false;
		}
	}
	for (FxWeaponSettings::const_iterator i = add.begin(); i != add.end(); ++i)
		(*out)[i->first] = i->second;
	return true;
}

int fxWeaponRow(const std::string& game_path)
{
	static const char prefix[] = "data/effects/weapon_";
	const std::string p = lowered(game_path);
	const size_t n = sizeof(prefix) - 1;
	if (p.compare(0, n, prefix) != 0 || p.size() < n + 5 || p.size() > n + 8 || p.compare(p.size() - 4, 4, ".fit") != 0)
		return -1;
	const std::string digits = p.substr(n, p.size() - 4 - n);
	if (digits.find_first_not_of("0123456789") != std::string::npos)
		return -1;
	return atoi(digits.c_str());
}
