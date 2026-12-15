// Library Delta 4 (Phobos 0.4): techno sounds and small toggles
// (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// [BuildingType] Grinding.PlayDieSound= (yes): the DieSound= and VoiceDie=
// of what it grinds. [InfantryType] SlavesFreeSound= (default [AudioVisual]
// SlavesFreeSound=): the sound when slaves of that type are freed (the
// first one freed decides, as gamemd plays the sound once).
// [TechnoType] VoiceCreated=: played for its owner when one leaves a
// factory; IsVoiceCreatedGlobal= (no): played as the EVA plays, in place
// of EVA_UnitReady. [TechnoType] JumpjetRotateOnCrash= (yes): a crashing
// jumpjet spins. [TechnoType] Spawner.DelayFrames= (gamemd 9 for
// MissileSpawn=yes, else 20): the frames between two launches.
// Spawner.AttackImmediately= (no): a spawned aircraft attacks as soon as
// it is out, not once the others are.
// [BuildingType] Explodes.DuringBuildup= (yes): no is Explodes=no while it
// is built up or sold.
// 0.4's fix: a crashing jumpjet (JumpJet=yes or the Jumpjet locomotor)
// fires nothing (Crash_Holds_Fire, TechnoClass::GetFireError). 0.4's
// conversion fixes (Type_Converted): the OpenTopped= state of the
// passengers, the MoveSound= of a moving one, a deployed soldier's
// sequence.
// 0.4: RemoveDisguise= works on a vehicle's disguise (Disguise_Removed,
// from Delta 2's warhead effects): gamemd's UnitClass::UpdateDisguise
// would put a still DisguiseWhenStill= unit's back on the next frame; the
// vehicle is kept from it for [General] InfantryBlinkDisguiseTime= frames,
// as an enemy soldier beside it does. Modelled: the docs do not say for
// how long.

#include "library/delta4.h"

#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "layer/logicclass.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "platform/com.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "saveload/classids.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <cstring>
#include <unordered_map>

namespace Library {
namespace Delta4 {

namespace {

struct TypeKeys
{
	bool GrindSounds = true;     // Grinding.PlayDieSound=
	int SlavesFree = -2;         // SlavesFreeSound= (-2: [AudioVisual]'s)
	int Created = -1;            // VoiceCreated=
	bool CreatedGlobal = false;  // IsVoiceCreatedGlobal=
	bool CrashSpins = true;      // JumpjetRotateOnCrash=
	int SpawnDelay = -1;         // Spawner.DelayFrames= (-1: gamemd's)
	bool SpawnAttacks = false;   // Spawner.AttackImmediately=
	bool ExplodesBuilding = true; // Explodes.DuringBuildup=
};

std::unordered_map<TechnoTypeClass const *, TypeKeys> types;

TypeKeys const * Keys_Of(TechnoTypeClass const * type)
{
	if (types.empty() || type == nullptr || !In_Series()) {
		return nullptr;
	}
	auto const found = types.find(type);
	return found != types.end() ? &found->second : nullptr;
}

TypeKeys const * Keys_Of(TechnoClass const * techno)
{
	return techno != nullptr ? Keys_Of(techno->GetTechnoType()) : nullptr;
}

int Read_Sound(INIClass * ini, char const * section, char const * key, int current)
{
	char value[0x80];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return current;
	}
	char * name = value;
	while (*name == ' ' || *name == '\t') {
		++name;
	}
	char * end = name + std::strlen(name);
	while (end > name && (end[-1] == ' ' || end[-1] == '\t')) {
		*--end = '\0';
	}
	return Platform_Stricmp(name, "none") == 0 ? -1 : VocClass::FindIndex(name);
}

} // namespace

bool Grinder_Silent(BuildingClass const * grinder)
{
	TypeKeys const * const keys = grinder != nullptr ? Keys_Of(grinder->Type) : nullptr;
	return keys != nullptr && !keys->GrindSounds;
}

int Slaves_Free_Sound(TechnoClass const * slave)
{
	TypeKeys const * const keys = Keys_Of(slave);
	if (keys != nullptr && keys->SlavesFree != -2) {
		return keys->SlavesFree;
	}
	return RulesClass::Instance->SlavesFreeSound;
}

bool Created_Voice_Global(TechnoClass const * techno)
{
	TypeKeys const * const keys = Keys_Of(techno);
	if (keys == nullptr || !keys->CreatedGlobal || keys->Created < 0) {
		return false;
	}
	VocClass::PlayGlobal(keys->Created, 0x2000, 1.0f);
	return true;
}

void Created_Voice(TechnoClass * techno)
{
	TypeKeys const * const keys = Keys_Of(techno);
	if (keys == nullptr || keys->CreatedGlobal || keys->Created < 0 || techno->Owner == nullptr
		|| !techno->Owner->IsControlledByCurrentPlayer()) {
		return;
	}
	techno->QueueVoice(keys->Created);
}

bool Jumpjet_Spins(ObjectClass const * object)
{
	if (object == nullptr || (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
		return true;
	}
	TypeKeys const * const keys = Keys_Of(static_cast<TechnoClass const *>(object));
	return keys == nullptr || keys->CrashSpins;
}

bool Jumpjet_Shadow_Bridge(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr) {
		return false;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	return type != nullptr && (type->JumpJet || Platform_SameId(type->Locomotor, ClassIds::JumpjetLocomotion));
}

void Disguise_Removed(TechnoClass * techno)
{
	if (!In_Series() || techno == nullptr || techno->WhatAmI() != AbstractType::Unit) {
		return;
	}
	techno->InfantryBlinkTimer.Start(RulesClass::Instance->InfantryBlinkDisguiseTime);
}

bool Crash_Holds_Fire(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr || !techno->IsCrashing) {
		return false;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	return type != nullptr && (type->JumpJet || Platform_SameId(type->Locomotor, ClassIds::JumpjetLocomotion));
}

int Spawn_Delay(TechnoClass const * owner)
{
	TypeKeys const * const keys = Keys_Of(owner);
	if (keys != nullptr && keys->SpawnDelay >= 0) {
		return keys->SpawnDelay;
	}
	return owner->GetTechnoType()->MissileSpawn ? 9 : 20;
}

bool Attacks_At_Once(TechnoClass const * owner)
{
	TypeKeys const * const keys = Keys_Of(owner);
	return keys != nullptr && keys->SpawnAttacks;
}

bool Explodes(TechnoClass const * techno)
{
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (!type->Explodes) {
		return false;
	}
	TypeKeys const * const keys = Keys_Of(type);
	if (keys == nullptr || keys->ExplodesBuilding || techno->WhatAmI() != AbstractType::Building) {
		return true;
	}
	Mission const mission = techno->GetCurrentMission();
	return mission != Mission::Construction && mission != Mission::Selling;
}

void Read_Techno_Sounds(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[] = {"Grinding.PlayDieSound", "SlavesFreeSound", "VoiceCreated",
		"IsVoiceCreatedGlobal", "JumpjetRotateOnCrash", "Spawner.DelayFrames", "Explodes.DuringBuildup",
		"Spawner.AttackImmediately"};
	bool any = types.count(type) != 0;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	TypeKeys & keys = types[type];
	keys.GrindSounds = ini->ReadBool(section, "Grinding.PlayDieSound", keys.GrindSounds);
	keys.SlavesFree = Read_Sound(ini, section, "SlavesFreeSound", keys.SlavesFree);
	keys.Created = Read_Sound(ini, section, "VoiceCreated", keys.Created);
	keys.CreatedGlobal = ini->ReadBool(section, "IsVoiceCreatedGlobal", keys.CreatedGlobal);
	keys.CrashSpins = ini->ReadBool(section, "JumpjetRotateOnCrash", keys.CrashSpins);
	keys.SpawnDelay = ini->ReadInteger(section, "Spawner.DelayFrames", keys.SpawnDelay);
	keys.SpawnAttacks = ini->ReadBool(section, "Spawner.AttackImmediately", keys.SpawnAttacks);
	keys.ExplodesBuilding = ini->ReadBool(section, "Explodes.DuringBuildup", keys.ExplodesBuilding);
}

void Type_Converted(TechnoClass * techno, TechnoTypeClass const * from, TechnoTypeClass const * to)
{
	if (!In_Series() || techno == nullptr || from == nullptr || to == nullptr || from == to) {
		return;
	}
	if (from->OpenTopped != to->OpenTopped) {
		for (ObjectClass * object = techno->Passengers.GetFirstPassenger(); object != nullptr; object = object->NextObject) {
			if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
				continue;
			}
			TechnoClass * const passenger = static_cast<TechnoClass *>(object);
			if (to->OpenTopped) {
				techno->EnteredOpenTopped(passenger);
			} else {
				// As a passenger of a closed transport: in limbo, out of
				// the logic (ObjectClass::Limbo).
				techno->ExitedOpenTopped(passenger);
				if (passenger->IsInLogic) {
					LogicClass::Instance.RemoveObject(passenger);
				}
			}
		}
	}
	if ((techno->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0) {
		FootClass * const foot = static_cast<FootClass *>(techno);
		if (foot->IsMoveSoundPlaying) {
			foot->MoveSoundAudioController.End();
			foot->IsMoveSoundPlaying = false;
			foot->MoveSoundDelay = 0;
		}
	}
	if (techno->WhatAmI() == AbstractType::Infantry) {
		InfantryClass * const soldier = static_cast<InfantryClass *>(techno);
		Sequence const now = soldier->SequenceAnim;
		bool const deployed = now == Sequence::Deploy || now == Sequence::Deployed || now == Sequence::DeployedFire
			|| now == Sequence::DeployedIdle || now == Sequence::Undeploy;
		if (deployed && !static_cast<InfantryTypeClass const *>(to)->Deployer) {
			soldier->PlayAnim(Sequence::Ready, true, false);
		}
	}
}

void Reset_Technos()
{
	types.clear();
}

} // namespace Delta4
} // namespace Library
