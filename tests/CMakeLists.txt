# Every tests/*_test.cpp is one test executable that returns 0 on success and
# needs no game files. A test pins a function by naming its address in a
# comment: VERIFIES 0x4A1DE0.
file(GLOB OPENYR_TESTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*_test.cpp)
if(WIN32)
    enable_language(RC)
endif()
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
        # A test that needs resources of its own (a version resource, a
        # dialog) has them beside it as <name>.rc.
        if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${name}.rc)
            target_sources(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/${name}.rc)
        endif()
    endif()
    add_test(NAME ${name} COMMAND ${name})
endforeach()

# The Performance plugin's shaders (performanceeffects.cpp) compiled by the
# reference GLSL compiler, where it is installed (glsl_check.cmake).
find_program(OPENYR_GLSLANG glslangValidator)
if(OPENYR_GLSLANG AND NOT WIN32)
    add_test(NAME performanceeffects_glsl
        COMMAND ${CMAKE_COMMAND} -DTEST=$<TARGET_FILE:performanceeffects_test> -DGLSLANG=${OPENYR_GLSLANG}
            -DDIR=${CMAKE_CURRENT_BINARY_DIR}/performanceeffects_glsl -P ${CMAKE_CURRENT_SOURCE_DIR}/glsl_check.cmake)
endif()
