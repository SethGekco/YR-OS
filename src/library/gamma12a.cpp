// Library Gamma 12A: Ares 3.0p1 as Antares rebuilds it, with the fixes of
// its changelog; gamma12a.h.

#include "library/gamma12a.h"

#include "foot/footclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma11.h"
#include "library/library.h"
#include "temporal/temporalclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "unittype/unittypeclass.h"

namespace Library {
namespace Gamma12A {

namespace {

bool PreventScatter = false; // [CombatDamage] Warhead.PreventScatter=

} // namespace

bool Chosen()
{
	return Active(Id::Gamma12A);
}

bool Amphibious_Enters(int zone)
{
	return Chosen() && (zone == 3 || zone == 4); // AmphibiousDestroyer, AmphibiousCrusher
}

int Undeploy_Veteran(HouseClass const * player, TechnoTypeClass const * type)
{
	if (!Chosen() || player == nullptr || type == nullptr || type->UndeploysInto == nullptr) {
		return -1;
	}
	UnitTypeClass const * const into = type->UndeploysInto;
	bool const spied = into->Naval ? Gamma11::Spied_Builds_Veteran(player, into) : player->WarFactoryInfiltrated;
	return spied && type->Trainable ? 1 : 0;
}

void Converted(TechnoClass * techno, TechnoTypeClass const * to)
{
	if (!Chosen() || techno == nullptr || to == nullptr) {
		return;
	}
	if (techno->TemporalImUsing != nullptr && techno->TemporalImUsing->Target != nullptr) {
		techno->TemporalImUsing->LetGo();
	}
	unsigned const angle = static_cast<unsigned char>(to->FireAngle);
	techno->BarrelFacing.SetCurrent(DirStruct{static_cast<unsigned short>(angle << 8), 0});
}

bool Hold_Init()
{
	if (!Chosen()) {
		return false;
	}
	++Unsorted::ScenarioInit;
	return true;
}

void Release_Init(bool held)
{
	if (held) {
		--Unsorted::ScenarioInit;
	}
}

bool Payload_Infantry()
{
	return Chosen();
}

void Payload_Boarded(TechnoClass * carrier, FootClass * passenger)
{
	if (!Chosen() || carrier == nullptr || passenger == nullptr || carrier->GetTechnoType() == nullptr
		|| !carrier->GetTechnoType()->OpenTopped) {
		return;
	}
	carrier->EnteredOpenTopped(passenger);
}

void Read_General(CCINIClass * ini)
{
	if (!Chosen() || ini == nullptr) {
		return;
	}
	PreventScatter = ini->ReadBool("CombatDamage", "Warhead.PreventScatter", PreventScatter);
}

bool Prevent_Scatter_Default()
{
	return Chosen() && PreventScatter;
}

bool Auto_Fire_Needed()
{
	return !Chosen();
}

void Reset()
{
	PreventScatter = false;
}

} // namespace Gamma12A
} // namespace Library
