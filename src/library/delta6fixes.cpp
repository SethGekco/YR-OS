// Library Delta 6 (Phobos 0.5): small vanilla fixes that need a question
// of their own; delta6.h.
//
// No_Threat (TechnoClass::GetThreatValue): a NeedsEngineer= building
// owned by a MultiplayPassive= house poses no threat, whatever its
// ThreatPosed=. Modelled: asked where gamemd reads the type's
// ThreatPosed=; a garrisoned or bunker building keeps gamemd's value.
//
// Share_Health (UnitClass::TryToDeploy, BuildingClass's undeploy): the
// health a vehicle deploying into its DeploysInto= building, or a
// building undeploying into its UndeploysInto= vehicle, keeps. gamemd
// takes the health's share of Strength through the x87 and truncates it,
// so a damaged one loses a point (333 of 1,000 comes out 332). Modelled:
// Delta 6 works it out in whole numbers, health times the new Strength
// over the old, truncated (the same Strength keeps the same health); at
// least 1, as gamemd.
//
// Charges_Ally (FootClass::Mission_Guard and Mission_AreaGuard): an
// ElectricAssault= foot with nothing to do charges an Overpowerable=
// building of an ally beside it too, not only one of its own house.
//
// Secondary_Land_Only ([General] SecondaryFireSequenceLandOnly=, yes):
// Delta 4's swap of SecondaryFire / SecondaryProne for WetAttack in water
// (Wet_Sequence); =no gives gamemd's sequences back.
//
// Controlled_MCV_Deploys ([General] AllowDeployControlledMCV=, no): a
// mind-controlled vehicle that deploys into a ConstructionYard= building
// may (TechnoClass::CanDeploySlashUnload; gamemd refuses).
//
// Deploy_Sound ([AudioVisual] DeploySound=): Tiberian Sun's sound for a
// deploy order (Game::DeploySelected, the D key or the command bar's
// button). gamemd keeps the rules' field (+0x72C) but never reads the key,
// so it stays -1 and nothing plays.
//
// Observer_Sees_Bombs (Phobos 0.6, "Observer can see IvanBomb that's
// attached by any house"; BombListClass::Update): every 45 frames a bomb
// is marked seen when the current player's house owns it or one of the
// player's detectors is within its BombSight=; an observer owns none and
// has no detectors, so it saw none. From Delta 6 the observer sees every
// bomb (as Delta 4 lets it see the cloaked and the disguised).

#include "library/delta6.h"

#include "airstrike/airstrikeclass.h"
#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "ini/cciniclass.h"
#include "housetype/housetypeclass.h"
#include "cell/cellclass.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "scenario/scenarioclass.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"
#include "types/technotypeclass.h"
#include "foot/footclass.h"
#include "unittype/unittypeclass.h"
#include "unit/unitclass.h"

namespace Library {
namespace Delta6 {

bool No_Threat(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr || techno->WhatAmI() != AbstractType::Building) {
		return false;
	}
	BuildingClass const * const building = static_cast<BuildingClass const *>(techno);
	return building->Type != nullptr && building->Type->NeedsEngineer && techno->Owner != nullptr
		&& techno->Owner->Type != nullptr && techno->Owner->Type->MultiplayPassive;
}

bool Observer_Sees_Bombs()
{
	return In_Series() && Delta4::Observer_Watching();
}

bool Charges_Ally(TechnoClass const * foot, TechnoClass const * building)
{
	return In_Series() && foot != nullptr && building != nullptr && foot->Owner != nullptr
		&& building->Owner != nullptr && foot->Owner->IsAlliedWith(building->Owner);
}

bool Quiet_Hit(HouseClass const * owner, AbstractClass const * attacker, int damage)
{
	if (!In_Series() || attacker == nullptr || owner == nullptr) {
		return false;
	}
	return damage <= 0 || owner->IsAlliedWith(attacker->GetOwningHouse());
}

bool Strike_Owner(ObjectClass const * building, AirstrikeClass const * strike)
{
	return In_Series() && strike != nullptr && strike->Target != building; // +0x50
}

namespace {

// Barrel_Note's record: the type, the barrel's four values (travel,
// compress, hold, recover) and which were its own.
TechnoTypeClass const * BarrelType = nullptr;
int BarrelValue[4] = {0, 0, 0, 0};
bool BarrelOwn[4] = {false, false, false, false};

} // namespace

void Barrel_Note(TechnoTypeClass const * type)
{
	BarrelType = nullptr;
	if (!In_Series()) {
		return;
	}
	TurretControl const & barrel = type->BarrelAnimData; // +0xCB8
	TurretControl const & turret = type->TurretAnimData; // +0xCA4
	BarrelValue[0] = barrel.Travel;
	BarrelValue[1] = barrel.CompressFrames;
	BarrelValue[2] = barrel.HoldFrames;
	BarrelValue[3] = barrel.RecoverFrames;
	BarrelOwn[0] = barrel.Travel != turret.Travel;
	BarrelOwn[1] = barrel.CompressFrames != turret.CompressFrames;
	BarrelOwn[2] = barrel.HoldFrames != turret.HoldFrames;
	BarrelOwn[3] = barrel.RecoverFrames != turret.RecoverFrames;
	BarrelType = type;
}

void Barrel_Keep(TechnoTypeClass * type, INIClass * ini, char const * section)
{
	if (BarrelType != type) {
		return;
	}
	BarrelType = nullptr;
	static char const * const keys[4] = {"BarrelTravel", "BarrelCompressFrames", "BarrelHoldFrames",
		"BarrelRecoverFrames"};
	TurretControl & barrel = type->BarrelAnimData;
	int * const fields[4] = {&barrel.Travel, &barrel.CompressFrames, &barrel.HoldFrames, &barrel.RecoverFrames};
	for (int i = 0; i < 4; ++i) {
		if (BarrelOwn[i] && !ini->Exists(section, keys[i])) {
			*fields[i] = BarrelValue[i];
		}
	}
}

bool Cannot_Move(FootClass const * foot)
{
	if (!In_Series() || foot->WhatAmI() != AbstractType::Unit) {
		return false;
	}
	UnitTypeClass const * const type = static_cast<UnitClass const *>(foot)->Type;
	if (type->Speed == 0) {
		return true;
	}
	LandType const restricted = type->MovementRestrictedTo;
	if (static_cast<int>(restricted) == -1) {
		return false;
	}
	CellClass const * const here = foot->GetCell();
	for (int facing = 0; facing < 8; ++facing) {
		CellClass const * const next = here->GetNeighbourCell(static_cast<FacingType>(facing));
		if (next != nullptr && (next->Land == restricted || next->Land == LandType::Tunnel)) {
			return false;
		}
	}
	return true;
}

bool Hidden_Section(float x, float y, float z)
{
	return In_Series() && x == 0.0f && y == 0.0f && z == 0.0f;
}

namespace {
bool PreventScatter = false; // [CombatDamage] Warhead.PreventScatter=
bool SecondaryLandOnly = true; // [General] SecondaryFireSequenceLandOnly=
bool DeployControlledMCV = false; // [General] AllowDeployControlledMCV=
int DeploySound = -1;             // [AudioVisual] DeploySound=
} // namespace

void Read_Scatter_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	PreventScatter = ini->ReadBool("CombatDamage", "Warhead.PreventScatter", PreventScatter);
	SecondaryLandOnly = ini->ReadBool("General", "SecondaryFireSequenceLandOnly", SecondaryLandOnly);
	DeployControlledMCV = ini->ReadBool("General", "AllowDeployControlledMCV", DeployControlledMCV);
	char value[0x80];
	if (ini->ReadString("AudioVisual", "DeploySound", "", value, sizeof(value)) > 0) {
		DeploySound = VocClass::FindIndex(value);
	}
}

int Deploy_Sound(int sound)
{
	return In_Series() && DeploySound != -1 ? DeploySound : sound;
}

bool Controlled_MCV_Deploys()
{
	return In_Series() && DeployControlledMCV;
}

bool Secondary_Land_Only()
{
	return !In_Series() || SecondaryLandOnly;
}

bool Prevent_Scatter_Default()
{
	return In_Series() && PreventScatter;
}

void Reset_Scatter()
{
	PreventScatter = false;
	SecondaryLandOnly = true;
	DeployControlledMCV = false;
	DeploySound = -1;
}

bool Scenery_Disguise(TechnoClass const * techno)
{
	if (!In_Series() || techno->IsClearlyVisibleTo(HouseClass::CurrentPlayer)) { // slot 272
		return false;
	}
	ObjectTypeClass const * const disguise = techno->GetDisguise(true); // slot 51
	return disguise != nullptr
		&& (disguise->WhatAmI() == AbstractType::OverlayType || disguise->WhatAmI() == AbstractType::TerrainType);
}

bool Amphibious_Enters(int zone)
{
	return In_Series() && (zone == 3 || zone == 4);
}

bool Spawn_Home(TechnoClass const * owner, int dx, int dy)
{
	if (!In_Series() || owner->WhatAmI() != AbstractType::Building) {
		return false;
	}
	BuildingTypeClass const * const type = static_cast<BuildingClass const *>(owner)->Type; // +0x520
	return dx >= 0 && dy >= 0 && dx < type->GetFoundationWidth() && dy < type->GetFoundationHeight(false);
}

unsigned Tree_Bits(CellClass const * cell)
{
	if (!In_Series() || cell == nullptr) {
		return 0;
	}
	unsigned bits = 0;
	for (ObjectClass const * object = cell->FirstObject; object != nullptr; object = object->NextObject) { // +0xE4; +0x30
		if (object->WhatAmI() != AbstractType::Terrain || Delta3::Passable_Terrain(object)) {
			continue;
		}
		TerrainTypeClass const * const type = static_cast<TerrainClass const *>(object)->Type;
		if (type == nullptr) {
			continue;
		}
		int const taken = ScenarioClass::Instance->Theater == 1 ? type->SnowOccupationBits // +0x1258; +0x2AC
			: type->TemperateOccupationBits; // +0x2A8
		bits |= static_cast<unsigned>(taken & 7) << 2; // 1, 2, 4 -> 0x4, 0x8, 0x10
	}
	return bits;
}

void Keep_Selected(TechnoClass * techno, bool wasSelected)
{
	if (In_Series() && wasSelected && techno != nullptr && !techno->IsSelected && techno->IsAlive
		&& techno->Owner == HouseClass::CurrentPlayer) {
		techno->Select(); // slot 83
	}
}

int Share_Health(int health, int from, int to, int gamemd)
{
	if (!In_Series() || from <= 0 || health <= 0) {
		return gamemd;
	}
	long long const share = static_cast<long long>(health) * to / from;
	return share < 1 ? 1 : static_cast<int>(share);
}

} // namespace Delta6
} // namespace Library
