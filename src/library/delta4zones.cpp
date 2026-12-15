// Library Delta 4 (Phobos 0.4): the map-zone check of a map-wide target
// search (docs/LIBRARIES.md "Delta 4", "TechnoType target evaluation map
// zone check behaviour customization" and "Phobos' attack scripts ask the
// target's map zone"); delta4.h.
//
// rulesmd.ini [TechnoType] TargetZoneScanType= same (gamemd's), any or
// inrange. gamemd's search without the range bit (TechnoClass::
// GreatestThreat, as team action 0 Attack Target Type asks it) drops a
// target in another movement zone than the searcher's (not an aircraft's or
// a building's); Zone_Allows keeps it for any, and for inrange when a weapon
// of the searcher reaches it (TechnoClass::IsCloseEnough with the weapon it
// would choose). Script_Zone_Allows: Delta 3's own attack and move actions
// (delta3scripts.cpp) make the same check from Delta 4 on the team's leader,
// unless it is an aircraft.

#include "library/delta4.h"

#include "foot/footclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "platform/stricmp.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta4 {

namespace {

enum ZoneScan : int
{
	ZoneSame = 0,
	ZoneAny = 1,
	ZoneInRange = 2,
};

std::unordered_map<TechnoTypeClass const *, int> zoneScans;

int Scan_Of(TechnoClass const * techno)
{
	if (zoneScans.empty() || techno == nullptr) {
		return ZoneSame;
	}
	auto const found = zoneScans.find(techno->GetTechnoType());
	return found != zoneScans.end() ? found->second : ZoneSame;
}

CellStruct Cell_Of(ObjectClass const * object)
{
	CoordStruct where{};
	object->GetCoords(&where);
	return CellStruct{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
}

} // namespace

void Read_Zone_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "TargetZoneScanType")) {
		return;
	}
	char value[0x20];
	ini->ReadString(type->ID, "TargetZoneScanType", "", value, sizeof(value));
	int scan = -1;
	if (Platform_Stricmp(value, "same") == 0) {
		scan = ZoneSame;
	} else if (Platform_Stricmp(value, "any") == 0) {
		scan = ZoneAny;
	} else if (Platform_Stricmp(value, "inrange") == 0) {
		scan = ZoneInRange;
	}
	if (scan == ZoneSame) {
		zoneScans.erase(type);
	} else if (scan > 0) {
		zoneScans[type] = scan;
	}
}

bool Zone_Allows(TechnoClass * techno, TechnoClass * target)
{
	if (!In_Series() || techno == nullptr || target == nullptr) {
		return false;
	}
	switch (Scan_Of(techno)) {
	case ZoneAny:
		return true;
	case ZoneInRange:
		return techno->IsCloseEnough(target, techno->SelectWeapon(target));
	default:
		return false;
	}
}

bool Script_Zone_Allows(FootClass * leader, TechnoClass * target)
{
	if (!In_Series() || leader == nullptr || target == nullptr || leader->WhatAmI() == AbstractType::Aircraft) {
		return true;
	}
	TechnoTypeClass const * const type = leader->GetTechnoType();
	if (type == nullptr) {
		return true;
	}
	MovementZone const movement = static_cast<MovementZone>(type->MovementZone);
	// As gamemd's search asks the searcher's zone (a bridge allowed).
	int const zone = MapClass::Instance.GetMovementZoneType(Cell_Of(leader), movement, true);
	if (MapClass::Instance.GetMovementZoneType(Cell_Of(target), movement, target->OnBridge) == zone) {
		return true;
	}
	return Zone_Allows(leader, target);
}

void Reset_Zone_Keys()
{
	zoneScans.clear();
}

} // namespace Delta4
} // namespace Library
