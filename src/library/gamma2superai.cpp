// Not game functions: library Gamma 2 (Ares 0.2), the superweapons'
// targeting keys: SW.AutoFire=, SW.ManualFire=, SW.ShowCameo=,
// SW.RequiresTarget=, SW.RequiresHouse=, SW.AITargeting= (docs/
// LIBRARIES.md, "Gamma 2"; see gamma2.h).
#include "library/gamma2.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/alpha3.h"
#include "library/gamma1.h"
#include "library/gamma11.h"
#include "library/gamma12.h"
#include "library/gamma12a.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "map/mapclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "text/stricmp.h"

#include <cctype>
#include <cstring>
#include <string>
#include <unordered_map>

namespace Library {
namespace Gamma2 {

namespace {

struct AIKeys
{
	bool AutoFire = false;    // SW.AutoFire=
	bool ManualFire = true;   // SW.ManualFire=
	bool ShowCameo = true;    // SW.ShowCameo=
	int RequiresTarget = -1;  // SW.RequiresTarget= (a mask; -1: the type's default)
	int RequiresHouse = -1;   // SW.RequiresHouse=
	int Targeting = -1;       // SW.AITargeting= (-1: the type's default)
};
std::unordered_map<std::string, AIKeys> Keys; // by the weapon's ID, upper case

std::string Upper(char const * text)
{
	std::string upper(text != nullptr ? text : "");
	for (char & c : upper) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return upper;
}

AIKeys const * Keys_Of(SuperWeaponTypeClass const * type)
{
	if (!In_Series() || type == nullptr) {
		return nullptr;
	}
	auto const found = Keys.find(Upper(type->ID));
	return found != Keys.end() ? &found->second : nullptr;
}

char * Trim(char * text)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	char * end = text + std::strlen(text);
	while (end > text && (end[-1] == ' ' || end[-1] == '\t')) {
		--end;
	}
	*end = '\0';
	return text;
}

int Mask(char * value, char const * const * names, int const * bits, int count)
{
	int mask = -1;
	for (char * piece = std::strtok(value, ","); piece != nullptr; piece = std::strtok(nullptr, ",")) {
		char const * const word = Trim(piece);
		for (int i = 0; i < count; ++i) {
			if (Game_stricmp(word, names[i]) == 0) {
				mask = (mask == -1 ? 0 : mask) | bits[i];
				break;
			}
		}
	}
	return mask;
}

bool Is_Zero(CellStruct const & cell)
{
	return cell.X == 0 && cell.Y == 0;
}

CellStruct Cell_Of(TechnoClass const * techno)
{
	CoordStruct where;
	techno->GetCoords(&where);
	return CellStruct{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
}

// The first techno on the cell (null: none).
TechnoClass * Techno_At(CellStruct const & cell)
{
	CellClass const * const there = MapClass::Instance.GetCellAt(cell);
	for (ObjectClass * object = there != nullptr ? there->FirstObject : nullptr; object != nullptr;
		 object = object->NextObject) {
		if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) {
			return static_cast<TechnoClass *>(object);
		}
	}
	return nullptr;
}

int Requires_Target(SuperWeaponTypeClass const * type)
{
	AIKeys const * const keys = Keys_Of(type);
	if (keys != nullptr && keys->RequiresTarget != -1) {
		return keys->RequiresTarget;
	}
	return type->Type == 10 ? Target_Buildings : -1; // the force shield: buildings
}

int Requires_House(SuperWeaponTypeClass const * type)
{
	AIKeys const * const keys = Keys_Of(type);
	int const mask = keys != nullptr && keys->RequiresHouse != -1 ? keys->RequiresHouse
		: type->Type == 10 ? Affects_Owner | Affects_Allies // the force shield: team
		: -1;
	return mask == 0 ? -1 : mask; // none: no requirement
}

} // namespace

int Required_Targets(SuperWeaponTypeClass const * type)
{
	return type != nullptr ? Requires_Target(type) : -1;
}

void Read_Super_AI_Keys(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	AIKeys & keys = Keys[Upper(section)];
	keys.AutoFire = ini->ReadBool(section, "SW.AutoFire", keys.AutoFire);
	keys.ManualFire = ini->ReadBool(section, "SW.ManualFire", keys.ManualFire);
	keys.ShowCameo = ini->ReadBool(section, "SW.ShowCameo", keys.ShowCameo);
	char value[0x100];
	// Gamma 7 (Ares 0.9): `none`, no restriction, the seventh.
	static char const * const Targets[7] = {"land", "water", "empty", "infantry", "units", "buildings", "none"};
	static int const TargetBits[7] = {Target_Land, Target_Water, Target_Empty, Target_Infantry, Target_Units,
		Target_Buildings, 0};
	if (ini->ReadString(section, "SW.RequiresTarget", "", value, sizeof value) > 0) {
		int const mask = Mask(value, Targets, TargetBits, Gamma7::Targets_Named());
		if (mask != -1) {
			keys.RequiresTarget = mask;
		}
	}
	static char const * const Houses[6] = {"none", "owner", "allies", "team", "enemies", "all"};
	static int const HouseBits[6] = {0, Affects_Owner, Affects_Allies, Affects_Owner | Affects_Allies, Affects_Enemies,
		Affects_Owner | Affects_Allies | Affects_Enemies};
	if (ini->ReadString(section, "SW.RequiresHouse", "", value, sizeof value) > 0) {
		int const mask = Mask(value, Houses, HouseBits, 6);
		if (mask != -1) {
			keys.RequiresHouse = mask;
		}
	}
	static char const * const Modes[12] = {"None", "LightningStorm", "Nuke", "PsychicDominator", "GeneticMutator",
		"ParaDrop", "ForceShield", "NoTarget", "Offensive", "Stealth", "Base", "Self"};
	if (ini->ReadString(section, "SW.AITargeting", "", value, sizeof value) > 0) {
		char const * const word = Trim(value);
		for (int i = 0; i < 12; ++i) {
			if (Game_stricmp(word, Modes[i]) == 0) {
				keys.Targeting = i;
				break;
			}
		}
	}
}

int AI_Targeting(SuperWeaponTypeClass const * type)
{
	if (!In_Series() || type == nullptr) {
		return Targeting_None;
	}
	// Gamma 12 (Ares 3.0): DropPod, LightningRandom, Attack, LowPower,
	// LowPowerAttack.
	int const fresh = Gamma12::AI_Mode(type);
	if (fresh != -1) {
		return fresh;
	}
	// Gamma 11 (Ares 2.0): IronCurtain.
	int const curtain = Gamma11::AI_Mode(type);
	if (curtain != -1) {
		return curtain;
	}
	// Gamma 7 (Ares 0.9): MultiMissile, HunterSeeker, EnemyBase.
	int const own = Gamma7::AI_Mode(type);
	if (own != -1) {
		return own;
	}
	AIKeys const * const keys = Keys_Of(type);
	if (keys != nullptr && keys->Targeting != -1) {
		return keys->Targeting;
	}
	switch (type->Type) {
	case 0:
		return Targeting_Nuke;
	case 2:
		return Targeting_LightningStorm;
	case 5:
	case 6:
	case 8:
	case 11:
		return Targeting_ParaDrop;
	case 7:
		return Targeting_PsychicDominator;
	case 9:
		return Targeting_GeneticMutator;
	case 10:
		return Targeting_ForceShield;
	case -1:
		// Gamma 1's new types.
		switch (Gamma1::New_Kind(type)) {
		case 1:
			return Targeting_Stealth;     // SonarPulse
		case 2:
			return Targeting_Offensive;   // GenericWarhead
		case 3:
			return Targeting_ParaDrop;    // UnitDelivery
		case 4:
			// DropPod (Gamma 6; Ares 3.0: its own mode).
			return Gamma12::In_Series() ? static_cast<int>(Gamma12::Targeting_DropPod)
										: static_cast<int>(Targeting_ParaDrop);
		case 5:
			// HunterSeeker (Gamma 6; Ares 0.9: its own mode).
			return Gamma7::In_Series() ? static_cast<int>(Gamma7::Targeting_HunterSeeker)
									   : static_cast<int>(Targeting_NoTarget);
		case 6:
			return Targeting_None;        // EMPulse (Gamma 6)
		default:
			// Gamma 12 (Ares 3.0): Type=Battery LowPower.
			return Gamma12::Is_Battery(type) ? static_cast<int>(Gamma12::Targeting_LowPower)
											 : static_cast<int>(Targeting_None);
		}
	default:
		// The iron curtain (Gamma 11: its own mode), the chronosphere and
		// its warp.
		return Gamma11::Default_Mode(type, Targeting_None);
	}
}

bool AI_Target(HouseClass const * house, SuperClass const * super, CellStruct & cell)
{
	cell = CellStruct{0, 0};
	if (house == nullptr || super == nullptr || super->Type == nullptr) {
		return false;
	}
	SuperWeaponTypeClass const * const type = super->Type;
	// Gamma 12 (Ares 3.0): its modes.
	int const fresh = Gamma12::AI_Cell(house, super, cell);
	if (fresh != -1) {
		return fresh == 1;
	}
	// Gamma 7 (Ares 0.9): MultiMissile, HunterSeeker and EnemyBase.
	int const own = Gamma7::AI_Cell(house, super, cell);
	if (own != -1) {
		return own == 1;
	}
	switch (AI_Targeting(type)) {
	case Targeting_NoTarget:
		return true;
	case Targeting_Offensive:
		if (house->EnemyHouseIndex == -1) {
			return false;
		}
		if (house->PreferredTargetType == 1) {
			house->PickIonCannonTarget(&cell);
		} else {
			house->PickTargetByType(&cell, house->PreferredTargetType);
		}
		return !Is_Zero(cell);
	case Targeting_Stealth: {
		// Gamma 7 (Ares 0.9): the AI's own keys.
		int const targets = Gamma7::AI_Requires_Target(type, Requires_Target(type));
		int const required = Gamma7::AI_Requires_House(type, Requires_House(type));
		int const houses = required != -1 ? required : Affects_Enemies;
		for (int i = 0; i < TechnoClass::Array.Count; ++i) {
			TechnoClass const * const techno = TechnoClass::Array.Items[i];
			if (techno == nullptr || !techno->IsAlive || techno->InLimbo || techno->CloakState != 2) {
				continue;
			}
			if (!House_Allowed(houses, house, techno->Owner)) {
				continue;
			}
			CellStruct const at = Cell_Of(techno);
			CellClass const * const there = MapClass::Instance.GetCellAt(at);
			bool const water = there != nullptr && there->Land == LandType::Water;
			if (targets != -1 && !Target_Allowed(targets, water, techno->WhatAmI())) {
				continue;
			}
			if (Gamma7::AI_Skips(house, techno, &at)) {
				continue;
			}
			cell = at;
			return true;
		}
		return false;
	}
	case Targeting_Base:
		house->GetBaseCenter(&cell);
		return !Is_Zero(cell);
	case Targeting_Self: {
		int const index = type->ArrayIndex;
		for (int i = 0; i < BuildingClass::Array.Count; ++i) {
			BuildingClass const * const building = BuildingClass::Array.Items[i];
			if (building == nullptr || building->Owner != house || !building->IsAlive || building->InLimbo
				|| building->Type == nullptr) {
				continue;
			}
			// Gamma 7 (Ares 0.9): a SuperWeapons= list too, and powered.
			if ((building->Type->SuperWeapon == index || building->Type->SuperWeapon2 == index
					|| Gamma7::Listed_Super(building->Type, index))
				&& (!Gamma7::In_Series() || building->HasPower)) {
				// Gamma 6 (Ares 0.8, migration: "now centers on the firing
				// building instead of using the origin"): the origin
				// before.
				cell = Gamma6::In_Series() ? Cell_Of(building) : CellStruct{0, 0};
				return true;
			}
		}
		return false;
	}
	default:
		return false;
	}
}

bool AI_Fire(HouseClass * house, SuperClass * super)
{
	if (!In_Series() || house == nullptr || super == nullptr) {
		return false;
	}
	// Gamma 7 (Ares 0.9): a mode that needs a favourite enemy waits for
	// one; the weapon is noted for its requirements and extras.
	// Gamma 12 (Ares 3.0): SW.AITargeting.Constraints= instead.
	if (Gamma12::In_Series() ? Gamma12::AI_Holds(house, super) : Gamma7::AI_Holds(house, super)) {
		return true;
	}
	Gamma7::AI_Begin(house, super);
	// Gamma 12 (Ares 3.0): SW.AITargeting.Preference= while its cell is set.
	CellStruct preferred;
	if (Gamma12::Preferred_Cell(house, super, preferred)) {
		house->Fire_SW(house->Supers.FindItemIndex(super), preferred);
		Gamma7::AI_End();
		return true;
	}
	int const mode = AI_Targeting(super->Type);
	switch (mode) {
	case Targeting_Nuke:
		Alpha3::AI_Fire_As(house, super, 0);
		break;
	case Targeting_LightningStorm:
		Alpha3::AI_Fire_As(house, super, 2);
		break;
	case Targeting_PsychicDominator:
		Alpha3::AI_Fire_As(house, super, 7);
		break;
	case Targeting_GeneticMutator:
		Alpha3::AI_Fire_As(house, super, 9);
		break;
	case Targeting_ParaDrop:
		Alpha3::AI_Fire_As(house, super, 5);
		break;
	case Targeting_ForceShield:
		Alpha3::AI_Fire_As(house, super, 10);
		break;
	case Targeting_None:
	case Gamma11::Targeting_IronCurtain: // only for team script 55
		break;
	default: {
		CellStruct cell;
		if (AI_Target(house, super, cell)) {
			house->Fire_SW(house->Supers.FindItemIndex(super), cell);
		}
		break;
	}
	}
	Gamma7::AI_End();
	return true;
}

bool Auto_Fire(HouseClass * house, SuperClass * super)
{
	AIKeys const * const keys = super != nullptr ? Keys_Of(super->Type) : nullptr;
	if (keys == nullptr || !keys->AutoFire || house == nullptr || !house->IsControlledByHuman()) {
		return false;
	}
	if (!super->IsPresent || !super->IsReady || super->IsSuspended) {
		return false;
	}
	return AI_Fire(house, super);
}

bool No_Manual_Fire(SuperWeaponTypeClass const * type)
{
	AIKeys const * const keys = Keys_Of(type);
	// Gamma 12A (Antares): without SW.AutoFire= too.
	return keys != nullptr && (keys->AutoFire || !Gamma12A::Auto_Fire_Needed()) && !keys->ManualFire;
}

bool Hidden_Cameo(AbstractType kind, int index)
{
	if (!In_Series() || kind != AbstractType::Special || index < 0 || index >= SuperWeaponTypeClass::Array.Count) {
		return false;
	}
	AIKeys const * const keys = Keys_Of(SuperWeaponTypeClass::Array.Items[index]);
	// Gamma 12A (Antares): without SW.AutoFire= too.
	return keys != nullptr && (keys->AutoFire || !Gamma12A::Auto_Fire_Needed()) && !keys->ShowCameo;
}

bool Cannot_Fire_At(SuperWeaponTypeClass const * type, HouseClass const * firer, CellStruct const & cell)
{
	if (!In_Series() || type == nullptr) {
		return false;
	}
	int const targets = Requires_Target(type);
	int const houses = Requires_House(type);
	if (targets == -1 && houses == -1) {
		return false;
	}
	CellClass const * const there = MapClass::Instance.GetCellAt(cell);
	bool const water = there != nullptr && there->Land == LandType::Water;
	TechnoClass const * const techno = Techno_At(cell);
	if (targets != -1 && !Target_Allowed(targets, water, techno != nullptr ? techno->WhatAmI() : AbstractType::None)) {
		return true;
	}
	return houses != -1 && (techno == nullptr || !House_Allowed(houses, firer, techno->Owner));
}

void Reset_Super_AI()
{
	Keys.clear();
}

} // namespace Gamma2
} // namespace Library
