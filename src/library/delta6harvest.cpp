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
//
// A VehicleType's own HarvesterLoadRate= (frames; [General]'s when not
// given) and HarvesterDumpRate= ([General]'s when not given): gamemd's
// [General] values in UnitClass::Harvesting (a load, a weeder's three
// times as long) and Mission_Harvest's loading animation, and in the
// unloading at a refinery (a dump each time the animation count reaches
// the rate x 900).
//
// [General] HarvesterDumpAmount= (0.0) and a VehicleType's own ([General]'s
// when not given): above 0, the most of the first stored kind one dump
// gives the refinery (Tiberian Sun's way); the harvester stays docked and
// dumps again after the next HarvesterDumpRate x 900 counts until it is
// empty. 0 or less: no limit, the whole kind at once (gamemd). The
// purifier bonus is counted on what is given (modelled).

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

// A VehicleType's own rates and dump amount, each when given.
struct Rate_Keys
{
	bool HasLoad = false;
	int Load = 0; // HarvesterLoadRate=
	bool HasDump = false;
	double Dump = 0.0; // HarvesterDumpRate=
	bool HasAmount = false;
	double Amount = 0.0; // HarvesterDumpAmount=
};

double amountGeneral = 0.0; // [General] HarvesterDumpAmount=
std::unordered_map<TechnoTypeClass const *, Rate_Keys> rateTypes;

Rate_Keys const * Rates_Of(TechnoTypeClass const * type)
{
	auto const found = rateTypes.find(type);
	return found != rateTypes.end() ? &found->second : nullptr;
}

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
	amountGeneral = ini->ReadDouble("General", "HarvesterDumpAmount", amountGeneral);
}

void Read_Harvest_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::UnitType) {
		return;
	}
	char const * const section = type->ID;
	if (ini->Exists(section, "HarvesterScanAfterUnload")) {
		auto const found = scanTypes.find(type);
		scanTypes[type] = ini->ReadBool(section, "HarvesterScanAfterUnload",
			found != scanTypes.end() ? found->second : scanGeneral);
	}
	bool const load = ini->Exists(section, "HarvesterLoadRate");
	bool const dump = ini->Exists(section, "HarvesterDumpRate");
	bool const amount = ini->Exists(section, "HarvesterDumpAmount");
	if (!load && !dump && !amount) {
		return;
	}
	Rate_Keys & keys = rateTypes[type];
	if (load) {
		keys.Load = ini->ReadInteger(section, "HarvesterLoadRate", keys.Load);
		keys.HasLoad = true;
	}
	if (dump) {
		keys.Dump = ini->ReadDouble(section, "HarvesterDumpRate", keys.Dump);
		keys.HasDump = true;
	}
	if (amount) {
		keys.Amount = ini->ReadDouble(section, "HarvesterDumpAmount", keys.Amount);
		keys.HasAmount = true;
	}
}

int Harvester_Load_Rate(TechnoTypeClass const * type, int gamemd)
{
	if (!In_Series()) {
		return gamemd;
	}
	Rate_Keys const * const keys = Rates_Of(type);
	return keys != nullptr && keys->HasLoad ? keys->Load : gamemd;
}

double Harvester_Dump_Rate(TechnoTypeClass const * type, double gamemd)
{
	if (!In_Series()) {
		return gamemd;
	}
	Rate_Keys const * const keys = Rates_Of(type);
	return keys != nullptr && keys->HasDump ? keys->Dump : gamemd;
}

float Harvester_Dump_Amount(TechnoTypeClass const * type, float amount)
{
	if (!In_Series()) {
		return amount;
	}
	Rate_Keys const * const keys = Rates_Of(type);
	double const limit = keys != nullptr && keys->HasAmount ? keys->Amount : amountGeneral;
	if (limit > 0.0 && static_cast<double>(amount) > limit) {
		return static_cast<float>(limit);
	}
	return amount;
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
	amountGeneral = 0.0;
	rateTypes.clear();
}

} // namespace Delta6
} // namespace Library
