# Every tests/*_test.cpp is one test executable that returns 0 on success and
# needs no game files. A test pins a function by naming its address in a
# comment: VERIFIES 0x4A1DE0.
file(GLOB OPENYR_TESTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*_test.cpp)
foreach(source ${OPENYR_TESTS})
    get_filename_component(name ${source} NAME_WE)
    add_executable(${name} ${source})
    target_link_libraries(${name} PRIVATE openyr)
    add_test(NAME ${name} COMMAND ${name})
endforeach()
