// Library Delta 4 (Phobos 0.4): type conversion by warheads, superweapons
// and a change of hands, through Gamma 11's conversion (Change_Type, which
// needs no Ares in the series: the same kind only, never a building, with
// its limits).
//
// [Warhead] and [SuperWeapon] ConvertN.From= (a list of TechnoTypes; none
// for every one), ConvertN.To= (a TechnoType) and ConvertN.AffectedHouses=
// (none, owner/self, allies/ally, team, enemies/enemy, all; a warhead's
// default all, a superweapon's owner), N from 0 while ConvertN.To= is
// given; Convert.From=, Convert.To= and Convert.AffectedHouses= stand for
// a single pair when Convert0.To= is not given. A techno takes the first
// pair whose From= has its type and whose houses have its owner, and only
// that one (Phobos 0.4's fix: no pair converts the outcome of another).
// A warhead converts each techno its Phobos effects reach (Delta 2's
// Reached and Delta 4's Effects_Reach), the houses taken from the firer's;
// a superweapon on launch every techno on the map and inside transports,
// garrisons, absorbers and bunkers, the houses taken from its owner's.
//
// [TechnoType] Convert.HumanToComputer= and Convert.ComputerToHuman=: a
// foot that passes from a human player to a computer one (or the other
// way) takes that type (FootClass::SetOwningHouse: Owner_Changing before
// the change, Owner_Changed after it).

#include "library/delta4.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "library/delta3.h"
#include "library/delta6.h"
#include "library/gamma11.h"
#include "platform/stricmp.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta4 {

namespace {

struct Pair
{
	std::vector<std::string> From; // none: every type
	std::string To;
	int Houses = Delta3::HousesAll;
};

// By warhead or superweapon type.
std::unordered_map<void const *, std::vector<Pair>> pairs;

struct OwnerKeys
{
	std::string HumanToComputer; // Convert.HumanToComputer=
	std::string ComputerToHuman; // Convert.ComputerToHuman=
};

std::unordered_map<TechnoTypeClass const *, OwnerKeys> owners;

// The foot changing hands and whether a human controlled it.
TechnoClass const * changing = nullptr;
bool changingFromHuman = false;

std::string Trimmed(char const * text)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	std::string value(text);
	while (!value.empty() && (value.back() == ' ' || value.back() == '\t')) {
		value.pop_back();
	}
	return value;
}

bool Is_None(std::string const & name)
{
	return name.empty() || Platform_Stricmp(name.c_str(), "none") == 0 || Platform_Stricmp(name.c_str(), "<none>") == 0;
}

// One pair's keys under `prefix` ("Convert0", "Convert"): false when its
// To= is not given.
bool Read_Pair(INIClass * ini, char const * section, char const * prefix, int fallback, Pair & pair)
{
	char key[0x40];
	char value[0x400];
	std::snprintf(key, sizeof(key), "%s.To", prefix);
	if (!ini->Exists(section, key)) {
		return false;
	}
	ini->ReadString(section, key, "", value, sizeof(value));
	pair.To = Trimmed(value);
	std::snprintf(key, sizeof(key), "%s.From", prefix);
	pair.From.clear();
	if (ini->ReadString(section, key, "", value, sizeof(value)) > 0) {
		char * rest = value;
		while (char * const token = std::strtok(rest, ",")) {
			rest = nullptr;
			std::string const name = Trimmed(token);
			if (!Is_None(name)) {
				pair.From.push_back(name);
			}
		}
	}
	pair.Houses = fallback;
	// LIBRARY Delta6 (Phobos 0.5): renamed ConvertN.AffectsHouse=.
	std::snprintf(key, sizeof(key), "%s.AffectedHouses", prefix);
	char newer[64];
	std::snprintf(newer, sizeof(newer), "%s.AffectsHouse", prefix);
	if (ini->ReadString(section, Delta6::Key(ini, section, newer, key), "", value, sizeof(value)) > 0) {
		int const mask = Delta3::House_Mask(value);
		if (mask >= 0) {
			pair.Houses = mask;
		}
	}
	return true;
}

void Read_Pairs(void const * owner, INIClass * ini, char const * section, int fallback)
{
	std::vector<Pair> list;
	for (int n = 0;; ++n) {
		char prefix[0x20];
		std::snprintf(prefix, sizeof(prefix), "Convert%d", n);
		Pair pair;
		if (!Read_Pair(ini, section, prefix, fallback, pair)) {
			break;
		}
		list.push_back(pair);
	}
	if (list.empty()) {
		Pair pair;
		if (Read_Pair(ini, section, "Convert", fallback, pair)) {
			list.push_back(pair);
		}
	}
	if (!list.empty()) {
		pairs[owner] = list;
	} else {
		pairs.erase(owner);
	}
}

// The type of `name` of the techno's own kind; none for another kind, an
// unknown name or a building.
TechnoTypeClass * Of_Kind(TechnoClass const * techno, std::string const & name)
{
	if (Is_None(name)) {
		return nullptr;
	}
	switch (techno->WhatAmI()) {
	case AbstractType::Unit: {
		int const index = UnitTypeClass::FindIndex(name.c_str());
		return index >= 0 ? UnitTypeClass::Array.Items[index] : nullptr;
	}
	case AbstractType::Infantry: {
		int const index = InfantryTypeClass::FindIndex(name.c_str());
		return index >= 0 ? InfantryTypeClass::Array.Items[index] : nullptr;
	}
	case AbstractType::Aircraft: {
		int const index = AircraftTypeClass::FindIndex(name.c_str());
		return index >= 0 ? AircraftTypeClass::Array.Items[index] : nullptr;
	}
	default:
		return nullptr;
	}
}

// The first pair for the techno: its type among From= (or none given),
// its owner among the houses of `house`'s (all: whoever fired).
Pair const * First_Pair(std::vector<Pair> const & list, HouseClass const * house, TechnoClass const * techno)
{
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (type == nullptr) {
		return nullptr;
	}
	for (Pair const & pair : list) {
		bool listed = pair.From.empty();
		for (std::string const & name : pair.From) {
			listed = listed || Platform_Stricmp(name.c_str(), type->ID) == 0;
		}
		if (!listed) {
			continue;
		}
		if (pair.Houses == Delta3::HousesAll || Delta3::House_Affected(pair.Houses, house, techno->Owner)) {
			return &pair;
		}
	}
	return nullptr;
}

bool Convert_By(std::vector<Pair> const & list, HouseClass const * house, TechnoClass * techno)
{
	if (techno == nullptr || techno->WhatAmI() == AbstractType::Building) {
		return false;
	}
	Pair const * const pair = First_Pair(list, house, techno);
	if (pair == nullptr) {
		return false;
	}
	TechnoTypeClass * const to = Of_Kind(techno, pair->To);
	return to != nullptr && Gamma11::Change_Type(techno, to);
}

} // namespace

void Read_Warhead_Converts(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	Read_Pairs(warhead, ini, warhead->ID, Delta3::HousesAll);
}

void Read_Super_Converts(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	Read_Pairs(type, ini, type->ID, Delta3::HousesOwner);
}

void Read_Owner_Converts(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (owners.count(type) == 0 && !ini->Exists(section, "Convert.HumanToComputer")
		&& !ini->Exists(section, "Convert.ComputerToHuman")) {
		return;
	}
	OwnerKeys & keys = owners[type];
	char value[0x40];
	if (ini->Exists(section, "Convert.HumanToComputer")) {
		ini->ReadString(section, "Convert.HumanToComputer", "", value, sizeof(value));
		keys.HumanToComputer = Trimmed(value);
	}
	if (ini->Exists(section, "Convert.ComputerToHuman")) {
		ini->ReadString(section, "Convert.ComputerToHuman", "", value, sizeof(value));
		keys.ComputerToHuman = Trimmed(value);
	}
}

bool Warhead_Converts(WarheadTypeClass const * warhead)
{
	return In_Series() && !pairs.empty() && warhead != nullptr && pairs.count(warhead) != 0;
}

bool Warhead_Convert(WarheadTypeClass const * warhead, HouseClass const * house, TechnoClass * techno)
{
	if (!Warhead_Converts(warhead)) {
		return false;
	}
	return Convert_By(pairs.find(warhead)->second, house, techno);
}

int Super_Convert(SuperClass const * super)
{
	if (!In_Series() || pairs.empty() || super == nullptr || super->Type == nullptr) {
		return 0;
	}
	auto const found = pairs.find(super->Type);
	if (found == pairs.end()) {
		return 0;
	}
	// Every techno, those inside others too; the list taken first, as a
	// conversion moves counts.
	std::vector<TechnoClass *> all;
	all.reserve(static_cast<std::size_t>(TechnoClass::Array.Count));
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		all.push_back(TechnoClass::Array.Items[i]);
	}
	int converted = 0;
	for (TechnoClass * const techno : all) {
		if (techno != nullptr && techno->IsAlive && Convert_By(found->second, super->Owner, techno)) {
			++converted;
		}
	}
	return converted;
}

void Owner_Changing(TechnoClass const * techno)
{
	if (!In_Series() || owners.empty() || techno == nullptr || techno->Owner == nullptr) {
		changing = nullptr;
		return;
	}
	changing = techno;
	changingFromHuman = techno->Owner->IsControlledByHuman();
}

void Owner_Changed(TechnoClass * techno)
{
	if (changing == nullptr || techno != changing) {
		changing = nullptr;
		return;
	}
	changing = nullptr;
	if (techno->Owner == nullptr) {
		return;
	}
	bool const human = techno->Owner->IsControlledByHuman();
	if (human == changingFromHuman) {
		return;
	}
	auto const found = owners.find(techno->GetTechnoType());
	if (found == owners.end()) {
		return;
	}
	std::string const & name = human ? found->second.ComputerToHuman : found->second.HumanToComputer;
	if (TechnoTypeClass * const to = Of_Kind(techno, name)) {
		Gamma11::Change_Type(techno, to);
	}
}

void Reset_Converts()
{
	pairs.clear();
	owners.clear();
	changing = nullptr;
	changingFromHuman = false;
}

} // namespace Delta4
} // namespace Library
