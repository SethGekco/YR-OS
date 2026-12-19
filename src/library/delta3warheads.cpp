// Library Delta 3: the warheads' new keys (Phobos 0.3, docs/LIBRARIES.md
// "Delta 3"): TransactMoney.Display= and its .AtFirer=, .Houses= and
// .Offset=; DetonateOnAllMapObjects= and its .AffectTargets=,
// .AffectHouses=, .AffectTypes=, .IgnoreTypes=, .RequireVerses=;
// NotHuman.DeathSequence=; AllowDamageOnSelf=; DecloakDamagedTargets=;
// ShakeIsLocal=; LaunchSW= and its .RealLaunch=, .IgnoreInhibitors=,
// .IgnoreDesignators= (Delta 4: .DisplayMoney=, .Houses=, .Offset=, the
// Money.Amount= over the target cell). 0.3's critical hits,
// RemoveDisguise= on PermaDisguise and the sinking units stay with Delta
// 2's keys (delta2warheads.cpp, by Delta_Series()); Detonate_On here is
// their Crit.Warhead=.

#include "library/delta3.h"

#include "anim/animclass.h"
#include "bullet/bulletclass.h"
#include "cell/cellclass.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "ini/iniclass.h"
#include "library/delta1.h"
#include "library/alpha8.h"
#include "library/delta2.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "platform/stricmp.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta3 {

namespace {

// Phobos' Affected House: delta3.h's bits.

// DetonateOnAllMapObjects.AffectTargets=: Phobos' affected targets of
// that key (none, aircraft, buildings, infantry, units, all).
enum : unsigned {
	TargetsAircraft = 1u,
	TargetsBuildings = 2u,
	TargetsInfantry = 4u,
	TargetsUnits = 8u,
	TargetsAll = 15u,
};

struct Keys
{
	int Money = 0;            // TransactMoney= (Delta 1 moves the money)
	bool MoneyShown = false;  // TransactMoney.Display=
	bool MoneyAtFirer = false;
	int MoneyHouses = HousesAll;
	int MoneyOffsetX = 0;
	int MoneyOffsetY = 0;
	bool OnAll = false;       // DetonateOnAllMapObjects=
	unsigned OnAllTargets = 0;
	int OnAllHouses = 0;
	std::vector<std::string> OnAllTypes;   // TechnoType IDs, as given
	std::vector<std::string> OnAllIgnored;
	bool OnAllVerses = false;
	int DeathSequence = 0;    // NotHuman.DeathSequence= (1 to 5; 0 none)
	bool DamageSelf = false;  // AllowDamageOnSelf=
	bool Decloak = true;      // DecloakDamagedTargets=
	bool ShakeLocal = false;  // ShakeIsLocal=
	std::vector<std::string> Supers; // LaunchSW= (SuperWeaponType IDs, as given)
	bool RealLaunch = true;          // LaunchSW.RealLaunch=
	bool IgnoreInhibitors = false;   // LaunchSW.IgnoreInhibitors=
	bool IgnoreDesignators = true;   // LaunchSW.IgnoreDesignators=
	// Delta 4 (Phobos 0.4): LaunchSW.DisplayMoney=, .Houses=, .Offset=.
	bool SuperMoneyShown = false;
	int SuperMoneyHouses = HousesAll;
	int SuperMoneyOffsetX = 0;
	int SuperMoneyOffsetY = 0;
};

std::unordered_map<WarheadTypeClass const *, Keys> warheads;

// Detonate_On's nesting: a Crit.Warhead= naming itself, or two naming
// each other, would go on for ever (Phobos warns of it); this stops at 8.
int depth = 0;
int const DeepestDetonation = 8;
// DetonateOnAllMapObjects= under way: not again from its own detonations.
bool onAllRunning = false;

Keys const * Keys_Of(WarheadTypeClass const * warhead)
{
	if (!In_Series() || warhead == nullptr || warheads.empty()) {
		return nullptr;
	}
	auto const found = warheads.find(warhead);
	return found != warheads.end() ? &found->second : nullptr;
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

// An Affected House list (none, owner/self, allies/ally, team,
// enemies/enemy, all); -1 when a word is none of these.
} // namespace

int House_Mask(char * value)
{
	static struct {
		char const * Name;
		int Bits;
	} const names[] = {
		{"none", 0}, {"owner", HousesOwner}, {"self", HousesOwner}, {"allies", HousesAllies}, {"ally", HousesAllies},
		{"team", HousesOwner | HousesAllies}, {"enemies", HousesEnemies}, {"enemy", HousesEnemies}, {"all", HousesAll},
	};
	int mask = 0;
	for (char * word = std::strtok(value, ","); word != nullptr; word = std::strtok(nullptr, ",")) {
		char * const name = Trim(word);
		auto const found = std::find_if(std::begin(names), std::end(names),
			[&](auto const & entry) { return Platform_Stricmp(name, entry.Name) == 0; });
		if (found == std::end(names)) {
			return -1;
		}
		mask |= found->Bits;
	}
	return mask;
}

// Whether `other` is among the houses of `mask` as seen from `house`.
bool House_Affected(int mask, HouseClass const * house, HouseClass const * other)
{
	if (house == nullptr || other == nullptr) {
		return false;
	}
	if (other == house) {
		return (mask & HousesOwner) != 0;
	}
	return (mask & (house->IsAlliedWith(other) ? HousesAllies : HousesEnemies)) != 0;
}

namespace {

unsigned Read_Targets(char * value)
{
	static struct {
		char const * Name;
		unsigned Bits;
	} const names[] = {
		{"none", 0u}, {"aircraft", TargetsAircraft}, {"buildings", TargetsBuildings}, {"infantry", TargetsInfantry},
		{"units", TargetsUnits}, {"all", TargetsAll},
	};
	unsigned bits = 0;
	for (char * word = std::strtok(value, ","); word != nullptr; word = std::strtok(nullptr, ",")) {
		char * const name = Trim(word);
		for (auto const & entry : names) {
			if (Platform_Stricmp(name, entry.Name) == 0) {
				bits |= entry.Bits;
			}
		}
	}
	return bits;
}

// Type names (none passed over), kept as given: the types are
// matched by ID when the warhead goes off, so the order the INI's
// sections are read in does not matter.
void Read_Types(char * value, std::vector<std::string> & list)
{
	list.clear();
	for (char * word = std::strtok(value, ","); word != nullptr; word = std::strtok(nullptr, ",")) {
		char * const name = Trim(word);
		if (*name == '\0' || Platform_Stricmp(name, "none") == 0) {
			continue;
		}
		list.emplace_back(name);
	}
}

unsigned Kind_Of(TechnoClass const * techno)
{
	switch (techno->WhatAmI()) {
	case AbstractType::Aircraft:
		return TargetsAircraft;
	case AbstractType::Building:
		// Delta 4 (Phobos 0.4): one considered a vehicle is a unit.
		return Delta4::Target_Vehicle(techno) ? TargetsUnits : TargetsBuildings;
	case AbstractType::Infantry:
		return TargetsInfantry;
	case AbstractType::Unit:
		return TargetsUnits;
	default:
		return 0;
	}
}

// Live, on the map and not on its way out (sinking or crashing).
bool Standing(TechnoClass const * techno)
{
	return techno != nullptr && techno->IsAlive && techno->IsOnMap && !techno->InLimbo && techno->Health > 0
		&& !techno->IsSinking && !techno->IsCrashing;
}

bool Listed(std::vector<std::string> const & list, TechnoTypeClass const * type)
{
	return type != nullptr && std::any_of(list.begin(), list.end(),
		[&](std::string const & name) { return Platform_Stricmp(name.c_str(), type->ID) == 0; });
}

bool Present(TechnoClass const * techno)
{
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		if (TechnoClass::Array.Items[i] == techno) {
			return true;
		}
	}
	return false;
}

// DetonateOnAllMapObjects=: every techno standing on the map that the
// filters let through, in the list's order. The houses only count when
// the firing house is known; the types listed narrow what the kinds and
// houses let through; the Verses are asked last.
std::vector<TechnoClass *> All_Map_Objects(Keys const & keys, WarheadTypeClass const * warhead, HouseClass const * house)
{
	std::vector<TechnoClass *> found;
	if (keys.OnAllTargets == 0 || keys.OnAllHouses == 0) {
		return found;
	}
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		TechnoClass * const techno = TechnoClass::Array.Items[i];
		if (!Standing(techno) || (keys.OnAllTargets & Kind_Of(techno)) == 0) {
			continue;
		}
		if (house != nullptr && !House_Affected(keys.OnAllHouses, house, techno->Owner)) {
			continue;
		}
		TechnoTypeClass const * const type = techno->GetTechnoType();
		if (!keys.OnAllTypes.empty() && !Listed(keys.OnAllTypes, type)) {
			continue;
		}
		if (Listed(keys.OnAllIgnored, type)) {
			continue;
		}
		if (keys.OnAllVerses && type != nullptr) {
			// Delta 4 (Phobos 0.4): the shield's armor while it stands. The
			// Verses through Alpha 8 and Gamma 1's armors past the eleven.
			int const armor = Delta_Series() >= 4 ? Delta2::Armor_Of(techno, type->Armor, warhead) : type->Armor;
			if (Alpha8::Verse(warhead, armor) == 0.0) {
				continue;
			}
		}
		found.push_back(techno);
	}
	return found;
}

// TransactMoney.Display=: the amount rising over the place (or the firer)
// for the player when the houses listed take it in. Delta 4 (Phobos
// 0.4.0.1): not over a firer (or, at the place, a target) hidden from the
// player.
void Show_Money(Keys const & keys, CoordStruct const & coords, TechnoClass const * firer, AbstractClass const * target)
{
	if (!keys.MoneyShown || keys.Money == 0 || firer == nullptr || firer->Owner == nullptr) {
		return; // Delta 1 moved nothing
	}
	HouseClass const * const player = HouseClass::CurrentPlayer;
	if (player == nullptr
		|| (player != HouseClass::Observer && !House_Affected(keys.MoneyHouses, firer->Owner, player))) {
		return;
	}
	if (Delta4::Text_Hidden(keys.MoneyAtFirer ? firer : target)) {
		return;
	}
	CoordStruct where = coords;
	if (keys.MoneyAtFirer) {
		firer->GetCoords(&where);
	}
	Gamma7::Add_Shown_Text(where.X, where.Y, where.Z, keys.Money, keys.MoneyOffsetX, keys.MoneyOffsetY);
}

// The house's weapon of a type named in LaunchSW=, or null.
SuperClass * Super_Of(HouseClass * house, char const * name)
{
	for (int i = 0; i < house->Supers.Count; ++i) {
		SuperClass * const super = house->Supers.Items[i];
		if (super != nullptr && super->Type != nullptr && Platform_Stricmp(super->Type->ID, name) == 0) {
			return super;
		}
	}
	return nullptr;
}

void Fire_Super(SuperClass * super, CellStruct const & cell, bool isPlayer)
{
	super->Launch(cell, isPlayer);
}

} // namespace

// LaunchSW='s launch (a seam for the tests).
void (*Super_Launch)(SuperClass *, CellStruct const &, bool) = &Fire_Super;

void Launch_Unready(SuperClass * super, CellStruct const & cell, bool isPlayer)
{
	// SuperClass::Launch goes off only for a ready weapon (every kind but
	// 4): the readiness is lent for the launch, the charge left as it is.
	bool const ready = super->IsReady;
	super->IsReady = true;
	Super_Launch(super, cell, isPlayer);
	super->IsReady = ready;
}

namespace {

// LaunchSW=: the house's weapons listed go off at the detonation's cell,
// those an enemy inhibitor (Ares' SW.Inhibitors=, Gamma 7) covers left
// out unless .IgnoreInhibitors=, those wanting a designator (SW.Designators=,
// Gamma 6) left out when .IgnoreDesignators=no. .RealLaunch=: only
// weapons the house has, its Money.Amount= (Gamma 1) given or taken,
// a cost it cannot meet leaving the weapon out; otherwise launched
// whether the house has the weapon or not (Delta 4, Phobos 0.4: the cost
// asked and paid either way). Modelled: the weapons' charge is left as it
// is.
void Launch_Supers(Keys const & keys, HouseClass * house, CoordStruct const & coords)
{
	if (keys.Supers.empty() || house == nullptr) {
		return;
	}
	CellStruct const cell{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
	for (std::string const & name : keys.Supers) {
		SuperClass * const super = Super_Of(house, name.c_str());
		if (!Launch_Listed(super, house, cell, keys.RealLaunch, keys.IgnoreInhibitors, keys.IgnoreDesignators)
			|| !keys.SuperMoneyShown) {
			continue;
		}
		// Delta 4: the Money.Amount= given or taken, over the target cell.
		int const money = Gamma1::Money_Amount(super->Type);
		HouseClass const * const player = HouseClass::CurrentPlayer;
		if (money == 0 || player == nullptr
			|| (player != HouseClass::Observer && !House_Affected(keys.SuperMoneyHouses, house, player))) {
			continue;
		}
		Gamma7::Add_Shown_Text(cell.X * 256 + 128, cell.Y * 256 + 128, coords.Z, money, keys.SuperMoneyOffsetX,
			keys.SuperMoneyOffsetY);
	}
}

} // namespace

SuperClass * Super_Named(HouseClass * house, char const * name)
{
	return house != nullptr && name != nullptr ? Super_Of(house, name) : nullptr;
}

bool Launch_Listed(SuperClass * super, HouseClass * house, CellStruct const & cell, bool realLaunch,
	bool ignoreInhibitors, bool ignoreDesignators)
{
	if (super == nullptr || house == nullptr) {
		return false;
	}
	SuperWeaponTypeClass const * const type = super->Type;
	if (!ignoreInhibitors && Gamma7::Inhibited(type, house, cell)) {
		return false;
	}
	if (!ignoreDesignators && Gamma6::Undesignated(type, house, cell)) {
		return false;
	}
	if (realLaunch || Delta4::In_Series()) {
		if (realLaunch && !super->IsPresent) {
			return false;
		}
		int const money = Gamma1::Money_Amount(type);
		if (money < 0 && house->Available_Money() < -static_cast<long>(money)) {
			return false;
		}
		if (money > 0) {
			house->GiveMoney(money);
		} else if (money < 0) {
			house->TakeMoney(-money);
		}
	}
	Launch_Unready(super, cell, house == HouseClass::CurrentPlayer);
	return true;
}

void Read_Warhead(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	static char const * const names[] = {"TransactMoney", "TransactMoney.Display", "TransactMoney.Display.AtFirer",
		"TransactMoney.Display.Houses", "TransactMoney.Display.Offset", "DetonateOnAllMapObjects",
		"DetonateOnAllMapObjects.AffectTargets", "DetonateOnAllMapObjects.AffectHouses",
		"DetonateOnAllMapObjects.AffectTypes", "DetonateOnAllMapObjects.IgnoreTypes",
		"DetonateOnAllMapObjects.RequireVerses", "NotHuman.DeathSequence", "AllowDamageOnSelf", "DecloakDamagedTargets",
		"ShakeIsLocal", "LaunchSW", "LaunchSW.RealLaunch", "LaunchSW.IgnoreInhibitors", "LaunchSW.IgnoreDesignators",
		"LaunchSW.DisplayMoney", "LaunchSW.DisplayMoney.Houses", "LaunchSW.DisplayMoney.Offset"};
	// LIBRARY Delta6 (Phobos 0.5): the DetonateOnAllMapObjects keys renamed.
	if (std::none_of(std::begin(names), std::end(names), [&](char const * name) { return ini->Exists(section, name); })
		&& !Delta6::Given(ini, section, "DetonateOnAllMapObjects.AffectsTarget")
		&& !Delta6::Given(ini, section, "DetonateOnAllMapObjects.AffectsHouse")) {
		return;
	}
	Keys & keys = warheads[warhead];
	char value[0x200];
	keys.Money = ini->ReadInteger(section, "TransactMoney", keys.Money);
	keys.MoneyShown = ini->ReadBool(section, "TransactMoney.Display", keys.MoneyShown);
	keys.MoneyAtFirer = ini->ReadBool(section, "TransactMoney.Display.AtFirer", keys.MoneyAtFirer);
	if (ini->ReadString(section, "TransactMoney.Display.Houses", "", value, sizeof value) > 0) {
		int const mask = House_Mask(value);
		if (mask != -1) {
			keys.MoneyHouses = mask;
		}
	}
	if (ini->ReadString(section, "TransactMoney.Display.Offset", "", value, sizeof value) > 0) {
		char const * const comma = std::strchr(value, ',');
		keys.MoneyOffsetX = std::atoi(value);
		keys.MoneyOffsetY = comma != nullptr ? std::atoi(comma + 1) : 0;
	}
	keys.OnAll = ini->ReadBool(section, "DetonateOnAllMapObjects", keys.OnAll);
	if (ini->ReadString(section,
			Delta6::Key(ini, section, "DetonateOnAllMapObjects.AffectsTarget", "DetonateOnAllMapObjects.AffectTargets"), "",
			value, sizeof value) > 0) {
		keys.OnAllTargets = Read_Targets(value);
	}
	if (ini->ReadString(section,
			Delta6::Key(ini, section, "DetonateOnAllMapObjects.AffectsHouse", "DetonateOnAllMapObjects.AffectHouses"), "",
			value, sizeof value) > 0) {
		int const mask = House_Mask(value);
		if (mask != -1) {
			keys.OnAllHouses = mask;
		}
	}
	if (ini->ReadString(section, "DetonateOnAllMapObjects.AffectTypes", "", value, sizeof value) > 0) {
		Read_Types(value, keys.OnAllTypes);
	}
	if (ini->ReadString(section, "DetonateOnAllMapObjects.IgnoreTypes", "", value, sizeof value) > 0) {
		Read_Types(value, keys.OnAllIgnored);
	}
	keys.OnAllVerses = ini->ReadBool(section, "DetonateOnAllMapObjects.RequireVerses", keys.OnAllVerses);
	int const sequence = ini->ReadInteger(section, "NotHuman.DeathSequence", keys.DeathSequence);
	keys.DeathSequence = sequence >= 1 && sequence <= 5 ? sequence : 0;
	keys.DamageSelf = ini->ReadBool(section, "AllowDamageOnSelf", keys.DamageSelf);
	keys.Decloak = ini->ReadBool(section, "DecloakDamagedTargets", keys.Decloak);
	keys.ShakeLocal = ini->ReadBool(section, "ShakeIsLocal", keys.ShakeLocal);
	if (ini->ReadString(section, "LaunchSW", "", value, sizeof value) > 0) {
		Read_Types(value, keys.Supers);
	}
	keys.RealLaunch = ini->ReadBool(section, "LaunchSW.RealLaunch", keys.RealLaunch);
	keys.IgnoreInhibitors = ini->ReadBool(section, "LaunchSW.IgnoreInhibitors", keys.IgnoreInhibitors);
	keys.IgnoreDesignators = ini->ReadBool(section, "LaunchSW.IgnoreDesignators", keys.IgnoreDesignators);
	if (Delta4::In_Series()) {
		keys.SuperMoneyShown = ini->ReadBool(section, "LaunchSW.DisplayMoney", keys.SuperMoneyShown);
		if (ini->ReadString(section, "LaunchSW.DisplayMoney.Houses", "", value, sizeof value) > 0) {
			int const mask = House_Mask(value);
			if (mask != -1) {
				keys.SuperMoneyHouses = mask;
			}
		}
		if (ini->ReadString(section, "LaunchSW.DisplayMoney.Offset", "", value, sizeof value) > 0) {
			char const * const comma = std::strchr(value, ',');
			keys.SuperMoneyOffsetX = std::atoi(value);
			keys.SuperMoneyOffsetY = comma != nullptr ? std::atoi(comma + 1) : 0;
		}
	}
}

bool Shake_Here(WarheadTypeClass const * warhead, CoordStruct const & coords)
{
	Keys const * const keys = Keys_Of(warhead);
	if (keys == nullptr || !keys->ShakeLocal) {
		return true;
	}
	if (TacticalClass::Instance == nullptr) {
		return false;
	}
	Point2D client{0, 0};
	TacticalClass::Instance->CoordsToClient(&coords, &client);
	RectangleStruct const & view = DSurface::ViewBounds;
	return client.X >= 0 && client.Y >= 0 && client.X < view.Width && client.Y < view.Height;
}

bool Damages_Self(WarheadTypeClass const * warhead)
{
	Keys const * const keys = Keys_Of(warhead);
	return keys != nullptr && keys->DamageSelf;
}

bool Decloaks(WarheadTypeClass const * warhead)
{
	Keys const * const keys = Keys_Of(warhead);
	return keys == nullptr || keys->Decloak;
}

int Death_Sequence(WarheadTypeClass const * warhead, int stock)
{
	Keys const * const keys = Keys_Of(warhead);
	if (keys == nullptr || keys->DeathSequence == 0) {
		return stock;
	}
	return static_cast<int>(Sequence::Die1) + keys->DeathSequence - 1;
}

namespace {

// The warhead goes off on the target with no projectile (as Ares'
// GenericWarhead and Delta 3's shield BreakWeapon=): MapClass's area
// damage, the damage animation, Delta 1's and Delta 2's warhead keys and
// this file's money text.
void Detonate_Generic(WarheadTypeClass * warhead, int damage, TechnoClass * target, TechnoClass * firer)
{
	if (warhead == nullptr || target == nullptr) {
		return;
	}
	CoordStruct where;
	target->GetCoords(&where);
	Detonate_At(warhead, damage, where, firer, firer != nullptr ? firer->Owner : nullptr, target);
}

} // namespace

void Detonate_At(WarheadTypeClass * warhead, int damage, CoordStruct const & where, TechnoClass * firer,
	HouseClass * house, AbstractClass * target)
{
	if (warhead == nullptr || depth >= DeepestDetonation) {
		return;
	}
	++depth;
	// The effects come below: none from the damage area itself (Delta 4).
	Delta4::Hold_Area_Effects(true);
	MapClass::DamageArea(where, damage, firer, warhead, true, house);
	Delta4::Hold_Area_Effects(false);
	CellStruct const cell{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
	LandType const land = MapClass::Instance.GetCellAt(cell)->Land;
	if (AnimTypeClass * const type = MapClass::SelectDamageAnimation(damage, warhead, land, where)) {
		Own_Anim(new AnimClass(type, where, 0, 1, 0x600, 0, false), house);
	}
	Warhead_Effects(warhead, where, firer, house, target);
	--depth;
}

void Warhead_Effects(WarheadTypeClass * warhead, CoordStruct const & where, TechnoClass * firer, HouseClass * house,
	AbstractClass * target)
{
	if (warhead == nullptr) {
		return;
	}
	Delta1::Detonated(warhead, where, firer);
	if (Keys const * const keys = Keys_Of(warhead)) {
		Show_Money(*keys, where, firer, target);
		Launch_Supers(*keys, house, where);
	}
	Delta2::Detonated(warhead, where, firer, target);
}

// Detonate_On's work (a seam for the tests).
void (*Detonation)(WarheadTypeClass *, int, TechnoClass *, TechnoClass *) = &Detonate_Generic;

void Detonate_On(WarheadTypeClass * warhead, int damage, TechnoClass * target, TechnoClass * firer)
{
	Detonation(warhead, damage, target, firer);
}

void Detonated(BulletClass * bullet, CoordStruct const & coords)
{
	if (bullet == nullptr) {
		return;
	}
	Keys const * const keys = Keys_Of(bullet->WH);
	if (keys == nullptr) {
		return;
	}
	TechnoClass * const firer = bullet->Owner;
	Show_Money(*keys, coords, firer, bullet->Target);
	Launch_Supers(*keys, Bullet_House(bullet), coords);
	// On every object of the map the filters let through, the bullet's
	// damage each; the main detonation follows as ever.
	// Delta 4's fix (Phobos 0.4), here for every series as it ends a
	// crash: a target is still the object it was when the list was made
	// (its UniqueID), not one made since at its address, as the rubble a
	// destroyed building leaves (Gamma 1's Rubble.Destroyed=).
	if (keys->OnAll && !onAllRunning) {
		onAllRunning = true;
		std::vector<TechnoClass *> const targets = All_Map_Objects(*keys, bullet->WH, Bullet_House(bullet));
		std::vector<int> ids;
		ids.reserve(targets.size());
		for (TechnoClass * const target : targets) {
			ids.push_back(target->UniqueID);
		}
		for (std::size_t i = 0; i < targets.size(); ++i) {
			TechnoClass * const target = targets[i];
			if (Present(target) && target->UniqueID == ids[i] && Standing(target)) {
				Detonate_On(bullet->WH, bullet->Health, target, firer);
			}
		}
		onAllRunning = false;
	}
}

void Reset_Warheads()
{
	warheads.clear();
	depth = 0;
	onAllRunning = false;
}

} // namespace Delta3
} // namespace Library
