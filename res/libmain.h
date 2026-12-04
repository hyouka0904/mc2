#ifndef LIBMAIN_H
#define LIBMAIN_H

#ifdef PLATFORM_WINDOWS
#define DLL_EXPORT __declspec(dllexport)
#define CDECL __cdecl
#else
#define DLL_EXPORT
#define CDECL
#endif

#ifdef __cplusplus
extern "C" {
#endif

DLL_EXPORT const char* CDECL getStringById(unsigned int id);
// the original English text, also when a translation is active
DLL_EXPORT const char* CDECL getEnglishStringById(unsigned int id);
DLL_EXPORT void CDECL initStringResources();
DLL_EXPORT void CDECL initStringResourcesForLanguage(const char* language);
DLL_EXPORT void CDECL freeStringResources();
// Mods (F7): the number of an IDS_ name (1 = found), and text that replaces
// a string in the current language (layer 0) or, when the language has no
// text of its own, the English one (layer 1, a mod's English text).
#define MC2RES_LAYER_LANGUAGE 0
#define MC2RES_LAYER_FALLBACK 1
DLL_EXPORT int CDECL getStringIdByName(const char* name, unsigned int* id);
DLL_EXPORT void CDECL setStringOverride(unsigned int id, const char* text, int layer);

#ifdef __cplusplus
}
#endif

const char* getStringById__(unsigned int id);
const char* getEnglishStringById__(unsigned int id);
void initStringResources__(const char* language);
void freeStringResources__();
int getStringIdByName__(const char* name, unsigned int* id);
void setStringOverride__(unsigned int id, const char* text, int layer);

#endif // LIBMAIN_H
