cmake_minimum_required(VERSION 3.20)
project(hoi4_loader LANGUAGES C CXX ASM_MASM)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "hoi4_loader must be built for x64 (HOI4 is a 64-bit game).")
endif()

# Static CRT so version.dll has no runtime dependencies beyond system DLLs.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# MinHook, pinned. Only the sources are fetched; we build them ourselves so the
# upstream CMakeLists (install/export rules) stays out of the way.
include(FetchContent)
FetchContent_Declare(minhook
    GIT_REPOSITORY https://github.com/TsudaKageyu/minhook.git
    GIT_TAG        v1.3.3
    GIT_SHALLOW    TRUE
    SOURCE_SUBDIR  do-not-add-subdirectory)
FetchContent_MakeAvailable(minhook)

add_library(minhook STATIC
    ${minhook_SOURCE_DIR}/src/buffer.c
    ${minhook_SOURCE_DIR}/src/hook.c
    ${minhook_SOURCE_DIR}/src/trampoline.c
    ${minhook_SOURCE_DIR}/src/hde/hde64.c)
target_include_directories(minhook PUBLIC ${minhook_SOURCE_DIR}/include)

add_library(hoi4_loader SHARED
    src/main.cpp
    src/hash.cpp
    src/vfs.cpp
    src/sigscan.cpp
    src/sigreport.cpp
    src/features.cpp
    src/plugin_engine_probe.cpp
    src/plugin_region_names.cpp
    src/plugin_game_loaded.cpp
    src/plugin_region_control.cpp
    src/plugin_military_counts.cpp
    src/plugin_army_condition.cpp
    src/plugin_production_data.cpp
    src/plugin_region_scope.cpp
    src/plugin_create_army.cpp
    src/plugin_railways.cpp
    src/plugin_time_control.cpp
    src/plugin_equipment_conversion.cpp
    src/engine.cpp
    src/engine_data.cpp
    src/engine_scope.cpp
    src/engine_army.cpp
    src/engine_railway.cpp
    src/engine_time.cpp
    src/engine_province_buildings.cpp
    src/gui_patch.cpp
    src/shader_patterns.cpp
    src/shader_patterns_collect.cpp
    src/shader_check.cpp
    src/mod_list.cpp
    src/mod_list.h
    src/script_tree.cpp
    src/script_tree.h
    src/shader_builtins.cpp
    src/plugin_province_buildings.cpp
    src/engine_conversion.cpp
    src/engine_air.cpp
    src/air_scenarios.cpp
    src/air_scenarios.h
    src/plugin_air_scenarios.cpp
    src/engine_designers.cpp
    src/equipment_designers.cpp
    src/equipment_designers.h
    src/plugin_equipment_designers.cpp
    src/engine_production_tabs.cpp
    src/production_tabs.cpp
    src/production_tabs.h
    src/plugin_production_tabs.cpp
    src/engine_terrain.cpp
    src/engine_adjacency.cpp
    src/plugin_province_terrain.cpp
    src/plugin_map_adjacency.cpp
    src/globe.cpp
    src/globe.h
    src/globe_d3d.cpp
    src/engine_globe.cpp
    src/plugin_globe.cpp
    src/plugin_large_map.cpp
    src/plugin_province_limit.cpp
    src/plugin_camera_range.cpp
    src/plugin_map_distance.cpp
    src/plugin_nearest_buildings.cpp
    src/plugin_theatre_queries.cpp
    src/plugin_ai_state_resources.cpp
    src/plugin_ticks_per_frame.cpp
    src/plugin_supply_inactive.cpp
    src/perf_diagnostics.cpp
    src/engine_ship_domains.cpp
    src/plugin_ship_domains.cpp
    src/engine_terrain_speed.cpp
    src/engine_map_mode.cpp
    src/plugin_terrain_speed.cpp
    src/engine_spirit_views.cpp
    src/plugin_spirit_views.cpp
    src/engine_events.cpp
    src/plugin_engine_on_actions.cpp
    src/plugin_attention_area.cpp
    src/engine_attention.cpp
    src/engine_province_data.cpp
    src/area_select.cpp
    src/area_select.h
    src/engine.h
    src/lifecycle.cpp
    src/lifecycle.h
    src/native_script.cpp
    src/native_script_engine.cpp
    src/native_scope_engine.cpp
    src/native_script.h
    src/native_binding.h
    src/loader.h
    src/signatures.h
    src/sha256.h
    src/proxy.asm
    src/version.def)
set_target_properties(hoi4_loader PROPERTIES OUTPUT_NAME "version")
target_compile_features(hoi4_loader PRIVATE cxx_std_17)
target_compile_definitions(hoi4_loader PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_compile_options(hoi4_loader PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4>)
target_link_libraries(hoi4_loader PRIVATE minhook windowscodecs ole32)

# Keep the config next to the built DLL so the output folder is drop-in ready.
add_custom_command(TARGET hoi4_loader POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/loader_config.ini $<TARGET_FILE_DIR:hoi4_loader>)

# `cmake --install build --config Release --prefix "<HOI4 folder>"` drops both files in place.
install(TARGETS hoi4_loader RUNTIME DESTINATION .)
install(FILES loader_config.ini DESTINATION .)

# Out-of-game smoke test (tests/run_smoke.sh). Two stand-in executables, both named hoi4.exe
# and importing version.dll, so the proxy loads exactly as in the game:
#   build/smoke/sig/hoi4.exe    contains the PhysFS signature bytes (engine_probe can succeed)
#   build/smoke/nosig/hoi4.exe  does not (engine_probe must fail safe)
option(HOI4_LOADER_BUILD_TESTS "Build the out-of-game smoke test executables" ON)
if(HOI4_LOADER_BUILD_TESTS)
    foreach(variant sig nosig)
        set(target smoke_${variant})
        add_executable(${target} tests/smoke.cpp)
        if(variant STREQUAL "sig")
            target_sources(${target} PRIVATE tests/fake_physfs.asm)
            target_compile_definitions(${target} PRIVATE WITH_FAKE_PHYSFS)
        endif()
        target_compile_features(${target} PRIVATE cxx_std_17)
        target_link_libraries(${target} PRIVATE version.lib)  # the system import library
        set_target_properties(${target} PROPERTIES
            OUTPUT_NAME hoi4
            RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/smoke/${variant}/$<0:>)
        add_dependencies(${target} hoi4_loader)
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:hoi4_loader> $<TARGET_FILE_DIR:${target}>)
    endforeach()

    # Native script API core with a fake engine backend (no game, no DLL).
    add_executable(native_script_test tests/native_script_test.cpp src/native_script.cpp)
    target_compile_features(native_script_test PRIVATE cxx_std_17)
    target_compile_definitions(native_script_test PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    set_target_properties(native_script_test PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests/$<0:>)

    # The countrystateview.gui patch (province_building_removal), pure text, against vanilla-shaped input.
    add_executable(gui_patch_test tests/gui_patch_test.cpp src/gui_patch.cpp)
    target_compile_features(gui_patch_test PRIVATE cxx_std_17)
    target_compile_definitions(gui_patch_test PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    set_target_properties(gui_patch_test PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests/$<0:>)

    # equipment_designers without engine access: definitions, the tank_designer_view.gui patch (NOTES.md Part N).
    add_executable(equipment_designers_test tests/equipment_designers_test.cpp src/equipment_designers.cpp src/script_tree.cpp src/gui_patch.cpp)
    target_compile_features(equipment_designers_test PRIVATE cxx_std_17)
    target_compile_definitions(equipment_designers_test PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    set_target_properties(equipment_designers_test PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests/$<0:>)

    # air_scenarios without engine access: definition parser, mod list, matching (NOTES.md Part L).
    add_executable(air_scenarios_test tests/air_scenarios_test.cpp src/air_scenarios.cpp src/script_tree.cpp src/mod_list.cpp)
    target_compile_features(air_scenarios_test PRIVATE cxx_std_17)
    target_compile_definitions(air_scenarios_test PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    set_target_properties(air_scenarios_test PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests/$<0:>)

    # production_tabs without engine access: the definition parser and merging (NOTES.md Part O).
    add_executable(production_tabs_test tests/production_tabs_test.cpp src/production_tabs.cpp src/script_tree.cpp)
    target_compile_features(production_tabs_test PRIVATE cxx_std_17)
    target_compile_definitions(production_tabs_test PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    set_target_properties(production_tabs_test PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests/$<0:>)

    # Shader patterns (attention_area fill/outline patterns), pure text, against vanilla-shaped shader files.
    add_executable(shader_patterns_test tests/shader_patterns_test.cpp src/shader_patterns.cpp src/shader_builtins.cpp src/shader_check.cpp)
    target_compile_features(shader_patterns_test PRIVATE cxx_std_17)
    target_compile_definitions(shader_patterns_test PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX HL_SRC_DIR="${CMAKE_SOURCE_DIR}")
    set_target_properties(shader_patterns_test PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests/$<0:>)

    # Globe view: the bend maths, the settings file and the map shader patch (optionally the real files).
    add_executable(globe_test tests/globe_test.cpp src/globe.cpp src/script_tree.cpp)
    target_compile_features(globe_test PRIVATE cxx_std_17)
    target_compile_definitions(globe_test PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    set_target_properties(globe_test PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests/$<0:>)
endif()
