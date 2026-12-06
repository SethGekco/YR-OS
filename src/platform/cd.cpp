#include "platform/cd.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

namespace Platform {

int CD_Requests = 0;
int CD_LastRequested = 0;

bool CD_ForceAvailable(int cd)
{
	++CD_Requests;
	CD_LastRequested = cd;
	return true;
}

bool (*VolumeLabelHandler)(char const * root, char * label, unsigned size, unsigned * lastError) = nullptr;

bool Volume_Label(char const * root, char * label, unsigned size, unsigned * lastError)
{
	if (VolumeLabelHandler != nullptr) {
		return VolumeLabelHandler(root, label, size, lastError);
	}
#ifdef _WIN32
	if (::GetVolumeInformationA(root, label, size, nullptr, nullptr, nullptr, nullptr, 0)) { // 0x7E121C
		return true;
	}
	if (lastError != nullptr) {
		*lastError = ::GetLastError(); // 0x7E1200
	}
	return false;
#else
	if (lastError != nullptr) {
		*lastError = 3; // ERROR_PATH_NOT_FOUND
	}
	return false;
#endif
}

} // namespace Platform
