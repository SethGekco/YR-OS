#include "library/alpha6.h"

#include "ini/iniclass.h"
#include "library/alpha2.h"
#include "library/library.h"
#include "runtime/vectorclass.h"
#include "super/psydom.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <cstring>

// Not game functions: library Alpha 6 (alpha6.h).

namespace Library {
namespace Alpha6 {

namespace {

bool In_Series()
{
	return Alpha_Series() >= 6;
}

// A Psychic Dominator clone's 1.08 SE keys, by its ID.
struct DominatorKeys
{
	char ID[0x18 + 1] = "";
	bool CaptureAll = false;
	bool CaptureBuildings = false;
};

DynamicVectorClass<DominatorKeys *> Dominators;

DominatorKeys * Keys_Of(SuperWeaponTypeClass const * type)
{
	if (type == nullptr) {
		return nullptr;
	}
	for (int index = 0; index < Dominators.Count; ++index) {
		if (std::strcmp(Dominators.Items[index]->ID, type->ID) == 0) {
			return Dominators.Items[index];
		}
	}
	return nullptr;
}

// The run's keys (none for the original's run).
DominatorKeys Running;

void Forget_Run()
{
	Running.ID[0] = '\0';
	Running.CaptureAll = false;
	Running.CaptureBuildings = false;
}

} // namespace

bool Sound_Renamed()
{
	return In_Series();
}

void Read_Super_Weapon_Type(SuperWeaponTypeClass const * type, INIClass * ini)
{
	char const * const section = type->ID;
	char value[0x20];
	bool const all = ini->ReadString(section, "DomCaptureAll", "", value, sizeof(value)) != 0;
	bool const buildings = ini->ReadString(section, "DomCaptureBuildings", "", value, sizeof(value)) != 0;
	DominatorKeys * keys = Keys_Of(type);
	if (keys == nullptr) {
		if (!all && !buildings) {
			return;
		}
		keys = new DominatorKeys;
		std::strncpy(keys->ID, section, sizeof(keys->ID) - 1);
		Dominators.AddItem(keys);
	}
	keys->CaptureAll = ini->ReadBool(section, "DomCaptureAll", keys->CaptureAll);
	keys->CaptureBuildings = ini->ReadBool(section, "DomCaptureBuildings", keys->CaptureBuildings);
}

void Note_Dominator(SuperWeaponTypeClass const * type)
{
	DominatorKeys const * const keys = In_Series() && Alpha2::Is_Dominator_Clone(type) ? Keys_Of(type) : nullptr;
	if (keys != nullptr) {
		Running = *keys;
	} else {
		Forget_Run();
	}
}

bool Dominator_Catchable(TechnoClass * techno, bool catchable)
{
	if (!In_Series() || (!Running.CaptureAll && !Running.CaptureBuildings)) {
		return catchable;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	bool const building = techno->WhatAmI() == AbstractType::Building;
	if (building && (!Running.CaptureBuildings || (techno->Owner == PsyDom::Owner && techno->MindControlledByAUnit))) {
		return false;
	}
	if (type->ImmuneToPsionics && !Running.CaptureAll) {
		return false;
	}
	return !techno->IsIronCurtained() && !type->BalloonHover && !techno->IsInAir();
}

int Menu_Color_Default(int current)
{
	return In_Series() ? 0 : current;
}

void Reset()
{
	for (int index = 0; index < Dominators.Count; ++index) {
		delete Dominators.Items[index];
	}
	Dominators.Clear();
	Forget_Run();
	Reset_Air();
	Reset_Control();
}

} // namespace Alpha6
} // namespace Library
