// ScenarioClass's [Waypoints] writer and the global variables' names from
// [VariableNames] (wave 19b, upper range), on the wave 10a world. Expected
// values by hand from the disassembly of 0x68BE90 and 0x689880; the
// written section is read back through the converted INI code and, for
// the round trip, through ReadWaypoints (0x68BDC0, pinned in
// w16u_scenariovars_test).
// VERIFIES 0x68BE90
// VERIFIES 0x689880
#include "w10a_world.h"

#include "ini/iniclass.h"
#include "runtime/fixes.h"

#include <cstdio>
#include <cstring>
#include <string>

using namespace W10a;

namespace {

std::string Value(INIClass & ini, char const * section, char const * key)
{
	char buffer[64];
	ini.ReadString(section, key, "<none>", buffer, sizeof buffer);
	return buffer;
}

void Name(ScenarioVariable & variable, char const * name)
{
	std::memset(variable.Name, 0, sizeof variable.Name);
	std::strcpy(variable.Name, name);
}

void TestWrite(World & world)
{
	ScenarioClass & s = world.Scenario;
	for (CellStruct & waypoint : s.Waypoints) {
		waypoint = UndefinedWaypointCell;
	}
	s.Waypoints[0] = CellStruct{5, 5};
	s.Waypoints[2] = CellStruct{3, 12};
	s.Waypoints[701] = CellStruct{8, 8};
	s.Waypoints[9] = CellStruct{-2, 1}; // y * 1000 + x as it comes: 998

	INIClass ini;
	ini.WriteString("Waypoints", "1", "1001");    // a stale entry
	ini.WriteString("Waypoints", "Junk", "x");    // and another
	ini.WriteString("Other", "Kept", "yes");
	s.WriteWaypoints(ini);
	Check("write: the section emptied first", Value(ini, "Waypoints", "1") == "<none>"
		&& Value(ini, "Waypoints", "Junk") == "<none>");
	Check("write: the other sections kept", Value(ini, "Other", "Kept") == "yes");
	Check("write: four waypoints", ini.GetKeyCount("Waypoints") == 4);
	Check("write: y * 1000 + x", Value(ini, "Waypoints", "0") == "5005" && Value(ini, "Waypoints", "2") == "12003"
		&& Value(ini, "Waypoints", "701") == "8008" && Value(ini, "Waypoints", "9") == "998");
	Check("write: in waypoint order", std::strcmp(ini.GetKeyName("Waypoints", 0), "0") == 0
		&& std::strcmp(ini.GetKeyName("Waypoints", 1), "2") == 0 && std::strcmp(ini.GetKeyName("Waypoints", 2), "9") == 0
		&& std::strcmp(ini.GetKeyName("Waypoints", 3), "701") == 0);

	// Read back: the same waypoints (the one off the map aside).
	s.Waypoints[9] = UndefinedWaypointCell;
	ini.Clear("Waypoints", "9");
	CellStruct saved[ScenarioClass::WaypointCount];
	std::memcpy(saved, s.Waypoints, sizeof saved);
	for (CellStruct & waypoint : s.Waypoints) {
		waypoint = CellStruct{1, 1};
	}
	s.ReadWaypoints(ini);
	Check("round trip", std::memcmp(saved, s.Waypoints, sizeof saved) == 0);

	// No waypoints: an empty section, cleared.
	for (CellStruct & waypoint : s.Waypoints) {
		waypoint = UndefinedWaypointCell;
	}
	s.WriteWaypoints(ini);
	Check("none: nothing written", ini.GetKeyCount("Waypoints") == 0 && Value(ini, "Waypoints", "0") == "<none>");
	world.Reset();
}

void TestNames(World & world)
{
	ScenarioClass & s = world.Scenario;
	Name(s.GlobalVariables[0], "Old0");
	Name(s.GlobalVariables[3], "Old3");
	Name(s.GlobalVariables[49], "Old49");
	s.GlobalVariables[0].Value = true;
	s.LocalVariables[3].Name[0] = 'L';
	s.LocalVariables[3].Name[1] = '\0';

	INIClass ini;
	ini.WriteString("VariableNames", "0", "Gate Open,1");   // the whole value: no comma split
	ini.WriteString("VariableNames", "49", "Last");
	if constexpr (Fixes::Enabled) {
		// FIX ScenarioVariableIndex: the executable writes these past the
		// table, so only the fixed build is given them.
		ini.WriteString("VariableNames", "50", "Over");     // past the 50: skipped
		ini.WriteString("VariableNames", "-1", "Negative"); // skipped
	}
	ini.WriteString("VariableNames", "7", "ThisNameIsWayTooLongForTheFortyByteFieldXYZ");
	Check("names: true", s.ReadGlobalVariableNames(ini));
	Check("names: the value whole", std::strcmp(s.GlobalVariables[0].Name, "Gate Open,1") == 0);
	Check("names: the value left alone", s.GlobalVariables[0].Value);
	Check("names: the last one", std::strcmp(s.GlobalVariables[49].Name, "Last") == 0);
	Check("names: 39 characters", std::strcmp(s.GlobalVariables[7].Name, "ThisNameIsWayTooLongForTheFortyByteFiel") == 0);
	Check("names: an unlisted one kept", std::strcmp(s.GlobalVariables[3].Name, "Old3") == 0);
	Check("names: the locals untouched", std::strcmp(s.LocalVariables[3].Name, "L") == 0);

	// At most 50 keys are read: the 51st, though a good index, is not.
	INIClass many;
	for (int i = 0; i < 50; ++i) {
		char key[8];
		std::snprintf(key, sizeof key, "%d", 100 + i);
		many.WriteString("VariableNames", key, "Far");
	}
	many.WriteString("VariableNames", "3", "Late");
	Check("many: true", s.ReadGlobalVariableNames(many));
	Check("many: the 51st key unread", std::strcmp(s.GlobalVariables[3].Name, "Old3") == 0);

	// No section: nothing, true.
	INIClass none;
	Check("none: true", s.ReadGlobalVariableNames(none) && std::strcmp(s.GlobalVariables[49].Name, "Last") == 0);
}

} // namespace

int main()
{
	World * const world = new World; // never freed, as the other tests on this world
	TestWrite(*world);
	TestNames(*world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
