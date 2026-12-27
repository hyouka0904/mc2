# SPDX-License-Identifier: GPL-3.0-only
# mc2modstudio: the visual mod tool (F1). Shipped next to the game.

set(MC2_UPDATE_DIR ${CMAKE_SOURCE_DIR}/GameOS/gameos)
add_executable(mc2modstudio WIN32 MACOSX_BUNDLE
    main.cpp studio.cpp preview3d.cpp fxpanel.cpp
    ${MC2_UPDATE_DIR}/update/gos_update.cpp
    ${MC2_UPDATE_DIR}/update/gos_update_install.cpp
    ${MC2_UPDATE_DIR}/update/gos_update_delta.cpp
    ${MC2_UPDATE_DIR}/utils/log_file.cpp)
set_target_properties(mc2modstudio PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON
    MACOSX_BUNDLE OFF)
target_include_directories(mc2modstudio PRIVATE ${MC2_UPDATE_DIR} ${CMAKE_BINARY_DIR}/generated)
find_package(Threads REQUIRED)
target_link_libraries(mc2modstudio mc2modkit mc2_imgui MC2::SDL Threads::Threads ZLIB::ZLIB ${CMAKE_DL_LIBS})
if(WIN32)
    target_link_libraries(mc2modstudio winhttp)
    # SDL provides WinMain through SDL_main
endif()
