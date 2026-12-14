// Library Delta 3 (Phobos 0.3 and 0.3.0.1): 0.3's fixes of the game's own
// behaviour (the Bugfixes page's list); delta3.h. Each holds from
// Delta_Series() 3 on.

#include "library/delta3.h"

#include "building/buildingclass.h"
#include "cell/cellclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "techno/technoclass.h"
#include "terraintype/terraintypeclass.h"
#include "types/objecttypeclass.h"
#include "types/technotypeclass.h"

namespace Library {
namespace Delta3 {

bool In_Series()
{
	return Delta_Series() >= 3;
}

CellStruct * Terrain_Foundation(int foundation, CellStruct * stock)
{
	// "0x0" is CCINIClass::ReadFoundation's 22nd name (21): its list is
	// the end alone.
	static CellStruct none[1] = {{0x7FFF, 0x7FFF}};
	return In_Series() && foundation == 21 ? none : stock;
}

bool Animated_Terrain(TerrainTypeClass const * type)
{
	return In_Series() && type != nullptr && type->IsAnimated;
}

bool Radar_Hidden_Terrain(CellClass const * cell)
{
	if (!In_Series()) {
		return false;
	}
	ObjectClass const * const tree = cell->FindObjectOfType(AbstractType::Terrain, false);
	ObjectTypeClass const * const type = tree != nullptr ? tree->GetType() : nullptr;
	return type != nullptr && type->RadarInvisible;
}

bool Preview_After_Map(INIClass & head)
{
	return In_Series() && head.GetSection("PreviewPack") == nullptr;
}

void After_Self_Heal(TechnoClass * techno, int before)
{
	if (!In_Series() || techno->WhatAmI() != AbstractType::Building) {
		return;
	}
	// The health before, asked the way the damage asks it (above
	// ConditionYellow is healthy).
	int const now = techno->Health;
	techno->Health = before;
	bool const was = !(techno->GetHealthPercentage() > RulesClass::Instance->ConditionYellow);
	techno->Health = now;
	bool const is = !(techno->GetHealthPercentage() > RulesClass::Instance->ConditionYellow);
	if (was && !is) {
		BuildingClass * const building = static_cast<BuildingClass *>(techno);
		building->ToggleDamagedAnims(false);
		building->NeedsRedraw = true;
	}
}

int Heal_Pip_Lift(TechnoClass const * techno)
{
	return In_Series() ? techno->GetTechnoType()->PixelSelectionBracketDelta : 0;
}

} // namespace Delta3
} // namespace Library
