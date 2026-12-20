// Library Delta 6 (Phobos 0.5): the harvester's scan after it unloads;
// delta6.h.
//
// [General] HarvesterScanAfterUnload= (no) and a VehicleType's own: yes,
// a harvester that has unloaded at its dock (UnitClass::UpdatePosition's
// NotifyUnloaded) scans for ore again before going back to the cell it
// left (the archive target, UnitClass's harvest mission and the dock's
// leaving): the nearest ore within Harvester.LongScan= ([General]
// TiberiumLongScan=), and when it is nearer than that cell, counted in
// the scan's rings (the larger of the two distances across), the
// harvester goes to it instead (modelled). Once per unload.

#include "library/delta6.h"

#include "abstract/abstractclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/gamma12.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdlib>
#include <unordered_map>
#include <unordered_set>

namespace Library {
namespace Delta6 {

namespace {

bool scanGeneral = false; // [General] HarvesterScanAfterUnload=
std::unordered_map<TechnoTypeClass const *, bool> scanTypes;
std::unordered_set<UnitClass const *> unloaded;

bool Scans(UnitClass const * unit)
{
	auto const found = scanTypes.find(unit->Type);
	return found != scanTypes.end() ? found->second : scanGeneral;
}

int Rings(CellStruct const & from, CellStruct const & to)
{
	int const across = std::abs(to.X - from.X);
	int const down = std::abs(to.Y - from.Y);
	return across > down ? across : down;
}

// Whether `ore` is fewer scan rings from `at` than `archive`.
bool Nearer_Ore(CellStruct const & at, CellStruct const & ore, CellStruct const & archive)
{
	return Rings(at, ore) < Rings(at, archive);
}

} // namespace

void Read_Harvest_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	scanGeneral = ini->ReadBool("General", "HarvesterScanAfterUnload", scanGeneral);
}

void Read_Harvest_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::UnitType
		|| !ini->Exists(type->ID, "HarvesterScanAfterUnload")) {
		return;
	}
	auto const found = scanTypes.find(type);
	scanTypes[type] = ini->ReadBool(type->ID, "HarvesterScanAfterUnload",
		found != scanTypes.end() ? found->second : scanGeneral);
}

void Note_Unloaded(UnitClass * unit)
{
	if (!In_Series() || unit == nullptr || !unit->Type->Harvester || !Scans(unit)) {
		return;
	}
	unloaded.insert(unit);
}

AbstractClass * Return_Target(UnitClass * unit, AbstractClass * archive)
{
	if (!In_Series() || unit == nullptr || archive == nullptr || unloaded.erase(unit) == 0) {
		return archive;
	}
	int const range = Gamma12::Long_Scan(unit, RulesClass::Instance->TiberiumLongScan / 256);
	CellStruct ore;
	unit->ScanForTiberium(&ore, range, 1); // slot 206
	if (ore.X == Jumpjet_NoCell.X && ore.Y == Jumpjet_NoCell.Y) {
		return archive;
	}
	CoordStruct buffer;
	CoordStruct const here = *unit->GetCoords(&buffer);
	CoordStruct const there = *archive->GetCoords(&buffer);
	CellStruct const at{static_cast<short>(here.X / 256), static_cast<short>(here.Y / 256)};
	CellStruct const left{static_cast<short>(there.X / 256), static_cast<short>(there.Y / 256)};
	if (!Nearer_Ore(at, ore, left)) {
		return archive;
	}
	return MapClass::Instance.GetCellAt(ore);
}

void Reset_Harvest()
{
	scanGeneral = false;
	scanTypes.clear();
	unloaded.clear();
}

} // namespace Delta6
} // namespace Library
