// VERIFIES 0x445E50
// VERIFIES 0x44D7D0
// VERIFIES 0x43ED40
// Expected values by hand from the disassembly: where a building points
// (BuildingClass::TurretFacing, slot 170), the facing it reports
// (GetRealFacing, slot 194) and the direction it fires in (FireAngleTo,
// slot 314). The directions are the ones whose arithmetic is exact
// (Math::atan2 of a target due east is 0, due north and south the float
// half pi): less pi / 2, times the constant at 0x7E2818, truncated, east
// is 16383.5 -> 0x3FFF, north -0.0005 -> 0, south 32767.0005 -> 0x7FFF
// (worked out with Python's fractions). A 1 x 1 building's centre is its
// Location; the building stands at X 0xFF80 so that its X's high half is
// 0 and a target 256 leptons east has 1 there.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "tactical/tacticalclass.h"

#include <cstdio>

using namespace W10a;

namespace {

World * world = nullptr;

DirStruct Dir(unsigned short raw, unsigned short padding = 0)
{
	return DirStruct{raw, padding};
}

void TestFacing()
{
	world->Reset();
	Matrix3D const savedMatrix = world->Tactical.IsoTransformMatrix;

	BuildingTypeClass * const type = new BuildingTypeClass();
	type->Strength = 100;
	FakeBuilding * const building = new FakeBuilding();
	building->Type = type;
	building->Location = CoordStruct{0xFF80, 0x480, 0};
	building->PrimaryFacing.SetCurrent(Dir(0x1234));

	FakeTechno east(AbstractType::Unit);
	east.Location = CoordStruct{0x10080, 0x480, 0};
	FakeTechno north(AbstractType::Unit);
	north.Location = CoordStruct{0xFF80, 0x380, 0};
	FakeTechno south(AbstractType::Unit);
	south.Location = CoordStruct{0xFF80, 0x580, 0};

	DirStruct got{0, 0};

	// TurretFacing: without a target, the facing.
	building->TurretFacing(&got);
	Check("turret facing: no target: the facing", got.Raw == 0x1234);
	// Without a turret, toward the target from the centre; the high word
	// is the building's X's high half.
	building->Target = &east;
	got = Dir(0, 0xBEEF);
	building->TurretFacing(&got);
	Check("turret facing: east", got.Raw == 0x3FFF && got.Padding == 0);
	building->Target = &north;
	building->TurretFacing(&got);
	Check("turret facing: north", got.Raw == 0);
	building->Target = &south;
	building->TurretFacing(&got);
	Check("turret facing: south", got.Raw == 0x7FFF);
	// With a turret: the facing even with a target.
	type->Turret = true;
	building->TurretFacing(&got);
	Check("turret facing: a turret: the facing", got.Raw == 0x1234);
	type->Turret = false;

	// GetRealFacing without a target: rounded to 1/256 of a turn, the
	// padding kept.
	building->Target = nullptr;
	got = Dir(0, 0xBEEF);
	building->GetRealFacing(&got);
	Check("real facing: no target: 0x1234 rounds down to 0x1200", got.Raw == 0x1200 && got.Padding == 0xBEEF);
	building->PrimaryFacing.SetCurrent(Dir(0x12C0));
	building->GetRealFacing(&got);
	Check("real facing: no target: 0x12C0 rounds up to 0x1300", got.Raw == 0x1300);
	building->PrimaryFacing.SetCurrent(Dir(0xFFC0));
	building->GetRealFacing(&got);
	Check("real facing: no target: 0xFFC0 wraps to 0", got.Raw == 0);
	// With a target and a turret that is not a voxel: rounded to 1/32.
	building->Target = &east;
	type->Turret = true;
	building->PrimaryFacing.SetCurrent(Dir(0x1234));
	got = Dir(0, 0xBEEF);
	building->GetRealFacing(&got);
	Check("real facing: turret: 0x1234 rounds to 0x1000", got.Raw == 0x1000 && got.Padding == 0xBEEF);
	building->PrimaryFacing.SetCurrent(Dir(0x1600));
	building->GetRealFacing(&got);
	Check("real facing: turret: 0x1600 rounds to 0x1800", got.Raw == 0x1800);
	building->PrimaryFacing.SetCurrent(Dir(0xFE00));
	building->GetRealFacing(&got);
	Check("real facing: turret: 0xFE00 wraps to 0", got.Raw == 0);
	// A voxel turret, or none: the firing direction (slot 314), whose
	// high word is the target's X's high half.
	type->TurretAnimIsVoxel = true;
	got = Dir(0, 0xBEEF);
	building->GetRealFacing(&got);
	Check("real facing: voxel turret: the firing direction", got.Raw == 0x3FFF && got.Padding == 1);
	type->TurretAnimIsVoxel = false;
	type->Turret = false;
	building->Target = &south;
	building->GetRealFacing(&got);
	Check("real facing: no turret: the firing direction", got.Raw == 0x7FFF && got.Padding == 0);

	// FireAngleTo: without offsets from the centre.
	building->FireAngleTo(&got, &east);
	Check("fire angle: no offset: east", got.Raw == 0x3FFF && got.Padding == 1);
	building->FireAngleTo(&got, &north);
	Check("fire angle: no offset: north", got.Raw == 0 && got.Padding == 0);
	// The fire offset through the view's matrix (Y doubled here): (0,
	// -128) pixels is 256 leptons north, so the unit at the centre's
	// north-east is due east of the firing point.
	Matrix3D & matrix = world->Tactical.IsoTransformMatrix;
	matrix = Matrix3D{};
	matrix.row[0][0] = 1.0f;
	matrix.row[1][1] = 2.0f;
	matrix.row[2][2] = 1.0f;
	FakeTechno northEast(AbstractType::Unit);
	northEast.Location = CoordStruct{0x10080, 0x380, 0};
	type->PrimaryFirePixelOffset = Point2D{0, -128};
	building->FireAngleTo(&got, &northEast);
	Check("fire angle: the fire offset", got.Raw == 0x3FFF && got.Padding == 1);
	building->FireAngleTo(&got, &east);
	Check("fire angle: the fire offset: the target south-east of it", got.Raw != 0x3FFF);
	// Without a fire offset the turret animation's position.
	type->PrimaryFirePixelOffset = Point2D{0xFFFF, 0xFFFF};
	type->BuildingAnim[static_cast<int>(BuildingAnimSlot::Turret)].Position = Point2D{0, -128};
	building->FireAngleTo(&got, &northEast);
	Check("fire angle: the turret animation's position", got.Raw == 0x3FFF);
	// Half of the "none" pair is an offset.
	type->BuildingAnim[static_cast<int>(BuildingAnimSlot::Turret)].Position = Point2D{0, 0};
	type->PrimaryFirePixelOffset = Point2D{0xFFFF, 0};
	building->FireAngleTo(&got, &northEast);
	Check("fire angle: (0xFFFF, 0) is an offset (65535 pixels east)", got.Raw != 0 && got.Raw != 0x3FFF);
	type->PrimaryFirePixelOffset = Point2D{0xFFFF, 0xFFFF};
	building->FireAngleTo(&got, &north);
	Check("fire angle: neither: the centre", got.Raw == 0);

	world->Tactical.IsoTransformMatrix = savedMatrix;
	building->Target = nullptr;
	Retire(*building);
	delete building;
	delete type;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	TestFacing();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
