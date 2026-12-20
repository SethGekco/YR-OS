cmake_minimum_required(VERSION 3.20)
project(OpenYR CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# The game truncated every float operation (x87 control word 0x0E7F); the
# compiler must not fold or contract arithmetic against that mode. Its
# 32-bit integer arithmetic wraps on overflow; -fwrapv makes the C++ do the
# same instead of leaving signed overflow undefined.
if(MSVC)
    add_compile_options(/fp:strict /utf-8)
else()
    add_compile_options(-frounding-math -ffp-contract=off -fwrapv -Wall -Wextra)
endif()
# A 32-bit build (cmake/mingw-i686.cmake) computes with SSE2 like the 64-bit
# one the tests were checked on; GCC's x87 code keeps excess precision in
# its own places. SSE doubles are 53-bit like the executable's x87; its
# chopping is the thread's rounding mode, set by the game executable
# (FPU::Set_Chop_Mode in app/main.cpp; -frounding-math keeps it honored).
if(CMAKE_SIZEOF_VOID_P EQUAL 4 AND NOT MSVC)
    add_compile_options(-msse2 -mfpmath=sse)
endif()

# Optimized (-O2) for playing: the downloads and the play copy
# (tools/release.sh and tools/play.sh build build-win32-opt with it). The
# same program, two to three times as fast in a large game: in
# tools/lockstep.sh an 8-player skirmish keeps the original's game state
# tick for tick with it, as the unoptimized build does. Off, the default,
# builds unoptimized for the tests and the debugger. The converted code reads memory through the executable's
# layouts and tests pointers as it does: no strict aliasing, no null-check
# deletion.
option(OPENYR_OPTIMIZE "Build optimized (-O2), for playing and the downloads" OFF)
if(OPENYR_OPTIMIZE AND NOT MSVC)
    add_compile_options(-O2 -fno-strict-aliasing -fno-delete-null-pointer-checks)
endif()

# The default build is a carbon copy of the executable; ON builds with the
# fixes listed in docs/FIXES.md (src/runtime/fixes.h).
option(OPENYR_FIXES "Build with the fixes that differ from gamemd" OFF)
if(OPENYR_FIXES)
    add_compile_definitions(OPENYR_FIXES=1)
endif()

# The community libraries' extension points (docs/LIBRARIES.md,
# src/library/library.h): built in by default; no library is active unless
# a game chooses one.
option(OPENYR_LIBRARIES "Build with the community libraries' extension points" ON)
if(NOT OPENYR_LIBRARIES)
    add_compile_definitions(OPENYR_LIBRARIES=0)
endif()

enable_testing()
add_subdirectory(src)
add_subdirectory(tests)
if(WIN32)
    add_subdirectory(app)
endif()
