# One library for the whole game while it is being converted. Add each new
# source file here as its functions are converted; tools/ledger.py reads this
# list to mark functions as compiling.
add_library(openyr STATIC
    runtime/crc.cpp
)
target_include_directories(openyr PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
