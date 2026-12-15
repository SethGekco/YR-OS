// Delta 3 (Phobos 0.3 and 0.3.0.1): deploy weapons. A vehicle's deploy fire
// uses DeployFireWeapon= only when its type sets it (0.3.0.1), else the
// weapon it would choose for the cell; a FireOnce deploy weapon refuses
// deploying again for a while (0.3.0.1); infantry with DeployFireWeapon=-1
// choose either weapon by the target, deployed or not (0.3). A cloaked
// vehicle's DecloakToFire= deploy weapon decloaks it to fire (0.3.0.1); a
// mind-controlled vehicle deploying into a building the control cannot
// hold loses it, with the MindClearedSound (0.3.0.1). A simple deployer's
// DeployingAnim.AllowAnyDirection= (no turning to DeployDir first, on the
// ground), .KeepUnitVisible= (drawn while it plays), .ReverseForUndeploy=
// (yes: backwards for undeploying) and .UseUnitDrawer= (yes: in the unit's
// palette and colours, else the animation's own) (0.3). Clean room:
// modelled on the 0.3 and 0.3.0.1 documentation and release notes only.
#include "library/delta3.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/gamma10.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "runtime/fpu.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <algorithm>
#include <unordered_map>
#include <unordered_set>

namespace Library {
namespace Delta3 {

namespace {

// The types whose rules set DeployFireWeapon=.
std::unordered_set<TechnoTypeClass const *> explicitDeployWeapons;
// A unit that fired a FireOnce deploy weapon: the frame it may deploy again.
std::unordered_map<TechnoClass const *, int> deployCooldowns;

} // namespace

void Read_Deploy_Weapon(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "DeployFireWeapon")) {
		return;
	}
	explicitDeployWeapons.insert(type);
}

// The vehicle's deploy weapon (Delta 2's choice in `index`): the type's
// DeployFireWeapon= when set, else the weapon the unit chooses for the
// target (Primary if it can fire there, Secondary if not), one it has.
int Deploy_Fire_Weapon(UnitClass * unit, AbstractClass * target, int index)
{
	if (!In_Series() || unit == nullptr || unit->Type == nullptr
		|| explicitDeployWeapons.count(unit->Type) != 0) {
		return index;
	}
	int const chosen = unit->SelectWeapon(target);
	if (chosen < 0 || chosen > 1 || unit->GetWeapon(chosen) == nullptr || unit->GetWeapon(chosen)->WeaponType == nullptr) {
		return 0;
	}
	return chosen;
}

// After a FireOnce deploy weapon fired: no deploying for the smaller of
// the weapon's ROF= and [Unload] Rate= x 900 frames.
void Deploy_Fired_Once(UnitClass const * unit, WeaponTypeClass const * weapon)
{
	if (!In_Series() || unit == nullptr || weapon == nullptr) {
		return;
	}
	double const rate = MissionControlClass::Array[static_cast<int>(Mission::Unload)].Rate;
	int const frames = std::min(weapon->ROF, FPU::Ftol(FPU::Chop_Multiply(rate, 900.0)));
	if (frames > 0) {
		deployCooldowns[unit] = Unsorted::CurrentFrame + frames;
	}
}

bool Deploy_Cooling(UnitClass const * unit)
{
	if (!In_Series() || unit == nullptr || deployCooldowns.empty()) {
		return false;
	}
	auto const found = deployCooldowns.find(unit);
	if (found == deployCooldowns.end()) {
		return false;
	}
	if (Unsorted::CurrentFrame >= found->second) {
		deployCooldowns.erase(found);
		return false;
	}
	return true;
}

void Forget_Deploy(TechnoClass const * techno)
{
	if (!deployCooldowns.empty()) {
		deployCooldowns.erase(techno);
	}
}

// An infantry type with DeployFire=yes and DeployFireWeapon=-1 chooses by
// the target (TechnoClass's choice) where the executable takes the deploy
// weapon (`stock`), deployed or not.
int Infantry_Weapon(InfantryClass const * infantry, AbstractClass * target, int stock)
{
	if (!In_Series() || infantry == nullptr || infantry->Type == nullptr || infantry->Type->DeployFireWeapon != -1) {
		return stock;
	}
	return infantry->TechnoClass::SelectWeapon(target);
}

// Delta 2's deploy fire (UnitClass::Mission_Unload): GetFireError's
// "cloaked" (9, a DecloakToFire= weapon on a cloaked vehicle) decloaks the
// vehicle, as infantry have since 0.2; a later try fires.
bool Deploy_Fire_Decloak(UnitClass * unit, int error)
{
	if (!In_Series() || unit == nullptr || error != 9) {
		return false;
	}
	unit->Uncloak(false);
	return true;
}

namespace {

bool Free_Control(CaptureManagerClass * manager, TechnoClass * techno)
{
	return manager->FreeUnit(techno);
}

} // namespace

// The release, a seam for the tests: CaptureManagerClass::FreeUnit (the
// ring goes, the MindClearedSound plays, the original house has it back).
bool (*Control_Freed)(CaptureManagerClass *, TechnoClass *) = &Free_Control;

// UnitClass::TryToDeploy, after Delta 1 moved the control to the building:
// a building the control cannot hold (psionics-immune, as
// CaptureManagerClass::CanCapture asks; gamemd's BuildingTypeClass
// constructor makes every building so unless ImmuneToPsionics=no) loses
// it. Modelled: the 0.3.0.1 note names the loss and its sound, not its
// cases.
bool Deployed_Control(BuildingClass * building)
{
	if (!In_Series() || building == nullptr || building->Type == nullptr) {
		return false;
	}
	TechnoClass * const controller = building->MindControlledBy;
	if (controller == nullptr || controller->CaptureManager == nullptr) {
		return false;
	}
	if (!Gamma10::Immune(building, Gamma10::PsionicsImmune, building->Type->ImmuneToPsionics)) {
		return false;
	}
	return Control_Freed(controller->CaptureManager, building);
}

namespace {

// DeployingAnim.* of a type that sets one.
struct DeployAnimKeys
{
	bool AnyDirection = false; // DeployingAnim.AllowAnyDirection=
	bool KeepVisible = false;  // DeployingAnim.KeepUnitVisible=
	bool Reverse = true;       // DeployingAnim.ReverseForUndeploy=
	bool UnitDrawer = true;    // DeployingAnim.UseUnitDrawer=
};
std::unordered_map<TechnoTypeClass const *, DeployAnimKeys> deployAnims;

DeployAnimKeys const * Anim_Keys(UnitClass const * unit)
{
	if (deployAnims.empty() || unit == nullptr || !In_Series()) {
		return nullptr;
	}
	auto const found = deployAnims.find(unit->Type);
	return found != deployAnims.end() ? &found->second : nullptr;
}

} // namespace

void Read_Deploying_Anim(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		deployAnims.erase(type);
	}
	char const * const section = type->ID;
	static char const * const names[] = {"DeployingAnim.AllowAnyDirection", "DeployingAnim.KeepUnitVisible",
		"DeployingAnim.ReverseForUndeploy", "DeployingAnim.UseUnitDrawer"};
	bool any = false;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	DeployAnimKeys & keys = deployAnims[type];
	keys.AnyDirection = ini->ReadBool(section, names[0], keys.AnyDirection);
	keys.KeepVisible = ini->ReadBool(section, names[1], keys.KeepVisible);
	keys.Reverse = ini->ReadBool(section, names[2], keys.Reverse);
	keys.UnitDrawer = ini->ReadBool(section, names[3], keys.UnitDrawer);
}

// UnitClass::Deploy on the ground: no turning to the deploy direction first.
bool Deploys_Any_Way(UnitClass const * unit)
{
	DeployAnimKeys const * const keys = Anim_Keys(unit);
	return keys != nullptr && keys->AnyDirection;
}

// UnitClass::DrawIt while (un)deploying: drawn all the same.
bool Deploy_Visible(UnitClass const * unit)
{
	DeployAnimKeys const * const keys = Anim_Keys(unit);
	return keys != nullptr && keys->KeepVisible;
}

// UnitClass::Undeploy: the animation backwards (gamemd's way).
bool Undeploy_Reversed(UnitClass const * unit)
{
	DeployAnimKeys const * const keys = Anim_Keys(unit);
	return keys == nullptr || keys->Reverse;
}

// The deploy animation in the unit's palette and colours (gamemd's way).
bool Deploy_Anim_Remapped(UnitClass const * unit)
{
	DeployAnimKeys const * const keys = Anim_Keys(unit);
	return keys == nullptr || keys->UnitDrawer;
}

void Reset_Deploy()
{
	explicitDeployWeapons.clear();
	deployCooldowns.clear();
	deployAnims.clear();
}

} // namespace Delta3
} // namespace Library
