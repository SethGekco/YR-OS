// Library Gamma 7 (Ares 0.9): the AI's super weapon targeting
// (new/superweapons/targeting); gamma7.h.

#include "library/gamma7.h"

#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma12.h"
#include "library/gamma2.h"
#include "library/gamma6.h"
#include "map/mapclass.h"
#include "scenario/scenarioclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "text/stricmp.h"

#include <cstring>
#include <unordered_map>

namespace Library {
namespace Gamma7 {

namespace {

struct AIKeys
{
	int RequiresTarget = -1; // SW.AIRequiresTarget= (a Gamma 2 target mask; -1: the mode's default)
	int RequiresHouse = -1;  // SW.AIRequiresHouse= (a Gamma 2 house mask)
	int Mode = -1;           // SW.AITargeting= when one of the modes 0.9 adds
};

std::unordered_map<SuperWeaponTypeClass const *, AIKeys> Keys;
SuperClass const * Noted = nullptr;      // the weapon the AI fires now
HouseClass const * NotedHouse = nullptr; // and its house

int const Things = Gamma2::Target_Infantry | Gamma2::Target_Units | Gamma2::Target_Buildings;
int const Everyone = Gamma2::Affects_Owner | Gamma2::Affects_Allies | Gamma2::Affects_Enemies;

AIKeys const * Keys_Of(SuperWeaponTypeClass const * type)
{
	if (Keys.empty() || type == nullptr) {
		return nullptr;
	}
	auto const found = Keys.find(type);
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

CellStruct Cell_Of(ObjectClass const * object)
{
	CoordStruct where;
	object->GetCoords(&where);
	return CellStruct{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
}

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

int Default_Target(int mode)
{
	switch (mode) {
	case Gamma2::Targeting_Nuke:
	case Gamma2::Targeting_LightningStorm:
	case Gamma2::Targeting_Offensive:
	case Gamma2::Targeting_Stealth:
		return Things;
	case Gamma2::Targeting_PsychicDominator:
		return Gamma2::Target_Infantry | Gamma2::Target_Units;
	case Gamma2::Targeting_GeneticMutator:
		return Gamma2::Target_Infantry;
	case Targeting_MultiMissile:
		return Gamma2::Target_Buildings;
	default:
		return -1;
	}
}

int Default_House(int mode)
{
	switch (mode) {
	case Gamma2::Targeting_Nuke:
	case Gamma2::Targeting_LightningStorm:
	case Gamma2::Targeting_Offensive:
	case Gamma2::Targeting_Stealth:
	case Targeting_MultiMissile: // modelled: the table's "none" as never the firer's side
		return Gamma2::Affects_Enemies;
	case Gamma2::Targeting_PsychicDominator:
	case Gamma2::Targeting_GeneticMutator:
		return Everyone;
	default:
		return -1;
	}
}

bool Needs_Enemy(int mode)
{
	switch (mode) {
	case Gamma2::Targeting_Nuke:
	case Gamma2::Targeting_LightningStorm:
	case Gamma2::Targeting_PsychicDominator:
	case Gamma2::Targeting_Offensive:
	case Targeting_MultiMissile:
	case Targeting_HunterSeeker:
	case Targeting_EnemyBase:
		return true;
	default:
		return false;
	}
}

bool Extras(int mode)
{
	return mode != Gamma2::Targeting_None && mode != Gamma2::Targeting_NoTarget && mode != Targeting_HunterSeeker;
}

// The firing house's threat estimates summed over the 3x3 block of
// regions around the cell's (MapClass's 4x4-cell regions).
long long Threat_Around(HouseClass const * house, CellStruct const & cell)
{
	int const row = cell.Y / 4 + 1;
	int const column = cell.X / 4 + 1;
	long long sum = 0;
	for (int dy = -1; dy <= 1; ++dy) {
		for (int dx = -1; dx <= 1; ++dx) {
			int const y = row + dy;
			int const x = column + dx;
			if (y >= 0 && y < 130 && x >= 0 && x < 130) {
				sum += house->ThreatPosedEstimates[y][x];
			}
		}
	}
	return sum;
}

} // namespace

int Targets_Named()
{
	return In_Series() ? 7 : 6;
}

void Read_AI_Keys(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Keys.erase(type);
	}
	char const * const section = type->ID;
	AIKeys keys = Keys.count(type) != 0 ? Keys[type] : AIKeys{};
	bool any = false;
	char value[0x100];
	static char const * const Targets[8] = {"none", "land", "water", "empty", "infantry", "units", "buildings", "all"};
	static int const TargetBits[8] = {0, Gamma2::Target_Land, Gamma2::Target_Water, Gamma2::Target_Empty,
		Gamma2::Target_Infantry, Gamma2::Target_Units, Gamma2::Target_Buildings, Gamma2::Target_Empty | Things};
	if (ini->ReadString(section, "SW.AIRequiresTarget", "", value, sizeof value) > 0) {
		int const mask = Mask(value, Targets, TargetBits, 8);
		if (mask != -1) {
			keys.RequiresTarget = mask;
			any = true;
		}
	}
	static char const * const Houses[6] = {"owner", "allies", "team", "enemies", "others", "all"};
	static int const HouseBits[6] = {Gamma2::Affects_Owner, Gamma2::Affects_Allies,
		Gamma2::Affects_Owner | Gamma2::Affects_Allies, Gamma2::Affects_Enemies,
		Gamma2::Affects_Allies | Gamma2::Affects_Enemies, Everyone};
	if (ini->ReadString(section, "SW.AIRequiresHouse", "", value, sizeof value) > 0) {
		int const mask = Mask(value, Houses, HouseBits, 6);
		if (mask != -1) {
			keys.RequiresHouse = mask;
			any = true;
		}
	}
	if (ini->ReadString(section, "SW.AITargeting", "", value, sizeof value) > 0) {
		// Gamma 2 reads its own names; a later one of them clears ours.
		char const * const word = Trim(value);
		keys.Mode = Game_stricmp(word, "MultiMissile") == 0 ? Targeting_MultiMissile
			: Game_stricmp(word, "HunterSeeker") == 0      ? Targeting_HunterSeeker
			: Game_stricmp(word, "EnemyBase") == 0         ? Targeting_EnemyBase
														   : -1;
		any = true;
	}
	if (any) {
		Keys[type] = keys;
	}
}

int AI_Mode(SuperWeaponTypeClass const * type)
{
	if (!In_Series()) {
		return -1;
	}
	AIKeys const * const keys = Keys_Of(type);
	return keys != nullptr ? keys->Mode : -1;
}

int AI_Requires_Target(SuperWeaponTypeClass const * type, int fallback)
{
	if (!In_Series() || type == nullptr) {
		return fallback;
	}
	AIKeys const * const keys = Keys_Of(type);
	if (keys != nullptr && keys->RequiresTarget != -1) {
		return keys->RequiresTarget;
	}
	// The type before the mode: a sonar pulse's water.
	return Gamma1::New_Kind(type) == 1 ? Gamma2::Target_Water : Default_Target(Gamma2::AI_Targeting(type));
}

int AI_Requires_House(SuperWeaponTypeClass const * type, int fallback)
{
	if (!In_Series() || type == nullptr) {
		return fallback;
	}
	AIKeys const * const keys = Keys_Of(type);
	return keys != nullptr && keys->RequiresHouse != -1 ? keys->RequiresHouse
														 : Default_House(Gamma2::AI_Targeting(type));
}

bool AI_Holds(HouseClass const * house, SuperClass const * super)
{
	return In_Series() && house != nullptr && super != nullptr && Needs_Enemy(Gamma2::AI_Targeting(super->Type))
		&& house->EnemyHouseIndex == -1;
}

void AI_Begin(HouseClass const * house, SuperClass const * super)
{
	Noted = In_Series() ? super : nullptr;
	NotedHouse = In_Series() ? house : nullptr;
}

void AI_End()
{
	Noted = nullptr;
	NotedHouse = nullptr;
}

bool AI_Skips(HouseClass const * house, ObjectClass const * object, CellStruct const * cell)
{
	if (!In_Series() || Noted == nullptr || house == nullptr || house != NotedHouse || Noted->Type == nullptr) {
		return false;
	}
	SuperWeaponTypeClass const * const type = Noted->Type;
	CellStruct const at = cell != nullptr ? *cell : object != nullptr ? Cell_Of(object) : CellStruct{0, 0};
	TechnoClass const * const techno = object != nullptr
			&& (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
		? static_cast<TechnoClass const *>(object)
		: nullptr;
	int const houses = AI_Requires_House(type, -1);
	if (techno != nullptr && houses != -1 && !Gamma2::House_Allowed(houses, house, techno->Owner)) {
		return true;
	}
	int const targets = AI_Requires_Target(type, -1);
	if (targets != -1) {
		CellClass const * const there = MapClass::Instance.GetCellAt(at);
		bool const water = there != nullptr && there->Land == LandType::Water;
		if (!Gamma2::Target_Allowed(targets, water, techno != nullptr ? techno->WhatAmI() : AbstractType::None)) {
			return true;
		}
	}
	// The ranges, designators and inhibitors, unless map action 35 picks
	// the targets.
	return Extras(Gamma2::AI_Targeting(type)) && house->PreferredTargetType == 1
		&& Gamma6::Out_Of_Range(type, house, at);
}

int AI_Cell(HouseClass const * house, SuperClass const * super, CellStruct & cell)
{
	if (!In_Series() || house == nullptr || super == nullptr) {
		return -1;
	}
	switch (Gamma2::AI_Targeting(super->Type)) {
	case Targeting_HunterSeeker:
		cell = CellStruct{0, 0};
		return 1;
	case Targeting_EnemyBase: {
		int const enemy = house->EnemyHouseIndex;
		if (enemy < 0 || enemy >= HouseClass::Array.Count || HouseClass::Array.Items[enemy] == nullptr) {
			return 0;
		}
		HouseClass::Array.Items[enemy]->GetBaseCenter(&cell);
		return Is_Zero(cell) ? 0 : 1;
	}
	case Targeting_MultiMissile: {
		if (!Is_Zero(house->PreferredTargetCell)) {
			cell = house->PreferredTargetCell; // the offensive preference
			return 1;
		}
		long long best = -1;
		for (int i = 0; i < TechnoClass::Array.Count; ++i) {
			TechnoClass const * const techno = TechnoClass::Array.Items[i];
			if (techno == nullptr || !techno->IsAlive || techno->InLimbo || AI_Skips(house, techno, nullptr)) {
				continue;
			}
			CellStruct const at = Cell_Of(techno);
			long long const score = Hidden_Target(techno)
				? ScenarioClass::Instance->Random.RandomRanged(0, 100)
				: Threat_Around(house, at);
			if (score > best) {
				best = score;
				cell = at;
			}
		}
		return best >= 0 ? 1 : 0;
	}
	default:
		return -1;
	}
}

bool AI_Refuses(HouseClass const * house, int index, CellStruct const & cell)
{
	if (!In_Series() || Noted == nullptr || house != NotedHouse || index < 0 || index >= house->Supers.Count
		|| house->Supers.Items[index] != Noted) {
		return false;
	}
	// A preferred cell (map actions 135 and 140) overrides the targeting.
	if ((cell.X == house->PreferredTargetCell.X && cell.Y == house->PreferredTargetCell.Y && !Is_Zero(cell))
		|| (cell.X == house->PreferredDefensiveCell.X && cell.Y == house->PreferredDefensiveCell.Y && !Is_Zero(cell))) {
		return false;
	}
	int const mode = Gamma2::AI_Targeting(Noted->Type);
	// Gamma 12 (Ares 3.0): Attack, LowPower and LowPowerAttack as NoTarget.
	if (mode == Gamma2::Targeting_NoTarget || mode == Targeting_HunterSeeker || Gamma12::No_Target_Like(mode)) {
		return false;
	}
	return AI_Skips(house, Techno_At(cell), &cell);
}

void Reset_AI()
{
	Keys.clear();
	AI_End();
}

} // namespace Gamma7
} // namespace Library
