// The placement grid and the fence, firestorm and wall previews (wave 18g),
// on the wave 10a world. The grid's square (CellClass 0x47EC90) is still a
// seam: a handler records each cell, point, clip and alpha flag and gives
// the answer the test picks. The previews draw PlaceShape through
// CC_Draw_Shape, read back with ShapeSpy. Expected values by hand from the
// disassembly:
//  - TacticalPos is (-300, 0), the view {0, 0, 640, 400}, the height
//    factor 0.25 (AdjustForZ(104) = 26);
//  - the corner of cell (x, y) is (30 (x - y), 15 (x + y)) on the screen,
//    so (300 + 30 (x - y), 15 (x + y)) less TacticalPos;
//  - a grid square is drawn 30 to the left of that; a preview piece 1 +
//    15 per level up of it, its depth 2 + 15 per level.
// VERIFIES 0x6D5030
// VERIFIES 0x6D5730
// VERIFIES 0x6D59D0
// VERIFIES 0x6D5C50
#include "w10a_world.h"
#include "w12u_shapespy.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/pending.h"
#include "tactical/tacticalclass.h"
#include "ui/shapebuttonclass.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <memory>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;

// A building standing on a cell for the length of a scope.
struct Standing : FakeBuilding
{
	Standing(BuildingTypeClass * type, HouseClass * owner, int x, int y)
	{
		Type = type;
		Owner = owner;
		Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
		InLimbo = false;
		IsAlive = true;
		Cell = &worldPointer->At(x, y);
		NextObject = Cell->FirstObject;
		Cell->FirstObject = this;
	}
	~Standing()
	{
		for (ObjectClass ** link = &Cell->FirstObject; *link != nullptr; link = &(*link)->NextObject) {
			if (*link == this) {
				*link = NextObject;
				break;
			}
		}
		NextObject = nullptr;
		Retire(*this);
	}
	CellClass * Cell;
};

// The object being placed: its kind is the test's; slot 70 records.
struct Placing : FakeBuilding
{
	AbstractType WhatAmI() const override { return Kind; }
	void DrawAgain(Point2D const & location, RectangleStruct const & bounds) const override
	{
		++Drawn;
		At = location;
		Bounds = &bounds;
	}
	AbstractType Kind = AbstractType::Building;
	mutable int Drawn = 0;
	mutable Point2D At{0, 0};
	mutable RectangleStruct const * Bounds = nullptr;
};

// A type that answers IsotileType.
struct TileKind : BuildingTypeClass
{
	AbstractType WhatAmI() const override { return AbstractType::IsotileType; }
};

// One grid square asked for.
struct Square
{
	CellClass * Cell;
	Point2D Where;
	RectangleStruct const * Bounds;
	bool Alpha;
};

struct Grid
{
	std::vector<Square> Asked;
	CellClass * Refused = nullptr;
};

// The houses and types, made in main after the world (the type destructors
// tell the world's rules) and gone before it.
struct Kit
{
	HouseClass Player;
	HouseClass Other;
	BuildingTypeClass PostType;
	BuildingTypeClass FireType;
	BuildingTypeClass WallType;
	BuildingTypeClass PlainType;
	BuildingTypeClass GateType;
	TileKind Tile;
	OverlayTypeClass WallOverlay;
};
Kit * kit = nullptr;
#define player (kit->Player)
#define other (kit->Other)
#define postType (kit->PostType)
#define fireType (kit->FireType)
#define wallType (kit->WallType)
#define plainType (kit->PlainType)
#define gateType (kit->GateType)
#define tileKind (kit->Tile)
#define wallOverlay (kit->WallOverlay)

CellStruct Single[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
CellStruct Ell[4] = {{0, 0}, {1, 0}, {0, 1}, {0x7FFF, 0x7FFF}};

void Tidy()
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			CellClass & cell = worldPointer->At(x, y);
			cell.Level = 0;
			cell.SlopeIndex = 0;
			cell.Passability = 0;
			cell.OverlayTypeIndex = -1;
			cell.WallOwnerIndex = -1;
		}
	}
}

bool Piece(ShapeSpy::Drawn const & d, SHPStruct * shape, int x, int y, int level, unsigned flags,
	ShapeSpy::Palette & palette)
{
	return d.Shape == shape && d.Frame == 0 && d.Where.X == x && d.Where.Y == y
		&& d.Entry == palette.EntryFor(flags) && d.Brightness == 1000
		&& d.Depth == ShapeSpy::Spy::DepthAt(d.Pixel.Y, -2 - level * 15, 0);
}

bool Asked(Square const & s, int x, int y, int px, int py, bool alpha)
{
	return s.Cell == &worldPointer->At(x, y) && s.Where.X == px && s.Where.Y == py
		&& s.Bounds == &DSurface::ViewBounds && s.Alpha == alpha;
}

void ResetDisplay()
{
	DisplayClass & display = DisplayClass::Instance;
	display.CurrentBuildingType = nullptr;
	display.CurrentBuilding = nullptr;
	display.CurrentFoundation_Data = nullptr;
	display.CurrentFoundation_CenterCell = CellStruct{0, 0};
	display.CurrentFoundation_TopLeftOffset = CellStruct{0, 0};
	display.CurrentBuildingTypeCopy = nullptr;
	display.CurrentFoundationCopy_Data = nullptr;
	display.CurrentFoundationCopy_CenterCell = CellStruct{0, 0};
	display.CurrentFoundationCopy_TopLeftOffset = CellStruct{0, 0};
	Unsorted::ArmageddonMode = false;
}

// The fence layout around (5, 5): north (5, 4) at level 2 then the
// player's post at (5, 3); east two free cells then the player's post at
// (8, 5); south a ramp at (5, 6) before a post at (5, 7); west four free
// cells (the range) before a post at (0, 5).
struct FenceLayout
{
	FenceLayout()
		: North(&postType, &player, 5, 3), East(&postType, &player, 8, 5), South(&postType, &player, 5, 7),
		  West(&postType, &player, 0, 5)
	{
		worldPointer->At(5, 4).Level = 2;
		worldPointer->At(5, 6).SlopeIndex = 1;
	}
	~FenceLayout() { Tidy(); }
	Standing North;
	Standing East;
	Standing South;
	Standing West;
};

void TestFence(TacticalClass & tactical, ShapeSpy::Spy & spy, ShapeSpy::Palette & palette, SHPStruct * shape)
{
	DisplayClass & display = DisplayClass::Instance;
	Placing placing;
	placing.Type = &postType;
	display.CurrentBuilding = &placing;
	FenceLayout layout;

	spy.Clear();
	tactical.DrawLaserFencePreview(false, CellStruct{5, 5});
	std::vector<ShapeSpy::Drawn> d = spy.Draws();
	Check("fence: three pieces", d.size() == 3);
	if (d.size() == 3) {
		// North first: (5, 4) at (330, 135), 31 up for level 2.
		Check("fence: north on the raised cell", Piece(d[0], shape, 330, 104, 2, 0x20606, palette));
		Check("fence: east, the first cell", Piece(d[1], shape, 330, 164, 0, 0x20606, palette));
		Check("fence: east, the second", Piece(d[2], shape, 360, 179, 0, 0x20606, palette));
	}

	spy.Clear();
	tactical.DrawLaserFencePreview(true, CellStruct{5, 5});
	d = spy.Draws();
	Check("fence: the alpha flags", d.size() == 3 && Piece(d[0], shape, 330, 104, 2, 0x10606, palette)
		&& Piece(d[2], shape, 360, 179, 0, 0x10606, palette));

	// Another house's post, a terrain object, an impassable cell or a
	// building that is no post ends a direction with nothing drawn.
	layout.North.Owner = &other;
	spy.Clear();
	tactical.DrawLaserFencePreview(false, CellStruct{5, 5});
	Check("fence: another house's post", spy.Count() == 2);
	layout.North.Owner = &player;
	{
		FakeObject tree(AbstractType::Terrain);
		CellClass & cell = worldPointer->At(6, 5);
		cell.FirstObject = &tree;
		spy.Clear();
		tactical.DrawLaserFencePreview(false, CellStruct{5, 5});
		Check("fence: a terrain object stops it", spy.Count() == 1);
		cell.FirstObject = nullptr;
	}
	worldPointer->At(7, 5).Passability = 6;
	spy.Clear();
	tactical.DrawLaserFencePreview(false, CellStruct{5, 5});
	Check("fence: an impassable cell stops it", spy.Count() == 1);
	worldPointer->At(7, 5).Passability = 0;
	layout.East.Type = &plainType;
	spy.Clear();
	tactical.DrawLaserFencePreview(false, CellStruct{5, 5});
	Check("fence: a building that is no post", spy.Count() == 1);
	layout.East.Type = &postType;

	// The range: two cells reach the north post (one walked) but not the
	// east one (two walked); none, nothing.
	postType.GuardRange = 2 * 256;
	spy.Clear();
	tactical.DrawLaserFencePreview(false, CellStruct{5, 5});
	d = spy.Draws();
	Check("fence: a range of two", d.size() == 1 && Piece(d[0], shape, 330, 104, 2, 0x20606, palette));
	postType.GuardRange = 255;
	spy.Clear();
	tactical.DrawLaserFencePreview(false, CellStruct{5, 5});
	Check("fence: no range", spy.Count() == 0);
	postType.GuardRange = 4 * 256;

	display.CurrentBuilding = nullptr;
	Retire(placing);
}

void TestFirestorm(TacticalClass & tactical, ShapeSpy::Spy & spy, ShapeSpy::Palette & palette, SHPStruct * shape)
{
	DisplayClass & display = DisplayClass::Instance;
	Placing placing;
	placing.Type = &fireType;
	display.CurrentBuilding = &placing;
	// North: (5, 4) at level 2, then the player's wall at (5, 3). East:
	// the player's plain building at (7, 5) is in the way of the wall at
	// (8, 5). South: an overlay at (5, 6). West: (4, 5) free, then the
	// player's wall at (3, 5).
	Standing north(&fireType, &player, 5, 3);
	Standing plain(&plainType, &player, 7, 5);
	Standing east(&fireType, &player, 8, 5);
	Standing west(&fireType, &player, 3, 5);
	worldPointer->At(5, 4).Level = 2;
	worldPointer->At(5, 6).OverlayTypeIndex = 5;

	spy.Clear();
	tactical.DrawFirestormPreview(false, CellStruct{5, 5});
	std::vector<ShapeSpy::Drawn> d = spy.Draws();
	Check("firestorm: two pieces", d.size() == 2);
	if (d.size() == 2) {
		Check("firestorm: north", Piece(d[0], shape, 330, 104, 2, 0x20606, palette));
		// (4, 5): (-30, 135) on the screen.
		Check("firestorm: west", Piece(d[1], shape, 270, 134, 0, 0x20606, palette));
	}
	// Another house's wall: the walk asks CanThisExistHere, which the
	// building refuses.
	west.Owner = &other;
	spy.Clear();
	tactical.DrawFirestormPreview(true, CellStruct{5, 5});
	d = spy.Draws();
	Check("firestorm: another house's wall", d.size() == 1 && Piece(d[0], shape, 330, 104, 2, 0x10606, palette));
	west.Owner = &player;
	// Another house's firestorm wall in the way of the east one stops that
	// walk the same way; north and west draw.
	plain.Type = &fireType;
	plain.Owner = &other;
	spy.Clear();
	tactical.DrawFirestormPreview(false, CellStruct{5, 5});
	Check("firestorm: another house's wall in the way", spy.Count() == 2);

	Tidy();
	display.CurrentBuilding = nullptr;
	Retire(placing);
}

void TestWall(TacticalClass & tactical, ShapeSpy::Spy & spy, ShapeSpy::Palette & palette, SHPStruct * shape)
{
	DisplayClass & display = DisplayClass::Instance;
	Placing placing;
	placing.Type = &wallType;
	display.CurrentBuilding = &placing;
	// North: (5, 4) at level 2, then the player's wall at (5, 3). East:
	// two free cells, then the player's wall at (8, 5). South: an unowned
	// wall at (5, 6). West: another overlay at (4, 5).
	worldPointer->At(5, 4).Level = 2;
	worldPointer->At(5, 3).OverlayTypeIndex = 3;
	worldPointer->At(5, 3).WallOwnerIndex = 2;
	worldPointer->At(8, 5).OverlayTypeIndex = 3;
	worldPointer->At(8, 5).WallOwnerIndex = 2;
	worldPointer->At(5, 6).OverlayTypeIndex = 3;
	worldPointer->At(4, 5).OverlayTypeIndex = 5;

	spy.Clear();
	tactical.DrawWallPreview(false, CellStruct{5, 5});
	std::vector<ShapeSpy::Drawn> d = spy.Draws();
	Check("wall: three pieces", d.size() == 3);
	if (d.size() == 3) {
		Check("wall: north", Piece(d[0], shape, 330, 104, 2, 0x20606, palette));
		Check("wall: east, the first", Piece(d[1], shape, 330, 164, 0, 0x20606, palette));
		Check("wall: east, the second", Piece(d[2], shape, 360, 179, 0, 0x20606, palette));
	}
	// A wall nobody owns is not the one looked for, and CanThisExistHere
	// refuses the overlay: the east walk ends with nothing.
	worldPointer->At(8, 5).WallOwnerIndex = -1;
	spy.Clear();
	tactical.DrawWallPreview(false, CellStruct{5, 5});
	Check("wall: an unowned wall", spy.Count() == 1);
	worldPointer->At(8, 5).WallOwnerIndex = 2;
	// Another wall type.
	wallOverlay.ArrayIndex = 4;
	spy.Clear();
	tactical.DrawWallPreview(false, CellStruct{5, 5});
	Check("wall: another overlay", spy.Count() == 0);
	wallOverlay.ArrayIndex = 3;
	// No overlay to turn into: nothing.
	wallType.ToOverlay = nullptr;
	spy.Clear();
	tactical.DrawWallPreview(false, CellStruct{5, 5});
	Check("wall: no ToOverlay", spy.Count() == 0);
	wallType.ToOverlay = &wallOverlay;

	Tidy();
	display.CurrentBuilding = nullptr;
	Retire(placing);
}

void TestGrid(TacticalClass & tactical, WWMouseClass & mouse, Grid & grid)
{
	DisplayClass & display = DisplayClass::Instance;
	ResetDisplay();
	display.CurrentBuildingType = &plainType;
	display.CurrentFoundation_Data = Ell; // bounds 2 x 2
	display.CurrentFoundation_CenterCell = CellStruct{6, 4};
	display.CurrentFoundation_TopLeftOffset = CellStruct{1, 0};
	mouse.XY1 = Point2D{100, 100};

	// (7, 4), (7, 5), (8, 4) (not legal: x - y is 4), (8, 5).
	grid.Asked.clear();
	tactical.DrawPlacement(false);
	Check("grid: three legal cells", grid.Asked.size() == 3);
	if (grid.Asked.size() == 3) {
		Check("grid: (7, 4)", Asked(grid.Asked[0], 7, 4, 360, 165, false));
		Check("grid: (7, 5)", Asked(grid.Asked[1], 7, 5, 330, 180, false));
		Check("grid: (8, 5)", Asked(grid.Asked[2], 8, 5, 360, 195, false));
	}
	grid.Asked.clear();
	tactical.DrawPlacement(true);
	Check("grid: alpha passed on", grid.Asked.size() == 3 && grid.Asked[1].Alpha);

	// The mouse must be in the view, every edge but the far ones inclusive.
	auto count = [&](int x, int y) {
		mouse.XY1 = Point2D{x, y};
		grid.Asked.clear();
		tactical.DrawPlacement(false);
		return grid.Asked.size();
	};
	Check("grid: the mouse at the corner", count(0, 0) == 3);
	Check("grid: the mouse at the far corner", count(639, 399) == 3);
	Check("grid: the mouse right of the view", count(640, 100) == 0);
	Check("grid: the mouse below the view", count(100, 400) == 0);
	Check("grid: the mouse left of the view", count(-1, 100) == 0);
	Check("grid: the mouse above the view", count(100, -1) == 0);
	mouse.XY1 = Point2D{100, 100};

	// A gate: the cells from one before to two after, (4, 4) to (7, 7).
	display.CurrentBuildingType = &gateType;
	display.CurrentFoundation_CenterCell = CellStruct{5, 5};
	display.CurrentFoundation_TopLeftOffset = CellStruct{0, 0};
	grid.Asked.clear();
	tactical.DrawPlacement(false);
	Check("grid: a gate's sixteen", grid.Asked.size() == 16);
	if (grid.Asked.size() == 16) {
		Check("grid: a gate's first", Asked(grid.Asked[0], 4, 4, 270, 120, false));
		Check("grid: a gate's second, one down", Asked(grid.Asked[1], 4, 5, 240, 135, false));
		Check("grid: a gate's last", Asked(grid.Asked[15], 7, 7, 270, 210, false));
	}
	ResetDisplay();
}

void TestArmageddon(TacticalClass & tactical, WWMouseClass & mouse, Grid & grid)
{
	DisplayClass & display = DisplayClass::Instance;
	ResetDisplay();
	Placing placing;
	placing.Type = &plainType;
	placing.Location = CoordStruct{0, 0, 0};
	display.CurrentBuildingType = &plainType;
	display.CurrentBuilding = &placing;
	display.CurrentFoundation_Data = Ell;
	display.CurrentFoundation_CenterCell = CellStruct{6, 4};
	display.CurrentFoundation_TopLeftOffset = CellStruct{1, 0};
	display.CurrentBuildingTypeCopy = &plainType; // not drawn in this mode
	display.CurrentFoundationCopy_Data = Ell;
	display.CurrentFoundationCopy_CenterCell = CellStruct{6, 6};
	mouse.XY1 = Point2D{100, 100};
	worldPointer->At(7, 4).Level = 1;

	// Outside Armageddon mode the object stays put; the copy's grid is
	// drawn (four more squares).
	grid.Asked.clear();
	tactical.DrawPlacement(false);
	Check("armageddon: off, nothing moved", placing.Drawn == 0 && placing.Location.X == 0);
	Check("armageddon: off, the copy's grid too", grid.Asked.size() == 7);

	// On: moved to the corner of (7, 4) at its height (level 1, 104), drawn
	// there: (90, 165 - 26) less TacticalPos.
	Unsorted::ArmageddonMode = true;
	grid.Asked.clear();
	tactical.DrawPlacement(false);
	Check("armageddon: the grid, not the copy's", grid.Asked.size() == 3);
	Check("armageddon: moved to the corner", placing.Location.X == 1792 && placing.Location.Y == 1024
		&& placing.Location.Z == 104);
	Check("armageddon: drawn there", placing.Drawn == 1 && placing.At.X == 390 && placing.At.Y == 139
		&& placing.Bounds == &DSurface::ViewBounds);

	// A tile type: the centre, not drawn.
	display.CurrentBuildingType = &tileKind;
	placing.Drawn = 0;
	tactical.DrawPlacement(false);
	Check("armageddon: a tile type to the centre", placing.Location.X == 1920 && placing.Location.Y == 1152
		&& placing.Location.Z == 104);
	Check("armageddon: a tile type not drawn", placing.Drawn == 0);

	Tidy();
	ResetDisplay();
	Retire(placing);
}

void TestPreviews(TacticalClass & tactical, WWMouseClass & mouse, Grid & grid, ShapeSpy::Spy & spy)
{
	DisplayClass & display = DisplayClass::Instance;
	ResetDisplay();
	Placing placing;
	placing.Type = &postType;
	display.CurrentBuildingType = &postType;
	display.CurrentBuilding = &placing;
	display.CurrentFoundation_Data = Single;
	display.CurrentFoundation_CenterCell = CellStruct{5, 5};
	mouse.XY1 = Point2D{100, 100};

	{
		FenceLayout layout;
		grid.Asked.clear();
		spy.Clear();
		tactical.DrawPlacement(false);
		Check("previews: the post's square", grid.Asked.size() == 1 && Asked(grid.Asked[0], 5, 5, 270, 150, false));
		Check("previews: a post's fence", spy.Count() == 3);
		// A refused square: no preview.
		grid.Refused = &worldPointer->At(5, 5);
		spy.Clear();
		tactical.DrawPlacement(false);
		Check("previews: refused, none", spy.Count() == 0);
		grid.Refused = nullptr;
		// Not a building being placed: none.
		placing.Kind = AbstractType::Unit;
		spy.Clear();
		tactical.DrawPlacement(false);
		Check("previews: not a building, none", spy.Count() == 0);
		placing.Kind = AbstractType::Building;
		// Neither post, firestorm nor wall: none.
		placing.Type = &plainType;
		spy.Clear();
		tactical.DrawPlacement(false);
		Check("previews: a plain building, none", spy.Count() == 0);
	}
	{
		// A firestorm wall with its kind north of (5, 5).
		placing.Type = &fireType;
		Standing north(&fireType, &player, 5, 3);
		spy.Clear();
		tactical.DrawPlacement(false);
		Check("previews: a firestorm wall's", spy.Count() == 1);
		// A wall: the same cells as an overlay.
		placing.Type = &wallType;
		worldPointer->At(5, 2).OverlayTypeIndex = 3;
		worldPointer->At(5, 2).WallOwnerIndex = 2;
		spy.Clear();
		tactical.DrawPlacement(false);
		// (5, 3) holds the firestorm building: CanThisExistHere refuses it.
		Check("previews: a wall's, stopped by the building", spy.Count() == 0);
		worldPointer->At(5, 3).OverlayTypeIndex = 3;
		worldPointer->At(5, 3).WallOwnerIndex = 2;
		spy.Clear();
		tactical.DrawPlacement(false);
		Check("previews: a wall's", spy.Count() == 1);
		// A ToOverlay that is no wall: none.
		wallOverlay.Wall = false;
		spy.Clear();
		tactical.DrawPlacement(false);
		Check("previews: an overlay that is no wall", spy.Count() == 0);
		wallOverlay.Wall = true;
	}
	Tidy();
	ResetDisplay();
	Retire(placing);
}

void TestCopy(TacticalClass & tactical, WWMouseClass & mouse, Grid & grid)
{
	DisplayClass & display = DisplayClass::Instance;
	ResetDisplay();
	display.CurrentBuildingTypeCopy = &plainType;
	display.CurrentFoundationCopy_Data = Ell;
	display.CurrentFoundationCopy_CenterCell = CellStruct{6, 6};
	display.CurrentFoundationCopy_TopLeftOffset = CellStruct{0, 1};
	// No building type placed: the mouse is not looked at.
	mouse.XY1 = Point2D{640, 100};
	grid.Refused = &worldPointer->At(6, 7); // its answer is not read
	grid.Asked.clear();
	tactical.DrawPlacement(true);
	Check("copy: four squares", grid.Asked.size() == 4);
	if (grid.Asked.size() == 4) {
		Check("copy: (6, 7)", Asked(grid.Asked[0], 6, 7, 240, 195, true));
		Check("copy: (6, 8)", Asked(grid.Asked[1], 6, 8, 210, 210, true));
		Check("copy: (7, 7)", Asked(grid.Asked[2], 7, 7, 270, 210, true));
		Check("copy: (7, 8)", Asked(grid.Asked[3], 7, 8, 240, 225, true));
	}
	grid.Refused = nullptr;

	// A gate copy: (5, 6) to (8, 9), but (5, 9) is not legal (x - y is -4).
	display.CurrentBuildingTypeCopy = &gateType;
	grid.Asked.clear();
	tactical.DrawPlacement(false);
	Check("copy: a gate's fifteen", grid.Asked.size() == 15 && Asked(grid.Asked[0], 5, 6, 240, 165, false));

	// Quirk: a placed gate leaves the copy's grid starting at (-1, -1)
	// too: (5, 6) to (7, 8), nine squares after the gate's sixteen.
	display.CurrentBuildingTypeCopy = &plainType;
	display.CurrentBuildingType = &gateType;
	display.CurrentFoundation_CenterCell = CellStruct{5, 5};
	mouse.XY1 = Point2D{100, 100};
	grid.Asked.clear();
	tactical.DrawPlacement(false);
	Check("copy: after a gate, nine", grid.Asked.size() == 25);
	if (grid.Asked.size() == 25) {
		Check("copy: after a gate, from (5, 6)", Asked(grid.Asked[16], 5, 6, 240, 165, false));
		Check("copy: after a gate, to (7, 8)", Asked(grid.Asked[24], 7, 8, 240, 225, false));
	}
	// The mouse outside the view: not even the copy.
	mouse.XY1 = Point2D{100, 400};
	grid.Asked.clear();
	tactical.DrawPlacement(false);
	Check("copy: the mouse outside, nothing", grid.Asked.empty());
	ResetDisplay();
}

} // namespace

int main()
{
	static World world;
	worldPointer = &world;
	std::unique_ptr<Kit> const things = std::make_unique<Kit>();
	kit = things.get();
	TacticalClass & tactical = world.Tactical;
	tactical.TacticalPos = Point2D{-300, 0};
	double const savedFactor = TacticalClass::HeightToPixelFactor;
	TacticalClass::HeightToPixelFactor = 0.25;
	bool const savedActive = Game::IsActive;
	Game::IsActive = true; // the cells' objects are looked at only in a game

	ShapeSpy::Spy spy;
	ShapeSpy::Palette palette;
	ShapeSpy::Sprite place(60, 30, 1);
	spy.Watch(place);
	void * const savedPlace = DisplayClass::PlaceShape;
	ConvertClass * const savedPal = ShapeButtonClass::PalettePal;
	DisplayClass::PlaceShape = place.Get();
	ShapeButtonClass::PalettePal = palette.Get();

	WWMouseClass mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;

	player.ArrayIndex = 2;
	player.IsHumanPlayer = true;
	other.ArrayIndex = 5;
	HouseClass::CurrentPlayer = &player;
	// CanThisExistHere looks a wall's owner up by index.
	HouseClass * houses[6] = {nullptr, nullptr, &player, nullptr, nullptr, &other};
	HouseClass ** const savedHouses = HouseClass::ArrayItems;
	int const savedHouseCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 6;

	postType.LaserFencePost = true;
	postType.GuardRange = 4 * 256;
	fireType.FirestormWall = true;
	fireType.GuardRange = 4 * 256;
	fireType.SpeedType = 2; // clear ground costs 1 (the world)
	wallOverlay.ArrayIndex = 3;
	wallOverlay.Wall = true;
	wallType.ToOverlay = &wallOverlay;
	wallType.GuardRange = 4 * 256;
	wallType.SpeedType = 2;
	gateType.Gate = true;

	Grid grid;
	{
		Pending::Handler square(0x47EC90,
			[&](CellClass * self, Point2D const * where, RectangleStruct const * bounds, bool alpha) {
				grid.Asked.push_back(Square{self, *where, bounds, alpha});
				return self != grid.Refused;
			});
		SHPStruct * const shape = place.Get();
		TestFence(tactical, spy, palette, shape);
		TestFirestorm(tactical, spy, palette, shape);
		TestWall(tactical, spy, palette, shape);
		TestGrid(tactical, mouse, grid);
		TestArmageddon(tactical, mouse, grid);
		TestPreviews(tactical, mouse, grid, spy);
		TestCopy(tactical, mouse, grid);
	}

	wallType.ToOverlay = nullptr;
	HouseClass::ArrayItems = savedHouses;
	HouseClass::ArrayCount = savedHouseCount;
	HouseClass::CurrentPlayer = nullptr;
	WWMouseClass::Instance = savedMouse;
	ShapeButtonClass::PalettePal = savedPal;
	DisplayClass::PlaceShape = savedPlace;
	Game::IsActive = savedActive;
	TacticalClass::HeightToPixelFactor = savedFactor;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
