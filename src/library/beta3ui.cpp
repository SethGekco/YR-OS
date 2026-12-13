#include "library/beta3.h"

#include "convert/colorscheme.h"
#include "ini/iniclass.h"
#include "library/library.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

// Not game functions: library Beta 3's new sides' load colours and voices
// (NPatch_Docs_Adding_a_new_Side.htm, NPatch_Docs_LoadColors.htm);
// beta3.h.

namespace Library {
namespace Beta3 {

namespace {

// An evamd.ini line's SideName= and the file each new side hears.
struct EvaKeys
{
	std::string Line;
	char Names[MaxSides - 3][0x20];
};
std::vector<EvaKeys> Evas;

char const NoVoice[1] = "";

} // namespace

bool New_Side(int side)
{
	return In_Series() && side >= 3 && side < MaxSides;
}

ColorScheme * Load_Scheme(int side)
{
	if (!New_Side(side)) {
		return nullptr;
	}
	char name[0x10];
	std::snprintf(name, sizeof(name), "S%02dLoad", side);
	return ColorScheme::Find(name, 1);
}

void Read_Eva(char const * line, INIClass * ini)
{
	char value[0x20];
	if (line == nullptr || ini->ReadString(line, "SideName", "", value, sizeof(value)) == 0) {
		return;
	}
	EvaKeys * keys = nullptr;
	for (EvaKeys & each : Evas) {
		if (each.Line == line) {
			keys = &each;
		}
	}
	if (keys == nullptr) {
		Evas.emplace_back();
		keys = &Evas.back();
		keys->Line = line;
	}
	// Eight characters, as the line's other names.
	value[8] = '\0';
	for (int side = 3; side < MaxSides; ++side) {
		std::snprintf(keys->Names[side - 3], sizeof(keys->Names[side - 3]), "s%02d%s", side, value);
	}
}

char const * Side_Eva(char const * line, int side)
{
	if (!New_Side(side) || line == nullptr) {
		return nullptr;
	}
	for (EvaKeys const & keys : Evas) {
		if (keys.Line == line) {
			return keys.Names[side - 3];
		}
	}
	// "If you didn't add EVA for side, you won't listen any EVA voices in
	// game at all."
	return NoVoice;
}

void Reset_Eva()
{
	Evas.clear();
}

} // namespace Beta3
} // namespace Library
