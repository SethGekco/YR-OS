// Library Gamma 7 (Ares 0.9): the super weapon kinds' changes
// (new/superweapons/types): Type=HunterSeeker's SW.MaxCount= launches, a
// whole-map Type=PsychicReveal fired from its cameo, Type=SonarPulse's
// water as SW.RequiresTarget='s default; gamma7.h.

#include "library/gamma7.h"

#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "super/superweapontypeclass.h"

#include <unordered_map>

namespace Library {
namespace Gamma7 {

namespace {

int const PsychicRevealKind = 11; // gamemd's SuperWeaponType for Type=PsychicReveal

std::unordered_map<SuperWeaponTypeClass const *, int> Counts;  // SW.MaxCount= as given
std::unordered_map<SuperWeaponTypeClass const *, int> Actions; // a reveal's Action= before it was cleared

} // namespace

void Read_Hunter_Count(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "SW.MaxCount")) {
		return;
	}
	auto const found = Counts.find(type);
	Counts[type] = ini->ReadInteger(type->ID, "SW.MaxCount", found != Counts.end() ? found->second : 1);
}

int Hunter_Count(SuperWeaponTypeClass const * type)
{
	if (!In_Series()) {
		return 1;
	}
	auto const found = Counts.find(type);
	return found != Counts.end() ? found->second : 1;
}

bool Whole_Map_Reveal(SuperWeaponTypeClass const * type)
{
	return In_Series() && type != nullptr && type->Type == PsychicRevealKind && Gamma2::Range_Radius(type, 0.0) < 0.0;
}

void Reveal_Action(SuperWeaponTypeClass * type)
{
	if (type == nullptr) {
		return;
	}
	auto const found = Actions.find(type);
	if (Whole_Map_Reveal(type)) {
		if (found == Actions.end()) {
			Actions[type] = type->Action;
		}
		type->Action = 0; // fired from the cameo
	} else if (found != Actions.end()) {
		// Its range no longer the whole map (a map's keys): aimed again.
		if (type->Action == 0) {
			type->Action = found->second;
		}
		Actions.erase(found);
	}
}

bool Sonar_Water_Only(SuperWeaponTypeClass const * type)
{
	return !In_Series() || Gamma2::Required_Targets(type) == -1;
}

void Reset_Kinds()
{
	Counts.clear();
	Actions.clear();
}

} // namespace Gamma7
} // namespace Library
