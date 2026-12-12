// VERIFIES 0x5B20F0
// VERIFIES 0x5B2930
// VERIFIES 0x5B2950
// VERIFIES 0x5B2970
// VERIFIES 0x5B2990
// VERIFIES 0x5B29C0
// VERIFIES 0x5B2A30
//
// The homing projectile's flight step and its DirStruct and velocity
// helpers (wave 14b, middle range). The DirStruct helpers' values by hand.
// The flight steps' coordinates, velocities (exact doubles), facings and
// answers from a Python model written from the disassembly: chopped x87
// arithmetic as exact fractions truncated to 53 bits, and the game's sin,
// cos, atan2 and sqrt rebuilt from their tables as runtime/math.cpp
// documents them. The map has no cells, so the ground ahead is
// MapClass::InvalidCell's (level 0, or level 2 with a bridge for one case).

#include "runtime/homingstep.h"

#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "map/mapclass.h"
#include "runtime/fixes.h"
#include "runtime/structures.h"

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

void CheckIs(char const * what, long long got, long long want)
{
	if (got != want) {
		std::printf("FAIL %s: %lld, expected %lld\n", what, got, want);
		++failures;
	}
}

void CheckDouble(char const * what, double got, double want)
{
	if (!(got == want)) {
		std::printf("FAIL %s: %a, expected %a\n", what, got, want);
		++failures;
	}
}

void TestDirHelpers()
{
	DirStruct result{0, 0x1234};
	DirStruct const a{0xF000, 0};
	DirStruct const b{0x2000, 0};
	Check("sum: answers result", Dir_Sum(&result, a, b) == &result);
	CheckIs("sum: wraps", result.Raw, 0x1000);
	CheckIs("sum: padding kept", result.Padding, 0x1234);
	Check("difference: answers result", Dir_Difference(&result, b, a) == &result);
	CheckIs("difference: wraps", result.Raw, 0x3000);
	CheckIs("difference: other way", Dir_Difference(&result, a, b)->Raw, 0xD000);

	// Signed halves, toward zero; the padding takes the divisor's high half.
	DirStruct const odd{0xFFFD, 0}; // -3
	Check("quotient: answers result", Dir_Quotient(&result, odd, 2) == &result);
	CheckIs("quotient: -3 / 2", result.Raw, 0xFFFF);
	CheckIs("quotient: padding from divisor", result.Padding, 0);
	CheckIs("quotient: 0x8000 / 2", Dir_Quotient(&result, DirStruct{0x8000, 0}, 2)->Raw, 0xC000);
	Dir_Quotient(&result, DirStruct{0x0300, 0}, 0x10002);
	CheckIs("quotient: big divisor", result.Raw, 0);
	CheckIs("quotient: big divisor padding", result.Padding, 1);
	if constexpr (Fixes::Enabled) {
		// (The executable raises the divide error.)
		Dir_Quotient(&result, DirStruct{0x0300, 0}, 0);
		CheckIs("quotient: by zero leaves the value (fix)", result.Raw, 0x0300);
	}

	// Within: |tolerance| >= |(short)(dir - other)|.
	Check("within: exact edge", Dir_Within(DirStruct{0x1000, 0}, DirStruct{0x1400, 0}, DirStruct{0x0400, 0}));
	Check("within: one past", !Dir_Within(DirStruct{0x1000, 0}, DirStruct{0x1401, 0}, DirStruct{0x0400, 0}));
	Check("within: across zero", Dir_Within(DirStruct{0xFF00, 0}, DirStruct{0x0100, 0}, DirStruct{0x0200, 0}));
	Check("within: negative tolerance counts its size",
		Dir_Within(DirStruct{0x1000, 0}, DirStruct{0x1400, 0}, DirStruct{0xFC00, 0}));
	Check("within: half turn apart, 0x8000 is 32768",
		!Dir_Within(DirStruct{0x0000, 0}, DirStruct{0x8000, 0}, DirStruct{0x7FFF, 0}));
	Check("within: half turn with 0x8000", Dir_Within(DirStruct{0x0000, 0}, DirStruct{0x8000, 0}, DirStruct{0x8000, 0}));

	// Step_Toward.
	DirStruct dir{0x1000, 0x5555};
	Check("step: short of target", !Dir_Step_Toward(dir, DirStruct{0x2000, 0}, DirStruct{0x0400, 0}));
	CheckIs("step: up by the step", dir.Raw, 0x1400);
	CheckIs("step: padding kept", dir.Padding, 0x5555);
	Check("step: reaches", Dir_Step_Toward(dir, DirStruct{0x1600, 0}, DirStruct{0x0400, 0}));
	CheckIs("step: onto target", dir.Raw, 0x1600);
	dir.Raw = 0x0100;
	Dir_Step_Toward(dir, DirStruct{0xF000, 0}, DirStruct{0x0400, 0});
	CheckIs("step: down across zero", dir.Raw, 0xFD00);
	dir.Raw = 0x1000;
	Dir_Step_Toward(dir, DirStruct{0x2000, 0}, DirStruct{0xFC00, 0});
	CheckIs("step: a negative step moves away (quirk)", dir.Raw, 0x0C00);
}

void TestSetPitch()
{
	Vector3D<double> v{30.0, 40.0, 0.0};
	Vector_Set_Pitch(v, DirStruct{0x2000, 0});
	CheckDouble("set pitch: x", v.X, 0x1.536947ap+4);
	CheckDouble("set pitch: y", v.Y, 0x1.c48c5f8p+4);
	CheckDouble("set pitch: z", v.Z, 0x1.1ad7bbbp+5);
	// Straight up then level: the old climb is a quarter turn (facing 0,
	// cosine near 0 divides 0 by it), and the new one's sine is 0, so the
	// whole length is lost (quirk kept).
	Vector3D<double> up{0.0, 0.0, 50.0};
	Vector_Set_Pitch(up, DirStruct{0x3FFF, 0});
	Check("set pitch: vertical to level loses its length", up.X == 0.0 && up.Y == 0.0 && up.Z == 0.0);
}

struct Step
{
	CoordStruct Coord;
	Vector3D<double> Velocity;
	int Answer;
};

Step Run(CoordStruct coord, Vector3D<double> velocity, CoordStruct target, unsigned short turnRaw, bool aircraft,
	bool airburst, bool veryHigh, bool level)
{
	DirStruct turn{turnRaw, 0xABCD};
	int const answer = HomingFlightStep(&coord, &velocity, &target, &turn, aircraft, airburst, veryHigh, level);
	Check("turn untouched", turn.Raw == turnRaw && turn.Padding == 0xABCD);
	return Step{coord, velocity, answer};
}

void Expect(char const * what, Step const & got, CoordStruct coord, double x, double y, double z, int answer)
{
	char name[160];
	std::snprintf(name, sizeof(name), "%s: coord", what);
	Check(name, got.Coord.X == coord.X && got.Coord.Y == coord.Y && got.Coord.Z == coord.Z);
	if (!(got.Coord.X == coord.X && got.Coord.Y == coord.Y && got.Coord.Z == coord.Z)) {
		std::printf("     got %d %d %d\n", got.Coord.X, got.Coord.Y, got.Coord.Z);
	}
	std::snprintf(name, sizeof(name), "%s: velocity x", what);
	CheckDouble(name, got.Velocity.X, x);
	std::snprintf(name, sizeof(name), "%s: velocity y", what);
	CheckDouble(name, got.Velocity.Y, y);
	std::snprintf(name, sizeof(name), "%s: velocity z", what);
	CheckDouble(name, got.Velocity.Z, z);
	std::snprintf(name, sizeof(name), "%s: answer", what);
	CheckIs(name, got.Answer, answer);
}

void TestNoTarget()
{
	// Level flight climbs by the whole turn toward 0x2000: 0x3FFF - 0x500 =
	// 0x3AFF; the move uses the new velocity; the answer is the speed.
	Expect("no target", Run(CoordStruct(1000, 2000, 300), Vector3D<double>(30.0, 40.0, 0.0), CoordStruct(0, 0, 0),
		0x500, false, false, false, false),
		CoordStruct(1029, 2039, 306), 0x1.dc63e1ap+4, 0x1.3d97ebcp+5, 0x1.87b6d22p+2, 49);
	// Steeper than 0x2000: back down to it by 0x400 (facing 2751); the old
	// climb's cosine divides the horizontal part first.
	Expect("no target, steep", Run(CoordStruct(0, 0, 0), Vector3D<double>(10.0, 0.0, 60.0), CoordStruct(0, 0, 0),
		0x400, false, false, false, false),
		CoordStruct(15, 0, 58), 0x1.fa0c891f9dde6p+3, 0.0, 0x1.d5c7fd497076p+5, 60);
}

void TestDirect()
{
	// An aircraft target: the heading turns 0x400 toward it (17407), the
	// climb toward the target's (13647) by (0x400 + 0x100) / 2 (15743).
	// Z changed for Math::sqrt's chopped narrowing (2e6d666): the turned
	// velocity's squares sum to 2499.999961409259, which sqrt now chops to
	// the float under 2500 (0x1.387ffep+11) instead of rounding up to
	// 2500.0f, so the length Vector_Set_Pitch keeps is 49.99749755859375
	// (0x1.8ffaep+5), not 50; Z is sin(climb) times it, 0x1.886edc7152ap+1
	// (it was sin(climb) * 50, 0x1.8873e3bp+1). X and Y do not use the
	// length.
	Expect("aircraft target", Run(CoordStruct(1000, 1000, 500), Vector3D<double>(50.0, 0.0, 0.0),
		CoordStruct(2000, 1500, 800), 0x400, true, false, false, false),
		CoordStruct(1050, 1000, 500), 0x1.8d53230d23c37p+5, 0x1.391087201d00fp+2, 0x1.886edc7152ap+1, 1076);
	// Level: the climb stays (level, 0x3FFF); only the heading turns.
	Expect("aircraft target, level", Run(CoordStruct(1000, 1000, 500), Vector3D<double>(50.0, 0.0, 0.0),
		CoordStruct(2000, 1500, 800), 0x400, true, false, false, true),
		CoordStruct(1050, 1000, 500), 0x1.8e12ea5p+5, 0x1.39a7a2dp+2, 0.0, 1076);
	// VeryHigh: 939 leptons across is not past 0x600, so straight at the
	// target (its climb 21524, reached by 0x280 steps: 17023).
	Expect("very high, near", Run(CoordStruct(1000, 1000, 520), Vector3D<double>(60.0, 0.0, 0.0),
		CoordStruct(2000, 1000, 0), 0x400, false, false, true, false),
		CoordStruct(1060, 1000, 520), 0x1.df18c0ap+5, 0.0, -0x1.d6f177ap+1, 948);
	// A turn of one 256th (0x100 rounds to 1) does not keep height.
	Expect("small turn", Run(CoordStruct(1000, 1000, 520), Vector3D<double>(60.0, 0.0, 0.0),
		CoordStruct(3000, 1000, 0), 0x100, false, false, false, false),
		CoordStruct(1060, 1000, 520), 0x1.dfdafdap+5, 0.0, -0x1.78f4082p+0, 1944);
	// Standing still and the target behind: MakeNonZero gives X 100, the
	// heading turns 0x2000 the short way from east (0x3FFF to 0x1FFF).
	Expect("still, target behind", Run(CoordStruct(1000, 1000, 500), Vector3D<double>(0.0, 0.0, 0.0),
		CoordStruct(500, 1000, 500), 0x2000, true, false, false, false),
		CoordStruct(1000, 1000, 500), 0x1.1ad7bbbp+6, -0x1.1ad7bbbp+6, 0.0, 500);
}

void TestHeightKeeping()
{
	// Five levels (520) over the ground, 0x400 turns, 1939 across.
	// Too low (420 under): up 18, the climb toward 0x2000 by 0x200.
	Expect("low", Run(CoordStruct(1000, 1000, 100), Vector3D<double>(60.0, 0.0, 0.0), CoordStruct(3000, 1000, 0), 0x400,
		false, false, false, false),
		CoordStruct(1060, 1000, 118), 0x1.df6bfc2p+5, 0.0, 0x1.78d6f82p+1, 1940);
	// Too high (380 over): down 18, toward 0x4800.
	Expect("high", Run(CoordStruct(1000, 1000, 900), Vector3D<double>(60.0, 0.0, 0.0), CoordStruct(3000, 1000, 0), 0x400,
		false, false, false, false),
		CoordStruct(1060, 1000, 882), 0x1.df6bfc2p+5, 0.0, -0x1.78d6f82p+1, 1952);
	// On height: the climb steps to 0x4000 (from 0x3FFF), whose sine is 0.
	Expect("on height", Run(CoordStruct(1000, 1000, 520), Vector3D<double>(60.0, 0.0, 0.0), CoordStruct(3000, 1000, 0),
		0x400, false, false, false, false),
		CoordStruct(1060, 1000, 520), 60.0, 0.0, 0.0, 1944);
	// Level: nothing changes the height or the climb.
	Expect("low, level", Run(CoordStruct(1000, 1000, 100), Vector3D<double>(60.0, 0.0, 0.0), CoordStruct(3000, 1000, 0),
		0x400, false, false, false, true),
		CoordStruct(1060, 1000, 100), 60.0, 0.0, 0.0, 1940);
	// Airburst: ten levels whatever the distance, and the answer drops the
	// height difference (140 across).
	Expect("airburst", Run(CoordStruct(1000, 1000, 520), Vector3D<double>(60.0, 0.0, 0.0), CoordStruct(1200, 1000, 0),
		0x400, false, true, false, false),
		CoordStruct(1060, 1000, 538), 0x1.df6bfc2p+5, 0.0, 0x1.78d6f82p+1, 140);

	// Ground at level 2 with a bridge head: 208 + 416, so 520 is 624 short.
	CellClass & invalid = MapClass::InvalidCell;
	char const savedLevel = invalid.Level;
	unsigned const savedFlags = invalid.Flags;
	invalid.Level = 2;
	invalid.Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
	Expect("bridge ahead", Run(CoordStruct(1000, 1000, 520), Vector3D<double>(60.0, 0.0, 0.0), CoordStruct(3000, 1000, 0),
		0x400, false, false, false, false),
		CoordStruct(1060, 1000, 538), 0x1.df6bfc2p+5, 0.0, 0x1.78d6f82p+1, 1944);
	invalid.Level = savedLevel;
	invalid.Flags = savedFlags;
}

} // namespace

int main()
{
	CheckIs("level height copy", InitialValues::g_abef50, 104);
	CheckIs("bridge height copy", InitialValues::g_abef44, 416);
	MapClass & map = MapClass::Instance;
	CellClass ** const savedItems = map.Cells.Items;
	int const savedCapacity = map.Cells.Capacity;
	map.Cells.Items = nullptr;
	map.Cells.Capacity = 0;

	TestDirHelpers();
	TestSetPitch();
	TestNoTarget();
	TestDirect();
	TestHeightKeeping();

	map.Cells.Items = savedItems;
	map.Cells.Capacity = savedCapacity;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
