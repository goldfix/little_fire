cmake_minimum_required(VERSION 3.20)

project(little_fire
    VERSION 1.3.0
    DESCRIPTION "Terminal campfire simulator in pure C11"
    LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# Static C runtime (/MT, /MTd): the executable needs no runtime DLLs, so it runs from any shell
# (Debug builds would otherwise need ucrtbased.dll and VCRUNTIME140D.dll on PATH).
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

option(ENABLE_SANITIZERS "Build with AddressSanitizer and UBSan (GCC/Clang only)" OFF)

enable_testing()

# ---------------------------------------------------------------------------
# Project warnings: applied only to little_fire code, never to third-party code.
# ---------------------------------------------------------------------------
add_library(little_fire_warnings INTERFACE)

if(MSVC)
    if(ENABLE_SANITIZERS)
        message(FATAL_ERROR "ENABLE_SANITIZERS is not supported with MSVC; use GCC or Clang.")
    endif()
    target_compile_options(little_fire_warnings INTERFACE /W4 /WX)
else()
    target_compile_options(little_fire_warnings INTERFACE
        -Wall -Wextra -Werror -Wpedantic -Wshadow -Wconversion -Wstrict-prototypes)
    if(ENABLE_SANITIZERS)
        target_compile_options(little_fire_warnings INTERFACE
            -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(little_fire_warnings INTERFACE -fsanitize=address,undefined)
    endif()
endif()

# ---------------------------------------------------------------------------
# Curses backend.
#   Windows: PDCursesMod built from source_app/ (VT backend). Its vt/pdcscrn.c
#            is replaced by the vendored copy in src/vendor/ (resize fix).
#   Other:   ncurses 6.6 from source_app/ncurses, built inside build/ (no install of the terminfo
#            data, nothing written outside the project). Used on macOS and Linux.
# ---------------------------------------------------------------------------
add_library(little_fire_curses INTERFACE)

if(WIN32)
    set(PDC_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/source_app/PDCursesMod)

    file(GLOB PDC_CORE_SOURCES CONFIGURE_DEPENDS ${PDC_ROOT}/pdcurses/*.c)
    set(PDC_VT_SOURCES
        ${PDC_ROOT}/vt/pdcclip.c
        ${PDC_ROOT}/vt/pdcdisp.c
        ${PDC_ROOT}/vt/pdcgetsc.c
        ${PDC_ROOT}/vt/pdckbd.c
        ${PDC_ROOT}/vt/pdcsetsc.c
        ${PDC_ROOT}/vt/pdcutil.c
        ${CMAKE_CURRENT_SOURCE_DIR}/src/vendor/pdcursesmod/pdcscrn.c
    )

    add_library(pdcurses STATIC ${PDC_CORE_SOURCES} ${PDC_VT_SOURCES})
    target_include_directories(pdcurses SYSTEM PUBLIC ${PDC_ROOT})
    target_include_directories(pdcurses SYSTEM PRIVATE ${PDC_ROOT}/vt)
    target_compile_definitions(pdcurses PRIVATE _CRT_SECURE_NO_WARNINGS)
    if(MSVC)
        target_compile_options(pdcurses PRIVATE /W3)
    else()
        target_compile_options(pdcurses PRIVATE -Wall)
    endif()
    target_link_libraries(pdcurses PUBLIC gdi32 winspool shell32 ole32 comdlg32 advapi32 user32 winmm)

    target_link_libraries(little_fire_curses INTERFACE pdcurses)
else()
    set(NCURSES_SRC ${CMAKE_CURRENT_SOURCE_DIR}/source_app/ncurses)
    set(NCURSES_PREFIX ${CMAKE_BINARY_DIR}/ncurses-install)
    if(NOT EXISTS "${NCURSES_SRC}/configure")
        message(FATAL_ERROR "little_fire: ncurses source not found in ${NCURSES_SRC}. "
            "Run: git submodule update --init source_app/ncurses")
    endif()

    # Out-of-tree build (configure and make run in build/ncurses-build). Only the libraries and the
    # headers are installed (install.libs), into build/ncurses-install. The terminfo database is not
    # installed: the program reads the system database from the directories compiled into ncurses.
    include(ExternalProject)
    ExternalProject_Add(ncurses_build
        SOURCE_DIR ${NCURSES_SRC}
        BINARY_DIR ${CMAKE_BINARY_DIR}/ncurses-build
        PREFIX ${CMAKE_BINARY_DIR}/ncurses-ext
        DOWNLOAD_COMMAND ""
        UPDATE_COMMAND ""
        CONFIGURE_COMMAND ${CMAKE_COMMAND} -E env CC=${CMAKE_C_COMPILER}
            ${NCURSES_SRC}/configure
            --prefix=${NCURSES_PREFIX}
            --disable-widec
            --without-progs --without-tests --without-manpages
            --without-ada --without-cxx --without-cxx-binding
            --with-default-terminfo-dir=/usr/share/terminfo
            --with-terminfo-dirs=/usr/share/terminfo:/usr/lib/terminfo:/etc/terminfo:/lib/terminfo
        BUILD_COMMAND make libs
        INSTALL_COMMAND make install.libs
        BUILD_BYPRODUCTS ${NCURSES_PREFIX}/lib/libncurses.a
    )

    # The headers are installed in include/ncurses (ncurses.h) and refer to <ncurses/ncurses_dll.h>,
    # so both directories are needed. The SDK headers must not be used: they are older.
    target_include_directories(little_fire_curses SYSTEM INTERFACE
        ${NCURSES_PREFIX}/include ${NCURSES_PREFIX}/include/ncurses)
    target_link_libraries(little_fire_curses INTERFACE ${NCURSES_PREFIX}/lib/libncurses.a)
    add_dependencies(little_fire_curses ncurses_build)
endif()

# ---------------------------------------------------------------------------
# Targets
# ---------------------------------------------------------------------------
set(LITTLE_FIRE_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src/include)

add_library(little_fire_platform STATIC src/platform.c src/display_awake.c)
target_include_directories(little_fire_platform PUBLIC ${LITTLE_FIRE_INCLUDE_DIR})
target_link_libraries(little_fire_platform PRIVATE little_fire_warnings)
if(APPLE)
    # Display keep-awake (display_awake.c): IOPMAssertionCreateWithName, a system framework (not in source_app/).
    target_link_libraries(little_fire_platform PUBLIC "-framework CoreFoundation" "-framework IOKit")
endif()

add_library(little_fire_core STATIC src/fire_sim.c src/spark.c src/palette.c src/log_bed.c src/pair_plan.c src/ui.c src/input.c src/app.c src/telemetry.c src/sound_event.c)
target_include_directories(little_fire_core PUBLIC ${LITTLE_FIRE_INCLUDE_DIR})
target_link_libraries(little_fire_core PRIVATE little_fire_warnings)

# ---------------------------------------------------------------------------
# Audio: miniaudio (source_app/miniaudio, read-only) and the sound files compiled into the program.
# The files are converted to C arrays at build time (tools/bin2c.c); a missing file stops the
# configuration. miniaudio and the generated arrays are third-party or generated code: relaxed warnings.
# ---------------------------------------------------------------------------
find_package(Threads REQUIRED)

set(LITTLE_FIRE_SOUND_FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/sndFireCrackle.flac
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/sndFirePop.flac
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/sndFireworks.flac
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/sndMatchStrike.flac
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/sndPowerup2.flac
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/sndSplash.flac
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/sndSteamBurst.flac
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/sndWoodCrunch.flac
)
foreach(sound_file IN LISTS LITTLE_FIRE_SOUND_FILES)
    if(NOT EXISTS "${sound_file}")
        message(FATAL_ERROR "little_fire: sound file not found: ${sound_file}")
    endif()
endforeach()

add_executable(little_fire_bin2c tools/bin2c.c)
target_link_libraries(little_fire_bin2c PRIVATE little_fire_warnings)
if(MSVC)
    # fopen() is standard C11; MSVC flags it (C4996) unless this macro is set. Build-time tool only.
    target_compile_definitions(little_fire_bin2c PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

set(LITTLE_FIRE_ASSETS_SOURCE ${CMAKE_CURRENT_BINARY_DIR}/generated/embedded_assets_data.c)
add_custom_command(
    OUTPUT ${LITTLE_FIRE_ASSETS_SOURCE}
    COMMAND little_fire_bin2c ${LITTLE_FIRE_ASSETS_SOURCE} ${LITTLE_FIRE_SOUND_FILES}
    DEPENDS little_fire_bin2c ${LITTLE_FIRE_SOUND_FILES}
    COMMENT "Embedding the sound files"
    VERBATIM)

add_library(little_fire_assets STATIC ${LITTLE_FIRE_ASSETS_SOURCE})
target_include_directories(little_fire_assets PRIVATE ${LITTLE_FIRE_INCLUDE_DIR})

add_library(little_fire_miniaudio STATIC src/vendor/miniaudio_impl.c)
target_include_directories(little_fire_miniaudio SYSTEM PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/source_app/miniaudio)
target_link_libraries(little_fire_miniaudio PUBLIC Threads::Threads)
if(UNIX AND NOT APPLE)
    target_link_libraries(little_fire_miniaudio PUBLIC m ${CMAKE_DL_LIBS})
endif()
if(APPLE)
    # miniaudio's Core Audio backend (macOS: the device opens; sound not yet checked by ear): see miniaudio.h, "Building".
    target_link_libraries(little_fire_miniaudio PUBLIC "-framework CoreFoundation" "-framework CoreAudio" "-framework AudioToolbox")
endif()

add_library(little_fire_audio STATIC src/audio.c src/embedded_assets.c)
target_include_directories(little_fire_audio PUBLIC ${LITTLE_FIRE_INCLUDE_DIR})
target_link_libraries(little_fire_audio PUBLIC little_fire_core)
target_link_libraries(little_fire_audio PRIVATE little_fire_miniaudio little_fire_assets little_fire_platform little_fire_warnings)

# Curses drawing: the only core-adjacent module that depends on the curses backend.
add_library(little_fire_render STATIC src/render.c)
target_include_directories(little_fire_render PUBLIC ${LITTLE_FIRE_INCLUDE_DIR})
target_link_libraries(little_fire_render PUBLIC little_fire_core little_fire_curses)
target_link_libraries(little_fire_render PRIVATE little_fire_warnings)

add_executable(little_fire src/main.c)
target_link_libraries(little_fire PRIVATE little_fire_render little_fire_audio little_fire_platform little_fire_curses little_fire_warnings)

add_executable(test_platform tests/test_platform.c)
target_link_libraries(test_platform PRIVATE little_fire_platform little_fire_warnings)
add_test(NAME test_platform COMMAND test_platform)

add_executable(test_display_awake tests/test_display_awake.c)
target_link_libraries(test_display_awake PRIVATE little_fire_platform little_fire_warnings)
add_test(NAME test_display_awake COMMAND test_display_awake)

add_executable(test_fire_sim tests/test_fire_sim.c)
target_link_libraries(test_fire_sim PRIVATE little_fire_core little_fire_warnings)
add_test(NAME test_fire_sim COMMAND test_fire_sim)

add_executable(test_pair_plan tests/test_pair_plan.c)
target_link_libraries(test_pair_plan PRIVATE little_fire_core little_fire_warnings)
add_test(NAME test_pair_plan COMMAND test_pair_plan)

add_executable(test_log_bed tests/test_log_bed.c)
target_link_libraries(test_log_bed PRIVATE little_fire_core little_fire_warnings)
add_test(NAME test_log_bed COMMAND test_log_bed)

add_executable(test_palette tests/test_palette.c)
target_link_libraries(test_palette PRIVATE little_fire_core little_fire_warnings)
add_test(NAME test_palette COMMAND test_palette)

add_executable(test_ui tests/test_ui.c)
target_link_libraries(test_ui PRIVATE little_fire_core little_fire_warnings)
add_test(NAME test_ui COMMAND test_ui)

add_executable(test_app tests/test_app.c)
target_link_libraries(test_app PRIVATE little_fire_core little_fire_warnings)
add_test(NAME test_app COMMAND test_app)

add_executable(test_spark tests/test_spark.c)
target_link_libraries(test_spark PRIVATE little_fire_core little_fire_warnings)
add_test(NAME test_spark COMMAND test_spark)

add_executable(test_sound tests/test_sound.c)
target_link_libraries(test_sound PRIVATE little_fire_core little_fire_warnings)
add_test(NAME test_sound COMMAND test_sound)

add_executable(test_audio tests/test_audio.c)
target_link_libraries(test_audio PRIVATE little_fire_audio little_fire_platform little_fire_warnings)
add_test(NAME test_audio COMMAND test_audio)

add_executable(test_telemetry tests/test_telemetry.c)
target_link_libraries(test_telemetry PRIVATE little_fire_core little_fire_warnings)
add_test(NAME test_telemetry COMMAND test_telemetry)
