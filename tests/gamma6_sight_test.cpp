// Library Gamma 6 (Ares 0.6): Sight past 10. The tables (Spread_Count,
// Spread_Table, Spread_Steps: gamemd's through its own cap, the wide
// rings and steps one cell toward the centre past it), the caps
// (Reveal_Cap, Picture_Cap) and the octagon (Sight_Circle), and
// MapClass::RevealArea1 with Sight 12 on a 41 x 41 block: the cells of
// ring 12 are seen in Gamma 6, a cell of ring 13 that gamemd's circle
// would take is not, and Gamma 5 stops at 10. The board is
// w11m_revealarea_test.cpp's.

#include "fakes.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "map/cellspread.h"
#include "map/mapclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"

#include <cstdio>
#include <cstdlib>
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

unsigned const kPlot = static_cast<unsigned>(CellFlag::IsPlot);
unsigned const kMapped = static_cast<unsigned>(AltCellFlag::Mapped);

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

int const Half = 20; // the block reaches this far from its centre

// A 512 x 512 map with a 41 x 41 block of cells around (cx, cy), each
// marked IsPlot, unmapped, with the shroud picture 100; the view shows
// everything.
struct Board
{
	Board(int cx, int cy) : Cells(0x40000, nullptr), Storage((2 * Half + 1) * (2 * Half + 1))
	{
		World & world = TheWorld();
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
		SavedRedraw = MapClass::Instance.RedrawBitfield;
		MapClass::Instance.RedrawBitfield = 0;
		SavedRect = MapClass::Instance.MapRect;
		MapClass::Instance.MapRect = RectangleStruct{0, 0, 100, 100};
		MapClass::InvalidCell = CellClass{};
		ZeroCellStart(MapClass::InvalidCell);
		SavedView = DSurface::ViewBounds;
		DSurface::ViewBounds = RectangleStruct{0, 0, 20000, 20000};
		world.Tactical.TacticalPos = Point2D{-10000, 0};
		world.Tactical.VisibleCellCount = 0;
		world.Tactical.Redrawing = false;
		world.Scenario.SpecialFlags = 0;
		++Unsorted::CurrentFrame;
		int used = 0;
		for (int y = cy - Half; y <= cy + Half; ++y) {
			for (int x = cx - Half; x <= cx + Half; ++x) {
				CellClass & cell = Storage[static_cast<std::size_t>(used++)];
				ZeroCellStart(cell);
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
	bool Seen(int x, int y) { return (Cells[static_cast<std::size_t>(y * 0x200 + x)]->AltFlags & kMapped) != 0; }
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int SavedRedraw = 0;
	RectangleStruct SavedRect;
	RectangleStruct SavedView;
};

// The global state the reveal reads, as w11m_revealarea_test.cpp sets it.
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

void Sight_12(Board & board)
{
	CoordStruct const centre{60 * 256 + 128, 60 * 256 + 128, 0};
	MapClass::Instance.RevealArea1(&centre, 12, nullptr, false, false, false, false, false);
	(void)board;
}

} // namespace

int main()
{
	TheWorld();
	Reveal reveal;

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	Check("gamma5: gamemd's caps", Library::Gamma6::Reveal_Cap() == 10 && Library::Gamma6::Picture_Cap() == 11);
	Check("gamma5: gamemd's circle", Library::Gamma6::Sight_Circle(15) == 15);
	Check("gamma5: gamemd's tables", Library::Gamma6::Spread_Table(12, 10) == Unsorted::CellSpreadTable
		&& Library::Gamma6::Spread_Steps(12, 10) == Unsorted::CellSpreadInwardStep);
	{
		Board board(60, 60);
		Sight_12(board);
		Check("gamma5: ring 10 seen", board.Seen(70, 60));
		Check("gamma5: ring 12 not (cap 10)", !board.Seen(72, 60));
	}

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Check("gamma6: the caps", Library::Gamma6::Reveal_Cap() == Library::Gamma6::Widest_Ring() - 3
		&& Library::Gamma6::Picture_Cap() == Library::Gamma6::Widest_Ring());
	Check("gamma6: gamemd's tables up to the caps", Library::Gamma6::Spread_Table(10, 10) == Unsorted::CellSpreadTable
		&& Library::Gamma6::Spread_Count(10, 10) == 309 && Library::Gamma6::Spread_Table(11, 11) == Unsorted::CellSpreadTable
		&& Library::Gamma6::Spread_Count(11, 11) == 369);
	CellStruct const * const cells = Library::Gamma6::Spread_Table(30, 10);
	CellStruct const * const steps = Library::Gamma6::Spread_Steps(30, 10);
	int const count = Library::Gamma6::Spread_Count(30, 10);
	Check("gamma6: the wide tables past them", cells != Unsorted::CellSpreadTable && steps != Unsorted::CellSpreadInwardStep
		&& count > 369 && Library::Gamma6::Spread_Count(27, 10) < count);
	bool same = true;
	for (int i = 0; i < 309; ++i) {
		same = same && cells[i].X == Unsorted::CellSpreadTable[i].X && cells[i].Y == Unsorted::CellSpreadTable[i].Y
			&& steps[i].X == Unsorted::CellSpreadInwardStep[i].X && steps[i].Y == Unsorted::CellSpreadInwardStep[i].Y;
	}
	Check("gamma6: gamemd's cells and steps through ring 10", same);
	bool inward = true;
	for (int i = 309; i < count; ++i) {
		int const x = cells[i].X;
		int const y = cells[i].Y;
		int const nx = x + steps[i].X;
		int const ny = y + steps[i].Y;
		inward = inward && (steps[i].X != 0 || steps[i].Y != 0) && std::abs(nx) <= std::abs(x) && std::abs(ny) <= std::abs(y);
	}
	Check("gamma6: every wider step goes toward the centre", inward);
	Check("gamma6: no circle past 10", Library::Gamma6::Sight_Circle(10) == 10 && Library::Gamma6::Sight_Circle(11) > 0x1000);
	{
		Board board(60, 60);
		Sight_12(board);
		Check("gamma6: ring 12 seen", board.Seen(72, 60) && board.Seen(48, 60) && board.Seen(60, 72) && board.Seen(68, 68));
		Check("gamma6: ring 13 not, though the circle would take it", !board.Seen(71, 64));
		Check("gamma6: ring 14 not", !board.Seen(74, 60));
	}

	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
