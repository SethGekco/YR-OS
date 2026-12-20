// Library Delta 6 (Phobos 0.5): small combat keys; delta6.h.
//
// - [General] AircraftFiringForceScatter= (yes) and an AircraftType's
//   FiringForceScatter= (the [General] one): no, an attacking aircraft does
//   not scatter what stands in its target's cell (AircraftClass's attack
//   mission).
// - [General] BerzerkTargeting= (all; Affected House names): a berserk
//   techno fires only at technos of these houses, seen from its own house
//   (TechnoClass::GetFireError, which its own target search asks too;
//   modelled: judged from the berserk techno's owner).
// - [Weapon] Bolt.Duration= (17): an electric bolt's frames
//   (TechnoClass::CreateEBolt: gamemd's bolt is drawn while its 0x10000
//   is halved, 17 frames); 1 to 31, outside that the nearest. Bolts made
//   elsewhere (an airburst's, a prism's) keep 17.
// - [BuildingType] and [InfantryType] EngineerRepairAmount= (0): how much
//   one engineer repairs (InfantryClass's entry into a building, then
//   TechnoClass::OnFinishRepair): 0 full health, below 0 that percentage
//   of the building's Strength=, above 0 that much; with both given the
//   smaller amount. [BuildingType] BuildingRepairedSound= ([AudioVisual]'s):
//   the sound played.
// - [General] and a TechnoType's NoRearm.UnderEMP=, NoRearm.Temporal=,
//   NoReload.UnderEMP=, NoReload.Temporal= (no): while the techno is under
//   EMP or held by a temporal weapon, its rearm timer (the weapon's ROF=)
//   or its reload timer (Reload=) stands still (TechnoClass::Update, each
//   frame: the timer's start moved on a frame; modelled). An aircraft's
//   reload at an airfield does not use that timer and goes on.
// - [General] and a TechnoType's RecountBurst= (no): yes, a techno that
//   fires another weapon than its last (TechnoClass::Fire) starts that
//   weapon's burst at its first shot, and one without a target for longer
//   than the larger of its last weapon's ROF= and 30 frames starts its
//   next burst over (TechnoClass::Update).
// - [Weapon] Bolt.FollowFLH= (yes for a vehicle, no for the rest): an
//   electric bolt's start follows the firer's firing position every frame
//   (TechnoClass::FireEBolt, EBolt::DrawAll). No lets a vehicle's bolt
//   stay where it was fired; yes has any other firer's follow it, kept
//   here (Follow_Bolt, Bolt_Source, Bolt_Gone, Drop_Followed). Only a
//   weapon that gives the key is changed.
// - A gattling TechnoType's RateDown.Delay= (0 frames): its value starts
//   coming down only that long after it last went up (or since its rate
//   down began); RateDown.Reset= (no): yes, it falls to nothing at once
//   (the first stage) when the techno has no target or fires at another
//   target; RateDown.Cover.Value= (0) in place of RateDown= while its ammo
//   is below RateDown.Cover.AmmoBelow= (-2: never). TechnoClass::
//   GattlingRateDown and GattlingRateUp.

#include "library/delta6.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ebolt/ebolt.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "audio/vocclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

bool aircraftScatter = true;               // [General] AircraftFiringForceScatter=
int berzerkHouses = Delta3::HousesAll;     // [General] BerzerkTargeting=
std::unordered_map<TechnoTypeClass const *, bool> scatter;  // FiringForceScatter=
std::unordered_map<WeaponTypeClass const *, int> boltFrames; // Bolt.Duration=
std::unordered_map<WeaponTypeClass const *, bool> boltFollows; // Bolt.FollowFLH=
struct Followed
{
	TechnoClass * Firer = nullptr;
	int WeaponIndex = 0;
};
std::unordered_map<EBolt const *, Followed> followed; // bolts of non-vehicles

struct RepairKeys
{
	int Amount = 0;  // EngineerRepairAmount=
	int Sound = -2;  // BuildingRepairedSound=; -2 not given
};

std::unordered_map<TechnoTypeClass const *, RepairKeys> repairs;

// NoRearm.UnderEMP=, NoRearm.Temporal=, NoReload.UnderEMP=,
// NoReload.Temporal=: [General]'s, then each type's (-1 not given).
char const * const holdKeys[4] = {"NoRearm.UnderEMP", "NoRearm.Temporal", "NoReload.UnderEMP", "NoReload.Temporal"};
bool holdGeneral[4] = {};
struct Holds
{
	int Key[4] = {-1, -1, -1, -1};
};
std::unordered_map<TechnoTypeClass const *, Holds> holds;
bool anyHold = false;

// RecountBurst=: [General]'s and each type's.
bool recountGeneral = false;
std::unordered_map<TechnoTypeClass const *, bool> recounts;
struct Bursts
{
	WeaponTypeClass const * Last = nullptr; // the weapon fired last
	int Idle = -1;                          // the frame its target went, -1 has one
};
std::unordered_map<TechnoClass const *, Bursts> bursts;

// RateDown.Delay=, .Reset=, .Cover.Value=, .Cover.AmmoBelow=.
struct RateKeys
{
	int Delay = 0;
	bool Reset = false;
	int CoverValue = 0;
	int CoverBelow = -2;
};
std::unordered_map<TechnoTypeClass const *, RateKeys> rates;
struct Rates
{
	int DownSince = -1;                     // the frame the value began to come down
	AbstractClass const * Target = nullptr; // the target it went up for
};
std::unordered_map<TechnoClass const *, Rates> rating;

bool Recounts(TechnoClass const * techno)
{
	auto const found = recounts.find(techno->GetTechnoType());
	return found != recounts.end() ? found->second : recountGeneral;
}

void Note_Holds()
{
	anyHold = holdGeneral[0] || holdGeneral[1] || holdGeneral[2] || holdGeneral[3];
	for (auto const & entry : holds) {
		for (int const key : entry.second.Key) {
			anyHold = anyHold || key == 1;
		}
	}
}

bool Holds_Key(TechnoTypeClass const * type, int key)
{
	auto const found = holds.find(type);
	if (found != holds.end() && found->second.Key[key] >= 0) {
		return found->second.Key[key] == 1;
	}
	return holdGeneral[key];
}

// The timer stands still a frame (when it is running and has time left).
void Hold(CDTimerClass & timer)
{
	if (timer.StartTime != -1 && timer.GetTimeLeft() > 0) {
		++timer.StartTime;
	}
}

// The engineer's repair being made: the building and the health it gets.
BuildingClass const * repairing = nullptr;
int repairedHealth = 0;

// An EngineerRepairAmount= as health points of a building of `strength`;
// -1 for full health.
int Points_Of(int amount, int strength)
{
	if (amount == 0) {
		return -1;
	}
	if (amount < 0) {
		return static_cast<int>(static_cast<double>(strength) * -amount / 100.0);
	}
	return amount;
}

} // namespace

void Read_Combat_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	aircraftScatter = ini->ReadBool("General", "AircraftFiringForceScatter", aircraftScatter);
	char value[0x80];
	if (ini->ReadString("General", "BerzerkTargeting", "", value, sizeof(value)) > 0) {
		int const mask = Delta3::House_Mask(value);
		if (mask >= 0) {
			berzerkHouses = mask;
		}
	}
	for (int i = 0; i < 4; ++i) {
		holdGeneral[i] = ini->ReadBool("General", holdKeys[i], holdGeneral[i]);
	}
	recountGeneral = ini->ReadBool("General", "RecountBurst", recountGeneral);
	Note_Holds();
}

void Read_Combat_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (ini->Exists(section, "RateDown.Delay") || ini->Exists(section, "RateDown.Reset")
		|| ini->Exists(section, "RateDown.Cover.Value") || ini->Exists(section, "RateDown.Cover.AmmoBelow")) {
		RateKeys & keys = rates[type];
		keys.Delay = ini->ReadInteger(section, "RateDown.Delay", keys.Delay);
		keys.Reset = ini->ReadBool(section, "RateDown.Reset", keys.Reset);
		keys.CoverValue = ini->ReadInteger(section, "RateDown.Cover.Value", keys.CoverValue);
		keys.CoverBelow = ini->ReadInteger(section, "RateDown.Cover.AmmoBelow", keys.CoverBelow);
	}
	if (ini->Exists(section, "RecountBurst")) {
		auto const found = recounts.find(type);
		recounts[type] = ini->ReadBool(section, "RecountBurst", found != recounts.end() ? found->second : recountGeneral);
	}
	bool given = false;
	for (char const * key : holdKeys) {
		given = given || ini->Exists(section, key);
	}
	if (given) {
		Holds & entry = holds[type];
		for (int i = 0; i < 4; ++i) {
			if (ini->Exists(section, holdKeys[i])) {
				entry.Key[i] = ini->ReadBool(section, holdKeys[i], holdGeneral[i]) ? 1 : 0;
			}
		}
		Note_Holds();
	}
	if (type->WhatAmI() == AbstractType::AircraftType && ini->Exists(section, "FiringForceScatter")) {
		auto const found = scatter.find(type);
		scatter[type] = ini->ReadBool(section, "FiringForceScatter", found != scatter.end() ? found->second : aircraftScatter);
	}
	bool const amount = ini->Exists(section, "EngineerRepairAmount");
	bool const sound = type->WhatAmI() == AbstractType::BuildingType && ini->Exists(section, "BuildingRepairedSound");
	if (!amount && !sound) {
		return;
	}
	RepairKeys & keys = repairs[type];
	keys.Amount = ini->ReadInteger(section, "EngineerRepairAmount", keys.Amount);
	if (sound) {
		char value[0x80];
		if (ini->ReadString(section, "BuildingRepairedSound", "", value, sizeof(value)) > 0) {
			keys.Sound = VocClass::FindIndex(value);
		}
	}
}

void Read_Combat_Weapon(WeaponTypeClass * weapon, INIClass * ini)
{
	if (!In_Series() || weapon == nullptr || ini == nullptr) {
		return;
	}
	if (ini->Exists(weapon->ID, "Bolt.FollowFLH")) {
		auto const found = boltFollows.find(weapon);
		bool const follows = found != boltFollows.end() ? found->second : true;
		boltFollows[weapon] = ini->ReadBool(weapon->ID, "Bolt.FollowFLH", follows);
	}
	if (!ini->Exists(weapon->ID, "Bolt.Duration")) {
		return;
	}
	auto const found = boltFrames.find(weapon);
	boltFrames[weapon] = ini->ReadInteger(weapon->ID, "Bolt.Duration", found != boltFrames.end() ? found->second : 17);
}

void Follow_Bolt(TechnoClass * techno, EBolt * bolt, int weaponIndex, WeaponTypeClass const * weapon)
{
	if (boltFollows.empty() || !In_Series() || techno == nullptr || bolt == nullptr) {
		return;
	}
	auto const found = boltFollows.find(weapon);
	if (found == boltFollows.end()) {
		return;
	}
	if (!found->second) {
		// A second bolt Delta 4 gave the vehicle lets go of it alone, then
		// gamemd's own frees the vehicle's slot.
		Delta4::Bolt_Gone(bolt);
		bolt->ClearOwner();
		return;
	}
	if (techno->WhatAmI() != AbstractType::Unit && techno->IsAlive) {
		followed[bolt] = Followed{techno, weaponIndex};
	}
}

bool Bolt_Source(EBolt const * bolt, CoordStruct * where)
{
	if (followed.empty()) {
		return false;
	}
	auto const found = followed.find(bolt);
	if (found == followed.end() || !found->second.Firer->IsAlive) {
		return false;
	}
	CoordStruct flh;
	found->second.Firer->GetFLH(&flh, found->second.WeaponIndex, CoordStruct{0, 0, 0}); // slot 44
	if (flh.X == 0 && flh.Y == 0 && flh.Z == 0) {
		return false; // as gamemd: a zero position is not taken
	}
	*where = flh;
	return true;
}

void Bolt_Gone(EBolt const * bolt)
{
	if (!followed.empty()) {
		followed.erase(bolt);
	}
}

void Drop_Followed(TechnoClass const * techno)
{
	for (auto at = followed.begin(); at != followed.end();) {
		if (at->second.Firer == techno) {
			at = followed.erase(at);
		} else {
			++at;
		}
	}
}

bool Firing_Scatters(TechnoClass const * aircraft)
{
	if (!In_Series() || aircraft == nullptr) {
		return true;
	}
	auto const found = scatter.find(aircraft->GetTechnoType());
	return found != scatter.end() ? found->second : aircraftScatter;
}

bool Berzerk_Refuses(TechnoClass const * techno, TechnoClass const * target)
{
	if (!In_Series() || berzerkHouses == Delta3::HousesAll || techno == nullptr || target == nullptr
		|| !techno->Berzerk) {
		return false;
	}
	return !Delta3::House_Affected(berzerkHouses, techno->Owner, target->Owner);
}

void Bolt_Duration(EBolt * bolt, WeaponTypeClass const * weapon)
{
	if (!In_Series() || bolt == nullptr || weapon == nullptr || boltFrames.empty()) {
		return;
	}
	auto const found = boltFrames.find(weapon);
	if (found == boltFrames.end()) {
		return;
	}
	int frames = found->second;
	if (frames < 1) {
		frames = 1;
	} else if (frames > 31) {
		frames = 31;
	}
	// Drawn while the lifetime is not 0, then halved: 2^(frames - 1)
	// lasts `frames` frames.
	bolt->Lifetime = static_cast<int>(1u << (frames - 1));
}

void Engineer_Repair(BuildingClass const * building, TechnoClass const * engineer)
{
	repairing = nullptr;
	if (!In_Series() || repairs.empty() || building == nullptr || engineer == nullptr) {
		return;
	}
	int const strength = building->Type->Strength;
	int points = -1;
	auto const own = repairs.find(building->Type);
	if (own != repairs.end()) {
		points = Points_Of(own->second.Amount, strength);
	}
	auto const theirs = repairs.find(engineer->GetTechnoType());
	if (theirs != repairs.end()) {
		int const other = Points_Of(theirs->second.Amount, strength);
		if (other >= 0 && (points < 0 || other < points)) {
			points = other;
		}
	}
	if (points < 0) {
		return;
	}
	int health = building->Health + points;
	if (health > strength) {
		health = strength;
	}
	repairing = building;
	repairedHealth = health;
}

int Repaired_Health(TechnoClass const * techno, int strength)
{
	if (repairing == nullptr || techno != repairing) {
		return strength;
	}
	repairing = nullptr;
	return repairedHealth;
}

int Repaired_Sound(TechnoClass const * techno, int sound)
{
	if (!In_Series() || repairs.empty() || techno == nullptr) {
		return sound;
	}
	auto const found = repairs.find(techno->GetTechnoType());
	return found != repairs.end() && found->second.Sound != -2 ? found->second.Sound : sound;
}

void Hold_Timers(TechnoClass * techno)
{
	if (!anyHold || !In_Series() || techno == nullptr) {
		return;
	}
	bool const emp = techno->IsUnderEMP();
	bool const temporal = techno->TemporalTargetingMe != nullptr;
	if (!emp && !temporal) {
		return;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if ((emp && Holds_Key(type, 0)) || (temporal && Holds_Key(type, 1))) {
		Hold(techno->RearmTimer);
	}
	if ((emp && Holds_Key(type, 2)) || (temporal && Holds_Key(type, 3))) {
		Hold(techno->ReloadTimer);
	}
}

void Recount_Burst(TechnoClass * techno, WeaponTypeClass const * weapon)
{
	if ((!recountGeneral && recounts.empty()) || !In_Series() || techno == nullptr || weapon == nullptr
		|| !Recounts(techno)) {
		return;
	}
	Bursts & entry = bursts[techno];
	if (entry.Last != nullptr && entry.Last != weapon) {
		techno->CurrentBurstIndex = 0;
	}
	entry.Last = weapon;
}

void Burst_Idle(TechnoClass * techno)
{
	if (bursts.empty() || !In_Series() || techno == nullptr) {
		return;
	}
	auto const found = bursts.find(techno);
	if (found == bursts.end()) {
		return;
	}
	Bursts & entry = found->second;
	if (techno->Target != nullptr) {
		entry.Idle = -1;
		return;
	}
	if (entry.Idle < 0) {
		entry.Idle = Unsorted::CurrentFrame;
		return;
	}
	int const rof = entry.Last != nullptr ? entry.Last->ROF : 0;
	if (Unsorted::CurrentFrame - entry.Idle > (rof > 30 ? rof : 30)) {
		techno->CurrentBurstIndex = 0;
	}
}

int Rate_Down(TechnoClass * techno, int rate)
{
	if (rates.empty() || !In_Series() || techno == nullptr) {
		return rate;
	}
	auto const found = rates.find(techno->GetTechnoType());
	if (found == rates.end()) {
		return rate;
	}
	RateKeys const & keys = found->second;
	Rates & state = rating[techno];
	if (keys.Reset && techno->Target == nullptr) {
		techno->GattlingValue = 0;
		techno->CurrentGattlingStage = 0;
	}
	if (keys.Delay > 0) {
		if (state.DownSince < 0) {
			state.DownSince = Unsorted::CurrentFrame;
		}
		if (Unsorted::CurrentFrame - state.DownSince < keys.Delay) {
			return RateHold;
		}
	}
	if (techno->Ammo < keys.CoverBelow) {
		return keys.CoverValue;
	}
	return rate;
}

void Rate_Up(TechnoClass * techno)
{
	if (rates.empty() || !In_Series() || techno == nullptr) {
		return;
	}
	auto const found = rates.find(techno->GetTechnoType());
	if (found == rates.end()) {
		return;
	}
	Rates & state = rating[techno];
	state.DownSince = -1;
	if (found->second.Reset && state.Target != nullptr && techno->Target != state.Target) {
		techno->GattlingValue = 0;
		techno->CurrentGattlingStage = 0;
	}
	state.Target = techno->Target;
}

void Reset_Combat()
{
	aircraftScatter = true;
	berzerkHouses = Delta3::HousesAll;
	scatter.clear();
	boltFrames.clear();
	repairs.clear();
	repairing = nullptr;
	repairedHealth = 0;
	for (bool & key : holdGeneral) {
		key = false;
	}
	holds.clear();
	anyHold = false;
	recountGeneral = false;
	recounts.clear();
	bursts.clear();
	rates.clear();
	rating.clear();
	boltFollows.clear();
	followed.clear();
}

} // namespace Delta6
} // namespace Library
