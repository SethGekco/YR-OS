# The game executable (32-bit Windows only). Not part of the tests.
add_executable(openyr-game WIN32 main.cpp recorder.cpp)
# Whole: every static initializer in the library runs, as in gamemd.
target_link_libraries(openyr-game PRIVATE -Wl,--whole-archive openyr -Wl,--no-whole-archive)
target_include_directories(openyr-game PRIVATE ${PROJECT_SOURCE_DIR}/src)
# gamemd is large-address-aware. The freeze recorder (recorder.h) sees
# every C++ throw through __wrap___cxa_throw.
target_link_options(openyr-game PRIVATE -Wl,--large-address-aware -Wl,--wrap=__cxa_throw)
set_target_properties(openyr-game PROPERTIES OUTPUT_NAME openyr)

# The game's resources (wave 28b): its dialogs, menus, strings, icons,
# cursors and version, which the game asks for through Game::hInstance as
# gamemd does. Copied from the owner's executable (re/gamemd-spawn.exe,
# never committed) into gamemd.res and from there into a .rsrc object
# (tools/rsrc.py; the bytes as they are), linked into openyr.exe.
# `tools/rsrc.py compare re/gamemd-spawn.exe <tree>/app/openyr.exe` checks
# the result.
set(OPENYR_GAMEMD ${PROJECT_SOURCE_DIR}/re/gamemd-spawn.exe)
if(EXISTS ${OPENYR_GAMEMD})
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(OPENYR_RSRC ${PROJECT_SOURCE_DIR}/tools/rsrc.py)
    add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/gamemd.res
        COMMAND Python3::Interpreter ${OPENYR_RSRC} extract ${OPENYR_GAMEMD} ${CMAKE_CURRENT_BINARY_DIR}/gamemd.res
        DEPENDS ${OPENYR_GAMEMD} ${OPENYR_RSRC}
        VERBATIM)
    add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/gamemd_rsrc.obj
        COMMAND Python3::Interpreter ${OPENYR_RSRC} object ${CMAKE_CURRENT_BINARY_DIR}/gamemd.res
            ${CMAKE_CURRENT_BINARY_DIR}/gamemd_rsrc.obj
        DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/gamemd.res ${OPENYR_RSRC}
        VERBATIM)
    set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/gamemd_rsrc.obj PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
    target_sources(openyr-game PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/gamemd_rsrc.obj)
else()
    message(STATUS "No re/gamemd-spawn.exe: openyr.exe is built without the game's resources")
endif()
