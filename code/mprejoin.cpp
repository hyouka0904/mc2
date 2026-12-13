// SPDX-License-Identifier: GPL-3.0-only
// F14: the rejoin ticket (see mprejoin.h).
#include "mprejoin.h"

#include "gameos.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

namespace mprejoin {

namespace {

Ticket g_ticket;
bool g_loaded = false;

std::string FilePath()
{
	char dir[1024] = {0};
	if (!gos_GetUserDataDirectory(dir, sizeof(dir)))
		return std::string();
	std::string path = dir;
	if (!path.empty() && path.back() != '/' && path.back() != '\\')
		path += '/';
	return path + "rejoin.cfg";
}

void CopyField(char* dest, size_t size, const char* value)
{
	strncpy(dest, value, size - 1);
	dest[size - 1] = 0;
	size_t n = strlen(dest);
	while (n && (dest[n - 1] == '\n' || dest[n - 1] == '\r'))
		dest[--n] = 0;
}

void ReadFile()
{
	g_loaded = true;
	g_ticket = Ticket();
	const std::string path = FilePath();
	FILE* f = path.empty() ? nullptr : fopen(path.c_str(), "r");
	if (!f)
		return;
	char line[256];
	Ticket t;
	while (fgets(line, sizeof(line), f)) {
		char* eq = strchr(line, '=');
		if (!eq)
			continue;
		*eq = 0;
		const char* value = eq + 1;
		if (!strcmp(line, "token"))
			t.token = (unsigned int)strtoul(value, nullptr, 10);
		else if (!strcmp(line, "commander"))
			t.commanderID = atoi(value);
		else if (!strcmp(line, "address"))
			CopyField(t.address, sizeof(t.address), value);
		else if (!strcmp(line, "session"))
			CopyField(t.sessionName, sizeof(t.sessionName), value);
		else if (!strcmp(line, "saved"))
			t.savedAt = strtoll(value, nullptr, 10);
	}
	fclose(f);
	g_ticket = t;
}

} // namespace

bool Load(Ticket* out)
{
	if (!g_loaded)
		ReadFile();
	const long long now = (long long)time(nullptr);
	if (!g_ticket.token || g_ticket.commanderID < 0 || g_ticket.commanderID >= 8 || !g_ticket.address[0]
		|| now - g_ticket.savedAt > kMaxAgeSeconds || g_ticket.savedAt - now > 60)
		return false;
	if (out)
		*out = g_ticket;
	return true;
}

void Save(const Ticket& ticket)
{
	g_loaded = true;
	g_ticket = ticket;
	g_ticket.savedAt = (long long)time(nullptr);
	const std::string path = FilePath();
	FILE* f = path.empty() ? nullptr : fopen(path.c_str(), "w");
	if (!f)
		return;
	fprintf(f, "token=%u\ncommander=%d\naddress=%s\nsession=%s\nsaved=%lld\n", g_ticket.token,
			g_ticket.commanderID, g_ticket.address, g_ticket.sessionName, g_ticket.savedAt);
	fclose(f);
}

void Forget()
{
	g_loaded = true;
	g_ticket = Ticket();
	const std::string path = FilePath();
	if (!path.empty())
		remove(path.c_str());
}

} // namespace mprejoin
