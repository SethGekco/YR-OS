// FoggedObjectClass::DrawIn (wave 19a, foundation pass) on the wave 10a
// world.
// VERIFIES 0x4D1890
//
// Expected values by hand from the disassembly. The draws run
// CC_Draw_Shape (0x4AED70, converted) into tests/w12u_shapespy.h's screen
// and are read back from it (the point relative to the area's corner, the
// palette, the frame, the blitter entry the flags pick, the brightness);
// DepthAt is that file's model of the depth formula. The cell overlay
// drawers (0x47F6A0, 0x47F510) are converted and run too.
//
// The view: TacticalPos {-100, -20}, ViewBounds {8, 4, 640, 400}; the area
// {20, 10, 600, 380}. HeightToPixelFactor is 1/64, so AdjustForZ is 0 for
// height 0 and 4 for 256. CoordsToClient of a lepton point (x, y, 0) is
// ((x - y) * 30 / 256 + 100, (x + y) * 15 / 256 + 20), so:
//  - cell (5, 5)'s centre {1408, 1408, 0}: client (100, 185); a terrain
//    picture at (100 + 8 - 20, 185 + 4 - 10) = (88, 179);
//  - its corner {1280, 1280, 0} (also the centre less 128 each way):
//    client (100, 170); a building's pictures at (88, 164); the overlay's
//    point (70, 170), which the overlay drawer moves by its offset (30,
//    ViewBounds.Y - level * 15 + 15 = 19) less the area's corner: (80,
//    179);
//  - a smudge with Bounds {150, 60, ...}: (150 + 100 + 8 + 30 - 20, 60 +
//    20 + 4 - 10) = (268, 74).
// A building type of foundation 2x3 with ZShapePointMove {5, 7}: the depth
// shape's offset is {5 + 0x90, 7 + 0xAC} less AdjustForZShapeMove({256,
// 512}) = (-30, 45): {179, 134}.
#include "w10a_world.h"
#include "w12u_shapespy.h"

#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/colorscheme.h"
#include "foggedobject/foggedobjectclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "particle/particleclass.h"
#include "smudge/smudgetypeclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "terraintype/terraintypeclass.h"

#include <cstdio>
#include <initializer_list>
#include <vector>

using namespace W10a;

namespace {

World * world = nullptr;

RectangleStruct const Area{20, 10, 600, 380};
CoordStruct const Centre{1408, 1408, 0};

struct Scene
{
	ShapeSpy::Spy Spy;
	ShapeSpy::Palette CellLight; // cell (5, 5)'s LightConvert
	ShapeSpy::Palette Anim;      // ParticleClass::AnimPalette (ANIM.PAL)
	ShapeSpy::Palette Scheme;    // the owner's colour scheme's LightConvert
	ShapeSpy::Sprite Terrain{20, 10, 8};
	ShapeSpy::Sprite Smudge{12, 6, 4};
	ShapeSpy::Sprite Overlay{6, 4, 8};
	ShapeSpy::Sprite Building{40, 20, 8, 10};
	ShapeSpy::Sprite Bib{30, 10, 4};
	ShapeSpy::Sprite Animation{16, 8, 4};
	ShapeSpy::Sprite Depth{1, 1, 1};
};

Scene * scene = nullptr;

std::vector<ShapeSpy::Drawn> Draw(RectangleStruct const & area = Area)
{
	scene->Spy.Clear();
	FoggedObjectClass::DrawIn(area);
	return scene->Spy.Draws(Point2D{area.X, area.Y});
}

// One draw as expected: the sprite and frame at `x`, `y`, through
// `palette`, the entry of `flags`, the depth of `zAdjust` and `zGradient`
// for its row, `brightness`, no remap or tint, on the screen.
bool Is(ShapeSpy::Drawn const & d, ShapeSpy::Sprite & sprite, int frame, int x, int y, ShapeSpy::Palette & palette,
	unsigned flags, int zAdjust, int zGradient, int brightness)
{
	return d.Target == &scene->Spy.Screen && d.Shape == sprite.Get() && d.Frame == frame && d.Where.X == x
		&& d.Where.Y == y && d.Convert == palette.Get() && d.Entry == palette.EntryFor(flags)
		&& d.Depth == ShapeSpy::Spy::DepthAt(d.Pixel.Y, zAdjust, zGradient) && d.Brightness == brightness
		&& d.Remap == nullptr && d.Tint == 0;
}

// The cell's lighting numbers.
struct Lights
{
	LightConvertClass * Convert;
	unsigned Intensity;
	unsigned short Words[7];

	bool operator==(Lights const & other) const
	{
		for (int i = 0; i < 7; ++i) {
			if (Words[i] != other.Words[i]) {
				return false;
			}
		}
		return Convert == other.Convert && Intensity == other.Intensity;
	}
};

Lights Read(CellClass const & cell)
{
	return Lights{cell.LightConvert, cell.Intensity, {cell.Ambient, cell.Intensity_Normal, cell.Intensity_Terrain,
		cell.Color1_Blue, cell.Color2_Red, cell.Color2_Green, cell.Color2_Blue}};
}

void Write(CellClass & cell, Lights const & lights)
{
	cell.LightConvert = lights.Convert;
	cell.Intensity = lights.Intensity;
	cell.Ambient = lights.Words[0];
	cell.Intensity_Normal = lights.Words[1];
	cell.Intensity_Terrain = lights.Words[2];
	cell.Color1_Blue = lights.Words[3];
	cell.Color2_Red = lights.Words[4];
	cell.Color2_Green = lights.Words[5];
	cell.Color2_Blue = lights.Words[6];
}

// Whether the cell's numbers, after a draw from the scene's numbers with
// no light, are what CellClass::InitLightConvert(null, 0x10000, 0, 1000,
// 1000, 1000) (verified elsewhere) leaves from those numbers, and differ
// from them. The scene's numbers and light are put back.
Lights SceneLights{nullptr, 0x10000, {0, 600, 700, 1000, 1000, 1000, 1000}};
bool AskedForLight(CellClass & cell)
{
	Lights const after = Read(cell);
	Lights before = SceneLights;
	before.Convert = nullptr;
	Write(cell, before);
	cell.InitLightConvert(nullptr, 0x10000, 0, 1000, 1000, 1000);
	Lights const expected = Read(cell);
	Write(cell, SceneLights);
	cell.LightConvert = scene->CellLight.Get();
	return after == expected && !(after == before);
}

// A fogged object of `kind` at cell (5, 5)'s centre, entered in Index under
// its key, Bounds covering the map.
FoggedObjectClass * Make(AbstractType kind)
{
	FoggedObjectClass * const object = new FoggedObjectClass();
	object->CoveredType = kind;
	object->Location = Centre;
	object->Bounds = RectangleStruct{-1000, -1000, 4000, 4000};
	FoggedObjectClass::Index.Add_Index(FoggedObjectClass::IndexKey(CellStruct{5, 5}, kind), object);
	return object;
}

void TestTerrain(TerrainTypeClass & type)
{
	FoggedObjectClass * const object = Make(AbstractType::Terrain);
	CellClass & cell = world->At(5, 5);
	Check("terrain: the index not sorted after the entry", !FoggedObjectClass::Index.IsSorted);

	// No picture: nothing (guard); the index sorted on the way.
	std::vector<ShapeSpy::Drawn> draws = Draw();
	Check("terrain without pictures: nothing, the index sorted", draws.empty() && FoggedObjectClass::Index.IsSorted);

	object->DrawRecords.AddItem(FoggedObjectClass::DrawRecord{&type, 3, false, 0});
	draws = Draw();
	CheckIs("terrain: the picture and its shadow", static_cast<long long>(draws.size()), 2);
	if (draws.size() == 2) {
		Check("terrain: frame 3 at (88, 179) through the cell's light at its terrain light, 0x4E00, 4 closer, "
			  "gradient 2",
			Is(draws[0], scene->Terrain, 3, 88, 179, scene->CellLight, 0x4E00, -4, 2, 700));
		Check("terrain: the shadow, frame 3 + 8 / 2, 0x4601, 2 closer, gradient 0, 1000",
			Is(draws[1], scene->Terrain, 7, 88, 179, scene->CellLight, 0x4601, -2, 0, 1000));
	}

	// Without DrawShadows: the picture alone.
	TechnoClass::DrawShadows = false;
	draws = Draw();
	Check("terrain without shadows: the picture alone", draws.size() == 1
		&& Is(draws[0], scene->Terrain, 3, 88, 179, scene->CellLight, 0x4E00, -4, 2, 700));
	TechnoClass::DrawShadows = true;

	// Raised by 256: 4 pixels up, both 4 closer.
	object->Location.Z = 256;
	draws = Draw();
	Check("terrain raised: 4 up, both depths 4 closer", draws.size() == 2
		&& Is(draws[0], scene->Terrain, 3, 88, 175, scene->CellLight, 0x4E00, -8, 2, 700)
		&& Is(draws[1], scene->Terrain, 7, 88, 175, scene->CellLight, 0x4601, -6, 0, 1000));
	object->Location.Z = 0;

	// Odd frame counts halve toward zero: 7 frames, shadow frame 3 + 3.
	scene->Terrain.Get()->Frames = 7;
	draws = Draw();
	Check("terrain: 7 frames, the shadow frame 6", draws.size() == 2 && draws[1].Frame == 6);
	scene->Terrain.Get()->Frames = 8;

	// The cell without a light: CellClass::InitLightConvert(null, 0x10000,
	// 0, 1000, 1000, 1000) is asked for one (none can be made without a
	// primary surface, so nothing is drawn); the cell's numbers are what
	// that call leaves.
	cell.LightConvert = nullptr;
	Check("terrain on a cell without a light: nothing drawn", Draw().empty());
	Check("terrain on a cell without a light: the cell's light asked for", AskedForLight(cell));

	// The flag at +0x74 clear: nothing.
	object->unknown_74 = false;
	Check("terrain, flag clear: nothing", Draw().empty());
	object->unknown_74 = true;

	// Kinds without a drawer: nothing.
	object->CoveredType = AbstractType::Unit;
	Check("a unit: nothing", Draw().empty());
	object->CoveredType = AbstractType::Terrain;

	// No game window, or no tactical view: nothing.
	void * const window = Game::hWnd;
	Game::hWnd = nullptr;
	Check("no game window: nothing", Draw().empty());
	Game::hWnd = window;
	TacticalClass * const view = TacticalClass::Instance;
	TacticalClass::Instance = nullptr;
	Check("no tactical view: nothing", Draw().empty());
	TacticalClass::Instance = view;
	// No surface: nothing drawn (guard).
	Surface * const temp = DSurface::Temp;
	DSurface::Temp = nullptr;
	scene->Spy.Clear();
	FoggedObjectClass::DrawIn(Area);
	DSurface::Temp = temp;
	Check("no surface: nothing", scene->Spy.Count() == 0);

	delete object;
}

void TestSmudge(SmudgeTypeClass & type)
{
	FoggedObjectClass * const object = Make(AbstractType::Smudge);
	object->Bounds = RectangleStruct{150, 60, 60, 30};
	object->unknown_54 = 1;
	object->unknown_58 = 2;
	CellClass & cell = world->At(5, 5);

	std::vector<ShapeSpy::Drawn> draws = Draw();
	Check("smudge: one draw", draws.size() == 1);
	if (draws.size() == 1) {
		Check("smudge: type 1's frame 2 at Bounds' corner 30 right, the cell's light at its terrain light, 0xE00, "
			  "the height's depth, gradient 2",
			Is(draws[0], scene->Smudge, 2, 268, 74, scene->CellLight, 0xE00, 0, 2, 700));
	}
	// Raised: the depth 4 closer, the point (from Bounds) unmoved.
	object->Location.Z = 256;
	draws = Draw();
	Check("smudge raised: 4 closer, same point", draws.size() == 1
		&& Is(draws[0], scene->Smudge, 2, 268, 74, scene->CellLight, 0xE00, -4, 2, 700));
	object->Location.Z = 0;

	// Bounds touching the area's left edge: not drawn; one pixel over:
	// drawn. On the screen {Bounds.X + 108, Bounds.Y + 24, ...}.
	object->Bounds = RectangleStruct{-98, 50, 10, 10};
	Check("smudge: Bounds ending at the area's edge, nothing", Draw().empty());
	object->Bounds.Width = 11;
	draws = Draw();
	Check("smudge: one pixel into the area, drawn at (-98 + 118, 50 + 14)", draws.size() == 1
		&& Is(draws[0], scene->Smudge, 2, 20, 64, scene->CellLight, 0xE00, 0, 2, 700));
	object->Bounds = RectangleStruct{150, 60, 60, 30};

	// A number out of the list, a type without a picture: nothing.
	object->unknown_54 = 2;
	Check("smudge number 2 of 2: nothing", Draw().empty());
	object->unknown_54 = -1;
	Check("smudge number -1: nothing", Draw().empty());
	object->unknown_54 = 1;
	type.Image = nullptr;
	Check("smudge type without a picture: nothing", Draw().empty());
	type.Image = scene->Smudge.Get();

	// The cell without a light: none is made, nothing drawn (guard).
	cell.LightConvert = nullptr;
	Check("smudge on a cell without a light: nothing, no light made", Draw().empty() && cell.LightConvert == nullptr);
	cell.LightConvert = scene->CellLight.Get();

	delete object;
}

void TestOverlay()
{
	FoggedObjectClass * const object = Make(AbstractType::Overlay);
	object->unknown_24 = 3;
	object->unknown_2C = 0x102;
	CellClass & cell = world->At(5, 5);
	cell.OverlayTypeIndex = -1;
	cell.OverlayData = 0;

	std::vector<ShapeSpy::Drawn> draws = Draw();
	Check("overlay: the picture and its shadow", draws.size() == 2);
	if (draws.size() == 2) {
		// A plain overlay: frame OverlayData (the low byte of +0x2C), the
		// cell's light at its terrain light, 15 + 2 farther, gradient 2;
		// its shadow frame 8 / 2 + 2, 2 farther, gradient 0, 1000.
		Check("overlay: overlay 3, frame 2, at (80, 179)",
			Is(draws[0], scene->Overlay, 2, 80, 179, scene->CellLight, 0x4E00, -17, 2, 700));
		Check("overlay: its shadow, frame 6",
			Is(draws[1], scene->Overlay, 6, 80, 179, scene->CellLight, 0x4601, -2, 0, 1000));
	}
	Check("overlay: the cell's own overlay and frame back", cell.OverlayTypeIndex == -1 && cell.OverlayData == 0);

	// The cell's own overlay is put back, whatever it was.
	cell.OverlayTypeIndex = 1;
	cell.OverlayData = 9;
	draws = Draw();
	Check("overlay over another: drawn as the fogged one, the cell's back", draws.size() == 2
		&& draws[0].Frame == 2 && cell.OverlayTypeIndex == 1 && cell.OverlayData == 9);
	cell.OverlayTypeIndex = -1;
	cell.OverlayData = 0;

	delete object;
}

struct Building
{
	BuildingTypeClass & Type;
	AnimTypeClass & Anim;
	TerrainTypeClass & Other;
	HouseClass & House;
};

void TestBuilding(Building const & b)
{
	FoggedObjectClass * const object = Make(AbstractType::Building);
	object->Owner = &b.House;
	object->DrawRecords.AddItem(FoggedObjectClass::DrawRecord{&b.Type, 1, false, 0});
	CellClass & cell = world->At(5, 5);

	// The building's picture through the house's light at the cell's
	// normal light plus ExtraLight (600 + 50), NormalZAdjust 6 - 2 farther
	// than the height's, gradient 2; its shadow (frame 1 + 4) 2 farther,
	// gradient 0, 1000, 0x4E01; the bib (frame 1) 3 farther, gradient 0.
	std::vector<ShapeSpy::Drawn> draws = Draw();
	CheckIs("building: the picture, its shadow and the bib", static_cast<long long>(draws.size()), 3);
	if (draws.size() == 3) {
		Check("building: frame 1 at (88, 164)",
			Is(draws[0], scene->Building, 1, 88, 164, scene->Scheme, 0x4E00, 4, 2, 650) && draws[0].Column == 0);
		Check("building: the shadow, frame 5",
			Is(draws[1], scene->Building, 5, 88, 164, scene->Scheme, 0x4E01, -2, 0, 1000));
		Check("building: the bib", Is(draws[2], scene->Bib, 1, 88, 164, scene->Scheme, 0x4E00, -3, 0, 650));
	}

	// The depth shape: offset {179, 134}. Its frame {-162, -124, 1000, 1}
	// lies under the picture's frame (10 x 1 at the corner of the 40 x 20
	// shape) from column 179 - 20 - 162 = -3, i.e. 3 on, in row 134 - 10
	// - 124 = 0: cut to columns 3 on. One row higher or lower: nothing of
	// the picture.
	BuildingClass::BuildingZShape = scene->Depth.Get();
	scene->Depth.Frame(0, -162, -124, 1000, 1);
	draws = Draw();
	Check("building with the depth shape: cut from column 3", draws.size() == 3 && draws[0].Shape == scene->Building.Get()
		&& draws[0].Frame == 1 && draws[0].Column == 3 && draws[1].Column == 0);
	scene->Depth.Frame(0, -162, -123, 1000, 1);
	draws = Draw();
	Check("building with the depth shape a row up: the shadow and the bib", draws.size() == 2
		&& draws[0].Frame == 5 && draws[1].Shape == scene->Bib.Get());
	scene->Depth.Frame(0, -162, -125, 1000, 1);
	Check("building with the depth shape a row down: the shadow and the bib", Draw().size() == 2);
	// A firestorm wall or a lit fence (the record's flag): no depth shape,
	// 2 farther, gradient 0.
	scene->Depth.Frame(0, -162, -123, 1000, 1);
	object->DrawRecords.Items[0].Flag08 = true;
	draws = Draw();
	Check("building, flagged: the whole picture 2 farther, gradient 0", draws.size() == 3
		&& Is(draws[0], scene->Building, 1, 88, 164, scene->Scheme, 0x4E00, -2, 0, 650) && draws[0].Column == 0);
	object->DrawRecords.Items[0].Flag08 = false;
	BuildingClass::BuildingZShape = nullptr;

	// The picture is cut at half the shape's height below its point (164
	// + 10 = 174 rows of the area): a frame in row 19 of the shape (screen
	// row 10 + 154 + 19 = 183) is drawn, one in row 20 is not; the bib
	// (the whole area) is.
	scene->Building.Frame(1, 0, 19, 10, 1);
	scene->Building.Frame(5, 0, 19, 10, 1);
	draws = Draw();
	Check("building: the last row of the cut drawn", draws.size() == 3 && draws[0].Pixel.Y == 183
		&& draws[1].Pixel.Y == 183);
	scene->Building.Frame(1, 0, 20, 10, 1);
	scene->Building.Frame(5, 0, 20, 10, 1);
	draws = Draw();
	Check("building: below the cut, the bib alone", draws.size() == 1 && draws[0].Shape == scene->Bib.Get());
	scene->Building.Frame(1, 0, 0, 10, 1);
	scene->Building.Frame(5, 0, 0, 10, 1);
	// The view so low that the cut ends at the area's top (TacticalPos.Y
	// 154: the point at (88, -10), 10 + -10 = 0 rows): the bib alone (its
	// frame moved 30 down to lie in the area).
	TacticalClass::Instance->TacticalPos.Y = 154;
	scene->Bib.Frame(1, 0, 30, 1, 1);
	draws = Draw();
	Check("building: an empty cut, the bib alone", draws.size() == 1 && draws[0].Shape == scene->Bib.Get()
		&& draws[0].Where.X == 88 && draws[0].Where.Y == -10);
	scene->Bib.Frame(1, 0, 0, 1, 1);
	TacticalClass::Instance->TacticalPos.Y = -20;

	// TerrainPalette: the cell's light for all three.
	b.Type.TerrainPalette = true;
	draws = Draw();
	Check("building, TerrainPalette: the cell's light", draws.size() == 3 && draws[0].Convert == scene->CellLight.Get()
		&& draws[1].Convert == scene->CellLight.Get() && draws[2].Convert == scene->CellLight.Get());
	b.Type.TerrainPalette = false;

	// The building's animations: the second record on.
	object->DrawRecords.AddItem(FoggedObjectClass::DrawRecord{&b.Other, 0, false, 0});
	object->DrawRecords.AddItem(FoggedObjectClass::DrawRecord{&b.Anim, 2, false, 9});
	draws = Draw();
	CheckIs("animation: drawn after the building, the other type passed over", static_cast<long long>(draws.size()), 4);
	if (draws.size() == 4) {
		Check("animation: frame 2 at (88, 164) through ANIM.PAL at the cell's normal light, 0x2E00, ZAdjust 9 - 2, "
			  "gradient 2",
			Is(draws[3], scene->Animation, 2, 88, 164, scene->Anim, 0x2E00, 7, 2, 600));
	}
	b.Anim.ShouldUseCellDrawer = true;
	b.Anim.UseNormalLight = true;
	b.Anim.Flat = true;
	draws = Draw();
	Check("animation, ShouldUseCellDrawer, UseNormalLight, Flat: the house's light, 1000, gradient 0",
		draws.size() == 4 && Is(draws[3], scene->Animation, 2, 88, 164, scene->Scheme, 0x2E00, 7, 0, 1000));
	b.Anim.UseNormalLight = false;
	b.Anim.Flat = false;
	// Raised by 256: the building's depths and the animation's 4 closer.
	object->Location.Z = 256;
	draws = Draw();
	Check("building raised: 4 up, 4 closer", draws.size() == 4
		&& Is(draws[0], scene->Building, 1, 88, 160, scene->Scheme, 0x4E00, 0, 2, 650)
		&& Is(draws[2], scene->Bib, 1, 88, 160, scene->Scheme, 0x4E00, -7, 0, 650)
		&& Is(draws[3], scene->Animation, 2, 88, 160, scene->Scheme, 0x2E00, 3, 2, 600));
	object->Location.Z = 0;
	// Above the detail level: passed over; at it: drawn.
	b.Anim.DetailLevel = 2;
	Check("animation above the detail level: passed over", Draw().size() == 3);
	GameOptionsClass::Instance.DetailLevel = 2;
	Check("animation at the detail level: drawn", Draw().size() == 4);
	GameOptionsClass::Instance.DetailLevel = 1;
	b.Anim.DetailLevel = 0;
	// Without a picture: passed over.
	b.Anim.Image = nullptr;
	Check("animation without a picture: passed over", Draw().size() == 3);
	b.Anim.Image = scene->Animation.Get();

	// No owner: no house light; the building's own pictures go undrawn
	// (guard) and a ShouldUseCellDrawer animation takes ANIM.PAL.
	object->Owner = nullptr;
	draws = Draw();
	Check("no owner: the animation alone, through ANIM.PAL", draws.size() == 1
		&& Is(draws[0], scene->Animation, 2, 88, 164, scene->Anim, 0x2E00, 7, 2, 600));
	object->Owner = &b.House;
	b.Anim.ShouldUseCellDrawer = false;

	// The cell without a light: its light is asked for after the
	// building's brightness is read (600 + 50 still; the house's light
	// draws).
	cell.LightConvert = nullptr;
	draws = Draw();
	Check("building on a cell without a light: drawn at the light read before", draws.size() >= 3
		&& Is(draws[0], scene->Building, 1, 88, 164, scene->Scheme, 0x4E00, 4, 2, 650));
	Check("building on a cell without a light: the cell's light asked for", AskedForLight(cell));

	// InvisibleInGame: the object is done, its animations too (kept).
	b.Type.InvisibleInGame = true;
	Check("building, InvisibleInGame: nothing at all", Draw().empty());
	b.Type.InvisibleInGame = false;

	// A record without a type: passed over (guard).
	object->DrawRecords.Items[1].Type = nullptr;
	Check("a record without a type: passed over", Draw().size() == 4);

	delete object;
}

void TestOrder(TerrainTypeClass & terrain)
{
	// A terrain object and a smudge on the same cell: the terrain's key
	// (kind 36) is the smaller, so it is drawn first, whatever the order
	// of entry.
	FoggedObjectClass * const smudge = Make(AbstractType::Smudge);
	smudge->Bounds = RectangleStruct{150, 60, 60, 30};
	smudge->unknown_54 = 1;
	smudge->unknown_58 = 2;
	FoggedObjectClass * const tree = Make(AbstractType::Terrain);
	tree->DrawRecords.AddItem(FoggedObjectClass::DrawRecord{&terrain, 3, false, 0});
	std::vector<ShapeSpy::Drawn> const draws = Draw();
	Check("order: the terrain object, its shadow, then the smudge", draws.size() == 3
		&& draws[0].Shape == scene->Terrain.Get() && draws[1].Shape == scene->Terrain.Get()
		&& draws[2].Shape == scene->Smudge.Get());
	// An area elsewhere: the smudge's Bounds miss it, the terrain object's
	// (the whole map) do not; the picture lies outside it.
	RectangleStruct const corner{600, 700, 20, 20};
	Check("order: an area away from both pictures, nothing", Draw(corner).empty());
	delete tree;
	delete smudge;
	CheckIs("order: the index empty again", FoggedObjectClass::Index.IndexCount, 0);
}

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	Scene theScene;
	scene = &theScene;
	for (ShapeSpy::Sprite * sprite : {&theScene.Terrain, &theScene.Smudge, &theScene.Overlay, &theScene.Building,
			 &theScene.Bib, &theScene.Animation}) {
		theScene.Spy.Watch(*sprite);
	}

	double const savedFactor = TacticalClass::HeightToPixelFactor;
	ConvertClass * const savedAnim = ParticleClass::AnimPalette;
	int const savedDetail = GameOptionsClass::Instance.DetailLevel;
	bool const savedShadows = TechnoClass::DrawShadows;
	SHPStruct * const savedDepth = BuildingClass::BuildingZShape;
	RectangleStruct const savedView = DSurface::ViewBounds;
	void * const savedWindow = Game::hWnd;
	int windowStandIn = 0;
	Game::hWnd = &windowStandIn;
	TacticalClass::HeightToPixelFactor = 1.0 / 64.0;
	ParticleClass::AnimPalette = theScene.Anim.Get();
	GameOptionsClass::Instance.DetailLevel = 1;
	TechnoClass::DrawShadows = true;
	BuildingClass::BuildingZShape = nullptr;
	DSurface::ViewBounds = RectangleStruct{8, 4, 640, 400};
	theWorld.Tactical.TacticalPos = Point2D{-100, -20};

	// 0x4E01 and 0x4601 both pick the shadow blitter, so the draws here
	// cannot tell those two apart; the others pick blitters of their own.
	Check("entries: 0x4E00, 0x4E01 (as 0x4601), 0xE00 and 0x2E00 pick blitters of their own",
		theScene.CellLight.EntryFor(0x4E00) != theScene.CellLight.EntryFor(0x4E01)
			&& theScene.CellLight.EntryFor(0x4E01) == theScene.CellLight.EntryFor(0x4601)
			&& theScene.CellLight.EntryFor(0xE00) != theScene.CellLight.EntryFor(0x4E00)
			&& theScene.CellLight.EntryFor(0xE00) != theScene.CellLight.EntryFor(0x4E01)
			&& theScene.CellLight.EntryFor(0x2E00) != theScene.CellLight.EntryFor(0x4E00)
			&& theScene.CellLight.EntryFor(0x2E00) != theScene.CellLight.EntryFor(0x4E01)
			&& theScene.CellLight.EntryFor(0x2E00) != theScene.CellLight.EntryFor(0xE00));

	CellClass & cell = theWorld.At(5, 5);
	Write(cell, SceneLights);
	cell.LightConvert = theScene.CellLight.Get();

	TerrainTypeClass & terrain = *new TerrainTypeClass(); // kept: types live on
	terrain.Image = theScene.Terrain.Get();

	SmudgeTypeClass & otherSmudge = *new SmudgeTypeClass(); // kept
	SmudgeTypeClass & smudge = *new SmudgeTypeClass();      // kept (its destructor frees Image)
	smudge.Image = theScene.Smudge.Get();
	SmudgeTypeClass * smudges[2] = {&otherSmudge, &smudge};
	LentArray<SmudgeTypeClass *> lentSmudges(SmudgeTypeClass::Array, smudges, 2);

	OverlayTypeClass * overlays[4];
	for (int i = 0; i < 4; ++i) {
		overlays[i] = new OverlayTypeClass(); // kept
		overlays[i]->ArrayIndex = i;
	}
	overlays[3]->Image = theScene.Overlay.Get();
	overlays[3]->DrawFlat = false; // the constructor sets it: 15 farther, gradient 2
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, overlays, 4);

	BuildingTypeClass & building = *new BuildingTypeClass(); // kept
	building.Image = theScene.Building.Get();
	building.BibShape = theScene.Bib.Get();
	building.Shape = Foundation::_2x3;
	building.ZShapePointMove = Point2D{5, 7};
	building.NormalZAdjust = 6;
	building.ExtraLight = 50;
	AnimTypeClass & anim = *new AnimTypeClass(); // kept
	anim.Image = theScene.Animation.Get();
	ColorScheme * const scheme = new ColorScheme();
	scheme->LightConvert = theScene.Scheme.Get();
	HouseClass & house = *new HouseClass; // kept: the executable's houses live on
	house.ColorSchemeIndex = ColorScheme::Array.FindItemIndex(scheme);

	CheckIs("the index empty at first", FoggedObjectClass::Index.IndexCount, 0);
	TestTerrain(terrain);
	TestSmudge(smudge);
	TestOverlay();
	TestBuilding(Building{building, anim, terrain, house});
	TestOrder(terrain);

	building.Image = nullptr;
	building.BibShape = nullptr;
	scheme->LightConvert = nullptr;
	delete scheme;
	cell.LightConvert = nullptr;
	theWorld.Tactical.TacticalPos = Point2D{0, 0};
	DSurface::ViewBounds = savedView;
	TacticalClass::HeightToPixelFactor = savedFactor;
	ParticleClass::AnimPalette = savedAnim;
	GameOptionsClass::Instance.DetailLevel = savedDetail;
	TechnoClass::DrawShadows = savedShadows;
	BuildingClass::BuildingZShape = savedDepth;
	Game::hWnd = savedWindow;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
