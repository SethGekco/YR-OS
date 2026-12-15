#include "scenario/scenarioclass.h"

#include "cell/cellclass.h"
#include "ini/iniclass.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "runtime/fixes.h"
#include "trigger/tagclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

// The index of the variable whose name is `name` (strcmp, case counts)
// among `count`, or -1.
int Find_Variable(ScenarioVariable const * variables, int count, char const * name)
{
	for (int i = 0; i < count; ++i) {
		if (std::strcmp(name, variables[i].Name) == 0) {
			return i;
		}
	}
	return -1;
}

} // namespace

// gamemd 0x6896C0 ScenarioClass::SetGlobalVariableByName(char const *, bool) (?)
bool ScenarioClass::SetGlobalVariableByName(char const * name, bool value)
{
	int const index = Find_Variable(GlobalVariables, GlobalVariableCount, name); // +0x1C88, 0x29 apart
	if (index == -1) {
		return true; // quirk kept: an unknown name answers true
	}
	bool const previous = GlobalVariables[index].Value; // +0x1CB0
	if (previous != value) {
		GlobalVariables[index].Value = value;
		VariablesChanged = true;                // +0x34AA
		TagClass::NotifyGlobalChanged(index);   // 0x6E57F0
	}
	return previous;
}

// gamemd 0x689960 ScenarioClass::SetLocalVariableByName(char const *, bool) (?)
bool ScenarioClass::SetLocalVariableByName(char const * name, bool value)
{
	int const index = Find_Variable(LocalVariables, LocalVariableCount, name); // +0x248A
	if (index == -1) {
		return true; // quirk kept
	}
	bool const previous = LocalVariables[index].Value; // +0x24B2
	if (previous != value) {
		LocalVariables[index].Value = value;
		VariablesChanged = true;
		TagClass::NotifyLocalChanged(index);    // 0x6E5820
	}
	return previous;
}

// gamemd 0x689B20 ScenarioClass::ReadVariableNames(INIClass &) (?)
bool ScenarioClass::ReadVariableNames(INIClass & ini)
{
	for (ScenarioVariable & variable : LocalVariables) {
		variable.Name[0] = '\0'; // +0x248A
	}
	char const * const section = "VariableNames"; // 0x83D824
	int const count = ini.GetKeyCount(section) < LocalVariableCount ? ini.GetKeyCount(section) : LocalVariableCount; // 0x526960
	for (int i = 0; i < count; ++i) {
		char const * const key = ini.GetKeyName(section, i); // 0x526CC0
		int const index = std::atoi(key); // 0x7C9BFD
		char value[0x80];
		ini.ReadString(section, key, nullptr, value, sizeof value); // 0x528A10
		char const * name = std::strtok(value, ","); // 0x7C9CC2; 0x817F70
		// As in the original: the array is indexed with the key's number
		// unchecked, the name copied with strcpy (a name of 40 bytes or
		// more runs over the value and the next entries) and the length of
		// a missing name (an empty value) taken through a null pointer.
		ScenarioVariable * const variables = LocalVariables; // +0x248A
		if constexpr (Fixes::Enabled) {
			// FIX LocalVariableNameGuards: the executable writes the entry
			// of a key outside 0 .. 99 past the local variables, copies a
			// name of 40 bytes or more over the value and the next entries
			// and reads a missing name through null (a fault); this skips
			// the entry, cuts the name to 39 characters and takes a missing
			// one as empty.
			if (index < 0 || index >= LocalVariableCount) {
				continue;
			}
			if (name == nullptr) {
				name = "";
			}
			std::strncpy(variables[index].Name, name, sizeof variables[index].Name - 1);
			variables[index].Name[sizeof variables[index].Name - 1] = '\0';
		} else {
			std::strcpy(variables[index].Name, name); // repne scasb, rep movs: unchecked
		}
		char const * const flag = std::strtok(nullptr, ",");
		if (flag != nullptr) {
			variables[index].Value = std::atoi(flag) != 0; // +0x24B2
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta3 unlimited variables (Phobos 0.3): every key, the
		// first value a number.
		Library::Delta3::Read_Variable_Names(&ini, false);
	}
	return true;
}

// gamemd 0x689880 ScenarioClass::ReadGlobalVariableNames(INIClass &) (?)
bool ScenarioClass::ReadGlobalVariableNames(INIClass & ini)
{
	char const * const section = "VariableNames"; // 0x83D824
	// The key count is asked twice when it is below 50.
	int const count = ini.GetKeyCount(section) < GlobalVariableCount ? ini.GetKeyCount(section) : GlobalVariableCount; // 0x526960
	for (int i = 0; i < count; ++i) {
		char const * const key = ini.GetKeyName(section, i); // 0x526CC0
		int const index = std::atoi(key);                    // 0x7C9BFD
		if constexpr (Fixes::Enabled) {
			// FIX ScenarioVariableIndex: the executable writes the name of a
			// key outside 0 .. 49 past the global variables (into the
			// scenario's fields after them); this passes the key over.
			if (index < 0 || index >= GlobalVariableCount) {
				continue;
			}
		}
		ini.ReadString(section, key, nullptr, GlobalVariables[index].Name, 0x28); // +0x1C88; 0x528A10
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta3 unlimited variables (Phobos 0.3): every key.
		Library::Delta3::Read_Variable_Names(&ini, true);
	}
	return true;
}

// gamemd 0x68BE90 ScenarioClass::WriteWaypoints(INIClass &) (?)
void ScenarioClass::WriteWaypoints(INIClass & ini)
{
	char const * const section = "Waypoints"; // through the pointer at 0x7F0E60
	ini.Clear(section, nullptr);              // 0x5257C0
	for (int i = 0; i < WaypointCount; ++i) {
		CellStruct const & waypoint = Waypoints[i]; // +0x632
		if (waypoint.X == UndefinedWaypointCell.X && waypoint.Y == UndefinedWaypointCell.Y) { // 0xB05458
			continue;
		}
		char key[32];
		std::snprintf(key, sizeof key, "%d", i); // wsprintfA (0x7E14B0); 0x817F6C
		ini.WriteInteger(section, key, waypoint.X + waypoint.Y * 1000, 0); // 0x5275C0
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta2 waypoints past 701 (Phobos 0.2).
		Library::Delta2::Write_Far_Waypoints(ini);
	}
}

// gamemd 0x68BDC0 ScenarioClass::ReadWaypoints(INIClass &) (?)
void ScenarioClass::ReadWaypoints(INIClass & ini)
{
	for (int i = 0; i < WaypointCount; ++i) {
		char key[20];
		std::snprintf(key, sizeof key, "%d", i); // wsprintfA (0x7E14B0); 0x817F6C
		int const value = ini.ReadInteger("Waypoints", key, 0); // 0x5276D0; 0x82DB0C
		CellStruct & waypoint = Waypoints[i]; // +0x632
		if (value == 0) {
			waypoint = UndefinedWaypointCell; // 0xB05458
		} else {
			// The number is y * 1000 + x.
			waypoint.X = static_cast<short>(value % 1000);
			waypoint.Y = static_cast<short>(value / 1000);
		}
		if (waypoint.X != UndefinedWaypointCell.X || waypoint.Y != UndefinedWaypointCell.Y) {
			CellClass * const cell = MapClass::Instance.GetCellAt(waypoint); // 0x87F7E8; 0x5657A0
			cell->Flags |= 4; // +0x140 (?) the cell holds a waypoint
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta2 waypoints past 701 (Phobos 0.2).
		Library::Delta2::Read_Far_Waypoints(ini);
	}
}

// gamemd 0x689790 ScenarioClass::GetGlobalVariableByName(char const *, bool *) const (?)
bool ScenarioClass::GetGlobalVariableByName(char const * name, bool * value) const
{
	int const index = Find_Variable(GlobalVariables, GlobalVariableCount, name); // +0x1C88, 0x29 apart
	// GetGlobalVariable's range check in line (always passed by a found
	// index).
	if (index == -1 || index < 0 || index >= GlobalVariableCount) {
		return false;
	}
	*value = GlobalVariables[index].Value; // +0x1CB0
	return true;
}

// gamemd 0x689820 ScenarioClass::FindGlobalVariable(char const *) const (?)
int ScenarioClass::FindGlobalVariable(char const * name) const
{
	return Find_Variable(GlobalVariables, GlobalVariableCount, name); // +0x1C88
}

// gamemd 0x689A30 ScenarioClass::GetLocalVariableByName(char const *, bool *) const (?)
bool ScenarioClass::GetLocalVariableByName(char const * name, bool * value) const
{
	int const index = Find_Variable(LocalVariables, LocalVariableCount, name); // +0x248A
	if (index == -1 || index < 0 || index >= LocalVariableCount) {
		return false;
	}
	*value = LocalVariables[index].Value; // +0x24B2
	return true;
}

// gamemd 0x689AC0 ScenarioClass::FindLocalVariable(char const *) const (?)
int ScenarioClass::FindLocalVariable(char const * name) const
{
	return Find_Variable(LocalVariables, LocalVariableCount, name); // +0x248A
}

// gamemd 0x689C60 ScenarioClass::WriteVariableNames(INIClass &) (?)
bool ScenarioClass::WriteVariableNames(INIClass & ini)
{
	char const * const section = "VariableNames"; // through the pointer at 0x7F0E48 (0x83D824)
	ini.Clear(section, nullptr); // 0x5257C0
	for (int i = 0; i < LocalVariableCount; ++i) {
		ScenarioVariable const & variable = LocalVariables[i]; // +0x248A
		if (variable.Name[0] == '\0') {
			continue;
		}
		char key[12];
		char value[0x80];
		// wsprintfA (0x7E14B0): "%d" (0x817F6C), "%s,%d" (0x83DE1C). The
		// name is read up to its terminator, as %s does.
		std::snprintf(key, sizeof key, "%d", i);
		std::snprintf(value, sizeof value, "%s,%d", variable.Name, variable.Value ? 1 : 0); // +0x24B2
		ini.WriteString(section, key, value); // 0x528660
	}
	return true;
}

// gamemd 0x689CF0 ScenarioClass::CountLocalVariables() const (?)
int ScenarioClass::CountLocalVariables() const
{
	int count = 0;
	for (ScenarioVariable const & variable : LocalVariables) { // +0x248A
		if (variable.Name[0] != '\0') {
			++count;
		}
	}
	return count;
}

// gamemd 0x689D10 ScenarioClass::FirstFreeLocalVariable() const (?)
int ScenarioClass::FirstFreeLocalVariable() const
{
	for (int i = 0; i < LocalVariableCount; ++i) {
		if (LocalVariables[i].Name[0] == '\0') { // +0x248A
			return i;
		}
	}
	return -1;
}
