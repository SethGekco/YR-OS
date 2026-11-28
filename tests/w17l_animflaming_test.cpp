// VERIFIES 0x4260F0
// VERIFIES 0x425D10
// VERIFIES 0x422B80
// VERIFIES 0x425670
// Where a burning infantryman's animation runs (wave 17b, lower range):
// AnimClass::CanFlamingGuyEnter and FindFlamingGuyStep, run on the wave 10a
// ground around cell (8, 8), UpdateFlamingGuy (an animation whose UnInit
// and shape are the test's), and EndAnimsFollowing over Array. The random neighbour is predicted from a copy
// of the scenario's generator. Expected values by hand from the
// disassembly.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"

#include <cstdio>

using namespace W10a;

namespace {

World * world = nullptr;

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

CoordStruct CentreOf(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

void Ready()
{
	world->Reset();
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world->At(x, y).OccupationFlags = 0;
			world->At(x, y).AltOccupationFlags = 0;
		}
	}
}

void TestEnter(AnimClass & anim)
{
	Ready();
	CellStruct const there{9, 9};
	CellClass & cell = world->At(9, 9);
	anim.Location = CentreOf(8, 8);
	Check("clear ground", anim.CanFlamingGuyEnter(there));
	cell.Land = LandType::Water;
	Check("water", anim.CanFlamingGuyEnter(there));
	cell.Land = LandType::Beach;
	Check("beach", anim.CanFlamingGuyEnter(there));
	for (LandType const land : {LandType::Rock, LandType::Tunnel, LandType::Wall}) {
		cell.Land = land;
		Check("rock, tunnel, wall: no", !anim.CanFlamingGuyEnter(there));
	}
	cell.Land = LandType::Clear;

	// Overlays: a wall stops it, another overlay does not.
	static OverlayTypeClass fence("W17LFENCE");
	static OverlayTypeClass rubble("W17LRUBBLE");
	fence.Wall = true;
	cell.OverlayTypeIndex = fence.ArrayIndex;
	Check("a wall overlay: no", !anim.CanFlamingGuyEnter(there));
	cell.OverlayTypeIndex = rubble.ArrayIndex;
	Check("another overlay", anim.CanFlamingGuyEnter(there));
	cell.OverlayTypeIndex = -1;

	// A building, object or vehicle bit stops it; the infantry spots do not.
	for (unsigned const bit : {0x20u, 0x40u, 0x80u}) {
		cell.OccupationFlags = bit;
		Check("a building, object or vehicle: no", !anim.CanFlamingGuyEnter(there));
	}
	cell.OccupationFlags = 0x1F;
	Check("infantry spots taken", anim.CanFlamingGuyEnter(there));
	cell.OccupationFlags = 0;

	// At most two levels up.
	cell.Level = 2;
	Check("two levels up", anim.CanFlamingGuyEnter(there));
	cell.Level = 3;
	Check("three levels up: no", !anim.CanFlamingGuyEnter(there));
	anim.Location.Z = 3 * 104 - 2 * 104;
	Check("three levels up, the animation one up", anim.CanFlamingGuyEnter(there));
	cell.Level = 0;
	anim.Location.Z = 0;

	// A bridge head: on the deck (more than two levels above the ground)
	// only the bridge's own occupation counts.
	cell.Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	cell.Land = LandType::Rock;
	Check("bridge head, the animation on the ground: the ground's rules", !anim.CanFlamingGuyEnter(there));
	anim.Location.Z = 2 * 104 + 1;
	Check("on the deck: the rock below does not count", anim.CanFlamingGuyEnter(there));
	cell.AltOccupationFlags = 0x40;
	Check("on the deck, an object on it: no", !anim.CanFlamingGuyEnter(there));
	cell.AltOccupationFlags = 0x1F;
	Check("on the deck, infantry spots: yes", anim.CanFlamingGuyEnter(there));
	cell.AltOccupationFlags = 0;
	cell.Level = 1;
	Check("deck two levels above a raised cell: the ground's rules", !anim.CanFlamingGuyEnter(there));
	cell.Level = 0;
	cell.Flags = 0;
	cell.Land = LandType::Clear;
	anim.Location.Z = 0;
}

void TestStep(AnimClass & anim)
{
	anim.Location = CentreOf(8, 8);
	Randomizer & random = ScenarioClass::Instance->Random;
	CoordStruct result{-1, -1, -1};
	auto step = [&]() {
		result = CoordStruct{-1, -1, -1};
		return anim.FindFlamingGuyStep(&result) == &result;
	};
	auto untouched = [&](Randomizer const & before) {
		return random.Next1 == before.Next1 && random.Next2 == before.Next2;
	};
	// The random neighbour: tried clockwise from a random direction.
	auto randomStep = [&](Randomizer & copy) {
		int const start = copy.RandomRanged(0, 7);
		for (int i = 0; i < 8; ++i) {
			CellStruct const & offset = Unsorted::AdjacentCell[(start + i) & 7];
			CellStruct const next{static_cast<short>(8 + offset.X), static_cast<short>(8 + offset.Y)};
			if (anim.CanFlamingGuyEnter(next)) {
				return CentreOf(next.X, next.Y);
			}
		}
		return CoordStruct{0, 0, 0};
	};

	// No water: a random neighbour.
	Ready();
	Randomizer copy = random;
	CoordStruct expected = randomStep(copy);
	Check("no water: a random neighbour", step() && Same(result, expected) && untouched(copy));

	// No water, every neighbour rock: the zero coordinates.
	for (CellStruct const & offset : Unsorted::AdjacentCell) {
		world->At(8 + offset.X, 8 + offset.Y).Land = LandType::Rock;
	}
	copy = random;
	copy.RandomRanged(0, 7);
	Check("nowhere to go: the zero coordinates", step() && Same(result, CoordStruct{0, 0, 0}) && untouched(copy));

	// Water south-east: a step diagonally toward it, no random number.
	Ready();
	world->At(10, 9).Land = LandType::Water;
	copy = random;
	Check("water south-east: diagonally", step() && Same(result, CentreOf(9, 9)) && untouched(copy));
	world->At(9, 9).Land = LandType::Rock;
	Check("the diagonal blocked: straight across", step() && Same(result, CentreOf(9, 8)));
	world->At(9, 8).Land = LandType::Wall;
	Check("across blocked too: straight down", step() && Same(result, CentreOf(8, 9)));
	world->At(8, 9).Land = LandType::Tunnel;
	copy = random;
	expected = randomStep(copy);
	Check("all three blocked: a random neighbour", step() && Same(result, expected) && untouched(copy));

	// South and east count 3 nearer: west at 1 loses to south at 3.
	Ready();
	world->At(7, 8).Land = LandType::Water;
	world->At(8, 11).Land = LandType::Water;
	Check("south at 3 (0) beats west at 1", step() && Same(result, CentreOf(8, 9)));
	// Equal: the first found (x first, then y) stays.
	Ready();
	world->At(6, 8).Land = LandType::Water;
	world->At(8, 6).Land = LandType::Water;
	Check("equal: the first in the walk", step() && Same(result, CentreOf(7, 8)));
	// Its own cell: no distance, no step.
	Ready();
	world->At(8, 8).Land = LandType::Water;
	world->At(6, 8).Land = LandType::Water;
	Check("its own cell water: it stays", step() && Same(result, CentreOf(8, 8)));
	// Only 5 cells out (x - 5 to x + 4): a lake at x + 5 is not seen.
	Ready();
	world->At(13, 8).Land = LandType::Water;
	world->At(3, 8).Land = LandType::Water;
	Check("x + 5 is out of reach, x - 5 is in", step() && Same(result, CentreOf(7, 8)));

	// Water the search passes over: a bridge head on it, west or north of
	// it; outside the usable area. Water at (6, 8) is the fallback.
	auto passedOver = [&](char const * what, auto change, auto undo) {
		Ready();
		world->At(10, 9).Land = LandType::Water;
		world->At(6, 8).Land = LandType::Water;
		change();
		Check(what, step() && Same(result, CentreOf(7, 8)));
		undo();
	};
	unsigned const head = static_cast<unsigned>(CellFlag::BridgeHead);
	passedOver("a bridge head on the water", [&] { world->At(10, 9).Flags = head; }, [&] { world->At(10, 9).Flags = 0; });
	passedOver("a bridge head west of it", [&] { world->At(9, 9).Flags = head; }, [&] { world->At(9, 9).Flags = 0; });
	passedOver("a bridge head north of it", [&] { world->At(10, 8).Flags = head; }, [&] { world->At(10, 8).Flags = 0; });
	passedOver("outside the usable area (its level above x + y)", [&] { world->At(10, 9).Level = 20; },
		[&] { world->At(10, 9).Level = 0; });
	Ready();
	world->At(10, 9).Land = LandType::Water;
	world->At(6, 8).Land = LandType::Water;
	world->At(11, 9).Flags = head;
	world->At(10, 10).Flags = head;
	Check("a bridge head east or south of it: taken", step() && Same(result, CentreOf(9, 9)));
	Ready();
}

// An animation whose shape is the test's and whose UnInit is counted.
class Burning : public AnimClass
{
public:
	void UnInit() override { ++UnInits; }
	SHPStruct * GetImage() const override { return Image; }
	int UnInits = 0;
	SHPStruct * Image = nullptr;
};

void TestUpdate()
{
	static AnimTypeClass type;
	type.RunningFrames = 4;
	static SHPStruct shape{};
	shape.Frames = 70;
	Burning anim;
	anim.Type = &type;
	anim.Image = &shape;
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 100; // the running frame: (100 / 3) % 4 = 1
	CoordStruct const home = CentreOf(8, 8);
	auto offset = [&home](int dx, int dy, int z = 0) {
		return CoordStruct{home.X + dx, home.Y + dy, z};
	};
	auto fresh = [&](CoordStruct target) {
		Ready();
		anim.Location = home;
		anim.FlamingGuyCoords = target;
		anim.FlamingGuyRetries = 0;
		anim.FlamingGuyExpire = false;
		anim.IsFallingDown = false;
		anim.UnInits = 0;
		anim.Animation = StageClass{};
		anim.Animation.Timer.StartTime = 7;
		anim.Animation.Timer.TimeLeft = 9;
		anim.Animation.Rate = 9;
	};
	auto burntOut = [&]() {
		return anim.FlamingGuyExpire && Same(anim.FlamingGuyCoords, CoordStruct{0, 0, 0})
			&& anim.Animation.Value == 4 * 8 + 1 && anim.Animation.Timer.StartTime == 100
			&& anim.Animation.Timer.TimeLeft == 1 && anim.Animation.Rate == 1;
	};

	// The facing: falling and arrived, nothing moves; 8 facings counted
	// clockwise down from 7 at north, 4 running frames each.
	struct Facing { char const * what; int dx; int dy; int facing; };
	for (Facing const & f : {Facing{"north", 0, -10, 7}, Facing{"north-east", 10, -10, 6}, Facing{"east", 10, 0, 5},
			 Facing{"south-east", 10, 10, 4}, Facing{"south", 0, 10, 3}, Facing{"south-west", -10, 10, 2},
			 Facing{"west", -10, 0, 1}, Facing{"north-west", -10, -10, 0}}) {
		fresh(offset(f.dx, f.dy));
		anim.IsFallingDown = true;
		anim.UpdateFlamingGuy();
		char what[64];
		std::snprintf(what, sizeof what, "facing %s", f.what);
		Check(what, anim.Animation.Value == 1 + f.facing * 4 && Same(anim.Location, home)
			&& anim.FlamingGuyRetries == 0 && anim.UnInits == 0);
	}
	Check("the frame timer stopped, its start now", anim.Animation.Timer.StartTime == 100
		&& anim.Animation.Timer.TimeLeft == 0 && anim.Animation.Rate == 0);
	fresh(CoordStruct{0, 0, 0});
	anim.IsFallingDown = true;
	anim.UpdateFlamingGuy();
	Check("no target, falling: facing 0, no step", anim.Animation.Value == 1
		&& Same(anim.FlamingGuyCoords, CoordStruct{0, 0, 0}) && !anim.FlamingGuyExpire);
	if constexpr (Fixes::Enabled) {
		// FIX FlamingGuyNoRunningFrames (the executable divides by zero).
		type.RunningFrames = 0;
		fresh(offset(10, 0));
		anim.IsFallingDown = true;
		anim.UpdateFlamingGuy();
		Check("no running frames: frame 0", anim.Animation.Value == 0);
		type.RunningFrames = 4;
	}

	// On the way: 18 leptons toward the target.
	fresh(CentreOf(10, 8));
	anim.UpdateFlamingGuy();
	Check("east: 18 leptons", Same(anim.Location, offset(18, 0)) && Same(anim.FlamingGuyCoords, CentreOf(10, 8))
		&& anim.Animation.Value == 1 + 5 * 4 && !anim.IsFallingDown);
	fresh(CentreOf(8, 6));
	anim.UpdateFlamingGuy();
	Check("north: 18 leptons", Same(anim.Location, offset(0, -18)) && anim.Animation.Value == 1 + 7 * 4);

	// On a bridge deck: kept at the deck's height; with no bridge head
	// under it, west or north of it, it falls.
	int const deck = Unsorted::BridgeHeight;
	unsigned const head = static_cast<unsigned>(CellFlag::BridgeHead);
	auto onDeck = [&](int x, int y) {
		fresh(CentreOf(10, 8));
		anim.Location.Z = deck;
		if (x >= 0) {
			world->At(x, y).Flags = head;
		}
		anim.UpdateFlamingGuy();
		bool const falls = anim.IsFallingDown;
		if (x >= 0) {
			world->At(x, y).Flags = 0;
		}
		return falls;
	};
	Check("deck: the height kept, it falls", onDeck(-1, -1) && Same(anim.Location, offset(18, 0, deck)));
	Check("deck: a bridge head under it", !onDeck(8, 8));
	Check("deck: west of it", !onDeck(7, 8));
	Check("deck: north of it", !onDeck(8, 7));
	Check("deck: east of it does not hold it", onDeck(9, 8));
	Check("deck: south of it does not hold it", onDeck(8, 9));
	fresh(CentreOf(10, 8));
	anim.Location.Z = 3 * 104;
	anim.UpdateFlamingGuy();
	Check("more than two levels up: raised to the deck", anim.Location.Z == deck && anim.IsFallingDown);
	fresh(CentreOf(10, 8));
	anim.Location.Z = 2 * 104;
	anim.UpdateFlamingGuy();
	Check("two levels up: down to the ground, no fall", anim.Location.Z == 0 && !anim.IsFallingDown);

	// Arrived: the next cell (water east of it at (11, 8): one step east).
	fresh(offset(10, 0));
	world->At(11, 8).Land = LandType::Water;
	anim.UpdateFlamingGuy();
	Check("arrived: put on the target, the next cell, a retry", Same(anim.Location, offset(10, 0))
		&& Same(anim.FlamingGuyCoords, CentreOf(9, 8)) && anim.FlamingGuyRetries == 1
		&& anim.Animation.Value == 1 + 5 * 4 && !anim.FlamingGuyExpire);
	fresh(offset(10, 0, 55));
	world->At(11, 8).Land = LandType::Water;
	anim.Location.Z = 3 * 104;
	anim.UpdateFlamingGuy();
	Check("arrived high up: on the deck's height, and it falls", anim.Location.Z == deck && anim.IsFallingDown);
	fresh(offset(10, 0));
	world->At(11, 8).Land = LandType::Water;
	anim.FlamingGuyRetries = 6;
	anim.UpdateFlamingGuy();
	Check("the seventh retry", anim.FlamingGuyRetries == 7 && !anim.FlamingGuyExpire);
	anim.FlamingGuyCoords = offset(10, 0);
	anim.Location = home;
	anim.UpdateFlamingGuy();
	Check("an eighth: burnt out, not moved, not ended", burntOut() && Same(anim.Location, home)
		&& anim.FlamingGuyRetries == 7 && anim.UnInits == 0);
	for (LandType const land : {LandType::Water, LandType::Beach}) {
		fresh(offset(10, 0));
		world->At(11, 8).Land = LandType::Water;
		world->At(8, 8).Land = land;
		anim.UpdateFlamingGuy();
		Check("arrived in water or on a beach: burnt out", burntOut() && anim.UnInits == 0);
		fresh(offset(10, 0));
		world->At(8, 8).Land = land;
		anim.Location.Z = 105;
		anim.UpdateFlamingGuy();
		Check("above a level over the water: on it goes", !anim.FlamingGuyExpire && anim.FlamingGuyRetries == 1);
	}
	fresh(offset(10, 0));
	for (CellStruct const & step : Unsorted::AdjacentCell) {
		world->At(8 + step.X, 8 + step.Y).Land = LandType::Rock;
	}
	anim.UpdateFlamingGuy();
	Check("arrived, nowhere to go: burnt out", burntOut() && anim.UnInits == 0);
	fresh(offset(10, 0));
	world->At(11, 8).Land = LandType::Water;
	anim.IsFallingDown = true;
	anim.UpdateFlamingGuy();
	Check("arrived falling: no next cell", Same(anim.FlamingGuyCoords, offset(10, 0)) && anim.FlamingGuyRetries == 0);

	// No target: the next cell, else burnt out and ended at half the shape.
	fresh(CoordStruct{0, 0, 0});
	world->At(11, 8).Land = LandType::Water;
	anim.UpdateFlamingGuy();
	Check("no target: the next cell, faced", Same(anim.FlamingGuyCoords, CentreOf(9, 8))
		&& Same(anim.Location, home) && anim.FlamingGuyRetries == 0 && anim.Animation.Value == 1 + 5 * 4);
	fresh(CoordStruct{0, 0, 0});
	for (CellStruct const & step : Unsorted::AdjacentCell) {
		world->At(8 + step.X, 8 + step.Y).Land = LandType::Rock;
	}
	shape.Frames = 70; // ends from frame 34
	anim.UpdateFlamingGuy();
	Check("no target, nowhere to go: burnt out, frame 33 of 70 goes on", burntOut() && anim.UnInits == 0);
	fresh(CoordStruct{0, 0, 0});
	for (CellStruct const & step : Unsorted::AdjacentCell) {
		world->At(8 + step.X, 8 + step.Y).Land = LandType::Rock;
	}
	shape.Frames = 69; // ends from frame 33
	anim.UpdateFlamingGuy();
	Check("no target, nowhere to go: burnt out, frame 33 of 69 ends", burntOut() && anim.UnInits == 1);

	// Burnt out already: the timer runs on, the end checked each frame.
	fresh(offset(10, 0));
	anim.FlamingGuyExpire = true;
	anim.Animation.Value = 39;
	shape.Frames = 82; // ends from frame 40
	anim.UpdateFlamingGuy();
	Check("burnt out: frame 39 of 82 goes on, nothing else", anim.UnInits == 0 && anim.Animation.Value == 39
		&& anim.Animation.Timer.StartTime == 7 && anim.Animation.Rate == 9 && Same(anim.Location, home));
	anim.Animation.Value = 40;
	anim.UpdateFlamingGuy();
	Check("burnt out: frame 40 ends", anim.UnInits == 1);
	anim.IsFallingDown = true;
	anim.UpdateFlamingGuy();
	Check("burnt out and falling: ends all the same", anim.UnInits == 2);
	if constexpr (Fixes::Enabled) {
		// FIX FlamingGuyNoShape (the executable reads through null).
		anim.Image = nullptr;
		anim.Animation.Value = -1;
		anim.UpdateFlamingGuy();
		Check("no shape: 0 frames, ends from frame -1", anim.UnInits == 3);
	}

	anim.Type = nullptr;
	Unsorted::CurrentFrame = savedFrame;
	Ready();
}

void TestEndFollowing()
{
	AnimClass tree;
	AnimClass burning;
	AnimClass smoking;
	AnimClass elsewhere;
	burning.OwnerObject = &tree;
	smoking.OwnerObject = &tree;
	elsewhere.OwnerObject = &burning;
	int const before = AnimClass::Array.Count;
	for (AnimClass * anim : {&burning, &smoking, &elsewhere}) {
		anim->RemainingIterations = 5;
		AnimClass::Array.AddItem(anim);
	}
	AnimClass::EndAnimsFollowing(nullptr);
	Check("no owner: nothing", burning.RemainingIterations == 5 && smoking.RemainingIterations == 5);
	AnimClass::EndAnimsFollowing(&tree);
	Check("the owner's animations end after this loop", burning.RemainingIterations == 0
		&& smoking.RemainingIterations == 0 && elsewhere.RemainingIterations == 5);
	AnimClass::Array.Count = before;
	for (AnimClass * anim : {&burning, &smoking, &elsewhere}) {
		anim->OwnerObject = nullptr;
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // the overlay types die announcing themselves to the rules
	static World w;
	world = &w;
	AnimClass anim;
	TestEnter(anim);
	TestStep(anim);
	TestUpdate();
	TestEndFollowing();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
