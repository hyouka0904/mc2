# SPDX-License-Identifier: GPL-3.0-only
# Dependencies of the mod studio (tools/mc2modstudio), downloaded at pinned
# releases and built as static libraries:
#
#   Dear ImGui     the studio's interface (SDL3 + SDL_Renderer backends)
#   glslang        GLSL -> SPIR-V, to compile shader mods without Python
#   SPIRV-Cross    SPIR-V -> Metal and shader reflection
#
#   -DMC2_BUILD_MODSTUDIO=OFF      skip the studio
#   -DMC2_MODSTUDIO_SHADERS=OFF    studio without the shader compiler

include(FetchContent)

set(MC2_IMGUI_TAG "v1.92.5")
set(MC2_GLSLANG_TAG "vulkan-sdk-1.4.321.0")
set(MC2_SPIRV_CROSS_TAG "vulkan-sdk-1.4.321.0")

FetchContent_Declare(imgui GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG ${MC2_IMGUI_TAG} GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(imgui)
add_library(mc2_imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/imgui_demo.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdlrenderer3.cpp
    ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp)
target_include_directories(mc2_imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends
    ${imgui_SOURCE_DIR}/misc/cpp)
target_link_libraries(mc2_imgui PUBLIC MC2::SDL)

if(MC2_MODSTUDIO_SHADERS)
    set(ENABLE_OPT OFF CACHE BOOL "" FORCE)
    set(ENABLE_HLSL OFF CACHE BOOL "" FORCE)
    set(ENABLE_GLSLANG_BINARIES OFF CACHE BOOL "" FORCE)
    set(ENABLE_SPVREMAPPER OFF CACHE BOOL "" FORCE)
    set(ENABLE_CTEST OFF CACHE BOOL "" FORCE)
    set(GLSLANG_TESTS OFF CACHE BOOL "" FORCE)
    set(GLSLANG_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
    set(SPIRV_CROSS_CLI OFF CACHE BOOL "" FORCE)
    set(SPIRV_CROSS_ENABLE_TESTS OFF CACHE BOOL "" FORCE)
    set(SPIRV_CROSS_SHARED OFF CACHE BOOL "" FORCE)
    set(SPIRV_CROSS_STATIC ON CACHE BOOL "" FORCE)
    set(SPIRV_CROSS_ENABLE_C_API ON CACHE BOOL "" FORCE)
    set(SPIRV_CROSS_ENABLE_GLSL ON CACHE BOOL "" FORCE)
    set(SPIRV_CROSS_ENABLE_MSL ON CACHE BOOL "" FORCE)
    set(SPIRV_CROSS_ENABLE_HLSL OFF CACHE BOOL "" FORCE)
    set(SPIRV_CROSS_ENABLE_CPP OFF CACHE BOOL "" FORCE)
    set(SPIRV_CROSS_ENABLE_REFLECT OFF CACHE BOOL "" FORCE)
    set(SPIRV_CROSS_ENABLE_UTIL OFF CACHE BOOL "" FORCE)
    set(SPIRV_CROSS_SKIP_INSTALL ON CACHE BOOL "" FORCE)
    FetchContent_Declare(glslang GIT_REPOSITORY https://github.com/KhronosGroup/glslang.git
        GIT_TAG ${MC2_GLSLANG_TAG} GIT_SHALLOW TRUE)
    FetchContent_Declare(spirv_cross GIT_REPOSITORY https://github.com/KhronosGroup/SPIRV-Cross.git
        GIT_TAG ${MC2_SPIRV_CROSS_TAG} GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(glslang spirv_cross)
endif()
