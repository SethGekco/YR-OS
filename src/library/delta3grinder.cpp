// Library Delta 3 (Phobos 0.3), batch d-6c: grinders. [BuildingType]
// Grinding.AllowAllies= (no), Grinding.AllowOwner= (yes),
// Grinding.AllowTypes=, Grinding.DisallowTypes= (InfantryTypes and
// VehicleTypes; any listed in AllowTypes= keeps out the rest),
// Grinding.Sound= (not given: [AudioVisual] EnterGrinderSound=),
// Grinding.Weapon= (detonated on the building by the building, at most
// once in the weapon's ROF= frames), Grinding.DisplayRefund= (no),
// Grinding.DisplayRefund.Houses= (all), Grinding.DisplayRefund.Offset=
// (0,0; pixels); delta3.h. Delta 4 (Phobos 0.4):
// Grinding.Weapon.RequiredCredits= (0): the weapon fires only once the
// grinding has brought in that much since it last fired; the display keys
// are renamed DisplayIncome=, .Houses=, .Offset= (delta4income.cpp, which
// shows the grinder's income), the old names no longer read.

#include "library/delta3.h"

#include "building/buildingclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "audio/vocclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta4.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "platform/stricmp.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta3 {

namespace {

struct GrinderKeys
{
	bool AllowAllies = false;               // Grinding.AllowAllies=
	bool AllowOwner = true;                 // Grinding.AllowOwner=
	std::vector<std::string> AllowTypes;    // Grinding.AllowTypes=
	std::vector<std::string> DisallowTypes; // Grinding.DisallowTypes=
	bool SoundGiven = false;                // Grinding.Sound= (none: silent)
	int Sound = -1;
	std::string Weapon;                     // Grinding.Weapon=
	bool Looked = false;
	WeaponTypeClass * Resolved = nullptr;
	bool DisplayRefund = false;             // Grinding.DisplayRefund=
	int RefundHouses = HousesAll;           // Grinding.DisplayRefund.Houses=
	int OffsetX = 0;                        // Grinding.DisplayRefund.Offset=
	int OffsetY = 0;
	int RequiredCredits = 0;                // Delta 4 Grinding.Weapon.RequiredCredits=
};

// A grinder's last weapon frame and the balance its house had before the
// grinding paid it.
struct GrinderState
{
	bool Fired = false;
	int LastFired = 0;
	HouseClass * House = nullptr;
	int Before = 0;
	int Credits = 0; // brought in since the weapon last fired (Delta 4)
};

std::unordered_map<TechnoTypeClass const *, GrinderKeys> grinders;
std::unordered_map<BuildingClass const *, GrinderState> states;
GrinderKeys const defaults;

// The weapon waits for credits (Delta 4).
bool Needs_Credits(GrinderKeys const * keys)
{
	return keys->RequiredCredits > 0 && Delta_Series() >= 4;
}

GrinderKeys * Keys_Of(TechnoTypeClass const * type)
{
	if (grinders.empty() || type == nullptr) {
		return nullptr;
	}
	auto const found = grinders.find(type);
	return found != grinders.end() ? &found->second : nullptr;
}

char * Trim(char * text)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	char * end = text + std::strlen(text);
	while (end > text && (end[-1] == ' ' || end[-1] == '\t')) {
		*--end = '\0';
	}
	return text;
}

void Read_Names(INIClass * ini, char const * section, char const * key, std::vector<std::string> * names)
{
	if (!ini->Exists(section, key)) {
		return;
	}
	char value[0x800];
	ini->ReadString(section, key, "", value, sizeof(value));
	names->clear();
	for (char * word = std::strtok(value, ","); word != nullptr; word = std::strtok(nullptr, ",")) {
		char * const name = Trim(word);
		if (*name != '\0' && Platform_Stricmp(name, "none") != 0) {
			names->push_back(name);
		}
	}
}

bool Listed(std::vector<std::string> const & names, char const * id)
{
	for (std::string const & name : names) {
		if (Platform_Stricmp(name.c_str(), id) == 0) {
			return true;
		}
	}
	return false;
}

WeaponTypeClass * Weapon_Of(GrinderKeys * keys)
{
	if (keys->Weapon.empty()) {
		return nullptr;
	}
	if (!keys->Looked) {
		// Looked up when first used: the weapon must be known by then.
		int const index = WeaponTypeClass::FindIndex(keys->Weapon.c_str());
		keys->Resolved = index >= 0 ? WeaponTypeClass::Array.Items[index] : nullptr;
		keys->Looked = true;
	}
	return keys->Resolved != nullptr && keys->Resolved->Projectile != nullptr && keys->Resolved->Warhead != nullptr
		? keys->Resolved
		: nullptr;
}

// The weapon going off on the grinder by the grinder.
void Fire_Grinder_Weapon(BuildingClass * building, WeaponTypeClass * weapon)
{
	CoordStruct where;
	building->GetCoords(&where);
	BulletClass * const bullet = weapon->Projectile->CreateBullet(building, building, weapon->Damage, weapon->Warhead,
		0, weapon->Bright);
	if (bullet != nullptr) {
		bullet->SetWeaponType(weapon);
		bullet->Limbo();
		bullet->Detonate(where);
		bullet->Release();
	}
}

} // namespace

// Where the grinder's weapon goes off (a test may watch it).
void (*Grinder_Fire)(BuildingClass *, WeaponTypeClass *) = &Fire_Grinder_Weapon;

void Read_Grinder_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		grinders.erase(type);
	}
	char const * const section = type->ID;
	static char const * const names[] = {"Grinding.AllowAllies", "Grinding.AllowOwner", "Grinding.AllowTypes",
		"Grinding.DisallowTypes", "Grinding.Sound", "Grinding.Weapon", "Grinding.DisplayRefund",
		"Grinding.DisplayRefund.Houses", "Grinding.DisplayRefund.Offset", "Grinding.Weapon.RequiredCredits"};
	bool any = false;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	GrinderKeys & keys = grinders[type];
	keys.AllowAllies = ini->ReadBool(section, "Grinding.AllowAllies", keys.AllowAllies);
	keys.AllowOwner = ini->ReadBool(section, "Grinding.AllowOwner", keys.AllowOwner);
	Read_Names(ini, section, "Grinding.AllowTypes", &keys.AllowTypes);
	Read_Names(ini, section, "Grinding.DisallowTypes", &keys.DisallowTypes);
	char value[0x80];
	if (ini->ReadString(section, "Grinding.Sound", "", value, sizeof(value)) > 0) {
		char * const name = Trim(value);
		keys.SoundGiven = true;
		keys.Sound = Platform_Stricmp(name, "none") == 0 ? -1 : VocClass::FindIndex(name);
	}
	if (ini->ReadString(section, "Grinding.Weapon", "", value, sizeof(value)) > 0) {
		char * const name = Trim(value);
		keys.Weapon = Platform_Stricmp(name, "none") == 0 ? std::string() : std::string(name);
		keys.Looked = false;
		keys.Resolved = nullptr;
	}
	// Delta 4 (Phobos 0.4): renamed DisplayIncome= (delta4income.cpp).
	bool const refunds = Delta_Series() < 4;
	if (refunds) {
		keys.DisplayRefund = ini->ReadBool(section, "Grinding.DisplayRefund", keys.DisplayRefund);
	}
	if (Delta_Series() >= 4) {
		keys.RequiredCredits = ini->ReadInteger(section, "Grinding.Weapon.RequiredCredits", keys.RequiredCredits);
	}
	if (refunds && ini->ReadString(section, "Grinding.DisplayRefund.Houses", "", value, sizeof(value)) > 0) {
		int const mask = House_Mask(value);
		if (mask >= 0) {
			keys.RefundHouses = mask;
		}
	}
	if (refunds && ini->ReadString(section, "Grinding.DisplayRefund.Offset", "", value, sizeof(value)) > 0) {
		int x = 0;
		int y = 0;
		if (std::sscanf(value, "%d,%d", &x, &y) == 2) {
			keys.OffsetX = x;
			keys.OffsetY = y;
		}
	}
}

// Whether a Grinding building takes `techno` in the series: its own
// house's by Grinding.AllowOwner=, an ally's by Grinding.AllowAllies=,
// no other; only the kinds UnitAbsorb=/InfantryAbsorb= allow
// (Grinder_Takes); of AllowTypes= when any are listed; never of
// DisallowTypes=. Out of the series, or for a building that does not
// grind: yes (gamemd's answer stands).
bool Grinder_Accepts(BuildingClass const * building, TechnoClass const * techno)
{
	if (!In_Series() || building == nullptr || techno == nullptr || building->Type == nullptr
		|| !building->Type->Grinding) {
		return true;
	}
	GrinderKeys const * const found = Keys_Of(building->Type);
	GrinderKeys const & keys = found != nullptr ? *found : defaults;
	HouseClass const * const owner = building->Owner;
	HouseClass const * const house = techno->Owner;
	if (owner == nullptr || house == nullptr) {
		return false;
	}
	if (owner == house) {
		if (!keys.AllowOwner) {
			return false;
		}
	} else if (!owner->IsAlliedWith(house) || !keys.AllowAllies) {
		return false;
	}
	if (!Grinder_Takes(building->Type, techno)) {
		return false;
	}
	char const * const id = techno->GetTechnoType()->ID;
	if (!keys.AllowTypes.empty() && !Listed(keys.AllowTypes, id)) {
		return false;
	}
	return !Listed(keys.DisallowTypes, id);
}

// The soldier's cursor over a grinder of the player's (InfantryClass's
// mouse action 7 at a Grinding building): in the series 11 (enter) when
// it takes the soldier, else 31 (no enter); out of it -1 (gamemd's own
// house test stands).
int Grinder_Action(BuildingClass const * building, TechnoClass const * techno)
{
	if (!In_Series()) {
		return -1;
	}
	return Grinder_Accepts(building, techno) ? 11 : 31;
}

int Grinder_Sound(BuildingTypeClass const * type, int stock)
{
	if (!In_Series()) {
		return stock;
	}
	GrinderKeys const * const keys = Keys_Of(type);
	return keys != nullptr && keys->SoundGiven ? keys->Sound : stock;
}

// Before an object ground pays its refunds: the house's balance, to show
// what came in.
void Grind_Start(BuildingClass * building)
{
	if (!In_Series() || building == nullptr || building->Owner == nullptr) {
		return;
	}
	// Delta 4 (Phobos 0.4): DisplayIncome=.
	Delta4::Income_Start(building);
	GrinderKeys const * const keys = Keys_Of(building->Type);
	if (keys == nullptr || (!keys->DisplayRefund && !Needs_Credits(keys))) {
		return;
	}
	GrinderState & state = states[building];
	state.House = building->Owner;
	state.Before = building->Owner->Balance;
}

// An object ground (after gamemd's sound and animation): the weapon, when
// its ROF= has passed since the last; the credits that came in, rising
// over the building for the houses listed, added to a text of the same
// grinder still rising (modelled: one text per grinder while it shows).
void Grinded(BuildingClass * building, TechnoClass * techno)
{
	(void)techno;
	if (!In_Series() || building == nullptr || building->Type == nullptr || !building->Type->Grinding) {
		return;
	}
	// Delta 4 (Phobos 0.4): DisplayIncome=.
	Delta4::Income_Shown(building);
	GrinderKeys * const keys = Keys_Of(building->Type);
	if (keys == nullptr) {
		return;
	}
	int const now = Unsorted::CurrentFrame;
	// What came in: the balance against Grind_Start's.
	bool measured = false;
	int amount = 0;
	auto const found = states.find(building);
	if (found != states.end() && found->second.House == building->Owner && building->Owner != nullptr) {
		amount = building->Owner->Balance - found->second.Before;
		found->second.House = nullptr;
		measured = true;
	}
	if (WeaponTypeClass * const weapon = Weapon_Of(keys)) {
		GrinderState & state = states[building];
		bool paid = true;
		if (Needs_Credits(keys)) {
			state.Credits += amount;
			paid = state.Credits >= keys->RequiredCredits;
		}
		if (paid && (!state.Fired || now - state.LastFired >= weapon->ROF)) {
			state.Fired = true;
			state.LastFired = now;
			state.Credits = 0;
			Grinder_Fire(building, weapon);
		}
	}
	if (!keys->DisplayRefund || !measured) {
		return;
	}
	HouseClass const * const player = HouseClass::CurrentPlayer;
	if (amount == 0 || player == nullptr || Delta4::Text_Hidden(building)
		|| (player != HouseClass::Observer && !House_Affected(keys->RefundHouses, building->Owner, player))) {
		return;
	}
	CoordStruct where;
	building->GetCoords(&where);
	Gamma7::Merge_Shown_Text(where.X, where.Y, where.Z, amount, keys->OffsetX, keys->OffsetY);
}

void Forget_Grinder(TechnoClass const * techno)
{
	if (!states.empty()) {
		states.erase(static_cast<BuildingClass const *>(techno));
	}
}

void Reset_Grinders()
{
	grinders.clear();
	states.clear();
}

} // namespace Delta3
} // namespace Library
