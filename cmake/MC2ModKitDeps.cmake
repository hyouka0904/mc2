# SPDX-License-Identifier: GPL-3.0-only
# Format libraries of the mod kit (tools/modkit, used by mc2mod and the mod
# studio), downloaded at pinned releases and built as static libraries:
#
#   stb_image   JPEG, PSD (flattened), GIF and more texture imports
#   libwebp     WebP texture imports
#   Assimp      FBX, OBJ, Collada and other model formats (F16)
#
#   -DMC2_MODKIT_ASSIMP=OFF   model conversion through glTF only
#   -DMC2_MODKIT_WEBP=OFF     no WebP import

include(FetchContent)

set(MC2_STB_COMMIT "21866938dc8288aec83f31bb02e655a0d3847cd7")
set(MC2_LIBWEBP_TAG "v1.6.0")
set(MC2_ASSIMP_TAG "v6.0.2")

FetchContent_Declare(mc2_stb URL https://github.com/nothings/stb/archive/${MC2_STB_COMMIT}.tar.gz)
FetchContent_MakeAvailable(mc2_stb)
add_library(mc2_stb INTERFACE)
target_include_directories(mc2_stb SYSTEM INTERFACE ${mc2_stb_SOURCE_DIR})

if(MC2_MODKIT_WEBP)
    set(WEBP_BUILD_ANIM_UTILS OFF CACHE BOOL "" FORCE)
    set(WEBP_BUILD_CWEBP OFF CACHE BOOL "" FORCE)
    set(WEBP_BUILD_DWEBP OFF CACHE BOOL "" FORCE)
    set(WEBP_BUILD_GIF2WEBP OFF CACHE BOOL "" FORCE)
    set(WEBP_BUILD_IMG2WEBP OFF CACHE BOOL "" FORCE)
    set(WEBP_BUILD_VWEBP OFF CACHE BOOL "" FORCE)
    set(WEBP_BUILD_WEBPINFO OFF CACHE BOOL "" FORCE)
    set(WEBP_BUILD_WEBPMUX OFF CACHE BOOL "" FORCE)
    set(WEBP_BUILD_EXTRAS OFF CACHE BOOL "" FORCE)
    set(WEBP_BUILD_LIBWEBPMUX OFF CACHE BOOL "" FORCE)
    set(WEBP_BUILD_FUZZTEST OFF CACHE BOOL "" FORCE)
    set(WEBP_LINK_STATIC ON CACHE BOOL "" FORCE)
    FetchContent_Declare(mc2_libwebp GIT_REPOSITORY https://github.com/webmproject/libwebp.git
        GIT_TAG ${MC2_LIBWEBP_TAG} GIT_SHALLOW TRUE EXCLUDE_FROM_ALL)
    set(_mc2_shared ${BUILD_SHARED_LIBS})
    set(BUILD_SHARED_LIBS OFF)
    FetchContent_MakeAvailable(mc2_libwebp)
    set(BUILD_SHARED_LIBS ${_mc2_shared})
endif()

if(MC2_MODKIT_ASSIMP)
    set(ASSIMP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(ASSIMP_BUILD_ASSIMP_TOOLS OFF CACHE BOOL "" FORCE)
    set(ASSIMP_BUILD_SAMPLES OFF CACHE BOOL "" FORCE)
    set(ASSIMP_INSTALL OFF CACHE BOOL "" FORCE)
    set(ASSIMP_INSTALL_PDB OFF CACHE BOOL "" FORCE)
    set(ASSIMP_WARNINGS_AS_ERRORS OFF CACHE BOOL "" FORCE)
    set(ASSIMP_NO_EXPORT OFF CACHE BOOL "" FORCE)
    set(ASSIMP_BUILD_ZLIB ON CACHE BOOL "" FORCE)
    set(ASSIMP_BUILD_DRACO OFF CACHE BOOL "" FORCE)
    set(ASSIMP_BUILD_USD_IMPORTER OFF CACHE BOOL "" FORCE)
    set(ASSIMP_DOUBLE_PRECISION OFF CACHE BOOL "" FORCE)
    set(ASSIMP_INJECT_DEBUG_POSTFIX OFF CACHE BOOL "" FORCE)
    set(ASSIMP_BUILD_ALL_IMPORTERS_BY_DEFAULT OFF CACHE BOOL "" FORCE)
    set(ASSIMP_BUILD_ALL_EXPORTERS_BY_DEFAULT OFF CACHE BOOL "" FORCE)
    foreach(fmt FBX OBJ COLLADA 3DS PLY STL X GLTF)
        set(ASSIMP_BUILD_${fmt}_IMPORTER ON CACHE BOOL "" FORCE)
        set(ASSIMP_BUILD_${fmt}_EXPORTER ON CACHE BOOL "" FORCE)
    endforeach()
    FetchContent_Declare(mc2_assimp GIT_REPOSITORY https://github.com/assimp/assimp.git
        GIT_TAG ${MC2_ASSIMP_TAG} GIT_SHALLOW TRUE EXCLUDE_FROM_ALL
        PATCH_COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_LIST_DIR}/MC2PatchAssimp.cmake)
    set(_mc2_shared ${BUILD_SHARED_LIBS})
    set(BUILD_SHARED_LIBS OFF)
    FetchContent_MakeAvailable(mc2_assimp)
    set(BUILD_SHARED_LIBS ${_mc2_shared})
endif()
