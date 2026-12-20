// Library Delta 3 (Phobos 0.3), batch d-6c: building-provided
// self-healing. [General] InfantryGainSelfHealCap=, UnitsGainSelfHealCap=
// (not given: no cap); [AudioVisual] Pips.SelfHeal.Infantry=, .Units=,
// .Buildings= (13,20 each: the frame for infantry healing, then for unit
// healing), Pips.SelfHeal.Infantry.Offset= (25,-35), .Units.Offset=
// (33,-32), .Buildings.Offset= (15,10); [TechnoType] SelfHealGainType=
// (none, infantry, units; not given: infantry and Organic vehicles from
// InfantryGainSelfHeal, other vehicles from UnitsGainSelfHeal, aircraft and
// buildings never); delta3.h. Delta 4 (Phobos 0.4): [General]
// GainSelfHealAllowMultiplayPassive= (yes): no is no self-healing (and no
// sign) for a MultiplayPassive=yes house's objects; SelfHealGainType=noheal
// (none still read as well). Delta 6 (Phobos 0.5): [General]
// GainSelfHealFromAllies= (no): yes, the buildings of houses allied to the
// object's own heal it too; GainSelfHealFromPlayerControl= (no): yes, in a
// campaign an object of a house the player controls is healed by the
// buildings of every house the player controls (Heal_Count: their
// buildings' counts summed, then held to the cap).

#include "library/delta3.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "particle/particlesystemclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <cstdio>
#include <cstring>
#include <unordered_map>

namespace Library {
namespace Delta3 {

namespace {

enum { Gain_None = 0, Gain_Infantry = 1, Gain_Units = 2 };
enum { Pip_Infantry = 0, Pip_Units = 1, Pip_Buildings = 2 };

std::unordered_map<TechnoTypeClass const *, int> gains; // SelfHealGainType=
int infantryCap = 0; // InfantryGainSelfHealCap= (0: none)
int unitsCap = 0;    // UnitsGainSelfHealCap=
bool passiveHeals = true; // Delta 4 GainSelfHealAllowMultiplayPassive=
bool healFromAllies = false;  // Delta 6 GainSelfHealFromAllies=
bool healFromControl = false; // Delta 6 GainSelfHealFromPlayerControl=
int const defaultFrames[3][2] = {{13, 20}, {13, 20}, {13, 20}};
int const defaultOffsets[3][2] = {{25, -35}, {33, -32}, {15, 10}};
// Where gamemd draws the sign (an infantry, a vehicle); a building has no
// place of its own, so its default is taken as is.
int const stockPlaces[3][2] = {{19, -35}, {38, -32}, {15, 10}};
int pipFrames[3][2] = {{13, 20}, {13, 20}, {13, 20}};
int pipOffsets[3][2] = {{25, -35}, {33, -32}, {15, 10}};

int Gain_Of(TechnoClass const * techno)
{
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (!passiveHeals && Delta_Series() >= 4 && techno->Owner != nullptr && techno->Owner->Type != nullptr
		&& techno->Owner->Type->MultiplayPassive) {
		return Gain_None;
	}
	auto const found = gains.find(type);
	if (found != gains.end()) {
		return found->second;
	}
	switch (techno->WhatAmI()) {
	case AbstractType::Infantry:
		return Gain_Infantry;
	case AbstractType::Unit:
		return type->Organic ? Gain_Infantry : Gain_Units;
	default:
		return Gain_None;
	}
}

void Read_Pair(INIClass * ini, char const * section, char const * key, int * pair)
{
	char value[0x40];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return;
	}
	int a = 0;
	int b = 0;
	if (std::sscanf(value, "%d,%d", &a, &b) == 2) {
		pair[0] = a;
		pair[1] = b;
	}
}

} // namespace

void Read_Heal_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		gains.erase(type);
	}
	char value[0x40];
	if (ini->ReadString(type->ID, "SelfHealGainType", "", value, sizeof(value)) <= 0) {
		return;
	}
	char * name = value;
	while (*name == ' ' || *name == '\t') {
		++name;
	}
	char * end = name + std::strlen(name);
	while (end > name && (end[-1] == ' ' || end[-1] == '\t')) {
		*--end = '\0';
	}
	// Delta 4 (Phobos 0.4) names it noheal; none is kept, the meaning the
	// 0.3 docs gave it.
	if (Platform_Stricmp(name, "none") == 0 || (Delta_Series() >= 4 && Platform_Stricmp(name, "noheal") == 0)) {
		gains[type] = Gain_None;
	} else if (Platform_Stricmp(name, "infantry") == 0) {
		gains[type] = Gain_Infantry;
	} else if (Platform_Stricmp(name, "units") == 0) {
		gains[type] = Gain_Units;
	}
}

void Read_Heal_General(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		infantryCap = 0;
		unitsCap = 0;
		passiveHeals = true;
		healFromAllies = false;
		healFromControl = false;
		for (int i = 0; i < 3; ++i) {
			for (int j = 0; j < 2; ++j) {
				pipFrames[i][j] = defaultFrames[i][j];
				pipOffsets[i][j] = defaultOffsets[i][j];
			}
		}
	}
	infantryCap = ini->ReadInteger("General", "InfantryGainSelfHealCap", infantryCap);
	unitsCap = ini->ReadInteger("General", "UnitsGainSelfHealCap", unitsCap);
	if (Delta_Series() >= 4) {
		passiveHeals = ini->ReadBool("General", "GainSelfHealAllowMultiplayPassive", passiveHeals);
	}
	if (Delta_Series() >= 6) {
		healFromAllies = ini->ReadBool("General", "GainSelfHealFromAllies", healFromAllies);
		healFromControl = ini->ReadBool("General", "GainSelfHealFromPlayerControl", healFromControl);
	}
	static char const * const kinds[] = {"Infantry", "Units", "Buildings"};
	for (int i = 0; i < 3; ++i) {
		char key[0x40];
		std::snprintf(key, sizeof(key), "Pips.SelfHeal.%s", kinds[i]);
		Read_Pair(ini, "AudioVisual", key, pipFrames[i]);
		std::snprintf(key, sizeof(key), "Pips.SelfHeal.%s.Offset", kinds[i]);
		Read_Pair(ini, "AudioVisual", key, pipOffsets[i]);
	}
}

namespace {

// The healing buildings counted for `techno` (its house's, and from Delta
// 6 its allies' and the player's other houses' when so set).
int Heal_Count(TechnoClass const * techno, bool units)
{
	HouseClass const * const owner = techno->Owner;
	int count = units ? owner->UnitsSelfHeal : owner->InfantrySelfHeal;
	if (Delta_Series() < 6 || (!healFromAllies && !healFromControl)) {
		return count;
	}
	bool const control = healFromControl && SessionClass::Instance.GameMode == 0 && owner->IsInPlayerControl;
	for (int i = 0; i < HouseClass::Array.Count; ++i) {
		HouseClass const * const house = HouseClass::Array.Items[i];
		if (house == nullptr || house == owner) {
			continue;
		}
		if ((healFromAllies && house->IsAlliedWith(owner)) || (control && house->IsInPlayerControl)) {
			count += units ? house->UnitsSelfHeal : house->InfantrySelfHeal;
		}
	}
	return count;
}

} // namespace

// TechnoClass::Update's house self-healing in the series: by the gain
// type, the house's step held to the cap (a cap under 1 is none) and to
// what is missing; a vehicle's smoke ends as gamemd's does; a building
// healthy again leaves its damaged animations (After_Self_Heal).
bool Self_Heal(TechnoClass * techno)
{
	if (!In_Series() || techno == nullptr) {
		return false;
	}
	int const gain = Gain_Of(techno);
	int const strength = techno->GetTechnoType()->Strength;
	if (gain == Gain_None || techno->Health >= strength || techno->Health == 0 || techno->Owner == nullptr) {
		return true;
	}
	RulesClass const * const rules = RulesClass::Instance;
	bool const units = gain == Gain_Units;
	int const frames = units ? rules->SelfHealUnitFrames : rules->SelfHealInfantryFrames;
	int count = Heal_Count(techno, units);
	int const cap = units ? unitsCap : infantryCap;
	if (count <= 0 || frames <= 0 || Unsorted::CurrentFrame % frames != 0) {
		return true;
	}
	if (cap >= 1 && count > cap) {
		count = cap;
	}
	int const step = (units ? rules->SelfHealUnitAmount : rules->SelfHealInfantryAmount) * count;
	int const missing = strength - techno->Health;
	int const before = techno->Health;
	techno->Health += step < missing ? step : missing;
	if (units && (techno->GetHealthPercentage() > rules->ConditionYellow || techno->GetHeight() < -10)
		&& techno->DamageParticleSystem != nullptr) {
		techno->DamageParticleSystem->UnInit();
	}
	After_Self_Heal(techno, before);
	return true;
}

// The self-heal sign in the series: shown by the gain type when the house
// heals that kind, the frame and the place of the object's kind (the
// offset moves it from gamemd's place by its distance from the default;
// modelled), flashing in the first 6 frames of the period while hurt.
void Heal_Pip(TechnoClass const * techno, bool * show, bool * flash, int * frame, int * x, int * y)
{
	if (!In_Series() || techno == nullptr || techno->Owner == nullptr) {
		return;
	}
	int const gain = Gain_Of(techno);
	RulesClass const * const rules = RulesClass::Instance;
	bool const hurt = techno->Health < techno->GetTechnoType()->Strength;
	*show = false;
	*flash = false;
	if (gain == Gain_Infantry && Heal_Count(techno, false) > 0) {
		*show = true;
		*flash = Unsorted::CurrentFrame % rules->SelfHealInfantryFrames <= 5 && hurt;
	} else if (gain == Gain_Units && Heal_Count(techno, true) > 0) {
		*show = true;
		*flash = Unsorted::CurrentFrame % rules->SelfHealUnitFrames <= 5 && hurt;
	}
	AbstractType const kind = techno->WhatAmI();
	int const pip = kind == AbstractType::Infantry ? Pip_Infantry : kind == AbstractType::Building ? Pip_Buildings : Pip_Units;
	*frame = pipFrames[pip][gain == Gain_Units ? 1 : 0];
	*x = stockPlaces[pip][0] + pipOffsets[pip][0] - defaultOffsets[pip][0];
	*y = stockPlaces[pip][1] + pipOffsets[pip][1] - defaultOffsets[pip][1];
}

void Reset_Heal()
{
	gains.clear();
	infantryCap = 0;
	unitsCap = 0;
	passiveHeals = true;
	healFromAllies = false;
	healFromControl = false;
	for (int i = 0; i < 3; ++i) {
		for (int j = 0; j < 2; ++j) {
			pipFrames[i][j] = defaultFrames[i][j];
			pipOffsets[i][j] = defaultOffsets[i][j];
		}
	}
}

} // namespace Delta3
} // namespace Library
