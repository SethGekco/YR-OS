// The input method candidate and open status shim (platform/imestatus.h).

#include "platform/imestatus.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#include <imm.h>
#endif

namespace Platform {

unsigned (*ImeCandidateListHandler)(void * context, unsigned index, void * list, unsigned size) = nullptr;
int (*ImeOpenStatusHandler)(void * context, int open) = nullptr;

unsigned Ime_Get_Candidate_List(void * context, unsigned index, void * list, unsigned size)
{
	if (ImeCandidateListHandler != nullptr) {
		return ImeCandidateListHandler(context, index, list, size);
	}
#ifdef _WIN32
	return ::ImmGetCandidateListA(reinterpret_cast<HIMC>(context), index, static_cast<CANDIDATELIST *>(list), size); // 0x7C8A2E
#else
	return 0;
#endif
}

int Ime_Set_Open_Status(void * context, int open)
{
	if (ImeOpenStatusHandler != nullptr) {
		return ImeOpenStatusHandler(context, open);
	}
#ifdef _WIN32
	return ::ImmSetOpenStatus(reinterpret_cast<HIMC>(context), open); // 0x7C8A3A
#else
	return 0;
#endif
}

} // namespace Platform
