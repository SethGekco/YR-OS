// Library Gamma 7 (Ares 0.B): [AircraftType] ReloadRate= and aircraft
// reloaded one by one at a UnitReload= building (new/aircraftreload);
// gamma7.h.

#include "library/gamma7.h"

#include "building/buildingclass.h"
#include "game/globals.h"
#include "ini/iniclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <unordered_map>

namespace Library {
namespace Gamma7 {

namespace {

std::unordered_map<TechnoTypeClass const *, double> Rates; // ReloadRate= (minutes)

// An aircraft waiting at an airfield (by its UniqueID).
struct Docked
{
	int Dock = -1;    // the airfield's UniqueID
	int Due = 0;      // the frame of its next round (or repair step)
	int Seen = 0;     // the frame it was last looked at
	int Interval = 0; // its last interval
};

std::unordered_map<int, Docked> Craft;
std::unordered_map<int, int> Next; // the nearest Due of an airfield's pass

// Frames from minutes of 900 frames, truncated (as the airfield does).
int Frames(double minutes)
{
	return FPU::Ftol(FPU::Chop_Multiply(minutes, 900.0));
}

// A round each ReloadRate= of its type ([General] ReloadRate by
// default); with its rounds full, a repair step each [General] ReloadRate.
int Interval_Of(TechnoClass const * craft)
{
	TechnoTypeClass const * const type = craft->GetTechnoType();
	double minutes = RulesClass::Instance->ReloadRate;
	if (type != nullptr && craft->Ammo < type->Ammo) {
		auto const found = Rates.find(type);
		if (found != Rates.end()) {
			minutes = found->second;
		}
	}
	int const frames = Frames(minutes);
	return frames > 0 ? frames : 0;
}

} // namespace

void Read_Reload_Rate(TechnoTypeClass const * type, INIClass * ini)
{
	if (In_Series() && type != nullptr && ini != nullptr && type->WhatAmI() == AbstractType::AircraftType
		&& ini->Exists(type->ID, "ReloadRate")) {
		Rates[type] = ini->ReadDouble(type->ID, "ReloadRate", 0.0);
	}
}

bool Craft_Due(BuildingClass const * airfield, TechnoClass const * craft)
{
	if (!In_Series() || airfield == nullptr || craft == nullptr) {
		return true;
	}
	int const now = Unsorted::CurrentFrame;
	int const interval = Interval_Of(craft);
	auto const [where, fresh] = Craft.try_emplace(craft->UniqueID);
	Docked & docked = where->second;
	// A new arrival (or one back after leaving) waits a whole interval.
	if (fresh || docked.Dock != airfield->UniqueID || now - docked.Seen > docked.Interval + 60) {
		docked.Dock = airfield->UniqueID;
		docked.Due = now + interval;
	}
	docked.Seen = now;
	docked.Interval = interval;
	bool const due = now >= docked.Due;
	if (due) {
		docked.Due = now + interval;
	}
	auto const [next, first] = Next.try_emplace(airfield->UniqueID, docked.Due);
	if (!first && docked.Due < next->second) {
		next->second = docked.Due;
	}
	return due;
}

void Craft_Left(TechnoClass const * craft)
{
	if (In_Series() && craft != nullptr) {
		Craft.erase(craft->UniqueID);
	}
}

int Airfield_Delay(BuildingClass const * airfield, int fallback)
{
	if (!In_Series() || airfield == nullptr) {
		return fallback;
	}
	auto const found = Next.find(airfield->UniqueID);
	if (found == Next.end()) {
		return fallback;
	}
	int const left = found->second - Unsorted::CurrentFrame;
	Next.erase(found);
	return left > 1 ? left : 1;
}

void Reset_Reload()
{
	Rates.clear();
	Craft.clear();
	Next.clear();
}

} // namespace Gamma7
} // namespace Library
