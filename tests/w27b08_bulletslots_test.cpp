// BulletClass's small slots and members and a run of WhatAmI slots (wave
// 27b, batch 08). Expected values by hand from the disassembly:
// - GetFoundationData (0x466660, `ret 4`): a function-local static at
//   0x89DDF4 set to the terminator {0x7FFF, 0x7FFF} on the first call
//   (guard bit 1 of 0x89DE10, atexit 0x4666B0) and its address answered;
//   the argument is not read.
// - InWhichLayer (0x468B90): the type's byte +0x2F7 (Flat): `neg; sbb;
//   and al, 0xFE; add 3`, so 1 (Layer::Surface) when set, 3 (Layer::Air)
//   when clear.
// - InitScalable (0x46B280): ScalableBullets.AddItem in line (a full list
//   grows by CapacityIncrement through slot 2 unless its storage is not
//   its own with a capacity, or the increment is not positive; the bullet
//   is then not added; no check for one already listed), then the type's
//   SetScaledSpawnDelay (0x46C840) with SpawnDelay (+0x2E4) plus
//   max(Count - 5, 0) / 3 (signed division by the 0x55555556 multiply).
// - WhatAmI, `mov eax, N; ret`: BulletClass 8 (0x46B550), BulletTypeClass
//   9 (0x46C850), CampaignClass 10 (0x46D080), CaptureManagerClass 0x42
//   (0x4729B0).
// - SetTarget (0x46B5A0, slot 123): the argument into +0x10C (Target);
//   GetType (0x46B5B0, slot 34): +0xAC (Type).
#include "fakes.h"
#include "w12a_typerules.h"

#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "campaign/campaignclass.h"
#include "capture/capturemanagerclass.h"
#include "rules/rulesclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestFoundation()
{
	TypedFakeBullet bullet;
	CellStruct * const first = bullet.BulletClass::GetFoundationData(false);
	CellStruct * const second = bullet.BulletClass::GetFoundationData(true);
	Check("foundation: the terminator", first != nullptr && first->X == 0x7FFF && first->Y == 0x7FFF);
	Check("foundation: one static whatever the argument", first == second);
	// Through the vtable, and from another bullet: the same static.
	TypedFakeBullet other;
	ObjectClass & object = other;
	Check("foundation: the slot answers the same", object.GetFoundationData(true) == first);
}

void TestLayer()
{
	LentRules rules; // ~BulletTypeClass tells the rules
	BulletTypeClass type;
	TypedFakeBullet bullet;
	bullet.Type = &type;
	type.Flat = false;
	Check("layer: not flat, Air (3)", static_cast<int>(bullet.BulletClass::InWhichLayer()) == 3);
	type.Flat = true;
	Check("layer: flat, Surface (1)", static_cast<int>(bullet.BulletClass::InWhichLayer()) == 1);
	ObjectClass & object = bullet;
	Check("layer: through the slot", static_cast<int>(object.InWhichLayer()) == 1);
	bullet.Type = nullptr;
}

void TestScalable()
{
	LentRules rules;
	BulletTypeClass type;
	type.SpawnDelay = 7;
	type.ScaledSpawnDelay = -100;
	DynamicVectorClass<BulletClass *> & list = BulletClass::ScalableBullets;
	list.Clear();
	list.Count = 0;
	list.CapacityIncrement = 10;
	std::vector<TypedFakeBullet> bullets(14);
	for (TypedFakeBullet & bullet : bullets) {
		bullet.Type = &type;
	}

	// Count after each add -> SpawnDelay + max(Count - 5, 0) / 3.
	int const expected[14] = {7, 7, 7, 7, 7, 7, 7, 8, 8, 8, 9, 9, 9, 10};
	for (int i = 0; i < 14; ++i) {
		bullets[i].BulletClass::InitScalable();
		char what[96];
		std::snprintf(what, sizeof what, "scalable: bullet %d listed, delay %d", i, expected[i]);
		Check(what, list.Count == i + 1 && list.Items[i] == &bullets[i] && type.ScaledSpawnDelay == expected[i]);
	}
	Check("scalable: grown by the increment", list.Capacity == 20 && list.IsAllocated);

	// No check for one already listed.
	bullets[0].BulletClass::InitScalable();
	Check("scalable: a second listing", list.Count == 15 && list.Items[14] == &bullets[0] && type.ScaledSpawnDelay == 10);

	// Full, and the increment not positive: not added, the delay still set
	// from the count.
	list.Clear();
	list.Count = 0;
	list.SetCapacity(8, nullptr);
	for (int i = 0; i < 8; ++i) {
		list.AddItem(&bullets[i]);
	}
	list.CapacityIncrement = 0;
	type.ScaledSpawnDelay = -100;
	bullets[9].BulletClass::InitScalable();
	Check("scalable: full, no increment, not added", list.Count == 8 && list.Capacity == 8 && type.ScaledSpawnDelay == 8);
	list.CapacityIncrement = -3;
	type.ScaledSpawnDelay = -100;
	bullets[9].BulletClass::InitScalable();
	Check("scalable: full, negative increment, not added", list.Count == 8 && list.Capacity == 8 && type.ScaledSpawnDelay == 8);

	// Full storage the list does not own: not added, even with an increment.
	BulletClass * storage[6] = {};
	list.Clear();
	list.Count = 0;
	list.SetCapacity(6, storage);
	list.CapacityIncrement = 10;
	for (int i = 0; i < 6; ++i) {
		list.AddItem(&bullets[i]);
	}
	type.ScaledSpawnDelay = -100;
	bullets[9].BulletClass::InitScalable();
	Check("scalable: caller's storage full, not added", list.Count == 6 && list.Capacity == 6 && !list.IsAllocated
		&& list.Items == storage && type.ScaledSpawnDelay == 7);
	// Room left in the caller's storage: added there.
	list.Count = 5;
	bullets[9].BulletClass::InitScalable();
	Check("scalable: caller's storage with room", list.Count == 6 && storage[5] == &bullets[9] && type.ScaledSpawnDelay == 7);

	// Empty and no storage at all (capacity 0, not owned): grows.
	list.Clear();
	list.Items = nullptr;
	list.Capacity = 0;
	list.IsAllocated = false;
	list.Count = 0;
	list.CapacityIncrement = 4;
	bullets[3].BulletClass::InitScalable();
	Check("scalable: no storage yet, grows", list.Count == 1 && list.Capacity == 4 && list.IsAllocated
		&& list.Items[0] == &bullets[3]);

	list.Clear();
	list.Count = 0;
	list.CapacityIncrement = 10;
	for (TypedFakeBullet & bullet : bullets) {
		bullet.Type = nullptr;
	}
}

void TestWhatAmI()
{
	LentRules rules;
	TypedFakeBullet bullet;
	BulletTypeClass bulletType;
	CampaignClass campaign;
	CaptureManagerClass capture;
	struct Row
	{
		char const * Name;
		AbstractClass const * Object;
		int Expected;
		AbstractType Qualified;
	};
	Row const rows[] = {
		{"BulletClass", &bullet, 8, bullet.BulletClass::WhatAmI()},
		{"BulletTypeClass", &bulletType, 9, bulletType.BulletTypeClass::WhatAmI()},
		{"CampaignClass", &campaign, 10, campaign.CampaignClass::WhatAmI()},
		{"CaptureManagerClass", &capture, 0x42, capture.CaptureManagerClass::WhatAmI()},
	};
	for (Row const & row : rows) {
		char what[96];
		std::snprintf(what, sizeof what, "WhatAmI of %s is 0x%X", row.Name, row.Expected);
		Check(what, static_cast<int>(row.Object->WhatAmI()) == row.Expected
			&& static_cast<int>(row.Qualified) == row.Expected);
	}
}

void TestTargetAndType()
{
	LentRules rules;
	BulletTypeClass type;
	TypedFakeBullet bullet;
	bullet.Type = &type;
	TypedFakeBullet target;
	AbstractClass * const old = bullet.Target;
	std::vector<unsigned char> before(sizeof(TypedFakeBullet));
	std::memcpy(before.data(), static_cast<void const *>(&bullet), before.size());
	bullet.BulletClass::SetTarget(&target);
	Check("target: stored", bullet.Target == &target);
	bullet.Target = old;
	Check("target: nothing else written", std::memcmp(before.data(), static_cast<void const *>(&bullet), before.size()) == 0);
	BulletClass & slots = bullet;
	slots.SetTarget(nullptr);
	Check("target: cleared through the slot", bullet.Target == nullptr);
	Check("type: the bullet's type", bullet.BulletClass::GetType() == &type);
	ObjectClass & object = bullet;
	Check("type: through the slot", object.GetType() == &type);
	bullet.Type = nullptr;
	Check("type: none", bullet.BulletClass::GetType() == nullptr);
}

} // namespace

int main()
{
	RulesToTheEnd();
	// VERIFIES 0x466660
	TestFoundation();
	// VERIFIES 0x468B90
	TestLayer();
	// VERIFIES 0x46B280
	TestScalable();
	// VERIFIES 0x46B550
	// VERIFIES 0x46C850
	// VERIFIES 0x46D080
	// VERIFIES 0x4729B0
	TestWhatAmI();
	// VERIFIES 0x46B5A0
	// VERIFIES 0x46B5B0
	TestTargetAndType();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
