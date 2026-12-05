#include "runtime/crcpipe.h"

// gamemd 0x4A2030 CRCPipe::Put(void const *, int) (?)
int CRCPipe::Put(void const * source, int length)
{
	CRC(source, length);              // 0x4A1DE0 on +0x0C
	return Pipe::Put(source, length); // 0x631D10
}

// gamemd 0x4A2060 CRCPipe::Result() (?)
unsigned CRCPipe::Result()
{
	return CRC(); // Crc32_Words (0x4A1FB0) on the padded word when bytes are staged
}
