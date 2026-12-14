// Library Gamma 12 (Ares 3.0): the super weapons' AI targeting
// (new/superweapons/targeting, messages; gamma12.h): constraints and
// preferences, the modes DropPod, LightningRandom, Attack, LowPower and
// LowPowerAttack, SW.UseAITargeting= and Message.CannotFire=.

#include "library/gamma12.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/gamma2.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "scenario/scenarioclass.h"
#include "super/lightningstorm.h"
#include "super/psydom.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"

#include <cctype>
#include <cstring>
#include <string>
#include <unordered_map>

namespace Library {
namespace Gamma12 {

namespace {

struct AIKeys
{
	int Mode = -1;              // SW.AITargeting= of the 3.0 modes (-1: another)
	int Constraints = -1;       // SW.AITargeting.Constraints= (-1: by the mode)
	int Preference = -1;        // SW.AITargeting.Preference= (-1: by the mode)
	bool UseAI = false;         // SW.UseAITargeting=
	std::string CannotFire;     // Message.CannotFire= (empty: MSG:CannotFire)
};
std::unordered_map<SuperWeaponTypeClass const *, AIKeys> Keys;

// SW.UseAITargeting='s aim under way: the house whose Fire_SW only notes
// the cell.
HouseClass const * Aiming = nullptr;
bool Aimed = false;
CellStruct AimedCell{0, 0};

AIKeys const * Keys_Of(SuperWeaponTypeClass const * type)
{
	if (Keys.empty() || type == nullptr) {
		return nullptr;
	}
	auto const found = Keys.find(type);
	return found != Keys.end() ? &found->second : nullptr;
}

std::string Upper(char const * text)
{
	std::string out;
	for (; *text != '\0'; ++text) {
		if (*text != ' ' && *text != '\t') {
			out += static_cast<char>(std::toupper(static_cast<unsigned char>(*text)));
		}
	}
	return out;
}

bool Is_Zero(CellStruct const & cell)
{
	return cell.X == 0 && cell.Y == 0;
}

bool Low_Power(HouseClass const * house)
{
	int const output = house->PowerOutput;
	int const drain = house->PowerDrain;
	return output < drain && drain != 0;
}

bool Recently_Attacked(HouseClass const * house)
{
	// gamemd's own AI counts 900 frames as recent (HouseClass::AI_Think).
	return house->LATime != 0 && house->LATime + 900 > Unsorted::CurrentFrame;
}

int Default_Constraints(int mode)
{
	switch (mode) {
	case Gamma2::Targeting_Nuke:
	case Gamma2::Targeting_Offensive:
	case Gamma7::Targeting_MultiMissile:
	case Gamma7::Targeting_HunterSeeker:
	case Gamma7::Targeting_EnemyBase:
	case Targeting_DropPod:
		return Constraint_Enemy;
	case Gamma2::Targeting_LightningStorm:
		return Constraint_Enemy | Constraint_Storm_Inactive;
	case Gamma2::Targeting_PsychicDominator:
		return Constraint_Enemy | Constraint_Dominator_Inactive | Constraint_Offensive_Clear;
	case Gamma2::Targeting_GeneticMutator:
		return Constraint_Offensive_Clear;
	default:
		return 0;
	}
}

int Default_Preference(int mode)
{
	switch (mode) {
	case Gamma2::Targeting_Nuke:
	case Gamma2::Targeting_LightningStorm:
	case Gamma2::Targeting_ParaDrop:
	case Gamma7::Targeting_MultiMissile:
		return Preference_Offensive;
	case Gamma2::Targeting_ForceShield:
		return Preference_Defensive;
	default:
		return Preference_None;
	}
}

// The modes gamemd's own picks serve (Alpha 3's AI_Fire_As), their
// preferences built in.
bool Own_Pick(int mode)
{
	switch (mode) {
	case Gamma2::Targeting_Nuke:
	case Gamma2::Targeting_LightningStorm:
	case Gamma2::Targeting_PsychicDominator:
	case Gamma2::Targeting_GeneticMutator:
	case Gamma2::Targeting_ParaDrop:
	case Gamma2::Targeting_ForceShield:
		return true;
	default:
		return false;
	}
}

bool Land_Cell(CellStruct const & cell)
{
	if (!MapClass::Instance.IsWithinUsableArea(cell, true)) {
		return false;
	}
	CellClass const * const there = MapClass::Instance.GetCellAt(cell);
	return there != nullptr && there->Land != LandType::Water && there->Land != LandType::Rock;
}

} // namespace

void Read_AI_Keys(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[] = {"SW.AITargeting", "SW.AITargeting.Constraints", "SW.AITargeting.Preference",
		"SW.UseAITargeting", "Message.CannotFire"};
	bool any = false;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	AIKeys & keys = Keys[type];
	char value[0x200];
	if (ini->ReadString(section, "SW.AITargeting", "", value, sizeof value) > 0) {
		static char const * const modes[] = {"DROPPOD", "LIGHTNINGRANDOM", "ATTACK", "LOWPOWER", "LOWPOWERATTACK"};
		std::string const word = Upper(value);
		keys.Mode = -1;
		for (int i = 0; i < 5; ++i) {
			if (word == modes[i]) {
				keys.Mode = Targeting_DropPod + i;
			}
		}
	}
	if (ini->ReadString(section, "SW.AITargeting.Constraints", "", value, sizeof value) > 0) {
		static char const * const words[] = {"ENEMY", "OFFENSIVE_CELL_SET", "OFFENSIVE_CELL_CLEAR", "DEFENSIVE_CELL_SET",
			"DEFENSIVE_CELL_CLEAR", "LIGHTNINGSTORM_INACTIVE", "DOMINATOR_INACTIVE", "ATTACKED", "LOWPOWER"};
		int mask = 0;
		for (char * part = std::strtok(value, ","); part != nullptr; part = std::strtok(nullptr, ",")) {
			std::string const word = Upper(part);
			for (int i = 0; i < 9; ++i) {
				if (word == words[i]) {
					mask |= 1 << i;
				}
			}
		}
		keys.Constraints = mask; // NONE and unknown words add nothing
	}
	if (ini->ReadString(section, "SW.AITargeting.Preference", "", value, sizeof value) > 0) {
		std::string const word = Upper(value);
		keys.Preference = word == "OFFENSIVE" ? Preference_Offensive
			: word == "DEFENSIVE"           ? Preference_Defensive
											: Preference_None;
	}
	keys.UseAI = ini->ReadBool(section, "SW.UseAITargeting", keys.UseAI);
	if (ini->ReadString(section, "Message.CannotFire", "", value, sizeof value) > 0) {
		keys.CannotFire = value;
	}
}

int AI_Mode(SuperWeaponTypeClass const * type)
{
	if (!In_Series() || type == nullptr) {
		return -1;
	}
	AIKeys const * const keys = Keys_Of(type);
	return keys != nullptr ? keys->Mode : -1;
}

int Constraints_Of(SuperWeaponTypeClass const * type)
{
	AIKeys const * const keys = Keys_Of(type);
	if (keys != nullptr && keys->Constraints != -1) {
		return keys->Constraints;
	}
	return Default_Constraints(Gamma2::AI_Targeting(type));
}

int Preference_Of(SuperWeaponTypeClass const * type)
{
	AIKeys const * const keys = Keys_Of(type);
	if (keys != nullptr && keys->Preference != -1) {
		return keys->Preference;
	}
	return Default_Preference(Gamma2::AI_Targeting(type));
}

bool Constraints_Met(HouseClass const * house, SuperWeaponTypeClass const * type, bool manual)
{
	int const mask = Constraints_Of(type);
	if ((mask & Constraint_Enemy) != 0 && house->EnemyHouseIndex == -1) {
		return false;
	}
	if ((mask & Constraint_Offensive_Set) != 0 && Is_Zero(house->PreferredTargetCell)) {
		return false;
	}
	if ((mask & Constraint_Offensive_Clear) != 0 && !Is_Zero(house->PreferredTargetCell)) {
		return false;
	}
	if ((mask & Constraint_Defensive_Set) != 0 && Is_Zero(house->PreferredDefensiveCell)) {
		return false;
	}
	if ((mask & Constraint_Defensive_Clear) != 0 && !Is_Zero(house->PreferredDefensiveCell)) {
		return false;
	}
	if (manual) {
		return true; // the last four do not bind a player firing
	}
	if ((mask & Constraint_Storm_Inactive) != 0 && (LightningStorm::IsActive() || LightningStorm::HasDeferment())) {
		return false;
	}
	if ((mask & Constraint_Dominator_Inactive) != 0 && PsyDom::Active()) {
		return false;
	}
	if ((mask & Constraint_Attacked) != 0 && !Recently_Attacked(house)) {
		return false;
	}
	return (mask & Constraint_Low_Power) == 0 || Low_Power(house);
}

bool AI_Holds(HouseClass const * house, SuperClass const * super)
{
	if (house == nullptr || super == nullptr) {
		return false;
	}
	return !Constraints_Met(house, super->Type, Aiming == house);
}

bool Preferred_Cell(HouseClass const * house, SuperClass const * super, CellStruct & cell)
{
	if (!In_Series() || house == nullptr || super == nullptr) {
		return false;
	}
	AIKeys const * const keys = Keys_Of(super->Type);
	// gamemd's own picks keep their own preferences unless the key is given.
	if (Own_Pick(Gamma2::AI_Targeting(super->Type)) && (keys == nullptr || keys->Preference == -1)) {
		return false;
	}
	switch (Preference_Of(super->Type)) {
	case Preference_Offensive:
		cell = house->PreferredTargetCell;
		return !Is_Zero(cell);
	case Preference_Defensive:
		cell = house->PreferredDefensiveCell;
		return !Is_Zero(cell);
	default:
		return false;
	}
}

int AI_Cell(HouseClass const * house, SuperClass const * super, CellStruct & cell)
{
	if (!In_Series() || house == nullptr || super == nullptr) {
		return -1;
	}
	Randomizer & random = ScenarioClass::Instance->Random;
	switch (Gamma2::AI_Targeting(super->Type)) {
	case Targeting_DropPod: {
		CellStruct centre;
		house->GetBaseCenter(&centre);
		if (Is_Zero(centre)) {
			return 0;
		}
		// One of the four sectors north, east, south and west of the base,
		// 8 to 14 cells out.
		for (int attempt = 0; attempt < 16; ++attempt) {
			int const sector = random.RandomRanged(0, 3);
			int const out = random.RandomRanged(8, 14);
			int const side = random.RandomRanged(-out / 2, out / 2);
			int const dx = sector == 1 ? out : sector == 3 ? -out : side;
			int const dy = sector == 0 ? -out : sector == 2 ? out : side;
			CellStruct const at{static_cast<short>(centre.X + dx), static_cast<short>(centre.Y + dy)};
			if (Land_Cell(at)) {
				cell = at;
				return 1;
			}
		}
		return 0;
	}
	case Targeting_LightningRandom: {
		RectangleStruct const & rect = MapClass::Instance.MapRect;
		int const span = rect.Width + rect.Height;
		for (int attempt = 0; attempt < 32; ++attempt) {
			CellStruct const at{static_cast<short>(random.RandomRanged(0, span)),
				static_cast<short>(random.RandomRanged(0, span))};
			if (MapClass::Instance.IsWithinUsableArea(at, true) && !Gamma6::Out_Of_Range(super->Type, house, at)) {
				cell = at;
				return 1;
			}
		}
		return 0;
	}
	case Targeting_Attack:
		cell = CellStruct{0, 0};
		return Recently_Attacked(house) ? 1 : 0;
	case Targeting_LowPower:
		cell = CellStruct{0, 0};
		return Low_Power(house) ? 1 : 0;
	case Targeting_LowPowerAttack:
		cell = CellStruct{0, 0};
		return Low_Power(house) && Recently_Attacked(house) ? 1 : 0;
	default:
		return -1;
	}
}

bool No_Target_Like(int mode)
{
	return mode == Targeting_Attack || mode == Targeting_LowPower || mode == Targeting_LowPowerAttack;
}

bool Uses_AI_Targeting(SuperWeaponTypeClass const * type)
{
	if (!In_Series()) {
		return false;
	}
	AIKeys const * const keys = Keys_Of(type);
	return keys != nullptr && keys->UseAI;
}

bool Aim_Taken(HouseClass const * house, CellStruct const & cell)
{
	if (Aiming == nullptr || house != Aiming) {
		return false;
	}
	if (!Aimed) {
		Aimed = true;
		AimedCell = cell;
	}
	return true;
}

bool AI_Aimed(HouseClass * house, int index, CellStruct const & cell)
{
	if (!In_Series() || house == nullptr || !(cell.X == -1 && cell.Y == -1) || index < 0
		|| index >= house->Supers.Count) {
		return false;
	}
	SuperClass * const super = house->Supers.Items[index];
	if (!Uses_AI_Targeting(super->Type)) {
		return true; // a stray mark: nothing fires
	}
	// The AI's targeting on every computer at once (the event's frame), its
	// Fire_SW only noting the cell.
	Aiming = house;
	Aimed = false;
	Gamma2::AI_Fire(house, super);
	Aiming = nullptr;
	if (Aimed) {
		house->Fire_SW(index, AimedCell);
		return true;
	}
	if (house == HouseClass::CurrentPlayer) {
		AIKeys const * const keys = Keys_Of(super->Type);
		Gamma2::Print_Message(super->Type, house,
			keys != nullptr && !keys->CannotFire.empty() ? keys->CannotFire.c_str() : "MSG:CannotFire");
	}
	return true;
}

bool Cameo_Held(SuperClass const * super)
{
	if (super == nullptr || !Uses_AI_Targeting(super->Type) || !super->IsReady || super->Owner == nullptr) {
		return false;
	}
	return !Constraints_Met(super->Owner, super->Type, true);
}

void Reset_Super_AI()
{
	Keys.clear();
	Aiming = nullptr;
	Aimed = false;
}

} // namespace Gamma12
} // namespace Library
