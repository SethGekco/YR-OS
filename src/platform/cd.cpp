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

} // namespace Platform
