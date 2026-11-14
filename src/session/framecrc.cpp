#include "session/framecrc.h"

// gamemd 0x64DE80 Game::Add_CRC(unsigned *, int) (?)
void Game::Add_CRC(unsigned * crc, int value)
{
	unsigned const old = *crc;
	// shr 31, then lea (eax, esi*2): the top bit comes round to the bottom.
	*crc = (old >> 31) + old * 2u + static_cast<unsigned>(value);
}
