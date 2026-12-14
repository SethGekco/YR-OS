// Library Gamma 10 (Ares 0.E): the new veteran and elite abilities and
// KillDriver as regular damage (new/veteranabilities,
// new/killingdrivers; gamma10.h).

#include "library/gamma10.h"

#include "ini/iniclass.h"
#include "platform/stricmp.h"
#include "runtime/fpu.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <cstring>
#include <unordered_map>

namespace Library {
namespace Gamma10 {

namespace {

char const * const Names[] = {"RADIMMUNE", "UNWARPABLE", "POISONIMMUNE", "PSIONICWEAPONIMMUNE", "PSIONICSIMMUNE",
	"PROTECTED_DRIVER"};
int const Count = static_cast<int>(sizeof(Names) / sizeof(Names[0]));

struct Abilities
{
	unsigned Veteran = 0;
	unsigned Elite = 0;
};
std::unordered_map<TechnoTypeClass const *, Abilities> Types;
std::unordered_map<WarheadTypeClass const *, double> Chances; // KillDriver.Chance=, when given

// The abilities named in `key` (a comma-separated list), or `known` when
// the key is not given.
unsigned Read_List(INIClass * ini, char const * section, char const * key, unsigned known)
{
	char buffer[512];
	if (ini->ReadString(section, key, "", buffer, sizeof buffer) <= 0) {
		return known;
	}
	unsigned mask = 0;
	for (char * token = std::strtok(buffer, ","); token != nullptr; token = std::strtok(nullptr, ",")) {
		while (*token == ' ' || *token == '\t') {
			++token;
		}
		std::size_t length = std::strlen(token);
		while (length > 0 && (token[length - 1] == ' ' || token[length - 1] == '\t')) {
			token[--length] = '\0';
		}
		for (int i = 0; i < Count; ++i) {
			if (Platform_Stricmp(token, Names[i]) == 0) {
				mask |= 1u << i;
			}
		}
	}
	return mask;
}

} // namespace

void Read_Ability_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	auto const found = Types.find(type);
	Abilities const before = found != Types.end() ? found->second : Abilities{};
	Abilities const read{Read_List(ini, type->ID, "VeteranAbilities", before.Veteran),
		Read_List(ini, type->ID, "EliteAbilities", before.Elite)};
	if (read.Veteran != 0 || read.Elite != 0 || found != Types.end()) {
		Types[type] = read;
	}
}

void Read_Driver_Keys(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr || !ini->Exists(warhead->ID, "KillDriver.Chance")) {
		return;
	}
	auto const found = Chances.find(warhead);
	double const chance = ini->ReadDouble(warhead->ID, "KillDriver.Chance", found != Chances.end() ? found->second : 1.0);
	Chances[warhead] = chance < 0.0 ? 0.0 : chance;
}

bool Has_Ability(TechnoClass const * techno, int ability)
{
	if (!In_Series() || techno == nullptr || ability < 0 || ability >= Count || Types.empty()) {
		return false;
	}
	auto const found = Types.find(techno->GetTechnoType());
	if (found == Types.end()) {
		return false;
	}
	unsigned const bit = 1u << ability;
	bool const elite = techno->Veterancy.IsElite();
	if ((found->second.Veteran & bit) != 0 && (elite || techno->Veterancy.IsVeteran())) {
		return true;
	}
	return elite && (found->second.Elite & bit) != 0;
}

bool Immune(TechnoClass const * techno, int ability, bool stock)
{
	return stock || Has_Ability(techno, ability);
}

bool Driver_Spared(TechnoClass const * vehicle, WarheadTypeClass const * warhead)
{
	if (!In_Series() || vehicle == nullptr || warhead == nullptr) {
		return false;
	}
	if (Has_Ability(vehicle, ProtectedDriver) || vehicle->IsIronCurtained()) {
		return true;
	}
	TechnoTypeClass const * const type = vehicle->GetTechnoType();
	if (type == nullptr) {
		return false;
	}
	return (warhead->Radiation && Immune(vehicle, RadImmune, type->ImmuneToRadiation))
		|| (warhead->Poison && Immune(vehicle, PoisonImmune, type->ImmuneToPoison))
		|| (warhead->PsychicDamage && Immune(vehicle, PsionicWeaponImmune, type->ImmuneToPsionicWeapons));
}

bool Driver_Chance(WarheadTypeClass const * warhead)
{
	if (!In_Series() || warhead == nullptr || Chances.empty()) {
		return true;
	}
	auto const found = Chances.find(warhead);
	if (found == Chances.end() || found->second >= 1.0) {
		return true;
	}
	if (ScenarioClass::Instance == nullptr) {
		return false;
	}
	int const steps = FPU::Ftol(FPU::Chop_Multiply(found->second, 10000.0));
	return ScenarioClass::Instance->Random.RandomRanged(0, 9999) < steps;
}

void Reset_Abilities()
{
	Types.clear();
	Chances.clear();
}

} // namespace Gamma10
} // namespace Library
