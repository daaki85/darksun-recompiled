# Dark Sun Recompiled: the game's own code, translated to C, on a small PC.
#
#   python3 tools/build_image.py game/ds1/DSUN.EXE --out build/ds1
#   python3 tools/find_funcs.py build/ds1
#   python3 tools/lift.py build/ds1
#   cmake -S . -B build/cmake -G Ninja -DCMAKE_BUILD_TYPE=Release
#   cmake --build build/cmake
#
# GAME_BUILDS lists the folders the lifts went into (build/ds1;build/ds1o;build/ds2;build/ds2o;build/ct by
# default); every one that has gen/ is built into the one program.
cmake_minimum_required(VERSION 3.20)
project(DarkSunRecompiled C CXX)

set(CMAKE_C_STANDARD 11)
set(GAME_BUILDS "${CMAKE_SOURCE_DIR}/build/ds1;${CMAKE_SOURCE_DIR}/build/ds1o;${CMAKE_SOURCE_DIR}/build/ds2;${CMAKE_SOURCE_DIR}/build/ds2o;${CMAKE_SOURCE_DIR}/build/ct"
    CACHE STRING "folders with gen/ from tools/lift.py, one per game")

find_package(SDL2 REQUIRED)

# The MT-32: Munt's mt32emu (third_party/munt, LGPL 2.1), built in as a static library with
# its C interface; the player's ROMs make it play (runtime/mpu.c). MT32=OFF leaves it out.
option(MT32 "MT-32 music through Munt's mt32emu (the player supplies the ROMs)" ON)
if(MT32 AND EXISTS "${CMAKE_SOURCE_DIR}/third_party/munt/mt32emu/CMakeLists.txt")
    set(libmt32emu_SHARED OFF CACHE BOOL "" FORCE)
    set(libmt32emu_C_INTERFACE ON CACHE BOOL "" FORCE)
    set(libmt32emu_CPP_INTERFACE OFF CACHE BOOL "" FORCE)
    set(libmt32emu_WITH_INTERNAL_RESAMPLER ON CACHE BOOL "" FORCE)
    set(libmt32emu_BUILD_TESTING OFF CACHE BOOL "" FORCE)
    set(libmt32emu_WITH_VERSION_TAGGING OFF CACHE BOOL "" FORCE)
    set(libmt32emu_INSTALL_DEFAULT_LOCALE OFF CACHE BOOL "" FORCE)
    add_subdirectory(third_party/munt/mt32emu EXCLUDE_FROM_ALL)
    set(HAVE_MT32 TRUE)
    message(STATUS "MT-32 emulation: mt32emu built in")
else()
    set(HAVE_MT32 FALSE)
    message(STATUS "MT-32 emulation: off (MT32=OFF, or third_party/munt missing: git submodule update --init)")
endif()

set(GEN_SOURCES)
set(GAME_TAGS)
foreach(B ${GAME_BUILDS})
    if(EXISTS "${B}/gen/tag.txt")
        file(READ "${B}/gen/tag.txt" TAG)
        string(STRIP "${TAG}" TAG)
        file(GLOB G "${B}/gen/recomp_*.c" "${B}/gen/drv_*.c")
        list(APPEND GEN_SOURCES ${G})
        list(APPEND GAME_TAGS ${TAG})
        message(STATUS "game ${TAG} from ${B}")
    endif()
endforeach()
if(NOT GAME_TAGS)
    # No game linked in: the release's program, which loads each game's module (build/<tag>/game.dll,
    # made on the player's machine by tools/build_game.py; runtime/dsmodule.h).
    message(STATUS "no gen/ in any of GAME_BUILDS: a program with no game built in (the games come from their modules)")
endif()
# games.c: the table of the games built in
set(GAMES_C "${CMAKE_BINARY_DIR}/games.c")
set(GAMES_SRC "#include \"runtime.h\"\n")
foreach(T ${GAME_TAGS})
    string(APPEND GAMES_SRC "extern const GameDesc ${T}_game;\n")
endforeach()
string(APPEND GAMES_SRC "const GameDesc *const g_builtin_games[] = {")
foreach(T ${GAME_TAGS})
    string(APPEND GAMES_SRC " &${T}_game,")
endforeach()
list(LENGTH GAME_TAGS NGAMES)
string(APPEND GAMES_SRC " NULL };\nconst int g_nbuiltin_games = ${NGAMES};\n")
# the games linked in, said in the program itself, for tools/check_release.py: a release's must say none
if(GAME_TAGS)
    list(JOIN GAME_TAGS "," MARK_TAGS)
else()
    set(MARK_TAGS "none")
endif()
string(APPEND GAMES_SRC "const char g_builtin_marker[] = \"DSUN_BUILTIN_GAMES=${MARK_TAGS}\";\n")
file(WRITE "${GAMES_C}.new" "${GAMES_SRC}")
configure_file("${GAMES_C}.new" "${GAMES_C}" COPYONLY)
add_executable(dsun
    runtime/main.c runtime/host_names.c runtime/build.c runtime/game_files.c runtime/loader_start.c runtime/loader_files.c runtime/new_release.c runtime/picker.c runtime/host.c runtime/host_thread.c runtime/pad.c runtime/calendar.c runtime/bios.c runtime/rtc.c runtime/dos.c runtime/vga.c runtime/panel.c runtime/fight_text.c runtime/wide.c runtime/wide_screens.c runtime/wide_windows.c runtime/wide_things.c runtime/wide_creation.c runtime/wide_pointer.c runtime/pointer_test.c runtime/shop_shelf.c runtime/conversation_art.c runtime/ravager_blit.c runtime/own_colors.c runtime/shines.c runtime/paints.c runtime/wide_rich.c runtime/wide_sun.c runtime/wide_relief.c runtime/wide_walls.c runtime/wide_shed.c runtime/wide_cut.c runtime/wide_hd2d.c
    runtime/dispatch.c runtime/code_names.c runtime/modules.c runtime/aildrv.c runtime/opl.c runtime/audio.c runtime/sb.c runtime/sound_place.c runtime/cd.c runtime/iso.c runtime/mpu.c runtime/gus.c
    third_party/nuked-opl3/opl3.c ${GAMES_C} ${GEN_SOURCES})
target_include_directories(dsun PRIVATE
    runtime third_party/pcrecomp/runtime/recomp16 third_party/nuked-opl3 third_party/stb)
target_link_libraries(dsun PRIVATE SDL2::SDL2 m)
if(HAVE_MT32)
    target_compile_definitions(dsun PRIVATE DS_MT32)
    target_link_libraries(dsun PRIVATE mt32emu)
    target_include_directories(dsun PRIVATE "${CMAKE_BINARY_DIR}/third_party/munt/mt32emu/include" "${CMAKE_SOURCE_DIR}/third_party/munt/mt32emu/include")
    set_target_properties(dsun PROPERTIES LINKER_LANGUAGE CXX)
endif()
# Generated code is machine-written: labels go unused, temporaries shadow.
set_source_files_properties(${GEN_SOURCES} PROPERTIES COMPILE_OPTIONS
    "-w;-fno-strict-aliasing")
target_compile_options(dsun PRIVATE -fno-strict-aliasing -g1)
# (errors by themselves since GCC 14, only warnings in the older ones CI builds with)
foreach(W implicit-function-declaration implicit-int int-conversion incompatible-pointer-types)
  target_compile_options(dsun PRIVATE $<$<COMPILE_LANGUAGE:C>:-Werror=${W}>)
endforeach()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_options(dsun PRIVATE -rdynamic)   # names in backtraces
    target_link_libraries(dsun PRIVATE ${CMAKE_DL_LIBS})   # the games' modules (runtime/modules.c)
endif()
if(WIN32)
    target_link_options(dsun PRIVATE -static)
    target_link_libraries(dsun PRIVATE shell32 ole32 comdlg32)    # the folder and file pickers
endif()
