#include "library/gamma1.h"

#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/library.h"
#include "mission/missionclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"
#include "wave/waveclass.h"

#include <map>
#include <vector>

// Not game functions: library Gamma 1's Type 2 fixes (gamma1.h).

namespace Library {
namespace Gamma1 {

namespace {

TechnoClass const * BeamFirer = nullptr;
int BeamWeapon = 0;
std::map<WaveClass const *, int> WaveWeapons;

// Whether `building` answers for its upgrades as gamemd's one host does.
bool Working(BuildingClass const * building)
{
	return !building->InLimbo && building->HasPower
		&& building->GetCurrentMission() != Mission::Selling
		&& building->QueuedMission != Mission::Selling;
}

} // namespace

bool Draw_Boon(BuildingClass * lab)
{
	RulesClass const * const rules = RulesClass::Instance;
	std::vector<TechnoTypeClass *> boons;
	for (int i = 0; i < rules->SecretInfantry.Count; ++i) {
		boons.push_back(rules->SecretInfantry.Items[i]);
	}
	for (int i = 0; i < rules->SecretUnits.Count; ++i) {
		boons.push_back(rules->SecretUnits.Items[i]);
	}
	for (int i = 0; i < rules->SecretBuildings.Count; ++i) {
		boons.push_back(rules->SecretBuildings.Items[i]);
	}
	std::vector<TechnoTypeClass *> open;
	for (TechnoTypeClass * const boon : boons) {
		if (boon == nullptr) {
			continue;
		}
		if (lab->Owner == nullptr || lab->Owner->CanBuild(boon, false, false) != CanBuildResult::Buildable) {
			open.push_back(boon);
		}
	}
	if (open.empty()) {
		return false;
	}
	int const pick = ScenarioClass::Instance->Random.RandomRanged(0, static_cast<int>(open.size()) - 1);
	lab->SecretProduction = open[static_cast<std::size_t>(pick)];
	return true;
}

void New_Secret_Lab(BuildingClass * lab)
{
	if (!In_Series() || lab == nullptr || lab->SecretProduction != nullptr || Unsorted::ScenarioInit != 0) {
		return;
	}
	Draw_Boon(lab);
}

bool Riding(InfantryClass const * infantry)
{
	return In_Series() && infantry != nullptr && infantry->InOpenToppedTransport;
}

WarheadTypeClass * Anim_Warhead(AnimTypeClass const * type, WarheadTypeClass * fallback)
{
	if (In_Series() && type != nullptr && type->Warhead != nullptr) {
		return type->Warhead;
	}
	return fallback;
}

bool Overpowers(TechnoClass const * firer)
{
	if (firer == nullptr) {
		return false;
	}
	AbstractType const kind = firer->WhatAmI();
	return kind == AbstractType::Infantry || (In_Series() && kind == AbstractType::Unit);
}

void Decloak_Transport(TechnoClass * passenger, WeaponTypeClass const * weapon)
{
	if (!In_Series() || passenger == nullptr || weapon == nullptr || !weapon->DecloakToFire
		|| !passenger->InOpenToppedTransport) {
		return;
	}
	TechnoClass * const transport = passenger->Transporter;
	if (transport != nullptr && transport->CloakState != 0) {
		transport->Uncloak(false);
	}
}

void Note_Beam(TechnoClass const * firer, int weapon)
{
	BeamFirer = firer;
	BeamWeapon = weapon;
}

int Beam_Weapon(TechnoClass const * firer)
{
	return In_Series() && firer != nullptr && firer == BeamFirer ? BeamWeapon : 0;
}

void Note_Wave(WaveClass const * wave, int weapon)
{
	if (wave != nullptr) {
		WaveWeapons[wave] = weapon;
	}
}

int Wave_Weapon(WaveClass const * wave)
{
	if (!In_Series()) {
		return 0;
	}
	auto const found = WaveWeapons.find(wave);
	return found != WaveWeapons.end() ? found->second : 0;
}

void Forget_Wave(WaveClass const * wave)
{
	WaveWeapons.erase(wave);
}

bool Plants_Bombs(TechnoClass const * planter)
{
	return planter != nullptr && (In_Series() || planter->WhatAmI() == AbstractType::Infantry);
}

bool Has_Upgrade(HouseClass const * house, BuildingTypeClass const * type)
{
	if (!In_Series() || house == nullptr || type == nullptr) {
		return false;
	}
	for (int k = 0; k < house->Buildings.Count; ++k) {
		BuildingClass const * const building = house->Buildings.Items[k];
		if (building == nullptr || !Working(building)) {
			continue;
		}
		for (BuildingTypeClass const * const upgrade : building->Upgrades) {
			if (upgrade == type) {
				return true;
			}
		}
	}
	return false;
}

bool Upgrade_Listed(HouseClass const * house, DynamicVectorClass<int> const & list)
{
	if (!In_Series()) {
		return false;
	}
	for (int i = 0; i < list.Count; ++i) {
		int const index = list.Items[i];
		if (index < 0 || index >= BuildingTypeClass::ArrayCount) {
			continue;
		}
		BuildingTypeClass const * const type = BuildingTypeClass::ArrayItems[index];
		if (type != nullptr && type->PowersUpBuilding[0] != '\0' && Has_Upgrade(house, type)) {
			return true;
		}
	}
	return false;
}

void Reset_Type2()
{
	BeamFirer = nullptr;
	BeamWeapon = 0;
	WaveWeapons.clear();
}

} // namespace Gamma1
} // namespace Library
