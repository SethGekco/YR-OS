# Each test is one executable that returns 0 on success and needs no game files.
# A test pins a function by naming its address in a comment: VERIFIES 0x4A1DE0.
function(openyr_test name)
    add_executable(${name} ${ARGN})
    target_link_libraries(${name} PRIVATE openyr)
    add_test(NAME ${name} COMMAND ${name})
endfunction()

openyr_test(CrcTest crc_test.cpp)
