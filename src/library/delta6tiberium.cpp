// Library Delta 6 (Phobos 0.6): "Fixed Tiberium types not supporting
// overrides in map and game mode INIs"; delta6.h.
//
// The rules are read from rulesmd.ini, then from the game mode's INI and
// the map (RulesClass::Read_File for each). The type readers there load
// every type's section the file holds; the Tiberium reader
// (TiberiumClass::Read_All) loads only the kinds the file's own
// [Tiberiums] list names, so a map or game mode that changes [Riparius]
// without repeating the list changed nothing. From Delta 6 Read_All also
// loads each kind the file does not list from its section there, if it
// has one (with Ares's and Phobos's keys, as a listed one).

#include "library/delta6.h"

#include "ini/iniclass.h"
#include "library/delta3.h"
#include "library/gamma5.h"
#include "types/tiberiumclass.h"

#include <cstdlib>
#include <vector>

namespace Library {
namespace Delta6 {

void Read_Unlisted_Tiberiums(INIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	int const kinds = TiberiumClass::Array.Count;
	std::vector<bool> listed(static_cast<std::size_t>(kinds > 0 ? kinds : 0), false);
	char const * const section = "Tiberiums";
	int const count = ini->GetKeyCount(section);
	for (int i = 0; i < count; ++i) {
		char const * const key = ini->GetKeyName(section, i);
		char name[0x18];
		if (ini->ReadString(section, key, "", name, sizeof(name)) <= 0) {
			continue;
		}
		int const index = std::atoi(key);
		if (index >= 0 && index < kinds) {
			listed[static_cast<std::size_t>(index)] = true;
		}
	}
	for (int i = 0; i < kinds; ++i) {
		TiberiumClass * const tiberium = TiberiumClass::Array.Items[i];
		if (listed[static_cast<std::size_t>(i)] || tiberium == nullptr || ini->GetSection(tiberium->ID) == nullptr) {
			continue;
		}
		tiberium->LoadFromINI(ini);
		Gamma5::Read_Tiberium(tiberium, ini);
		Delta3::Read_Ore_Keys(tiberium, ini);
	}
}

} // namespace Delta6
} // namespace Library
