// MapClass: the whole-map reshroud and reveal of the map actions, and the
// pass over every cell after a map is read (wave 11b, middle range).
// VERIFIES 0x577AB0 (MapClass::Reshroud)
// VERIFIES 0x577D90 (MapClass::Reveal)
// VERIFIES 0x568BB0 (MapClass::Overpass)
//
// Expected values by hand from the disassembly, except the cells the map's
// cell walk visits on the 16 x 16 test map, which come from the small
// Python model w11m_map_test.cpp names (84 cells). Converted callees the
// functions use (CellClass::InitLightConvert, AdjustTiberium,
// GetContainedTiberiumValue, RecalcAttributes, SetWallOwner, the tag's
// line-event questions, DisplayClass::RemoveAllSight and UpdateAllSight)
// are separately verified; AnimClass's destructor (0x426590) is real since
// wave 12a: the animations are made with new, and a class of the test's own
// records which went (the destructor itself takes each off the list).
#include "w10a_world.h"

#include "anim/animclass.h"
#include "housetype/housetypeclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "session/sessionclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "types/tiberiumclass.h"
#include "rules/rulesclass.h"

#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

MapClass & Map() { return MapClass::Instance; }

unsigned const MappedNoFog = static_cast<unsigned>(AltCellFlag::Mapped) | static_cast<unsigned>(AltCellFlag::NoFog);
unsigned const Revealed = static_cast<unsigned>(CellFlag::CenterRevealed) | static_cast<unsigned>(CellFlag::EdgeRevealed);

// The cells the map's cell walk visits (see w11m_map_test.cpp, Walked).
bool Walked(int x, int y)
{
	return x + y > 4 && x + y <= 28 && x - y < 4 && y - x < 4;
}

// Two houses on the list, the first the player.
struct Houses
{
	Houses()
	{
		player.Type = &country;
		other.Type = &country;
		player.ArrayIndex = 0;
		other.ArrayIndex = 1;
		items[0] = &player;
		items[1] = &other;
		SavedItems = HouseClass::ArrayItems;
		SavedCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = items;
		HouseClass::ArrayCount = 2;
		HouseClass::CurrentPlayer = &player;
	}
	~Houses()
	{
		HouseClass::CurrentPlayer = nullptr;
		HouseClass::ArrayItems = SavedItems;
		HouseClass::ArrayCount = SavedCount;
	}
	HouseTypeClass country;
	HouseClass player;
	HouseClass other;
	HouseClass * items[2];
	HouseClass ** SavedItems;
	int SavedCount;
};

// Every cell seen, mapped and free of fog, under no gap generator.
void AllSeen()
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			CellClass & cell = world.At(x, y);
			cell.ShroudCounter = 0;
			cell.GapsCoveringThisCell = 0;
			cell.AltFlags = MappedNoFog | 0x1u;
			cell.Flags = Revealed | 0x40u;
		}
	}
}

// Every cell covered: shrouded twice, under a generator, nothing seen.
void AllCovered()
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			CellClass & cell = world.At(x, y);
			cell.ShroudCounter = 2;
			cell.GapsCoveringThisCell = 3;
			cell.AltFlags = 0x1u;
			cell.Flags = 0x40u;
		}
	}
}

bool IsSeen(CellClass const & cell)
{
	return cell.ShroudCounter == 0 && cell.GapsCoveringThisCell == 0 && cell.AltFlags == (MappedNoFog | 0x1u)
		&& cell.Flags == (Revealed | 0x40u);
}

bool IsCovered(CellClass const & cell)
{
	return cell.ShroudCounter == 2 && cell.GapsCoveringThisCell == 3 && cell.AltFlags == 0x1u && cell.Flags == 0x40u;
}

// --- 0x577AB0 ---------------------------------------------------------------

void TestReshroud()
{
	world.Reset();
	Houses houses;
	HouseClass & player = houses.player;
	HouseClass & other = houses.other;

	// Another house: only its MapIsClear goes.
	AllSeen();
	other.MapIsClear = true;
	player.MapIsClear = true;
	player.Visionary = 1;
	Map().Reshroud(&other);
	Check("reshroud: another house loses MapIsClear only", !other.MapIsClear && player.MapIsClear && player.Visionary == 1
		&& IsSeen(world.At(6, 6)));

	// The player: every walked cell is covered once, by no generator, and
	// loses Mapped, NoFog and the two revealed flags; the others keep all.
	AllSeen();
	world.At(6, 6).GapsCoveringThisCell = 2;
	world.At(7, 7).ShroudCounter = -1;
	Map().Reshroud(&player);
	bool ok = true;
	int walked = 0;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			CellClass const & cell = world.At(x, y);
			if (!Walked(x, y)) {
				ok = ok && IsSeen(cell);
				continue;
			}
			++walked;
			ok = ok && cell.ShroudCounter == 1 && cell.GapsCoveringThisCell == 0 && cell.AltFlags == 0x1u && cell.Flags == 0x40u;
		}
	}
	Check("reshroud: the walked cells are covered once, the others not", ok && walked == 84);
	Check("reshroud: the player loses MapIsClear and Visionary", !player.MapIsClear && player.Visionary == 0);

	// No house: the map anyway, and the player's Visionary goes.
	AllSeen();
	player.Visionary = 1;
	player.MapIsClear = true;
	Map().Reshroud(nullptr);
	CellClass const & cell = world.At(6, 6);
	Check("reshroud: no house, the map anyway", cell.ShroudCounter == 1 && cell.AltFlags == 0x1u && cell.Flags == 0x40u
		&& player.Visionary == 0 && player.MapIsClear);
}

// --- 0x577D90 ---------------------------------------------------------------

struct Mode : MPGameModeClass
{
	explicit Mode(bool answer) : Answer(answer) {}
	bool vt_entry_04() override { return Answer; }
	int FirstValidMapIndex() override { return 0; }
	void PopulateTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void DrawTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void PopulateTeamDropdownForPlayer(void *, int) override {}
	int RandomHumanCountryIndex() override { return 0; }
	bool StartingPositionsToHouseBaseCells(char) override { return false; }
	bool StartingPositionsToHouseBaseCells2(bool) override { return false; }
	bool AllyTeams() override { return false; }
	void CreateMPTeams(DynamicVectorClass<MPTeam *> *) override {}
	bool SpawnBaseUnits(HouseClass *, unsigned) override { return false; }
	bool GenerateStartingUnits(HouseClass *, int &) override { return false; }
	bool Answer;
};

// Reveals the map for the player in a game of the given kind and mode and
// answers whether every walked cell but `kept` is seen and the cells in
// `kept` (and the unwalked ones) are as they were.
bool RevealedBut(HouseClass & player, int gameMode, MPGameModeClass * mode, std::vector<CellStruct> const & kept)
{
	SessionClass & session = SessionClass::Instance;
	int const savedMode = session.GameMode;
	MPGameModeClass * const savedGame = session.MPGameMode;
	session.GameMode = gameMode;
	session.MPGameMode = mode;
	AllCovered();
	player.Visionary = 0;
	Map().Reveal(&player);
	session.GameMode = savedMode;
	session.MPGameMode = savedGame;
	bool ok = player.Visionary == 1;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			bool keep = !Walked(x, y);
			for (CellStruct const & cell : kept) {
				keep = keep || (cell.X == x && cell.Y == y);
			}
			ok = ok && (keep ? IsCovered(world.At(x, y)) : IsSeen(world.At(x, y)));
		}
	}
	return ok;
}

void TestReveal()
{
	world.Reset();
	Houses houses;
	HouseClass & player = houses.player;
	HouseClass & other = houses.other;

	// Another house: only its MapIsClear is set.
	AllCovered();
	other.MapIsClear = false;
	player.MapIsClear = false;
	player.Visionary = 0;
	Map().Reveal(&other);
	Check("reveal: another house gains MapIsClear only", other.MapIsClear && !player.MapIsClear && player.Visionary == 0
		&& IsCovered(world.At(6, 6)));

	// A player who sees all already: MapIsClear, and nothing else.
	AllCovered();
	player.Visionary = 1;
	Map().Reveal(&player);
	Check("reveal: a Visionary player, MapIsClear only", player.MapIsClear && player.Visionary == 1 && IsCovered(world.At(6, 6)));

	// A campaign: every walked cell is seen.
	player.MapIsClear = false;
	Check("reveal: campaign, every walked cell", RevealedBut(player, 0, nullptr, {}) && player.MapIsClear);

	// A network game whose mode does not answer its slot 1 (the jump at
	// 0x577DFD: an answer of 0 keeps the cells): the cells (7, Width + 5)
	// and (13, Width + 11) stay covered (Width 4: (7, 9) and (13, 15), both
	// walked); the third, (Height + 13, Width - 15 + Height) = (24, 0), is
	// off the test map.
	Mode yes(true);
	Mode no(false);
	Check("reveal: LAN game, the mode says no: two cells kept", RevealedBut(player, 3, &no, {{7, 9}, {13, 15}}));
	Check("reveal: Internet game, the mode says no: two cells kept", RevealedBut(player, 4, &no, {{7, 9}, {13, 15}}));
	Check("reveal: LAN game, the mode says yes: every cell", RevealedBut(player, 3, &yes, {}));
	Check("reveal: LAN game without a mode: every cell", RevealedBut(player, 3, nullptr, {}));
	Check("reveal: skirmish, the mode says no: every cell", RevealedBut(player, 5, &no, {}));
	Check("reveal: campaign, the mode says no: every cell", RevealedBut(player, 0, &no, {}));

	// No house: the map anyway.
	AllCovered();
	player.Visionary = 0;
	player.MapIsClear = false;
	Map().Reveal(nullptr);
	Check("reveal: no house, the map anyway", IsSeen(world.At(6, 6)) && player.Visionary == 1 && !player.MapIsClear);
}

// --- 0x568BB0 ---------------------------------------------------------------

std::vector<AnimClass *> deleted;

// An animation that says when it goes.
struct Recorded : AnimClass
{
	~Recorded() override { deleted.push_back(this); }
};

struct Overlays
{
	Overlays()
	{
		for (int i = 0; i < 5; ++i) {
			types[i].ArrayIndex = i;
			items[i] = &types[i];
		}
		types[2].Wall = true;
		types[4].Tiberium = true;
		ore.ArrayIndex = 0;
		ore.Image = &types[4];
		ore.NumImages = 1;
		ore.NumFrames = 12;
		ore.Value = 25;
		oreItems[0] = &ore;
		SavedOre = TiberiumClass::Array.Items;
		SavedOreCount = TiberiumClass::Array.Count;
		TiberiumClass::Array.Items = oreItems;
		TiberiumClass::Array.Count = 1;
	}
	~Overlays()
	{
		TiberiumClass::Array.Items = SavedOre;
		TiberiumClass::Array.Count = SavedOreCount;
	}
	OverlayTypeClass types[5];
	OverlayTypeClass * items[5];
	LentArray<OverlayTypeClass *> lent{OverlayTypeClass::Array, items, 5};
	TiberiumClass ore;
	TiberiumClass * oreItems[1];
	TiberiumClass ** SavedOre;
	int SavedOreCount;
};

void TestOverpass()
{
	world.Reset();
	static Overlays overlays;
	unsigned const Horizontal = 0x100000u;
	unsigned const Vertical = 0x200000u;
	unsigned const AnimAttached = static_cast<unsigned>(CellFlag::AnimAttached);

	// A tag whose trigger hears a horizontal line (and a vertical one, which
	// the else leaves alone) and one that hears a vertical line only.
	static TagTypeClass tagType;
	static TEventClass vertical;
	vertical.EventKind = TEventClass::CrossesVerticalLine;
	static TEventClass horizontal;
	horizontal.EventKind = TEventClass::CrossesHorizontalLine;
	horizontal.NextEvent = &vertical;
	static TriggerTypeClass bothType;
	bothType.FirstEvent = &horizontal;
	static TriggerTypeClass verticalType;
	verticalType.FirstEvent = &vertical;
	static TriggerClass both;
	both.Type = &bothType;
	static TriggerClass upright;
	upright.Type = &verticalType;
	// The tag asks its type's chain of trigger types (0x6E5320 calls
	// TagTypeClass 0x6E6250 on Type; w27b21): each tag a type of its own.
	static TagTypeClass columnTagType;
	tagType.FirstTrigger = &bothType;
	columnTagType.FirstTrigger = &verticalType;
	static TagClass rowTag;
	rowTag.Type = &tagType;
	rowTag.FirstTrigger = &both;
	static TagClass columnTag;
	columnTag.Type = &columnTagType;
	columnTag.FirstTrigger = &upright;

	// Three animations, the first and the last tile animations.
	AnimClass * const anims[3] = {new Recorded, new Recorded, new Recorded};
	anims[0]->DeleteOnMapCleanup = true;
	anims[2]->DeleteOnMapCleanup = true;
	int const animsBefore = AnimClass::Array.Count;
	for (AnimClass * anim : anims) {
		AnimClass::Array.AddItem(anim);
	}

	auto plant = [&] {
		AnimClass * const someone = anims[1];
		for (int y = 0; y < World::Side; ++y) {
			for (int x = 0; x < World::Side; ++x) {
				CellClass & cell = world.At(x, y);
				cell.unknown_30 = someone;
				cell.Flags = AnimAttached | 0x40u;
				cell.AttachedTag = nullptr;
				cell.Intensity = 0x1234;
				cell.Ambient = 77;
			}
		}
		// Old line flags on a walked and on an unwalked cell.
		world.At(6, 8).Flags |= Horizontal | Vertical;
		world.At(0, 0).Flags |= Horizontal | Vertical;
		world.At(8, 7).AttachedTag = &rowTag;
		world.At(10, 10).AttachedTag = &columnTag;
		// Ore on three walked cells in a row and on an unwalked one.
		for (int x = 5; x <= 7; ++x) {
			world.At(x, 6).OverlayTypeIndex = 4;
			world.At(x, 6).OverlayData = 5;
		}
		world.At(0, 3).OverlayTypeIndex = 4;
		world.At(0, 3).OverlayData = 5;
		// Walls on a walked and on an unwalked cell, kept by house 3.
		world.At(9, 9).OverlayTypeIndex = 2;
		world.At(9, 9).WallOwnerIndex = 3;
		world.At(1, 1).OverlayTypeIndex = 2;
		world.At(1, 1).WallOwnerIndex = 3;
	};

	MapClass & map = Map();
	LTRBStruct const savedBounds = map.MapCoordBounds;
	// The row from Left (3) for Right (4) cells, the column from Top (-2)
	// for Bottom (5) cells.
	map.MapCoordBounds = LTRBStruct{3, -2, 4, 5};
	unsigned const savedInvalid = MapClass::InvalidCell.Flags;
	MapClass::InvalidCell.Flags = 0;
	plant();
	int const worth = map.Overpass(false);

	Check("overpass: the tile animations are deleted, the other kept", deleted.size() == 2 && deleted[0] == anims[0]
		&& deleted[1] == anims[2] && AnimClass::Array.Count == animsBefore + 1
		&& AnimClass::Array.Items[animsBefore] == anims[1]);
	// The ore as it lies: 25 credits times (frame 5 + 1), three cells.
	CheckIs("overpass: the ore's worth as it lies", worth, 3 * 25 * 6);
	Check("overpass: the ore is left as it lies", world.At(5, 6).OverlayData == 5 && world.At(6, 6).OverlayData == 5);

	bool ok = true;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			CellClass const & cell = world.At(x, y);
			bool const walked = Walked(x, y);
			ok = ok && (walked ? cell.unknown_30 == nullptr : cell.unknown_30 == anims[1]);
			ok = ok && ((cell.Flags & AnimAttached) != 0) == !walked;
			ok = ok && (walked ? cell.Intensity != 0x1234 : cell.Intensity == 0x1234 && cell.Ambient == 77);
		}
	}
	Check("overpass: the walked cells lose their object, AnimAttached and their light", ok);
	// The kept animation goes too (off the list by itself), the cells
	// forget it first.
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).unknown_30 = nullptr;
		}
	}
	delete anims[1];
	Check("overpass: the list as it was", AnimClass::Array.Count == animsBefore);

	// The light is InitLightConvert(none, 0x10000, 0, 1000, 1000, 1000): a
	// second call with those numbers changes nothing.
	CellClass & lit = world.At(6, 6);
	unsigned const intensity = lit.Intensity;
	unsigned short const ambient = lit.Ambient;
	unsigned short const normal = lit.Intensity_Normal;
	unsigned short const terrain = lit.Intensity_Terrain;
	lit.InitLightConvert(nullptr, 0x10000, 0, 1000, 1000, 1000);
	Check("overpass: the cell's light from (none, 0x10000, 0, 1000, 1000, 1000)", lit.Intensity == intensity
		&& lit.Ambient == ambient && lit.Intensity_Normal == normal && lit.Intensity_Terrain == terrain);

	// The line flags: cleared on the walked cells, then the row of (8, 7)
	// marked from x = 3 for 4 cells, the column of (10, 10) from y = -2 for
	// 5 cells (two of them off the map: the stand-in cell).
	ok = true;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			unsigned const flags = world.At(x, y).Flags & (Horizontal | Vertical);
			unsigned expected = 0;
			if (y == 7 && x >= 3 && x <= 6) {
				expected |= Horizontal;
			}
			if (x == 10 && y <= 2) {
				expected |= Vertical;
			}
			if (!Walked(x, y) && x == 0 && y == 0) {
				expected |= Horizontal | Vertical;
			}
			ok = ok && flags == expected;
		}
	}
	Check("overpass: the line flags: the row and the column of the two tags only", ok);
	// (Its MapCoords are not checked: later lookups off the map, by the
	// callees, write them again.)
	Check("overpass: the column's cells off the map mark the stand-in cell",
		(MapClass::InvalidCell.Flags & Vertical) != 0 && (MapClass::InvalidCell.Flags & Horizontal) == 0);

	Check("overpass: a walked wall gets its owner afresh (none near)", world.At(9, 9).WallOwnerIndex == -1);
	Check("overpass: an unwalked wall keeps its owner", world.At(1, 1).WallOwnerIndex == 3);

	// With adjustTiberium: each ore cell's frame from its like neighbours
	// (one, two, one: frames 1, 3, 1), its worth 25 times (frame + 1).
	MapClass::InvalidCell.Flags = 0;
	plant();
	AnimClass::Array.Count = animsBefore;
	int const adjusted = map.Overpass(true);
	CheckIs("overpass, adjusted: the ore's worth", adjusted, 25 * 2 + 25 * 4 + 25 * 2);
	Check("overpass, adjusted: the frames", world.At(5, 6).OverlayData == 1 && world.At(6, 6).OverlayData == 3
		&& world.At(7, 6).OverlayData == 1 && world.At(0, 3).OverlayData == 5);

	MapClass::InvalidCell.Flags = savedInvalid;
	map.MapCoordBounds = savedBounds;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).AttachedTag = nullptr;
			world.At(x, y).unknown_30 = nullptr;
		}
	}
	world.Reset();
	// The trigger type destructors (wave 12t) delete their chains: the
	// static events are unlinked first.
	bothType.FirstEvent = nullptr;
	verticalType.FirstEvent = nullptr;
	// The tag type destructors delete their chains too.
	tagType.FirstTrigger = nullptr;
	columnTagType.FirstTrigger = nullptr;
}

} // namespace

int main()
{
	// The type destructors announce the death (wave 12t), and
	// RulesClass::PointerGotInvalid hears it: rules that outlive every
	// type, never deleted.
	RulesClass::Instance = new RulesClass;
	static World theWorld;
	worldPointer = &theWorld;
	TestReshroud();
	TestReveal();
	TestOverpass();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
