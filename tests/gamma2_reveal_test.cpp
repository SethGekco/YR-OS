// Library Gamma 2 (Ares 0.2): Type=PsychicReveal's SW.Range= (the area,
// past gamemd's cap of 10) and SW.Sound= (in place of the type's own
// sound); Psychic_Reveal and Sound_Given. The board and the reveal state
// as in w8a_fog_test.cpp.

#include "fakes.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "tactical/tacticalclass.h"

#include <cstdio>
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

unsigned const kEdge = static_cast<unsigned>(CellFlag::EdgeRevealed);
unsigned const kPlot = static_cast<unsigned>(CellFlag::IsPlot);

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

struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(2048)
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
		for (int y = 85; y <= 115; ++y) {
			for (int x = 85; x <= 115; ++x) {
				CellClass & cell = Storage[static_cast<std::size_t>(Used++)];
				ZeroCellStart(cell);
				cell.MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
				cell.IsoTileTypeIndex = 0xFFFF;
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
	bool Uncovered(int x, int y) const
	{
		return (Cells[static_cast<std::size_t>(y * 0x200 + x)]->Flags & kEdge) != 0;
	}
	// Whether exactly the board's legal cells `inside` names are uncovered.
	template<class Inside>
	bool Exactly(Inside inside) const
	{
		for (int y = 85; y <= 115; ++y) {
			for (int x = 85; x <= 115; ++x) {
				CellStruct const cell{static_cast<short>(x), static_cast<short>(y)};
				bool const want = MapClass::Instance.CoordinatesLegal(cell) && inside(x - 100, y - 100);
				if (Uncovered(x, y) != want) {
					std::printf("  cell %d,%d: %d\n", x, y, Uncovered(x, y) ? 1 : 0);
					return false;
				}
			}
		}
		return true;
	}
	int Count() const
	{
		int count = 0;
		for (int y = 85; y <= 115; ++y) {
			for (int x = 85; x <= 115; ++x) {
				count += Uncovered(x, y) ? 1 : 0;
			}
		}
		return count;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
	int SavedRedraw = 0;
	RectangleStruct SavedRect;
	RectangleStruct SavedView;
};

struct Reveal
{
	Reveal()
	{
		SavedPlayer = HouseClass::CurrentPlayer;
		SavedMode = SessionClass::Instance.GameMode;
		SavedMPMode = SessionClass::Instance.MPGameMode;
		SavedFactor = TacticalClass::HeightToPixelFactor;
		SavedLevelHeight = MapClass::LevelHeight;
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

void TestReveal()
{
	TheWorld();
	Reveal reveal;
	SuperWeaponTypeClass & plain = *new SuperWeaponTypeClass("G2REVEAL"); // kept, as the other tests' types
	SuperWeaponTypeClass & wide = *new SuperWeaponTypeClass("G2WIDEREVEAL");
	SuperWeaponTypeClass & box = *new SuperWeaponTypeClass("G2BOXREVEAL");
	for (SuperWeaponTypeClass * type : {&plain, &wide, &box}) {
		type->Type = 11;
	}
	CCINIClass ini;
	ini.WriteString("G2WIDEREVEAL", "SW.Range", "12");
	ini.WriteString("G2WIDEREVEAL", "SW.Sound", "G2NOSUCHSOUND");
	ini.WriteString("G2BOXREVEAL", "SW.Range", "3,2");
	auto const read = [&]() {
		for (SuperWeaponTypeClass * type : {&plain, &wide, &box}) {
			Library::Read_Super_Weapon_Type(type, &ini);
		}
	};
	HouseClass & firer = *new HouseClass; // kept
	HouseClass & other = *new HouseClass;
	firer.ArrayIndex = 8;
	other.ArrayIndex = 9;
	firer.Type = new HouseTypeClass("G2REVEALER"); // kept
	other.Type = new HouseTypeClass("G2WATCHER");
	SuperClass super{};
	super.Owner = &firer;
	HouseClass::CurrentPlayer = &firer;
	CoordStruct const centre{100 * 256 + 128, 100 * 256 + 128, 0};

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	read();
	super.Type = &wide;
	{
		Board board;
		Check("gamma1: gamemd's reveal", !Library::Gamma2::Psychic_Reveal(&super, centre)
			&& !Library::Gamma2::Sound_Given(&wide) && board.Count() == 0);
	}

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	read();
	super.Type = &plain;
	{
		Board board;
		Check("no SW.Range=: gamemd's reveal, its sound", !Library::Gamma2::Psychic_Reveal(&super, centre)
			&& !Library::Gamma2::Sound_Given(&plain) && board.Count() == 0);
	}
	super.Type = &wide;
	{
		Board board;
		Check("SW.Range=12: answered", Library::Gamma2::Psychic_Reveal(&super, centre));
		Check("SW.Range=12: the circle, past 10", board.Exactly([](int dx, int dy) { return dx * dx + dy * dy <= 144; }));
		Check("SW.Range=12: 12 cells off uncovered", board.Uncovered(112, 100) && board.Uncovered(100, 88));
		Check("SW.Sound= given (a name no sound has)", Library::Gamma2::Sound_Given(&wide));
	}
	super.Type = &box;
	{
		Board board;
		Library::Gamma2::Psychic_Reveal(&super, centre);
		Check("SW.Range=3,2: the rectangle", board.Exactly([](int dx, int dy) {
			return dx >= -1 && dx <= 1 && dy >= -1 && dy <= 0;
		}));
		CheckIs("SW.Range=3,2: six cells", board.Count(), 6);
	}
	HouseClass::CurrentPlayer = &other;
	super.Type = &wide;
	{
		Board board;
		Check("another player's weapon: answered, nothing uncovered here",
			Library::Gamma2::Psychic_Reveal(&super, centre) && board.Count() == 0);
		firer.RadarVisibleTo = 1u << (other.Type->ArrayIndex & 0x1F);
		Library::Gamma2::Psychic_Reveal(&super, centre);
		Check("one revealing for the player: uncovered", board.Uncovered(112, 100));
		firer.RadarVisibleTo = 0;
	}
	Library::Clear();
}

} // namespace

int main()
{
	TestReveal();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
