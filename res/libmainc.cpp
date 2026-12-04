#include "libmain.h"
#include <cstdlib>

DLL_EXPORT void CDECL initStringResources()
{
    initStringResources__(std::getenv("MC2_LANGUAGE"));
}

DLL_EXPORT void CDECL initStringResourcesForLanguage(const char* language)
{
    initStringResources__(language);
}

DLL_EXPORT void CDECL freeStringResources()
{
    freeStringResources__();
}

DLL_EXPORT const char* CDECL getStringById(unsigned int id)
{
    return getStringById__(id);
}

DLL_EXPORT const char* CDECL getEnglishStringById(unsigned int id)
{
    return getEnglishStringById__(id);
}


DLL_EXPORT int CDECL getStringIdByName(const char* name, unsigned int* id)
{
    return getStringIdByName__(name, id);
}

DLL_EXPORT void CDECL setStringOverride(unsigned int id, const char* text, int layer)
{
    setStringOverride__(id, text, layer);
}
