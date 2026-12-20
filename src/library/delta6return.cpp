// Library Delta 6 (Phobos 0.5): return warheads; delta6.h.
//
// - A warhead's ReturnWarhead= (a warhead; none or empty: none) goes off
//   at the techno that fired it, once for each techno it reaches
//   (Delta 2's Detonated: Reached, and Delta 4's Effects_Reach, as the
//   warhead's other per-techno effects), owned by that techno: it fires
//   it, its house's.
// - ReturnWarhead.Damage= (0) its damage; ReturnWarhead.Chance= (0.0;
//   "25%" or 0.25) the chance, rolled once for the detonation, or for each
//   techno with ReturnWarhead.ApplyChancePerTarget= ([CombatDamage]'s,
//   no). Modelled: in steps of 1/10000 from the scenario's random numbers,
//   as Delta 2's critical hits.
// - ReturnWarhead.FullDetonation= (yes): the whole detonation through a
//   projectile of its own (Delta 4's Detonate_Full); no, or no projectile
//   made: the damage area and Phobos' warhead effects (Delta 3's
//   Detonate_At).
// - ReturnWarhead.AffectsTarget= (all; none, land, water, infantry,
//   units, buildings) and ReturnWarhead.AffectsHouse= (all; seen from the
//   firer's house) limit the technos that send one back; land and water,
//   when listed, the surface the techno is on (Delta 3's CanTarget= rule).
// - Not when the firer is gone (no techno, not on the map or dead), nor a
//   techno sending one back to itself. Modelled: returns inside returns
//   stop 8 deep (the page warns a warhead that returns itself can freeze
//   the game).

#include "library/delta6.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "platform/stricmp.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "types/warheadtypeclass.h"

#include <cstring>
#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

struct ReturnKeys
{
	WarheadTypeClass * Warhead = nullptr; // ReturnWarhead=
	int Damage = 0;                       // ReturnWarhead.Damage=
	double Chance = 0.0;                  // ReturnWarhead.Chance=
	int PerTarget = -1;                   // ReturnWarhead.ApplyChancePerTarget= (-1: [CombatDamage]'s)
	bool Full = true;                     // ReturnWarhead.FullDetonation=
	unsigned Targets = Delta2::AffectsAll; // ReturnWarhead.AffectsTarget=
	int Houses = Delta3::HousesAll;       // ReturnWarhead.AffectsHouse=
};

std::unordered_map<WarheadTypeClass const *, ReturnKeys> returns;
bool perTarget = false; // [CombatDamage] ReturnWarhead.ApplyChancePerTarget=
int depth = 0;

double Read_Share(INIClass * ini, char const * section, char const * key, double fallback)
{
	char value[64];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return fallback;
	}
	std::size_t length = std::strlen(value);
	while (length > 0 && (value[length - 1] == ' ' || value[length - 1] == '\t')) {
		value[--length] = '\0';
	}
	double const number = Delta_Number(value, nullptr);
	return length > 0 && value[length - 1] == '%' ? number / 100.0 : number;
}

bool Roll(double chance)
{
	return chance > 0.0 && ScenarioClass::Instance->Random.RandomRanged(0, 9999) < static_cast<int>(chance * 10000.0);
}

unsigned Kind_Of(TechnoClass const * techno)
{
	switch (techno->WhatAmI()) {
	case AbstractType::Infantry:
		return Delta2::AffectsInfantry;
	case AbstractType::Unit:
	case AbstractType::Aircraft:
		return Delta2::AffectsUnits;
	case AbstractType::Building:
		return Delta4::Target_Vehicle(techno) ? Delta2::AffectsUnits : Delta2::AffectsBuildings;
	default:
		return 0;
	}
}

unsigned Surface_Of(TechnoClass const * techno)
{
	CoordStruct at;
	techno->GetCoords(&at);
	CellClass const * const cell
		= MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(at.X / 256), static_cast<short>(at.Y / 256)});
	if (cell == nullptr) {
		return Delta2::AffectsLand;
	}
	bool const bridge = techno->OnBridge || (cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0;
	return !bridge && cell->Land == LandType::Water ? Delta2::AffectsWater : Delta2::AffectsLand;
}

bool Targets_Listed(unsigned targets, TechnoClass const * techno)
{
	unsigned const surfaces = Delta2::AffectsLand | Delta2::AffectsWater;
	if ((targets & Kind_Of(techno)) == 0) {
		return false;
	}
	return (targets & surfaces) == 0 || (targets & Surface_Of(techno)) != 0;
}

void Detonate_Return(WarheadTypeClass * warhead, int damage, bool full, TechnoClass * at, TechnoClass * from,
	HouseClass * house)
{
	CoordStruct where;
	at->GetCoords(&where);
	if (!full || !Delta4::Detonate_Full(warhead, damage, at, where, from, house)) {
		Delta3::Detonate_At(warhead, damage, where, from, house, at);
	}
}

ReturnKeys const * Keys_Of(WarheadTypeClass const * warhead)
{
	if (!In_Series() || warhead == nullptr) {
		return nullptr;
	}
	auto const found = returns.find(warhead);
	return found != returns.end() && found->second.Warhead != nullptr ? &found->second : nullptr;
}

} // namespace

void (*Return_Detonation)(WarheadTypeClass * warhead, int damage, bool full, TechnoClass * at, TechnoClass * from,
	HouseClass * house)
	= &Detonate_Return;

void Read_Return_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	perTarget = ini->ReadBool("CombatDamage", "ReturnWarhead.ApplyChancePerTarget", perTarget);
}

void Read_Return_Warhead(WarheadTypeClass * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	static char const * const names[] = {"ReturnWarhead", "ReturnWarhead.Damage", "ReturnWarhead.Chance",
		"ReturnWarhead.ApplyChancePerTarget", "ReturnWarhead.FullDetonation", "ReturnWarhead.AffectsTarget",
		"ReturnWarhead.AffectsHouse"};
	bool any = returns.count(warhead) != 0;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	ReturnKeys & keys = returns[warhead];
	char value[256];
	if (ini->ReadString(section, "ReturnWarhead", "", value, sizeof(value)) > 0) {
		keys.Warhead = Platform_Stricmp(value, "none") == 0 ? nullptr : WarheadTypeClass::FindOrAllocate(value);
	} else if (ini->Exists(section, "ReturnWarhead")) {
		keys.Warhead = nullptr;
	}
	keys.Damage = ini->ReadInteger(section, "ReturnWarhead.Damage", keys.Damage);
	keys.Chance = Read_Share(ini, section, "ReturnWarhead.Chance", keys.Chance);
	if (ini->Exists(section, "ReturnWarhead.ApplyChancePerTarget")) {
		keys.PerTarget = ini->ReadBool(section, "ReturnWarhead.ApplyChancePerTarget", false) ? 1 : 0;
	}
	keys.Full = ini->ReadBool(section, "ReturnWarhead.FullDetonation", keys.Full);
	if (ini->ReadString(section, "ReturnWarhead.AffectsTarget", "", value, sizeof(value)) > 0) {
		keys.Targets = Delta2::Read_Affects(value);
	}
	if (ini->ReadString(section, "ReturnWarhead.AffectsHouse", "", value, sizeof(value)) > 0) {
		int const mask = Delta3::House_Mask(value);
		if (mask >= 0) {
			keys.Houses = mask;
		}
	}
}

bool Returns(WarheadTypeClass const * warhead)
{
	ReturnKeys const * const keys = Keys_Of(warhead);
	return keys != nullptr && keys->Chance > 0.0 && depth < 8;
}

bool Return_Roll(WarheadTypeClass const * warhead)
{
	ReturnKeys const * const keys = Keys_Of(warhead);
	if (keys == nullptr) {
		return false;
	}
	bool const each = keys->PerTarget != -1 ? keys->PerTarget == 1 : perTarget;
	return each || Roll(keys->Chance);
}

bool Return_From(WarheadTypeClass const * warhead, TechnoClass * techno, TechnoClass * firer, bool rolled)
{
	ReturnKeys const * const keys = Keys_Of(warhead);
	if (keys == nullptr || !rolled || techno == nullptr || firer == nullptr || techno == firer || depth >= 8
		|| firer->Health <= 0 || !firer->IsAlive || firer->InLimbo) {
		return false;
	}
	if (!Targets_Listed(keys->Targets, techno)
		|| !Delta3::House_Affected(keys->Houses, firer->Owner, techno->Owner)) {
		return false;
	}
	bool const each = keys->PerTarget != -1 ? keys->PerTarget == 1 : perTarget;
	if (each && !Roll(keys->Chance)) {
		return false;
	}
	++depth;
	Return_Detonation(keys->Warhead, keys->Damage, keys->Full, firer, techno, techno->Owner);
	--depth;
	return true;
}

void Reset_Return()
{
	returns.clear();
	perTarget = false;
	depth = 0;
}

} // namespace Delta6
} // namespace Library
