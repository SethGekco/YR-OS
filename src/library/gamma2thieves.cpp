// Not game functions: library Gamma 2 (Ares 0.2), vehicle thieves and
// drivers: VehicleThief= alone, [InfantryType] VehicleThief.EnterSound=,
// VehicleThief.LeaveSound=, VehicleThief.BreakMindControl=,
// VehicleThief.OneTime=, VehicleThief.KillPilots=, CanDrive=, [TechnoType]
// VehicleThief.Allowed=, ProtectedDriver= and [Warhead] KillDriver=
// (docs/LIBRARIES.md, "Gamma 2"; see gamma2.h).
#include "library/gamma2.h"

#include "anim/animclass.h"
#include "audio/vocclass.h"
#include "capture/capturemanagerclass.h"
#include "foot/footclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "library/gamma1.h"
#include "library/gamma10.h"
#include "library/gamma11.h"
#include "library/gamma12.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "library/gamma9.h"
#include "map/cellspread.h"
#include "map/mapclass.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"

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
std::unordered_map<std::string, bool> Protected;   // ProtectedDriver=
std::unordered_map<std::string, bool> Drivers;     // CanDrive=
// By the vehicle's UniqueID: pilots its thieves killed (-1 all), a thief
// used up (OneTime), and a vehicle whose driver was killed.
std::unordered_map<int, int> KilledPilots;
std::unordered_map<int, bool> Consumed;
std::unordered_map<int, bool> Neutral;

bool Flag(std::unordered_map<std::string, bool> const & map, std::string const & id)
{
	if (map.empty()) {
		return false;
	}
	auto const found = map.find(id);
	return found != map.end() && found->second;
}

void Read_Flag(std::unordered_map<std::string, bool> & map, std::string const & id, INIClass * ini,
	char const * section, char const * key)
{
	if (ini->Exists(section, key)) {
		auto const found = map.find(id);
		map[id] = ini->ReadBool(section, key, found != map.end() && found->second);
	}
}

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

// `from` (a thief or a driver) gives its mind-control link to `to`, the
// vehicle it took, unless that is immune (the controller then holds
// neither); `from` goes back to its first house when it lives on.
void Pass_Link(InfantryClass * from, TechnoClass * to, bool lives)
{
	TechnoClass * const controller = from->MindControlledBy;
	if (controller == nullptr || controller->CaptureManager == nullptr) {
		return;
	}
	HouseClass * const home = from->GetOriginalOwner();
	Drop_Link(from);
	if (lives && home != nullptr && home != from->Owner) {
		from->SetOwningHouse(home, false);
	}
	if (!to->GetTechnoType()->ImmuneToPsionics) {
		controller->CaptureManager->CaptureUnit(to);
	}
}

void Play(int sound, TechnoClass const * where)
{
	if (sound != -1) {
		CoordStruct at;
		where->GetCoords(&at);
		VocClass::PlayAt(sound, at, nullptr);
	}
}

HouseClass * Special_House()
{
	int const index = HouseTypeClass::FindIndexOfName("Special");
	return index != -1 ? HouseClass::FindByCountryIndex(index) : nullptr;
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
		Read_Flag(Drivers, id, ini, type->ID, "CanDrive");
		if (any) {
			ThiefKeys & thief = Thieves[id];
			Read_Sound(ini, type->ID, "VehicleThief.EnterSound", thief.EnterSound);
			Read_Sound(ini, type->ID, "VehicleThief.LeaveSound", thief.LeaveSound);
			thief.BreakMindControl = ini->ReadBool(type->ID, "VehicleThief.BreakMindControl", thief.BreakMindControl);
			thief.OneTime = ini->ReadBool(type->ID, "VehicleThief.OneTime", thief.OneTime);
			thief.KillPilots = ini->ReadInteger(type->ID, "VehicleThief.KillPilots", thief.KillPilots);
		}
	} else if (kind == AbstractType::UnitType || kind == AbstractType::AircraftType) {
		if (ini->Exists(type->ID, "VehicleThief.Allowed")) {
			auto const found = Allowed.find(id);
			Allowed[id] = ini->ReadBool(type->ID, "VehicleThief.Allowed", found != Allowed.end() ? found->second : true);
		}
		Read_Flag(Protected, id, ini, type->ID, "ProtectedDriver");
	}
}

bool Steals(InfantryClass const * infantry)
{
	return infantry != nullptr && (infantry->Type->VehicleThief || Flag(Drivers, Upper(infantry->Type->ID)));
}

bool Neutralised(TechnoClass const * vehicle)
{
	if (!In_Series() || vehicle == nullptr || Neutral.empty()) {
		return false;
	}
	auto const found = Neutral.find(vehicle->UniqueID);
	return found != Neutral.end() && found->second;
}

bool Hijackable(InfantryClass const * thief, ObjectClass const * object)
{
	if (!In_Series() || thief == nullptr || object == nullptr || object->WhatAmI() != AbstractType::Unit) {
		return false;
	}
	TechnoClass const * const vehicle = static_cast<TechnoClass const *>(object);
	// A neutralised vehicle: CanDrive= soldiers only; they steal nothing
	// else. Gamma 9 (Ares 0.D): any vehicle of a CanBeDriven= country
	// (neutralised ones only so).
	if (Gamma9::In_Series()) {
		bool const driver = Flag(Drivers, Upper(thief->Type->ID));
		// Gamma 11 (Ares 2.0): [TechnoType] CanBeDriven=.
		if (driver && Gamma9::Drivable(vehicle) && Gamma11::Can_Be_Driven(vehicle)) {
			return true;
		}
		if (driver && !thief->Type->VehicleThief) {
			return false;
		}
		if (Neutralised(vehicle)) {
			return false;
		}
	} else if (Neutralised(vehicle)) {
		return Flag(Drivers, Upper(thief->Type->ID));
	}
	if (!thief->Type->VehicleThief) {
		return false;
	}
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
	Play(keys.EnterSound, vehicle);
	// Gamma 7 (Ares 0.A): its health and rank kept.
	Gamma7::Note_Hijacker(thief, vehicle);
	if (keys.KillPilots != 0) {
		int & killed = KilledPilots[vehicle->UniqueID];
		killed = keys.KillPilots < 0 || killed < 0 ? -1 : killed + keys.KillPilots;
	}
	if (keys.OneTime) {
		Consumed[vehicle->UniqueID] = true;
	} else {
		Consumed.erase(vehicle->UniqueID);
	}
	// A mind-controlled thief: the link goes over to the vehicle.
	Pass_Link(thief, vehicle, false);
	// Gamma 12 (Ares 3.0): a human's guards, a computer's hunts.
	Gamma12::After_Taking(vehicle);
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
	Play(Keys_Of(survivor->Type).LeaveSound, survivor);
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
		Neutral.erase(vehicle->UniqueID);
	}
}

namespace {

// Kill_Driver's and Remove_Driver's taking of the driver.
void Take_Driver(UnitClass * vehicle, HouseClass * owner, TechnoClass * killer, bool selected)
{
	// The first passenger its Operator= asks for is the driver and dies;
	// the others are put down around it (those with no room die).
	bool driver = false;
	CellStruct buffer;
	CellStruct const centre = *vehicle->GetMapCoords(&buffer);
	while (vehicle->Passengers.FirstPassenger != nullptr) {
		FootClass * const passenger = vehicle->RemoveFirstPassenger();
		if (passenger == nullptr) {
			break;
		}
		bool placed = false;
		if (!driver && Gamma1::Is_Operator(vehicle, passenger)) {
			driver = true;
		} else {
			passenger->OnBridge = vehicle->OnBridge;
			for (int i = 0; i < CellSpread::NumCells[1] && !placed; ++i) {
				CellStruct const at{static_cast<short>(centre.X + Unsorted::CellSpreadTable[i].X),
					static_cast<short>(centre.Y + Unsorted::CellSpreadTable[i].Y)};
				CoordStruct where{at.X * 256 + 128, at.Y * 256 + 128, 0};
				where.Z = MapClass::Instance.GetZPos(where);
				placed = passenger->Unlimbo(where, DirType::North);
			}
		}
		if (placed) {
			passenger->Transporter = nullptr;
			CoordStruct const nowhere{InitialValues::g_b1cfe8, InitialValues::g_b1cfec, InitialValues::g_b1cff0};
			passenger->Scatter(nowhere, true, false);
			passenger->QueueMission(passenger->Owner->IsControlledByHuman() ? Mission::Guard : Mission::Hunt, false);
			if (selected) {
				passenger->Select();
			}
		} else {
			passenger->RegisterDestruction(killer);
			passenger->UnInit();
		}
	}
	// A thief inside was its driver; a mind-control link is dropped, and
	// a mind controller lets go.
	vehicle->HijackerInfantryType = -1;
	KilledPilots.erase(vehicle->UniqueID);
	Consumed.erase(vehicle->UniqueID);
	Drop_Link(vehicle);
	if (vehicle->CaptureManager != nullptr) {
		vehicle->CaptureManager->FreeAll();
	}
	vehicle->SetOwningHouse(owner, false);
	vehicle->Deactivate();
	Neutral[vehicle->UniqueID] = true;
}

} // namespace

bool Kill_Driver(UnitClass * vehicle, int damage, WarheadTypeClass const * warhead, ObjectClass * attacker,
	bool selected)
{
	// Gamma 11 (Ares 2.0): EffectsRequireDamage= decides a damage of 0.
	if (!In_Series() || vehicle == nullptr || (Gamma11::In_Series() ? damage < 0 : damage <= 0) || !Kills_Driver(warhead)
		|| vehicle->InLimbo
		|| !vehicle->IsAlive || Neutralised(vehicle)) {
		return false;
	}
	// Gamma 7 (Ares 0.9): direct hits only; Gamma 10 (0.E): as regular
	// damage, CellSpread too.
	if (!Gamma10::In_Series() && Gamma7::Glancing(Gamma1::Detonating_Bullet(), vehicle)) {
		return false;
	}
	TechnoTypeClass const * const type = vehicle->GetTechnoType();
	// Gamma 10 (0.E): PROTECTED_DRIVER, the immunities of regular damage.
	if (Gamma10::Driver_Spared(vehicle, warhead)) {
		return false;
	}
	// Gamma 7 (Ares 0.A): ProtectedDriver.MinHealth= (0, never, for a
	// protected driver; 1 for another).
	bool const shielded = Flag(Protected, Upper(type->ID));
	double const minHealth = Gamma7::Driver_Min_Health(type, shielded);
	// Gamma 11 (Ares 2.0): EffectsRequireVerses=, EffectsRequireDamage=.
	if ((shielded && minHealth <= 0.0) || type->Organic || type->Natural
		|| (Gamma11::In_Series() ? !Gamma11::Effect_Applies(warhead, damage, type->Armor)
								 : Gamma1::Verse(warhead, type->Armor) == 0.0)) {
		return false;
	}
	// Gamma 6 (Ares 0.6): above KillDriver.KillBelowPercent= only the
	// damage; Gamma 7: above ProtectedDriver.MinHealth= too (the lower of
	// the two holds).
	if (Gamma6::Driver_Spared(vehicle, warhead) || (minHealth < 1.0 && vehicle->GetHealthPercentage() > minHealth)) {
		return false;
	}
	// Gamma 7 (Ares 0.9): KillDriver.Owner= picks the house.
	HouseClass * const owner = Gamma7::Driver_Owner(warhead, Special_House());
	if (owner == nullptr || vehicle->Owner == owner) {
		return false;
	}
	TechnoClass * const killer = attacker != nullptr
		&& (attacker->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
		? static_cast<TechnoClass *>(attacker)
		: nullptr;
	// Gamma 9 (Ares 0.D): AffectsAllies= and AffectsEnemies= asked.
	if (killer != nullptr && Gamma9::Driver_Spared(warhead, killer->Owner, vehicle->Owner)) {
		return false;
	}
	// Gamma 10 (0.E): KillDriver.Chance=, drawn last.
	if (!Gamma10::Driver_Chance(warhead)) {
		return false;
	}
	Take_Driver(vehicle, owner, killer, selected);
	// Gamma 11 (Ares 2.0): KillDriver.RemoveVeterancy= (the owner changed).
	if (Gamma11::Removes_Veterancy(warhead)) {
		vehicle->Veterancy.Reset();
	}
	// Gamma 12 (Ares 3.0): trigger events 68 and 67.
	Gamma12::Raise_Driver_Killed(vehicle, killer != nullptr ? killer->Owner : nullptr);
	return true;
}

bool Remove_Driver(UnitClass * vehicle, HouseClass * owner)
{
	if (!In_Series() || vehicle == nullptr) {
		return false;
	}
	if (owner == nullptr) {
		owner = Special_House();
	}
	if (owner == nullptr || vehicle->InLimbo || !vehicle->IsAlive || Neutralised(vehicle) || vehicle->Owner == owner) {
		return false;
	}
	// Gamma 10 (0.E): PROTECTED_DRIVER; the Iron Curtain and the force
	// shield.
	if ((Gamma10::In_Series() && Gamma10::Has_Ability(vehicle, Gamma10::ProtectedDriver)) || vehicle->IsIronCurtained()) {
		return false;
	}
	TechnoTypeClass const * const type = vehicle->GetTechnoType();
	bool const shielded = Flag(Protected, Upper(type->ID));
	double const minHealth = Gamma7::Driver_Min_Health(type, shielded);
	if ((shielded && minHealth <= 0.0) || type->Organic || type->Natural
		|| (minHealth < 1.0 && vehicle->GetHealthPercentage() > minHealth)) {
		return false;
	}
	Take_Driver(vehicle, owner, nullptr, vehicle->IsSelected);
	// Gamma 12 (Ares 3.0): trigger event 67.
	Gamma12::Raise_Driver_Killed(vehicle, nullptr);
	return true;
}

bool Reclaim(InfantryClass * driver, TechnoClass * vehicle)
{
	// Gamma 11 (Ares 2.0): [TechnoType] CanBeDriven=.
	bool const open = (Gamma9::In_Series() ? Gamma9::Drivable(vehicle) : Neutralised(vehicle))
		&& Gamma11::Can_Be_Driven(vehicle);
	if (!open || driver == nullptr || !Flag(Drivers, Upper(driver->Type->ID))
		|| (vehicle->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) {
		return false;
	}
	HouseClass * const house = driver->MindControlledBy != nullptr ? driver->GetOriginalOwner() : driver->Owner;
	Neutral.erase(vehicle->UniqueID);
	vehicle->SetOwningHouse(house, true);
	Play(Keys_Of(driver->Type).EnterSound, vehicle);
	bool const rides = Gamma1::Needs_Operator(vehicle);
	Pass_Link(driver, vehicle, rides);
	if (rides) {
		// It goes in as a passenger (as InfantryClass boards a transport);
		// Gamma 1's Operate switches the vehicle on.
		driver->SetArchiveTarget(nullptr);
		driver->SetDestination(nullptr, true);
		driver->OnBridge = false;
		driver->Limbo();
		if (vehicle->GetTechnoType()->OpenTopped) {
			vehicle->EnteredOpenTopped(driver);
		}
		driver->Transporter = vehicle;
		static_cast<FootClass *>(vehicle)->EnterAsPassenger(driver);
		driver->Undiscover();
	} else {
		vehicle->Reactivate();
		driver->UnInit();
	}
	// Gamma 12 (Ares 3.0): a human's guards, a computer's hunts; trigger
	// events 70 and 69.
	Gamma12::After_Taking(vehicle);
	Gamma12::Raise_Vehicle_Taken(vehicle, house);
	return true;
}

void Reset_Thieves()
{
	Thieves.clear();
	Allowed.clear();
	Protected.clear();
	Drivers.clear();
	KilledPilots.clear();
	Consumed.clear();
	Neutral.clear();
}

} // namespace Gamma2
} // namespace Library
