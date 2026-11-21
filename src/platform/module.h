#pragma once

// Platform shim, not a conversion: the module call Game::FreeGameData
// (0x6BE1C0) makes. There are no loaded modules on the host: the call goes
// to the handler a test installs; without one it answers 0 (failure).
namespace Platform {

// FreeLibrary (kernel32, 0x7E1224): the module (an HMODULE) let go;
// nonzero on success.
int Free_Library(void * module);
extern int (*FreeLibraryHandler)(void * module);

} // namespace Platform
