// Library Delta 6 (Phobos 0.5): targeting, repair costs, mirage
// disguises and parasites; delta6.h.
//
// - [CombatDamage] CanTarget.IronCurtained= (yes; a human player's),
//   CanTargetAI.IronCurtained= (no; the computer's) and a weapon's own
//   CanTarget.IronCurtained= (the [CombatDamage] one for its owner by
//   default): whether the weapon may fire at an iron-curtained techno
//   (TechnoClass::GetFireError; gamemd refuses the computer's only).
// - [Weapon] CanTarget.MaxHealth= (1.0) and CanTarget.MinHealth= (0.0),
//   a share of Strength ("50%" or 0.5): the weapon takes a techno target
//   only at or below the first and above the second; a target with no
//   health left is not asked (Health_Allows, from Delta 3's Can_Target
//   and Pick_Weapon: the fire error and the weapon choice).
//   CanTargetVeterancy= (all; none, rookie, veteran, elite): only a techno
//   of a listed rank (a negative veterancy is a rookie: modelled).
// - [Warhead] AffectsBelowPercent= (1.0), AffectsAbovePercent= (0.0) and
//   AffectsVeterancy= (all) hold a warhead off a techno the same way: no
//   damage (TechnoClass::ReceiveDamage, beside AffectsAllies=) and none of
//   Phobos' own effects (Delta 4's Effects_Reach) (Warhead_Affects).
// - [CombatDamage] AutoTarget.IronCurtained= (yes) and a weapon's own: no,
//   a human player's techno does not pick an iron-curtained techno by
//   itself (TechnoClass::CanAutoTargetObject); the computer is not asked.
// - [General] DisableOveroptimizationInTargeting= (no): yes, the target
//   search goes on past a target found a quarter or half of the way out
//   (TechnoClass::GreatestThreat's rings).
// - [General] FixRepairStepCost= (no): yes, a repair step costs the
//   type's cost times RepairStep / Strength times RepairPercent, not
//   divided by Strength / RepairStep cut to a whole number first
//   (TechnoTypeClass::GetRepairStepCost and Delta 4's repair keys); cut to
//   a whole number, at least 1 (modelled, as gamemd's).
// - [VehicleType] DefaultMirageDisguises= (TerrainTypes): the vehicle's
//   own list for its disguise (UnitClass's mirage update); not given or
//   empty, [General]'s (modelled).
// - [Warhead] RemoveParasite.Allow=, RemoveParasite.Disallow= (lists of
//   TechnoTypes): the parasites a removing warhead (Delta 4's
//   RemoveParasite=, or healing) takes off; empty Allow= is every type not
//   in Disallow=.
// - [TechnoType] MaxGuardRange= (16 cells): the cap of the scan range
//   (TechnoClass::GetGuardRange's 0x1000 leptons, after the doubling).
//   AreaGuardRange= (cells; not given, GuardRange=): the GuardRange= of a
//   techno on the Area Guard mission.
// - [TechnoType] IgnoreForBaseCenter= (no): a building of the type does
//   not count toward its house's base centre (HouseClass::RecalcCenter).
//   Phobos also leaves such technos out of the first base centre made
//   from a house's starting units; no such calculation is known in
//   gamemd's code here, so only buildings are asked (modelled).

#include "library/delta6.h"

#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "mission/missioncontrolclass.h"
#include "platform/stricmp.h"
#include "techno/technoclass.h"
#include "terraintype/terraintypeclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta6 {

namespace {

// Veterancy masks (CanTargetVeterancy=, AffectsVeterancy=).
unsigned const Rookie = 1;
unsigned const Veteran = 2;
unsigned const Elite = 4;
unsigned const AllRanks = 7;

// CanTarget.MaxHealth=, .MinHealth=, CanTargetVeterancy= (a weapon's);
// AffectsBelowPercent=, AffectsAbovePercent=, AffectsVeterancy= (a
// warhead's).
struct HealthRange
{
	double Max = 1.0;
	double Min = 0.0;
	unsigned Ranks = AllRanks;
};
std::unordered_map<WeaponTypeClass const *, HealthRange> healthRanges;
std::unordered_map<WarheadTypeClass const *, HealthRange> warheadRanges;

unsigned Read_Ranks(INIClass * ini, char const * section, char const * key, unsigned ranks)
{
	char value[128];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return ranks;
	}
	unsigned read = 0;
	for (char * word = std::strtok(value, ","); word != nullptr; word = std::strtok(nullptr, ",")) {
		while (*word == ' ' || *word == '\t') {
			++word;
		}
		char * end = word + std::strlen(word);
		while (end > word && (end[-1] == ' ' || end[-1] == '\t')) {
			*--end = '\0';
		}
		if (Platform_Stricmp(word, "rookie") == 0) {
			read |= Rookie;
		} else if (Platform_Stricmp(word, "veteran") == 0) {
			read |= Veteran;
		} else if (Platform_Stricmp(word, "elite") == 0) {
			read |= Elite;
		} else if (Platform_Stricmp(word, "all") == 0) {
			read |= AllRanks;
		}
	}
	return read;
}

unsigned Rank_Of(TechnoClass const * techno)
{
	return techno->Veterancy.IsElite() ? Elite : techno->Veterancy.IsVeteran() ? Veteran : Rookie;
}

// Whether `techno` passes the range (its health unasked when none is left).
bool In_Range(HealthRange const & range, TechnoClass const * techno)
{
	if ((range.Ranks & Rank_Of(techno)) == 0) {
		return false;
	}
	if (techno->Health <= 0) {
		return true;
	}
	double const share = techno->GetHealthPercentage();
	return share <= range.Max && share > range.Min;
}
bool canTargetHuman = true;  // [CombatDamage] CanTarget.IronCurtained=
bool canTargetAI = false;    // [CombatDamage] CanTargetAI.IronCurtained=
bool autoTarget = true;      // [CombatDamage] AutoTarget.IronCurtained=
bool fullScan = false;       // [General] DisableOveroptimizationInTargeting=
bool preciseRepair = false;  // [General] FixRepairStepCost=

struct WeaponKeys
{
	int CanTarget = -1;  // CanTarget.IronCurtained=; -1 not given
	int AutoTarget = -1; // AutoTarget.IronCurtained=
};

struct ParasiteKeys
{
	std::vector<std::string> Allow;    // RemoveParasite.Allow=
	std::vector<std::string> Disallow; // RemoveParasite.Disallow=
};

std::unordered_map<WeaponTypeClass const *, WeaponKeys> weapons;
std::unordered_map<TechnoTypeClass const *, std::vector<TerrainTypeClass *>> mirages;
std::unordered_map<WarheadTypeClass const *, ParasiteKeys> parasites;

struct RangeKeys
{
	int MaxGuard = -1;  // MaxGuardRange=, leptons; -1 not given
	int AreaGuard = -1; // AreaGuardRange=, leptons
	bool IgnoreCenter = false; // IgnoreForBaseCenter=
};

std::unordered_map<TechnoTypeClass const *, RangeKeys> ranges;

// A distance in cells as leptons, cut to a whole number (modelled).
int Leptons(double cells)
{
	return static_cast<int>(cells * 256.0);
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

// The words of a list key; false when it is not given.
bool Words(INIClass * ini, char const * section, char const * key, std::vector<std::string> * words)
{
	if (!ini->Exists(section, key)) {
		return false;
	}
	char value[0x800];
	ini->ReadString(section, key, "", value, sizeof(value));
	words->clear();
	for (char * word = std::strtok(value, ","); word != nullptr; word = std::strtok(nullptr, ",")) {
		char * const name = Trim(word);
		if (*name != '\0' && Platform_Stricmp(name, "none") != 0) {
			words->push_back(name);
		}
	}
	return true;
}

bool Listed(std::vector<std::string> const & names, TechnoTypeClass const * type)
{
	for (std::string const & name : names) {
		if (Platform_Stricmp(name.c_str(), type->ID) == 0) {
			return true;
		}
	}
	return false;
}

WeaponTypeClass const * Weapon_Of(TechnoClass const * techno, int weaponIndex)
{
	WeaponStruct * const slot = const_cast<TechnoClass *>(techno)->GetWeapon(weaponIndex);
	return slot != nullptr ? slot->WeaponType : nullptr;
}

} // namespace

void Read_Targeting_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	canTargetHuman = ini->ReadBool("CombatDamage", "CanTarget.IronCurtained", canTargetHuman);
	canTargetAI = ini->ReadBool("CombatDamage", "CanTargetAI.IronCurtained", canTargetAI);
	autoTarget = ini->ReadBool("CombatDamage", "AutoTarget.IronCurtained", autoTarget);
	fullScan = ini->ReadBool("General", "DisableOveroptimizationInTargeting", fullScan);
	preciseRepair = ini->ReadBool("General", "FixRepairStepCost", preciseRepair);
}

// A share: "50%" or 0.5; `value` when not given or not a number.
double Read_Share(INIClass * ini, char const * section, char const * key, double value)
{
	char text[64];
	if (ini->ReadString(section, key, "", text, sizeof(text)) <= 0) {
		return value;
	}
	char * end = nullptr;
	double const read = std::strtod(text, &end);
	if (end == text) {
		return value;
	}
	while (*end == ' ' || *end == '\t') {
		++end;
	}
	return *end == '%' ? read / 100.0 : read;
}

void Read_Targeting_Weapon(WeaponTypeClass * weapon, INIClass * ini)
{
	if (!In_Series() || weapon == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = weapon->ID;
	if (ini->Exists(section, "CanTarget.MaxHealth") || ini->Exists(section, "CanTarget.MinHealth")
		|| ini->Exists(section, "CanTargetVeterancy")) {
		HealthRange & range = healthRanges[weapon];
		range.Max = Read_Share(ini, section, "CanTarget.MaxHealth", range.Max);
		range.Min = Read_Share(ini, section, "CanTarget.MinHealth", range.Min);
		range.Ranks = Read_Ranks(ini, section, "CanTargetVeterancy", range.Ranks);
	}
	bool const target = ini->Exists(section, "CanTarget.IronCurtained");
	bool const automatic = ini->Exists(section, "AutoTarget.IronCurtained");
	if (!target && !automatic) {
		return;
	}
	WeaponKeys & keys = weapons[weapon];
	if (target) {
		keys.CanTarget = ini->ReadBool(section, "CanTarget.IronCurtained", keys.CanTarget == 1) ? 1 : 0;
	}
	if (automatic) {
		keys.AutoTarget = ini->ReadBool(section, "AutoTarget.IronCurtained", keys.AutoTarget != 0) ? 1 : 0;
	}
}

void Read_Targeting_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (ini->Exists(section, "MaxGuardRange") || ini->Exists(section, "AreaGuardRange")
		|| ini->Exists(section, "IgnoreForBaseCenter")) {
		RangeKeys & keys = ranges[type];
		if (ini->Exists(section, "MaxGuardRange")) {
			keys.MaxGuard = Leptons(ini->ReadDouble(section, "MaxGuardRange", 16.0));
		}
		if (ini->Exists(section, "AreaGuardRange")) {
			char value[32];
			keys.AreaGuard = ini->ReadString(section, "AreaGuardRange", "", value, sizeof(value)) > 0
				? Leptons(ini->ReadDouble(section, "AreaGuardRange", 0.0)) : -1;
		}
		keys.IgnoreCenter = ini->ReadBool(section, "IgnoreForBaseCenter", keys.IgnoreCenter);
	}
	if (type->WhatAmI() != AbstractType::UnitType || !ini->Exists(type->ID, "DefaultMirageDisguises")) {
		return;
	}
	std::vector<std::string> names;
	Words(ini, type->ID, "DefaultMirageDisguises", &names);
	std::vector<TerrainTypeClass *> & list = mirages[type];
	list.clear();
	for (std::string const & name : names) {
		TerrainTypeClass * const terrain = TerrainTypeClass::FindOrAllocate(name.c_str());
		if (terrain != nullptr) {
			list.push_back(terrain);
		}
	}
	if (list.empty()) {
		mirages.erase(type);
	}
}

void Read_Targeting_Warhead(WarheadTypeClass * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	if (ini->Exists(section, "AffectsBelowPercent") || ini->Exists(section, "AffectsAbovePercent")
		|| ini->Exists(section, "AffectsVeterancy")) {
		HealthRange & range = warheadRanges[warhead];
		range.Max = Read_Share(ini, section, "AffectsBelowPercent", range.Max);
		range.Min = Read_Share(ini, section, "AffectsAbovePercent", range.Min);
		range.Ranks = Read_Ranks(ini, section, "AffectsVeterancy", range.Ranks);
	}
	if (!ini->Exists(section, "RemoveParasite.Allow") && !ini->Exists(section, "RemoveParasite.Disallow")) {
		return;
	}
	ParasiteKeys & keys = parasites[warhead];
	Words(ini, section, "RemoveParasite.Allow", &keys.Allow);
	Words(ini, section, "RemoveParasite.Disallow", &keys.Disallow);
}

bool Curtain_Blocks(TechnoClass const * techno, int weaponIndex, bool gamemd)
{
	if (!In_Series() || techno == nullptr || techno->Owner == nullptr) {
		return gamemd;
	}
	bool const human = techno->Owner->IsHumanPlayer;
	bool allowed = human ? canTargetHuman : canTargetAI;
	auto const found = weapons.find(Weapon_Of(techno, weaponIndex));
	if (found != weapons.end() && found->second.CanTarget >= 0) {
		allowed = found->second.CanTarget == 1;
	}
	return !allowed;
}

bool Curtain_Skipped(TechnoClass const * techno, int weaponIndex, TechnoClass const * target)
{
	if (!In_Series() || techno == nullptr || target == nullptr || techno->Owner == nullptr
		|| !techno->Owner->IsHumanPlayer || !target->IsIronCurtained()) {
		return false;
	}
	bool automatic = autoTarget;
	auto const found = weapons.find(Weapon_Of(techno, weaponIndex));
	if (found != weapons.end() && found->second.AutoTarget >= 0) {
		automatic = found->second.AutoTarget == 1;
	}
	return !automatic;
}

bool Health_Filters_Any()
{
	return In_Series() && !healthRanges.empty();
}

bool Health_Allows(WeaponTypeClass const * weapon, AbstractClass const * target)
{
	if (healthRanges.empty() || !In_Series() || weapon == nullptr || target == nullptr
		|| (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
		return true;
	}
	auto const found = healthRanges.find(weapon);
	return found == healthRanges.end() || In_Range(found->second, static_cast<TechnoClass const *>(target));
}

bool Warhead_Affects(WarheadTypeClass const * warhead, TechnoClass const * techno)
{
	if (warheadRanges.empty() || !In_Series() || warhead == nullptr || techno == nullptr) {
		return true;
	}
	auto const found = warheadRanges.find(warhead);
	return found == warheadRanges.end() || In_Range(found->second, techno);
}

bool Full_Scan()
{
	return In_Series() && fullScan;
}

int Precise_Step_Cost(int cost, int strength, int step, double percent)
{
	if (!In_Series() || !preciseRepair || strength <= 0 || step <= 0) {
		return -1;
	}
	int const result = static_cast<int>(static_cast<double>(cost) * step / strength * percent);
	return result > 1 ? result : 1;
}

int Mirage_Count(TechnoTypeClass const * type, int count)
{
	if (!In_Series() || mirages.empty()) {
		return count;
	}
	auto const found = mirages.find(type);
	return found != mirages.end() ? static_cast<int>(found->second.size()) : count;
}

TerrainTypeClass * Mirage_Disguise(TechnoTypeClass const * type, int index, TerrainTypeClass * const * stock)
{
	if (In_Series() && !mirages.empty()) {
		auto const found = mirages.find(type);
		if (found != mirages.end()) {
			return index < static_cast<int>(found->second.size()) ? found->second[static_cast<std::size_t>(index)] : nullptr;
		}
	}
	return stock[index];
}

bool Parasite_Removable(WarheadTypeClass const * warhead, TechnoClass const * parasite)
{
	if (!In_Series() || parasites.empty() || warhead == nullptr || parasite == nullptr) {
		return true;
	}
	auto const found = parasites.find(warhead);
	if (found == parasites.end()) {
		return true;
	}
	TechnoTypeClass const * const type = parasite->GetTechnoType();
	if (!found->second.Allow.empty() && !Listed(found->second.Allow, type)) {
		return false;
	}
	return !Listed(found->second.Disallow, type);
}

int Guard_Range(TechnoClass const * techno, int guardRange)
{
	if (!In_Series() || ranges.empty() || techno == nullptr || techno->CurrentMission != Mission::Area_Guard) {
		return guardRange;
	}
	auto const found = ranges.find(techno->GetTechnoType());
	return found != ranges.end() && found->second.AreaGuard >= 0 ? found->second.AreaGuard : guardRange;
}

int Max_Guard_Range(TechnoClass const * techno, int cap)
{
	if (!In_Series() || ranges.empty() || techno == nullptr) {
		return cap;
	}
	auto const found = ranges.find(techno->GetTechnoType());
	return found != ranges.end() && found->second.MaxGuard >= 0 ? found->second.MaxGuard : cap;
}

bool Ignored_For_Center(TechnoClass const * techno)
{
	if (!In_Series() || ranges.empty() || techno == nullptr) {
		return false;
	}
	auto const found = ranges.find(techno->GetTechnoType());
	return found != ranges.end() && found->second.IgnoreCenter;
}

void Reset_Targeting()
{
	canTargetHuman = true;
	canTargetAI = false;
	autoTarget = true;
	fullScan = false;
	preciseRepair = false;
	weapons.clear();
	healthRanges.clear();
	warheadRanges.clear();
	mirages.clear();
	parasites.clear();
	ranges.clear();
}

} // namespace Delta6
} // namespace Library
