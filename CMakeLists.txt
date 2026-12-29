# Ship Of Amann: a native PC port of Aidyn Chronicles: The First Mage, built on libultraship.
# Modelled on the HarbourMasters ports (Ghostship, Starship, SpaghettiKart): libultraship is a git
# submodule added with add_subdirectory, and on Windows its dependencies come from vcpkg.

# libultraship needs 3.24
cmake_minimum_required(VERSION 3.24)

# The version: in the reports, the art mod and the zip's name (tools/port/package.ps1 reads this line)
project(ship-of-amann VERSION 0.9.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

# x64 only for now.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Ship Of Amann builds for 64-bit (x64) only.")
endif()

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/libultraship/CMakeLists.txt")
    message(FATAL_ERROR "libultraship/ is empty: run `git submodule update --init --recursive`.")
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
    if(NOT MSVC)
        message(FATAL_ERROR "On Windows, build with the Visual Studio (MSVC v143) toolchain.")
    endif()

    # Only the Visual Studio generator sets this; libultraship picks its vcpkg triplet from it,
    # so set it for Ninja (CLion's default) too, as Ghostship and Starship do.
    if(NOT CMAKE_VS_PLATFORM_NAME)
        set(CMAKE_VS_PLATFORM_NAME "x64")
    endif()
    if(NOT CMAKE_VS_PLATFORM_NAME STREQUAL "x64")
        message(FATAL_ERROR "${CMAKE_VS_PLATFORM_NAME} is not supported: build for x64.")
    endif()

    # libultraship clones/bootstraps vcpkg and installs its dependencies (SDL3, GLEW, libzip,
    # zlib, bzip2, nlohmann-json, tinyxml2, spdlog) as x64-windows-static at configure time.
    set(USE_AUTO_VCPKG ON CACHE BOOL "Let libultraship download and bootstrap vcpkg")
    # Left alone, it would use $VCPKG_ROOT and `git pull` there. The Visual Studio developer
    # environment (and so CLion's Visual Studio toolchain) points that at Visual Studio's own
    # read-only vcpkg, so keep one project copy in build/vcpkg (git-ignored, shared by every
    # build folder) unless -DVCPKG_ROOT=... says otherwise.
    set(VCPKG_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/build/vcpkg" CACHE PATH "vcpkg checkout for the dependencies")

    # Static runtime, to match libultraship and the x64-windows-static packages.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

    # Pin the C++ headers and runtime libraries to the compiler's own MSVC version. The compiler and linker paths
    # are fixed at configure time, but the headers and libraries come from the prompt (INCLUDE and LIB); a prompt
    # for another version (e.g. the Native Tools one, 14.38) mixed them and the link failed (__std_search_1,
    # __std_find_* unresolved in libultraship and spdlog). /I and /LIBPATH are searched before INCLUDE and LIB.
    # cl.exe is <MSVC>/bin/Host<arch>/<arch>/cl.exe.
    get_filename_component(AIDYN_MSVC_DIR "${CMAKE_CXX_COMPILER}/../../../.." ABSOLUTE)
    if(EXISTS "${AIDYN_MSVC_DIR}/include/vector" AND EXISTS "${AIDYN_MSVC_DIR}/lib/x64/libcpmt.lib")
        include_directories(BEFORE SYSTEM "${AIDYN_MSVC_DIR}/include")
        link_directories(BEFORE "${AIDYN_MSVC_DIR}/lib/x64")
        message(STATUS "MSVC headers and libraries pinned to ${AIDYN_MSVC_DIR}")
    else()
        message(WARNING "Couldn't find the compiler's MSVC folder (${AIDYN_MSVC_DIR}): headers and libraries come from the prompt")
    endif()
    # The Windows SDK the same way (its C runtime headers, stddef.h and the like, windows.h, and kernel32.lib...): a
    # prompt without the SDK set up failed with "Cannot open include file: 'stddef.h'" (A5 G6). The SDK and its version
    # are the ones CMake found mt.exe in: <Windows Kits>/10/bin/<version>/x64/mt.exe.
    if(CMAKE_MT)
        get_filename_component(AIDYN_SDK_BIN "${CMAKE_MT}" DIRECTORY)            # .../bin/<version>/x64
        get_filename_component(AIDYN_SDK_VERSION_DIR "${AIDYN_SDK_BIN}" DIRECTORY) # .../bin/<version>
        get_filename_component(AIDYN_SDK_VERSION "${AIDYN_SDK_VERSION_DIR}" NAME)
        get_filename_component(AIDYN_SDK_DIR "${AIDYN_SDK_VERSION_DIR}/../.." ABSOLUTE)
        set(AIDYN_SDK_INCLUDE "${AIDYN_SDK_DIR}/Include/${AIDYN_SDK_VERSION}")
        set(AIDYN_SDK_LIB "${AIDYN_SDK_DIR}/Lib/${AIDYN_SDK_VERSION}")
        if(EXISTS "${AIDYN_SDK_INCLUDE}/ucrt/stddef.h" AND EXISTS "${AIDYN_SDK_LIB}/um/x64/kernel32.lib")
            include_directories(BEFORE SYSTEM "${AIDYN_SDK_INCLUDE}/ucrt" "${AIDYN_SDK_INCLUDE}/um"
                                "${AIDYN_SDK_INCLUDE}/shared" "${AIDYN_SDK_INCLUDE}/winrt")
            link_directories(BEFORE "${AIDYN_SDK_LIB}/ucrt/x64" "${AIDYN_SDK_LIB}/um/x64")
            message(STATUS "Windows SDK headers and libraries pinned to ${AIDYN_SDK_DIR} (${AIDYN_SDK_VERSION})")
        else()
            message(WARNING "Couldn't find the Windows SDK's folders from ${CMAKE_MT}: they come from the prompt")
        endif()
    endif()
endif()

# ---- libultraship ----
# Our fixes to libultraship bugs (cmake/patch-libultraship.cmake), applied to the submodule before it is added.
# CMake configures again if a patched file changes (e.g. the submodule was reset), so the fixes are put back.
include(cmake/patch-libultraship.cmake)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    ${AMANN_LUS_DIR}/include/fast/interpreter.h ${AMANN_LUS_DIR}/src/fast/interpreter.cpp)
# GBI_FLOATS (stage N7a): vertices (Vtx.ob) and matrices (Mtx) are floats, for libultraship's Fast3D and the game
# alike (both read the same structs: the define must reach both). The N64's 16-bit vertices and 16.16 matrices left
# the cell meshes' shared edges 0.03-0.06 units apart (the seams); floats let the port weld them exactly.
add_compile_definitions(GBI_FLOATS)
add_subdirectory(libultraship ${CMAKE_BINARY_DIR}/libultraship)

# ---- the game's code (src/), as a static library ----
# Every .cpp in src/, including the src/**/globals/ folders (global data whose real file isn't known yet)
# and src/port/ (definitions the N64 data block used to supply).
file(GLOB_RECURSE AIDYN_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)
add_library(aidyn STATIC ${AIDYN_SOURCES})
target_include_directories(aidyn PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
# The US Rev 1 game (NA 1.1, "02.16a-LOT-CHECK"; versions.h), as the N64 build passed it.
# F3DEX_GBI_2: the game's display lists are F3DEX2 (libultraship's default GBI_UCODE).
target_compile_definitions(aidyn PUBLIC GAME_VERSION=VER_01_02_16 F3DEX_GBI_2)
if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
    # libultraship's headers include <windows.h>; keep its min/max macros out (as libultraship does).
    target_compile_definitions(aidyn PUBLIC NOMINMAX)
endif()
if(MSVC)
    # The standard-conforming preprocessor: the game's macros pass on arguments that expand to several
    # (e.g. SET_COLOR(c, COLOR_WHITE)), which MSVC's traditional preprocessor keeps as one argument.
    # The game's code only (PRIVATE); libultraship keeps its default.
    target_compile_options(aidyn PRIVATE /Zc:preprocessor)
endif()
# Unsigned char, as the N64 build (GCC 2.95 with -funsigned-char; legacy/n64/scripts/eg291.sh): the game's code
# was written and matched with char 0..255 (e.g. the journal's 2-byte lengths are built from two chars).
# MSVC and GCC on PC make char signed by default. port/rom_records.cpp checks this at compile time.
if(MSVC)
    set(AIDYN_UNSIGNED_CHAR /J)
else()
    set(AIDYN_UNSIGNED_CHAR -funsigned-char)
endif()
target_compile_options(aidyn PRIVATE ${AIDYN_UNSIGNED_CHAR})
# PUBLIC: the game's headers include libultraship's, so its users need them too.
target_link_libraries(aidyn PUBLIC libultraship)

# ---- the program ----
add_executable(${PROJECT_NAME} port/main.cpp port/check_data.cpp port/check_borg.cpp port/check_sched.cpp port/check_contpak.cpp port/check_gfx.cpp port/check_audio.cpp port/check_setup.cpp port/debug_window.cpp port/gfx_draw.cpp port/pad_bind.cpp)
target_compile_options(${PROJECT_NAME} PRIVATE ${AIDYN_UNSIGNED_CHAR})   # the check reads game data as the game does
# The build's name for the reports (port/report.h): the commit, "-dirty" with uncommitted changes, remade on every
# build (cmake/BuildStamp.cmake; it was read once at configure time, so a later build kept an old commit's name).
# The header is rewritten only when the name changes, so main.cpp recompiles only then.
set(AMANN_STAMP_DIR ${CMAKE_BINARY_DIR}/generated)
add_custom_target(amann_build_stamp
    COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR} -DOUT=${AMANN_STAMP_DIR}/amann_build.h
            -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/BuildStamp.cmake
    BYPRODUCTS ${AMANN_STAMP_DIR}/amann_build.h
    COMMENT "The build's name (the git commit) for the reports"
    VERBATIM)
add_dependencies(${PROJECT_NAME} amann_build_stamp)
target_include_directories(${PROJECT_NAME} PRIVATE ${AMANN_STAMP_DIR})
target_compile_definitions(${PROJECT_NAME} PRIVATE "AMANN_VERSION=\"${PROJECT_VERSION}\"")   # (0.9.0, before the commit)
# PORT (U46f): libultraship's PNG reader (stb_image) for the pointer's pictures (port/main.cpp, port/cursor_art.h)
target_link_libraries(${PROJECT_NAME} PRIVATE stb)
# No console window (Jeremy, 2026-10-31: crashes close it, and the log, the reports and a script's result are in
# files): a windowed program on Windows that still starts at main(). Started from a terminal it writes there
# (port/main.cpp: AttachToTerminal).
if(WIN32)
    set_target_properties(${PROJECT_NAME} PROPERTIES WIN32_EXECUTABLE TRUE)
    if(MSVC)
        target_link_options(${PROJECT_NAME} PRIVATE /ENTRY:mainCRTStartup)
        target_sources(${PROJECT_NAME} PRIVATE port/ship-of-amann.manifest)   # (the screen's real size, UTF-8 file names)
        # The exe's icon (assets/icon: the 16 to 256 pixel pictures and the .ico made from them); the window's too
        file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/ship-of-amann-icon.rc" "1 ICON \"${CMAKE_CURRENT_SOURCE_DIR}/assets/icon/ship-of-amann.ico\"\n")
        target_sources(${PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/ship-of-amann-icon.rc")
    endif()
endif()
# (aidyn brings libultraship and the F3DEX_GBI_2 / NOMINMAX definitions with it.)
# Whole archive (/WHOLEARCHIVE on MSVC, --whole-archive with GNU ld): link every object of the game,
# not only the ones main.cpp reaches (none yet), so every missing symbol shows up.
target_link_libraries(${PROJECT_NAME} PRIVATE "$<LINK_LIBRARY:WHOLE_ARCHIVE,aidyn>")

# Fast3D's shaders (libultraship/src/fast/shaders) as f3d.o2r next to the exe (an .o2r is a zip), as the HarbourMasters
# ports make it. libultraship loads them through its resource manager (port/main.cpp: archivePaths); without it the
# game doesn't start (port/rom_setup.h says so to the player). Remade when a shader changes.
set(AIDYN_FAST_DIR ${CMAKE_CURRENT_SOURCE_DIR}/libultraship/src/fast)
file(GLOB_RECURSE AIDYN_SHADERS CONFIGURE_DEPENDS ${AIDYN_FAST_DIR}/shaders/*)
add_custom_command(
    OUTPUT ${CMAKE_BINARY_DIR}/f3d.o2r
    COMMAND ${CMAKE_COMMAND} -E tar cf ${CMAKE_BINARY_DIR}/f3d.o2r --format=zip shaders
    WORKING_DIRECTORY ${AIDYN_FAST_DIR}
    DEPENDS ${AIDYN_SHADERS}
    COMMENT "Packing Fast3D's shaders into f3d.o2r")
add_custom_target(f3d_o2r DEPENDS ${CMAKE_BINARY_DIR}/f3d.o2r)
add_dependencies(${PROJECT_NAME} f3d_o2r)

# The community's list of game controllers, next to the exe: libultraship reads it there when the controllers start.
add_custom_command(
    OUTPUT ${CMAKE_BINARY_DIR}/gamecontrollerdb.txt
    COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/assets/gamecontrollerdb.txt
            ${CMAKE_BINARY_DIR}/gamecontrollerdb.txt
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/assets/gamecontrollerdb.txt
    COMMENT "The list of game controllers beside the exe"
    VERBATIM)
add_custom_target(controller_list DEPENDS ${CMAKE_BINARY_DIR}/gamecontrollerdb.txt)
add_dependencies(${PROJECT_NAME} controller_list)

if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
    target_link_libraries(${PROJECT_NAME} PRIVATE libultraship)
    set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT ${PROJECT_NAME})
else()
    # As Ghostship does: keep every libultraship object, including ones only reached at runtime.
    target_link_libraries(${PROJECT_NAME} PRIVATE "$<LINK_LIBRARY:WHOLE_ARCHIVE,libultraship>")
endif()
