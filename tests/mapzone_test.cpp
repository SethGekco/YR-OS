// VERIFIES 0x56D230 (MapClass::GetMovementZoneType), VERIFIES 0x49F420
// (MapClass::GetRandomCoordsNear), VERIFIES 0x4AA2B0 (MapClass::NextObject)
// and VERIFIES 0x5880A0 (MapClass::FindFirstFirestorm).
//
// Expected values by hand from the pseudocode and disassembly. For
// GetRandomCoordsNear the table sines involved are exact quarter and
// eighth turns: sin 0, +-1, the float 0.707106769084930419921875, and the
// two residual entries Sin[4096] = +1.2246e-16 and Sin[8192] = -2.4493e-16
// (src/runtime/math.cpp), whose products pull a whole number just below
// itself before the truncation (worked out by hand; see each check).
#include "alpha2_rail.h"
#include "fakes.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "scenario/scenarioclass.h"

#include <cstdio>
#include <memory>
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

// A 0x40000-entry map with cells only where the test puts them.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(256)
	{
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}
	CellClass & Put(short x, short y)
	{
		CellClass & cell = Storage[static_cast<std::size_t>(Used++)];
		cell.MapCoords = CellStruct{x, y};
		Cells[static_cast<std::size_t>(y * 0x200 + x)] = &cell;
		return cell;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
};

void TestMovementZone()
{
	Board board;
	// The zone tables live on a map of their own, to show the cells come
	// from the global map and the tables from `this`.
	auto zones = std::make_unique<MapClass>();
	zones->MapRect = RectangleStruct{0, 0, 10, 20};  // stride 10 + 1 + 20 = 31
	std::vector<CellLevelPassabilityStruct> entries(2000);
	for (int i = 0; i < 2000; ++i) {
		entries[static_cast<std::size_t>(i)].ZoneArrayIndex = static_cast<unsigned short>(i % 50);
	}
	zones->LevelAndPassability = entries.data();
	zones->ValidMapCellCount = 2000;
	std::vector<std::vector<unsigned short>> tables(13, std::vector<unsigned short>(50));
	for (int zone = 0; zone < 13; ++zone) {
		for (int i = 0; i < 50; ++i) {
			tables[static_cast<std::size_t>(zone)][static_cast<std::size_t>(i)]
				= static_cast<unsigned short>(zone * 100 + i);
		}
		zones->MovementZones[zone] = tables[static_cast<std::size_t>(zone)].data();
	}

	// Plain: cell (3, 4) is entry 31 * 4 + 3 = 127, zone index 27.
	Check("zone: plain cell", zones->GetMovementZoneType(CellStruct{3, 4}, MovementZone::Infantry, false) == 727);
	Check("zone: another movement zone",
		zones->GetMovementZoneType(CellStruct{3, 4}, MovementZone::CrusherAll, false) == 1227);
	// The index is clamped: below zero to entry 0, past the end to 1999.
	Check("zone: negative index clamps to 0",
		zones->GetMovementZoneType(CellStruct{-5, 0}, MovementZone::Infantry, false) == 700);
	Check("zone: large index clamps to the last entry",
		zones->GetMovementZoneType(CellStruct{0, 100}, MovementZone::Infantry, false) == 749);
	// The value is a 16-bit entry read unsigned.
	tables[0][27] = 0xFFFE;
	Check("zone: entries are unsigned 16-bit",
		zones->GetMovementZoneType(CellStruct{3, 4}, MovementZone::Normal, false) == 0xFFFE);

	// isBridge on a cell that is no bridge head (here: off the map, the
	// invalid cell) changes nothing.
	MapClass::InvalidCell.Flags = 0;
	Check("zone: isBridge without a bridge head",
		zones->GetMovementZoneType(CellStruct{3, 4}, MovementZone::Infantry, true) == 727);

	// A bridge head with no zone connection over it: -1.
	CellClass & head = board.Put(5, 4);
	head.Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	Check("zone: bridge head without a connection",
		zones->GetMovementZoneType(CellStruct{5, 4}, MovementZone::Infantry, true) == -1);
	Check("zone: bridge head, isBridge off, reads the cell itself",
		zones->GetMovementZoneType(CellStruct{5, 4}, MovementZone::Infantry, false) == 700 + (31 * 4 + 5) % 50);

	// An east-west connection (2, 4) - (8, 4) with unknown_bool_08 set:
	// the From end, entry 31 * 4 + 2 = 126, zone index 26.
	ZoneConnectionClass connection{};
	connection.FromMapCoords = CellStruct{2, 4};
	connection.ToMapCoords = CellStruct{8, 4};
	connection.unknown_bool_08 = true;
	connection.Cell = nullptr;
	zones->ZoneConnections.AddItem(connection);
	Check("zone: flagged connection gives the From end",
		zones->GetMovementZoneType(CellStruct{5, 4}, MovementZone::Infantry, true) == 726);
	// One row off is within the tolerance of 1 (the cell must be a bridge
	// head itself).
	CellClass & beside = board.Put(5, 5);
	beside.Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	Check("zone: tolerance of one row",
		zones->GetMovementZoneType(CellStruct{5, 5}, MovementZone::Infantry, true) == 726);

	// Flag clear: walk east past the bridge heads (5, 4), (6, 4) to
	// (7, 4). A bridge tile there that is not rock gives the To end, entry
	// 31 * 4 + 8 = 132, zone index 32; anything else the From end.
	zones->ZoneConnections.Items[0].unknown_bool_08 = false;
	CellClass & second = board.Put(6, 4);
	second.Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	CellClass & past = board.Put(7, 4);
	int const savedBridge = IsometricTileTypeClass::BridgeSet;
	int const savedWood = IsometricTileTypeClass::WoodBridgeSet;
	IsometricTileTypeClass::BridgeSet = 400;
	IsometricTileTypeClass::WoodBridgeSet = 420;
	past.IsoTileTypeIndex = 405;
	past.Land = LandType::Road;
	Check("zone: bridge tile past the heads gives the To end",
		zones->GetMovementZoneType(CellStruct{5, 4}, MovementZone::Infantry, true) == 732);
	past.IsoTileTypeIndex = 425;
	Check("zone: wood bridge tile too",
		zones->GetMovementZoneType(CellStruct{5, 4}, MovementZone::Infantry, true) == 732);
	past.Land = LandType::Rock;
	Check("zone: rock gives the From end",
		zones->GetMovementZoneType(CellStruct{5, 4}, MovementZone::Infantry, true) == 726);
	past.Land = LandType::Road;
	past.IsoTileTypeIndex = 10;
	Check("zone: no bridge tile gives the From end",
		zones->GetMovementZoneType(CellStruct{5, 4}, MovementZone::Infantry, true) == 726);
	// Library Alpha 2 (RockPatch 1.05, TrainBridgeSet): a tile of the rail
	// set (here at 440) as the other bridge sets'.
	past.IsoTileTypeIndex = 445;
	Check("zone: a rail tile without the library gives the From end",
		zones->GetMovementZoneType(CellStruct{5, 4}, MovementZone::Infantry, true) == 726);
	Alpha2Rail::Choose(440);
	Check("zone alpha2: a rail tile gives the To end",
		zones->GetMovementZoneType(CellStruct{5, 4}, MovementZone::Infantry, true) == 732);
	past.Land = LandType::Rock;
	Check("zone alpha2: rock under a rail tile gives the From end",
		zones->GetMovementZoneType(CellStruct{5, 4}, MovementZone::Infantry, true) == 726);
	past.Land = LandType::Road;
	past.IsoTileTypeIndex = 456;
	Check("zone alpha2: past the rail set gives the From end",
		zones->GetMovementZoneType(CellStruct{5, 4}, MovementZone::Infantry, true) == 726);
	Library::Clear();
	past.IsoTileTypeIndex = 10;

	// A north-south connection walks south: (20, 2) - (20, 9), heads at
	// (20, 5), then (20, 6) a bridge tile: the To end, entry 31 * 9 + 20 =
	// 299, zone index 49.
	ZoneConnectionClass vertical{};
	vertical.FromMapCoords = CellStruct{20, 2};
	vertical.ToMapCoords = CellStruct{20, 9};
	vertical.Cell = nullptr; // a new connection holds -1 there (0x589680)
	zones->ZoneConnections.AddItem(vertical);
	CellClass & southHead = board.Put(20, 5);
	southHead.Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	CellClass & southPast = board.Put(20, 6);
	southPast.IsoTileTypeIndex = 400;
	southPast.Land = LandType::Clear;
	Check("zone: north-south connection walks south",
		zones->GetMovementZoneType(CellStruct{20, 5}, MovementZone::Infantry, true) == 749);

	IsometricTileTypeClass::BridgeSet = savedBridge;
	IsometricTileTypeClass::WoodBridgeSet = savedWood;
	// The map's destructor (0x5652C0) frees LevelAndPassability: the
	// test's own entries are taken back first.
	zones->LevelAndPassability = nullptr;
}

// Makes the scenario's next random number `value`.
void NextRandom(ScenarioClass & scenario, unsigned value)
{
	scenario.Random.Disabled = false;
	scenario.Random.Next1 = 0;
	scenario.Random.Next2 = 1;
	scenario.Random.Table[0] = value;
	scenario.Random.Table[1] = 0;
}

bool Same(CoordStruct const & coords, int x, int y, int z)
{
	return coords.X == x && coords.Y == y && coords.Z == z;
}

void TestRandomCoords()
{
	auto scenario = std::make_unique<ScenarioClass>();
	ScenarioClass::Instance = scenario.get();
	CoordStruct const from{5000, 6000, 77};
	CoordStruct out{};

	// Low byte 0x00: angle (0 - 0x3FFF) * K, a quarter turn; sin 1, and
	// cos the residual +1.2246e-16: Y = 6000 - 1000, X = 5000 + 1.2e-13
	// chopped back to 5000.
	NextRandom(*scenario, 0x12345600u);
	CoordStruct * const returned = MapClass::GetRandomCoordsNear(out, from, 1000, false);
	Check("random coords: returns the buffer", returned == &out);
	Check("random coords: byte 0x00 goes up the Y axis", Same(out, 5000, 5000, 77));
	Check("random coords: one random number used", scenario->Random.Next1 == 1);

	// Low byte 0x40: angle K (just below zero), scaled 0: sin 0, cos 1.
	NextRandom(*scenario, 0xFFFFFF40u);
	MapClass::GetRandomCoordsNear(out, from, 1000, false);
	Check("random coords: byte 0x40 goes along +X", Same(out, 6000, 6000, 77));

	// Low byte 0x80: the angle byte is negative (-32768 - 0x3FFF), three
	// quarter turns: sin -1, Y = 6000 + 1000; cos is Sin[8192], the
	// residual -2.4493e-16, so X = 5000 - 2.4e-13, which the x87 keeps
	// below 5000 (rounding toward zero) and the truncation makes 4999.
	NextRandom(*scenario, 0x80u);
	MapClass::GetRandomCoordsNear(out, from, 1000, false);
	Check("random coords: byte 0x80 goes down the Y axis, X one short", Same(out, 4999, 7000, 77));

	// Low byte 0xC0: half a turn: cos -1, X = 5000 - 1000; sin is
	// Sin[4096], +1.2246e-16: Y = 6000 - 1.2e-13 truncates to 5999.
	NextRandom(*scenario, 0xC0u);
	MapClass::GetRandomCoordsNear(out, from, 1000, false);
	Check("random coords: byte 0xC0 goes along -X, Y one short", Same(out, 4000, 5999, 77));

	// Low byte 0x20: an eighth turn, sin and cos both the float
	// 0.70710676908...: 707.10676908 each way, truncated.
	NextRandom(*scenario, 0x20u);
	MapClass::GetRandomCoordsNear(out, from, 1000, false);
	Check("random coords: byte 0x20 is the diagonal", Same(out, 5707, 5292, 77));

	// center: both moved to the middle of their cell (4000 = 0xFA0 ->
	// 0xF80, 5999 = 0x176F -> 0x1780).
	NextRandom(*scenario, 0xC0u);
	MapClass::GetRandomCoordsNear(out, from, 1000, true);
	Check("random coords: centred", Same(out, 0xF80, 0x1780, 77));

	// Off the grid (X = 100 - 1000, cell -3): the starting position, all
	// three values; centred when asked.
	CoordStruct const edge{100, 6000, 5};
	NextRandom(*scenario, 0xC0u);
	MapClass::GetRandomCoordsNear(out, edge, 1000, false);
	Check("random coords: off the grid gives the start", Same(out, 100, 6000, 5));
	NextRandom(*scenario, 0xC0u);
	MapClass::GetRandomCoordsNear(out, edge, 1000, true);
	Check("random coords: off the grid, centred", Same(out, 0x80, 0x1780, 5));
	// Quirk: up to 255 leptons below zero still counts as cell 0 (the
	// division rounds toward zero): X = 100 - 200 = -100 is kept, and
	// centring it gives -100 - 156 + 128 = -128.
	NextRandom(*scenario, 0xC0u);
	MapClass::GetRandomCoordsNear(out, edge, 200, false);
	Check("random coords: slightly negative passes", Same(out, -100, 5999, 5));
	NextRandom(*scenario, 0xC0u);
	MapClass::GetRandomCoordsNear(out, edge, 200, true);
	Check("random coords: slightly negative, centred", Same(out, -128, 0x1780, 5));
	// The far edge: cell 512 is out (X = 131000 + 1000 = 132000 >=
	// 131072).
	CoordStruct const farEdge{131000, 6000, 9};
	NextRandom(*scenario, 0x40u);
	MapClass::GetRandomCoordsNear(out, farEdge, 1000, false);
	Check("random coords: past cell 511 gives the start", Same(out, 131000, 6000, 9));
	// A disabled generator answers 0: the same as byte 0x00.
	scenario->Random.Disabled = true;
	MapClass::GetRandomCoordsNear(out, from, 1000, false);
	Check("random coords: disabled generator", Same(out, 5000, 5000, 77));

	ScenarioClass::Instance = nullptr;
}

// A techno whose two answers the test sets.
class Pickable : public FakeTechno
{
public:
	bool IsSelectable() const override { ++Asked; return Selectable; }
	bool CanBeSelectedNow() const override { return Now; }
	bool Selectable = true;
	bool Now = true;
	mutable int Asked = 0;
};

// An object that is no techno but says yes to both.
class PickableObject : public FakeObject
{
public:
	bool IsSelectable() const override { ++Asked; return true; }
	bool CanBeSelectedNow() const override { return true; }
	mutable int Asked = 0;
};

void TestNextObject()
{
	MapClass & map = MapClass::Instance;
	for (LayerClass & layer : LayerArray) {
		layer.Count = 0;
	}
	Check("next object: empty layers", map.NextObject(nullptr) == nullptr);

	Pickable groundA, groundB, airA, topA, underground, surface;
	PickableObject plain;
	LayerArray[static_cast<int>(Layer::Underground)].AddItem(&underground);
	LayerArray[static_cast<int>(Layer::Surface)].AddItem(&surface);
	LayerArray[static_cast<int>(Layer::Ground)].AddItem(&plain);
	LayerArray[static_cast<int>(Layer::Ground)].AddItem(nullptr);
	LayerArray[static_cast<int>(Layer::Ground)].AddItem(&groundA);
	LayerArray[static_cast<int>(Layer::Ground)].AddItem(&groundB);
	LayerArray[static_cast<int>(Layer::Air)].AddItem(&airA);
	LayerArray[static_cast<int>(Layer::Top)].AddItem(&topA);

	// Only the ground, air and top layers, in that order; a non-techno is
	// asked IsSelectable but never chosen.
	Check("next object: first for null", map.NextObject(nullptr) == &groundA);
	Check("next object: the non-techno was asked", plain.Asked == 1);
	Check("next object: after the first", map.NextObject(&groundA) == &groundB);
	Check("next object: into the air layer", map.NextObject(&groundB) == &airA);
	Check("next object: into the top layer", map.NextObject(&airA) == &topA);
	Check("next object: wraps to the first", map.NextObject(&topA) == &groundA);
	Check("next object: the lower layers are not searched", underground.Asked == 0 && surface.Asked == 0);
	// An object that is not among the candidates: the first.
	Check("next object: unknown current gives the first", map.NextObject(&underground) == &groundA);
	Check("next object: a non-techno current gives the first", map.NextObject(&plain) == &groundA);

	// Not selectable, or not selectable now: skipped, also as `current`
	// (the search then never finds it and answers the first).
	groundB.Selectable = false;
	Check("next object: unselectable skipped", map.NextObject(&groundA) == &airA);
	Check("next object: unselectable current gives the first", map.NextObject(&groundB) == &groundA);
	groundB.Selectable = true;
	airA.Now = false;
	Check("next object: not-now skipped", map.NextObject(&groundB) == &topA);
	groundA.Now = false;
	groundB.Now = false;
	topA.Now = false;
	Check("next object: nothing selectable", map.NextObject(nullptr) == nullptr && map.NextObject(&topA) == nullptr);
	// The only candidate is its own successor.
	topA.Now = true;
	Check("next object: single candidate", map.NextObject(&topA) == &topA);

	for (LayerClass & layer : LayerArray) {
		layer.Count = 0;
	}
}

void TestFirestorm()
{
	Board board;
	bool const savedActive = Game::IsActive;
	Game::IsActive = true;  // CellClass::GetBuilding finds nothing outside a game

	auto owner = std::make_unique<HouseClass>();
	auto asker = std::make_unique<HouseClass>();
	owner->FirestormActive = true;
	BuildingTypeClass wallType;
	wallType.FirestormWall = true;
	FakeBuilding wall;
	wall.Type = &wallType;
	wall.Owner = owner.get();

	MapClass const & map = MapClass::Instance;
	CoordStruct out{1, 2, 3};
	auto zero = [&out] { return Same(out, 0, 0, 0); };

	// The same point: nothing.
	CoordStruct const point{1000, 1000, 50};
	Check("firestorm: returns the buffer", map.FindFirstFirestorm(&out, point, point, asker.get()) == &out);
	Check("firestorm: same point", zero());

	// A column of cells (X cell 10), wall at (10, 14).
	for (short y = 8; y <= 20; ++y) {
		board.Put(10, y);
	}
	CellClass & wallCell = *MapClass::Instance.GetCellAt(CellStruct{10, 14});
	wallCell.FirstObject = &wall;
	CoordStruct const columnStart{10 * 256 + 30, 10 * 256 + 40, 0};
	CoordStruct const columnEnd{10 * 256 + 200, 18 * 256 + 5, 0};
	out = CoordStruct{1, 2, 3};
	map.FindFirstFirestorm(&out, columnStart, columnEnd, asker.get());
	Check("firestorm: column, wall found at its cell centre", Same(out, 10 * 256 + 128, 14 * 256 + 128, 0));
	// Walking the other way finds it too.
	out = CoordStruct{1, 2, 3};
	map.FindFirstFirestorm(&out, columnEnd, columnStart, asker.get());
	Check("firestorm: column, upward", Same(out, 10 * 256 + 128, 14 * 256 + 128, 0));
	// The end's own cell is not looked at.
	CoordStruct const columnShort{10 * 256 + 200, 14 * 256 + 5, 0};
	out = CoordStruct{1, 2, 3};
	map.FindFirstFirestorm(&out, columnStart, columnShort, asker.get());
	Check("firestorm: the end cell is not tested", zero());
	// The start's cell is.
	out = CoordStruct{1, 2, 3};
	map.FindFirstFirestorm(&out, columnShort, columnStart, asker.get());
	Check("firestorm: the start cell is tested", Same(out, 10 * 256 + 128, 14 * 256 + 128, 0));
	// Two points in one cell: nothing, even on the wall.
	CoordStruct const sameCell{10 * 256 + 250, 14 * 256 + 250, 0};
	out = CoordStruct{1, 2, 3};
	map.FindFirstFirestorm(&out, columnShort, sameCell, asker.get());
	Check("firestorm: both ends in one cell", zero());

	// The owner's own wall, a switched-off firestorm and a plain building
	// do not count.
	out = CoordStruct{1, 2, 3};
	map.FindFirstFirestorm(&out, columnStart, columnEnd, owner.get());
	Check("firestorm: the asking house's own wall", zero());
	owner->FirestormActive = false;
	out = CoordStruct{1, 2, 3};
	map.FindFirstFirestorm(&out, columnStart, columnEnd, asker.get());
	Check("firestorm: switched off", zero());
	owner->FirestormActive = true;
	wallType.FirestormWall = false;
	out = CoordStruct{1, 2, 3};
	map.FindFirstFirestorm(&out, columnStart, columnEnd, asker.get());
	Check("firestorm: not a firestorm wall", zero());
	wallType.FirestormWall = true;
	// A null house: every active wall counts.
	out = CoordStruct{1, 2, 3};
	map.FindFirstFirestorm(&out, columnStart, columnEnd, nullptr);
	Check("firestorm: null house", Same(out, 10 * 256 + 128, 14 * 256 + 128, 0));
	wallCell.FirstObject = nullptr;

	// A row of cells (Y cell 30), wall at (33, 30), walking west.
	for (short x = 28; x <= 40; ++x) {
		board.Put(x, 30);
	}
	CellClass & rowWall = *MapClass::Instance.GetCellAt(CellStruct{33, 30});
	rowWall.FirstObject = &wall;
	CoordStruct const rowStart{38 * 256 + 10, 30 * 256 + 100, 7};
	CoordStruct const rowEnd{29 * 256 + 10, 30 * 256 + 200, 7};
	out = CoordStruct{1, 2, 3};
	map.FindFirstFirestorm(&out, rowStart, rowEnd, asker.get());
	Check("firestorm: row, wall found at its cell centre", Same(out, 33 * 256 + 128, 30 * 256 + 128, 0));
	out = CoordStruct{1, 2, 3};
	map.FindFirstFirestorm(&out, rowEnd, rowStart, asker.get());
	Check("firestorm: row, eastward", Same(out, 33 * 256 + 128, 30 * 256 + 128, 0));
	rowWall.FirstObject = nullptr;

	// A slanted line, the exact diagonal from (50.5, 50.5) to (54.5,
	// 54.5) cells. The boundaries ahead start at (51, 51) * 256 with tx =
	// ty = 128 / 1024; on a tie Y steps first. The pairs tested are
	// (51,51), (51,52), (52,52), (52,53), (53,53), (53,54), (54,54),
	// (54,55), then both are past 1. The pair names the cell tested, and
	// is the position returned.
	for (short x = 49; x <= 56; ++x) {
		for (short y = 49; y <= 56; ++y) {
			board.Put(x, y);
		}
	}
	CoordStruct const slantStart{50 * 256 + 128, 50 * 256 + 128, 0};
	CoordStruct const slantEnd{54 * 256 + 128, 54 * 256 + 128, 0};
	CellClass & onStep = *MapClass::Instance.GetCellAt(CellStruct{52, 53});
	onStep.FirstObject = &wall;
	out = CoordStruct{1, 2, 3};
	map.FindFirstFirestorm(&out, slantStart, slantEnd, asker.get());
	Check("firestorm: diagonal, Y steps first on a tie", Same(out, 52 * 256, 53 * 256, 0));
	onStep.FirstObject = nullptr;
	// (53, 52) is never tested on that line.
	CellClass & offStep = *MapClass::Instance.GetCellAt(CellStruct{53, 52});
	offStep.FirstObject = &wall;
	out = CoordStruct{1, 2, 3};
	map.FindFirstFirestorm(&out, slantStart, slantEnd, asker.get());
	Check("firestorm: diagonal, the other corner cell is skipped", zero());
	offStep.FirstObject = nullptr;
	// Quirk: the start's own cell (50, 50) is not tested on a slanted
	// line, and the walk runs one pair past the end's cell: (54, 55) is
	// tested ((55, 55) is not: by then both boundaries are past the end).
	CellClass & startCell = *MapClass::Instance.GetCellAt(CellStruct{50, 50});
	startCell.FirstObject = &wall;
	out = CoordStruct{1, 2, 3};
	map.FindFirstFirestorm(&out, slantStart, slantEnd, asker.get());
	Check("firestorm: slanted line skips the start cell", zero());
	startCell.FirstObject = nullptr;
	CellClass & beyond = *MapClass::Instance.GetCellAt(CellStruct{54, 55});
	beyond.FirstObject = &wall;
	out = CoordStruct{1, 2, 3};
	map.FindFirstFirestorm(&out, slantStart, slantEnd, asker.get());
	Check("firestorm: slanted line tests one pair past the end", Same(out, 54 * 256, 55 * 256, 0));
	beyond.FirstObject = nullptr;
	CellClass & farther = *MapClass::Instance.GetCellAt(CellStruct{55, 55});
	farther.FirstObject = &wall;
	out = CoordStruct{1, 2, 3};
	map.FindFirstFirestorm(&out, slantStart, slantEnd, asker.get());
	Check("firestorm: slanted line stops after that pair", zero());
	farther.FirstObject = nullptr;

	// Going down in both axes the boundaries are the low edges of the
	// start's cell: from (54.5, 54.5) to (50.5, 50.5) the first pair is
	// (54, 54) * 256, which is the start's own cell, then (54, 53).
	CellClass & downFirst = *MapClass::Instance.GetCellAt(CellStruct{54, 54});
	downFirst.FirstObject = &wall;
	out = CoordStruct{1, 2, 3};
	map.FindFirstFirestorm(&out, slantEnd, slantStart, asker.get());
	Check("firestorm: downward line tests the start cell", Same(out, 54 * 256, 54 * 256, 0));
	downFirst.FirstObject = nullptr;
	CellClass & downSecond = *MapClass::Instance.GetCellAt(CellStruct{54, 53});
	downSecond.FirstObject = &wall;
	out = CoordStruct{1, 2, 3};
	map.FindFirstFirestorm(&out, slantEnd, slantStart, asker.get());
	Check("firestorm: downward line, second pair", Same(out, 54 * 256, 53 * 256, 0));
	downSecond.FirstObject = nullptr;

	// A shallow line: from (50.5, 50.5) to (54.5, 51.5) cells. tx starts
	// at 128/1024 = 0.125, ty at 128/256 = 0.5: X steps while tx < ty:
	// pairs (51,51) [tx .125], (52,51) [.375], (53,51) [.625 > .5: Y
	// steps], (53,52) [ty 1.5; tx .625], (54,52) [.875], (55,52) [1.125:
	// both past 1, stop].
	CoordStruct const shallowEnd{54 * 256 + 128, 51 * 256 + 128, 0};
	CellClass & shallow = *MapClass::Instance.GetCellAt(CellStruct{54, 52});
	shallow.FirstObject = &wall;
	out = CoordStruct{1, 2, 3};
	map.FindFirstFirestorm(&out, slantStart, shallowEnd, asker.get());
	Check("firestorm: shallow line", Same(out, 54 * 256, 52 * 256, 0));
	shallow.FirstObject = nullptr;
	CellClass & shallowMiss = *MapClass::Instance.GetCellAt(CellStruct{54, 51});
	shallowMiss.FirstObject = &wall;
	out = CoordStruct{1, 2, 3};
	map.FindFirstFirestorm(&out, slantStart, shallowEnd, asker.get());
	Check("firestorm: shallow line misses the row below", zero());
	shallowMiss.FirstObject = nullptr;

	Game::IsActive = savedActive;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	TestMovementZone();
	TestRandomCoords();
	TestNextObject();
	TestFirestorm();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
