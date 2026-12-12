// Animation and projectile slots (wave 13b, lower range).
// VERIFIES 0x4253B0 (AnimClass::Save)
// VERIFIES 0x425150 (AnimClass::PointerExpired)
// VERIFIES 0x425410 (AnimClass::ComputeCRC)
// VERIFIES 0x468000 (BulletClass::GetAnimFrame)
// VERIFIES 0x4684E0 (BulletClass::PointerExpired)
//
// Expected values by hand from the disassembly: the checksum is fed again
// here in the executable's order with the executable's widths; the frames
// are the facing table at 0x7F4890 read at (((raw >> 10) + 1) >> 1) & 31
// for the four compass points and one diagonal, where raw is
// (angle - pi/2) * -32768/pi (0 north, 0x4000 east, 0x8000 south, 0xC000
// west, 0x2000 north-east); each point lies a whole facing away from a
// boundary, so the table's rounding of atan does not show.
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "convert/colorscheme.h"
#include "display/displayclass.h"
#include "fakes.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "runtime/crc.h"
#include "types/weapontypeclass.h"

#include <cstdint>
#include <cstdio>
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

// Counts what a save writes.
struct CountingStream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void *, unsigned long, unsigned long * read) override
	{
		if (read != nullptr) {
			*read = 0;
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		if (Bytes == 0 && count >= 4) {
			unsigned char const * const b = static_cast<unsigned char const *>(buffer);
			First = static_cast<unsigned>(b[0]) | static_cast<unsigned>(b[1]) << 8
				| static_cast<unsigned>(b[2]) << 16 | static_cast<unsigned>(b[3]) << 24;
		}
		Bytes += count;
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	unsigned long Bytes = 0;
	unsigned First = 0;
};

// An object an animation follows: records being told the animation is gone
// (slot 24).
class Follower : public FakeObject
{
public:
	void AnimPointerExpired(AnimClass * anim) override
	{
		++Told;
		LastAnim = anim;
		FakeObject::AnimPointerExpired(anim);
	}
	int OPENYR_SYSTEM_CALL Fetch_ID() const override { return 0x1234; }
	int Told = 0;
	AnimClass * LastAnim = nullptr;
};

// A target with a place and a height.
class Thing : public AbstractClass
{
public:
	Thing(CoordStruct coords, bool inAir) : Coords(coords), InAir(inAir) {}
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
	CoordStruct * GetCoords(CoordStruct * out) const override
	{
		*out = Coords;
		return out;
	}
	bool IsInAir() const override { return InAir; }
	CoordStruct Coords;
	bool InAir;
};

void TestAnimSave()
{
	ColorScheme * const first = new ColorScheme;
	ColorScheme * const second = new ColorScheme;
	ColorScheme * const third = new ColorScheme;
	int const firstIndex = first->ArrayIndex - 1;
	int const thirdIndex = third->ArrayIndex - 1;
	// Stand-in palettes (never drawn with); taken out again before the
	// schemes go, since a scheme frees its own.
	LightConvertClass * const shared = reinterpret_cast<LightConvertClass *>(first);
	LightConvertClass * const lone = reinterpret_cast<LightConvertClass *>(second);
	first->LightConvert = shared;
	second->LightConvert = nullptr;
	third->LightConvert = shared;

	FakeAnim anim;
	CountingStream stream;
	anim.LightConvert = shared;
	anim.LightConvertIndex = 99;
	long const result = anim.AnimClass::Save(&stream, 1);
	Check("save: the last scheme with the palette is noted", anim.LightConvertIndex == thirdIndex && thirdIndex > firstIndex);
	Check("save: then the object's image (the pointer, 0x1C8 bytes)", result == 0 && stream.Bytes == 4 + 0x1C8
		&& stream.First == static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(static_cast<AbstractClass *>(&anim))));

	third->LightConvert = nullptr;
	anim.AnimClass::Save(&stream, 1);
	Check("save: the earlier one when the later is gone", anim.LightConvertIndex == firstIndex);
	anim.LightConvert = lone;
	anim.AnimClass::Save(&stream, 1);
	Check("save: a palette no scheme has is -1", anim.LightConvertIndex == -1);
	anim.LightConvert = nullptr;
	anim.LightConvertIndex = 7;
	anim.AnimClass::Save(&stream, 1);
	Check("save: no palette is -1 without a search (a scheme without one is not matched)", anim.LightConvertIndex == -1);

	first->LightConvert = nullptr;
	delete third;
	delete second;
	delete first;
}

void TestAnimPointerExpired()
{
	// The followed object goes.
	{
		Follower owner;
		FakeAnim anim;
		anim.OwnerObject = &owner;
		anim.LastLayer = Layer::Ground;
		LayerArray[static_cast<int>(Layer::Ground)].AddItem(&anim);
		anim.AnimClass::PointerExpired(&owner, false);
		Check("owner: told, forgotten, unable to continue", owner.Told == 1 && owner.LastAnim == &anim
			&& anim.OwnerObject == nullptr && anim.UnableToContinue);
		Check("owner: out of its layer, marked up once", anim.LastLayer == Layer::None
			&& LayerArray[static_cast<int>(Layer::Ground)].FindItemIndex(&anim) == -1 && anim.Marks == 1
			&& anim.LastMark == MarkType::Up && anim.UnInits == 0);
		LayerArray[static_cast<int>(Layer::Ground)].Clear();
	}

	// Something else goes: nothing changes.
	{
		Follower owner;
		Follower other;
		FakeAnim anim;
		anim.OwnerObject = &owner;
		anim.AnimClass::PointerExpired(&other, true);
		Check("another object: nothing", owner.Told == 0 && anim.OwnerObject == &owner && !anim.UnableToContinue
			&& anim.Marks == 0 && anim.UnInits == 0);
	}

	// The type goes.
	{
		AnimTypeClass type;
		FakeAnim anim;
		anim.Type = &type;
		anim.AnimClass::PointerExpired(&type, false);
		Check("type: forgotten, no UnInit", anim.Type == nullptr && anim.UnInits == 0);
	}

	// The bullet it belongs to goes: the animation ends.
	{
		TypedFakeBullet bullet;
		FakeAnim anim;
		anim.AttachedBullet = &bullet;
		anim.AnimClass::PointerExpired(&bullet, false);
		Check("bullet: forgotten, UnInit", anim.AttachedBullet == nullptr && anim.UnInits == 1);
	}

	// The house whose colours it wears goes: the animation ends too, and
	// the bullet (not the house) is forgotten.
	{
		HouseClass house;
		TypedFakeBullet bullet;
		FakeAnim anim;
		anim.Owner = &house;
		anim.AttachedBullet = &bullet;
		anim.AnimClass::PointerExpired(&house, false);
		Check("house: UnInit, the bullet cleared, the house kept (quirk)", anim.UnInits == 1 && anim.AttachedBullet == nullptr
			&& anim.Owner == &house);
		anim.Owner = nullptr;
	}
}

void TestAnimCRC()
{
	Follower owner;
	FakeAnim anim;
	anim.OwnerObject = &owner;
	anim.unknown_D0 = -1;
	anim.TintColor = 1000;
	anim.ZAdjust = 7;
	anim.YSortAdjust = -3;
	anim.LoopDelay = 12;
	anim.Accum = 1.5;
	anim.AnimFlags = 0x600;
	anim.HasExtras = true;
	anim.RemainingIterations = 0xC8;
	anim.UseCellLightConvert = true;
	anim.DeleteOnMapCleanup = false;
	anim.UnableToContinue = true;
	anim.SkipProcessOnce = true;
	anim.PowerOff = false;

	CRCEngine got;
	anim.AnimClass::ComputeCRC(got);

	CRCEngine expected;
	anim.ObjectClass::ComputeCRC(expected);
	expected(0x1234);
	expected(-1);
	expected(1000);
	expected(7);
	expected(-3);
	expected(12);
	expected(1.5);
	expected(0x600);
	expected(true);
	expected(0xC8); // a byte widened to an int, not a char
	expected(true);
	expected(false);
	expected(true);
	expected(true);
	expected(false);
	Check("crc: the object's, the owner's ID, then the fields", got() == expected());

	anim.OwnerObject = nullptr;
	CRCEngine alone;
	anim.AnimClass::ComputeCRC(alone);
	CRCEngine withoutOwner;
	anim.ObjectClass::ComputeCRC(withoutOwner);
	withoutOwner(-1);
	withoutOwner(1000);
	withoutOwner(7);
	withoutOwner(-3);
	withoutOwner(12);
	withoutOwner(1.5);
	withoutOwner(0x600);
	withoutOwner(true);
	withoutOwner(0xC8);
	withoutOwner(true);
	withoutOwner(false);
	withoutOwner(true);
	withoutOwner(true);
	withoutOwner(false);
	Check("crc: no owner, no ID", alone() == withoutOwner() && alone() != got());

	CRCEngine asChar;
	anim.ObjectClass::ComputeCRC(asChar);
	asChar(-1);
	asChar(1000);
	asChar(7);
	asChar(-3);
	asChar(12);
	asChar(1.5);
	asChar(0x600);
	asChar(true);
	asChar(static_cast<char>(0xC8));
	asChar(true);
	asChar(false);
	asChar(true);
	asChar(true);
	asChar(false);
	Check("crc: the iterations really go in as an int", alone() != asChar());
}

void TestBulletFrame()
{
	LentRules rules; // ~BulletTypeClass tells the rules
	BulletTypeClass type;
	TypedFakeBullet bullet;
	bullet.Type = &type;
	bullet.AnimFrame = 9;

	struct Case
	{
		char const * What;
		double X;
		double Y;
		int Frame;
	};
	Case const cases[] = {
		{"frame: east (raw 0x4000, index 8)", 30.0, 0.0, 20},
		{"frame: south (raw 0x8000, index 16)", 0.0, 30.0, 12},
		{"frame: west (raw 0xC000, index 24)", -30.0, 0.0, 4},
		{"frame: north (raw 0, index 0)", 0.0, -30.0, 28},
		{"frame: north-east (raw 0x2000, index 4)", 30.0, -30.0, 24},
		{"frame: standing still is atan2 0, east", 0.0, 0.0, 20},
	};
	for (Case const & c : cases) {
		bullet.Velocity = Vector3D<double>{c.X, c.Y, 5.0};
		Check(c.What, bullet.BulletClass::GetAnimFrame() == c.Frame);
	}

	type.NoRotate = true;
	bullet.Velocity = Vector3D<double>{30.0, 0.0, 0.0};
	Check("frame: no rotation, frame 0", bullet.BulletClass::GetAnimFrame() == 0);
	type.AnimLow = 2;
	Check("frame: AnimLow, the bullet's own frame", bullet.BulletClass::GetAnimFrame() == 9);
	type.NoRotate = false;
	type.AnimLow = 0;
	type.AnimHigh = 4;
	Check("frame: AnimHigh wins over the facing", bullet.BulletClass::GetAnimFrame() == 9);
}

void TestBulletPointerExpired()
{
	std::vector<CellClass *> cells(0x40000, nullptr);
	CellClass ** const oldItems = MapClass::Instance.Cells.Items;
	int const oldCapacity = MapClass::Instance.Cells.Capacity;
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
	CellClass cell;
	cell.MapCoords = CellStruct{3, 4};
	cells[4 * 0x200 + 3] = &cell;
	Unsorted::ScenarioInit = 0;

	LentRules rules; // ~BulletTypeClass tells the rules
	BulletTypeClass type;

	// Every field naming the object is cleared; the target on the ground
	// becomes its cell.
	{
		Thing ground(CoordStruct{0x380, 0x480, 0}, false);
		TypedFakeBullet bullet;
		bullet.Type = &type;
		bullet.Target = &ground;
		bullet.BulletClass::PointerExpired(&ground, false);
		Check("target on the ground: its cell", bullet.Target == &cell && bullet.Type == &type);
		Thing flying(CoordStruct{0x380, 0x480, 500}, true);
		bullet.Target = &flying;
		bullet.BulletClass::PointerExpired(&flying, false);
		Check("target in the air: dropped", bullet.Target == nullptr);
		Thing corner(CoordStruct{0x80, 0x80, 0}, false);
		bullet.Target = &corner;
		bullet.BulletClass::PointerExpired(&corner, false);
		Check("target in the zero cell: dropped", bullet.Target == nullptr);
	}
	{
		FakeTechno firer(AbstractType::Unit);
		TypedFakeBullet bullet;
		bullet.Type = &type;
		bullet.Owner = &firer;
		bullet.BulletClass::PointerExpired(&firer, false);
		Check("owner: forgotten", bullet.Owner == nullptr && bullet.Type == &type);
		bullet.BulletClass::PointerExpired(&type, false);
		Check("type: forgotten", bullet.Type == nullptr);
		// Never freed: a weapon type's destructor tells RulesClass, of which
		// the test has no instance.
		WeaponTypeClass * const weapon = new WeaponTypeClass;
		bullet.WeaponType = weapon;
		bullet.BulletClass::PointerExpired(weapon, false);
		Check("weapon: forgotten", bullet.WeaponType == nullptr);
		FakeAnim trail;
		bullet.NextAnim = &trail;
		bullet.BulletClass::PointerExpired(&trail, false);
		Check("next anim: forgotten", bullet.NextAnim == nullptr);
	}

	// A scalable bullet removed for good leaves the scalable list.
	{
		BulletTypeClass scalable;
		scalable.Scalable = true;
		TypedFakeBullet watcher;
		watcher.Type = &type;
		TypedFakeBullet a;
		TypedFakeBullet b;
		TypedFakeBullet plain;
		a.Type = &scalable;
		b.Type = &scalable;
		plain.Type = &type;
		BulletClass::ScalableBullets.Clear();
		BulletClass::ScalableBullets.AddItem(&a);
		BulletClass::ScalableBullets.AddItem(&b);
		BulletClass::ScalableBullets.AddItem(&plain); // listed by hand, to see it kept
		watcher.BulletClass::PointerExpired(&a, false);
		Check("scalable, not removed: stays listed", BulletClass::ScalableBullets.Count == 3);
		watcher.BulletClass::PointerExpired(&plain, true);
		Check("not scalable: stays listed", BulletClass::ScalableBullets.Count == 3);
		watcher.BulletClass::PointerExpired(&a, true);
		Check("scalable, removed: leaves, the rest moves down", BulletClass::ScalableBullets.Count == 2
			&& BulletClass::ScalableBullets.Items[0] == &b && BulletClass::ScalableBullets.Items[1] == &plain);
		watcher.BulletClass::PointerExpired(&a, true);
		Check("not listed: nothing", BulletClass::ScalableBullets.Count == 2);
		Thing loose(CoordStruct{0, 0, 0}, false);
		watcher.BulletClass::PointerExpired(&loose, true);
		Check("not a bullet: nothing", BulletClass::ScalableBullets.Count == 2);
		BulletClass::ScalableBullets.Clear();
	}

	MapClass::Instance.Cells.Items = oldItems;
	MapClass::Instance.Cells.Capacity = oldCapacity;
}

} // namespace

int main()
{
	TestAnimSave();
	TestAnimPointerExpired();
	TestAnimCRC();
	TestBulletFrame();
	TestBulletPointerExpired();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w13l_animbullet: all passed\n");
	return 0;
}
