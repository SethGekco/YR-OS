// VERIFIES 0x5F6360 (AbstractClass::DistanceFrom3D), VERIFIES 0x5F6440
// (DistanceFrom), VERIFIES 0x5F6500 and VERIFIES 0x5F6560
// (DistanceFromSquared) and VERIFIES 0x5F3DB0 (GetTargetDirection).
// Expected values worked out by hand from the pseudocode and the
// disassembly; the facings were computed from the executable's two
// constants (pi / 2 and -65534 / 2 pi, not 65536) in the x87's chop mode
// with Math::atan2's answers on the axes (0, the float pi / 2, and the
// double pi less 0). The game's square root is a table lookup (Math::sqrt
// gives 1299.99 for 1300^2), so the distances below are what it answers.
#include "fakes.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"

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
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	FakeObject here;
	here.Location = CoordStruct{0, 0, 0};
	FakeObject there;
	there.Location = CoordStruct{300, 400, 1200};

	// DistanceFrom and DistanceFrom3D.
	Check("DistanceFrom: X and Y only", here.DistanceFrom(&there) == 500 && there.DistanceFrom(&here) == 500);
	Check("DistanceFrom3D counts Z (the table root of 1690000 is 1299.99)", here.DistanceFrom3D(&there) == 1299);
	Check("null: 0", here.DistanceFrom(nullptr) == 0 && here.DistanceFrom3D(nullptr) == 0);
	there.Location = CoordStruct{10, 10, 0};
	Check("truncated", here.DistanceFrom(&there) == 14);

	// A building target loses 64 leptons per foundation cell of width plus
	// height; its position is the footprint's centre (BuildingClass::
	// GetCoords: half a cell more per extra cell).
	BuildingTypeClass type;
	type.Shape = Foundation::_1x1;
	FakeBuilding building;
	building.Type = &type;
	building.Location = CoordStruct{300, 400, 0};
	Check("a 1x1 building: 128 less", here.DistanceFrom(&building) == 372 && here.DistanceFrom3D(&building) == 372);
	type.Shape = Foundation::_2x2;
	Check("a 2x2 building: its centre (428, 528) is 679 away, 256 less", here.DistanceFrom(&building) == 423);
	building.Location = CoordStruct{10, 0, 0};
	Check("never below zero", here.DistanceFrom(&building) == 0 && here.DistanceFrom3D(&building) == 0);
	Check("the other way round the footprint does not count", building.DistanceFrom(&here) == 188);

	// DistanceFromSquared.
	there.Location = CoordStruct{300, 400, 1200};
	Check("squared, X and Y only", here.DistanceFromSquared(&there) == 250000 && there.DistanceFromSquared(&here) == 250000);
	Check("squared to a position", here.DistanceFromSquared(CoordStruct{-300, 400, 7}) == 250000);
	Check("squared of null: 0", here.DistanceFromSquared(static_cast<AbstractClass *>(nullptr)) == 0);
	Check("wrapping arithmetic", here.DistanceFromSquared(CoordStruct{65536, 0, 0}) == 0);

	// GetTargetDirection.
	DirStruct dir;
	there.Location = CoordStruct{0, -1000, 0};
	Check("north is 0", here.GetTargetDirection(&dir, &there) == &dir && dir.Raw == 0 && dir.Padding == 0);
	there.Location = CoordStruct{1000, 0, 0};
	here.GetTargetDirection(&dir, &there);
	Check("east is 16383 (the constant scales a turn to 65534)", dir.Raw == 16383);
	there.Location = CoordStruct{0, 1000, 0};
	here.GetTargetDirection(&dir, &there);
	Check("south is 32767", dir.Raw == 32767);
	there.Location = CoordStruct{-1000, 0, 0};
	here.GetTargetDirection(&dir, &there);
	Check("west is 49153", dir.Raw == 49153);
	there.Location = CoordStruct{0x12345678, -1000, 0};
	here.Location = CoordStruct{0x12345678, 0, 0};
	here.GetTargetDirection(&dir, &there);
	Check("the padding word is the target's high X word", dir.Raw == 0 && dir.Padding == 0x1234);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
