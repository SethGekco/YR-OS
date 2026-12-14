// Library Gamma 7 (Ares 0.A and 0.B): unit tags; gamma7.h.
// [TechnoType] ProtectedDriver.MinHealth= (new/killingdrivers), [Warhead]
// DeathWeapon.Suppress=, DeathWeapon.SuppressVehicles=,
// DeathWeapon.SuppressInfantry= (new/warheads/deathweapon), [TechnoType]
// SelfHealing.Rate=, .Max=, .RookieMax=, .VeteranMax=, .EliteMax=,
// .Amount=, .RookieAmount=, .VeteranAmount=, .EliteAmount=
// (new/selfheal).

#include "library/gamma7.h"

#include "ini/iniclass.h"
#include "library/gamma11.h"
#include "techno/technoclass.h"
#include "text/stricmp.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <cctype>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Gamma7 {

namespace {

struct UnitKeys
{
	double MinHealth = -1.0;               // ProtectedDriver.MinHealth=: -1 not given
	double HealRate = -1.0;                // SelfHealing.Rate=: -1 not given
	double HealMax[3] = {-1.0, -1.0, -1.0}; // rookie, veteran, elite: -1 not given
	int HealAmount[3] = {-1, -1, -1};       // -1 not given
};

std::unordered_map<TechnoTypeClass const *, UnitKeys> Units;

struct SuppressKeys
{
	std::vector<std::string> Types; // DeathWeapon.Suppress=, upper case
	bool Vehicles = false;          // DeathWeapon.SuppressVehicles=
	bool Infantry = false;          // DeathWeapon.SuppressInfantry=
};

std::unordered_map<WarheadTypeClass const *, SuppressKeys> Suppress;

WarheadTypeClass const * Killing = nullptr; // the warhead of the blow being dealt

std::string Upper(char const * text)
{
	std::string upper = text != nullptr ? text : "";
	for (char & c : upper) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return upper;
}

std::vector<std::string> Names(char * value)
{
	std::vector<std::string> names;
	for (char * piece = std::strtok(value, ","); piece != nullptr; piece = std::strtok(nullptr, ",")) {
		while (*piece == ' ' || *piece == '\t') {
			++piece;
		}
		std::size_t length = std::strlen(piece);
		while (length > 0 && (piece[length - 1] == ' ' || piece[length - 1] == '\t')) {
			piece[--length] = '\0';
		}
		if (length != 0 && Game_stricmp(piece, "none") != 0) {
			names.push_back(Upper(piece));
		}
	}
	return names;
}

UnitKeys const * Keys_Of(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr || Units.empty()) {
		return nullptr;
	}
	auto const found = Units.find(type);
	return found != Units.end() ? &found->second : nullptr;
}

// The object's rank: 0 rookie, 1 veteran, 2 elite.
int Rank_Of(TechnoClass const * techno)
{
	return techno->Veterancy.IsElite() ? 2 : techno->Veterancy.IsVeteran() ? 1 : 0;
}

} // namespace

void Read_Unit_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const MaxKeys[3] = {"SelfHealing.RookieMax", "SelfHealing.VeteranMax", "SelfHealing.EliteMax"};
	static char const * const AmountKeys[3] = {"SelfHealing.RookieAmount", "SelfHealing.VeteranAmount",
		"SelfHealing.EliteAmount"};
	bool any = ini->Exists(section, "ProtectedDriver.MinHealth") || ini->Exists(section, "SelfHealing.Rate")
		|| ini->Exists(section, "SelfHealing.Max") || ini->Exists(section, "SelfHealing.Amount");
	for (int rank = 0; rank < 3 && !any; ++rank) {
		any = ini->Exists(section, MaxKeys[rank]) || ini->Exists(section, AmountKeys[rank]);
	}
	if (!any) {
		return;
	}
	UnitKeys & keys = Units[type];
	if (ini->Exists(section, "ProtectedDriver.MinHealth")) {
		keys.MinHealth = ini->ReadDouble(section, "ProtectedDriver.MinHealth", 1.0);
	}
	if (ini->Exists(section, "SelfHealing.Rate")) {
		keys.HealRate = ini->ReadDouble(section, "SelfHealing.Rate", 0.0);
	}
	// The base key sets the three ranks, each rank's key read after it.
	if (ini->Exists(section, "SelfHealing.Max")) {
		double const max = ini->ReadDouble(section, "SelfHealing.Max", 1.0);
		for (double & each : keys.HealMax) {
			each = max < 0.0 ? 0.0 : max;
		}
	}
	if (ini->Exists(section, "SelfHealing.Amount")) {
		int const amount = ini->ReadInteger(section, "SelfHealing.Amount", 1);
		for (int & each : keys.HealAmount) {
			each = amount < 0 ? 0 : amount;
		}
	}
	for (int rank = 0; rank < 3; ++rank) {
		if (ini->Exists(section, MaxKeys[rank])) {
			double const max = ini->ReadDouble(section, MaxKeys[rank], 1.0);
			keys.HealMax[rank] = max < 0.0 ? 0.0 : max;
		}
		if (ini->Exists(section, AmountKeys[rank])) {
			int const amount = ini->ReadInteger(section, AmountKeys[rank], 1);
			keys.HealAmount[rank] = amount < 0 ? 0 : amount;
		}
	}
}

void Read_Unit_Warhead(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	bool const types = ini->Exists(section, "DeathWeapon.Suppress");
	bool const vehicles = ini->Exists(section, "DeathWeapon.SuppressVehicles");
	bool const infantry = ini->Exists(section, "DeathWeapon.SuppressInfantry");
	if (!types && !vehicles && !infantry) {
		return;
	}
	SuppressKeys & keys = Suppress[warhead];
	if (types) {
		char value[0x400];
		ini->ReadString(section, "DeathWeapon.Suppress", "", value, sizeof value);
		keys.Types = Names(value);
	}
	keys.Vehicles = ini->ReadBool(section, "DeathWeapon.SuppressVehicles", keys.Vehicles);
	keys.Infantry = ini->ReadBool(section, "DeathWeapon.SuppressInfantry", keys.Infantry);
}

double Driver_Min_Health(TechnoTypeClass const * type, bool shielded)
{
	UnitKeys const * const keys = Keys_Of(type);
	if (keys != nullptr && keys->MinHealth >= 0.0) {
		return keys->MinHealth;
	}
	return shielded ? 0.0 : 1.0;
}

void Set_Killing_Warhead(WarheadTypeClass const * warhead)
{
	Killing = warhead;
}

bool Death_Weapon_Suppressed(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr || Killing == nullptr || Suppress.empty()) {
		return false;
	}
	auto const found = Suppress.find(Killing);
	if (found == Suppress.end()) {
		return false;
	}
	AbstractType const kind = techno->WhatAmI();
	if ((found->second.Vehicles && kind == AbstractType::Unit)
		|| (found->second.Infantry && kind == AbstractType::Infantry)) {
		return true;
	}
	std::string const name = Upper(techno->GetTechnoType()->ID);
	for (std::string const & entry : found->second.Types) {
		if (entry == name) {
			return true;
		}
	}
	return false;
}

double Self_Heal_Rate(TechnoClass const * techno, double fallback)
{
	UnitKeys const * const keys = techno != nullptr ? Keys_Of(techno->GetTechnoType()) : nullptr;
	return keys != nullptr && keys->HealRate >= 0.0 ? keys->HealRate : fallback;
}

int Self_Healed(TechnoClass const * techno, int fallback)
{
	// Gamma 11 (Ares 2.0): SelfHealing.CombatDelay=.
	if (Gamma11::Heal_Paused(techno)) {
		return techno->Health;
	}
	UnitKeys const * const keys = techno != nullptr ? Keys_Of(techno->GetTechnoType()) : nullptr;
	if (keys == nullptr) {
		return fallback;
	}
	int const rank = Rank_Of(techno);
	int const strength = techno->GetTechnoType()->Strength;
	int const amount = keys->HealAmount[rank] >= 0 ? keys->HealAmount[rank] : 1;
	int cap = strength;
	if (keys->HealMax[rank] >= 0.0 && keys->HealMax[rank] < 1.0) {
		cap = static_cast<int>(static_cast<double>(strength) * keys->HealMax[rank]);
	}
	int const health = techno->Health;
	if (health >= cap) {
		return health;
	}
	return health + amount < cap ? health + amount : cap;
}

void Reset_Units()
{
	Units.clear();
	Suppress.clear();
	Killing = nullptr;
}

} // namespace Gamma7
} // namespace Library
