#include "runtime/shastraw.h"

// gamemd 0x69E9F0 SHAStraw::Get(void *, int) (?)
int SHAStraw::Get(void * buffer, int length)
{
	if (buffer == nullptr || length < 1) {
		return 0;
	}
	int const got = Straw::Get(buffer, length); // 0x6C98E0
	if (!IsDisabled) {             // +0x0C
		SHA.Hash(buffer, got); // 0x69D960 on +0x10
	}
	return got;
}

// gamemd 0x69EA30 SHAStraw::Result(void *) (?)
int SHAStraw::Result(void * result)
{
	return SHA.Result(result); // 0x69D9E0 on +0x10
}
