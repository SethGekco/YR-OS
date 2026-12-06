# Every tests/*_test.cpp is one test executable that returns 0 on success and
# needs no game files. A test pins a function by naming its address in a
# comment: VERIFIES 0x4A1DE0.
file(GLOB OPENYR_TESTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*_test.cpp)
# Tests that run the game in POSIX child processes (fork, wait, prctl): not
# built for Windows (cmake/mingw-i686.cmake).
set(OPENYR_POSIX_ONLY_TESTS pending_test w18a_events_test w23a_winmain_test w27b10_gameexits_test)
foreach(source ${OPENYR_TESTS})
    get_filename_component(name ${source} NAME_WE)
    if(WIN32 AND name IN_LIST OPENYR_POSIX_ONLY_TESTS)
        continue()
    endif()
    add_executable(${name} ${source})
    target_link_libraries(${name} PRIVATE openyr)
    if(WIN32)
        target_compile_options(${name} PRIVATE -include ${CMAKE_CURRENT_SOURCE_DIR}/win32_compat.h)
    endif()
    add_test(NAME ${name} COMMAND ${name})
endforeach()
