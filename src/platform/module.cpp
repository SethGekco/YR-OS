// The module shim (platform/module.h).

#include "platform/module.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

namespace Platform {

int (*FreeLibraryHandler)(void * module) = nullptr;

int Free_Library(void * module)
{
	if (FreeLibraryHandler != nullptr) {
		return FreeLibraryHandler(module);
	}
#ifdef _WIN32
	return ::FreeLibrary(static_cast<HMODULE>(module)); // 0x7E1224
#else
	return 0;
#endif
}

} // namespace Platform
