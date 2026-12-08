#include "gameos.hpp"
#include "gos_env.h"
#include "strres.h"
#include "gos_language.h"
#include "mods/gos_mods.h"
#include "mods/mod_strings.h"

#include <ctype.h>
#include <mutex>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <unordered_map>
#include <SDL3/SDL_loadso.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>

// SDL's loader wraps dlopen / LoadLibrary, so one code path serves every
// platform.
static void* DL_Open(const char* name) {
	return SDL_LoadObject(name);
}
static void DL_Close(void* handle) {
	SDL_UnloadObject((SDL_SharedObject*)handle);
}
static void* DL_LoadFunction(void* handle, const char* name) {
	return (void*)SDL_LoadFunction((SDL_SharedObject*)handle, name);
}
// mimics dlerror(): returns and clears the last error, NULL if none
static const char* DL_GetError() {
	static char last[512];
	const char* err = SDL_GetError();
	if (!err || !*err)
		return NULL;
	strncpy(last, err, sizeof(last) - 1);
	last[sizeof(last) - 1] = 0;
	SDL_ClearError();
	return last;
}

static std::string readWholeFile(const std::string& path)
{
    std::string out;
    if (FILE* f = fopen(path.c_str(), "rb")) {
        char buf[16384];
        for (size_t n; (n = fread(buf, 1, sizeof(buf), f)) > 0; )
            out.append(buf, n);
        fclose(f);
    }
    return out;
}

// Mods' localization/<code>/strings.txt (F7, mods/mod_strings.h): the
// current language's entries replace its texts, the mods' English entries
// stand in where the language has no text of its own. Bad entries are
// reported and skipped.
static void applyModStrings(void* module)
{
    auto idByName = reinterpret_cast<int (*)(const char*, unsigned int*)>(
        DL_LoadFunction(module, "getStringIdByName"));
    auto setOverride = reinterpret_cast<void (*)(unsigned int, const char*, int)>(
        DL_LoadFunction(module, "setStringOverride"));
    auto english = reinterpret_cast<get_string_by_id_fptr>(DL_LoadFunction(module, "getEnglishStringById"));
    DL_GetError();
    if (!gos_ModsActive() || !idByName || !setOverride || !english)
        return;

    mc2mod::StringLookup lookup;
    lookup.id = [&](const std::string& name, unsigned* id) { return idByName(name.c_str(), id) != 0; };
    lookup.english = [&](unsigned id) { return english(id); };

    const std::string language = gos_LanguageCode();
    struct Layer { std::string code; int layer; };
    std::vector<Layer> layers{{language, 0}};
    if (language != GOS_DEFAULT_LANGUAGE)
        layers.push_back({GOS_DEFAULT_LANGUAGE, 1});
    for (const Layer& l : layers) {
        const std::string game_path = "localization/" + l.code + "/strings.txt";
        for (const std::string& file : gos_ModFilesFor(game_path.c_str())) {
            std::vector<std::string> problems;
            const auto entries = mc2mod::parseStrings(readWholeFile(file), lookup, file, &problems);
            for (const mc2mod::StringEntry& e : entries)
                setOverride(e.id, e.text.c_str(), l.layer);
            for (const std::string& p : problems)
                fprintf(stderr, "[mods] text skipped: %s\n", p.c_str());
            fprintf(stderr, "[mods] text: %zu entries from %s\n", entries.size(), file.c_str());
        }
    }
}

HSTRRES __stdcall gos_OpenResourceDLL(char const* FileName, const char** strings, int num, const char* language)
{
    const char *error;
    void *module;
    get_string_by_id_fptr fptr;

	DL_GetError();

    /* A bare file name is looked up next to the executable (or in the .app
       bundle's resources), then in the current (game) directory. */
    module = NULL;
    if (!strchr(FileName, '/') && !strchr(FileName, '\\')) {
        if (const char* base = SDL_GetBasePath()) {
            char path[1024];
            snprintf(path, sizeof(path), "%s%s", base, FileName);
            module = DL_Open(path);
        }
        if (!module) {
            char path[1024];
            snprintf(path, sizeof(path), "./%s", FileName);
            module = DL_Open(path);
        }
    } else {
        module = DL_Open(FileName);
    }
    gosASSERT(module);
    if (!module) {
        fprintf(stderr, "Couldn't open resourse dll: %s\n", DL_GetError());
        return NULL;
    }

	DL_GetError();    /* Clear any existing error */

    /* Get symbol */
    fptr = (get_string_by_id_fptr)DL_LoadFunction(module, "getStringById");
    if ((error = DL_GetError())) {
        fprintf(stderr, "Couldn't find hello: %s\n", error);
        return NULL;
    }

    init_string_resources_fptr init_fptr;
    init_fptr = (init_string_resources_fptr)DL_LoadFunction(module, "initStringResources");
    if ((error = DL_GetError())) {
        fprintf(stderr, "Couldn't find hello: %s\n", error);
        return NULL;
    }
    if (!language)
        language = gos_Env(GosEnv::LANGUAGE);
    auto initLocalized = reinterpret_cast<void (*)(const char*)>(
        DL_LoadFunction(module, "initStringResourcesForLanguage"));
    // an installed language pack, or English (gos_language.h)
    gos_SetLanguage(language && gos_LanguageInstalled(language) ? language : GOS_DEFAULT_LANGUAGE);

    if (initLocalized)
        initLocalized(gos_LanguageCode());
    else {
        // An older resource library still supports its original initializer.
        DL_GetError();
        init_fptr();
    }
    applyModStrings(module);

    gos_StringRes* pstrres = new gos_StringRes();
    pstrres->getStringByIdFptr = fptr;
    DL_GetError();
    pstrres->getEnglishStringByIdFptr =
        (get_string_by_id_fptr)DL_LoadFunction(module, "getEnglishStringById");
    DL_GetError();
    pstrres->module = module;

    /* deprecated */
    pstrres->strings = NULL;
    pstrres->num_strings = 0;

    return pstrres;
}
void __stdcall gos_CloseResourceDLL(HSTRRES handle)
{
    gos_StringRes* pstrres = (gos_StringRes*)handle;
    gosASSERT(pstrres && pstrres->module);

    free_string_resources_fptr free_fptr;
    DL_GetError();

    const char *error;
    free_fptr = (free_string_resources_fptr)DL_LoadFunction(pstrres->module, "freeStringResources");
    if ((error = DL_GetError())) {
        fprintf(stderr, "Couldn't find hello: %s\n", error);
    } else {
        free_fptr();
    }

    DL_Close(pstrres->module);
    delete pstrres;
}

const char* __stdcall gos_GetEnglishResourceString(HSTRRES handle, DWORD id)
{
    gos_StringRes* pstrres = (gos_StringRes*)(handle);
    if (pstrres && pstrres->getEnglishStringByIdFptr)
        if (const char* str = pstrres->getEnglishStringByIdFptr(id))
            return str;
    return gos_GetResourceString(handle, id);
}

// MC2_L10N_MARK=1 (tests): text that is still English comes back as
// \u300c...\u300d, so it is not ASCII either. A shown text that the code
// uses as a file name then fails the test (gos_CheckGamePath) before
// anyone translates it. Left alone: text that is already translated, has
// no letters outside printf conversions (numbers, "%d / %d") or names a
// file (font names, "x.d3f").
static bool markUntranslated()
{
    static const bool on = [] {
        const char* v = gos_Env(GosEnv::L10N_MARK);
        return v && *v && strcmp(v, "0") != 0;
    }();
    return on;
}

bool gos_ShouldMarkString(const char* str)
{
    bool letters = false, space = false;
    for (const unsigned char* c = (const unsigned char*)str; *c; ++c) {
        if (*c >= 0x80)
            return false; // translated
        if (*c == '%') { // a printf conversion is not a word: "%d / %d"
            while (c[1] && strchr("0123456789.-+ #*lhzjtL", c[1]))
                ++c;
            if (c[1])
                ++c;
            continue;
        }
        letters |= isalpha(*c) != 0;
        space |= *c == ' ';
    }
    if (!letters)
        return false;
    const char* dot = strrchr(str, '.');
    const size_t ext = dot ? strlen(dot + 1) : 0;
    if (!space && dot && ext >= 2 && ext <= 4)
        return false; // a file name
    return true;
}

static const char* markedString(DWORD id, const char* str)
{
    static std::mutex lock;
    // the texts stay for the whole run (a language change restarts the game)
    static std::unordered_map<DWORD, std::string> marked;
    std::lock_guard<std::mutex> guard(lock);
    auto it = marked.find(id);
    if (it == marked.end())
        it = marked.emplace(id, std::string("\xe3\x80\x8c") + str + "\xe3\x80\x8d").first;
    return it->second.c_str();
}

const char* __stdcall gos_GetResourceString(HSTRRES handle, DWORD id)
{
    static const char* dummy_string_res = "missing string res";
    gosASSERT(handle);
    gos_StringRes* pstrres = (gos_StringRes*)(handle);
    const char* str = pstrres->getStringByIdFptr(id);

    if(NULL == str) {
        fprintf(stderr, "Requested string id: %d not found, return dummy string\n", id);
        return dummy_string_res;
    }
    if (markUntranslated() && gos_ShouldMarkString(str))
        return markedString(id, str);
    return str;
}
