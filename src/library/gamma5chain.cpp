#include "library/gamma5.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "types/tiberiumclass.h"
#include "types/warheadtypeclass.h"

#include <climits>
#include <unordered_map>

// Not game functions: library Gamma 5, Ares 0.5; Tiberium chain reactions
// and the overlay explosion threshold (new/tiberium/chainreactions;
// gamma5.h).

namespace Library {
namespace Gamma5 {

namespace {

// A [Tiberium] section's ExplosionWarhead= ([CombatDamage] C4Warhead),
// ExplosionDamage= ([CombatDamage] TiberiumExplosionDamage) and
// Debris.Chance= (33), each "not given" until read.
struct ChainKeys
{
	bool WarheadGiven = false;
	WarheadTypeClass * Warhead = nullptr;
	int Damage = INT_MIN;
	int DebrisChance = -1;
};

std::unordered_map<TiberiumClass const *, ChainKeys> Chains;
int ExplodeThreshold = 0; // [General] OverlayExplodeThreshold

ChainKeys const * Chain_Of(TiberiumClass const * ore)
{
	auto const found = Chains.find(ore);
	return found != Chains.end() ? &found->second : nullptr;
}

bool Given(INIClass * ini, char const * section, char const * key)
{
	char value[0x40];
	return ini->ReadString(section, key, "", value, sizeof(value)) > 0;
}

// The cell's centre on the ground.
CoordStruct Centre_Of(CellClass const * cell)
{
	CoordStruct centre;
	cell->GetCenterCoords(&centre);
	return centre;
}

AnimTypeClass * Inviso()
{
	for (int i = 0; i < AnimTypeClass::Array.Count; ++i) {
		AnimTypeClass * const type = AnimTypeClass::Array.Items[i];
		if (type != nullptr && Platform_Stricmp(type->ID, "INVISO") == 0) {
			return type;
		}
	}
	return nullptr;
}

} // namespace

void Read_Chain_Keys(TiberiumClass const * ore, INIClass * ini)
{
	if (!In_Series() || ore == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Chains.erase(ore);
	}
	char const * const section = ore->ID;
	bool const warhead = Given(ini, section, "ExplosionWarhead");
	bool const damage = Given(ini, section, "ExplosionDamage");
	bool const debris = Given(ini, section, "Debris.Chance");
	if (!warhead && !damage && !debris) {
		return;
	}
	ChainKeys & keys = Chains[ore];
	if (warhead) {
		char name[0x40];
		ini->ReadString(section, "ExplosionWarhead", "", name, sizeof(name));
		keys.WarheadGiven = true;
		keys.Warhead = Platform_Stricmp(name, "none") == 0 ? nullptr : WarheadTypeClass::FindOrAllocate(name);
	}
	keys.Damage = ini->ReadInteger(section, "ExplosionDamage", keys.Damage);
	keys.DebrisChance = ini->ReadInteger(section, "Debris.Chance", keys.DebrisChance);
}

void Read_Chain_General(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		ExplodeThreshold = 0;
	}
	ExplodeThreshold = ini->ReadInteger("General", "OverlayExplodeThreshold", ExplodeThreshold);
}

WarheadTypeClass * Explosion_Warhead(TiberiumClass const * ore)
{
	ChainKeys const * const keys = In_Series() ? Chain_Of(ore) : nullptr;
	return keys != nullptr && keys->WarheadGiven ? keys->Warhead : RulesClass::Instance->C4Warhead;
}

int Explosion_Damage(TiberiumClass const * ore)
{
	ChainKeys const * const keys = In_Series() ? Chain_Of(ore) : nullptr;
	return keys != nullptr && keys->Damage != INT_MIN ? keys->Damage : RulesClass::Instance->TiberiumExplosionDamage;
}

int Debris_Chance(TiberiumClass const * ore)
{
	ChainKeys const * const keys = Chain_Of(ore);
	return keys != nullptr && keys->DebrisChance >= 0 ? keys->DebrisChance : 33;
}

bool Debris_Rolls(TiberiumClass const * ore)
{
	return ScenarioClass::Instance->Random.RandomRanged(0, 99) < Debris_Chance(ore);
}

bool Overlay_Explodes(int damage)
{
	return !In_Series() || damage > ExplodeThreshold;
}

void Chain_Reaction(CellClass * cell)
{
	if (!In_Series() || cell == nullptr || cell->OverlayTypeIndex < 0
		|| cell->OverlayTypeIndex >= OverlayTypeClass::Array.Count
		|| !OverlayTypeClass::Array.Items[cell->OverlayTypeIndex]->ChainReaction) {
		return;
	}
	int const index = cell->GetContainedTiberiumIndex();
	if (index < 0 || index >= TiberiumClass::Array.Count) {
		return;
	}
	TiberiumClass const * const ore = TiberiumClass::Array.Items[index];
	Randomizer & random = ScenarioClass::Instance->Random;
	// The stage counted from 1: above 1, and then by five percent a stage.
	int const stage = static_cast<int>(cell->OverlayData) + 1;
	if (stage <= 1 || random.RandomRanged(0, 99) >= stage * 5) {
		return;
	}
	// Halved: the stages taken go off at the ore's Power each.
	int const taken = cell->ReduceTiberium(stage - stage / 2);
	CoordStruct const centre = Centre_Of(cell);
	WarheadTypeClass * const warhead = Explosion_Warhead(ore);
	if (warhead != nullptr && warhead->AnimList.Count > 0) {
		// Of the warhead's explosions the stronger for more ore and Power,
		// at most the sixth.
		int pick = (stage / 2) * ore->Power * 4 / 25;
		if (pick > 5) {
			pick = 5;
		}
		if (pick > warhead->AnimList.Count - 1) {
			pick = warhead->AnimList.Count - 1;
		}
		if (pick < 0) {
			pick = 0;
		}
		GameNew<AnimClass>(warhead->AnimList.Items[pick], centre, 0, 1, 0x600u, 0, false);
	}
	int const damage = taken * ore->Power;
	if (warhead != nullptr && damage > 0) {
		MapClass::DamageArea(centre, damage, nullptr, warhead, false, nullptr);
	}
	// Each neighbour with ore past its second stage: by 80 percent an
	// INVISO animation 15 to 120 frames later (a TiberiumChainReaction=yes
	// one carries it on there).
	AnimTypeClass * const inviso = Inviso();
	if (inviso == nullptr) {
		return;
	}
	for (int i = 0; i < 8; ++i) {
		CellStruct const & step = Unsorted::AdjacentCell[i];
		CellStruct const next{static_cast<short>(cell->MapCoords.X + step.X), static_cast<short>(cell->MapCoords.Y + step.Y)};
		if (!MapClass::Instance.CoordinatesLegal(next)) {
			continue;
		}
		CellClass * const neighbour = MapClass::Instance.GetCellAt(next);
		if (neighbour->GetContainedTiberiumIndex() == -1 || static_cast<int>(neighbour->OverlayData) + 1 <= 2) {
			continue;
		}
		if (random.RandomRanged(0, 99) < 80) {
			int const delay = random.RandomRanged(15, 120);
			GameNew<AnimClass>(inviso, Centre_Of(neighbour), delay, 1, 0x600u, 0, false);
		}
	}
}

void Reset_Chain()
{
	Chains.clear();
	ExplodeThreshold = 0;
}

} // namespace Gamma5
} // namespace Library
