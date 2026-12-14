#include "library/gamma5.h"

#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <climits>
#include <unordered_map>

// Not game functions: library Gamma 5, Ares 0.5; the cloak changes and
// keys (new/cloak; gamma5.h).

namespace Library {
namespace Gamma5 {

namespace {

constexpr int CLOAK = 6; // the CLOAK veteran ability

struct CloakKeys
{
	int CloakSound = -2;   // CloakSound= (-2 not given; -1 a name that is no sound)
	int DecloakSound = -2; // DecloakSound=
	int Stages = 0;        // Cloakable.Stages= (0 not given)
	bool Allowed = true;   // Cloakable.Allowed=
	bool Deployed = false; // [InfantryType] Cloakable.Deployed=
	bool Powered = false;  // [BuildingType] Cloakable.Powered=
};

std::unordered_map<TechnoTypeClass const *, CloakKeys> Keys;
int DecloakSound = -2;     // [AudioVisual] DecloakSound= (-2 not given)
int CloakHeight = INT_MIN; // [General] CloakHeight= (INT_MIN not given)
TechnoClass const * Disappearing = nullptr;

CloakKeys const * Keys_Of(TechnoClass const * techno)
{
	if (techno == nullptr || Keys.empty()) {
		return nullptr;
	}
	auto const found = Keys.find(techno->GetTechnoType());
	return found != Keys.end() ? &found->second : nullptr;
}

int Sound(INIClass * ini, char const * section, char const * key, int sound)
{
	char value[0x40];
	if (ini->ReadString(section, key, "", value, sizeof(value)) == 0) {
		return sound;
	}
	return VocClass::FindIndex(value);
}

// Cloaks by its type or its own flag: IsCloakable (FootClass's CloakStop=
// test) where gamemd also took the flag alone; a BalloonHover= type's flag
// as before (CloakStop= "not supported" for those).
bool By_Type(TechnoClass const * techno)
{
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (type != nullptr && type->BalloonHover) {
		return techno->Cloakable;
	}
	return techno->IsCloakable();
}

bool In_Generator(TechnoClass const * techno)
{
	if (techno->Owner == nullptr) {
		return false;
	}
	CoordStruct where;
	techno->GetCoords(&where);
	CellStruct const at{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
	return MapClass::Instance.GetCellAt(at)->CloakGen_InclHouse(static_cast<unsigned>(techno->Owner->ArrayIndex));
}

} // namespace

void Read_Cloak_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Keys.erase(type);
	}
	char const * const section = type->ID;
	char value[0x40];
	bool const any = ini->ReadString(section, "CloakSound", "", value, sizeof(value)) > 0
		|| ini->ReadString(section, "DecloakSound", "", value, sizeof(value)) > 0
		|| ini->ReadString(section, "Cloakable.Stages", "", value, sizeof(value)) > 0
		|| ini->ReadString(section, "Cloakable.Allowed", "", value, sizeof(value)) > 0
		|| ini->ReadString(section, "Cloakable.Deployed", "", value, sizeof(value)) > 0
		|| ini->ReadString(section, "Cloakable.Powered", "", value, sizeof(value)) > 0;
	if (!any) {
		return;
	}
	CloakKeys & keys = Keys[type];
	keys.CloakSound = Sound(ini, section, "CloakSound", keys.CloakSound);
	keys.DecloakSound = Sound(ini, section, "DecloakSound", keys.DecloakSound);
	keys.Stages = ini->ReadInteger(section, "Cloakable.Stages", keys.Stages);
	keys.Allowed = ini->ReadBool(section, "Cloakable.Allowed", keys.Allowed);
	keys.Deployed = ini->ReadBool(section, "Cloakable.Deployed", keys.Deployed);
	keys.Powered = ini->ReadBool(section, "Cloakable.Powered", keys.Powered);
}

void Read_Cloak_General(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		DecloakSound = -2;
		CloakHeight = INT_MIN;
	}
	DecloakSound = Sound(ini, "AudioVisual", "DecloakSound", DecloakSound);
	char value[0x20];
	if (ini->ReadString("General", "CloakHeight", "", value, sizeof(value)) > 0) {
		CloakHeight = ini->ReadInteger("General", "CloakHeight", 0);
	}
}

bool Cloak_Allowed(TechnoClass const * techno)
{
	CloakKeys const * const keys = Keys_Of(techno);
	return !In_Series() || keys == nullptr || keys->Allowed;
}

bool Self_Cloak(TechnoClass const * techno)
{
	if (techno == nullptr || (!By_Type(techno) && !techno->HasAbility(CLOAK))) {
		return false;
	}
	// Switched off (PoweredUnit=, Gamma 1's PoweredBy=, Gamma 2's
	// neutralised vehicle) or without a driver: no cloak of its own.
	if (techno->Deactivated || Gamma2::Neutralised(techno)) {
		return false;
	}
	CloakKeys const * const keys = Keys_Of(techno);
	if (keys == nullptr) {
		return true;
	}
	AbstractType const kind = techno->WhatAmI();
	if (keys->Deployed && kind == AbstractType::Infantry && !static_cast<InfantryClass const *>(techno)->IsDeployed()) {
		return false;
	}
	if (keys->Powered && kind == AbstractType::Building && !static_cast<BuildingClass const *>(techno)->IsPowerOnline()) {
		return false;
	}
	return true;
}

int Cloak_Height()
{
	return CloakHeight != INT_MIN ? CloakHeight : RulesClass::Instance->HoverHeight;
}

int Ready_Verdict(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr) {
		return -1;
	}
	if (!Cloak_Allowed(techno)) {
		return 0;
	}
	return Self_Cloak(techno) || In_Generator(techno) ? 1 : 0;
}

bool Height_Allows(TechnoClass const * techno)
{
	return Self_Cloak(techno) || techno->GetHeight() <= Cloak_Height();
}

int Uncloak_Verdict(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr) {
		return -1;
	}
	if (!Cloak_Allowed(techno)) {
		return 1;
	}
	if (Self_Cloak(techno)) {
		// gamemd's: the ability holds whatever happens; a type's or flag's
		// cloak not under EMP, paralysed or warping.
		if (techno->HasAbility(CLOAK)) {
			return 0;
		}
		if (!techno->IsUnderEMP() && !techno->IsParalyzed() && !techno->IsBeingWarpedOut() && !techno->IsWarpingIn()) {
			return 0;
		}
	}
	return In_Generator(techno) && techno->GetHeight() <= Cloak_Height() ? 0 : 1;
}

int Cloak_Sound(TechnoClass const * techno, bool cloaking, int sound)
{
	if (!In_Series()) {
		return sound;
	}
	CloakKeys const * const keys = Keys_Of(techno);
	int const own = keys == nullptr ? -2 : cloaking ? keys->CloakSound : keys->DecloakSound;
	if (own != -2) {
		return own;
	}
	return !cloaking && DecloakSound != -2 ? DecloakSound : sound;
}

int Cloak_Stages(TechnoClass const * techno, int stages)
{
	CloakKeys const * const keys = Keys_Of(techno);
	return In_Series() && keys != nullptr && keys->Stages > 0 ? keys->Stages : stages;
}

int Stage_Share(TechnoClass const * techno, int stage, int share)
{
	int const stages = Cloak_Stages(techno, RulesClass::Instance->CloakingStages);
	if (stages == RulesClass::Instance->CloakingStages) {
		return share;
	}
	return FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Divide(static_cast<double>(stage), static_cast<double>(stages)), 256.0));
}

void Cloak_Disappearing(TechnoClass const * techno)
{
	Disappearing = techno;
}

bool Is_Disappearing(AbstractClass const * object)
{
	return Disappearing != nullptr && object == Disappearing;
}

bool Parasite_Stays(FootClass const * victim, bool removed)
{
	return In_Series() && !removed && victim != nullptr && victim == Disappearing;
}

void Reset_Cloak()
{
	Keys.clear();
	DecloakSound = -2;
	CloakHeight = INT_MIN;
	Disappearing = nullptr;
}

} // namespace Gamma5
} // namespace Library
