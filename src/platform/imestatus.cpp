// The input method candidate and open status shim (platform/imestatus.h).

#include "platform/imestatus.h"

namespace Platform {

unsigned (*ImeCandidateListHandler)(void * context, unsigned index, void * list, unsigned size) = nullptr;
int (*ImeOpenStatusHandler)(void * context, int open) = nullptr;

unsigned Ime_Get_Candidate_List(void * context, unsigned index, void * list, unsigned size)
{
	return ImeCandidateListHandler != nullptr ? ImeCandidateListHandler(context, index, list, size) : 0;
}

int Ime_Set_Open_Status(void * context, int open)
{
	return ImeOpenStatusHandler != nullptr ? ImeOpenStatusHandler(context, open) : 0;
}

} // namespace Platform
