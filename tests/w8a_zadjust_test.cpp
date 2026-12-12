// VERIFIES 0x704350 (TechnoClass::GetZAdjustment)
// VERIFIES 0x4DAFC0 (FootClass::GetZAdjustment)
// Slot 187, the depth fudge of an object's picture: TechnoClass's body
// (the height's share, the tethered vehicle, the harvester on a refinery,
// rocks, slopes, tall tile pictures) and FootClass's (the type's ZFudge
// values and the locomotor on top). Expected values are worked out by hand
// from the pseudocode and the disassembly; the fakes answer slot 187 with a
// recorded value, so both bodies are called by their qualified names.
#include "fakes.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "tube/tubeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <vector>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void CheckIs(char const * what, int got, int expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %d, expected %d\n", what, got, expected);
		++failures;
	}
}

struct World
{
	World()
	{
		ScenarioClass::Instance = &Scenario;
		RulesClass::Instance = &Rules;
	}
	ScenarioClass Scenario;
	RulesClass Rules;
	HouseClass House;
};

World & TheWorld()
{
	static World world;
	return world;
}

// A 512 x 512 map with cells only where the test asks for them.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(64)
	{
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}
	CellClass & At(int x, int y)
	{
		CellClass *& slot = Cells[static_cast<std::size_t>(y * 0x200 + x)];
		if (slot == nullptr) {
			slot = &Storage[static_cast<std::size_t>(Used++)];
			slot->MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
			slot->IsoTileTypeIndex = 0xFFFF;
		}
		return *slot;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
};

// A tile file of two cells made by hand: 60 by 30, each cell either plain
// or with an extra picture of the given rise.
struct HandFile
{
	IsoTileFile Header;
	IsoTileCellImage * Cells[2];
	IsoTileCellImage Images[2];

	void Make(int riseOfFirst, int riseOfSecond)
	{
		Header.CellsAcross = 2;
		Header.CellsDown = 1;
		Header.CellWidth = 60;
		Header.CellHeight = 30;
		int const rises[2] = {riseOfFirst, riseOfSecond};
		for (int index = 0; index < 2; ++index) {
			Cells[index] = &Images[index];
			Images[index].Flags = rises[index] != 0 ? 1u : 0u;
			Images[index].Y = rises[index] + 3;
			Images[index].ExtraY = 3;
		}
	}
};

// The eight cells around 10,10 and the cell itself.
constexpr int X = 10;
constexpr int Y = 10;

struct Ground
{
	explicit Ground(Board & board)
		: Here(board.At(X, Y)), North(board.At(X, Y - 1)), NorthEast(board.At(X + 1, Y - 1)), East(board.At(X + 1, Y)),
		  SouthEast(board.At(X + 1, Y + 1)), South(board.At(X, Y + 1)), SouthWest(board.At(X - 1, Y + 1)),
		  West(board.At(X - 1, Y)), NorthWest(board.At(X - 1, Y - 1))
	{
	}
	CellClass & Here;
	CellClass & North;
	CellClass & NorthEast;
	CellClass & East;
	CellClass & SouthEast;
	CellClass & South;
	CellClass & SouthWest;
	CellClass & West;
	CellClass & NorthWest;
};

template<class T>
void Stand(T & object, int z = 0)
{
	object.Location = CoordStruct{X * 256 + 128, Y * 256 + 128, z};
}

template<class T>
void Face(T & object, unsigned raw)
{
	object.PrimaryFacing.DesiredFacing.Raw = static_cast<unsigned short>(raw);
	object.PrimaryFacing.ROT.Raw = 0; // no turn in progress: Current() is the desired facing
}

// 0x704350
void TestTechno(Board & board)
{
	Ground ground(board);

	Check("the three fudges as the executable holds them", TechnoClass::ZAdjustBehindRock == 3
		&& TechnoClass::ZAdjustNearSlope == -1 && TechnoClass::ZAdjustOnSlope == -1);
	// Values that tell the answers apart.
	TechnoClass::ZAdjustNearSlope = 20;
	TechnoClass::ZAdjustOnSlope = 30;

	static IsometricTileTypeClass noFile;   // index 0: no image
	static IsometricTileTypeClass tallTile; // index 1: cell 0 plain, cell 1 rises 7 (37 high)
	static IsometricTileTypeClass edgeTile; // index 2: cell 0 rises 6 (36 high), cell 1 plain
	static IsometricTileTypeClass clearTile; // index 3: cell 0 rises 10
	static HandFile tallFile, edgeFile, clearFile;
	tallFile.Make(0, 7);
	edgeFile.Make(6, 0);
	clearFile.Make(10, 0);
	tallTile.Image = reinterpret_cast<SHPStruct *>(&tallFile);
	edgeTile.Image = reinterpret_cast<SHPStruct *>(&edgeFile);
	clearTile.Image = reinterpret_cast<SHPStruct *>(&clearFile);
	DynamicVectorClass<IsometricTileTypeClass *> & tiles = IsometricTileTypeClass::Array;
	IsometricTileTypeClass ** const savedItems = tiles.Items;
	int const savedCount = tiles.Count;
	int const savedCapacity = tiles.Capacity;
	bool const savedAllocated = tiles.IsAllocated;
	IsometricTileTypeClass * items[4] = {&noFile, &tallTile, &edgeTile, &clearTile};
	tiles.Items = items;
	tiles.Count = 4;
	tiles.Capacity = 4;
	tiles.IsAllocated = false;
	int const savedClear = IsometricTileTypeClass::ClearTile;
	Check("ClearTile before a theater is loaded", savedClear == -1);

	static OverlayTypeClass rock;
	static OverlayTypeClass crate;
	rock.IsARock = true;
	// The loading constructor lists nothing: the test fills the array.
	OverlayTypeClass::Array.Clear();
	OverlayTypeClass::Array.AddItem(&crate);
	OverlayTypeClass::Array.AddItem(&rock);
	int const crateIndex = 0;
	int const rockIndex = 1;

	// The height's share: -AdjustForZ. With a factor of 0.5: 100 leptons
	// are 50 pixels; 800 are 400 plus the 1 added from 728 on.
	{
		FakeTechno techno(AbstractType::Infantry);
		Stand(techno);
		Face(techno, 0);
		CheckIs("flat, facing north", techno.TechnoClass::GetZAdjustment(), -1);
		Stand(techno, 100);
		CheckIs("100 leptons up", techno.TechnoClass::GetZAdjustment(), -51);
		Stand(techno, 800);
		CheckIs("800 leptons up", techno.TechnoClass::GetZAdjustment(), -402);
		Stand(techno, 727);
		CheckIs("727 leptons up", techno.TechnoClass::GetZAdjustment(), -365); // 363.5 + 0.5 = 364
		Stand(techno, 728);
		CheckIs("728 leptons up", techno.TechnoClass::GetZAdjustment(), -366); // 364 + 1 + 0.5 = 365
	}

	// Slopes around and under.
	{
		FakeTechno techno(AbstractType::Infantry);
		Stand(techno);
		Face(techno, 0); // north: ahead NE, NW, N; behind S, SE, SW
		ground.East.SlopeIndex = 1;
		CheckIs("north: a slope east is neither ahead nor behind", techno.TechnoClass::GetZAdjustment(), -1);
		ground.West.SlopeIndex = 1;
		CheckIs("north: nor is one west", techno.TechnoClass::GetZAdjustment(), -1);
		ground.East.SlopeIndex = 0;
		ground.West.SlopeIndex = 0;
		CellClass * const around[6] = {&ground.NorthEast, &ground.NorthWest, &ground.North, &ground.South, &ground.SouthEast,
			&ground.SouthWest};
		for (CellClass * const cell : around) {
			cell->SlopeIndex = 7;
			CheckIs("north: a slope ahead or behind", techno.TechnoClass::GetZAdjustment(), 20);
			cell->SlopeIndex = 0;
		}
		// Facing east (0x4000): ahead SE, NE, E; behind W, SW, NW. North
		// and south are beside.
		Face(techno, 0x4000);
		ground.North.SlopeIndex = 1;
		ground.South.SlopeIndex = 1;
		CheckIs("east: slopes north and south are beside", techno.TechnoClass::GetZAdjustment(), -1);
		ground.North.SlopeIndex = 0;
		ground.South.SlopeIndex = 0;
		ground.West.SlopeIndex = 1;
		CheckIs("east: a slope west is behind", techno.TechnoClass::GetZAdjustment(), 20);
		ground.West.SlopeIndex = 0;
		// Facing north-east (0x2000): ahead E, N, NE; behind SW, S, W.
		Face(techno, 0x2000);
		CheckIs("north-east, flat", techno.TechnoClass::GetZAdjustment(), -1);
		ground.SouthEast.SlopeIndex = 1;
		ground.NorthWest.SlopeIndex = 1;
		CheckIs("north-east: slopes south-east and north-west are beside", techno.TechnoClass::GetZAdjustment(), -1);
		ground.SouthEast.SlopeIndex = 0;
		ground.NorthWest.SlopeIndex = 0;
		ground.East.SlopeIndex = 1;
		CheckIs("north-east: a slope east is ahead", techno.TechnoClass::GetZAdjustment(), 20);
		ground.East.SlopeIndex = 0;

		// On a slope.
		Face(techno, 0);
		ground.Here.SlopeIndex = 3;
		CheckIs("on a slope", techno.TechnoClass::GetZAdjustment(), 30);
		ground.North.SlopeIndex = 1;
		CheckIs("on a slope beside another: the neighbour's value", techno.TechnoClass::GetZAdjustment(), 20);
		ground.North.SlopeIndex = 0;

		// Rocks, only for an object on a slope: south, then east, then
		// south-east, and only the first cell with any overlay counts.
		ground.South.OverlayTypeIndex = rockIndex;
		CheckIs("on a slope, a rock south: 3 - 1", techno.TechnoClass::GetZAdjustment(), 2);
		ground.North.SlopeIndex = 1;
		CheckIs("the rock comes before the slopes around", techno.TechnoClass::GetZAdjustment(), 2);
		ground.North.SlopeIndex = 0;
		Stand(techno, 100);
		CheckIs("the rock, 100 leptons up", techno.TechnoClass::GetZAdjustment(), -48);
		Stand(techno);
		ground.South.OverlayTypeIndex = crateIndex;
		ground.East.OverlayTypeIndex = rockIndex;
		ground.SouthEast.OverlayTypeIndex = rockIndex;
		CheckIs("another overlay south hides the rocks east and south-east", techno.TechnoClass::GetZAdjustment(), 30);
		ground.South.OverlayTypeIndex = -1;
		CheckIs("a rock east", techno.TechnoClass::GetZAdjustment(), 2);
		ground.East.OverlayTypeIndex = crateIndex;
		CheckIs("another overlay east hides the rock south-east", techno.TechnoClass::GetZAdjustment(), 30);
		ground.East.OverlayTypeIndex = -1;
		CheckIs("a rock south-east", techno.TechnoClass::GetZAdjustment(), 2);
		ground.SouthEast.OverlayTypeIndex = crateIndex;
		CheckIs("another overlay south-east", techno.TechnoClass::GetZAdjustment(), 30);
		ground.Here.SlopeIndex = 0;
		ground.SouthEast.OverlayTypeIndex = rockIndex;
		ground.South.OverlayTypeIndex = rockIndex;
		CheckIs("on flat ground the rocks are not looked at", techno.TechnoClass::GetZAdjustment(), -1);
		ground.SouthEast.OverlayTypeIndex = -1;
		ground.South.OverlayTypeIndex = -1;
	}

	// Tall tile pictures on flat ground.
	{
		FakeTechno techno(AbstractType::Infantry);
		Stand(techno);
		Face(techno, 0); // north: the cells behind (S, SE, SW)
		ground.South.IsoTileTypeIndex = 1;
		CheckIs("north: the tile south, its plain cell", techno.TechnoClass::GetZAdjustment(), -1);
		ground.South.SubTileIndex = 1; // +0x11A: the tile's second cell, 37 high
		CheckIs("north: a tall picture south", techno.TechnoClass::GetZAdjustment(), -2);
		ground.South.SubTileIndex = 3; // taken modulo the two cells
		CheckIs("north: the sub-tile wraps", techno.TechnoClass::GetZAdjustment(), -2);
		ground.South.SubTileIndex = static_cast<char>(0x81); // an unsigned byte: 129, odd
		CheckIs("north: the sub-tile is unsigned", techno.TechnoClass::GetZAdjustment(), -2);
		ground.South.SubTileIndex = 1;
		Stand(techno, 100);
		CheckIs("north: a tall picture south, 100 leptons up", techno.TechnoClass::GetZAdjustment(), -52);
		Stand(techno);
		ground.Here.Flags |= static_cast<unsigned>(CellFlag::DrawDarkenIfInAir);
		CheckIs("the object's cell has flag 0x10000", techno.TechnoClass::GetZAdjustment(), -1);
		ground.Here.Flags = 0;
		ground.SouthWest.Flags = 0x10000;
		CheckIs("one of the three cells has flag 0x10000", techno.TechnoClass::GetZAdjustment(), -1);
		ground.SouthWest.Flags = 0;
		ground.North.Flags = 0x10000;
		CheckIs("a cell ahead with the flag does not count facing north", techno.TechnoClass::GetZAdjustment(), -2);
		ground.North.Flags = 0;
		ground.South.IsoTileTypeIndex = 2;
		ground.South.SubTileIndex = 0;
		CheckIs("36 high is not tall", techno.TechnoClass::GetZAdjustment(), -1);
		ground.South.IsoTileTypeIndex = 0;
		CheckIs("a tile without a file", techno.TechnoClass::GetZAdjustment(), -1);
		ground.South.IsoTileTypeIndex = 0xFFFF;
		ground.SouthEast.IsoTileTypeIndex = 1;
		ground.SouthEast.SubTileIndex = 1;
		CheckIs("north: a tall picture south-east", techno.TechnoClass::GetZAdjustment(), -2);
		ground.SouthEast.IsoTileTypeIndex = 0xFFFF;
		ground.SouthWest.IsoTileTypeIndex = 1;
		ground.SouthWest.SubTileIndex = 1;
		CheckIs("north: a tall picture south-west", techno.TechnoClass::GetZAdjustment(), -2);
		ground.SouthWest.IsoTileTypeIndex = 0xFFFF;
		ground.North.IsoTileTypeIndex = 1;
		ground.North.SubTileIndex = 1;
		ground.NorthEast.IsoTileTypeIndex = 1;
		ground.NorthEast.SubTileIndex = 1;
		ground.East.IsoTileTypeIndex = 1;
		ground.East.SubTileIndex = 1;
		CheckIs("north: tall pictures ahead and beside do not count", techno.TechnoClass::GetZAdjustment(), -1);
		// 0xF000 rounds up to north as well, 0x1000 is north-east.
		Face(techno, 0xF000);
		ground.South.IsoTileTypeIndex = 1;
		ground.South.SubTileIndex = 1;
		CheckIs("0xF000 is north", techno.TechnoClass::GetZAdjustment(), -2);
		Face(techno, 0x1000);
		CheckIs("0x1000 is a diagonal: no tile is looked at", techno.TechnoClass::GetZAdjustment(), -1);
		Face(techno, 0xE000);
		CheckIs("0xE000 is a diagonal", techno.TechnoClass::GetZAdjustment(), -1);
		// West (0xC000): the cells behind are E, NE, SE.
		Face(techno, 0xC000);
		CheckIs("west: a tall picture east", techno.TechnoClass::GetZAdjustment(), -2);
		ground.East.IsoTileTypeIndex = 0xFFFF;
		CheckIs("west: a tall picture north-east", techno.TechnoClass::GetZAdjustment(), -2);
		ground.NorthEast.IsoTileTypeIndex = 0xFFFF;
		CheckIs("west: south and north are beside", techno.TechnoClass::GetZAdjustment(), -1);
		Face(techno, 0xB000);
		CheckIs("0xB000 is west", techno.TechnoClass::GetZAdjustment(), -1);
		ground.SouthEast.IsoTileTypeIndex = 1;
		ground.SouthEast.SubTileIndex = 1;
		CheckIs("west: a tall picture south-east", techno.TechnoClass::GetZAdjustment(), -2);
		ground.SouthEast.IsoTileTypeIndex = 0xFFFF;
		// South (0x8000): the cells ahead, SW, SE, S.
		Face(techno, 0x8000);
		CheckIs("south: a tall picture south is ahead", techno.TechnoClass::GetZAdjustment(), -2);
		ground.South.IsoTileTypeIndex = 0xFFFF;
		CheckIs("south: a tall picture north is behind", techno.TechnoClass::GetZAdjustment(), -1);
		ground.North.IsoTileTypeIndex = 0xFFFF;
		// East (0x4000): the cells ahead, SE, NE, E.
		Face(techno, 0x4000);
		ground.NorthEast.IsoTileTypeIndex = 1;
		CheckIs("east: a tall picture north-east is ahead", techno.TechnoClass::GetZAdjustment(), -2);
		ground.NorthEast.IsoTileTypeIndex = 0xFFFF;
		ground.West.IsoTileTypeIndex = 1;
		ground.West.SubTileIndex = 1;
		CheckIs("east: a tall picture west is behind", techno.TechnoClass::GetZAdjustment(), -1);
		ground.West.IsoTileTypeIndex = 0xFFFF;

		// A cell without a tile (0xFFFF or 0xFF) shows the first cell of
		// the theater's ClearTile.
		Face(techno, 0);
		ground.South.SubTileIndex = 1;
		IsometricTileTypeClass::ClearTile = 3;
		CheckIs("no tile: the clear tile's first cell, 40 high", techno.TechnoClass::GetZAdjustment(), -2);
		ground.South.IsoTileTypeIndex = 0xFF;
		ground.SouthEast.IsoTileTypeIndex = 0;
		ground.SouthWest.IsoTileTypeIndex = 0;
		CheckIs("0xFF is no tile either", techno.TechnoClass::GetZAdjustment(), -2);
		IsometricTileTypeClass::ClearTile = 1;
		CheckIs("no tile: the sub-tile is 0 whatever the cell holds", techno.TechnoClass::GetZAdjustment(), -1);
		IsometricTileTypeClass::ClearTile = -1;
		CheckIs("no clear tile: a tile without a file", techno.TechnoClass::GetZAdjustment(), -1);
		// A tile index past the array counts as a tile without a file.
		ground.South.IsoTileTypeIndex = 40;
		CheckIs("a tile index past the array", techno.TechnoClass::GetZAdjustment(), -1);
		ground.South.IsoTileTypeIndex = 0xFFFF;
		ground.SouthEast.IsoTileTypeIndex = 0xFFFF;
		ground.SouthWest.IsoTileTypeIndex = 0xFFFF;
		ground.South.SubTileIndex = 0;
		ground.SouthEast.SubTileIndex = 0;
		ground.SouthWest.SubTileIndex = 0;
		ground.North.SubTileIndex = 0;
		ground.NorthEast.SubTileIndex = 0;
		ground.East.SubTileIndex = 0;
		ground.West.SubTileIndex = 0;
	}

	// A vehicle: the tether and the refinery.
	{
		static UnitTypeClass tankType;
		static BuildingTypeClass factoryType;
		FakeUnit tank;
		tank.Type = &tankType;
		Stand(tank);
		Face(tank, 0);
		FakeBuilding factory;
		factory.Type = &factoryType;
		factory.CurrentMission = Mission::Unload;
		CheckIs("a vehicle on flat ground", tank.TechnoClass::GetZAdjustment(), -1);
		tank.RadioLinks.Items[0] = &factory;
		CheckIs("in contact but not tethered", tank.TechnoClass::GetZAdjustment(), -1);
		tank.IsTether = true;
		CheckIs("tethered to an unloading building", tank.TechnoClass::GetZAdjustment(), -3);
		Stand(tank, 100);
		CheckIs("tethered, 100 leptons up", tank.TechnoClass::GetZAdjustment(), -53);
		Stand(tank);
		ground.Here.SlopeIndex = 2;
		CheckIs("the tether comes before the slope", tank.TechnoClass::GetZAdjustment(), -3);
		ground.Here.SlopeIndex = 0;
		factory.CurrentMission = Mission::Guard;
		CheckIs("tethered to a building doing something else", tank.TechnoClass::GetZAdjustment(), -1);
		FakeTechno carrier(AbstractType::Unit);
		carrier.CurrentMission = Mission::Unload;
		tank.RadioLinks.Items[0] = &carrier;
		CheckIs("tethered to an unloading vehicle", tank.TechnoClass::GetZAdjustment(), -1);
		// The original asks the contact without looking whether there is
		// one; no contact counts as no building here.
		tank.RadioLinks.Items[0] = nullptr;
		CheckIs("tethered to nothing", tank.TechnoClass::GetZAdjustment(), -1);

		// Any other kind does not look at the tether.
		FakeTechno soldier(AbstractType::Infantry);
		Stand(soldier);
		Face(soldier, 0);
		factory.CurrentMission = Mission::Unload;
		soldier.RadioLinks.Items[0] = &factory;
		soldier.IsTether = true;
		CheckIs("tethered infantry", soldier.TechnoClass::GetZAdjustment(), -1);
		soldier.RadioLinks.Items[0] = nullptr;

		// The harvester on a refinery's cell.
		tank.IsTether = false;
		ground.Here.FirstObject = &factory;
		factoryType.Refinery = true;
		bool const savedActive = Game::IsActive;
		Game::IsActive = true;
		CheckIs("a tank on a refinery's cell", tank.TechnoClass::GetZAdjustment(), -1);
		tankType.Harvester = true;
		CheckIs("a harvester on a refinery's cell", tank.TechnoClass::GetZAdjustment(), -14);
		Stand(tank, 100);
		CheckIs("the harvester, 100 leptons up", tank.TechnoClass::GetZAdjustment(), -64);
		Stand(tank);
		factoryType.Refinery = false;
		CheckIs("a harvester on another building's cell", tank.TechnoClass::GetZAdjustment(), -1);
		factoryType.Refinery = true;
		// The tether is asked first.
		tank.IsTether = true;
		tank.RadioLinks.Items[0] = &factory;
		CheckIs("a tethered harvester in an unloading refinery", tank.TechnoClass::GetZAdjustment(), -3);
		factory.CurrentMission = Mission::Guard;
		CheckIs("a tethered harvester in an idle refinery", tank.TechnoClass::GetZAdjustment(), -14);
		tank.RadioLinks.Items[0] = nullptr;
		tank.IsTether = false;
		ground.Here.FirstObject = nullptr;
		CheckIs("a harvester on open ground", tank.TechnoClass::GetZAdjustment(), -1);
		Game::IsActive = savedActive;
		tankType.Harvester = false;
		factoryType.Refinery = false;
	}

	OverlayTypeClass::Array.Clear();
	IsometricTileTypeClass::ClearTile = savedClear;
	tiles.Items = savedItems;
	tiles.Count = savedCount;
	tiles.Capacity = savedCapacity;
	tiles.IsAllocated = savedAllocated;
	tallTile.Image = nullptr;
	edgeTile.Image = nullptr;
	clearTile.Image = nullptr;
	TechnoClass::ZAdjustNearSlope = -1;
	TechnoClass::ZAdjustOnSlope = -1;
}

struct Lifted : FakeLocomotion
{
	int OPENYR_SYSTEM_CALL Z_Adjust() override { return Lift; }
	int Lift = 0;
};

// 0x4DAFC0
void TestFoot(Board & board)
{
	Ground ground(board);
	CellClass & twoNorth = board.At(X, Y - 2);
	CellClass & twoWest = board.At(X - 2, Y);
	CellClass & twoSouthEast = board.At(X + 2, Y + 2);
	(void)twoWest;
	(void)twoSouthEast;

	static InfantryTypeClass type;
	type.ZFudgeCliff = 5;
	type.ZFudgeColumn = 3;
	type.ZFudgeTunnel = 9;
	type.ZFudgeBridge = 4;
	int const savedBridgeSet = IsometricTileTypeClass::BridgeSet;
	IsometricTileTypeClass::BridgeSet = 100;
	// A cell's tube index counts only below the number of tubes.
	int const savedTubes = TubeClass::ArrayCount;
	TubeClass::ArrayCount = 1;

	FakeFoot foot(AbstractType::Infantry);
	foot.TypePtr = &type;
	Stand(foot);
	Face(foot, 0);
	foot.ZAdjustment = 1000; // the fake's own answer, never part of the body's
	CheckIs("plain ground: the techno's answer alone", foot.FootClass::GetZAdjustment(), -1);
	Stand(foot, 100);
	CheckIs("100 leptons up", foot.FootClass::GetZAdjustment(), -51);
	Stand(foot);

	// The locomotor's share.
	static Lifted locomotor;
	locomotor.Lift = 7;
	foot.Locomotor = &locomotor;
	CheckIs("the locomotor adds 7", foot.FootClass::GetZAdjustment(), 6);
	locomotor.Lift = -20;
	CheckIs("the locomotor takes 20", foot.FootClass::GetZAdjustment(), -21);
	locomotor.Lift = 0;

	// A cliff behind: four levels up one step south-east counts 2.
	ground.SouthEast.Level = 4;
	CheckIs("a cliff one step south-east: 2 * ZFudgeCliff", foot.FootClass::GetZAdjustment(), 9);
	type.ZFudgeCliff = -5;
	CheckIs("a negative fudge loses to the bridge's 0", foot.FootClass::GetZAdjustment(), -1);
	type.ZFudgeCliff = 5;

	// A bridge head under the object: ZFudgeBridge, and the bridge tiles
	// behind (south or east 1, south-east 1 more) times ZFudgeColumn.
	ground.Here.Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	CheckIs("at a bridge head with the cliff: the larger, 10", foot.FootClass::GetZAdjustment(), 9);
	ground.SouthEast.Level = 0;
	CheckIs("at a bridge head: ZFudgeBridge", foot.FootClass::GetZAdjustment(), 3);
	type.ZFudgeBridge = -4;
	CheckIs("a negative bridge fudge: the column's 0 wins", foot.FootClass::GetZAdjustment(), -1);
	type.ZFudgeBridge = 4;
	ground.South.IsoTileTypeIndex = 106;
	CheckIs("one bridge tile behind: 3 is less than the bridge's 4", foot.FootClass::GetZAdjustment(), 3);
	ground.SouthEast.IsoTileTypeIndex = 107;
	CheckIs("two bridge tiles behind: 6", foot.FootClass::GetZAdjustment(), 5);
	ground.Here.Flags = 0;
	CheckIs("the tiles without the bridge head", foot.FootClass::GetZAdjustment(), -1);
	ground.South.IsoTileTypeIndex = 0xFFFF;
	ground.SouthEast.IsoTileTypeIndex = 0xFFFF;

	// A tunnel mouth: the object's cell and the cell two steps north are
	// tunnel tiles.
	ground.Here.TubeIndex = 0;
	ground.Here.Land = LandType::Tunnel;
	CheckIs("a tunnel tile alone is no mouth", foot.FootClass::GetZAdjustment(), -1);
	twoNorth.TubeIndex = 0;
	twoNorth.Land = LandType::Tunnel;
	CheckIs("at a tunnel mouth: ZFudgeTunnel", foot.FootClass::GetZAdjustment(), 8);
	ground.SouthEast.Level = 4;
	CheckIs("tunnel 9 against cliff 10", foot.FootClass::GetZAdjustment(), 9);
	type.ZFudgeTunnel = 12;
	CheckIs("tunnel 12 against cliff 10", foot.FootClass::GetZAdjustment(), 11);
	locomotor.Lift = 100;
	CheckIs("everything together", foot.FootClass::GetZAdjustment(), 111);
	ground.Here.SlopeIndex = 1;
	TechnoClass::ZAdjustOnSlope = -6;
	CheckIs("on a slope: the techno's share changes", foot.FootClass::GetZAdjustment(), 106);
	TechnoClass::ZAdjustOnSlope = -1;
	ground.Here.SlopeIndex = 0;
	ground.SouthEast.Level = 0;
	ground.Here.TubeIndex = -1;
	ground.Here.Land = LandType::Clear;
	twoNorth.TubeIndex = -1;
	twoNorth.Land = LandType::Clear;

	foot.Locomotor = nullptr;
	TubeClass::ArrayCount = savedTubes;
	IsometricTileTypeClass::BridgeSet = savedBridgeSet;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	World & world = TheWorld();
	(void)world;
	double const savedFactor = TacticalClass::HeightToPixelFactor;
	TacticalClass::HeightToPixelFactor = 0.5;
	CellStruct const savedInvalid = MapClass::InvalidCell.MapCoords;
	{
		Board board;
		TestTechno(board);
		TestFoot(board);
	}
	MapClass::InvalidCell.MapCoords = savedInvalid;
	TacticalClass::HeightToPixelFactor = savedFactor;

	if (failures == 0) {
		std::printf("ok\n");
		return 0;
	}
	return 1;
}
