#include "team/quarry.h"

#include "platform/stricmp.h"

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

// The executable's table at 0x7F0248 ("Infantry" shares the text at
// 0x8173D0 with other code).
char const * const QuarryNames[12] = { // 0x7F0248
	"N/A", "Anything", "Buildings - any", "Harvesters", "Infantry", "Vehicles - any",
	"Factories", "Base Defenses", "Base Threats", "Power Facilities", "Occupiable Buildings Only",
	"Tech Buildings Only",
};

// gamemd 0x645B60 QuarryFromName(char const *) (?)
// (?) no caller in the executable.
int QuarryFromName(char const * name)
{
	for (int i = 0; i < 12; ++i) {
		if (Platform_Stricmp(name, QuarryNames[i]) == 0) { // 0x7C8D20
			return i;
		}
	}
	return 0;
}

// gamemd 0x645BA0 QuarryToName(int) (?)
char const * QuarryToName(int quarry)
{
	return QuarryNames[quarry]; // 0x7F0248, unchecked
}
