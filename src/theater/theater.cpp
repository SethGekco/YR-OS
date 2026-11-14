#include "theater/theater.h"

#include "platform/stricmp.h"

// The bytes at 0x7E1B78 + 0x70 * n.
Theater const Theater::Array[6] = {
	{"TEMPERATE", "Name:Temperate", "TEMPERAT", "ISOTEMP", "ISOTEM", "TEM", "MMT", "T", 1.0f, 1.6f, 1.0, -1, 0},
	{"SNOW", "Name:Snow", "SNOW", "ISOSNOW", "ISOSNO", "SNO", "MMS", "A", 0.8f, 1.1f, 0.75, -1, 0},
	{"URBAN", "Name:Urban", "URBAN", "ISOURB", "ISOURB", "URB", "MMU", "U", 1.0f, 1.6f, 1.0, 0, 0},
	{"DESERT", "Name:Desert", "DESERT", "ISODES", "ISODES", "DES", "MMD", "D", 1.0f, 1.6f, 1.0, -1, 0},
	{"NEWURBAN", "Name:New Urban", "URBANN", "ISOUBN", "ISOUBN", "UBN", "MMT", "N", 1.0f, 1.6f, 1.0, -1, 0},
	{"LUNAR", "Name:Lunar", "LUNAR", "ISOLUN", "ISOLUN", "LUN", "MML", "L", 1.0f, 1.6f, 1.0, -1, 0},
};
static_assert(sizeof(Theater) == 0x70, "Theater is 0x70 bytes");

int Theater::LastTheater = -1; // 0x822CF8

// gamemd 0x48DBE0 Theater::FindIndex(char const *)
int Theater::FindIndex(char const * id)
{
	// The original walks the table from "TEMPERATE" to its end address
	// (0x7E1E18) and passes a null ID straight to _stricmp; null is
	// answered with -1 here.
	if (id != nullptr) {
		for (int i = 0; i < 6; ++i) {
			if (Platform_Stricmp(id, Array[i].ID) == 0) {
				return i;
			}
		}
	}
	return -1;
}
