// Library Delta 6 (Phobos 0.5): prone and damaged speeds; delta6.h.
//
// [General] ProneSpeed.Crawls= (0.67) and ProneSpeed.NoCrawls= (1.5), and
// an InfantryType's own ProneSpeed= (when not given, the [General] one for
// its Crawls=): a prone soldier moves at its speed times that
// (InfantryClass::GetCurrentSpeed); gamemd takes a third off a Crawls=
// soldier's speed and adds a half to another's. The product is cut to a
// whole number (modelled), so a Crawls= soldier of speed 10 crawls at 6
// where gamemd gives 7.
//
// [General] DamagedSpeed= (0.75) and a TechnoType's own: the multiplier of
// a Drive or Ship locomotor's speed at yellow health or below (the speed
// factor of DriveTrack's Start_Next_Track), gamemd's 0.75; no more than 1.
// A key given empty is not given.

#include "library/delta6.h"

#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "types/technotypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

double ProneCrawls = 0.67;   // [General] ProneSpeed.Crawls=
double ProneNoCrawls = 1.5;  // [General] ProneSpeed.NoCrawls=
double Damaged = 0.75;       // [General] DamagedSpeed=
std::unordered_map<TechnoTypeClass const *, double> prone;
std::unordered_map<TechnoTypeClass const *, double> damaged;

// A value given and not empty.
bool Given_Value(INIClass * ini, char const * section, char const * key)
{
	char value[64];
	return ini->ReadString(section, key, "", value, sizeof(value)) > 0;
}

} // namespace

void Read_Speed_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	ProneCrawls = ini->ReadDouble("General", "ProneSpeed.Crawls", ProneCrawls);
	ProneNoCrawls = ini->ReadDouble("General", "ProneSpeed.NoCrawls", ProneNoCrawls);
	Damaged = ini->ReadDouble("General", "DamagedSpeed", Damaged);
}

void Read_Speed_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (type->WhatAmI() == AbstractType::InfantryType && Given_Value(ini, type->ID, "ProneSpeed")) {
		prone[type] = ini->ReadDouble(type->ID, "ProneSpeed", 0.0);
	}
	if (Given_Value(ini, type->ID, "DamagedSpeed")) {
		damaged[type] = ini->ReadDouble(type->ID, "DamagedSpeed", Damaged);
	}
}

int Prone_Speed(InfantryTypeClass const * type, int speed)
{
	auto const found = prone.find(type);
	double const factor = found != prone.end() ? found->second : type->Crawls ? ProneCrawls : ProneNoCrawls;
	return static_cast<int>(speed * factor);
}

double Damaged_Speed(TechnoTypeClass const * type, double gamemd)
{
	if (!In_Series() || type == nullptr) {
		return gamemd;
	}
	auto const found = damaged.find(type);
	double const factor = found != damaged.end() ? found->second : Damaged;
	return factor > 1.0 ? 1.0 : factor;
}

void Reset_Speed()
{
	ProneCrawls = 0.67;
	ProneNoCrawls = 1.5;
	Damaged = 0.75;
	prone.clear();
	damaged.clear();
}

} // namespace Delta6
} // namespace Library
