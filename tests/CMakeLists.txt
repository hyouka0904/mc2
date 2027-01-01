# Automated tests. Run with:  ctest --output-on-failure
#
#  unit_platform      string helpers and Win32 shims (GameOS/src)
#  unit_user_dir      user data directory and migration from ~/.mechcommander2
#  unit_log_file      per-run log file: copy of stdout/stderr, pruning
#  unit_report_bundle bug report zip: what goes in, zip round trip
#  unit_kv_registry   registry emulation (GameOS/gameos/utils/kv_registry)
#  unit_image_tga     TGA and BMP texture decoding (GameOS/gameos/utils/Image)
#  unit_sound         GameOS sound API on SDL3_mixer (no audio device needed)
#  unit_render_state  pipeline keys / cache derived from GameOS render states
#  render_isolation   OpenGL is only used under GameOS/gameos/render/gl/
#  unit_net           LAN transport: connect, ordered reliable delivery, discovery
#  unit_update        update check: versions, release JSON, update.ini, local HTTP
#  unit_savelayout    in-mission save structures keep their sizes
#  unit_netlayout     LAN wire structures match the protocol stamp
#  env_vars           every MC2_* variable is listed in gos_env.h and read through gos_Env
#  ui_skin_docs       interface elements that take pictures: code and modding pages agree
#  script_functions   functions of mission scripts take and give what they declare
#  unit_nineslice     cutting interface pictures in nine
#  unit_coopconfig    new LAN modes' settings (data/coop)
#  unit_foggrid       fog of war grid: marking, rows for clients (M4 G9)
#  unit_mapgen        map generator: 200 seeds pass, determinism, golden
#  unit_modifiers     new LAN modes' stat multipliers and status effects
#  unit_run           roguelike runs: levels, money, curses, run files (M6)
#  unit_synergy       roguelike synergy tags: data/coop/synergy.csv, steps, bonuses (M6 R4)
#  unit_runmods       roguelike mods: data/coop/mods.csv, shop offers, unlock and install fees (M6 R5)
#  unit_versus        two-player versus: capture points, victory bars, data/coop/pvp.fit (M7)
#  unit_resupply      supply crates: pickup, charges, call cooldown and cost, salvage (M2 S3)
#  translations       every language pack: language.ini, names, placeholders, file names
#  unit_l10n_mark     MC2_L10N_MARK: which texts count as untranslated
#  unit_language      languages as data: language.ini, installed packs, settings
#  unit_mods          mod system: versions, manifests, modpacks, load order, overlay
#  unit_modkit        mod studio formats: tga/txm/png, fst, pak, tgl<->glTF, fonts,
#                     sound, shader compiler, mod projects and zip packages
#  tool_mc2mod        modding workflow through the mc2mod command line tool
#  tool_modstudio     the mod studio starts without a display and draws its interface
#  shader_validation  every shader variant compiles and links (glslangValidator)
#  shader_spirv       every variant compiles to valid SPIR-V and converts to
#                     MSL / HLSL (MC2_SHADER_REQUIRE lists required outputs)
#  unit_stuff         original Stuff library self-tests (mclib/stuff)
#  unit_pqueue        A* open list (mclib/pqueue)
#  unit_run_options   deterministic-mode options, PNG capture writer, clock
#  tool_*             round trips through the data-pack tools
#
# The end-to-end game smoke test needs built game data and a display server,
# so it lives in scripts/smoke_test.sh rather than here.

set(MC2_TEST_FRAMEWORK ${CMAKE_CURRENT_SOURCE_DIR}/framework/mc2test_main.cpp)
set(MC2_GAMEOS_DIR ${CMAKE_SOURCE_DIR}/GameOS/gameos)

function(mc2_add_unit_test name)
    cmake_parse_arguments(T "" "" "SOURCES;LIBS;INCLUDES" ${ARGN})
    add_executable(${name} ${T_SOURCES} ${MC2_TEST_FRAMEWORK})
    target_include_directories(${name} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/framework ${T_INCLUDES})
    target_link_libraries(${name} ${T_LIBS})
    add_test(NAME ${name} COMMAND ${name})
endfunction()

# Small, dependency-free modules are compiled straight into their tests so
# the tests need neither OpenGL nor SDL.
mc2_add_unit_test(unit_platform
    SOURCES unit/test_platform.cpp
    INCLUDES ${CMAKE_SOURCE_DIR}/GameOS/include
    LIBS windows)

if(MSVC AND TARGET mc2)
    mc2_add_unit_test(unit_win_manifest SOURCES unit/test_win_manifest.cpp)
    target_compile_definitions(unit_win_manifest PRIVATE MC2_EXE="$<TARGET_FILE:mc2>")
endif()

mc2_add_unit_test(unit_user_dir
    SOURCES unit/test_user_dir.cpp ${MC2_GAMEOS_DIR}/utils/user_dir.cpp
    INCLUDES ${MC2_GAMEOS_DIR} ${CMAKE_SOURCE_DIR}/GameOS/include)

find_package(Threads REQUIRED)
mc2_add_unit_test(unit_log_file
    SOURCES unit/test_log_file.cpp ${MC2_GAMEOS_DIR}/utils/log_file.cpp
    INCLUDES ${MC2_GAMEOS_DIR}
    LIBS Threads::Threads)

mc2_add_unit_test(unit_report_bundle
    SOURCES unit/test_report_bundle.cpp
    INCLUDES ${COMMON_INCLUDE_DIRS} ${MC2_GAMEOS_DIR}
    LIBS gameos windows MC2::SDL MC2::Mixer ZLIB::ZLIB ${ADDITIONAL_LIBS})

mc2_add_unit_test(unit_kv_registry
    SOURCES unit/test_kv_registry.cpp ${MC2_GAMEOS_DIR}/utils/kv_registry.cpp
    INCLUDES ${MC2_GAMEOS_DIR} ${CMAKE_SOURCE_DIR}/GameOS/include)

mc2_add_unit_test(unit_image_tga
    SOURCES unit/test_image_tga.cpp ${MC2_GAMEOS_DIR}/utils/Image.cpp
    INCLUDES ${MC2_GAMEOS_DIR} ${CMAKE_SOURCE_DIR}/GameOS/include
    LIBS windows)

mc2_add_unit_test(unit_run_options
    SOURCES unit/test_run_options.cpp ${MC2_GAMEOS_DIR}/utils/run_options.cpp
            ${MC2_GAMEOS_DIR}/utils/png_writer.cpp ${MC2_GAMEOS_DIR}/utils/input_script.cpp
            ${MC2_GAMEOS_DIR}/utils/gamepad_map.cpp
    INCLUDES ${MC2_GAMEOS_DIR} ${CMAKE_SOURCE_DIR}/GameOS/include
    LIBS windows ZLIB::ZLIB)

mc2_add_unit_test(unit_bot_proto
    SOURCES unit/test_bot_proto.cpp ${MC2_GAMEOS_DIR}/bot/bot_proto.cpp
    INCLUDES ${MC2_GAMEOS_DIR} ${CMAKE_SOURCE_DIR}/GameOS/include)

mc2_add_unit_test(unit_nineslice
    SOURCES unit/test_nineslice.cpp
    INCLUDES ${CMAKE_SOURCE_DIR}/gui)

mc2_add_unit_test(unit_pqueue
    SOURCES unit/test_pqueue.cpp ${CMAKE_SOURCE_DIR}/mclib/pqueue.cpp
    INCLUDES ${CMAKE_SOURCE_DIR}/mclib)

mc2_add_unit_test(unit_stuff
    SOURCES unit/test_stuff_selftests.cpp
    INCLUDES ${COMMON_INCLUDE_DIRS} ${CMAKE_SOURCE_DIR}/mclib
    LIBS stuff gameos windows MC2::SDL MC2::Mixer ZLIB::ZLIB ${ADDITIONAL_LIBS})

# Data tool round trips (shell based, Linux/macOS only).
if(NOT WIN32)
    set(MC2_TOOLS_DIR ${CMAKE_BINARY_DIR}/out/data_tools)
    foreach(tool_case fastfile rsp pak)
        add_test(NAME tool_${tool_case}
            COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tools/test_data_tools.sh ${tool_case} ${MC2_TOOLS_DIR})
    endforeach()
    add_test(NAME tool_text_tool
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tools/test_data_tools.sh text_tool ${CMAKE_BINARY_DIR}/out/text_tool)
    set_tests_properties(tool_text_tool PROPERTIES SKIP_RETURN_CODE 77)
endif()

mc2_add_unit_test(unit_sound
    SOURCES unit/test_sound.cpp
    INCLUDES ${COMMON_INCLUDE_DIRS}
    LIBS gameos windows MC2::SDL MC2::Mixer ZLIB::ZLIB ${ADDITIONAL_LIBS})
set_tests_properties(unit_sound PROPERTIES ENVIRONMENT "SDL_AUDIODRIVER=dummy")

mc2_add_unit_test(unit_heap
    SOURCES unit/test_heap.cpp
    INCLUDES ${COMMON_INCLUDE_DIRS}
    LIBS gameos windows MC2::SDL MC2::Mixer ZLIB::ZLIB ${ADDITIONAL_LIBS})

mc2_add_unit_test(unit_l10n_mark
    SOURCES unit/test_l10n_mark.cpp
    INCLUDES ${COMMON_INCLUDE_DIRS}
    LIBS gameos windows MC2::SDL MC2::Mixer ZLIB::ZLIB ${ADDITIONAL_LIBS})

mc2_add_unit_test(unit_language
    SOURCES unit/test_language.cpp ${MC2_GAMEOS_DIR}/gos_language.cpp
    INCLUDES ${CMAKE_SOURCE_DIR}/GameOS/include
    LIBS mc2mods)
set_target_properties(unit_language PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)

mc2_add_unit_test(unit_dice
    SOURCES unit/test_dice.cpp ${CMAKE_SOURCE_DIR}/mclib/routines.cpp
    INCLUDES ${COMMON_INCLUDE_DIRS}
    LIBS gameos windows MC2::SDL MC2::Mixer ZLIB::ZLIB ${ADDITIONAL_LIBS})

mc2_add_unit_test(unit_lz
    SOURCES unit/test_lz.cpp ${CMAKE_SOURCE_DIR}/mclib/lzdecomp.cpp ${CMAKE_SOURCE_DIR}/mclib/lzcomp.cpp
    INCLUDES ${COMMON_INCLUDE_DIRS} ${CMAKE_SOURCE_DIR}/mclib
    LIBS gameos windows MC2::SDL MC2::Mixer ZLIB::ZLIB ${ADDITIONAL_LIBS})

mc2_add_unit_test(unit_render_state
    SOURCES unit/test_render_state.cpp ${MC2_GAMEOS_DIR}/render/render_state.cpp
    INCLUDES ${COMMON_INCLUDE_DIRS})

if(NOT WIN32)
    add_test(NAME render_isolation
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_render_isolation.sh ${CMAKE_SOURCE_DIR})
endif()

mc2_add_unit_test(unit_net
    SOURCES unit/test_net.cpp ${MC2_GAMEOS_DIR}/net/gos_net.cpp
    INCLUDES ${MC2_GAMEOS_DIR} ${CMAKE_SOURCE_DIR}/GameOS/include
    LIBS MC2::ENet)

find_package(Threads REQUIRED)
if(TARGET mc2modkit)
    mc2_add_unit_test(unit_modkit
        SOURCES unit/test_modkit.cpp
        LIBS mc2modkit)
    set_target_properties(unit_modkit PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
    target_compile_definitions(unit_modkit PRIVATE MC2_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
endif()

mc2_add_unit_test(unit_update
    SOURCES unit/test_update.cpp ${MC2_GAMEOS_DIR}/update/gos_update.cpp ${MC2_GAMEOS_DIR}/update/gos_update_install.cpp ${MC2_GAMEOS_DIR}/update/gos_update_delta.cpp ${MC2_GAMEOS_DIR}/utils/log_file.cpp
    INCLUDES ${MC2_GAMEOS_DIR}
    LIBS Threads::Threads ZLIB::ZLIB ${CMAKE_DL_LIBS})
if(WIN32)
    target_link_libraries(unit_update ws2_32 winhttp)
endif()

# Compiled against the game headers only: sizeof() needs no game code.
mc2_add_unit_test(unit_savelayout
    SOURCES unit/test_savelayout.cpp unit/savelayout_stubs.cpp ${CMAKE_SOURCE_DIR}/code/savelayout.cpp
    INCLUDES ${CMAKE_SOURCE_DIR}/code)

mc2_add_unit_test(unit_netlayout
    SOURCES unit/test_netlayout.cpp unit/savelayout_stubs.cpp ${CMAKE_SOURCE_DIR}/code/netlayout.cpp
    INCLUDES ${CMAKE_SOURCE_DIR}/code)

mc2_add_unit_test(unit_netmessages
    SOURCES unit/test_netmessages.cpp unit/savelayout_stubs.cpp ${CMAKE_SOURCE_DIR}/code/netmessages.cpp
    INCLUDES ${CMAKE_SOURCE_DIR}/code)

mc2_add_unit_test(unit_roomrules
    SOURCES unit/test_roomrules.cpp unit/savelayout_stubs.cpp ${CMAKE_SOURCE_DIR}/code/roomrules.cpp
    INCLUDES ${CMAKE_SOURCE_DIR}/code)

mc2_add_unit_test(unit_prefs
    SOURCES unit/test_prefs.cpp ${CMAKE_SOURCE_DIR}/code/prefsfile.cpp
    INCLUDES ${COMMON_INCLUDE_DIRS} ${CMAKE_SOURCE_DIR}/mclib ${CMAKE_SOURCE_DIR}/code
    LIBS mclib stuff gameos windows MC2::SDL MC2::Mixer ZLIB::ZLIB ${ADDITIONAL_LIBS})

mc2_add_unit_test(unit_supportflight
    SOURCES unit/test_supportflight.cpp
    INCLUDES ${CMAKE_SOURCE_DIR}/code)

mc2_add_unit_test(unit_foggrid
    SOURCES unit/test_foggrid.cpp ${CMAKE_SOURCE_DIR}/code/coop/foggrid.cpp
    INCLUDES ${CMAKE_SOURCE_DIR}/code/coop)

mc2_add_unit_test(unit_coopconfig
    SOURCES unit/test_coopconfig.cpp ${CMAKE_SOURCE_DIR}/code/coop/coopconfig.cpp
    INCLUDES ${CMAKE_SOURCE_DIR}/code/coop)
target_compile_definitions(unit_coopconfig PRIVATE MC2_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

# 700 maps: 103 seconds in a Debug build without this, 13 with it
if(NOT MSVC)
    set_source_files_properties(unit/test_mapgen.cpp ${CMAKE_SOURCE_DIR}/code/gen/mapgen.cpp
        PROPERTIES COMPILE_OPTIONS -O2)
endif()
mc2_add_unit_test(unit_mapgen
    SOURCES unit/test_mapgen.cpp ${CMAKE_SOURCE_DIR}/code/gen/mapgen.cpp
    INCLUDES ${CMAKE_SOURCE_DIR}/code
    LIBS Threads::Threads)

mc2_add_unit_test(unit_tutorial
    SOURCES unit/test_tutorial.cpp ${CMAKE_SOURCE_DIR}/code/coop/tutorial.cpp
    INCLUDES ${CMAKE_SOURCE_DIR}/code/coop)
target_compile_definitions(unit_tutorial PRIVATE MC2_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

mc2_add_unit_test(unit_modifiers
    SOURCES unit/test_modifiers.cpp ${CMAKE_SOURCE_DIR}/code/coop/modifiers.cpp
    INCLUDES ${CMAKE_SOURCE_DIR}/code/coop)

mc2_add_unit_test(unit_run
    SOURCES unit/test_run.cpp ${CMAKE_SOURCE_DIR}/code/coop/run.cpp ${CMAKE_SOURCE_DIR}/code/gen/mapgen.cpp
    INCLUDES ${CMAKE_SOURCE_DIR}/code ${CMAKE_SOURCE_DIR}/code/coop)
target_compile_definitions(unit_run PRIVATE MC2_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

mc2_add_unit_test(unit_synergy
    SOURCES unit/test_synergy.cpp ${CMAKE_SOURCE_DIR}/code/coop/synergy.cpp
    INCLUDES ${CMAKE_SOURCE_DIR}/code/coop)
target_compile_definitions(unit_synergy PRIVATE MC2_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

mc2_add_unit_test(unit_runmods
    SOURCES unit/test_runmods.cpp ${CMAKE_SOURCE_DIR}/code/coop/runmods.cpp ${CMAKE_SOURCE_DIR}/code/coop/modifiers.cpp ${CMAKE_SOURCE_DIR}/code/coop/run.cpp
            ${CMAKE_SOURCE_DIR}/code/gen/mapgen.cpp
    INCLUDES ${CMAKE_SOURCE_DIR}/code ${CMAKE_SOURCE_DIR}/code/coop)
target_compile_definitions(unit_runmods PRIVATE MC2_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

mc2_add_unit_test(unit_versus
    SOURCES unit/test_versus.cpp ${CMAKE_SOURCE_DIR}/code/coop/versus.cpp
    INCLUDES ${CMAKE_SOURCE_DIR}/code/coop)
target_compile_definitions(unit_versus PRIVATE MC2_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

mc2_add_unit_test(unit_resupply
    SOURCES unit/test_resupply.cpp ${CMAKE_SOURCE_DIR}/code/coop/resupply.cpp
    INCLUDES ${CMAKE_SOURCE_DIR}/code/coop)

mc2_add_unit_test(unit_mods
    SOURCES unit/test_mods.cpp
    LIBS mc2mods mc2strings)
set_target_properties(unit_mods PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_compile_definitions(unit_mods PRIVATE MC2_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

if(NOT WIN32)
    add_test(NAME tool_mc2mod
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tools/test_mc2mod.sh $<TARGET_FILE:mc2mod> ${CMAKE_SOURCE_DIR})
    if(TARGET mc2modstudio)
        add_test(NAME tool_modstudio
            COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tools/test_modstudio.sh $<TARGET_FILE:mc2modstudio>
                    $<TARGET_FILE:mc2mod> ${CMAKE_SOURCE_DIR})
    endif()
endif()

find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_FOUND)
    add_test(NAME translations
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/scripts/check_translations.py --self-test)
    add_test(NAME env_vars
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/scripts/check_env_vars.py ${CMAKE_SOURCE_DIR})
    add_test(NAME ui_skin_docs
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/scripts/check_ui_skin.py ${CMAKE_SOURCE_DIR})
    add_test(NAME script_functions
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/scripts/check_script_functions.py ${CMAKE_SOURCE_DIR})
    add_test(NAME shader_validation
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/scripts/validate_shaders.py ${CMAKE_SOURCE_DIR}/shaders)
    set_tests_properties(shader_validation PROPERTIES SKIP_RETURN_CODE 77)
    # SPIR-V for Vulkan (spirv-val), MSL / HLSL conversion, PerDraw layout
    set(MC2_SHADER_REQUIRE "" CACHE STRING "Shader outputs shader_spirv must produce, e.g. msl,hlsl,dxil")
    set(_require_args)
    if(MC2_SHADER_REQUIRE)
        set(_require_args --require ${MC2_SHADER_REQUIRE})
    endif()
    add_test(NAME shader_spirv
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/scripts/build_shaders.py
                ${CMAKE_SOURCE_DIR}/shaders ${CMAKE_CURRENT_BINARY_DIR}/shader_spirv_out
                ${_require_args})
    set_tests_properties(shader_spirv PROPERTIES SKIP_RETURN_CODE 77)
endif()
