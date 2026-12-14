// Library Delta 2 (Phobos 0.2 to 0.2.2.2): the warheads' keys
// (RemoveDisguise=, RemoveMindControl=, Crit.*, SplashList=,
// AnimList.PickRandom=, MindControl.Anim=) and ImmuneToCrit=; delta2.h.

#include "library/delta2.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "object/objectclass.h"
#include "platform/stricmp.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Library {
namespace Delta2 {

namespace {

// Crit.Affects=: Phobos' affected targets.
enum Affects : unsigned {
	AffectsLand = 1u,
	AffectsWater = 2u,
	AffectsEmpty = 4u,
	AffectsInfantry = 8u,
	AffectsUnits = 16u,
	AffectsBuildings = 32u,
	AffectsAll = 63u,
};

struct WarheadKeys
{
	bool RemoveDisguise = false;
	bool RemoveMindControl = false;
	double CritChance = 0.0;
	int CritExtraDamage = 0;
	unsigned CritAffects = AffectsAll;
	std::vector<AnimTypeClass *> CritAnims;
	std::vector<AnimTypeClass *> Splashes;
	bool SplashRandom = false;
	bool AnimRandom = false;
	bool ControlAnimGiven = false;
	AnimTypeClass * ControlAnim = nullptr; // given as none: no ring
};

std::unordered_map<WarheadTypeClass const *, WarheadKeys> Warheads;
std::unordered_set<TechnoTypeClass const *> CritImmune;

// MindControl.Anim= of the warhead whose capture is under way.
bool ControlArmed = false;
AnimTypeClass * ControlAnim = nullptr;

WarheadKeys const * Keys_Of(WarheadTypeClass const * warhead)
{
	if (!In_Series() || warhead == nullptr || Warheads.empty()) {
		return nullptr;
	}
	auto const found = Warheads.find(warhead);
	return found != Warheads.end() ? &found->second : nullptr;
}

char * Trim(char * text)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	char * end = text + std::strlen(text);
	while (end > text && (end[-1] == ' ' || end[-1] == '\t')) {
		*--end = '\0';
	}
	return text;
}

// The next comma-separated name of `cursor`, trimmed; null at the end.
char * Next_Name(char *& cursor)
{
	if (cursor == nullptr) {
		return nullptr;
	}
	char * const start = cursor;
	char * const comma = std::strchr(cursor, ',');
	if (comma != nullptr) {
		*comma = '\0';
		cursor = comma + 1;
	} else {
		cursor = nullptr;
	}
	return Trim(start);
}

bool Is_None(char const * name)
{
	return *name == '\0' || Platform_Stricmp(name, "none") == 0;
}

// A list of animations, the names that make none passed over (as gamemd's
// AnimList=).
void Read_Anims(char * value, std::vector<AnimTypeClass *> & list)
{
	list.clear();
	char * cursor = value;
	while (char * const name = Next_Name(cursor)) {
		if (Is_None(name)) {
			continue;
		}
		AnimTypeClass * const type = AnimTypeClass::FindOrAllocate(name);
		if (type != nullptr) {
			list.push_back(type);
		}
	}
}

unsigned Read_Affects(char * value)
{
	static struct {
		char const * Name;
		unsigned Bits;
	} const names[] = {
		{"none", 0u}, {"land", AffectsLand}, {"water", AffectsWater}, {"empty", AffectsEmpty},
		{"infantry", AffectsInfantry}, {"units", AffectsUnits}, {"buildings", AffectsBuildings}, {"all", AffectsAll},
	};
	unsigned bits = 0;
	char * cursor = value;
	while (char * const name = Next_Name(cursor)) {
		for (auto const & entry : names) {
			if (Platform_Stricmp(name, entry.Name) == 0) {
				bits |= entry.Bits;
			}
		}
	}
	return bits;
}

unsigned Kind_Of(TechnoClass const * techno)
{
	switch (techno->WhatAmI()) {
	case AbstractType::Infantry:
		return AffectsInfantry;
	case AbstractType::Unit:
	case AbstractType::Aircraft:
		return AffectsUnits;
	case AbstractType::Building:
		return AffectsBuildings;
	default:
		return 0;
	}
}

int Distance(CoordStruct const & centre, TechnoClass const * techno)
{
	CoordStruct at;
	techno->GetCoords(&at);
	double const dx = static_cast<double>(centre.X - at.X);
	double const dy = static_cast<double>(centre.Y - at.Y);
	double const dz = static_cast<double>(centre.Z - at.Z);
	return static_cast<int>(std::sqrt(dx * dx + dy * dy + dz * dz));
}

bool Present(TechnoClass const * techno)
{
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		if (TechnoClass::Array.Items[i] == techno) {
			return true;
		}
	}
	return false;
}

bool Hit(TechnoClass const * techno)
{
	return techno != nullptr && techno->IsAlive && techno->IsOnMap && !techno->InLimbo && techno->Health > 0;
}

// The technos the keys reach. Modelled: those within CellSpread= of the
// detonation; with no spread the target when it is a techno.
std::vector<TechnoClass *> Reached(WarheadTypeClass const * warhead, CoordStruct const & coords, AbstractClass * target)
{
	std::vector<TechnoClass *> reached;
	int const reach = static_cast<int>(warhead->CellSpread * 256.0f);
	if (reach <= 0) {
		if (target != nullptr && (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) {
			TechnoClass * const techno = static_cast<TechnoClass *>(target);
			if (Hit(techno)) {
				reached.push_back(techno);
			}
		}
		return reached;
	}
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		TechnoClass * const techno = TechnoClass::Array.Items[i];
		if (Hit(techno) && Distance(coords, techno) <= reach) {
			reached.push_back(techno);
		}
	}
	return reached;
}

} // namespace

void Read_Warhead_Keys(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Warheads.erase(warhead);
	}
	char const * const section = warhead->ID;
	static char const * const names[] = {"RemoveDisguise", "RemoveMindControl", "Crit.Chance", "Crit.ExtraDamage",
		"Crit.Affects", "Crit.AnimList", "SplashList", "SplashList.PickRandom", "AnimList.PickRandom", "MindControl.Anim"};
	if (std::none_of(std::begin(names), std::end(names), [&](char const * name) { return ini->Exists(section, name); })) {
		return;
	}
	WarheadKeys & keys = Warheads[warhead];
	keys.RemoveDisguise = ini->ReadBool(section, "RemoveDisguise", keys.RemoveDisguise);
	keys.RemoveMindControl = ini->ReadBool(section, "RemoveMindControl", keys.RemoveMindControl);
	keys.CritChance = ini->ReadDouble(section, "Crit.Chance", keys.CritChance);
	keys.CritExtraDamage = ini->ReadInteger(section, "Crit.ExtraDamage", keys.CritExtraDamage);
	char value[512];
	if (ini->ReadString(section, "Crit.Affects", "", value, sizeof(value)) > 0) {
		keys.CritAffects = Read_Affects(value);
	}
	if (ini->ReadString(section, "Crit.AnimList", "", value, sizeof(value)) > 0) {
		Read_Anims(value, keys.CritAnims);
	}
	if (ini->ReadString(section, "SplashList", "", value, sizeof(value)) > 0) {
		Read_Anims(value, keys.Splashes);
	}
	keys.SplashRandom = ini->ReadBool(section, "SplashList.PickRandom", keys.SplashRandom);
	keys.AnimRandom = ini->ReadBool(section, "AnimList.PickRandom", keys.AnimRandom);
	if (ini->ReadString(section, "MindControl.Anim", "", value, sizeof(value)) > 0) {
		char * const name = Trim(value);
		keys.ControlAnimGiven = true;
		keys.ControlAnim = Is_None(name) ? nullptr : AnimTypeClass::FindOrAllocate(name);
	}
}

void Read_Techno_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		CritImmune.erase(type);
	}
	if (!ini->Exists(type->ID, "ImmuneToCrit")) {
		return;
	}
	if (ini->ReadBool(type->ID, "ImmuneToCrit", CritImmune.count(type) != 0)) {
		CritImmune.insert(type);
	} else {
		CritImmune.erase(type);
	}
}

void Detonated(WarheadTypeClass * warhead, CoordStruct const & coords, TechnoClass * firer, AbstractClass * target)
{
	if (Delta_Series() >= 3 && Has_Shield_Keys(warhead)) {
		// Delta 3 shields (Phobos 0.3): Shield.AttachTypes= and the rest on
		// each techno the warhead reaches.
		for (TechnoClass * const techno : Reached(warhead, coords, target)) {
			if (Present(techno) && Hit(techno)) {
				Shield_Warhead_Hit(warhead, techno);
			}
		}
	}
	WarheadKeys const * const keys = Keys_Of(warhead);
	if (keys == nullptr || (!keys->RemoveDisguise && !keys->RemoveMindControl && keys->CritChance <= 0.0)) {
		return;
	}
	// One roll for the detonation (Phobos' later Crit.ApplyChancePerTarget
	// is off by default). Modelled: the chance in steps of 1/10000.
	bool const critical = keys->CritChance > 0.0
		&& ScenarioClass::Instance->Random.RandomRanged(0, 9999) < static_cast<int>(keys->CritChance * 10000.0);
	std::vector<TechnoClass *> const reached = Reached(warhead, coords, target);
	for (TechnoClass * const techno : reached) {
		if (!Present(techno) || !Hit(techno)) {
			continue; // gone with an earlier one's damage
		}
		if (keys->RemoveDisguise && techno->IsDisguised()) {
			techno->ClearDisguise();
		}
		// Not one controlled for good (no controller).
		if (keys->RemoveMindControl && techno->MindControlledBy != nullptr
			&& techno->MindControlledBy->CaptureManager != nullptr) {
			techno->MindControlledBy->CaptureManager->FreeUnit(techno);
		}
		if (!critical || (keys->CritAffects & Kind_Of(techno)) == 0 || CritImmune.count(techno->GetTechnoType()) != 0) {
			continue;
		}
		if (!keys->CritAnims.empty()) {
			int const count = static_cast<int>(keys->CritAnims.size());
			int const pick = count == 1 ? 0 : ScenarioClass::Instance->Random.RandomRanged(0, count - 1);
			CoordStruct at;
			techno->GetCoords(&at);
			GameNew<AnimClass>(keys->CritAnims[static_cast<std::size_t>(pick)], at, 0, 1, 0x600u, 0, false);
		}
		if (keys->CritExtraDamage != 0) {
			int damage = keys->CritExtraDamage;
			techno->ReceiveDamage(&damage, 0, warhead, firer, false, false, firer != nullptr ? firer->Owner : nullptr);
		}
	}
}

bool Splash(WarheadTypeClass const * warhead, int damage, AnimTypeClass *& chosen)
{
	WarheadKeys const * const keys = Keys_Of(warhead);
	if (keys == nullptr || keys->Splashes.empty()) {
		return false;
	}
	int const count = static_cast<int>(keys->Splashes.size());
	int index = 0;
	if (keys->SplashRandom) {
		index = ScenarioClass::Instance->Random.RandomRanged(0, count - 1);
	} else {
		// gamemd's choice by damage, 35 to a step; the first below 0.
		int const step = damage < count * 35 - 1 ? damage : count * 35 - 1;
		index = step < 0 ? 0 : step / 35;
	}
	chosen = keys->Splashes[static_cast<std::size_t>(index)];
	return true;
}

bool Anim_List_Random(WarheadTypeClass const * warhead)
{
	if (!In_Series()) {
		return warhead->EMEffect;
	}
	WarheadKeys const * const keys = Keys_Of(warhead);
	return keys != nullptr && keys->AnimRandom;
}

bool Capture(CaptureManagerClass * manager, AbstractClass * target, WarheadTypeClass const * warhead)
{
	WarheadKeys const * const keys = Keys_Of(warhead);
	ControlArmed = keys != nullptr && keys->ControlAnimGiven;
	ControlAnim = ControlArmed ? keys->ControlAnim : nullptr;
	bool const captured = manager->CaptureUnit(target);
	ControlArmed = false;
	ControlAnim = nullptr;
	return captured;
}

AnimTypeClass * Control_Anim(AnimTypeClass * fallback)
{
	return ControlArmed ? ControlAnim : fallback;
}

void Reset()
{
	Warheads.clear();
	CritImmune.clear();
	ControlArmed = false;
	ControlAnim = nullptr;
}

} // namespace Delta2
} // namespace Library
