cmake_minimum_required(VERSION 3.20)
project(FZeroSNESRecomp LANGUAGES C CXX)
set(SNESRECOMP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/snesrecomp" CACHE PATH "Shared engine checkout")
# Alpha 9 tests the shared rollback changes independently of the engine pin.
set(SNESRECOMP_RECOMP_NET_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/recomp-net" CACHE PATH "Shared netplay checkout")
if(ANDROID)
    include(android/dependencies.cmake)
    set(SNESRECOMP_SDL_BACKEND SDL2 CACHE STRING "" FORCE)
    set(SNESRECOMP_HD_GPU OFF CACHE BOOL "Portable Android presenter" FORCE)
endif()
set(RECOMP_UI_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/recomp-ui" CACHE PATH "Shared UI checkout")
include("${SNESRECOMP_ROOT}/cmake/SnesGame.cmake")
if(NOT ANDROID)
    find_package(LibXml2 REQUIRED)
    find_package(PNG REQUIRED)
    find_library(GIF_LIBRARY NAMES gif REQUIRED)
    find_path(RAPIDJSON_INCLUDE_DIR rapidjson/document.h REQUIRED)
endif()
option(FZERO_BUILD_GAME "Build the game with private generated code" ON)
if(FZERO_BUILD_GAME)
snesrecomp_add_game(FZeroSNESRecomp TIER2
    SOURCES
        src/fzero_actor.c
        src/fzero_actor_contact.c
        src/fzero_actor_progress.c
        src/fzero_actor_tick.c
        src/fzero_callouts.c
        src/fzero_callouts_runtime.c
        src/fzero_camera.c
        src/fzero_capture.c
        src/fzero_capture_records.cpp
        src/fzero_content_import.cpp
        src/fzero_content_ui.cpp
        src/fzero_course.c
        src/fzero_course_file.c
        src/fzero_course_hooks.c
        src/fzero_course_menu.c
        src/fzero_course_saves.c
        src/fzero_deluxe.c
        src/fzero_diagnostics.c
        src/fzero_fzedit.cpp
        src/fzero_gameplay.c
        src/fzero_gameplay_settings.c
        src/fzero_hdma.c
        src/fzero_local.c
        src/fzero_local_controls.c
        src/fzero_local_mode.c
        src/fzero_machine.c
        src/fzero_menu_music.c
        src/fzero_mode7.c
        src/fzero_mod_presets.c
        src/fzero_practice_ghosts.cpp
        src/fzero_practice_legacy.c
        src/fzero_practice_runtime.c
        src/fzero_mods.c
        src/fzero_msu.c
        src/fzero_music_sources.c
        src/fzero_native_ui.c
        src/fzero_netplay.c
        src/fzero_netplay_mods.c
        src/fzero_online.c
        src/fzero_packs.cpp
        src/fzero_records.c
        src/fzero_renderer.c
        src/fzero_replay.c
        src/fzero_runtime.c
        src/fzero_ship.c
        src/fzero_sound.c
        src/fzero_soundtrack.c
        src/fzero_state_mode.c
        src/fzero_title.c
        src/fzero_track_runtime.c
        src/fzero_tracks.c
        src/fzero_tracks_mods.c
        src/fzero_traffic.c
        src/fzero_vehicles.c
        src/fzero_versus.c
        src/fzero_versus_video.c
        src/fzero_video.c
        src/fzero_vs_menu.c
        src/main.c
        src/fzero_hd_layout.c
        src/fzero_host_diagnostics.c

    LIBRARIES LibXml2::LibXml2 PNG::PNG ${GIF_LIBRARY}
    INCLUDE_DIRECTORIES "${RAPIDJSON_INCLUDE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/recomp-ui/src"
    DEFINITIONS RECOMP_DEFAULT_KEY_L=SDL_SCANCODE_D RECOMP_DEFAULT_KEY_R=SDL_SCANCODE_C
        RECOMP_UI_DEFAULT_REWIND_KEY="R" RECOMP_UI_DEFAULT_RENDERER_KEY=""
    IDENTITY_SOURCES src/main.c src/fzero_capture.c src/fzero_netplay.c src/fzero_runtime.c src/fzero_host_diagnostics.c)
target_compile_features(FZeroSNESRecomp PRIVATE cxx_std_20)
snesrecomp_target_data_packs(FZeroSNESRecomp)
snesrecomp_target_content_packs(FZeroSNESRecomp)
snesrecomp_target_render_workers(FZeroSNESRecomp)
if(ANDROID)
    target_sources(FZeroSNESRecomp PRIVATE android/native.c)
    target_link_libraries(FZeroSNESRecomp PRIVATE GLESv2 EGL)
    target_link_options(FZeroSNESRecomp PRIVATE "-Wl,-z,max-page-size=16384")
endif()

endif() # FZERO_BUILD_GAME

# Game-owned content codecs; compilation and packaging use the engine entry.
if(NOT ANDROID)
    add_library(fzero_content_tools STATIC
        src/fzero_tracks.c src/fzero_menu_music.c src/fzero_soundtrack.c src/fzero_course.c
        src/fzero_course_file.c src/fzero_title.c src/fzero_music_sources.c src/fzero_packs.cpp
        src/fzero_fzedit.cpp src/fzero_content_import.cpp
)
    target_compile_features(fzero_content_tools PUBLIC cxx_std_20)
    target_include_directories(fzero_content_tools PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src"
        ${SNESRECOMP_RUNNER_INCLUDE_DIRS} "${RAPIDJSON_INCLUDE_DIR}")
    target_link_libraries(fzero_content_tools PUBLIC LibXml2::LibXml2 PNG::PNG ${GIF_LIBRARY})
    snesrecomp_target_data_packs(fzero_content_tools)
    snesrecomp_target_content_packs(fzero_content_tools)
    add_executable(FZeroExportCourses tools/export_courses.c)
    add_executable(FZeroInspectPacks tools/inspect_packs.c)
    target_link_libraries(FZeroExportCourses PRIVATE fzero_content_tools)
    target_link_libraries(FZeroInspectPacks PRIVATE fzero_content_tools)
endif()

option(BUILD_TESTING "Build existing title fixtures" OFF)
if(BUILD_TESTING AND NOT ANDROID)
    enable_testing()
    include(tests/CMakeLists.txt)
endif()
