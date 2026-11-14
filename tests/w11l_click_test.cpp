// DisplayClass::ProcessClickCoords: what a view position is on (wave 11b,
// lower range).
// VERIFIES 0x692300 (DisplayClass::ProcessClickCoords)
//
// Expected values by hand from the disassembly. The cell and the lepton
// position under a view position are asked of the separately verified
// TacticalClass::CoordsToCell and ClientToCoords (the test finds view
// positions over the cells it wants with them); the object is the first
// of the cell (TacticalClass::GetObjectAt with nothing drawn, also
// verified separately).
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

unsigned const kMapped = static_cast<unsigned>(AltCellFlag::Mapped);
unsigned const kFog = static_cast<unsigned>(ScenarioFlag::FogOfWar);

// What a call wrote, with every output filled with junk first so the
// writes show.
struct Answer
{
	bool Result = false;
	CellStruct Cell{99, 99};
	CoordStruct Coords{-7, -7, -7};
	ObjectClass * Object = reinterpret_cast<ObjectClass *>(0x10);
	bool Fogged = true;
	bool Shrouded = true;
};

Answer Ask(Point2D const & pixel)
{
	Answer answer;
	answer.Result = DisplayClass::Instance.ProcessClickCoords(&pixel, &answer.Cell, &answer.Coords, &answer.Object,
		&answer.Fogged, &answer.Shrouded);
	return answer;
}

// What the tactical view makes of a position (plus the view's corner).
CellStruct CellUnder(Point2D const & pixel)
{
	Point2D const screen{pixel.X + DSurface::ViewBounds.X, pixel.Y + DSurface::ViewBounds.Y};
	CellStruct cell;
	return *world.Tactical.CoordsToCell(&cell, &screen);
}

CoordStruct CoordsUnder(Point2D const & pixel)
{
	Point2D const screen{pixel.X + DSurface::ViewBounds.X, pixel.Y + DSurface::ViewBounds.Y};
	CoordStruct coords;
	return *world.Tactical.ClientToCoords(&coords, screen);
}

// A non-negative view position over the cell (x, y), where both the cell
// and the lepton position agree on it.
bool FindPixel(int x, int y, Point2D & out)
{
	for (int py = 0; py < 400; ++py) {
		for (int px = 0; px < 640; ++px) {
			Point2D const pixel{px, py};
			CellStruct const cell = CellUnder(pixel);
			CoordStruct const coords = CoordsUnder(pixel);
			if (cell.X == x && cell.Y == y && coords.X / 256 == x && coords.Y / 256 == y) {
				out = pixel;
				return true;
			}
		}
	}
	return false;
}

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

// The global state the function reads, put back afterwards.
struct Globals
{
	Globals() : Window(Game::hWnd), Player(HouseClass::CurrentPlayer), View(DSurface::ViewBounds)
	{
		Game::hWnd = reinterpret_cast<void *>(0x1234);
		House.ArrayIndex = 3;
		HouseClass::CurrentPlayer = &House;
		world.Scenario.SpecialFlags = 0;
	}
	~Globals()
	{
		Game::hWnd = Window;
		HouseClass::CurrentPlayer = Player;
		DSurface::ViewBounds = View;
		TacticalClass::Instance = &world.Tactical;
		world.Scenario.SpecialFlags = 0;
		Game::IsActive = false;
		world.Reset();
	}
	void * Window;
	HouseClass * Player;
	RectangleStruct View;
	HouseClass House;
};

void Test_Refusals(Point2D const & over55, Point2D const & over22)
{
	Globals globals;
	world.At(5, 5).AltFlags = kMapped;

	// A negative position: everything zero, false.
	for (Point2D const pixel : {Point2D{-1, 10}, Point2D{10, -1}}) {
		Answer const a = Ask(pixel);
		Check("refuse: negative", !a.Result && a.Cell.X == 0 && a.Cell.Y == 0 && Same(a.Coords, CoordStruct{0, 0, 0})
			&& a.Object == nullptr && !a.Fogged && !a.Shrouded);
	}

	// No tactical view: zero, false.
	TacticalClass::Instance = nullptr;
	{
		Answer const a = Ask(over55);
		Check("refuse: no view", !a.Result && a.Cell.X == 0 && a.Cell.Y == 0 && Same(a.Coords, CoordStruct{0, 0, 0})
			&& a.Object == nullptr && !a.Fogged && !a.Shrouded);
	}
	TacticalClass::Instance = &world.Tactical;

	// Off the map (x + y = 4 is not above the width 4): the cell and the
	// position are written, the flags stay clear, false.
	{
		Answer const a = Ask(over22);
		CellStruct const cell = CellUnder(over22);
		Check("refuse: off the map", !a.Result && a.Cell.X == cell.X && a.Cell.Y == cell.Y
			&& Same(a.Coords, CoordsUnder(over22)) && a.Object == nullptr && !a.Fogged && !a.Shrouded);
	}

	// The view's corner is added to the position for both callees.
	// ClientToCoords takes it as it is; CoordsToCell takes the corner off
	// again, so the cell is that of the position without it. With the
	// plain view (16 leptons a pixel) and the corner 30 pixels left, the
	// position 30 pixels right of `over55` gives the cell 30 pixels right
	// and the leptons of `over55` itself.
	DSurface::ViewBounds = RectangleStruct{-30, 0, 640, 400};
	Point2D const moved{over55.X + 30, over55.Y};
	Answer const after = Ask(moved);
	Check("view corner added", after.Cell.X == (moved.X * 16) / 256 && after.Cell.Y == (moved.Y * 16) / 256
		&& Same(after.Coords, CoordStruct{over55.X * 16, over55.Y * 16, 0}));
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
}

void Test_Shroud(Point2D const & over55)
{
	Globals globals;
	FakeObject thing(AbstractType::Terrain);
	CellClass & cell = world.At(5, 5);
	cell.FirstObject = &thing;

	// Not mapped, with a game window: shrouded, true, no object.
	cell.AltFlags = 0;
	Answer a = Ask(over55);
	Check("shroud: covered", a.Result && a.Shrouded && !a.Fogged && a.Object == nullptr && a.Cell.X == 5
		&& a.Cell.Y == 5 && Same(a.Coords, CoordsUnder(over55)));

	// Without a game window the shroud does not count: the object is found.
	Game::hWnd = nullptr;
	a = Ask(over55);
	Check("shroud: no window", a.Result && !a.Shrouded && !a.Fogged && a.Object == &thing);
	Game::hWnd = reinterpret_cast<void *>(0x1234);

	// Mapped: not shrouded; a non-techno object is kept.
	cell.AltFlags = kMapped;
	a = Ask(over55);
	Check("shroud: mapped", a.Result && !a.Shrouded && !a.Fogged && a.Object == &thing);

	// Nothing on the cell: true with no object.
	cell.FirstObject = nullptr;
	a = Ask(over55);
	Check("empty cell", a.Result && a.Object == nullptr);
}

void Test_Fog(Point2D const & over55)
{
	Globals globals;
	BuildingTypeClass type;
	FakeBuilding building;
	building.Type = &type;
	building.IsOwnedByCurrentPlayer = true;
	building.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	CellClass & cell = world.At(5, 5);
	cell.AltFlags = kMapped;
	cell.FirstObject = &building;
	Game::IsActive = true; // CellClass::GetBuilding answers only in a game

	// Fog of war on and the cell's building fogged: fogged, true, no object.
	world.Scenario.SpecialFlags = kFog;
	building.IsFogged = true;
	Answer a = Ask(over55);
	Check("fog: fogged building", a.Result && a.Fogged && !a.Shrouded && a.Object == nullptr);

	// Not fogged: the building is found (the player's own: kept).
	building.IsFogged = false;
	a = Ask(over55);
	Check("fog: clear building", a.Result && !a.Fogged && a.Object == &building);

	// Without fog of war the building's flag is not read.
	world.Scenario.SpecialFlags = 0;
	building.IsFogged = true;
	a = Ask(over55);
	Check("fog: off", a.Result && !a.Fogged && a.Object == &building);

	// Fog of war on, no building: MapClass::IsLocationFogged answers (false).
	world.Scenario.SpecialFlags = kFog;
	FakeObject thing(AbstractType::Terrain);
	cell.FirstObject = &thing;
	a = Ask(over55);
	Check("fog: no building", a.Result && !a.Fogged && a.Object == &thing);
}

void Test_Technos(Point2D const & over55)
{
	Globals globals;
	UnitTypeClass type;
	FakeTechno unit(AbstractType::Unit);
	unit.TypePtr = &type;
	// It stands in (6, 5): the sensors asked about are that cell's.
	unit.Location = CoordStruct{6 * 256 + 128, 5 * 256 + 128, 0};
	CellClass & cell = world.At(5, 5);
	cell.AltFlags = kMapped;
	cell.FirstObject = &unit;
	CellClass & standing = world.At(6, 5);

	// An enemy, visible: kept.
	unit.IsOwnedByCurrentPlayer = false;
	Check("techno: enemy", Ask(over55).Object == &unit);

	// Cloaked on a cell the player (house 3) does not sense: hidden.
	unit.CloakState = 2;
	Check("techno: cloaked, unsensed", Ask(over55).Object == nullptr);
	cell.SensorsOfHouses[3] = 1; // the clicked cell does not count
	Check("techno: cloaked, clicked cell sensed", Ask(over55).Object == nullptr);
	standing.SensorsOfHouses[2] = 1; // another house's sensors do not count
	Check("techno: cloaked, other house", Ask(over55).Object == nullptr);
	standing.SensorsOfHouses[3] = 1;
	Answer a = Ask(over55);
	Check("techno: cloaked, sensed", a.Result && a.Object == &unit);

	// Cloaking (1) and uncloaking (3) are not hidden.
	standing.SensorsOfHouses[3] = 0;
	unit.CloakState = 1;
	Check("techno: cloaking", Ask(over55).Object == &unit);
	unit.CloakState = 3;
	Check("techno: uncloaking", Ask(over55).Object == &unit);

	// An Invisible type: hidden, also when sensed and cloaked.
	type.Invisible = true;
	unit.CloakState = 0;
	Check("techno: invisible", Ask(over55).Object == nullptr);
	unit.CloakState = 2;
	standing.SensorsOfHouses[3] = 1;
	Check("techno: invisible, cloaked, sensed", Ask(over55).Object == nullptr);

	// The player's own: always kept.
	unit.IsOwnedByCurrentPlayer = true;
	standing.SensorsOfHouses[3] = 0;
	a = Ask(over55);
	Check("techno: own", a.Result && a.Object == &unit && !a.Fogged && !a.Shrouded);
}

void Test_Buildings(Point2D const & over55)
{
	Globals globals;
	BuildingTypeClass type; // 1 x 1: GetCoords is the location
	FakeBuilding building;
	building.Type = &type;
	building.Location = CoordStruct{6 * 256 + 128, 5 * 256 + 128, 0};
	CellClass & cell = world.At(5, 5);
	cell.AltFlags = kMapped;
	cell.FirstObject = &building;
	CellClass & standing = world.At(6, 5);
	building.IsOwnedByCurrentPlayer = false;

	// An enemy building: kept.
	Check("building: enemy", Ask(over55).Object == &building);

	// Fully translucent (15) on an unsensed cell: hidden; sensed: kept.
	building.Translucency = 0xF;
	Check("building: translucent, unsensed", Ask(over55).Object == nullptr);
	cell.SensorsOfHouses[3] = 1;
	Check("building: translucent, clicked cell sensed", Ask(over55).Object == nullptr);
	standing.SensorsOfHouses[3] = 1;
	Check("building: translucent, sensed", Ask(over55).Object == &building);

	// Other translucency levels are not checked against the sensors.
	standing.SensorsOfHouses[3] = 0;
	building.Translucency = 0xE;
	Check("building: half translucent", Ask(over55).Object == &building);

	// An InvisibleInGame type: hidden, also translucent and sensed.
	type.InvisibleInGame = true;
	building.Translucency = 0;
	Check("building: invisible in game", Ask(over55).Object == nullptr);
	building.Translucency = 0xF;
	standing.SensorsOfHouses[3] = 1;
	Check("building: invisible in game, sensed", Ask(over55).Object == nullptr);

	// The player's own: kept.
	building.IsOwnedByCurrentPlayer = true;
	standing.SensorsOfHouses[3] = 0;
	Check("building: own", Ask(over55).Object == &building);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	// A plain view: a pixel is 16 leptons each way, so the cell (x, y)
	// spans the view positions 16x .. 16x + 15 (the flat ground of the
	// world has no heights or bridges for CoordsToCell to look at).
	Matrix3D & m = theWorld.Tactical.IsoTransformMatrix;
	std::memset(&m, 0, sizeof(m));
	m.row[0][0] = 16.0f;
	m.row[1][1] = 16.0f;
	m.row[2][2] = 1.0f;
	Point2D over55{0, 0};
	Point2D over22{0, 0};
	bool const found55 = FindPixel(5, 5, over55);
	bool const found22 = FindPixel(2, 2, over22);
	Check("a view position over (5, 5)", found55);
	Check("a view position over (2, 2)", found22);
	if (found55 && found22) {
		Test_Refusals(over55, over22);
		Test_Shroud(over55);
		Test_Fog(over55);
		Test_Technos(over55);
		Test_Buildings(over55);
	}
	if (failures != 0) {
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
