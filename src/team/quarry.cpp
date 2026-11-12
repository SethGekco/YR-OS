#include "team/quarry.h"

// gamemd 0x645BB0 QuarryToThreat(int) (?)
unsigned QuarryToThreat(int quarry)
{
	switch (quarry) {
	case 2:
		return 0x20;
	case 3:
		return 0x40;
	case 4:
		return 0x8;
	case 5:
		return 0x10;
	case 6:
		return 0x1000;
	case 7:
		return 0x2000;
	case 9:
		return 0x800;
	case 10:
		return 0x8000;
	case 11:
		return 0x10000;
	default:
		return 0;
	}
}
