// The homing projectile's flight step (src/runtime/homingstep.cpp,
// HomingFlightStep) against the executable's 0x5B20F0, a __fastcall:
// `coord` in ECX, `velocity` in EDX, then the target, the turn word and
// four flags (aircraft target, Airburst, VeryHigh, Level) on the stack.
// BulletClass::Update calls it once a frame for a projectile with ROT
// above 0. Both sides run on an empty map (every cell the invalid cell),
// whose level, slope and bridge flag are set alike for each run, with
// the file's level and bridge heights and the zero coordinate set alike.
#include "match.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "map/mapclass.h"
#include "runtime/homingstep.h"

#include <cstring>

namespace {

int constexpr TheirInvalidCell = 0xABDC50;
int constexpr TheirCellsItems = 0x87F924;
int constexpr TheirCellsCapacity = 0x87F928;

// A coordinate as flights have them: on the map, up to a few cells high,
// sometimes far off or anywhere.
int Spot(Match::Context & c)
{
	if (c.Random.Chance(85))
		return c.Random.Range(0, 0x200 * 256);
	if (c.Random.Chance(70))
		return c.Random.Range(-0x10000, 0x30000);
	return static_cast<int>(c.Random.Bits());
}

double Component(Match::Context & c, double speed)
{
	switch (c.Random.Range(0, 5)) {
	case 0: return 0.0;
	case 1: return static_cast<double>(c.Random.Range(-static_cast<int>(speed), static_cast<int>(speed)));
	default: return c.Random.Uniform(-speed, speed);
	}
}

} // namespace

MATCH(0x5B20F0, "HomingFlightStep(CoordStruct *, Vector3D<double> *, CoordStruct const *, DirStruct *, bool x4)", 20000)
{
	// The heights and the zero coordinate (both sides' copies).
	int const level = c.Random.Chance(90) ? 104 : c.Random.Range(1, 400);
	Match::Global<int>(0xABEF50) = level;
	InitialValues::g_abef50 = level;
	Match::Global<int>(0xABEF44) = 4 * level;
	InitialValues::g_abef44 = 4 * level;
	Match::Global<int>(0xAC13C8) = level;
	Match::Global<int>(0x89E7C0) = level;
	Unsorted::LevelHeight = level;
	for (unsigned a = 0xABEF10; a < 0xABEF1C; a += 4)
		Match::Global<int>(a) = 0;

	// The map: no cells on either side, so every lookup is the invalid
	// cell, its level, slope and flags alike.
	unsigned const savedItems = Match::Global<unsigned>(TheirCellsItems);
	int const savedCapacity = Match::Global<int>(TheirCellsCapacity);
	Match::Global<unsigned>(TheirCellsItems) = 0;
	Match::Global<int>(TheirCellsCapacity) = 0;
	CellClass ** const ourItems = MapClass::Instance.Cells.Items;
	int const ourCapacity = MapClass::Instance.Cells.Capacity;
	MapClass::Instance.Cells.Items = nullptr;
	MapClass::Instance.Cells.Capacity = 0;
	char const ground = static_cast<char>(c.Random.Chance(60) ? 0 : c.Random.Range(-2, 14));
	unsigned const flags = c.Random.Chance(20) ? static_cast<unsigned>(CellFlag::BridgeHead) : 0u;
	MapClass::InvalidCell.Level = ground;
	MapClass::InvalidCell.SlopeIndex = 0;
	MapClass::InvalidCell.Flags = flags;
	Match::Global<char>(TheirInvalidCell + 0x11B) = ground;
	Match::Global<unsigned char>(TheirInvalidCell + 0x11C) = 0;
	Match::Global<unsigned>(TheirInvalidCell + 0x140) = flags;

	// The flight: a speed up to a missile's, a target near or far (none
	// one time in ten), a turn as FlyHoming makes it (the rate's low byte
	// times 256, the padding what the stack held), the type's flags.
	double const speed = c.Random.Chance(80) ? c.Random.Uniform(1.0, 160.0) : c.Random.Uniform(0.0, 4000.0);
	CoordStruct const start{Spot(c), Spot(c), c.Random.Chance(80) ? c.Random.Range(0, 3000) : Spot(c)};
	Vector3D<double> const motion{Component(c, speed), Component(c, speed), Component(c, speed)};
	CoordStruct target{0, 0, 0};
	if (!c.Random.Chance(10)) {
		int const reach = c.Random.Chance(50) ? 0x400 : c.Random.Chance(70) ? 0x2000 : 0x40000;
		target = CoordStruct{start.X + c.Random.Range(-reach, reach), start.Y + c.Random.Range(-reach, reach),
			c.Random.Chance(80) ? c.Random.Range(0, 2500) : start.Z + c.Random.Range(-reach, reach)};
	}
	DirStruct turn;
	int const rate = c.Random.Chance(90) ? c.Random.Range(0, 0x7F) : c.Random.Range(0, 0xFF);
	turn.Raw = static_cast<unsigned short>(c.Random.Chance(5) ? 0 : (rate & 0xFF) << 8);
	turn.Padding = static_cast<unsigned short>(c.Random.Chance(60) ? 0 : c.Random.Bits());
	bool const aircraft = c.Random.Chance(15);
	bool const airburst = c.Random.Chance(15);
	bool const veryHigh = c.Random.Chance(15);
	bool const levelFlag = c.Random.Chance(15);
	c.Note("at (%d, %d, %d), velocity (%.17g, %.17g, %.17g), target (%d, %d, %d), turn %04x:%04x, "
		"aircraft %d airburst %d veryhigh %d level %d, ground level %d, bridge %d, level height %d",
		start.X, start.Y, start.Z, motion.X, motion.Y, motion.Z, target.X, target.Y, target.Z, turn.Raw, turn.Padding,
		aircraft, airburst, veryHigh, levelFlag, ground, flags != 0, level);

	CoordStruct theirCoord = start, ourCoord = start;
	Vector3D<double> theirVelocity = motion, ourVelocity = motion;
	CoordStruct const theirTarget = target, ourTarget = target;
	DirStruct theirTurn = turn, ourTurn = turn;
	int theirs = 0, ours = 0;
	bool const ran = c.Theirs([&] {
		theirs = Match::Fastcall<int>(0x5B20F0, &theirCoord, &theirVelocity, &theirTarget, &theirTurn,
			static_cast<int>(aircraft), static_cast<int>(airburst), static_cast<int>(veryHigh), static_cast<int>(levelFlag));
	}) && c.Ours([&] {
		ours = HomingFlightStep(&ourCoord, &ourVelocity, &ourTarget, &ourTurn, aircraft, airburst, veryHigh, levelFlag);
	});

	Match::Global<unsigned>(TheirCellsItems) = savedItems;
	Match::Global<int>(TheirCellsCapacity) = savedCapacity;
	MapClass::Instance.Cells.Items = ourItems;
	MapClass::Instance.Cells.Capacity = ourCapacity;
	if (!ran)
		return;
	c.Expect("the answer", theirs, ours);
	c.Expect("coord X", theirCoord.X, ourCoord.X);
	c.Expect("coord Y", theirCoord.Y, ourCoord.Y);
	c.Expect("coord Z", theirCoord.Z, ourCoord.Z);
	c.Expect("velocity X", theirVelocity.X, ourVelocity.X);
	c.Expect("velocity Y", theirVelocity.Y, ourVelocity.Y);
	c.Expect("velocity Z", theirVelocity.Z, ourVelocity.Z);
	c.Expect("turn", theirTurn.Raw, ourTurn.Raw);
}
