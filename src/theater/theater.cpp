#include "theater/theater.h"

#include "platform/stricmp.h"

// The IDs are the executable's strings at 0x7E1B78 + 0x70 * n; the other
// fields are zero until converted.
Theater const Theater::Array[6] = {
	{"TEMPERATE", "", "", "", "", "", "", "", 0.0f, 0.0f, 0.0f, 0.0f, 0, 0},
	{"SNOW", "", "", "", "", "", "", "", 0.0f, 0.0f, 0.0f, 0.0f, 0, 0},
	{"URBAN", "", "", "", "", "", "", "", 0.0f, 0.0f, 0.0f, 0.0f, 0, 0},
	{"DESERT", "", "", "", "", "", "", "", 0.0f, 0.0f, 0.0f, 0.0f, 0, 0},
	{"NEWURBAN", "", "", "", "", "", "", "", 0.0f, 0.0f, 0.0f, 0.0f, 0, 0},
	{"LUNAR", "", "", "", "", "", "", "", 0.0f, 0.0f, 0.0f, 0.0f, 0, 0},
};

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
