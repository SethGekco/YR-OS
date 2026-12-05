#include "runtime/crcstraw.h"

// gamemd 0x4A20B0 CRCStraw::Get(void *, int) (?)
int CRCStraw::Get(void * buffer, int length)
{
	if (buffer == nullptr || length < 1) {
		return 0;
	}
	int const got = Straw::Get(buffer, length); // 0x6C98E0
	CRC(buffer, got);                           // 0x4A1DE0 on +0x0C
	return got;
}

// gamemd 0x4A20F0 CRCStraw::Result() (?)
unsigned CRCStraw::Result()
{
	return CRC(); // Crc32_Words (0x4A1FB0) on the padded word when bytes are staged
}
