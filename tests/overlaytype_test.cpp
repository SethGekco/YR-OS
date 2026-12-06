// VERIFIES 0x5FEF00 (OverlayTypeClass::WhatAmI), VERIFIES 0x5FE4C0
// (GetFoundationData), VERIFIES 0x5FDF50 (OverlayClass::WhatAmI),
// VERIFIES 0x5FDD20 (OverlayClass::GetTiberiumType)
// and VERIFIES 0x4CC6D0
// (TrajectoryHelper::IsWallHit). Expected values worked out by hand from
// the pseudocode.
#include "fakes.h"

#include "cell/cellclass.h"
#include "overlay/overlayclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "trajectory/trajectoryhelper.h"
#include "types/tiberiumclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	static RulesClass rules;
	RulesClass::Instance = &rules;

	// Six overlay types: a wall, then four ore images and slopes, then a
	// stray ore nobody claims.
	OverlayTypeClass types[6];
	for (int i = 0; i < 6; ++i) {
		types[i].ArrayIndex = i;
		OverlayTypeClass::Array.AddItem(&types[i]);
	}
	types[0].Wall = true;
	for (int i = 1; i < 6; ++i) {
		types[i].Tiberium = true;
	}
	Check("kind", types[0].WhatAmI() == AbstractType::OverlayType);
	CellStruct const * data = types[0].GetFoundationData(false);
	Check("one cell and the terminator", data[0].X == 0 && data[0].Y == 0 && data[1].X == 0x7FFF && data[1].Y == 0x7FFF);
	Check("the array pair follows the vector", OverlayTypeClass::ArrayItems == OverlayTypeClass::Array.Items && OverlayTypeClass::ArrayCount == 6);

	// GetTiberiumType.
	TiberiumClass ore;
	ore.ArrayIndex = 3;
	ore.Image = &types[1];
	ore.NumImages = 2;
	ore.NumSlopes = 2;
	TiberiumClass * ores[1] = {&ore};
	TiberiumClass::Array.Items = ores;
	TiberiumClass::Array.Count = 1;
	Check("no overlay: -1", OverlayClass::GetTiberiumType(-1) == -1);
	Check("a wall: -1", OverlayClass::GetTiberiumType(0) == -1);
	Check("the ore's images", OverlayClass::GetTiberiumType(1) == 3 && OverlayClass::GetTiberiumType(2) == 3);
	Check("the ore's slopes", OverlayClass::GetTiberiumType(3) == 3 && OverlayClass::GetTiberiumType(4) == 3);
	Check("tiberium nobody claims: 0", OverlayClass::GetTiberiumType(5) == 0);
	TiberiumClass::Array.Items = nullptr;
	TiberiumClass::Array.Count = 0;

	// IsWallHit.
	HouseClass owner;
	owner.ArrayIndex = 0;
	HouseClass shooter;
	shooter.ArrayIndex = 1;
	HouseClass * houses[2] = {&owner, &shooter};
	HouseClass::ArrayItems = houses;
	CellClass source;
	CellClass mid;
	CellClass target;
	mid.OverlayTypeIndex = 0;
	mid.WallOwnerIndex = 0;
	rules.AlliedWallTransparency = false;
	Check("a wall in the way", TrajectoryHelper::IsWallHit(&source, &mid, &target, &shooter));
	Check("the target cell itself does not count", !TrajectoryHelper::IsWallHit(&source, &mid, &mid, &shooter));
	source.Level = 2;
	Check("shooting down over it", !TrajectoryHelper::IsWallHit(&source, &mid, &target, &shooter));
	target.Level = 2;
	Check("level with it", TrajectoryHelper::IsWallHit(&source, &mid, &target, &shooter));
	mid.OverlayTypeIndex = 1;
	Check("ore is no wall", !TrajectoryHelper::IsWallHit(&source, &mid, &target, &shooter));
	mid.OverlayTypeIndex = -1;
	Check("no overlay", !TrajectoryHelper::IsWallHit(&source, &mid, &target, &shooter));
	mid.OverlayTypeIndex = 0;
	rules.AlliedWallTransparency = true;
	owner.Allies = 1u << 1;
	Check("an ally's wall is transparent", !TrajectoryHelper::IsWallHit(&source, &mid, &target, &shooter));
	owner.Allies = 0;
	Check("an enemy's is not", TrajectoryHelper::IsWallHit(&source, &mid, &target, &shooter));
	Check("one's own is", !TrajectoryHelper::IsWallHit(&source, &mid, &target, &owner));
	mid.WallOwnerIndex = -1;
	Check("no owner: a hit", TrajectoryHelper::IsWallHit(&source, &mid, &target, &shooter));
	mid.WallOwnerIndex = 0;
	houses[0] = nullptr;
	Check("a dead owner: a hit", TrajectoryHelper::IsWallHit(&source, &mid, &target, &shooter));
	HouseClass::ArrayItems = nullptr;

	Concrete<OverlayClass> overlay;
	Check("OverlayClass kind", overlay.WhatAmI() == AbstractType::Overlay && static_cast<int>(AbstractType::Overlay) == 20);

	OverlayTypeClass::Array.Clear();
	// The rules stay installed: the types still go when main returns, and
	// their destructors tell the rules (0x5FEF30).
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
