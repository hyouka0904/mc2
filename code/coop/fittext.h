// SPDX-License-Identifier: GPL-3.0-only
// Line helpers for the plain-text FIT files of the new modes
// (coop_modes.fit, data/tutorial/*.fit). No engine dependency.
#pragma once

#include <cctype>
#include <cstddef>
#include <string>

namespace coop {

inline std::string Trim(const std::string& s)
{
	size_t b = 0, e = s.size();
	while (b < e && std::isspace((unsigned char)s[b]))
		++b;
	while (e > b && std::isspace((unsigned char)s[e - 1]))
		--e;
	return s.substr(b, e - b);
}

// Splits the text into lines without '\r' and without // comments outside quotes.
template <class F>
void ForEachLine(const char* text, size_t len, F f)
{
	size_t i = 0;
	while (i < len) {
		size_t e = i;
		while (e < len && text[e] != '\n')
			++e;
		std::string line(text + i, e - i);
		bool quoted = false;
		for (size_t k = 0; k < line.size(); ++k) {
			if (line[k] == '"')
				quoted = !quoted;
			else if (!quoted && line[k] == '/' && k + 1 < line.size() && line[k + 1] == '/') {
				line.resize(k);
				break;
			}
		}
		f(Trim(line));
		i = e + 1;
	}
}

// "[name]" -> "name"; empty when the line is not a block header.
inline std::string BlockName(const std::string& line)
{
	if (line.empty() || line.front() != '[')
		return std::string();
	const size_t close = line.find(']');
	return Trim(line.substr(1, close == std::string::npos ? std::string::npos : close - 1));
}

// "<type> key = value" -> key and value (quotes removed). False without '='.
inline bool KeyValue(const std::string& line, std::string& key, std::string& value)
{
	const size_t eq = line.find('=');
	if (eq == std::string::npos)
		return false;
	const std::string left = Trim(line.substr(0, eq));
	const size_t sp = left.find_last_of(" \t");
	key = sp == std::string::npos ? left : left.substr(sp + 1);
	value = Trim(line.substr(eq + 1));
	if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
		value = value.substr(1, value.size() - 2);
	return true;
}

} // namespace coop
