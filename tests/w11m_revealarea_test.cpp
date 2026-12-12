// MapClass::RevealArea1: RevealArea2's walk with its own reveal, and the
// shroud pictures worked out again afterwards (wave 11b, middle range).
// VERIFIES 0x5673A0 (MapClass::RevealArea1)
//
// Expected values by hand from the disassembly. The walk is RevealArea2's
// (w8a_fog_test.cpp tests its spreads, rings and height check at length);
// here: what each walked cell gets, the early returns, the kept cells of a
// network game, and the RevealArea3 call at the end (which cells it asks
// about, from w8m_first_test.cpp's way of seeing them: every cell starts
// with the picture 100, which no computation gives). The callees
// (CellClass::Unshroud, RadarClass::RevealFogShroud,
// DisplayClass::MapCellFoggedness, RevealArea3) are separately verified.
#include "fakes.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "map/cellspread.h"
#include "map/mapclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"

#include <cstdio>
#include <set>
#include <utility>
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

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

unsigned const kCenter = static_cast<unsigned>(CellFlag::CenterRevealed);
unsigned const kEdge = static_cast<unsigned>(CellFlag::EdgeRevealed);
unsigned const kToShroud = static_cast<unsigned>(CellFlag::FlagToShroud);
unsigned const kPlot = static_cast<unsigned>(CellFlag::IsPlot);
unsigned const kMapped = static_cast<unsigned>(AltCellFlag::Mapped);
unsigned const kNoFog = static_cast<unsigned>(AltCellFlag::NoFog);

struct World
{
	World()
	{
		ScenarioClass::Instance = &Scenario;
		RulesClass::Instance = &Rules;
		TacticalClass::Instance = &Tactical;
	}
	ScenarioClass Scenario;
	RulesClass Rules;
	TacticalClass Tactical;
};

World & TheWorld()
{
	static World world;
	return world;
}

// A 512 x 512 map with a 9 x 9 block of cells around (cx, cy), each marked
// IsPlot (the mark every visited cell loses), unmapped, and with the
// shroud picture 100. The map redraws (RedrawBitfield 0) and the view
// shows everything, so RegisterCellAsVisible works.
struct Board
{
	Board(int cx, int cy, int width = 100) : Cells(0x40000, nullptr), Storage(81)
	{
		World & world = TheWorld();
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
		SavedRedraw = MapClass::Instance.RedrawBitfield;
		MapClass::Instance.RedrawBitfield = 0;
		SavedRect = MapClass::Instance.MapRect;
		MapClass::Instance.MapRect = RectangleStruct{0, 0, width, 100};
		MapClass::InvalidCell = CellClass{};
		ZeroCellStart(MapClass::InvalidCell); // the expectations are from zeroed cells
		SavedView = DSurface::ViewBounds;
		DSurface::ViewBounds = RectangleStruct{0, 0, 20000, 20000};
		world.Tactical.TacticalPos = Point2D{-10000, 0};
		world.Tactical.VisibleCellCount = 0;
		world.Tactical.Redrawing = false;
		world.Scenario.SpecialFlags = 0;
		++Unsorted::CurrentFrame;
		for (int y = cy - 4; y <= cy + 4; ++y) {
			for (int x = cx - 4; x <= cx + 4; ++x) {
				CellClass & cell = Storage[static_cast<std::size_t>(Used++)];
				ZeroCellStart(cell); // the expectations are from zeroed cells
				cell.MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
				cell.IsoTileTypeIndex = 0xFFFF;
				cell.Visibility = 100;
				cell.Flags = kPlot;
				Cells[static_cast<std::size_t>(y * 0x200 + x)] = &cell;
			}
		}
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
		MapClass::Instance.RedrawBitfield = SavedRedraw;
		MapClass::Instance.MapRect = SavedRect;
		MapClass::InvalidCell = CellClass{};
		DSurface::ViewBounds = SavedView;
		TheWorld().Tactical.VisibleCellCount = 0;
	}
	CellClass & At(int x, int y) { return *Cells[static_cast<std::size_t>(y * 0x200 + x)]; }
	// The cells whose picture is no longer 100.
	std::set<std::pair<int, int>> Touched()
	{
		std::set<std::pair<int, int>> out;
		for (int i = 0; i < Used; ++i) {
			CellClass & cell = Storage[static_cast<std::size_t>(i)];
			if (cell.Visibility != 100) {
				out.insert({cell.MapCoords.X, cell.MapCoords.Y});
			}
		}
		return out;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
	int SavedRedraw = 0;
	RectangleStruct SavedRect;
	RectangleStruct SavedView;
};

// The table entries [0, count) laid at a centre.
std::set<std::pair<int, int>> Ring(int cx, int cy, int count)
{
	std::set<std::pair<int, int>> out;
	for (int i = 0; i < count; ++i) {
		out.insert({cx + Unsorted::CellSpreadTable[i].X, cy + Unsorted::CellSpreadTable[i].Y});
	}
	return out;
}

// The global state the reveal reads, as RevealArea2's test sets it.
struct Reveal
{
	Reveal()
	{
		SavedPlayer = HouseClass::CurrentPlayer;
		SavedMode = SessionClass::Instance.GameMode;
		SavedMPMode = SessionClass::Instance.MPGameMode;
		SavedFactor = TacticalClass::HeightToPixelFactor;
		SavedLevelHeight = MapClass::LevelHeight;
		HouseClass::CurrentPlayer = nullptr;
		SessionClass::Instance.GameMode = 0;
		SessionClass::Instance.MPGameMode = nullptr;
		TacticalClass::HeightToPixelFactor = 0.25;
		MapClass::LevelHeight = 104;
		TheWorld().Rules.RevealByHeight = false;
		TheWorld().Rules.AllyReveal = false;
	}
	~Reveal()
	{
		HouseClass::CurrentPlayer = SavedPlayer;
		SessionClass::Instance.GameMode = SavedMode;
		SessionClass::Instance.MPGameMode = SavedMPMode;
		TacticalClass::HeightToPixelFactor = SavedFactor;
		MapClass::LevelHeight = SavedLevelHeight;
	}
	HouseClass * SavedPlayer;
	int SavedMode;
	MPGameModeClass * SavedMPMode;
	double SavedFactor;
	int SavedLevelHeight;
};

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

CoordStruct CellCentre(int x, int y, int z = 0)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, z};
}

bool InBlock(int x, int y, int cx, int cy)
{
	return x >= cx - 1 && x <= cx + 1 && y >= cy - 1 && y <= cy + 1;
}

void TestPlain()
{
	Reveal reveal;
	CoordStruct const centre = CellCentre(60, 60);

	// The plain reveal (CellClass::Unshroud): the 3 x 3 block of spread 1
	// is mapped and free of fog and loses IsPlot, nothing is marked
	// revealed; a covered cell (counter 2) is flagged to be shrouded. Then
	// RevealArea3 asks about spread 4 (61 cells) around the centre.
	{
		Board board(60, 60);
		board.At(61, 60).ShroudCounter = 2;
		MapClass::Instance.RevealArea1(&centre, 1, nullptr, false, false, false, false, false);
		bool ok = true;
		for (int y = 56; y <= 64; ++y) {
			for (int x = 56; x <= 64; ++x) {
				CellClass const & cell = board.At(x, y);
				if (InBlock(x, y, 60, 60)) {
					unsigned const expected = (x == 61 && y == 60) ? kToShroud : 0u;
					ok = ok && cell.AltFlags == (kMapped | kNoFog) && cell.Flags == expected;
				} else {
					ok = ok && cell.AltFlags == 0 && cell.Flags == kPlot;
				}
			}
		}
		Check("area1: the 3 x 3 block unshrouded, the rest as it was", ok);
		CheckIs("area1: the counters are left", board.At(60, 60).ShroudCounter + board.At(61, 60).ShroudCounter, 2);
		Check("area1: then the pictures of spread 4 around the centre", board.Touched() == Ring(60, 60, 61));
	}

	// Through the radar (RadarClass::RevealFogShroud, not increasing): the
	// block is revealed at the edge and its counters go down.
	{
		Board board(60, 60);
		MapClass::Instance.RevealArea1(&centre, 1, nullptr, false, false, false, false, true);
		CellClass const & cell = board.At(59, 61);
		Check("area1, radar: revealed, mapped, counter down", (cell.Flags & kEdge) != 0 && (cell.Flags & kPlot) == 0
			&& cell.AltFlags == (kMapped | kNoFog) && cell.ShroudCounter == -1);
		Check("area1, radar: a cell outside is left", board.At(62, 60).Flags == kPlot && board.At(62, 60).ShroudCounter == 0);
	}

	// noUnshroud: the block only loses IsPlot; the pictures are still
	// worked out.
	{
		Board board(60, 60);
		MapClass::Instance.RevealArea1(&centre, 1, nullptr, false, true, false, false, false);
		bool ok = true;
		for (int y = 59; y <= 61; ++y) {
			for (int x = 59; x <= 61; ++x) {
				ok = ok && board.At(x, y).Flags == 0 && board.At(x, y).AltFlags == 0;
			}
		}
		Check("area1, noUnshroud: the block loses IsPlot only", ok && board.At(62, 60).Flags == kPlot);
		Check("area1, noUnshroud: the pictures of spread 4", board.Touched() == Ring(60, 60, 61));
	}

	// A cell mapped, free of fog and revealed all over is left (its
	// counter of 2 would get it flagged); one missing a single mark is not.
	{
		Board board(60, 60);
		CellClass & seen = board.At(60, 60);
		seen.AltFlags = kMapped | kNoFog;
		seen.Flags = kPlot | kCenter | kEdge;
		seen.ShroudCounter = 2;
		CellClass & half = board.At(60, 61);
		half.AltFlags = kMapped | kNoFog;
		half.Flags = kPlot | kEdge;
		half.ShroudCounter = 2;
		MapClass::Instance.RevealArea1(&centre, 1, nullptr, false, false, false, false, false);
		Check("area1: a cell seen all over is left (but loses IsPlot)", seen.Flags == (kCenter | kEdge));
		Check("area1: one not revealed at the centre is unshrouded", half.Flags == (kEdge | kToShroud));
	}

	// fogOnly: only a mapped cell not revealed all over has its fog lifted
	// (MapCellFoggedness marks it revealed at the edge); nothing is
	// unshrouded.
	{
		Board board(60, 60);
		CellClass & mapped = board.At(60, 60);
		mapped.AltFlags = kMapped;
		MapClass::Instance.RevealArea1(&centre, 1, nullptr, false, false, true, false, false);
		Check("area1, fog: the mapped cell is revealed at the edge", (mapped.Flags & kEdge) != 0 && mapped.AltFlags == kMapped);
		bool ok = true;
		for (int y = 59; y <= 61; ++y) {
			for (int x = 59; x <= 61; ++x) {
				ok = ok && (board.At(x, y).Flags & kPlot) == 0 && (x == 60 && y == 60 ? true : board.At(x, y).AltFlags == 0);
			}
		}
		Check("area1, fog: nothing unshrouded, every block cell loses IsPlot", ok);
	}
}

void TestEarlyReturns()
{
	Reveal reveal;
	// Radius 0, a centre off the map, a house that is not the player: not
	// even RevealArea3.
	{
		Board board(60, 60);
		CoordStruct const centre = CellCentre(60, 60);
		MapClass::Instance.RevealArea1(&centre, 0, nullptr, false, false, false, false, false);
		Check("area1: radius 0, nothing at all", board.At(60, 60).Flags == kPlot && board.Touched().empty());
	}
	{
		// Width 100: a centre with x + y of 100 is off the map.
		Board board(50, 50);
		CoordStruct const centre = CellCentre(50, 50);
		MapClass::Instance.RevealArea1(&centre, 1, nullptr, false, false, false, false, false);
		Check("area1: a centre off the map, nothing at all", board.At(51, 51).Flags == kPlot && board.Touched().empty());
	}
	{
		Board board(60, 60);
		HouseTypeClass country;
		HouseClass stranger;
		stranger.Type = &country;
		CoordStruct const centre = CellCentre(60, 60);
		MapClass::Instance.RevealArea1(&centre, 1, &stranger, false, false, false, false, false);
		Check("area1: a house without a player, nothing at all", board.At(60, 60).Flags == kPlot && board.Touched().empty());
	}
	// A radius over 10 is 10; with it RevealArea3 asks spread 13, which is
	// 11 (the 9 x 9 block, all of it).
	{
		Board board(60, 60);
		CoordStruct const centre = CellCentre(60, 60);
		MapClass::Instance.RevealArea1(&centre, 25, nullptr, false, false, false, false, false);
		CheckIs("area1: radius 25 is 10, the whole block", static_cast<long long>(board.Touched().size()), 81);
		Check("area1: radius 25, the corner unshrouded", board.At(64, 64).AltFlags == (kMapped | kNoFog));
	}
}

void TestMovedCentre()
{
	Reveal reveal;
	// A rise of 30 pixels (120 leptons at the factor 0.25) moves the centre
	// one cell up the map. Quirk kept: RevealArea3 gets the moved X and Y
	// with the height still in Z and moves the centre once more, to
	// (58, 58); of its spread 4 only the cells of the block are seen.
	Board board(60, 60);
	CoordStruct const raised = CellCentre(60, 60, 120);
	MapClass::Instance.RevealArea1(&raised, 1, nullptr, false, false, false, false, false);
	Check("area1, raised: the block moved", board.At(58, 58).AltFlags == (kMapped | kNoFog) && board.At(61, 61).AltFlags == 0);
	std::set<std::pair<int, int>> expected;
	for (std::pair<int, int> const & cell : Ring(58, 58, 61)) {
		if (cell.first >= 56 && cell.first <= 64 && cell.second >= 56 && cell.second <= 64) {
			expected.insert(cell);
		}
	}
	// (63, 58) is five cells east of (58, 58): outside spread 4.
	Check("area1, raised: the pictures around the centre moved twice", board.Touched() == expected
		&& board.At(63, 58).Visibility == 100 && board.At(62, 58).Visibility != 100 && board.At(56, 56).Visibility != 100);
}

void TestNetworkGame()
{
	Reveal reveal;
	// Width 50: the kept cells are (7, 55), (13, 61) and (113, 135). A
	// block around (13, 61) holds the second.
	Mode no(false);
	Mode yes(true);
	CoordStruct const centre = CellCentre(13, 61);
	{
		Board board(13, 61, 50);
		SessionClass::Instance.GameMode = 3;
		SessionClass::Instance.MPGameMode = &no;
		MapClass::Instance.RevealArea1(&centre, 1, nullptr, false, false, false, false, false);
		CellClass const & kept = board.At(13, 61);
		Check("area1, LAN, the mode says no: (13, Width + 11) is kept (but loses IsPlot)",
			kept.AltFlags == 0 && kept.Flags == 0);
		Check("area1, LAN, the mode says no: its neighbours are not", board.At(14, 61).AltFlags == (kMapped | kNoFog)
			&& board.At(13, 62).AltFlags == (kMapped | kNoFog));
	}
	{
		Board board(13, 61, 50);
		SessionClass::Instance.GameMode = 4;
		SessionClass::Instance.MPGameMode = &yes;
		MapClass::Instance.RevealArea1(&centre, 1, nullptr, false, false, false, false, false);
		Check("area1, Internet, the mode says yes: every cell", board.At(13, 61).AltFlags == (kMapped | kNoFog));
	}
	{
		Board board(13, 61, 50);
		SessionClass::Instance.GameMode = 5;
		SessionClass::Instance.MPGameMode = &no;
		MapClass::Instance.RevealArea1(&centre, 1, nullptr, false, false, false, false, false);
		Check("area1, skirmish, the mode says no: every cell", board.At(13, 61).AltFlags == (kMapped | kNoFog));
	}
}

} // namespace

int main()
{
	TheWorld();
	TestPlain();
	TestEarlyReturns();
	TestMovedCentre();
	TestNetworkGame();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
