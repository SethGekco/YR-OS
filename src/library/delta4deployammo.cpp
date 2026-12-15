// Library Delta 4 (Phobos 0.4): the simple deployer's ammo and its deploy,
// and reloading inside a transport (docs/LIBRARIES.md "Delta 4");
// delta4.h.
//
// [TechnoType] ReloadInTransport= (no): a passenger with Ammo= reloads
// by its Reload=/EmptyReload= timers while carried (its transport's
// TechnoClass::Update asks each passenger's Reload).
//
// [VehicleType], IsSimpleDeployer=yes: Ammo.AddOnDeploy= (0) is added to
// its ammo when the deploy ends (UnitClass::Deploy, before Convert.Deploy
// takes the new type; kept to 0 and the type's Ammo=). Deploying, by
// order or by itself, needs the ammo inside Ammo.DeployUnlockMinimumAmount=
// and .DeployUnlockMaximumAmount= (TechnoClass::CanDeploySlashUnload;
// -1: that end unchecked). Inside Ammo.AutoDeployMinimumAmount= and
// .AutoDeployMaximumAmount= (one of them set) a vehicle that has not
// deployed deploys by itself, as the deploy order does (TechnoClass::
// Update). In a tank bunker neither the lock nor the automatic deploy
// apply (0.4's fix: the deploy order there leaves the bunker); added ammo
// comes from a deploy's end only (0.4's fix for leaving a bunker).
// Modelled: a deployed vehicle does not undeploy by itself.

#include "library/delta4.h"

#include "foot/footclass.h"
#include "ini/iniclass.h"
#include "techno/passengersclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <unordered_map>
#include <unordered_set>

namespace Library {
namespace Delta4 {

namespace {

struct Deploy_Keys {
	int AutoMin = -1;   // Ammo.AutoDeployMinimumAmount=
	int AutoMax = -1;   // Ammo.AutoDeployMaximumAmount=
	int UnlockMin = -1; // Ammo.DeployUnlockMinimumAmount=
	int UnlockMax = -1; // Ammo.DeployUnlockMaximumAmount=
	int Add = 0;        // Ammo.AddOnDeploy=
};

std::unordered_map<TechnoTypeClass const *, Deploy_Keys> deploys;
std::unordered_set<TechnoTypeClass const *> reloadsInside; // ReloadInTransport=yes

Deploy_Keys const * Keys_Of(UnitClass const * unit)
{
	if (deploys.empty() || !In_Series() || unit == nullptr || unit->Type == nullptr || !unit->Type->IsSimpleDeployer) {
		return nullptr;
	}
	auto const found = deploys.find(unit->Type);
	return found != deploys.end() ? &found->second : nullptr;
}

bool Inside(int ammo, int least, int most)
{
	return (least < 0 || ammo >= least) && (most < 0 || ammo <= most);
}

} // namespace

bool Deploy_Locked(UnitClass const * unit)
{
	Deploy_Keys const * const keys = Keys_Of(unit);
	if (keys == nullptr || unit->BunkerLinkedItem != nullptr || (keys->UnlockMin < 0 && keys->UnlockMax < 0)) {
		return false;
	}
	return !Inside(unit->Ammo, keys->UnlockMin, keys->UnlockMax);
}

void Auto_Deploy(TechnoClass * techno)
{
	if (deploys.empty() || techno == nullptr || techno->WhatAmI() != AbstractType::Unit) {
		return;
	}
	UnitClass * const unit = static_cast<UnitClass *>(techno);
	Deploy_Keys const * const keys = Keys_Of(unit);
	if (keys == nullptr || (keys->AutoMin < 0 && keys->AutoMax < 0) || unit->Deployed || unit->Deploying
		|| !unit->IsAlive || unit->InLimbo || unit->IsTether || unit->EMPLockRemaining != 0
		|| unit->BunkerLinkedItem != nullptr || !Inside(unit->Ammo, keys->AutoMin, keys->AutoMax)) {
		return;
	}
	Mission const current = unit->CurrentMission;
	if (current == Mission::Unload || current == Mission::Construction || current == Mission::Selling
		|| unit->QueuedMission == Mission::Unload || !unit->CanDeploySlashUnload()) {
		return;
	}
	// As EventClass's Deploy does.
	unit->SendToFirstLink(RadioCommand::NotifyUnlink);
	unit->SetDestination(nullptr, true);
	unit->SetTarget(nullptr);
	unit->QueueMission(Mission::Unload, false);
}

void Deploy_Ammo(UnitClass * unit)
{
	Deploy_Keys const * const keys = Keys_Of(unit);
	if (keys == nullptr || keys->Add == 0 || unit->Type->Ammo <= 0) {
		return;
	}
	int ammo = unit->Ammo + keys->Add;
	if (ammo < 0) {
		ammo = 0;
	}
	if (ammo > unit->Type->Ammo) {
		ammo = unit->Type->Ammo;
	}
	unit->Ammo = ammo;
	if (keys->Add < 0 && ammo < unit->Type->Ammo && !unit->Type->ManualReload) {
		unit->StartReloading();
	}
}

void Reload_Passengers(TechnoClass * transport)
{
	if (reloadsInside.empty() || !In_Series() || transport == nullptr) {
		return;
	}
	for (ObjectClass * object = transport->Passengers.FirstPassenger; object != nullptr; object = object->NextObject) {
		if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
			continue;
		}
		TechnoClass * const passenger = static_cast<TechnoClass *>(object);
		if (reloadsInside.count(passenger->GetTechnoType()) != 0) {
			passenger->Reload();
		}
	}
}

void Read_Deploy_Ammo_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini->Exists(type->ID, "ReloadInTransport")) {
		if (ini->ReadBool(type->ID, "ReloadInTransport", reloadsInside.count(type) != 0)) {
			reloadsInside.insert(type);
		} else {
			reloadsInside.erase(type);
		}
	}
	if (type->WhatAmI() != AbstractType::UnitType) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[] = {"Ammo.AutoDeployMinimumAmount", "Ammo.AutoDeployMaximumAmount",
		"Ammo.DeployUnlockMinimumAmount", "Ammo.DeployUnlockMaximumAmount", "Ammo.AddOnDeploy"};
	bool any = deploys.count(type) != 0;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	Deploy_Keys & keys = deploys[type];
	keys.AutoMin = ini->ReadInteger(section, names[0], keys.AutoMin);
	keys.AutoMax = ini->ReadInteger(section, names[1], keys.AutoMax);
	keys.UnlockMin = ini->ReadInteger(section, names[2], keys.UnlockMin);
	keys.UnlockMax = ini->ReadInteger(section, names[3], keys.UnlockMax);
	keys.Add = ini->ReadInteger(section, names[4], keys.Add);
}

void Reset_Deploy_Ammo()
{
	deploys.clear();
	reloadsInside.clear();
}

} // namespace Delta4
} // namespace Library
