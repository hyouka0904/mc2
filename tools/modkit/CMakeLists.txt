# SPDX-License-Identifier: GPL-3.0-only
# Mod kit: file format conversion shared by the mc2mod command line tool and
# the mc2modstudio desktop tool (F1-F4).

set(MC2_MODKIT_SOURCES
    mk_util.cpp mk_fst.cpp mk_image.cpp mk_pak.cpp mk_audio.cpp mk_font.cpp mk_json.cpp
    mk_links.cpp mk_model.cpp mk_parts.cpp mk_anim.cpp mk_fx.cpp mk_fxdir.cpp mk_fxweapon.cpp mk_fxsim.cpp ${CMAKE_SOURCE_DIR}/mclib/fxcheck.cpp mk_project.cpp mk_text.cpp)

add_library(mc2modkit STATIC ${MC2_MODKIT_SOURCES})
set_target_properties(mc2modkit PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_include_directories(mc2modkit PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(mc2modkit PUBLIC mc2mods mc2strings MC2::SDL MC2::Mixer MC2::TTF ZLIB::ZLIB)
target_link_libraries(mc2modkit PRIVATE mc2_stb)
if(MC2_MODKIT_WEBP)
    target_compile_definitions(mc2modkit PRIVATE MC2_MODKIT_WEBP=1)
    target_link_libraries(mc2modkit PRIVATE webpdecoder)
endif()
if(MC2_MODKIT_ASSIMP)
    target_sources(mc2modkit PRIVATE mk_assimp.cpp)
    target_compile_definitions(mc2modkit PUBLIC MC2_MODKIT_ASSIMP=1)
    target_link_libraries(mc2modkit PRIVATE assimp::assimp)
else()
    target_sources(mc2modkit PRIVATE mk_assimp.cpp)
endif()

if(MC2_MODSTUDIO_SHADERS)
    target_sources(mc2modkit PRIVATE mk_shader.cpp)
    target_compile_definitions(mc2modkit PRIVATE MC2_MODKIT_SHADERS=1)
    target_link_libraries(mc2modkit PRIVATE glslang glslang-default-resource-limits spirv-cross-c
        spirv-cross-msl spirv-cross-glsl spirv-cross-core)
else()
    target_sources(mc2modkit PRIVATE mk_shader.cpp)
endif()
