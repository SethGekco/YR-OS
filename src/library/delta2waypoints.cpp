// Library Delta 2 (Phobos 0.2 to 0.2.2.2): waypoints 702 to 2147483647
// (gamemd: 0 to 701), kept beside ScenarioClass::Waypoints; delta2.h.

#include "library/delta2.h"

#include "cell/cellclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "map/mapclass.h"

#include <climits>
#include <cstdio>
#include <cstdlib>
#include <unordered_map>

namespace Library {
namespace Delta2 {

namespace {

constexpr int GamemdWaypoints = 702; // ScenarioClass::WaypointCount

std::unordered_map<int, CellStruct> Far; // the defined waypoints past 701

char NameBuffer[8]; // seven letters name 2147483647

bool Is_Far(int index)
{
	return In_Series() && index >= GamemdWaypoints;
}

} // namespace

bool Far_Waypoint(int index, CellStruct * cell)
{
	if (!Is_Far(index)) {
		return false;
	}
	auto const found = Far.find(index);
	*cell = found != Far.end() ? found->second : CellStruct{0, 0};
	return true;
}

int Far_Defined(int index)
{
	if (!Is_Far(index)) {
		return -1;
	}
	return Far.count(index) != 0 ? 1 : 0;
}

bool Set_Far_Waypoint(int index, CellStruct const & cell)
{
	if (!Is_Far(index)) {
		return false;
	}
	if (cell.X == 0 && cell.Y == 0) {
		Far.erase(index); // the undefined cell
	} else {
		Far[index] = cell;
	}
	return true;
}

bool Clear_Far_Waypoint(int index)
{
	if (!Is_Far(index)) {
		return false;
	}
	Far.erase(index);
	return true;
}

void Clear_Far_Waypoints()
{
	Far.clear();
}

void Read_Far_Waypoints(INIClass & ini)
{
	Far.clear();
	if (!In_Series()) {
		return;
	}
	int const keys = ini.GetKeyCount("Waypoints");
	for (int key = 0; key < keys; ++key) {
		char const * const name = ini.GetKeyName("Waypoints", key);
		if (name == nullptr) {
			continue;
		}
		char * end = nullptr;
		long long const index = std::strtoll(name, &end, 10);
		if (end == name || *end != '\0' || index < GamemdWaypoints || index > INT_MAX) {
			continue;
		}
		// The number is y * 1000 + x, as gamemd's.
		int const value = ini.ReadInteger("Waypoints", name, 0);
		if (value == 0) {
			continue;
		}
		CellStruct const cell{static_cast<short>(value % 1000), static_cast<short>(value / 1000)};
		Far[static_cast<int>(index)] = cell;
		MapClass::Instance.GetCellAt(cell)->Flags |= 4; // the cell holds a waypoint (gamemd's)
	}
}

void Write_Far_Waypoints(INIClass & ini)
{
	if (!In_Series()) {
		return;
	}
	for (auto const & entry : Far) {
		char key[16];
		std::snprintf(key, sizeof key, "%d", entry.first);
		ini.WriteInteger("Waypoints", key, entry.second.X + entry.second.Y * 1000, 0);
	}
}

// Letters as gamemd's past ZZ: A to Z, AA to ZZ, then AAA (702) on, each
// letter a digit of 1 to 26.
char const * Far_Waypoint_Name(int index)
{
	if (!Is_Far(index)) {
		return nullptr;
	}
	char reversed[8];
	int length = 0;
	long long rest = static_cast<long long>(index) + 1;
	while (rest > 0 && length < 7) {
		long long const digit = (rest - 1) % 26;
		reversed[length++] = static_cast<char>('A' + digit);
		rest = (rest - 1) / 26;
	}
	for (int i = 0; i < length; ++i) {
		NameBuffer[i] = reversed[length - 1 - i];
	}
	NameBuffer[length] = '\0';
	return NameBuffer;
}

int Far_Waypoint_Index(char const * name)
{
	if (!In_Series() || name == nullptr) {
		return -1;
	}
	int letters = 0;
	long long value = 0;
	for (char const * c = name; *c != '\0'; ++c) {
		char const upper = *c >= 'a' && *c <= 'z' ? static_cast<char>(*c - 'a' + 'A') : *c;
		if (upper < 'A' || upper > 'Z') {
			break;
		}
		value = value * 26 + (upper - 'A' + 1);
		if (value - 1 > INT_MAX) {
			return -1;
		}
		++letters;
	}
	// One or two letters: gamemd's own reading.
	return letters < 3 ? -1 : static_cast<int>(value - 1);
}

CellClass * Waypoint_Cell(int index, CellStruct const * waypoints)
{
	CellStruct far{};
	return MapClass::Instance.GetCellAt(Far_Waypoint(index, &far) ? far : waypoints[index]);
}

int Far_Waypoint_Count()
{
	return static_cast<int>(Far.size());
}

} // namespace Delta2
} // namespace Library
