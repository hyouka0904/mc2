// SPDX-License-Identifier: GPL-3.0-only
// mc2.exe carries a manifest that makes its code page UTF-8
// (packaging/windows/mc2.manifest); without it fopen cannot open a save
// whose name has Chinese characters.

#include "mc2test.h"

#include <windows.h>

#include <string>

TEST(mc2_exe_manifest_sets_utf8_code_page)
{
    HMODULE exe = LoadLibraryExA(MC2_EXE, nullptr, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    CHECK(exe != nullptr);
    if (!exe)
        return;
    HRSRC res = FindResourceA(exe, MAKEINTRESOURCEA(1), MAKEINTRESOURCEA(24)); // RT_MANIFEST
    CHECK(res != nullptr);
    if (res) {
        HGLOBAL data = LoadResource(exe, res);
        const char* text = data ? (const char*)LockResource(data) : nullptr;
        CHECK(text != nullptr);
        if (text) {
            const std::string manifest(text, SizeofResource(exe, res));
            CHECK(manifest.find("activeCodePage") != std::string::npos);
            CHECK(manifest.find(">UTF-8<") != std::string::npos);
        }
    }
    FreeLibrary(exe);
}
