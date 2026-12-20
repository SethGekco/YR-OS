# One library for the whole game while it is being converted. Every .cpp under
# src/ is part of it, so adding a converted function means adding its file;
# no list to edit. tools/ledger.py relies on this.
file(GLOB_RECURSE OPENYR_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)
add_library(openyr STATIC ${OPENYR_SOURCES})
target_include_directories(openyr PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
if(WIN32)
    # The executable's imports beyond mingw's default libraries (kernel32,
    # user32, advapi32): the multimedia timer (WINMM) and the version
    # resource (VERSION).
    target_link_libraries(openyr PUBLIC winmm version gdi32 comctl32 imm32 ddraw wsock32 ole32 oleaut32 uuid shell32 opengl32)
endif()
