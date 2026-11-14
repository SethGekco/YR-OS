#include "platform/cd.h"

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
	if (lastError != nullptr) {
		*lastError = 3; // ERROR_PATH_NOT_FOUND
	}
	return false;
}

} // namespace Platform
