// VERIFIES 0x426270
// VERIFIES 0x423930
// VERIFIES 0x483C10
// AnimClass's occupation mark (slot 60) and tumble frame (AnimExtras, slot
// 122), and CellClass::Save (wave 14b, lower range), on the wave 10a
// world.
//
// Expected values by hand from the disassembly. The occupation bit, the
// ground height and the bridge height are what the converted
// CellClass::OccupationBitOfPosition, MapClass::GetZPos and the global
// give (asked again as twins). The tumble's frame is BounceClass::Update
// (converted, separately verified): a copy of the anim's BounceClass,
// updated the same way, gives the status and the place the test expects;
// what the anim then does with them (the bounce animation, the damage to
// what stands in the cell, the end, the new place) is checked by hand.
#include "w12n_common.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "graphics/matrix3d.h"
#include "graphics/matrix3dmath.h"
#include "map/mapclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "tactical/tacticalclass.h"
#include "types/warheadtypeclass.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>

using namespace W12n;

namespace {

World * world = nullptr;

struct Tumbler : FakeAnim
{
	int GetOwningHouseIndex() const override { return House; }
	void SetLocation(CoordStruct const & coords) override
	{
		++Moves;
		LastMove = coords;
		AnimClass::SetLocation(coords);
	}
	int House = 3;
	int Moves = 0;
	CoordStruct LastMove{};
};

AnimTypeClass * NewType()
{
	return new AnimTypeClass; // never deleted
}

void TestMark()
{
	world->Reset();
	Tumbler anim;
	anim.Type = NewType();
	CellClass & cell = world->At(5, 5);
	cell.OccupationFlags = 0x1200;
	cell.AltOccupationFlags = 0x3400;
	cell.InfantryOwnerIndex = -1;
	cell.AltInfantryOwnerIndex = -1;

	// On the ground, the north-eastern quarter: the bit of that position in
	// the low byte, the anim's house as the infantry owner.
	CoordStruct const ground{5 * 256 + 128 + 80, 5 * 256 + 128 - 80, 0};
	int const bit = CellClass::OccupationBitOfPosition(ground);
	anim.AnimClass::MarkAllOccupationBits(ground);
	CheckIs("ground: the bit set, the upper bits kept", static_cast<long long>(cell.OccupationFlags),
		0x1200 | (1 << bit));
	Check("ground: owner 3; the bridge's flags untouched", cell.InfantryOwnerIndex == 3 && cell.AltOccupationFlags == 0x3400
		&& cell.AltInfantryOwnerIndex == -1);

	// High up, no bridge head: still the ground's flags.
	int const height = MapClass::Instance.GetZPos(ground) + Unsorted::BridgeHeight;
	CoordStruct high = ground;
	high.X = 5 * 256 + 128 - 80;
	high.Y = 5 * 256 + 128 + 80;
	high.Z = height;
	int const highBit = CellClass::OccupationBitOfPosition(high);
	cell.OccupationFlags = 0;
	anim.House = 4;
	anim.AnimClass::MarkAllOccupationBits(high);
	Check("high, no bridge head: the ground's flags", cell.OccupationFlags == (1u << highBit)
		&& cell.InfantryOwnerIndex == 4 && cell.AltOccupationFlags == 0x3400);

	// A bridge head and the bridge's height or more: the bridge's flags.
	cell.Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	cell.OccupationFlags = 0;
	anim.House = 5;
	anim.AnimClass::MarkAllOccupationBits(high);
	Check("on the bridge: its flags, its owner", cell.AltOccupationFlags == (0x3400u | (1u << highBit))
		&& cell.AltInfantryOwnerIndex == 5 && cell.OccupationFlags == 0 && cell.InfantryOwnerIndex == 4);
	// One lepton under it: the ground's.
	high.Z = height - 1;
	cell.AltOccupationFlags = 0;
	anim.House = 6;
	anim.AnimClass::MarkAllOccupationBits(high);
	Check("under the deck: the ground's", cell.OccupationFlags == (1u << highBit) && cell.InfantryOwnerIndex == 6
		&& cell.AltOccupationFlags == 0);
	// The centre: bit 0, ORed into what is there.
	CoordStruct const centre{5 * 256 + 128, 5 * 256 + 128, 0};
	CheckIs("the centre's bit is 0", CellClass::OccupationBitOfPosition(centre), 0);
	cell.OccupationFlags = 0x80;
	anim.AnimClass::MarkAllOccupationBits(centre);
	CheckIs("centre: bit 0 added", static_cast<long long>(cell.OccupationFlags), 0x81);
	cell.Flags = 0;
	cell.OccupationFlags = 0;
	cell.AltOccupationFlags = 0;
	anim.Type = nullptr;
}

// A tumble of the anim's: the parameters, the place and the speed.
void Tumble(BounceClass & bounce, float x, float y, float z, Vector3D<float> const & velocity, double gravity)
{
	bounce.Elasticity = 0.5;
	bounce.Gravity = gravity;
	bounce.MaxVelocity = 0.0;
	bounce.Coords = Vector3D<float>{x, y, z};
	bounce.Velocity = velocity;
	bounce.CurrentAngle = Quaternion(0.0f, 0.0f, 0.0f, 1.0f);
	bounce.AngularVelocity = Quaternion(0.0f, 0.0f, 0.0f, 1.0f);
}

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

void TestAnimExtras()
{
	world->Reset();
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	AnimTypeClass & type = *NewType();
	WarheadTypeClass warhead;
	type.Warhead = &warhead;
	type.Damage = 37.9;
	type.DamageRadius = 120;
	Tumbler anim;
	anim.Type = &type;
	anim.Location = CoordStruct{1000, 1100, 60};

	// In the air: no bounce: nothing hit, only the move.
	float const cx = 6 * 256 + 128;
	float const cy = 6 * 256 + 128;
	Tumble(anim.Bounce, cx, cy, 2000.0f, Vector3D<float>{8.0f, 0.0f, 0.0f}, 2.0);
	BounceClass twin = anim.Bounce;
	int const flying = twin.Update();
	CoordStruct flyingAt;
	twin.GetCoords(&flyingAt);
	CheckIs("air: the twin does not bounce", flying, BounceClass::StatusNone);
	CheckIs("air: answers the status", anim.AnimClass::AnimExtras(), flying);
	Check("air: moved to the tumble's place, not ended", anim.Moves == 1 && Same(anim.LastMove, flyingAt)
		&& Same(anim.Location, flyingAt) && anim.UnInits == 0 && AnimClass::Array.Count == anims);
	Check("air: the speed as the twin's (no meteor)", anim.Bounce.Velocity.Z == twin.Velocity.Z);

	// A meteor in the air: Gravity added back onto the Z speed, as a float.
	type.IsMeteor = true;
	Tumble(anim.Bounce, cx, cy, 2000.0f, Vector3D<float>{8.0f, 0.0f, -10.25f}, 0.125);
	twin = anim.Bounce;
	twin.Update();
	float const meteor = FPU::Chop_To_Float(FPU::Chop_Add(static_cast<double>(twin.Velocity.Z), 0.125));
	anim.AnimClass::AnimExtras();
	Check("meteor: the Z speed plus Gravity", anim.Bounce.Velocity.Z == meteor && meteor != twin.Velocity.Z);
	type.IsMeteor = false;

	// A bounce on the ground of cell (6, 6): the bounce animation where the
	// anim was, then everything in the cell within DamageRadius (the sum of
	// the X and Y distances) takes Ftol(Damage) of the warhead.
	AnimTypeClass & bounceType = *NewType();
	type.BounceAnim = &bounceType;
	FakeObject near(AbstractType::Unit);
	FakeObject edge(AbstractType::Unit);
	FakeObject far(AbstractType::Unit);
	CellClass & cell = world->At(6, 6);
	// The flat ground's ramp: the identity (start-up code fills the table
	// in the game, 0x754CB0).
	CoordStruct const centre{static_cast<int>(cx), static_cast<int>(cy), 0};
	int const slope = TacticalClass::Instance->GetSlopeIndexAt(&centre);
	Matrix3D const savedRamp = VoxelRampMatrix[slope];
	Matrix3D_MakeIdentity(&VoxelRampMatrix[slope]);
	cell.FirstObject = &near;
	near.NextObject = &edge;
	edge.NextObject = &far;
	far.NextObject = nullptr;
	Tumble(anim.Bounce, cx, cy, 20.0f, Vector3D<float>{0.0f, 0.0f, -60.0f}, 2.0);
	twin = anim.Bounce;
	int const bounced = twin.Update();
	CoordStruct landed;
	twin.GetCoords(&landed);
	near.Location = CoordStruct{landed.X + 30, landed.Y - 20, 500};
	edge.Location = CoordStruct{landed.X - 60, landed.Y + 60, 0};
	far.Location = CoordStruct{landed.X + 61, landed.Y + 60, 0};
	CoordStruct const was = anim.Location;
	CheckIs("ground: the twin bounces", bounced, BounceClass::StatusBounce);
	anim.Moves = 0;
	CheckIs("ground: answers the bounce", anim.AnimClass::AnimExtras(), bounced);
	Check("ground: one bounce animation", AnimClass::Array.Count == anims + 1);
	if (AnimClass::Array.Count == anims + 1) {
		AnimClass * const made = AnimClass::Array.Items[anims];
		AnimClass * const expected = GameNew<AnimClass>(&bounceType, was, 0, 1, 0x600u, 0, false);
		Check("ground: of BounceAnim, where the anim was (its own GetCoords)", made->Type == &bounceType
			&& expected != nullptr && Same(made->Location, expected->Location)
			&& made->LoopDelay == expected->LoopDelay && made->Animation.Value == expected->Animation.Value);
	}
	int const adjusted = TacticalClass::AdjustForZ(50);
	Check("ground: the near one: 37 of the warhead at AdjustForZ(50), no attacker", near.DamagesReceived == 1
		&& near.LastDamage == 37 && near.LastDamageDistance == adjusted && near.LastDamageWarhead == &warhead
		&& near.LastDamageAttacker == nullptr && !near.LastDamageIgnoredDefenses && !near.LastDamagePreventedEscape
		&& near.LastDamageHouse == nullptr);
	Check("ground: at 120 (the radius) hit too", edge.DamagesReceived == 1
		&& edge.LastDamageDistance == TacticalClass::AdjustForZ(120));
	Check("ground: at 121 missed", far.DamagesReceived == 0);
	Check("ground: moved, not ended", anim.Moves == 1 && Same(anim.Location, landed) && anim.UnInits == 0);

	// No BounceAnim: the damage alone.
	type.BounceAnim = nullptr;
	DropAnims(anims, destroyed);
	Tumble(anim.Bounce, cx, cy, 20.0f, Vector3D<float>{0.0f, 0.0f, -60.0f}, 2.0);
	anim.AnimClass::AnimExtras();
	Check("no BounceAnim: none made, the damage still done", AnimClass::Array.Count == anims
		&& near.DamagesReceived == 2 && edge.DamagesReceived == 2 && far.DamagesReceived == 0);
	cell.FirstObject = nullptr;
	VoxelRampMatrix[slope] = savedRamp;

	// Spent: the tumble ends (UnInit), and still moves.
	Tumble(anim.Bounce, cx, cy, 0.0f, Vector3D<float>{0.0f, 0.0f, 0.0f}, 0.0);
	twin = anim.Bounce;
	int const spent = twin.Update();
	CoordStruct rest;
	twin.GetCoords(&rest);
	CheckIs("spent: the twin is spent", spent, BounceClass::StatusImpact);
	anim.Moves = 0;
	CheckIs("spent: answers the impact", anim.AnimClass::AnimExtras(), spent);
	Check("spent: ended, then moved", anim.UnInits == 1 && anim.Moves == 1 && Same(anim.Location, rest));

	anim.Type = nullptr;
	DropAnims(anims, destroyed);
}

// A stream that records what is written and fails from the `failAt`-th
// write on (0 for never).
struct Recording : ByteStream
{
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		++Writes;
		if (FailAt != 0 && Writes >= FailAt) {
			return static_cast<long>(static_cast<int>(0x80030003u));
		}
		return ByteStream::Write(buffer, count, written);
	}
	int Writes = 0;
	int FailAt = 0;
};

void TestCellSave()
{
	CellClass & cell = world->At(3, 3);
	DynamicVectorClass<FoggedObjectClass *> * const saved = cell.FoggedObjects;

	// No fogged objects: the AbstractClass part alone.
	cell.FoggedObjects = nullptr;
	Recording plain;
	CheckIs("none: 0", cell.CellClass::Save(&plain, 1), 0);
	Check("none: the address and the 0x148-byte image", plain.Bytes.size() == 4 + 0x148 && plain.Writes == 2);

	// Three: the count, then each pointer's four bytes.
	DynamicVectorClass<FoggedObjectClass *> fogged;
	fogged.AddItem(reinterpret_cast<FoggedObjectClass *>(static_cast<std::uintptr_t>(0x1111)));
	fogged.AddItem(reinterpret_cast<FoggedObjectClass *>(static_cast<std::uintptr_t>(0x2222)));
	fogged.AddItem(reinterpret_cast<FoggedObjectClass *>(static_cast<std::uintptr_t>(0x3333)));
	cell.FoggedObjects = &fogged;
	Recording three;
	CheckIs("three: 0", cell.CellClass::Save(&three, 1), 0);
	std::size_t const base = 4 + 0x148;
	Check("three: the count and the three ids", three.Bytes.size() == base + 16 && three.Word(base) == 3
		&& three.Word(base + 4) == 0x1111 && three.Word(base + 8) == 0x2222 && three.Word(base + 12) == 0x3333);

	// The image failing: its answer, nothing more written.
	Recording image;
	image.FailAt = 2;
	CheckIs("image fails: its answer", static_cast<long long>(static_cast<unsigned>(cell.CellClass::Save(&image, 1))),
		0x80030003LL);
	CheckIs("image fails: nothing more", image.Writes, 2);

	// The count failing: its answer.
	Recording count;
	count.FailAt = 3;
	CheckIs("count fails: its answer", static_cast<long long>(static_cast<unsigned>(cell.CellClass::Save(&count, 1))),
		0x80030003LL);
	CheckIs("count fails: no ids", count.Writes, 3);

	// An id failing: the rest are skipped, and the answer is still 0.
	Recording id;
	id.FailAt = 5;
	CheckIs("second id fails: 0", cell.CellClass::Save(&id, 1), 0);
	Check("second id fails: the third not written", id.Writes == 5 && id.Bytes.size() == base + 8
		&& id.Word(base + 4) == 0x1111);

	// An empty list: the count 0 alone.
	fogged.Count = 0;
	Recording empty;
	CheckIs("empty list: 0", cell.CellClass::Save(&empty, 1), 0);
	Check("empty list: the count 0", empty.Bytes.size() == base + 4 && empty.Word(base) == 0);

	cell.FoggedObjects = saved;
}

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	TestMark();
	TestAnimExtras();
	TestCellSave();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
