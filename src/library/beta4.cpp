// Library Beta 4 to Beta 6's NPExt changes (NPatch Extended; NPSE 2.0
// where it restates them); beta4.h.

#include "library/beta4.h"

#include "aircraft/aircraftclass.h"
#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "spawn/spawnmanagerclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <unordered_map>

namespace Library {
namespace Beta4 {

namespace {

// [General] and [AudioVisual].
struct GeneralKeys
{
	int DecloakSound = -2; // -2: not given (CloakSound)
	int PrismDelayVeteran = 45;
	int PrismDelayElite = 45;
	double MindRatio = 0.0;
};
GeneralKeys General;

// A techno type's.
struct TechnoKeys
{
	int CloakSound = -2; // -2: not given
	int DecloakSound = -2;
	bool CyclicGattling = false;
	int TurretROT = -1;
	bool TrainPassengers = false;
};
std::unordered_map<TechnoTypeClass const *, TechnoKeys> Technos;

TechnoKeys const * Keys_Of(TechnoTypeClass const * type)
{
	auto const found = Technos.find(type);
	return found == Technos.end() ? nullptr : &found->second;
}

TechnoKeys const * Keys_Of(TechnoClass const * techno)
{
	return techno == nullptr ? nullptr : Keys_Of(techno->GetTechnoType());
}

// A sound by name (-1 for an unknown one), `sound` when not given.
int Sound(INIClass * ini, char const * section, char const * key, int sound)
{
	char value[0x40];
	if (ini->ReadString(section, key, "", value, sizeof(value)) == 0) {
		return sound;
	}
	return VocClass::FindIndex(value);
}

bool Given(INIClass * ini, char const * section, char const * key)
{
	char value[0x40];
	return ini->ReadString(section, key, "", value, sizeof(value)) > 0;
}

// The type of `earner` when it is Trainable=yes, else null.
TechnoTypeClass * Trainable(TechnoClass const * earner)
{
	if (earner == nullptr) {
		return nullptr;
	}
	TechnoTypeClass * const type = earner->GetTechnoType();
	return type != nullptr && type->Trainable ? type : nullptr;
}

// `share` of a kill's worth to `earner`, measured against its own price
// (the victim owner's, as gamemd's).
void Earn(TechnoClass * earner, TechnoTypeClass * type, TechnoClass * victim, int share)
{
	if (share > 0) {
		earner->Veterancy.Add(type->GetActualCost(victim->Owner), share);
	}
}

} // namespace

bool In_Series()
{
	return Beta_Series() == 4 || Beta_Series() == 5;
}

bool Line()
{
	return Beta_Series() >= 4;
}

bool NPSE2()
{
	return Beta_Series() == 6;
}

void Read_General(CCINIClass * ini)
{
	if (!Line() || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		General = GeneralKeys{};
	}
	General.DecloakSound = Sound(ini, "AudioVisual", "DecloakSound", General.DecloakSound);
	General.PrismDelayVeteran = ini->ReadInteger("General", "PrismSupportDelayVeteran", General.PrismDelayVeteran);
	General.PrismDelayElite = ini->ReadInteger("General", "PrismSupportDelayElite", General.PrismDelayElite);
	General.MindRatio = ini->ReadDouble("General", "MindControllerGainExperienceRatio", General.MindRatio);
}

void Read_Techno_Type(TechnoTypeClass * type, INIClass * ini)
{
	if (!Line() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Technos.erase(type);
	}
	char const * const section = type->ID;
	static char const * const keys[] = {"CloakSound", "DecloakSound", "IsCyclicGattling", "TurretROT", "TrainPassengers"};
	bool any = false;
	for (char const * key : keys) {
		any = any || Given(ini, section, key);
	}
	if (!any) {
		return;
	}
	TechnoKeys & own = Technos[type];
	own.CloakSound = Sound(ini, section, "CloakSound", own.CloakSound);
	own.DecloakSound = Sound(ini, section, "DecloakSound", own.DecloakSound);
	own.CyclicGattling = ini->ReadBool(section, "IsCyclicGattling", own.CyclicGattling);
	own.TrainPassengers = ini->ReadBool(section, "TrainPassengers", own.TrainPassengers);
	if (In_Series()) {
		own.TurretROT = ini->ReadInteger(section, "TurretROT", own.TurretROT);
	}
}

int Cloak_Sound(TechnoClass const * techno, bool cloaking, int sound)
{
	if (!Line()) {
		return sound;
	}
	TechnoKeys const * const keys = Keys_Of(techno);
	int const own = keys == nullptr ? -2 : cloaking ? keys->CloakSound : keys->DecloakSound;
	if (own != -2) {
		return own;
	}
	return !cloaking && General.DecloakSound != -2 ? General.DecloakSound : sound;
}

bool Cyclic_Gattling(TechnoTypeClass const * type)
{
	TechnoKeys const * const keys = Line() ? Keys_Of(type) : nullptr;
	return keys != nullptr && keys->CyclicGattling && type->IsGattling;
}

int Prism_Support_Delay(BuildingClass const * tower, int delay)
{
	if (!Line() || tower == nullptr) {
		return delay;
	}
	if (tower->Veterancy.IsElite()) {
		return General.PrismDelayElite;
	}
	return tower->Veterancy.IsVeteran() ? General.PrismDelayVeteran : delay;
}

int Turret_ROT(TechnoTypeClass const * type, int rot)
{
	TechnoKeys const * const keys = In_Series() ? Keys_Of(type) : nullptr;
	return keys != nullptr && keys->TurretROT >= 0 ? keys->TurretROT : rot;
}

bool Share_Experience(TechnoClass * victim, TechnoClass * destroyer, int cost)
{
	if (!Line() || victim == nullptr || destroyer == nullptr) {
		return false;
	}
	// 5: a mind-controlled killer.
	TechnoClass * const controller = destroyer->MindControlledBy;
	if (controller != nullptr && General.MindRatio > 0.0) {
		TechnoTypeClass * const own = Trainable(destroyer);
		if (own == nullptr) {
			return true; // "untrainable: nobody gains"
		}
		double const ratio = General.MindRatio < 1.0 ? General.MindRatio : 1.0;
		int const part = static_cast<int>(cost * ratio);
		if (TechnoTypeClass * const type = Trainable(controller)) {
			Earn(controller, type, victim, part);
			Promote_Spawns(controller);
		}
		Earn(destroyer, own, victim, cost - part);
		Promote_Spawns(destroyer);
		return true;
	}
	// 2: a passenger of a TrainPassengers=yes open-topped vehicle.
	TechnoClass * const transport = destroyer->Transporter;
	if (destroyer->InOpenToppedTransport && transport != nullptr) {
		TechnoKeys const * const keys = Keys_Of(transport);
		if (keys != nullptr && keys->TrainPassengers) {
			TechnoTypeClass * const own = Trainable(destroyer);
			if (own != nullptr && !destroyer->Veterancy.IsElite()) {
				Earn(destroyer, own, victim, cost);
			} else if (TechnoTypeClass * const type = Trainable(transport)) {
				Earn(transport, type, victim, cost);
				Promote_Spawns(transport);
			}
			return true;
		}
	}
	// 22: a spawned aircraft and its spawner, both trainable.
	TechnoClass * const spawner = destroyer->SpawnOwner;
	if (In_Series() && spawner != nullptr && spawner != destroyer) {
		TechnoTypeClass * const own = Trainable(destroyer);
		TechnoTypeClass * const type = Trainable(spawner);
		if (own != nullptr && type != nullptr && !own->MissileSpawn) {
			Earn(destroyer, own, victim, cost);
			Earn(spawner, type, victim, cost);
			Promote_Spawns(spawner);
			return true;
		}
	}
	return false;
}

void Promote_Spawns(TechnoClass * carrier)
{
	if (!In_Series() || carrier == nullptr || carrier->SpawnManager == nullptr) {
		return;
	}
	bool const elite = carrier->Veterancy.IsElite();
	bool const veteran = carrier->Veterancy.IsVeteran();
	if (!elite && !veteran) {
		return;
	}
	auto & nodes = carrier->SpawnManager->SpawnedNodes;
	for (int index = 0; index < nodes.Count; ++index) {
		AircraftClass * const unit = nodes.Items[index] == nullptr ? nullptr : nodes.Items[index]->Unit;
		if (unit == nullptr || unit->Veterancy.IsElite()) {
			continue;
		}
		if (elite) {
			unit->Veterancy.SetElite(true);
		} else if (!unit->Veterancy.IsVeteran()) {
			unit->Veterancy.SetVeteran(true);
		}
	}
}

void Reset()
{
	General = GeneralKeys{};
	Technos.clear();
}

} // namespace Beta4
} // namespace Library
