// Library Delta 6 (Phobos 0.5): whether an aircraft is a loaner (a cargo
// plane); delta6.h.
//
// [AircraftType] IsALoaner= (not given: gamemd's): the value TechnoClass's
// loaner flag (+0x3D4, Spawned here) takes when AircraftClass::Unlimbo
// works it out (gamemd: yes for an aircraft that is not Selectable= and
// Landable=, or one whose first weapon is a Camera=). A loaner is flown
// off the map once its job is done and is not the player's to command
// (the paradrop and spy planes).
//
// Before Delta 6 the key is not read and gamemd's rules hold.

#include "library/delta6.h"

#include "ini/iniclass.h"
#include "library/library.h"
#include "types/technotypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

std::unordered_map<TechnoTypeClass const *, bool> loaners; // IsALoaner= when given

} // namespace

void Read_Loaner_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "IsALoaner")) {
		return;
	}
	auto const found = loaners.find(type);
	loaners[type] = ini->ReadBool(type->ID, "IsALoaner", found != loaners.end() && found->second);
}

bool Loaner(TechnoTypeClass const * type, bool gamemd)
{
	if (loaners.empty() || !In_Series() || type == nullptr) {
		return gamemd;
	}
	auto const found = loaners.find(type);
	return found != loaners.end() ? found->second : gamemd;
}

void Reset_Loaner()
{
	loaners.clear();
}

} // namespace Delta6
} // namespace Library
