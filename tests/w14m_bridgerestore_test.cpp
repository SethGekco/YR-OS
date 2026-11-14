// VERIFIES 0x57F6A0 (MapClass::RestoreWoodBridgeX (?))
// VERIFIES 0x57FBC0 (MapClass::RestoreWoodBridgeY (?))
// VERIFIES 0x5800D0 (MapClass::RestoreConcreteBridgeX (?))
// VERIFIES 0x580600 (MapClass::RestoreConcreteBridgeY (?))
// VERIFIES 0x57F200 (MapClass::RestoreWoodBridge (?))
// VERIFIES 0x57F440 (MapClass::RestoreConcreteBridge (?))
//
// Wave 14b, middle range: the low bridges made whole again. Expected values
// by hand from the disassembly (the four switch tables at 0x57FBA4,
// 0x5800B8, 0x5805E0 and 0x580B04 read out); the overlay numbers of each
// family are written out as the executable has them, not computed from a
// base. The whole pictures drawn for a broken section are the map
// generator's draws replayed from the same seed with MapSeed_RandomRanged
// (0x598030, verified in mapseedrandom_test).
//
// What the cells' work-out reaches is seen through the cells' ground: every
// bridge cell starts as rock, and RecalcAttributes gives it its overlay's
// land (clear here). The zones numbered anew are seen through the zone
// count, which starts at a value no numbering gives.
#include "w10a_world.h"

#include "mapseed/mapseedrandom.h"
#include "rules/rulesclass.h"

#include <initializer_list>
#include <utility>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

constexpr int OverlayCount = 0xF0;
constexpr int Unnumbered = 12345;

struct Things
{
	OverlayTypeClass Overlays[OverlayCount];
	OverlayTypeClass * OverlayItems[OverlayCount];
};
Things * thingsPointer = nullptr;
#define things (*thingsPointer)

struct Family
{
	char const * Name;
	bool AlongY;
	bool Concrete;
	int Section; // picture 0 of the direction's sections
	int End;     // the first end, whole; +1 damaged; +2, +3 the second end
	int Gone;
	int OtherGone; // the destroyed picture of the other direction
	int OtherEnd;  // the other direction's first end, damaged
};
Family const Families[4] = {
	{"wood X", false, false, 0x4A, 0x5C, 0x64, 0x65, 0x61},
	{"wood Y", true, false, 0x53, 0x60, 0x65, 0x64, 0x5D},
	{"concrete X", false, true, 0xCD, 0xDF, 0xE7, 0xE8, 0xE4},
	{"concrete Y", true, true, 0xD6, 0xE3, 0xE8, 0xE7, 0xE0},
};

void Restore(Family const & family, CellStruct const * cell)
{
	MapClass & map = MapClass::Instance;
	if (family.Concrete) {
		family.AlongY ? map.RestoreConcreteBridgeY(cell) : map.RestoreConcreteBridgeX(cell);
	} else {
		family.AlongY ? map.RestoreWoodBridgeY(cell) : map.RestoreWoodBridgeX(cell);
	}
}

void RestoreAt(bool concrete, CellStruct const * cell)
{
	concrete ? MapClass::Instance.RestoreConcreteBridge(cell) : MapClass::Instance.RestoreWoodBridge(cell);
}

// The cell `along` steps along the family's bridge and `across` steps
// across it from (7, 7); "along" counts toward higher coordinates.
CellStruct At(Family const & family, int along, int across)
{
	return family.AlongY ? CellStruct{static_cast<short>(7 + across), static_cast<short>(7 + along)}
		: CellStruct{static_cast<short>(7 + along), static_cast<short>(7 + across)};
}

CellClass & Cell(CellStruct const & at)
{
	return world.At(at.X, at.Y);
}

void Section(Family const & family, int along, int overlay)
{
	for (int across = -1; across <= 1; ++across) {
		Cell(At(family, along, across)).OverlayTypeIndex = overlay;
	}
}

bool SectionIs(Family const & family, int along, int overlay)
{
	for (int across = -1; across <= 1; ++across) {
		if (Cell(At(family, along, across)).OverlayTypeIndex != overlay) {
			return false;
		}
	}
	return true;
}

// True when all three cells of the section were worked out (their ground
// clear), false when none was (still rock); anything else fails.
int Worked(Family const & family, int along)
{
	int clear = 0;
	for (int across = -1; across <= 1; ++across) {
		clear += Cell(At(family, along, across)).Land == LandType::Clear ? 1 : 0;
	}
	return clear == 3 ? 1 : clear == 0 ? 0 : -1;
}

bool Radar(Family const & family, int along)
{
	for (int across = -1; across <= 1; ++across) {
		CellStruct const at = At(family, along, across);
		if (!World::RadarHas(at.X, at.Y)) {
			return false;
		}
	}
	return true;
}

void Say(Family const & family, char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s: %s\n", family.Name, what);
		++failures;
	}
}

// Bare ground, the sections given, every cell from 5 back to 5 ahead rock,
// the zone count unnumbered, the generator seeded.
void Prepare(Family const & family, std::initializer_list<std::pair<int, int>> sections)
{
	world.Reset();
	World::Forget();
	for (auto const & [along, overlay] : sections) {
		Section(family, along, overlay);
	}
	for (int along = -5; along <= 5; ++along) {
		for (int across = -1; across <= 1; ++across) {
			Cell(At(family, along, across)).Land = LandType::Rock;
		}
	}
	MapClass::Instance.somecount_4C = Unnumbered;
	MapSeedRandomizer = Randomizer(777u);
}

// The whole pictures the generator gives, in order, from the seed Prepare
// sets.
std::vector<int> Draws(int count)
{
	MapSeedRandomizer = Randomizer(777u);
	std::vector<int> draws;
	for (int i = 0; i < count; ++i) {
		draws.push_back(MapSeed_RandomRanged(0, 3));
	}
	return draws;
}

// A bridge with a gap behind and ahead: the walk starts at the first cell
// after the gap behind and ends at the gap ahead. Broken and destroyed
// sections take whole pictures, damaged ends whole ends, whole sections stay.
// The cells to work out again run from the first mended section to the last
// with the union's overshoot: here one section further than the last one
// mended.
void TestBridge()
{
	std::vector<int> const draws = Draws(2);
	for (Family const & family : Families) {
		int const s = family.Section;
		Prepare(family, {{-5, s + 5}, {-3, family.End + 1}, {-2, s + 5}, {-1, s}, {0, family.Gone}, {1, s + 1},
			{2, s + 2}, {3, family.End + 3}, {5, s + 5}});
		CellStruct const cell = At(family, 1, 0);
		Restore(family, &cell);

		Say(family, "bridge: the damaged first end whole", SectionIs(family, -3, family.End));
		Say(family, "bridge: the broken section takes the first draw", SectionIs(family, -2, s + draws[0]));
		Say(family, "bridge: the whole section stays", SectionIs(family, -1, s));
		Say(family, "bridge: the destroyed section takes the second draw", SectionIs(family, 0, s + draws[1]));
		Say(family, "bridge: the whole sections ahead stay", SectionIs(family, 1, s + 1) && SectionIs(family, 2, s + 2));
		Say(family, "bridge: the damaged second end whole", SectionIs(family, 3, family.End + 2));
		Say(family, "bridge: past the gaps nothing", SectionIs(family, -5, s + 5) && SectionIs(family, 5, s + 5));

		// Worked out: the changed sections (RecalcAttributes) and the
		// rectangle from section -2 to 0, one section more by the
		// overshoot (Update_Pathfinding_In); not section 2 nor past the
		// gaps.
		Say(family, "bridge: the changed sections worked out", Worked(family, -3) == 1 && Worked(family, -2) == 1
			&& Worked(family, 0) == 1 && Worked(family, 3) == 1);
		Say(family, "bridge: the cells between worked out again", Worked(family, -1) == 1);
		Say(family, "bridge: the overshoot reaches one section further", Worked(family, 1) == 1);
		Say(family, "bridge: nothing further", Worked(family, 2) == 0 && Worked(family, -5) == 0 && Worked(family, 5) == 0
			&& Worked(family, -4) == 0 && Worked(family, 4) == 0);
		Say(family, "bridge: the zones numbered anew", MapClass::Instance.somecount_4C != Unnumbered);
		Say(family, "bridge: the destroyed section on the radar, alone", Radar(family, 0) && World::RadarCount() == 3);
		Say(family, "bridge: redrawn", World::DirtyCount() >= 1);
	}
}

// One section alone, picture by picture.
void TestPictures()
{
	int const draw = Draws(1)[0];
	for (Family const & family : Families) {
		int const s = family.Section;
		struct Row
		{
			int Overlay;
			int Picture; // -2: the draw
		};
		Row const rows[] = {
			{s, s}, {s + 3, s + 3}, {s + 4, -2}, {s + 6, -2}, {s + 8, -2}, {family.Gone, -2},
			{family.End, family.End}, {family.End + 1, family.End}, {family.End + 2, family.End + 2},
			{family.End + 3, family.End + 2}, {family.OtherGone, family.OtherGone}, {family.OtherEnd, family.OtherEnd},
			{s + 4 + (family.Concrete ? -0x83 : 0x83), s + 4 + (family.Concrete ? -0x83 : 0x83)}, {-1, -1},
		};
		for (Row const & row : rows) {
			Prepare(family, {{0, row.Overlay}});
			CellStruct const cell = At(family, 0, 0);
			Restore(family, &cell);
			bool const drawn = row.Picture == -2;
			int const expected = drawn ? s + draw : row.Picture;
			Say(family, "pictures: the section's picture", SectionIs(family, 0, expected));
			// The section first: the walk takes it whatever it holds.
			bool const changed = expected != row.Overlay;
			Say(family, "pictures: worked out when changed", Worked(family, 0) == (changed ? 1 : 0));
			Say(family, "pictures: zones only for a mended section",
				(MapClass::Instance.somecount_4C != Unnumbered) == drawn);
			Say(family, "pictures: the radar only for a destroyed one", Radar(family, 0) == (row.Overlay == family.Gone)
				&& World::RadarCount() == (row.Overlay == family.Gone ? 3 : 0));
			Say(family, "pictures: redrawn when changed", (World::DirtyCount() > 0) == changed);
		}
	}
}

// From any cell of a section across: the bridge is restored from the
// section's middle cell, by the direction the overlay there says.
void TestAt()
{
	std::vector<int> const draws = Draws(3);
	for (Family const & family : Families) {
		int const s = family.Section;
		for (int across = -1; across <= 1; ++across) {
			Prepare(family, {{-1, s + 5}, {0, s + 6}, {1, family.Gone}});
			CellStruct const cell = At(family, 0, across);
			RestoreAt(family.Concrete, &cell);
			Say(family, "at: the bridge restored from any cell across", SectionIs(family, -1, s + draws[0])
				&& SectionIs(family, 0, s + draws[1]) && SectionIs(family, 1, s + draws[2]));
			Say(family, "at: the zones numbered anew", MapClass::Instance.somecount_4C != Unnumbered);
		}
		// The other kind's function, and a cell without a bridge.
		Prepare(family, {{-1, s + 5}, {0, s + 6}, {1, family.Gone}});
		CellStruct const cell = At(family, 0, 0);
		RestoreAt(!family.Concrete, &cell);
		CellStruct const beside = At(family, 0, 2);
		RestoreAt(family.Concrete, &beside);
		Say(family, "at: nothing for the other kind or no bridge", SectionIs(family, -1, s + 5) && SectionIs(family, 0, s + 6)
			&& SectionIs(family, 1, family.Gone) && Worked(family, 0) == 0
			&& MapClass::Instance.somecount_4C == Unnumbered && World::DirtyCount() == 0);
	}
}

} // namespace

int main()
{
	// As w10m_bridge_test: rules that outlive every type, never deleted.
	RulesClass::Instance = new RulesClass;
	static World theWorld;
	worldPointer = &theWorld;
	static Things theThings;
	thingsPointer = &theThings;
	for (int i = 0; i < OverlayCount; ++i) {
		things.Overlays[i].ArrayIndex = i;
		things.Overlays[i].Land = LandType::Clear;
		things.OverlayItems[i] = &things.Overlays[i];
	}
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, things.OverlayItems, OverlayCount);

	TestBridge();
	TestPictures();
	TestAt();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
