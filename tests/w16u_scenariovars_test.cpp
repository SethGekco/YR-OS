// ScenarioClass's variables by name and the map's [VariableNames] and
// [Waypoints] (wave 16b, upper range), on the wave 10a world. Expected
// values by hand from the disassembly of 0x6896C0, 0x689960, 0x689B20 and
// 0x68BDC0. No tag is listed, so the change notices reach nobody; the
// changed flag shows them.
// VERIFIES 0x6896C0
// VERIFIES 0x689960
// VERIFIES 0x689B20
// VERIFIES 0x68BDC0
#include "w10a_world.h"

#include "ini/iniclass.h"
#include "runtime/fixes.h"

#include <cstring>

using namespace W10a;

namespace {

void Name(ScenarioVariable & variable, char const * name)
{
	std::memset(variable.Name, 0, sizeof variable.Name);
	std::strcpy(variable.Name, name);
}

} // namespace

int main()
{
	World * const world = new World; // never freed, as the other tests on this world
	ScenarioClass & s = world->Scenario;

	// Globals by name.
	Name(s.GlobalVariables[3], "Alpha");
	Name(s.GlobalVariables[5], "Dup");
	Name(s.GlobalVariables[7], "Dup");
	s.VariablesChanged = false;
	Check("global: the old value answered", !s.SetGlobalVariableByName("Alpha", true));
	Check("global: set and flagged", s.GlobalVariables[3].Value && s.VariablesChanged);
	s.VariablesChanged = false;
	Check("global: no change answers the value", s.SetGlobalVariableByName("Alpha", true) && !s.VariablesChanged);
	Check("global: case counts, unknown answers true", s.SetGlobalVariableByName("alpha", false)
		&& s.GlobalVariables[3].Value && !s.VariablesChanged);
	s.SetGlobalVariableByName("Dup", true);
	Check("global: the first of two names", s.GlobalVariables[5].Value && !s.GlobalVariables[7].Value);
	Check("global: cleared again", s.SetGlobalVariableByName("Alpha", false) && !s.GlobalVariables[3].Value);

	// Locals by name (the last of the hundred too).
	Name(s.LocalVariables[99], "Omega");
	s.VariablesChanged = false;
	Check("local: the old value answered", !s.SetLocalVariableByName("Omega", true));
	Check("local: set and flagged", s.LocalVariables[99].Value && s.VariablesChanged);
	Check("local: unknown answers true", s.SetLocalVariableByName("Nobody", false));
	Check("local: a global's name is not a local's", s.SetLocalVariableByName("Alpha", true)
		&& !s.GlobalVariables[3].Value);

	// [VariableNames].
	Name(s.LocalVariables[50], "Old");
	s.LocalVariables[5].Value = true;
	s.LocalVariables[0].Value = false;
	s.LocalVariables[7].Value = true;
	INIClass ini;
	ini.WriteString("VariableNames", "0", "Gate Open,1");
	ini.WriteString("VariableNames", "5", "Bridge");
	ini.WriteString("VariableNames", "99", "Last,0");
	if constexpr (Fixes::Enabled) {
		// The executable writes these two past the array and reads the
		// empty one's name through null (a fault).
		ini.WriteString("VariableNames", "100", "Over,1");
		ini.WriteString("VariableNames", "-1", "Negative,1");
		ini.WriteString("VariableNames", "7", "");
	}
	ini.WriteString("VariableNames", "8", "ThisNameIsWayTooLongForTheFortyByteFieldXYZ,1");
	Check("names: true", s.ReadVariableNames(ini));
	Check("names: emptied first", s.LocalVariables[50].Name[0] == '\0' && s.LocalVariables[1].Name[0] == '\0');
	Check("names: name and value", std::strcmp(s.LocalVariables[0].Name, "Gate Open") == 0 && s.LocalVariables[0].Value);
	Check("names: no value field keeps the value", std::strcmp(s.LocalVariables[5].Name, "Bridge") == 0
		&& s.LocalVariables[5].Value);
	Check("names: 0 is false", std::strcmp(s.LocalVariables[99].Name, "Last") == 0 && !s.LocalVariables[99].Value);
	if constexpr (Fixes::Enabled) {
		Check("names: an empty value, an empty name (fix)", s.LocalVariables[7].Name[0] == '\0' && s.LocalVariables[7].Value);
		Check("names: cut to 39 characters (fix)", std::strlen(s.LocalVariables[8].Name) == 39
			&& std::strncmp(s.LocalVariables[8].Name, "ThisNameIsWayTooLongForTheFortyByteFiel", 39) == 0
			&& s.LocalVariables[8].Value);
		Check("names: 100 and -1 skipped (fix), the globals untouched", std::strcmp(s.GlobalVariables[3].Name, "Alpha") == 0);
	} else {
		// The executable's strcpy: the 43 characters run over the value
		// ('X', then the flag's 1) and into the next entry's name ("YZ").
		Check("names: a long name runs over the value and the next entry",
			std::strncmp(s.LocalVariables[8].Name, "ThisNameIsWayTooLongForTheFortyByteField", 40) == 0
			&& s.LocalVariables[8].Value && std::strcmp(s.LocalVariables[9].Name, "YZ") == 0);
	}
	// Only the first hundred keys: a hundred-and-first ("003") is not read.
	INIClass many;
	for (int i = 0; i < 100; ++i) {
		char key[8];
		char value[16];
		std::snprintf(key, sizeof key, "%d", i);
		std::snprintf(value, sizeof value, "V%d", i);
		many.WriteString("VariableNames", key, value);
	}
	many.WriteString("VariableNames", "003", "Late,1");
	s.ReadVariableNames(many);
	Check("names: a hundred keys at most", std::strcmp(s.LocalVariables[3].Name, "V3") == 0
		&& std::strcmp(s.LocalVariables[99].Name, "V99") == 0);

	// [Waypoints].
	s.Waypoints[3] = CellStruct{1, 1};
	world->At(5, 5).Flags = 0;
	world->At(3, 12).Flags = 0x10;
	world->At(8, 8).Flags = 0;
	INIClass points;
	points.WriteString("Waypoints", "0", "5005");
	points.WriteString("Waypoints", "1", "0");
	points.WriteString("Waypoints", "2", "12003");
	points.WriteString("Waypoints", "701", "8008");
	s.ReadWaypoints(points);
	Check("waypoint 0 at (5, 5)", s.Waypoints[0].X == 5 && s.Waypoints[0].Y == 5);
	Check("waypoint 2 at (3, 12)", s.Waypoints[2].X == 3 && s.Waypoints[2].Y == 12);
	Check("waypoint 701 at (8, 8)", s.Waypoints[701].X == 8 && s.Waypoints[701].Y == 8);
	Check("0 and missing keys: the no-waypoint cell", s.Waypoints[1].X == UndefinedWaypointCell.X
		&& s.Waypoints[1].Y == UndefinedWaypointCell.Y && s.Waypoints[3].X == UndefinedWaypointCell.X
		&& s.Waypoints[3].Y == UndefinedWaypointCell.Y);
	Check("the cells flagged 4", (world->At(5, 5).Flags & 4) != 0 && world->At(3, 12).Flags == 0x14
		&& (world->At(8, 8).Flags & 4) != 0);
	Check("other cells not flagged", (world->At(6, 6).Flags & 4) == 0);

	if (failures == 0) {
		std::printf("w16u_scenariovars_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
