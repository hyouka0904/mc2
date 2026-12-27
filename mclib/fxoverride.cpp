// SPDX-License-Identifier: GPL-3.0-only
#ifndef MCLIB_H
#include"mclib.h"
#endif

#include"fxoverride.h"
#include"mods/gos_mods.h"
#include<mlr/mlr.hpp>
#include<gosfx/gosfxheaders.hpp>

#include<cstdio>
#include<filesystem>
#include<fstream>
#include<iterator>
#include<set>

extern Stuff::MemoryStream *effectStream;

static bool readModFile (const std::string& path, std::string* out)
{
	std::ifstream f(std::filesystem::u8path(path), std::ios::binary);
	out->assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
	return !f.bad() && !out->empty();
}

// Mods' effect files in the order of their names, with every mod's version
static void addModEffects (gosFX::EffectLibrary* library)
{
	// said once: the library is loaded again after every mission
	static std::set<std::string> reported;
	for (const std::string& path : gos_ModPathsUnder("data/effects/"))
	{
		if (path.size() < 4 || path.compare(path.size() - 3, 3, ".fx") != 0 || path == "data/effects/mc2.fx" ||
			path.find('/', sizeof("data/effects/") - 1) != std::string::npos)
			continue;
		const char* file = gos_ModResolvePath(path.c_str());
		std::string data, why = "cannot be read";
		if (!file || !readModFile(file, &data) || !fxLibraryOk((const uint8_t*)data.data(), data.size(), &why))
		{
			if (reported.insert(path).second)
				fprintf(stderr, "[mods] effect file skipped: %s: %s\n", path.c_str(), why.c_str());
			continue;
		}
		Stuff::MemoryStream stream(&data[0], data.size());
		const bool replaced = library->LoadOverride(&stream);
		if (reported.insert(path).second)
			fprintf(stderr, "[mods] effect %s: %s\n", replaced ? "replaced" : "added", path.c_str());
	}
}

void loadEffectLibrary (void)
{
	gosFX::EffectLibrary::Instance = new gosFX::EffectLibrary();
	Check_Object(gosFX::EffectLibrary::Instance);

	FullPathFileName effectsName;
	effectsName.init(effectsPath,"mc2.fx","");

	File effectFile;
	long result = effectFile.open(effectsName);
	if (result != NO_ERR)
		STOP(("Could not find MC2.fx"));

	long effectsSize = effectFile.fileSize();
	MemoryPtr effectsData = (MemoryPtr)systemHeap->Malloc(effectsSize);
	effectFile.read(effectsData,effectsSize);
	effectFile.close();

	effectStream = new Stuff::MemoryStream(effectsData,effectsSize);
	gosFX::EffectLibrary::Instance->Load(effectStream);
	if (gos_ModsActive())
		addModEffects(gosFX::EffectLibrary::Instance);

	systemHeap->Free(effectsData);
}

const FxWeaponSettings* fxWeaponSettings (long row)
{
	// the mods stay the same as long as the game runs
	static std::map<int, FxWeaponSettings> settings;
	static bool loaded = false;
	if (!loaded)
	{
		loaded = true;
		for (const std::string& path : gos_ModPathsUnder("data/effects/"))
		{
			const int n = fxWeaponRow(path);
			if (n < 0)
				continue;
			// every mod's file in load order: their settings add up
			for (const std::string& file : gos_ModFilesFor(path.c_str()))
			{
				std::string text, why = "cannot be read";
				if (!readModFile(file, &text) || !fxReadWeaponSettings(text, &settings[n], &why))
					fprintf(stderr, "[mods] weapon look skipped: %s: %s\n", path.c_str(), why.c_str());
			}
		}
	}
	const std::map<int, FxWeaponSettings>::const_iterator i = settings.find(int(row));
	return i == settings.end() || i->second.empty() ? NULL : &i->second;
}
