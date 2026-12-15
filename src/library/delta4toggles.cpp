// Library Delta 4 (Phobos 0.4): crates, crushing and Ivan bombs
// (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// [CrateRules] CrateOnlyOnLand= (no; the docs' text spells it
// CreateOnlyOnLand, their example CrateOnlyOnLand: read as the example):
// random crates only on land. Random crates are drawn evenly over the
// visible map (0.4: an "optimized sampling procedure"; modelled as cells
// outside the playable area drawn again). UnitCrateVehicleCap= (50;
// negative: none): the vehicles a house may own before a unit crate gives
// money. FreeMCV= (gamemd reads it and never asks): no is no forced
// BaseUnit from a crate; FreeMCV.CreditsThreshold= (1500): the money a
// house must have for one. [VehicleType] CrateGoodie.RerollChance= (0.0,
// percent or absolute): the chance a unit crate that drew this type draws
// again (modelled: at most 1000 draws again in one crate, then the type is
// kept).
//
// [VehicleType] TiltsWhenCrushes.Vehicles=, TiltsWhenCrushes.Overlays=
// (both TiltsWhenCrushes=): whether crushing a vehicle (gamemd tilts
// regardless) or an overlay tilts it. CrushForwardTiltPerFrame= (gamemd's:
// -0.05, -0.02 for a ship over an overlay, -0.01 for a walker; modelled
// for the walker, which the docs do not name). CrushOverlayExtraForwardTilt=
// (0.02): the tilt back after crushing an overlay. CrushSlowdownMultiplier=
// (0.2): the speed while crushing.
//
// [CombatDamage] IvanBombAttachToCenter= (no): an Ivan bomb on a building
// shows and goes off at its centre, not its top left cell.

#include "library/delta4.h"

#include "building/buildingclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta4 {

namespace {

struct CrushKeys
{
	int TiltsVehicles = -1;  // TiltsWhenCrushes.Vehicles= (-1: TiltsWhenCrushes=)
	int TiltsOverlays = -1;  // TiltsWhenCrushes.Overlays=
	bool TiltSet = false;    // CrushForwardTiltPerFrame= given
	double Tilt = 0.0;
	double OverlayTilt = 0.02; // CrushOverlayExtraForwardTilt=
	double Slowdown = 0.2;     // CrushSlowdownMultiplier=
	double Reroll = 0.0;       // CrateGoodie.RerollChance=
};

std::unordered_map<TechnoTypeClass const *, CrushKeys> types;

bool landOnly = false;      // CrateOnlyOnLand=
int vehicleCap = 50;        // UnitCrateVehicleCap=
int mcvThreshold = 1500;    // FreeMCV.CreditsThreshold=
bool bombCentred = false;   // IvanBombAttachToCenter=
int rerolls = 0;            // draws again in the current crate

CrushKeys const * Keys_Of(TechnoClass const * techno)
{
	if (types.empty() || techno == nullptr) {
		return nullptr;
	}
	auto const found = types.find(techno->GetTechnoType());
	return found != types.end() ? &found->second : nullptr;
}

double Read_Share(INIClass * ini, char const * section, char const * key, double current)
{
	char value[0x40];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return current;
	}
	char * end = nullptr;
	double const read = Delta_Number(value, &end);
	while (end != nullptr && (*end == ' ' || *end == '\t')) {
		++end;
	}
	return end != nullptr && *end == '%' ? read / 100.0 : read;
}

} // namespace

bool Crate_Cell_Allowed(CellStruct const & cell)
{
	if (!In_Series()) {
		return true;
	}
	MapClass & map = MapClass::Instance;
	if (!map.IsWithinUsableArea(cell, false)) {
		return false;
	}
	return !landOnly || map.GetCellAt(cell)->Land != LandType::Water;
}

bool Unit_Crate_Capped(HouseClass const * owner)
{
	if (!In_Series()) {
		return owner->OwnedUnits > 50;
	}
	return vehicleCap >= 0 && owner->OwnedUnits > vehicleCap;
}

bool Free_MCV(HouseClass const * owner)
{
	if (!In_Series()) {
		return owner->Available_Money() > 1500;
	}
	return RulesClass::Instance->FreeMCV && owner->Available_Money() > mcvThreshold;
}

bool Crate_Reroll(TechnoTypeClass const * type)
{
	if (!In_Series() || types.empty()) {
		return false;
	}
	auto const found = types.find(type);
	bool again = false;
	if (found != types.end() && found->second.Reroll > 0.0 && rerolls < 1000) {
		int const draw = ScenarioClass::Instance->Random.RandomRanged(0, 9999);
		again = draw < static_cast<int>(found->second.Reroll * 10000.0);
	}
	rerolls = again ? rerolls + 1 : 0;
	return again;
}

bool Tilts_When_Crushing(TechnoClass const * techno, bool vehicles, bool stock)
{
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (!In_Series()) {
		return stock;
	}
	CrushKeys const * const keys = Keys_Of(techno);
	int const set = keys == nullptr ? -1 : vehicles ? keys->TiltsVehicles : keys->TiltsOverlays;
	return set >= 0 ? set != 0 : type->TiltsWhenCrushes;
}

float Crush_Tilt(TechnoClass const * techno, float stock)
{
	CrushKeys const * const keys = In_Series() ? Keys_Of(techno) : nullptr;
	return keys != nullptr && keys->TiltSet ? static_cast<float>(keys->Tilt) : stock;
}

float Crush_Overlay_Tilt(TechnoClass const * techno)
{
	CrushKeys const * const keys = In_Series() ? Keys_Of(techno) : nullptr;
	return keys != nullptr ? static_cast<float>(keys->OverlayTilt) : 0.02f;
}

double Crush_Slowdown(TechnoClass const * techno, double stock)
{
	CrushKeys const * const keys = In_Series() ? Keys_Of(techno) : nullptr;
	return keys != nullptr ? keys->Slowdown : stock;
}

namespace {

bool Bomb_Centred(ObjectClass const * target)
{
	return In_Series() && bombCentred && target != nullptr && target->WhatAmI() == AbstractType::Building;
}

} // namespace

CoordStruct Bomb_Coords(ObjectClass const * target)
{
	if (Bomb_Centred(target)) {
		CoordStruct centre;
		target->GetCoords(&centre);
		return centre;
	}
	return target->Location;
}

void Bomb_Point(ObjectClass const * target, Point2D * point)
{
	if (!Bomb_Centred(target) || TacticalClass::Instance == nullptr) {
		return;
	}
	CoordStruct render;
	CoordStruct centre;
	target->GetRenderCoords(&render);
	target->GetCoords(&centre);
	Point2D from;
	Point2D to;
	TacticalClass::Instance->CoordsToClient(&render, &from);
	TacticalClass::Instance->CoordsToClient(&centre, &to);
	point->X += to.X - from.X;
	point->Y += to.Y - from.Y;
}

void Read_Crush_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[] = {"TiltsWhenCrushes.Vehicles", "TiltsWhenCrushes.Overlays",
		"CrushForwardTiltPerFrame", "CrushOverlayExtraForwardTilt", "CrushSlowdownMultiplier",
		"CrateGoodie.RerollChance"};
	bool any = types.count(type) != 0;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	CrushKeys & keys = types[type];
	if (ini->Exists(section, "TiltsWhenCrushes.Vehicles")) {
		keys.TiltsVehicles = ini->ReadBool(section, "TiltsWhenCrushes.Vehicles", keys.TiltsVehicles > 0) ? 1 : 0;
	}
	if (ini->Exists(section, "TiltsWhenCrushes.Overlays")) {
		keys.TiltsOverlays = ini->ReadBool(section, "TiltsWhenCrushes.Overlays", keys.TiltsOverlays > 0) ? 1 : 0;
	}
	if (ini->Exists(section, "CrushForwardTiltPerFrame")) {
		keys.Tilt = ini->ReadDouble(section, "CrushForwardTiltPerFrame", keys.Tilt);
		keys.TiltSet = true;
	}
	keys.OverlayTilt = ini->ReadDouble(section, "CrushOverlayExtraForwardTilt", keys.OverlayTilt);
	keys.Slowdown = ini->ReadDouble(section, "CrushSlowdownMultiplier", keys.Slowdown);
	keys.Reroll = Read_Share(ini, section, "CrateGoodie.RerollChance", keys.Reroll);
}

void Read_Toggles(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	landOnly = ini->ReadBool("CrateRules", "CrateOnlyOnLand", landOnly);
	vehicleCap = ini->ReadInteger("CrateRules", "UnitCrateVehicleCap", vehicleCap);
	mcvThreshold = ini->ReadInteger("CrateRules", "FreeMCV.CreditsThreshold", mcvThreshold);
	bombCentred = ini->ReadBool("CombatDamage", "IvanBombAttachToCenter", bombCentred);
}

void Reset_Toggles()
{
	types.clear();
	landOnly = false;
	vehicleCap = 50;
	mcvThreshold = 1500;
	bombCentred = false;
	rerolls = 0;
}

} // namespace Delta4
} // namespace Library
