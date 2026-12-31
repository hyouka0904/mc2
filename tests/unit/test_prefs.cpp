// SPDX-License-Identifier: GPL-3.0-only
// options.cfg: what the player set comes back, and what a file lacks or has
// out of range gets its default.
#include "mc2test.h"
#include "prefs.h"
#include "prefsfile.h"
#include "inifile.h"
#include "heap.h"
#include "fastfile.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>

// The game's own globals that mclib's files need
UserHeapPtr systemHeap = NULL;
FastFile** fastFiles = NULL;
long maxFastFiles = 0;
long numFastFiles = 0;

static const bool heapStarted = []() {
	globalHeapList = new HeapList;
	globalHeapList->init();
	systemHeap = new UserHeap;
	systemHeap->init(1024 * 1024, "SYSTEM");
	return true;
}();

// The game's CPrefs starts at the defaults too (code/prefs.cpp)
CPrefs::CPrefs() { prefsfile::SetDefaults(*this); }

static const char* const kFile = "unit_prefs.cfg";

static CPrefs ReadText(const std::string& text)
{
	std::ofstream(kFile, std::ios::binary) << "FITini\r\n" << text << "FITend\r\n";
	CPrefs p;
	FitIniFile file;
	CHECK_EQ(file.open(kFile), 0);
	prefsfile::Read(p, file);
	file.close();
	remove(kFile);
	return p;
}

static CPrefs WriteAndRead(const CPrefs& p)
{
	FitIniFile out;
	CHECK_EQ(out.create(kFile), 0);
	prefsfile::Write(p, out);
	out.close();
	CPrefs back;
	FitIniFile in;
	CHECK_EQ(in.open(kFile), 0);
	prefsfile::Read(back, in);
	in.close();
	remove(kFile);
	return back;
}

TEST(what_was_set_comes_back)
{
	CPrefs p;
	p.MusicVolume = 7;
	p.useShadows = false;
	p.useNonWeaponEffects = true;
	p.GameDifficulty = 3;
	p.resolutionX = 1920;
	p.bitDepth = 16;
	p.baseColor = 0x00fae525;
	p.fogPos = 0;
	p.modeTutorialsOff = 5;
	p.gamepadCursorSpeed = 250;
	strcpy(p.insigniaFile, "wolf");

	const CPrefs back = WriteAndRead(p);
	CHECK_EQ(prefsfile::LogChanges(p, back), 0);
	CHECK_EQ(back.MusicVolume, 7);
	CHECK(!back.useShadows);
	CHECK_EQ(back.baseColor, 0x00fae525);
	CHECK(strcmp(back.insigniaFile, "wolf") == 0);
}

TEST(recent_names_come_back_in_order)
{
	CPrefs p;
	const std::string longAddress(250, 'a');
	for (int i = 0; i < 10; i++) {
		snprintf(p.playerName[i], 256, "player %d", i);
		snprintf(p.unitName[i], 256, "unit %d", i);
		snprintf(p.ipAddresses[i], 256, "10.0.0.%d", i);
	}
	strcpy(p.ipAddresses[9], longAddress.c_str());

	const CPrefs back = WriteAndRead(p);
	for (int i = 0; i < 10; i++) {
		CHECK(strcmp(back.playerName[i], p.playerName[i]) == 0);
		CHECK(strcmp(back.unitName[i], p.unitName[i]) == 0);
		CHECK(strcmp(back.ipAddresses[i], p.ipAddresses[i]) == 0);
	}
}

TEST(a_missing_key_gets_its_default)
{
	const CPrefs p = ReadText("[MechCommander2]\r\nl MusicVolume = 9\r\n");
	CHECK_EQ(p.MusicVolume, 9);
	CHECK_EQ(p.DigitalMasterVolume, 255);
	CHECK_EQ(p.GameDifficulty, 1);
	CHECK(p.pilotVideos);
	CHECK(!p.asyncMouse);
	CHECK_EQ(p.fogPos, 50);
	CHECK_EQ(p.faction, 0);
	CHECK_EQ(p.playerName[0][0], 0);
}

TEST(a_file_without_the_block_gives_the_defaults)
{
	const CPrefs p = ReadText("[Other]\r\nl MusicVolume = 9\r\n");
	CHECK_EQ(prefsfile::LogChanges(CPrefs(), p), 0);
}

TEST(out_of_range_gets_the_default)
{
	const CPrefs p = ReadText("[MechCommander2]\r\nl Rasterizer = 9\r\nl GamepadCursorSpeed = 5\r\n");
	CHECK_EQ(p.renderer, 0);
	CHECK_EQ(p.gamepadCursorSpeed, 100);
}

TEST(the_software_renderer_is_16_bit)
{
	CHECK_EQ((int)ReadText("[MechCommander2]\r\nl Rasterizer = 3\r\n").bitDepth, 16);
}

TEST(the_first_versions_had_one_name)
{
	const CPrefs p = ReadText("[MechCommander2]\r\nst PlayerName = \"Ann\"\r\nst UnitName = \"Lance\"\r\n");
	CHECK(strcmp(p.playerName[0], "Ann") == 0);
	CHECK(strcmp(p.unitName[0], "Lance") == 0);
}

TEST(an_opaque_alpha_byte_is_no_colour_change)
{
	CPrefs a, b;
	a.baseColor = 0x00102030;
	b.baseColor = (long)0xff102030;
	CHECK_EQ(prefsfile::LogChanges(a, b), 0);
	b.baseColor = (long)0xff102031;
	CHECK_EQ(prefsfile::LogChanges(a, b), 1);
}
