// Library Gamma 7 (Ares 0.A): the Firestorm Wall's 0.A keys
// (restored/firestormwall): [CombatDamage] FirestormWarhead, [General]
// DamageToFirestormDamageCoefficient, [AudioVisual] FirestormActiveAnim,
// FirestormIdleAnim, FirestormGroundAnim, FirestormAirAnim, [TechnoType]
// IgnoresFirestorm, map actions 92 and 93; on Gamma 1's firestorm
// (gamma1type3f.cpp); gamma7.h.

#include "library/gamma7.h"

#include "library/gamma1.h"
#include "library/gamma2.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <set>
#include <string>
#include <unordered_set>

namespace Library {
namespace Gamma7 {

namespace {

WarheadTypeClass * Warhead = nullptr; // [CombatDamage] FirestormWarhead; null: C4Warhead
double Coefficient = 0.0;             // [General] DamageToFirestormDamageCoefficient
std::string Active_Name = "GAFSDF_A"; // [AudioVisual] FirestormActiveAnim
std::string Idle_Name = "FSIDLE";     // FirestormIdleAnim
std::string Ground_Name = "FSGRND";   // FirestormGroundAnim
std::string Air_Name = "FSAIR";       // FirestormAirAnim
std::unordered_set<std::string> Ignoring; // techno type IDs, upper case: IgnoresFirestorm=yes
std::set<int> Forced;                     // house indices switched on by map action 92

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

// An animation key: kept when not given; "none" or empty, no animation.
void Read_Anim(INIClass * ini, char const * key, std::string & name)
{
	char value[0x40];
	if (ini->ReadString("AudioVisual", key, "", value, sizeof value) > 0) {
		name = Platform_Stricmp(value, "none") == 0 ? "" : value;
	}
}

AnimTypeClass * Anim_Named(std::string const & name)
{
	if (name.empty()) {
		return nullptr;
	}
	int const index = AnimTypeClass::FindIndex(name.c_str());
	return index >= 0 && index < AnimTypeClass::Array.Count ? AnimTypeClass::Array.Items[index] : nullptr;
}

// The house's first present firestorm weapon draining, null without.
SuperClass * Draining(HouseClass * house)
{
	for (int i = 0; i < house->Supers.Count; ++i) {
		SuperClass * const super = house->Supers.Items[i];
		if (super != nullptr && super->IsPresent && super->ChargeDrainState == 2
			&& Gamma1::Firestorm_Super(super->Type)) {
			return super;
		}
	}
	return nullptr;
}

} // namespace

void Read_Firestorm_General(CCINIClass * ini)
{
	if (ini == nullptr) {
		return;
	}
	char value[0x40];
	if (ini->ReadString("CombatDamage", "FirestormWarhead", "", value, sizeof value) > 0
		&& Platform_Stricmp(value, "none") != 0) {
		Warhead = WarheadTypeClass::FindOrAllocate(value); // cannot be none
	}
	Coefficient = ini->ReadDouble("General", "DamageToFirestormDamageCoefficient", Coefficient);
	Read_Anim(ini, "FirestormActiveAnim", Active_Name);
	Read_Anim(ini, "FirestormIdleAnim", Idle_Name);
	Read_Anim(ini, "FirestormGroundAnim", Ground_Name);
	Read_Anim(ini, "FirestormAirAnim", Air_Name);
}

void Read_Firestorm_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (type == nullptr || ini == nullptr) {
		return;
	}
	char value[0x10];
	if (ini->ReadString(type->ID, "IgnoresFirestorm", "", value, sizeof value) > 0) {
		if (ini->ReadBool(type->ID, "IgnoresFirestorm", false)) {
			Ignoring.insert(Upper(type->ID));
		} else {
			Ignoring.erase(Upper(type->ID));
		}
	}
}

char const * Firestorm_Anim(char const * stock)
{
	if (!In_Series() || stock == nullptr) {
		return stock;
	}
	if (Platform_Stricmp(stock, "FSIDLE") == 0) {
		return Idle_Name.c_str();
	}
	if (Platform_Stricmp(stock, "FSGRND") == 0) {
		return Ground_Name.c_str();
	}
	if (Platform_Stricmp(stock, "FSAIR") == 0) {
		return Air_Name.c_str();
	}
	return stock;
}

WarheadTypeClass * Firestorm_Warhead(WarheadTypeClass * stock)
{
	return In_Series() && Warhead != nullptr ? Warhead : stock;
}

bool Firestorm_Ignores(ObjectClass const * object)
{
	if (!In_Series() || object == nullptr || (object->AbstractFlags & static_cast<unsigned>(AbstractFlag::Techno)) == 0) {
		return false;
	}
	ObjectTypeClass const * const type = object->GetType();
	return type != nullptr && Ignoring.find(Upper(type->ID)) != Ignoring.end();
}

AnimTypeClass * Firestorm_Section_Anim(AnimTypeClass * idle)
{
	if (!In_Series()) {
		return idle;
	}
	AnimTypeClass * const active = Anim_Named(Active_Name);
	if (active == nullptr || idle == nullptr) {
		return active != nullptr ? active : idle;
	}
	return ScenarioClass::Instance != nullptr && ScenarioClass::Instance->Random.RandomRanged(0, 1) == 0 ? active : idle;
}

void Firestorm_Palette(BuildingClass * wall, AnimClass * anim)
{
	if (!In_Series() || wall == nullptr || anim == nullptr) {
		return;
	}
	anim->LightConvert = wall->GetRemapColour(); // the building's palette
	CellClass * const cell = wall->GetCell();
	if (cell != nullptr) {
		anim->TintColor = cell->Intensity_Normal;
	}
}

bool Firestorm_Absorbs(BuildingClass * wall, int * damage)
{
	if (!In_Series() || wall == nullptr || damage == nullptr || !wall->Type->FirestormWall || !wall->IsAlive
		|| wall->InLimbo || wall->Owner == nullptr || !wall->Owner->FirestormActive) {
		return false;
	}
	if (SuperClass * const super = Draining(wall->Owner)) {
		int const frames = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(*damage), Coefficient));
		super->RechargeTimer.TimeLeft -= frames;
	}
	*damage = 0;
	return true;
}

bool Firestorm_Forced(HouseClass const * house)
{
	if (!In_Series() || house == nullptr || Forced.find(house->ArrayIndex) == Forced.end()) {
		return false;
	}
	// Kept while a firestorm weapon of the house stands and is not on hold
	// (the house puts a powered one on hold when its power fails).
	for (int i = 0; i < house->Supers.Count; ++i) {
		SuperClass const * const super = house->Supers.Items[i];
		if (super != nullptr && super->IsPresent && !super->IsSuspended && Gamma1::Firestorm_Super(super->Type)) {
			return true;
		}
	}
	Forced.erase(house->ArrayIndex);
	return false;
}

void Firestorm_Action(HouseClass * house, bool on)
{
	if (!In_Series() || house == nullptr || house->IsControlledByHuman()) {
		return; // only a computer's
	}
	if (on) {
		Forced.insert(house->ArrayIndex);
	} else {
		Forced.erase(house->ArrayIndex);
		// A draining one switched off as a second click does.
		while (SuperClass * const super = Draining(house)) {
			double const ratio = Gamma2::Drain_Ratio(super->Type, RulesClass::Instance->ChargeToDrainRatio);
			int const time = super->CustomChargeTime != -1 ? super->CustomChargeTime : super->Type->RechargeTime;
			int const left = super->RechargeTimer.GetTimeLeft();
			super->ChargeDrainState = 1;
			super->RechargeTimer.StartTime = Unsorted::CurrentFrame;
			super->RechargeTimer.TimeLeft = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(time),
				FPU::Chop_Divide(static_cast<double>(left), ratio)));
		}
	}
	Gamma1::Firestorm_Update(house);
}

void Reset_Firestorm()
{
	Warhead = nullptr;
	Coefficient = 0.0;
	Active_Name = "GAFSDF_A";
	Idle_Name = "FSIDLE";
	Ground_Name = "FSGRND";
	Air_Name = "FSAIR";
	Ignoring.clear();
	Forced.clear();
}

} // namespace Gamma7
} // namespace Library
