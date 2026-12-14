#include "library/gamma6.h"

#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"
#include "types/warheadtypeclass.h"

// Not game functions: library Gamma 6, Ares 0.8's forest fires
// (new/forestfires: Tiberian Sun's, a tree needing [TerrainType]
// IsFlammable=yes; the rules as ModEnc's Sparky, Wood and
// TreeFlammability pages give Tiberian Sun's); gamma6.h.

namespace Library {
namespace Gamma6 {

bool Sets_Alight(TerrainClass const * tree, WarheadTypeClass const * warhead, int damage)
{
	return In_Series() && tree != nullptr && warhead != nullptr && tree->Type != nullptr && warhead->Sparky // +0x14A
		&& warhead->Wood && damage > 0 && tree->Type->IsFlammable; // +0x147; +0x2B2
}

void Sparked(TerrainClass * tree, WarheadTypeClass const * warhead, int damage)
{
	if (Sets_Alight(tree, warhead, damage)) {
		tree->Ignite(); // slot 94: wood, no ore, not burning or falling
	}
}

int Fire_Spread(TerrainClass const * tree, Randomizer & random, TerrainClass ** caught)
{
	if (!In_Series() || tree == nullptr || caught == nullptr || !tree->IsBurning) { // +0xCC
		return 0;
	}
	// One frame in a hundred the fire reaches out.
	if (random.RandomRanged(0, 99) != 0) {
		return 0;
	}
	double const chance = RulesClass::Instance->TreeFlammability; // +0x588
	CellStruct const centre{static_cast<short>(tree->Location.X / 256), static_cast<short>(tree->Location.Y / 256)};
	int count = 0;
	for (int dy = -1; dy <= 1; ++dy) {
		for (int dx = -1; dx <= 1; ++dx) {
			if (dx == 0 && dy == 0) {
				continue;
			}
			CellStruct const there{static_cast<short>(centre.X + dx), static_cast<short>(centre.Y + dy)};
			CellClass const * const cell = MapClass::Instance.GetCellAt(there);
			for (ObjectClass * object = cell != nullptr ? cell->FirstObject : nullptr; object != nullptr;
				 object = object->NextObject) {
				if (object->WhatAmI() != AbstractType::Terrain) {
					continue;
				}
				// Each a draw (one over 0x7FFFFFFE, as gamemd's own chances),
				// then as if a Sparky= warhead hit it.
				int const draw = random.RandomRanged(0, 0x7FFFFFFE);
				bool const hit = FPU::Chop_Multiply(static_cast<double>(draw), 4.656612877414201e-10) < chance;
				TerrainClass * const other = static_cast<TerrainClass *>(object);
				if (hit && count < Most_Caught && other->Type != nullptr && other->Type->IsFlammable && !other->IsBurning) {
					caught[count++] = other;
				}
			}
		}
	}
	return count;
}

void Burn_Trees()
{
	if (!In_Series()) {
		return;
	}
	Randomizer & random = ScenarioClass::Instance->Random;
	for (int i = 0; i < TerrainClass::Array.Count; ++i) {
		TerrainClass const * const tree = TerrainClass::Array.Items[i];
		if (tree == nullptr || !tree->IsBurning || tree->InLimbo) {
			continue;
		}
		TerrainClass * caught[Most_Caught];
		int const count = Fire_Spread(tree, random, caught);
		for (int n = 0; n < count; ++n) {
			caught[n]->Ignite();
		}
	}
}

} // namespace Gamma6
} // namespace Library
