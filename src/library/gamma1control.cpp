#include "library/gamma1.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "convert/colorscheme.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/iniclass.h"
#include "library/alpha6.h"
#include "library/delta3.h"
#include "library/delta6.h"
#include "library/library.h"
#include "scenario/scenarioclass.h"
#include "side/sideclass.h"
#include "techno/technoclass.h"
#include "text/stricmp.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <cstring>
#include <string>
#include <unordered_map>

// Not game functions: library Gamma 1's "Permanent Mind-Control"
// (MindControl.Permanent=), "InfDeathAnim" (InfDeathAnim=) and
// "MakeInfantryOwner" ([Animation] MakeInfantryOwner=); gamma1.h.

namespace Library {
namespace Gamma1 {

namespace {

struct ControlKeys
{
	bool Permanent = false;               // MindControl.Permanent=
	AnimTypeClass * InfDeathAnim = nullptr; // InfDeathAnim=
};
std::unordered_map<std::string, ControlKeys> Controls; // by the warhead's ID, upper case

// MakeInfantryOwner= by animation type; invoker when not given.
std::unordered_map<AnimTypeClass const *, MakeOwner> Owners;

bool Armed = false; // a permanent capture is next
WarheadTypeClass const * ArmedWarhead = nullptr; // its warhead (Delta 6's ReplaceSilent)

std::string Upper(char const * text)
{
	std::string out = text != nullptr ? text : "";
	for (char & c : out) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return out;
}

ControlKeys const * Keys_Of(WarheadTypeClass const * warhead)
{
	if (!In_Series() || warhead == nullptr) {
		return nullptr;
	}
	auto const found = Controls.find(Upper(warhead->ID));
	return found != Controls.end() ? &found->second : nullptr;
}

// The first house of the Civilian side, as an animation's MakeInfantry
// takes for one without a house.
HouseClass * Civilian()
{
	int const civilian = SideClass::FindIndex("Civilian");
	for (int i = 0; i < HouseClass::Array.Count; ++i) {
		HouseClass * const house = HouseClass::Array.Items[i];
		if (house != nullptr && house->Type != nullptr && house->Type->SideIndex == civilian) {
			return house;
		}
	}
	return nullptr;
}

// The house of the country named `name` (Gamma 6: neutral, special).
HouseClass * Country_House(char const * name)
{
	int const country = HouseTypeClass::FindIndexOfName(name);
	if (country < 0) {
		return nullptr;
	}
	for (int i = 0; i < HouseClass::Array.Count; ++i) {
		HouseClass * const house = HouseClass::Array.Items[i];
		if (house != nullptr && house->Type != nullptr && house->Type->ArrayIndex == country) {
			return house;
		}
	}
	return nullptr;
}

} // namespace

void Read_Control_Keys(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	ControlKeys & keys = Controls[Upper(section)];
	keys.Permanent = ini->ReadBool(section, "MindControl.Permanent", keys.Permanent);
	char value[0x40];
	if (ini->ReadString(section, "InfDeathAnim", "", value, sizeof(value)) != 0) {
		keys.InfDeathAnim = AnimTypeClass::FindOrAllocate(value);
	}
}

void Read_Anim_Type(AnimTypeClass const * type, INIClass * ini)
{
	if (type == nullptr || ini == nullptr) {
		return;
	}
	char value[0x20];
	if (ini->ReadString(type->ID, "MakeInfantryOwner", "", value, sizeof(value)) == 0) {
		return;
	}
	static struct {
		char const * Name;
		MakeOwner Owner;
	} const names[] = {
		{"invoker", MakeOwner::Invoker}, {"killer", MakeOwner::Killer}, {"victim", MakeOwner::Victim},
		{"neutral", MakeOwner::Neutral}, {"random", MakeOwner::Random}, {"civilian", MakeOwner::Civilian},
		{"special", MakeOwner::Special},
	};
	for (auto const & name : names) {
		if (Game_stricmp(value, name.Name) == 0) {
			// Gamma 6 (Ares 0.8): civilian and special; before, no value.
			if ((name.Owner == MakeOwner::Civilian || name.Owner == MakeOwner::Special) && Gamma_Series() < 6) {
				return;
			}
			Owners[type] = name.Owner;
			return;
		}
	}
}

AnimTypeClass * Inf_Death_Anim(WarheadTypeClass const * warhead, int death)
{
	ControlKeys const * const keys = Keys_Of(warhead);
	return keys != nullptr && death == warhead->InfDeath ? keys->InfDeathAnim : nullptr;
}

bool Is_Death_Anim(WarheadTypeClass const * warhead, AnimTypeClass const * type)
{
	ControlKeys const * const keys = Keys_Of(warhead);
	return keys != nullptr && type != nullptr && keys->InfDeathAnim == type;
}

MakeOwner Make_Infantry_Owner(AnimTypeClass const * type)
{
	if (!In_Series() || type == nullptr) {
		return MakeOwner::Invoker;
	}
	auto const found = Owners.find(type);
	return found != Owners.end() ? found->second : MakeOwner::Invoker;
}

HouseClass * Delivery_Owner(int kind, HouseClass * invoker)
{
	HouseClass * owner = nullptr;
	switch (kind) {
	case 1:
		owner = Country_House("Neutral");
		if (owner == nullptr) {
			owner = Civilian();
		}
		break;
	case 2:
		owner = Country_House("Special");
		break;
	case 3:
		owner = Civilian();
		break;
	default:
		break;
	}
	return owner != nullptr ? owner : invoker;
}

HouseClass * Infantry_Owner(AnimTypeClass const * type, HouseClass * invoker, HouseClass * killer, HouseClass * victim)
{
	switch (Make_Infantry_Owner(type)) {
	case MakeOwner::Invoker:
		return invoker;
	case MakeOwner::Killer:
		return killer;
	case MakeOwner::Victim:
		return victim;
	case MakeOwner::Neutral:
		if (Gamma_Series() >= 6) {
			if (HouseClass * const neutral = Country_House("Neutral")) {
				return neutral;
			}
		}
		return Civilian();
	case MakeOwner::Civilian:
		return Civilian();
	case MakeOwner::Special:
		return Country_House("Special");
	case MakeOwner::Random:
		if (HouseClass::Array.Count > 0 && ScenarioClass::Instance != nullptr) {
			return HouseClass::Array.Items[ScenarioClass::Instance->Random.RandomRanged(0, HouseClass::Array.Count - 1)];
		}
		return nullptr;
	}
	return invoker;
}

void Own_Mutation(AnimClass * anim, HouseClass * invoker, HouseClass * killer, HouseClass * victim)
{
	if (anim == nullptr || anim->Type == nullptr || !In_Series()) {
		return;
	}
	bool makes = anim->Type->MakeInfantry != -1;
	if (!makes && Gamma_Series() >= 2) {
		// Gamma 2 (0.2): the chain's last animation makes it.
		AnimTypeClass const * next = anim->Type->Next;
		for (int step = 0; next != nullptr && !makes && step < 64; ++step, next = next->Next) {
			makes = next->MakeInfantry != -1;
		}
	}
	if (!makes && Delta_Series() >= 4 && Owners.find(anim->Type) != Owners.end()) {
		// Delta 4 (Phobos 0.4): a MakeInfantryOwner= animation whose chain
		// makes a vehicle (CreateUnit=) is owned as well.
		AnimTypeClass const * type = anim->Type;
		for (int step = 0; type != nullptr && !makes && step < 65; ++step, type = type->Next) {
			makes = Delta3::Makes_Unit(type);
		}
	}
	if (!makes) {
		return;
	}
	HouseClass * const house = Infantry_Owner(anim->Type, invoker, killer, victim);
	if (house == nullptr) {
		return;
	}
	anim->SetOwnerHouse(house);
	int const scheme = house->ColorSchemeIndex;
	if (scheme >= 0 && scheme < ColorScheme::Array.Count && ColorScheme::Array.Items[scheme] != nullptr) {
		anim->LightConvert = ColorScheme::Array.Items[scheme]->LightConvert;
	}
}

void Arm_Perma(WarheadTypeClass const * warhead)
{
	ControlKeys const * const keys = warhead != nullptr && warhead->MindControl ? Keys_Of(warhead) : nullptr;
	Armed = keys != nullptr && keys->Permanent;
	ArmedWarhead = Armed ? warhead : nullptr;
}

bool Perma_Armed()
{
	return Armed;
}

bool Perma_Capture(CaptureManagerClass * manager, AbstractClass * target)
{
	Armed = false;
	if (manager == nullptr || target == nullptr
		|| (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
		return false;
	}
	TechnoClass * const techno = static_cast<TechnoClass *>(target);
	// CanCapture's tests but for the controlled and the node limit.
	if (techno->GetOwningHouse() == manager->Owner->GetOwningHouse() || techno->GetTechnoType()->ImmuneToPsionics
		|| (techno->BunkerLinkedItem != nullptr && techno->WhatAmI() == AbstractType::Unit)
		|| techno->IsIronCurtained() || techno->CurrentMission == Mission::Selling
		|| techno->CurrentMission == Mission::Construction) {
		return false;
	}
	// A controller lets it go, as the Psychic Dominator's catch does; a
	// permanent capture's ring goes.
	if (techno->MindControlledBy != nullptr && techno->MindControlledBy->CaptureManager != nullptr) {
		// Delta 6 MindControl.Permanent.ReplaceSilent= (Phobos 0.5).
		Delta6::Free_Controlled(techno, ArmedWarhead, true);
	}
	ArmedWarhead = nullptr;
	if (techno->MindControlRingAnim != nullptr) {
		techno->MindControlRingAnim->UnInit();
		techno->MindControlRingAnim = nullptr;
	}
	return Alpha6::Perma_Take(manager, techno);
}

void Reset_Control()
{
	Controls.clear();
	Owners.clear();
	Armed = false;
	ArmedWarhead = nullptr;
}

} // namespace Gamma1
} // namespace Library
