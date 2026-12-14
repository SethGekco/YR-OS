// Library Gamma 10 (Ares 0.E): Chronoshift.Crushable= and
// ChronoInfantryCrush=, Promote.IncludePassengers= and
// SpyEffect.SabotageDelay= (new/chronoshift, new/promotion,
// new/buildings/spybehavior; gamma10.h).

#include "library/gamma10.h"

#include "building/buildingclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <unordered_map>

namespace Library {
namespace Gamma10 {

namespace {

struct TechnoKeys
{
	bool Crushable = true;         // Chronoshift.Crushable=
	bool IncludePassengers = false; // Promote.IncludePassengers=
	int SabotageDelay = 0;          // SpyEffect.SabotageDelay= (frames; below 0: C4Delay)
};
std::unordered_map<TechnoTypeClass const *, TechnoKeys> Technos;
bool InfantryCrush = true; // [General] ChronoInfantryCrush=

TechnoKeys const * Keys_Of(TechnoTypeClass const * type)
{
	if (type == nullptr || Technos.empty()) {
		return nullptr;
	}
	auto const found = Technos.find(type);
	return found != Technos.end() ? &found->second : nullptr;
}

} // namespace

void Read_Techno_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (!ini->Exists(section, "Chronoshift.Crushable") && !ini->Exists(section, "Promote.IncludePassengers")
		&& !ini->Exists(section, "SpyEffect.SabotageDelay")) {
		return;
	}
	TechnoKeys & keys = Technos[type];
	keys.Crushable = ini->ReadBool(section, "Chronoshift.Crushable", keys.Crushable);
	keys.IncludePassengers = ini->ReadBool(section, "Promote.IncludePassengers", keys.IncludePassengers);
	keys.SabotageDelay = ini->ReadInteger(section, "SpyEffect.SabotageDelay", keys.SabotageDelay);
}

void Read_Techno_General(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	InfantryCrush = ini->ReadBool("General", "ChronoInfantryCrush", InfantryCrush);
}

bool Chrono_Crushes(FootClass const * arriving, ObjectClass const * occupant)
{
	if (!In_Series() || arriving == nullptr || occupant == nullptr) {
		return true;
	}
	if (occupant->WhatAmI() == AbstractType::Building) {
		return true;
	}
	TechnoKeys const * const keys = Keys_Of(occupant->GetTechnoType());
	if (keys != nullptr && !keys->Crushable) {
		return false;
	}
	return InfantryCrush || arriving->WhatAmI() != AbstractType::Infantry
		|| occupant->WhatAmI() == AbstractType::Infantry;
}

void Promote_Passengers(TechnoClass * transport)
{
	if (!In_Series() || transport == nullptr || transport->Passengers.FirstPassenger == nullptr) {
		return;
	}
	TechnoKeys const * const keys = Keys_Of(transport->GetTechnoType());
	if (keys == nullptr || !keys->IncludePassengers) {
		return;
	}
	int const rank = transport->Veterancy.GetRemainingLevel(); // 0 elite, 1 veteran, 2 rookie
	for (ObjectClass * object = transport->Passengers.FirstPassenger; object != nullptr;
		 object = object->NextObject) {
		if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
			continue;
		}
		TechnoClass * const passenger = static_cast<TechnoClass *>(object);
		TechnoTypeClass const * const type = passenger->GetTechnoType();
		if (type == nullptr || !type->Trainable) {
			continue;
		}
		if (rank == 0) {
			passenger->Veterancy.SetElite(true);
		} else if (rank == 1) {
			passenger->Veterancy.SetVeteran(true);
		} else {
			passenger->Veterancy.Reset();
		}
	}
}

bool Sabotage(BuildingClass * building)
{
	if (!In_Series() || building == nullptr) {
		return false;
	}
	TechnoKeys const * const keys = Keys_Of(building->GetTechnoType());
	if (keys == nullptr || keys->SabotageDelay == 0) {
		return false;
	}
	int const fuse = keys->SabotageDelay > 0 ? keys->SabotageDelay
		: (RulesClass::Instance != nullptr ? FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->C4Delay, 900.0)) : 0);
	// As a charge planted: a running one only ever shortened.
	if (building->C4Applied && fuse >= building->C4Timer.GetTimeLeft()) {
		return false;
	}
	building->C4Applied = true;
	building->Flash(FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(fuse), 0.5)));
	building->C4Timer.StartTime = Unsorted::CurrentFrame;
	building->C4Timer.TimeLeft = fuse;
	return true;
}

void Reset_Technos()
{
	Technos.clear();
	InfantryCrush = true;
}

} // namespace Gamma10
} // namespace Library
