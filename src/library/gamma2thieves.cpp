// Not game functions: library Gamma 2 (Ares 0.2), vehicle thieves:
// VehicleThief= alone, [InfantryType] VehicleThief.EnterSound=,
// VehicleThief.LeaveSound=, VehicleThief.BreakMindControl=,
// VehicleThief.OneTime=, VehicleThief.KillPilots= and [TechnoType]
// VehicleThief.Allowed= (docs/LIBRARIES.md, "Gamma 2"; see gamma2.h).
#include "library/gamma2.h"

#include "anim/animclass.h"
#include "audio/vocclass.h"
#include "capture/capturemanagerclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <cctype>
#include <string>
#include <unordered_map>

namespace Library {
namespace Gamma2 {

namespace {

struct ThiefKeys
{
	int EnterSound = -1;          // VehicleThief.EnterSound=
	int LeaveSound = -1;          // VehicleThief.LeaveSound=
	bool BreakMindControl = true; // VehicleThief.BreakMindControl=
	bool OneTime = false;         // VehicleThief.OneTime=
	int KillPilots = 0;           // VehicleThief.KillPilots= (-1 all)
};

// By the type's ID, upper case.
std::unordered_map<std::string, ThiefKeys> Thieves;
std::unordered_map<std::string, bool> Allowed; // VehicleThief.Allowed=
// By the vehicle's UniqueID: pilots its thieves killed (-1 all), and a
// thief used up (OneTime).
std::unordered_map<int, int> KilledPilots;
std::unordered_map<int, bool> Consumed;

std::string Upper(char const * text)
{
	std::string upper(text);
	for (char & c : upper) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return upper;
}

// `unit` leaves its controller without going home (it is gone, or its
// house is set at once): its node deleted, its ring gone.
void Drop_Link(TechnoClass * unit)
{
	TechnoClass * const controller = unit->MindControlledBy;
	if (controller != nullptr && controller->CaptureManager != nullptr) {
		controller->CaptureManager->ForgetUnit(unit);
	}
	if (unit->MindControlRingAnim != nullptr) {
		unit->MindControlRingAnim->UnInit();
		unit->MindControlRingAnim = nullptr;
	}
	unit->MindControlledBy = nullptr;
}

ThiefKeys const & Keys_Of(InfantryTypeClass const * type)
{
	static ThiefKeys const none;
	if (type == nullptr || Thieves.empty()) {
		return none;
	}
	auto const found = Thieves.find(Upper(type->ID));
	return found != Thieves.end() ? found->second : none;
}

void Read_Sound(INIClass * ini, char const * section, char const * key, int & sound)
{
	char name[0x40];
	if (ini->ReadString(section, key, "", name, sizeof(name)) == 0) {
		return;
	}
	// As the rules read their sounds: a name no sound has keeps the value.
	int const index = VocClass::FindIndex(name);
	if (index != -1) {
		sound = index;
	}
}

} // namespace

void Read_Thief_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	std::string const id = Upper(type->ID);
	AbstractType const kind = type->WhatAmI();
	if (kind == AbstractType::InfantryType) {
		static char const * const keys[] = {"VehicleThief.EnterSound", "VehicleThief.LeaveSound",
			"VehicleThief.BreakMindControl", "VehicleThief.OneTime", "VehicleThief.KillPilots"};
		bool any = false;
		for (char const * key : keys) {
			any = any || ini->Exists(type->ID, key);
		}
		if (any) {
			ThiefKeys & thief = Thieves[id];
			Read_Sound(ini, type->ID, "VehicleThief.EnterSound", thief.EnterSound);
			Read_Sound(ini, type->ID, "VehicleThief.LeaveSound", thief.LeaveSound);
			thief.BreakMindControl = ini->ReadBool(type->ID, "VehicleThief.BreakMindControl", thief.BreakMindControl);
			thief.OneTime = ini->ReadBool(type->ID, "VehicleThief.OneTime", thief.OneTime);
			thief.KillPilots = ini->ReadInteger(type->ID, "VehicleThief.KillPilots", thief.KillPilots);
		}
	} else if ((kind == AbstractType::UnitType || kind == AbstractType::AircraftType)
		&& ini->Exists(type->ID, "VehicleThief.Allowed")) {
		auto const found = Allowed.find(id);
		Allowed[id] = ini->ReadBool(type->ID, "VehicleThief.Allowed", found != Allowed.end() ? found->second : true);
	}
}

bool Hijackable(InfantryClass const * thief, ObjectClass const * object)
{
	if (!In_Series() || thief == nullptr || object == nullptr || object->WhatAmI() != AbstractType::Unit) {
		return false;
	}
	TechnoClass const * const vehicle = static_cast<TechnoClass const *>(object);
	auto const allowed = Allowed.find(Upper(vehicle->GetTechnoType()->ID));
	if (allowed != Allowed.end() && !allowed->second) {
		return false;
	}
	if (thief->Owner != nullptr && thief->Owner->IsAlliedWith(vehicle->Owner)) {
		return false; // "cannot hijack friendly units"
	}
	return vehicle->MindControlledBy == nullptr || Keys_Of(thief->Type).BreakMindControl;
}

bool Hijack_Refused(InfantryClass const * thief, ObjectClass const * object)
{
	return In_Series() && !Hijackable(thief, object);
}

HouseClass * Begin_Hijack(InfantryClass * thief, TechnoClass * vehicle)
{
	if (thief == nullptr) {
		return nullptr;
	}
	if (!In_Series() || vehicle == nullptr) {
		return thief->Owner;
	}
	// A mind-controlled vehicle's link is broken (BreakMindControl=, else
	// it was refused).
	Drop_Link(vehicle);
	// A mind-controlled thief takes it for its own house.
	return thief->MindControlledBy != nullptr ? thief->GetOriginalOwner() : thief->Owner;
}

void Hijacked(InfantryClass * thief, TechnoClass * vehicle)
{
	if (!In_Series() || thief == nullptr || vehicle == nullptr) {
		return;
	}
	ThiefKeys const & keys = Keys_Of(thief->Type);
	if (keys.EnterSound != -1) {
		CoordStruct where;
		vehicle->GetCoords(&where);
		VocClass::PlayAt(keys.EnterSound, where, nullptr);
	}
	if (keys.KillPilots != 0) {
		int & killed = KilledPilots[vehicle->UniqueID];
		killed = keys.KillPilots < 0 || killed < 0 ? -1 : killed + keys.KillPilots;
	}
	if (keys.OneTime) {
		Consumed[vehicle->UniqueID] = true;
	} else {
		Consumed.erase(vehicle->UniqueID);
	}
	// A mind-controlled thief: the link goes over to the vehicle, unless
	// that is immune (the controller then holds neither).
	TechnoClass * const controller = thief->MindControlledBy;
	if (controller != nullptr && controller->CaptureManager != nullptr) {
		Drop_Link(thief);
		if (!vehicle->GetTechnoType()->ImmuneToPsionics) {
			controller->CaptureManager->CaptureUnit(vehicle);
		}
	}
}

bool Thief_Consumed(TechnoClass const * vehicle)
{
	if (!In_Series() || vehicle == nullptr || Consumed.empty()) {
		return false;
	}
	auto const found = Consumed.find(vehicle->UniqueID);
	return found != Consumed.end() && found->second;
}

int Pilots_Killed(TechnoClass const * vehicle)
{
	if (!In_Series() || vehicle == nullptr || KilledPilots.empty()) {
		return 0;
	}
	auto const found = KilledPilots.find(vehicle->UniqueID);
	return found != KilledPilots.end() ? found->second : 0;
}

void Thief_Left(TechnoClass * vehicle, InfantryClass * survivor)
{
	if (!In_Series() || vehicle == nullptr || survivor == nullptr || vehicle->HijackerInfantryType == -1
		|| survivor->Type->ArrayIndex != vehicle->HijackerInfantryType) {
		return;
	}
	ThiefKeys const & keys = Keys_Of(survivor->Type);
	if (keys.LeaveSound != -1) {
		CoordStruct where;
		survivor->GetCoords(&where);
		VocClass::PlayAt(keys.LeaveSound, where, nullptr);
	}
	// A mind-controlled vehicle's link goes over to the thief, unless that
	// is immune.
	TechnoClass * const controller = vehicle->MindControlledBy;
	if (controller != nullptr && controller->CaptureManager != nullptr) {
		// The thief came out for the controller's house; it is the
		// vehicle's first house's.
		HouseClass * const home = vehicle->GetOriginalOwner();
		Drop_Link(vehicle);
		if (home != nullptr && home != survivor->Owner) {
			survivor->SetOwningHouse(home, false);
		}
		if (!survivor->Type->ImmuneToPsionics) {
			controller->CaptureManager->CaptureUnit(survivor);
		}
	}
}

void Forget_Hijack(TechnoClass const * vehicle)
{
	if (vehicle != nullptr) {
		KilledPilots.erase(vehicle->UniqueID);
		Consumed.erase(vehicle->UniqueID);
	}
}

void Reset_Thieves()
{
	Thieves.clear();
	Allowed.clear();
	KilledPilots.clear();
	Consumed.clear();
}

} // namespace Gamma2
} // namespace Library
