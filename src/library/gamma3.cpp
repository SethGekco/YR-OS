#include "library/gamma3.h"

#include "building/buildingclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "runtime/debuglog.h"
#include "super/superweapontypeclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <string>
#include <unordered_map>

// Not game functions: library Gamma 3, Ares 0.3; gamma3.h.

namespace Library {
namespace Gamma3 {

namespace {

// Gattling.Cycle= by the type's ID, upper case.
std::unordered_map<std::string, bool> Cycle;

std::string Upper(char const * text)
{
	std::string out = text != nullptr ? text : "";
	for (char & c : out) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return out;
}

} // namespace

bool In_Series()
{
	return Gamma_Series() >= 3;
}

bool Deploy_Refused(UnitClass const * unit)
{
	return In_Series() && unit != nullptr && unit->IsWarpingIn();
}

bool Keeps_Last_Passenger(UnitClass const * unit, bool keep)
{
	if (!In_Series() || unit == nullptr || unit->Type == nullptr) {
		return keep;
	}
	return keep && unit->Type->Gunner;
}

bool Draw_Crew(BuildingClass const * building, InfantryTypeClass ** type)
{
	if (!In_Series() || building == nullptr || type == nullptr) {
		return false;
	}
	*type = nullptr;
	for (int draw = 0; draw < Crew_Draws; ++draw) {
		InfantryTypeClass * const crew = building->GetCrew(); // slot 195
		if (crew == nullptr || !crew->Engineer) {
			*type = crew;
			break;
		}
	}
	return true;
}

bool Survivor_Print_Skipped(InfantryClass const * soldier)
{
	return In_Series() && soldier == nullptr;
}

bool Snow_Keeps_Rad_Color()
{
	return In_Series();
}

void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini)
{
	Read_Missile_Keys(type, ini);
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "Gattling.Cycle")) {
		return;
	}
	std::string const id = Upper(type->ID);
	auto const found = Cycle.find(id);
	bool const before = found != Cycle.end() && found->second;
	Cycle[id] = ini->ReadBool(type->ID, "Gattling.Cycle", before);
}

bool Gattling_Cycles(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr || !type->IsGattling) {
		return false;
	}
	auto const found = Cycle.find(Upper(type->ID));
	return found != Cycle.end() && found->second;
}

int Delivery_Frames(SuperWeaponTypeClass const * type, int fallback)
{
	return In_Series() ? Gamma2::Deferment(type, fallback) : fallback;
}

bool Radar_Aim_Refused(int index)
{
	if (!In_Series() || index < 0 || index >= SuperWeaponTypeClass::ArrayCount) {
		return false;
	}
	return Gamma1::Cursor_Mini_Frame_Off(SuperWeaponTypeClass::ArrayItems[index]);
}

void Note_Bad_Triple(char const * section, char const * key, char const * value)
{
	if (!In_Series()) {
		return;
	}
	Debug::Log("[%s]%s=%s: three comma-separated numbers expected, the value not taken\n",
		section != nullptr ? section : "", key != nullptr ? key : "", value != nullptr ? value : "");
}

void Reset()
{
	Cycle.clear();
	Reset_Fps();
	Reset_Missiles();
	Reset_Observer();
	Reset_Sidebar();
}

} // namespace Gamma3
} // namespace Library
