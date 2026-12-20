#include "library/gamma6.h"

#include "building/buildingclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "ini/cciniclass.h"
#include "library/gamma12a.h"
#include "library/delta6.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "runtime/fpu.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "unit/unitclass.h"

#include <unordered_map>

// Not game functions: library Gamma 6, Ares 0.6's small tags: AirRate=
// (new/airrate), CrashSpin= (new/crashableaircraft),
// KillDriver.KillBelowPercent= (new/killingdrivers),
// ForceShield.Modifier= (new/forceshield, new/superweapons),
// CellSpread.MaxAffect= (new/cellspread) and Drain.Local= / Drain.Amount=
// (new/drain); Ares 0.7's PreventScatter= (new/warheads/general);
// gamma6.h.

namespace Library {
namespace Gamma6 {

namespace {

// A techno type's keys: AirRate= (0 off), an aircraft's CrashSpin= (yes),
// a building's ForceShield.Modifier= (100%), Drain.Local= (no) and
// Drain.Amount= (0).
struct TypeKeys
{
	int AirRate = 0;
	bool CrashSpin = true;
	double ShieldModifier = 1.0;
	bool DrainLocal = false;
	int DrainAmount = 0;
};

std::unordered_map<ObjectTypeClass const *, TypeKeys> Types;
// A warhead's keys: KillDriver.KillBelowPercent= (100%),
// CellSpread.MaxAffect= (-1, no limit) and PreventScatter= (no).
struct WarheadKeys
{
	double KillBelow = 1.0;
	int MaxAffect = -1;
	bool PreventScatter = false;
	bool PreventScatterGiven = false; // Gamma 12A: else the global default
};

std::unordered_map<WarheadTypeClass const *, WarheadKeys> Warheads;

TypeKeys const * Keys_Of(ObjectTypeClass const * type)
{
	if (type == nullptr || Types.empty()) {
		return nullptr;
	}
	auto const found = Types.find(type);
	return found != Types.end() ? &found->second : nullptr;
}

} // namespace

void Read_Tag_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	ObjectTypeClass const * const object = type;
	if (ini == CCINIClass::INI_Rules) {
		Types.erase(object);
	}
	char const * const section = type->ID;
	AbstractType const kind = type->WhatAmI();
	bool const air = ini->Exists(section, "AirRate");
	bool const spin = kind == AbstractType::AircraftType && ini->Exists(section, "CrashSpin");
	bool const shield = kind == AbstractType::BuildingType && ini->Exists(section, "ForceShield.Modifier");
	bool const local = ini->Exists(section, "Drain.Local");
	bool const amount = ini->Exists(section, "Drain.Amount");
	if (!air && !spin && !shield && !local && !amount) {
		return;
	}
	TypeKeys & keys = Types[object];
	if (air) {
		keys.AirRate = ini->ReadInteger(section, "AirRate", keys.AirRate);
	}
	if (spin) {
		keys.CrashSpin = ini->ReadBool(section, "CrashSpin", keys.CrashSpin);
	}
	if (shield) {
		keys.ShieldModifier = ini->ReadDouble(section, "ForceShield.Modifier", keys.ShieldModifier);
	}
	if (local) {
		keys.DrainLocal = ini->ReadBool(section, "Drain.Local", keys.DrainLocal);
	}
	if (amount) {
		keys.DrainAmount = ini->ReadInteger(section, "Drain.Amount", keys.DrainAmount);
	}
}

void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Warheads.erase(warhead);
	}
	char const * const section = warhead->ID;
	bool const below = ini->Exists(section, "KillDriver.KillBelowPercent");
	bool const affect = ini->Exists(section, "CellSpread.MaxAffect");
	bool const prevent = ini->Exists(section, "PreventScatter");
	if (!below && !affect && !prevent) {
		return;
	}
	WarheadKeys & keys = Warheads[warhead];
	if (below) {
		keys.KillBelow = ini->ReadDouble(section, "KillDriver.KillBelowPercent", keys.KillBelow);
	}
	if (affect) {
		keys.MaxAffect = ini->ReadInteger(section, "CellSpread.MaxAffect", keys.MaxAffect);
	}
	if (prevent) {
		keys.PreventScatter = ini->ReadBool(section, "PreventScatter", keys.PreventScatter);
		keys.PreventScatterGiven = true;
	}
}

int Air_Rate(FootClass const * foot)
{
	if (!In_Series() || foot == nullptr) {
		return 0;
	}
	TypeKeys const * const keys = Keys_Of(foot->GetTechnoType());
	if (keys == nullptr || keys->AirRate <= 0 || !foot->IsInAir()) {
		return 0;
	}
	return keys->AirRate;
}

bool No_Crash_Spin(FootClass const * foot)
{
	if (!In_Series() || foot == nullptr || foot->WhatAmI() != AbstractType::Aircraft) {
		return false;
	}
	TypeKeys const * const keys = Keys_Of(foot->GetTechnoType());
	return keys != nullptr && !keys->CrashSpin;
}

bool Driver_Spared(UnitClass const * vehicle, WarheadTypeClass const * warhead)
{
	if (!In_Series() || vehicle == nullptr || warhead == nullptr || Warheads.empty()) {
		return false;
	}
	auto const found = Warheads.find(warhead);
	if (found == Warheads.end()) {
		return false;
	}
	// 0.7's reading: a unit above the level only takes the damage.
	return vehicle->GetHealthPercentage() > found->second.KillBelow;
}

int Max_Affect(WarheadTypeClass const * warhead)
{
	if (!In_Series() || warhead == nullptr || Warheads.empty()) {
		return -1;
	}
	auto const found = Warheads.find(warhead);
	return found != Warheads.end() ? found->second.MaxAffect : -1;
}

bool Prevent_Scatter(WarheadTypeClass const * warhead)
{
	if (!In_Series() || warhead == nullptr) {
		return false;
	}
	auto const found = Warheads.find(warhead);
	if (found != Warheads.end() && found->second.PreventScatterGiven) {
		return found->second.PreventScatter;
	}
	// Gamma 12A (Antares) and Delta 6 (Phobos 0.5): [CombatDamage]
	// Warhead.PreventScatter=.
	return Gamma12A::Prevent_Scatter_Default() || Delta6::Prevent_Scatter_Default();
}

int Protect_Duration(TechnoClass const * techno, int duration, bool shield)
{
	if (!In_Series() || techno == nullptr || duration <= 0) {
		return duration;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	double modifier = 1.0;
	if (shield) {
		TypeKeys const * const keys = Keys_Of(type);
		if (keys != nullptr) {
			modifier = keys->ShieldModifier;
		}
	} else {
		modifier = Gamma2::Curtain_Modifier(type);
	}
	return FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(duration), modifier));
}

bool Shield_Refused(SuperWeaponTypeClass const * type, CellStruct const & cell)
{
	if (!In_Series() || type == nullptr || type->Type != 10 || Types.empty()) { // +0xB4: ForceShield
		return false;
	}
	CellClass const * const there = MapClass::Instance.GetCellAt(cell);
	for (ObjectClass * object = there != nullptr ? there->FirstObject : nullptr; object != nullptr;
		 object = object->NextObject) {
		if (object->WhatAmI() == AbstractType::Building) {
			TypeKeys const * const keys = Keys_Of(static_cast<TechnoClass *>(object)->GetTechnoType());
			return keys != nullptr && keys->ShieldModifier <= 0.0;
		}
	}
	return false;
}

int Local_Drain(BuildingClass const * building)
{
	if (!In_Series() || building == nullptr || building->DrainingMe == nullptr || Types.empty()) {
		return -1;
	}
	TypeKeys const * const drainer = Keys_Of(building->DrainingMe->GetTechnoType());
	TypeKeys const * const drained = Keys_Of(building->GetTechnoType());
	if ((drainer == nullptr || !drainer->DrainLocal) && (drained == nullptr || !drained->DrainLocal)) {
		return -1;
	}
	// The building's output, then the drainer's Drain.Amount, then the
	// building's: a positive amount is the most, a negative one the least.
	int amount = building->GetPowerOutput();
	for (TypeKeys const * const keys : {drainer, drained}) {
		int const limit = keys != nullptr ? keys->DrainAmount : 0;
		if (limit > 0 && amount > limit) {
			amount = limit;
		} else if (limit < 0 && amount < -limit) {
			amount = -limit;
		}
	}
	return amount < 0 ? 0 : amount;
}

void Reset_Tags()
{
	Types.clear();
	Warheads.clear();
}

} // namespace Gamma6
} // namespace Library
