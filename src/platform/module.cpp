// The module shim (platform/module.h).

#include "platform/module.h"

namespace Platform {

int (*FreeLibraryHandler)(void * module) = nullptr;

int Free_Library(void * module)
{
	return FreeLibraryHandler != nullptr ? FreeLibraryHandler(module) : 0;
}

} // namespace Platform
