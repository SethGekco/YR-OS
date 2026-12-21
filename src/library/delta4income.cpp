// Library Delta 4 (Phobos 0.4): the income display (docs/LIBRARIES.md
// "Delta 4"); delta4.h.
//
// [AudioVisual] DisplayIncome= (no), DisplayIncome.Houses= (all),
// DisplayIncome.AllowAI= (yes); [BuildingType] DisplayIncome=,
// DisplayIncome.Houses= (not given: [AudioVisual]'s), DisplayIncome.Offset=
// (0,0; pixels). The credits a building takes in rise over it: a
// grinder's (Delta 3's Grind_Start and Grinded; 0.4 renames Delta 3's
// Grinding.DisplayRefund=, .Houses= and .Offset= to these, the old names
// no longer read from Delta 4), a refinery's from a harvester's dump
// (UnitClass's dump step), a slave miner's from its slaves
// (InfantryClass::UnloadTiberiumTo; a miner not deployed takes
// [AudioVisual]'s keys and no offset), and the credits a spy steals, over
// the building it entered, for the spy's house (BuildingClass's
// infiltration). With [AudioVisual] DisplayIncome=yes a unit sold on a
// repair bay shows its refund over it (FootClass::Sell). Modelled: what
// came in is the owner's balance after against before (ore a refinery
// stores with Ares' Refinery.UseStorage= is not credits and does not
// show); amounts at the same place within 15 frames (an in-game second)
// of a text's start add to it. Not for the houses .Houses= leaves out
// (the observer sees every one), nor with AllowAI=no for a house no human
// controls, nor over what the player at this computer cannot see
// (Text_Hidden). Delta 6 (Phobos 0.5): [AudioVisual] DisplayIncome.Delay=
// (15 frames) is that window.

#include "library/delta4.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta3.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <cstdio>
#include <unordered_map>

namespace Library {
namespace Delta4 {

namespace {

struct IncomeKeys
{
	int Display = -1;      // DisplayIncome= (-1: [AudioVisual]'s)
	int Houses = -1;       // DisplayIncome.Houses= (-1: [AudioVisual]'s)
	int OffsetX = 0;       // DisplayIncome.Offset=
	int OffsetY = 0;
};

struct IncomeStart
{
	HouseClass const * House = nullptr;
	int Before = 0;
};

bool shown = false;                       // [AudioVisual] DisplayIncome=
int shownHouses = Delta3::HousesAll;      // [AudioVisual] DisplayIncome.Houses=
bool allowAI = true;                      // [AudioVisual] DisplayIncome.AllowAI=
std::unordered_map<TechnoTypeClass const *, IncomeKeys> incomeKeys;
std::unordered_map<TechnoClass const *, IncomeStart> starts;

int const Merge_Window = 15; // an in-game second
int mergeWindow = Merge_Window; // Delta 6 [AudioVisual] DisplayIncome.Delay=

IncomeKeys const * Keys_Of(TechnoClass const * receiver)
{
	if (incomeKeys.empty() || receiver->WhatAmI() != AbstractType::Building) {
		return nullptr;
	}
	auto const found = incomeKeys.find(receiver->GetTechnoType());
	return found != incomeKeys.end() ? &found->second : nullptr;
}

// Whether `receiver` shows what it takes in: its type's DisplayIncome=,
// else [AudioVisual]'s; a unit sold always by [AudioVisual]'s.
bool Shows(TechnoClass const * receiver, bool sale)
{
	IncomeKeys const * const keys = sale ? nullptr : Keys_Of(receiver);
	return keys != nullptr && keys->Display != -1 ? keys->Display == 1 : shown;
}

void Start(TechnoClass const * receiver, bool sale)
{
	if (!In_Series() || receiver == nullptr || receiver->Owner == nullptr || !Shows(receiver, sale)) {
		return;
	}
	starts[receiver] = IncomeStart{receiver->Owner, receiver->Owner->Balance};
}

// `amount` came in for `owner` at `receiver`.
void Show(TechnoClass * receiver, HouseClass const * owner, int amount, bool sale)
{
	HouseClass const * const player = HouseClass::CurrentPlayer;
	if (amount == 0 || player == nullptr || owner == nullptr || Text_Hidden(receiver)) {
		return;
	}
	if (!allowAI && !owner->IsControlledByHuman()) {
		return;
	}
	IncomeKeys const * const keys = sale ? nullptr : Keys_Of(receiver);
	int const houses = keys != nullptr && keys->Houses != -1 ? keys->Houses : shownHouses;
	if (player != HouseClass::Observer && !Delta3::House_Affected(houses, owner, player)) {
		return;
	}
	CoordStruct where;
	receiver->GetCoords(&where);
	Gamma7::Merge_Shown_Text(where.X, where.Y, where.Z, amount, keys != nullptr ? keys->OffsetX : 0,
		keys != nullptr ? keys->OffsetY : 0, mergeWindow);
}

void Shown(TechnoClass * receiver, bool sale)
{
	if (!In_Series() || receiver == nullptr || starts.empty()) {
		return;
	}
	auto const found = starts.find(receiver);
	if (found == starts.end()) {
		return;
	}
	IncomeStart const start = found->second;
	starts.erase(found);
	HouseClass const * const owner = receiver->Owner;
	if (owner == nullptr || owner != start.House) {
		return;
	}
	Show(receiver, owner, owner->Balance - start.Before, sale);
}

} // namespace

void Read_Income_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	shown = ini->ReadBool("AudioVisual", "DisplayIncome", shown);
	char value[0x80];
	if (ini->ReadString("AudioVisual", "DisplayIncome.Houses", "", value, sizeof(value)) > 0) {
		int const mask = Delta3::House_Mask(value);
		if (mask >= 0) {
			shownHouses = mask;
		}
	}
	allowAI = ini->ReadBool("AudioVisual", "DisplayIncome.AllowAI", allowAI);
	if (Delta_Series() >= 6) {
		// Delta 6 (Phobos 0.5): DisplayIncome.Delay=.
		mergeWindow = ini->ReadInteger("AudioVisual", "DisplayIncome.Delay", mergeWindow);
	}
}

void Read_Income_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	char const * const section = type->ID;
	if (!ini->Exists(section, "DisplayIncome") && !ini->Exists(section, "DisplayIncome.Houses")
		&& !ini->Exists(section, "DisplayIncome.Offset")) {
		return;
	}
	IncomeKeys & keys = incomeKeys[type];
	if (ini->Exists(section, "DisplayIncome")) {
		keys.Display = ini->ReadBool(section, "DisplayIncome", false) ? 1 : 0;
	}
	char value[0x80];
	if (ini->ReadString(section, "DisplayIncome.Houses", "", value, sizeof(value)) > 0) {
		int const mask = Delta3::House_Mask(value);
		if (mask >= 0) {
			keys.Houses = mask;
		}
	}
	if (ini->ReadString(section, "DisplayIncome.Offset", "", value, sizeof(value)) > 0) {
		int x = 0;
		int y = 0;
		if (std::sscanf(value, "%d,%d", &x, &y) == 2) {
			keys.OffsetX = x;
			keys.OffsetY = y;
		}
	}
}

int Income_Place(TechnoClass const * receiver, int * offsetX, int * offsetY)
{
	IncomeKeys const * const keys = receiver != nullptr ? Keys_Of(receiver) : nullptr;
	*offsetX = keys != nullptr ? keys->OffsetX : 0;
	*offsetY = keys != nullptr ? keys->OffsetY : 0;
	return keys != nullptr && keys->Houses != -1 ? keys->Houses : shownHouses;
}

void Income_Start(TechnoClass const * receiver)
{
	Start(receiver, false);
}

void Income_Shown(TechnoClass * receiver)
{
	Shown(receiver, false);
}

void Sale_Start(TechnoClass const * unit)
{
	Start(unit, true);
}

void Sale_Shown(TechnoClass * unit)
{
	Shown(unit, true);
}

void Spy_Income(TechnoClass * building, HouseClass const * spyHouse, int amount)
{
	if (!In_Series() || building == nullptr || spyHouse == nullptr || !Shows(building, false)) {
		return;
	}
	Show(building, spyHouse, amount, false);
}

void Reset_Income()
{
	shown = false;
	shownHouses = Delta3::HousesAll;
	allowAI = true;
	mergeWindow = Merge_Window;
	incomeKeys.clear();
	starts.clear();
}

} // namespace Delta4
} // namespace Library
