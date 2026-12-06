#pragma once

// Platform shim, not a conversion: the module call Game::FreeGameData
// (0x6BE1C0) makes, and the others that let a module go. The handler a
// test installs answers first; without one, on Windows the real call.
// There are no loaded modules on the host: without a handler it answers 0
// (failure).
namespace Platform {

// FreeLibrary (kernel32, 0x7E1224): the module (an HMODULE) let go;
// nonzero on success.
int Free_Library(void * module);
extern int (*FreeLibraryHandler)(void * module);

} // namespace Platform
