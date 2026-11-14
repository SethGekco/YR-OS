// VERIFIES 0x422BE0 (AnimClass::GetCoords), 0x422BC0 (GetYSort), 0x424CB0
// (InWhichLayer), 0x425520 (GetType), 0x425630 (GetZ), 0x425510 (GetEnd),
// 0x4238D0 (GetFoundationData), 0x426580 (WhatAmI), 0x428E60
// (AnimTypeClass::GetArrayIndex), 0x468B90 (BulletClass::InWhichLayer),
// 0x46B280 (InitScalable), 0x46B5A0 (SetTarget), 0x466660
// (GetFoundationData), 0x46B550 (WhatAmI), 0x46B5B0 (GetType). Expected
// values worked out by hand from the pseudocode.
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "bullettype/bullettypeclass.h"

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
	// AnimClass
	{
		FakeAnim anim;
		AnimTypeClass type;
		type.ArrayIndex = 9;
		type.End = 31;
		type.Layer = Layer::Surface;
		Check("WhatAmI", anim.WhatAmI() == AbstractType::Anim);
		Check("GetType without one", anim.GetType() == nullptr);
		Check("InWhichLayer without a type is Air", anim.InWhichLayer() == Layer::Air);
		anim.Type = &type;
		Check("GetType", anim.GetType() == &type);
		Check("GetArrayIndex of the type", type.GetArrayIndex() == 9);
		Check("GetEnd", anim.GetEnd() == 31);
		Check("InWhichLayer is the type's", anim.InWhichLayer() == Layer::Surface);
		anim.Location = CoordStruct{10, 20, 30};
		CoordStruct coords;
		anim.GetCoords(&coords);
		Check("GetCoords free-standing", coords == CoordStruct{10, 20, 30});
		Check("GetZ free-standing", anim.GetZ() == 30);
		int const base = anim.ObjectClass::GetYSort();
		anim.YSortAdjust = -7;
		Check("GetYSort", anim.GetYSort() == base - 7);
		FakeObject owner;
		owner.Location = CoordStruct{100, 200, 300};
		anim.OwnerObject = &owner;
		anim.GetCoords(&coords);
		Check("GetCoords following an object adds its position", coords == CoordStruct{110, 220, 330});
		Check("GetZ following an object", anim.GetZ() == 330);
		Check("InWhichLayer following an object is Ground", anim.InWhichLayer() == Layer::Ground);
		CellStruct const * const data = anim.GetFoundationData(false);
		Check("GetFoundationData is the terminator", data[0].X == 0x7FFF && data[0].Y == 0x7FFF);
	}

	// BulletClass
	{
		LentRules rules; // ~BulletTypeClass tells the rules
		// Typed: `type` goes first and is forgotten; the bullet announcing
		// itself then reads a type.
		TypedFakeBullet bullet;
		BulletTypeClass type;
		bullet.Type = &type;
		Check("WhatAmI", bullet.WhatAmI() == AbstractType::Bullet);
		Check("GetType", bullet.GetType() == &type);
		Check("InWhichLayer is Air", bullet.InWhichLayer() == Layer::Air);
		type.Flat = true;
		Check("a Flat type flies in the Surface layer", bullet.InWhichLayer() == Layer::Surface);
		FakeTechno target(AbstractType::Unit);
		bullet.BulletClass::SetTarget(&target); // the fake's own SetTarget only records
		Check("SetTarget", bullet.Target == &target);
		CellStruct const * const data = bullet.GetFoundationData(false);
		Check("GetFoundationData is the terminator", data[0].X == 0x7FFF && data[0].Y == 0x7FFF);

		type.SpawnDelay = 10;
		BulletClass::ScalableBullets.Clear();
		FakeBullet flock[8];
		for (int i = 0; i < 8; ++i) {
			flock[i].Type = &type;
			flock[i].InitScalable();
		}
		Check("eight scalable bullets registered", BulletClass::ScalableBullets.Count == 8
			&& BulletClass::ScalableBullets.Items[7] == &flock[7]);
		Check("the delay grows by a third of those beyond five", type.ScaledSpawnDelay == 11);
		flock[0].InitScalable();
		flock[0].InitScalable();
		Check("ten: SpawnDelay + 1", type.ScaledSpawnDelay == 11);
		flock[0].InitScalable();
		Check("eleven: SpawnDelay + 2", type.ScaledSpawnDelay == 12);
		BulletClass::ScalableBullets.Clear();
		flock[1].InitScalable();
		Check("one: no extra", type.ScaledSpawnDelay == 10);
		BulletClass::ScalableBullets.Clear();
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
