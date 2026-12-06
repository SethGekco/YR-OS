# The game executable (32-bit Windows only). Not part of the tests.
add_executable(openyr-game WIN32 main.cpp)
# Whole: every static initializer in the library runs, as in gamemd.
target_link_libraries(openyr-game PRIVATE -Wl,--whole-archive openyr -Wl,--no-whole-archive)
target_include_directories(openyr-game PRIVATE ${PROJECT_SOURCE_DIR}/src)
# gamemd is large-address-aware.
target_link_options(openyr-game PRIVATE -Wl,--large-address-aware)
set_target_properties(openyr-game PROPERTIES OUTPUT_NAME openyr)
