// Library Delta 6 (Phobos 0.5): small keys of the 0.5 page; delta6.h.
//
// - [BuildingType] DisableDamageSound= (no): the building's damage sounds
//   are not played: its own DamageSound= (TechnoClass::ReceiveDamage, on
//   a hit that changes no state) and [AudioVisual] BuildingDamageSound=
//   (BuildingClass::ReceiveDamage, turning yellow or red).
// - [BuildingType] PowerPlant.DamageFactor= (1.0): a damaged plant gives
//   its output less the part its health lost, times the factor, at least
//   0 (BuildingClass::GetPowerOutput); not given, gamemd's output by the
//   health share.
// - [General] AnimCraterDestroyTiberium= (yes) and an AnimType's own
//   Crater.DestroyTiberium= (artmd.ini): no, a Crater=yes animation leaves
//   the ore of its cell (AnimClass's crater; gamemd takes 6 off it).
// - [Warhead] CanKill= (yes): no, its damage leaves at least 1 health
//   (ObjectClass::ReceiveDamage; a target already at 1 takes nothing).
// - [TechnoType] InitialSpawnsNumber= (empty: full): a carrier starts
//   with that many spawns of its SpawnsNumber=, the other nodes empty and
//   rebuilt after RegenRate= as a lost spawn's are (modelled); above
//   SpawnsNumber= (or below 0) it starts full (SpawnManagerClass's
//   constructor).
// - [VoxelAnim] Trailer.SpawnDelay= (2): a debris piece's trailer on the
//   frames that are a multiple of it (VoxelAnimClass::Update; gamemd's
//   every other frame); below 1 counts as 1 (modelled).
// - [CombatDamage] AllowBerzerkOnAllies= (no): yes, a Psychedelic=
//   warhead sends an ally's techno berserk too (TechnoClass::ReceiveDamage
//   returns for an ally in gamemd).
// - [General] DefaultToGuardArea= (no): the default of a TechnoType's
//   DefaultToGuardArea= where its own sections never give it (modelled:
//   set as each type is read, after [General]).
// - [VehicleType] BunkerableAnyway= (no): yes, a Bunkerable= vehicle may
//   enter a tank bunker without a turret, a turret weapon or a SpeedType
//   other than Hover (TechnoClass::CanEnterBunker); one a squid holds still
//   may not.
// - [General] and a VehicleType's NoTurret.TrackTarget= (no): yes, a
//   vehicle without a turret turns to its target while its weapon rearms
//   too, when it is not on its way (UnitClass::UpdateFiring; gamemd only
//   once the weapon may fire again). A jumpjet's OmniFire weapon is not
//   counted (no OmniFire.TurnToTarget= here).
// - [General] and a BuildingType's BuildingRadioLink.SyncOwner= (yes): no,
//   a building changing hands keeps its radio-linked units' owners; they
//   are told to leave and unlinked as gamemd tells those that do not stand
//   at the dock (BuildingClass::SetOwningHouse).
// - A Factory=InfantryType BuildingType's BarracksExitCell= (X,Y; not
//   given: gamemd's GDIBarracks 1,2, NODBarracks 2,2, YuriBarracks 2,1):
//   the foundation cell its soldiers leave by, in place of those, and the
//   cell where its ExitCoord= applies (BuildingClass::FindExitCell and the
//   kick out's exit point).
// The output and the damage are whole numbers, the plant's cut (modelled).

#include "library/delta6.h"

#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "voxelanim/voxelanimtypeclass.h"

#include <cstdio>
#include <unordered_map>
#include <unordered_set>

namespace Library {
namespace Delta6 {

namespace {

bool CraterTiberium = true; // [General] AnimCraterDestroyTiberium=
bool BerzerkAllies = false; // [CombatDamage] AllowBerzerkOnAllies=
bool GuardArea = false;     // [General] DefaultToGuardArea=
std::unordered_set<TechnoTypeClass const *> guardGiven; // DefaultToGuardArea= given in a section of the type's
std::unordered_set<TechnoTypeClass const *> quiet;
std::unordered_set<TechnoTypeClass const *> bunkerAnyway; // BunkerableAnyway=yes
bool trackGeneral = false; // [General] NoTurret.TrackTarget=
bool syncGeneral = true;   // [General] BuildingRadioLink.SyncOwner=
struct ExitOffset
{
	int X;
	int Y;
};
std::unordered_map<TechnoTypeClass const *, ExitOffset> exitCells; // BarracksExitCell=
std::unordered_map<TechnoTypeClass const *, bool> syncs;
std::unordered_map<TechnoTypeClass const *, bool> tracks;
std::unordered_map<TechnoTypeClass const *, double> plantFactor;
std::unordered_map<AnimTypeClass const *, bool> craters;
std::unordered_set<WarheadTypeClass const *> spare;
std::unordered_map<VoxelAnimTypeClass const *, int> trailerDelay;
std::unordered_map<TechnoTypeClass const *, int> initialSpawns;

// InitialSpawnsNumber= given and not empty.
bool Given_Spawns(INIClass * ini, char const * section)
{
	char value[32];
	return ini->ReadString(section, "InitialSpawnsNumber", "", value, sizeof(value)) > 0;
}

} // namespace

void Read_Keys_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	CraterTiberium = ini->ReadBool("General", "AnimCraterDestroyTiberium", CraterTiberium);
	BerzerkAllies = ini->ReadBool("CombatDamage", "AllowBerzerkOnAllies", BerzerkAllies);
	GuardArea = ini->ReadBool("General", "DefaultToGuardArea", GuardArea);
	trackGeneral = ini->ReadBool("General", "NoTurret.TrackTarget", trackGeneral);
	syncGeneral = ini->ReadBool("General", "BuildingRadioLink.SyncOwner", syncGeneral);
}

bool Berzerk_Allies()
{
	return In_Series() && BerzerkAllies;
}

bool Barracks_Exit(BuildingClass const * building, TechnoClass const * techno, int * x, int * y)
{
	if (exitCells.empty() || !In_Series() || building == nullptr || building->Type == nullptr
		|| building->Type->Factory != AbstractType::InfantryType
		|| (techno != nullptr && techno->WhatAmI() != AbstractType::Infantry)) {
		return false;
	}
	auto const found = exitCells.find(building->Type);
	if (found == exitCells.end()) {
		return false;
	}
	*x = found->second.X;
	*y = found->second.Y;
	return true;
}

bool Syncs_Links(TechnoClass const * building)
{
	if (!In_Series() || building == nullptr) {
		return true;
	}
	auto const found = syncs.find(building->GetTechnoType());
	return found != syncs.end() ? found->second : syncGeneral;
}

bool Tracks_Target(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr || techno->GetTechnoType()->Turret) {
		return false;
	}
	auto const found = tracks.find(techno->GetTechnoType());
	return found != tracks.end() ? found->second : trackGeneral;
}

bool Bunkerable_Anyway(TechnoClass const * techno)
{
	return !bunkerAnyway.empty() && In_Series() && techno != nullptr && bunkerAnyway.count(techno->GetTechnoType()) != 0;
}

void Read_Keys_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (type->WhatAmI() == AbstractType::BuildingType && ini->Exists(type->ID, "BarracksExitCell")) {
		char value[64];
		int x = 0;
		int y = 0;
		if (ini->ReadString(type->ID, "BarracksExitCell", "", value, sizeof(value)) > 0
			&& std::sscanf(value, "%d , %d", &x, &y) == 2) {
			exitCells[type] = ExitOffset{x, y};
		} else {
			exitCells.erase(type);
		}
	}
	if (type->WhatAmI() == AbstractType::BuildingType && ini->Exists(type->ID, "BuildingRadioLink.SyncOwner")) {
		auto const found = syncs.find(type);
		syncs[type] = ini->ReadBool(type->ID, "BuildingRadioLink.SyncOwner",
			found != syncs.end() ? found->second : syncGeneral);
	}
	if (type->WhatAmI() == AbstractType::UnitType && ini->Exists(type->ID, "NoTurret.TrackTarget")) {
		auto const found = tracks.find(type);
		tracks[type] = ini->ReadBool(type->ID, "NoTurret.TrackTarget", found != tracks.end() ? found->second : trackGeneral);
	}
	if (type->WhatAmI() == AbstractType::UnitType && ini->Exists(type->ID, "BunkerableAnyway")) {
		if (ini->ReadBool(type->ID, "BunkerableAnyway", bunkerAnyway.count(type) != 0)) {
			bunkerAnyway.insert(type);
		} else {
			bunkerAnyway.erase(type);
		}
	}
	if (ini->Exists(type->ID, "DefaultToGuardArea")) {
		guardGiven.insert(type);
	} else if (guardGiven.count(type) == 0) {
		type->DefaultToGuardArea = GuardArea;
	}
	if (Given_Spawns(ini, type->ID)) {
		initialSpawns[type] = ini->ReadInteger(type->ID, "InitialSpawnsNumber", -1);
	} else if (ini->Exists(type->ID, "InitialSpawnsNumber")) {
		initialSpawns.erase(type); // given empty: full
	}
	if (type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	if (ini->Exists(type->ID, "DisableDamageSound")) {
		if (ini->ReadBool(type->ID, "DisableDamageSound", false)) {
			quiet.insert(type);
		} else {
			quiet.erase(type);
		}
	}
	if (ini->Exists(type->ID, "PowerPlant.DamageFactor")) {
		auto const found = plantFactor.find(type);
		plantFactor[type] = ini->ReadDouble(type->ID, "PowerPlant.DamageFactor",
			found != plantFactor.end() ? found->second : 1.0);
	}
}

void Read_Keys_Anim(AnimTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "Crater.DestroyTiberium")) {
		return;
	}
	auto const found = craters.find(type);
	craters[type] = ini->ReadBool(type->ID, "Crater.DestroyTiberium", found != craters.end() ? found->second : CraterTiberium);
}

void Read_Keys_Warhead(WarheadTypeClass * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr || !ini->Exists(warhead->ID, "CanKill")) {
		return;
	}
	if (ini->ReadBool(warhead->ID, "CanKill", true)) {
		spare.erase(warhead);
	} else {
		spare.insert(warhead);
	}
}

void Read_Voxel_Keys(VoxelAnimTypeClass * type, char const * section, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(section, "Trailer.SpawnDelay")) {
		return;
	}
	auto const found = trailerDelay.find(type);
	trailerDelay[type] = ini->ReadInteger(section, "Trailer.SpawnDelay", found != trailerDelay.end() ? found->second : 2);
}

int Trailer_Delay(VoxelAnimTypeClass const * type)
{
	if (!In_Series()) {
		return 2;
	}
	auto const found = trailerDelay.find(type);
	int const delay = found != trailerDelay.end() ? found->second : 2;
	return delay < 1 ? 1 : delay;
}

int Initial_Spawns(TechnoClass const * owner, int count)
{
	if (!In_Series() || owner == nullptr) {
		return count;
	}
	auto const found = initialSpawns.find(owner->GetTechnoType());
	if (found == initialSpawns.end() || found->second < 0 || found->second > count) {
		return count;
	}
	return found->second;
}

bool Quiet_Damage(TechnoClass const * techno)
{
	return In_Series() && techno != nullptr && quiet.count(techno->GetTechnoType()) != 0;
}

int Plant_Output(BuildingClass const * building, int output, int gamemd)
{
	if (!In_Series() || building == nullptr) {
		return gamemd;
	}
	auto const found = plantFactor.find(building->Type);
	if (found == plantFactor.end()) {
		return gamemd;
	}
	double const lost = output - output * building->GetHealthPercentage();
	int const left = static_cast<int>(output - lost * found->second);
	return left < 0 ? 0 : left;
}

bool Crater_Destroys(AnimTypeClass const * type)
{
	if (!In_Series()) {
		return true;
	}
	auto const found = craters.find(type);
	return found != craters.end() ? found->second : CraterTiberium;
}

int Spared_Damage(WarheadTypeClass const * warhead, int health, int damage)
{
	if (!In_Series() || warhead == nullptr || damage < health || spare.count(warhead) == 0) {
		return damage;
	}
	return health - 1;
}

void Reset_Keys()
{
	CraterTiberium = true;
	BerzerkAllies = false;
	GuardArea = false;
	guardGiven.clear();
	quiet.clear();
	bunkerAnyway.clear();
	trackGeneral = false;
	tracks.clear();
	syncGeneral = true;
	syncs.clear();
	exitCells.clear();
	plantFactor.clear();
	craters.clear();
	spare.clear();
	trailerDelay.clear();
	initialSpawns.clear();
}

} // namespace Delta6
} // namespace Library
