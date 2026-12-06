#include "platform/cd.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

namespace Platform {

bool (*VolumeLabelHandler)(char const * root, char * label, unsigned size, unsigned * lastError) = nullptr;

bool Volume_Label(char const * root, char * label, unsigned size, unsigned * lastError, unsigned * serial,
	char * fileSystem, unsigned fileSystemSize)
{
	if (VolumeLabelHandler != nullptr) {
		return VolumeLabelHandler(root, label, size, lastError);
	}
#ifdef _WIN32
	DWORD longest = 0;
	DWORD flags = 0;
	DWORD number = 0;
	if (::GetVolumeInformationA(root, label, size, serial != nullptr ? &number : nullptr, &longest, &flags,
			fileSystem, fileSystem != nullptr ? fileSystemSize : 0)) { // 0x7E121C
		if (serial != nullptr) {
			*serial = number;
		}
		return true;
	}
	if (lastError != nullptr) {
		*lastError = ::GetLastError(); // 0x7E1200
	}
	return false;
#else
	(void)serial;
	(void)fileSystem;
	(void)fileSystemSize;
	if (lastError != nullptr) {
		*lastError = 3; // ERROR_PATH_NOT_FOUND
	}
	return false;
#endif
}

} // namespace Platform
