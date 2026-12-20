#include "library/gamma1.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "convert/colorscheme.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/beta4.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "mission/missionclass.h"
#include "parasite/parasiteclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "temporal/temporalclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"
#include "wave/waveclass.h"

#include <map>
#include <new>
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
	int const own = Lab_Boon_Count(lab); // SecretLab.PossibleBoons=
	if (own >= 0) {
		boons.clear();
		for (int i = 0; i < own; ++i) {
			boons.push_back(Lab_Boon(lab, i));
		}
	}
	std::vector<TechnoTypeClass *> open;
	for (TechnoTypeClass * const boon : boons) {
		if (boon == nullptr || !Boon_Allowed(boon, lab->Owner)) {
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
	// Gamma 7 (Ares 0.9): a MultiplayPassive=no owner's only.
	if (Gamma7::Lab_Draws(lab)) {
		Draw_Boon(lab);
	}
}

bool Riding(InfantryClass const * infantry)
{
	// Beta 4 (NPatch Extended's fix 51): the same.
	return (In_Series() || Beta4::Fix(51)) && infantry != nullptr && infantry->InOpenToppedTransport;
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
	// Beta 4's fix 14 (NPatch Extended) the same.
	return (In_Series() || Beta4::Fix(14)) && firer != nullptr && firer == BeamFirer ? BeamWeapon : 0;
}

void Note_Wave(WaveClass const * wave, int weapon)
{
	if (wave != nullptr) {
		WaveWeapons[wave] = weapon;
	}
}

int Wave_Weapon(WaveClass const * wave)
{
	if (!In_Series() && !Beta4::Fix(14)) {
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

// Part (c).

namespace {

std::map<AnimClass const *, int> DestroyAnims;
constexpr int PickTable = 100;
std::vector<int> PickOverflow;
int PickWidth = 0;

} // namespace

bool Unlimited_Palettes()
{
	return In_Series();
}

bool Shares_Load(BuildingClass const * self, BuildingClass const * other)
{
	// Beta 4 (NPatch Extended's fix 16): the same.
	if (!In_Series() && !Beta4::Fix(16)) {
		return other->Type == self->Type;
	}
	return other->Type->Factory == self->Type->Factory && other->Type->Naval == self->Type->Naval;
}

bool Has_Factory(TechnoTypeClass const * type)
{
	return !In_Series() || type->FindFactory(true, false, false, HouseClass::CurrentPlayer) != nullptr;
}

void Special_Secondary(TechnoClass * techno)
{
	if (!In_Series() || techno == nullptr) {
		return;
	}
	WeaponTypeClass * const weapon = techno->GetWeapon(1)->WeaponType;
	if (weapon == nullptr || weapon->Warhead == nullptr) {
		return;
	}
	WarheadTypeClass const * const warhead = weapon->Warhead;
	if (warhead->MindControl && techno->CaptureManager == nullptr) {
		techno->CaptureManager = new (std::nothrow) CaptureManagerClass(techno, weapon->Damage, weapon->InfiniteMindControl);
	}
	if (warhead->Parasite && techno->WhatAmI() != AbstractType::Building) {
		FootClass * const foot = static_cast<FootClass *>(techno);
		if (foot->ParasiteImUsing == nullptr) {
			foot->ParasiteImUsing = new (std::nothrow) ParasiteClass(foot);
		}
	}
	if (warhead->Temporal && techno->TemporalImUsing == nullptr) {
		techno->TemporalImUsing = new (std::nothrow) TemporalClass(techno);
		if (techno->TemporalImUsing != nullptr) {
			techno->TemporalImUsing->WarpPerStep = weapon->Damage;
		}
	}
}

void Note_Destroy_Anim(AnimClass const * anim, HouseClass const * owner)
{
	if (In_Series() && anim != nullptr && owner != nullptr) {
		DestroyAnims[anim] = owner->ColorSchemeIndex;
	}
}

LightConvertClass * Destroy_Anim_Convert(AnimClass const * anim)
{
	if (!In_Series() || anim == nullptr || anim->Type == nullptr || !anim->Type->AltPalette) {
		return nullptr;
	}
	auto const found = DestroyAnims.find(anim);
	if (found == DestroyAnims.end() || found->second < 0 || found->second >= ColorScheme::Array.Count) {
		return nullptr;
	}
	ColorScheme const * const scheme = ColorScheme::Array.Items[found->second];
	return scheme != nullptr ? scheme->LightConvert : nullptr;
}

void Forget_Anim(AnimClass const * anim)
{
	DestroyAnims.erase(anim);
}

bool Reloads()
{
	return In_Series();
}

void Fired(TechnoClass * techno)
{
	if (!In_Series() || techno == nullptr) {
		return;
	}
	AbstractType const kind = techno->WhatAmI();
	if (kind != AbstractType::Infantry && kind != AbstractType::Building) {
		return;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	// Gamma 2 (0.2): "Hospital=yes and Armory=yes buildings still not
	// reload ammo".
	if (Gamma_Series() >= 2 && kind == AbstractType::Building
		&& (static_cast<BuildingTypeClass const *>(type)->Hospital || static_cast<BuildingTypeClass const *>(type)->Armory)) {
		return;
	}
	if (type != nullptr && type->Ammo > 0 && techno->Ammo < type->Ammo && !type->ManualReload) {
		techno->StartReloading();
	}
}

int Deployed_Count(HouseClass * house, TechnoTypeClass const * type)
{
	if (!In_Series() || house == nullptr || type == nullptr) {
		return 0;
	}
	int count = 0;
	if (type->DeploysInto != nullptr) {
		count += house->OwnedBuildingTypes.GetItemCount(type->DeploysInto->ArrayIndex);
	}
	if (type->UndeploysInto != nullptr) {
		count += house->OwnedUnitTypes.GetItemCount(type->UndeploysInto->ArrayIndex);
	}
	return count;
}

void Begin_Pick(int types)
{
	PickWidth = 0;
	PickOverflow.clear();
	if (!In_Series() || types <= PickTable) {
		return;
	}
	PickWidth = types - PickTable;
	PickOverflow.assign(static_cast<std::size_t>(3 * PickWidth), 0);
	for (int i = 0; i < PickWidth; ++i) {
		PickOverflow[static_cast<std::size_t>(PickWidth + i)] = 0x7FFFFFFF;
	}
}

bool Wide_Pick()
{
	return PickWidth > 0;
}

int * Pick_Entry(int table, long long index)
{
	if (PickWidth == 0 || table < 0 || table > 2 || index < PickTable || index >= PickTable + PickWidth) {
		return nullptr;
	}
	return &PickOverflow[static_cast<std::size_t>(table * PickWidth + (index - PickTable))];
}

void Reset_Type2c()
{
	DestroyAnims.clear();
	PickOverflow.clear();
	PickWidth = 0;
}

} // namespace Gamma1
} // namespace Library
