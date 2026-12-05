#include "game/keyfacing.h"

// gamemd 0x48DC20 Key_To_Facing(KeyNumType) (?)
int Key_To_Facing(unsigned key)
{
	// The jump table at 0x48DC64 (eight entries, 0x21 .. 0x28).
	switch (key & 0xFFFFF8FFu) {
	case 0x21:
		return 1;
	case 0x22:
		return 3;
	case 0x23:
		return 5;
	case 0x24:
		return 7;
	case 0x25:
		return 6;
	case 0x26:
		return 0;
	case 0x27:
		return 2;
	case 0x28:
		return 4;
	default:
		return -1;
	}
}
