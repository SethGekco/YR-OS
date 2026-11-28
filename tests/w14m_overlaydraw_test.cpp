// VERIFIES 0x5FE5A0 (OverlayTypeClass::Draw)
// VERIFIES 0x5FD970 (OverlayClass::DrawAgain)
//
// Wave 14b, middle range. Expected values by hand from the disassembly;
// the calls to CC_Draw_Shape are read back from what they drew through the
// shape spy (tests/w12u_shapespy.h): the screen is DSurface::Temp, each
// palette a recorder, DepthAt that file's model of the depth formula. The
// cell the overlay draw falls back to from the screen point is the one
// TacticalClass::CoordsToCell (verified elsewhere) answers, asked here too.
#include "w10a_world.h"
#include "w12u_shapespy.h"

#include "animtype/animtypeclass.h"
#include "convert/colorscheme.h"
#include "file/filesystem.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "overlay/overlayclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/fixes.h"
#include "tactical/tacticalclass.h"
#include "types/tiberiumclass.h"

#include <cstdio>
#include <vector>

using namespace W10a;

namespace {

void TestDraw()
{
	ShapeSpy::Spy spy;
	ShapeSpy::Palette palette;
	ShapeSpy::Sprite sprite(6, 4, 8);
	spy.Watch(sprite);
	ConvertClass * const savedPal = FileSystem::x_PAL;
	FileSystem::x_PAL = palette.Get();
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{8, 4, 640, 400};

	static OverlayTypeClass type;
	type.Image = sprite.Get();
	Point2D const point{100, 50};
	RectangleStruct const bounds{0, 0, ShapeSpy::Spy::Width, ShapeSpy::Spy::Height};
	type.Draw(&point, &bounds, 3);
	std::vector<ShapeSpy::Drawn> const draws = spy.Draws();
	Check("draw: one call", draws.size() == 1);
	if (draws.size() == 1) {
		ShapeSpy::Drawn const & draw = draws[0];
		Check("draw: the picture's frame through x_PAL on the temporary surface", draw.Target == DSurface::Temp
			&& draw.Convert == palette.Get() && draw.Shape == sprite.Get() && draw.Frame == 3);
		// 100 + 8 + 30, 50 + 4 + 15.
		Check("draw: centred at the point moved by the view and (30, 15)", draw.Where.X == 138 && draw.Where.Y == 69);
		Check("draw: flags 0x600, no remap, no depth adjust, brightness 1000, no tint",
			draw.Entry == palette.EntryFor(0x600) && draw.Remap == nullptr
			&& draw.Depth == ShapeSpy::Spy::DepthAt(draw.Pixel.Y, 0, 0) && draw.Brightness == 1000 && draw.Tint == 0);
	}
	// Bounds without area: nothing.
	spy.Clear();
	RectangleStruct const none{0, 0, 0, 0};
	type.Draw(&point, &none, 3);
	Check("draw: within the bounds", spy.Count() == 0);

	type.Image = nullptr;
	DSurface::ViewBounds = savedView;
	FileSystem::x_PAL = savedPal;
}

// --- OverlayClass::DrawAgain ---

// Each cell's brightness tells which cell lit a draw.
int BrightnessOf(int x, int y)
{
	return 200 + y * 16 + x;
}

// The single draw made since the spy was last cleared, checked to be the
// one: frame 0, flags 0xE00 through `convert`, no remap or tint, at `x, y`.
bool OneDraw(ShapeSpy::Spy & spy, ShapeSpy::Palette & convert, SHPStruct * shape, int x, int y, int zAdjust,
	int brightness)
{
	std::vector<ShapeSpy::Drawn> const draws = spy.Draws();
	if (draws.size() != 1) {
		std::printf("  %d draws\n", static_cast<int>(draws.size()));
		return false;
	}
	ShapeSpy::Drawn const & d = draws[0];
	bool const ok = d.Target == DSurface::Temp && d.Convert == convert.Get() && d.Shape == shape && d.Frame == 0
		&& d.Where.X == x && d.Where.Y == y && d.Entry == convert.EntryFor(0xE00) && d.Remap == nullptr && d.Tint == 0
		&& d.Depth == ShapeSpy::Spy::DepthAt(d.Pixel.Y, zAdjust, 0) && d.Brightness == brightness;
	if (!ok) {
		std::printf("  at (%d, %d), frame %d, brightness %d\n", d.Where.X, d.Where.Y, d.Frame, d.Brightness);
	}
	return ok;
}

void TestDrawAgain(World & world)
{
	world.Reset();
	ShapeSpy::Spy spy;
	ShapeSpy::Palette cellLight;
	ShapeSpy::Palette oreLight;
	ShapeSpy::Palette playerLight;
	ShapeSpy::Sprite orePicture(6, 4, 2);
	ShapeSpy::Sprite secondPicture(6, 4, 2);
	ShapeSpy::Sprite animPicture(6, 4, 2);
	ShapeSpy::Sprite picture(6, 4, 2);
	spy.Watch(orePicture);
	spy.Watch(secondPicture);
	spy.Watch(animPicture);
	spy.Watch(picture);
	double const savedFactor = TacticalClass::HeightToPixelFactor;
	TacticalClass::HeightToPixelFactor = 0.0; // AdjustForZ: 1 from height 728 up, 0 below
	DSurface::ViewBounds = RectangleStruct{8, 4, 640, 400};

	std::vector<LightConvertClass *> savedLights;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			CellClass & cell = world.At(x, y);
			savedLights.push_back(cell.LightConvert);
			cell.LightConvert = cellLight.Get();
			cell.Intensity_Terrain = static_cast<short>(BrightnessOf(x, y));
		}
	}
	world.At(5, 5).Level = 8; // 832: AdjustForZ 1

	// The overlay types 0 and 1 the ore's two images, 2 a wall, 3 veins,
	// 4 plain railroad, 5 plain ground; `stray` is not in the array.
	static OverlayTypeClass oreFirst, oreSecond, wall, veins, rail, plain, stray;
	OverlayTypeClass * types[6] = {&oreFirst, &oreSecond, &wall, &veins, &rail, &plain};
	for (int i = 0; i < 6; ++i) {
		types[i]->ArrayIndex = i;
		types[i]->Image = picture.Get();
	}
	oreFirst.Tiberium = true;
	oreSecond.Tiberium = true;
	oreFirst.Image = orePicture.Get();
	oreSecond.Image = secondPicture.Get();
	wall.Wall = true;
	veins.IsVeins = true;
	rail.Land = LandType::Railroad;
	plain.Land = LandType::Clear;
	stray.Image = picture.Get();
	LentArray<OverlayTypeClass *> lentTypes(OverlayTypeClass::Array, types, 6);

	// Colour schemes 0 .. 2: the ore's is 1, the player's 2. Their
	// destructors free LightConvert: cleared before they go.
	ColorScheme none, oreScheme, playerScheme;
	oreScheme.LightConvert = oreLight.Get();
	playerScheme.LightConvert = playerLight.Get();
	ColorScheme * schemes[3] = {&none, &oreScheme, &playerScheme};
	LentArray<ColorScheme *> lentSchemes(ColorScheme::Array, schemes, 3);

	// One ore over types 0 and 1.
	static TiberiumClass ore;
	ore.ArrayIndex = 0;
	ore.Image = &oreFirst;
	ore.NumImages = 2;
	ore.NumSlopes = 0;
	ore.Color = 1;
	TiberiumClass * ores[1] = {&ore};
	LentArray<TiberiumClass *> lentOres(TiberiumClass::Array, ores, 1);

	static HouseTypeClass country;
	static HouseClass player;
	player.Type = &country;
	player.ColorSchemeIndex = 2;
	HouseClass::CurrentPlayer = &player;

	// Never freed: its destructor announces the pointer and leaves Array
	// (not what is tested here).
	OverlayClass * const overlay = new OverlayClass();
	overlay->Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	Point2D const where{100, 50};
	RectangleStruct const bounds{0, 0, ShapeSpy::Spy::Width, ShapeSpy::Spy::Height};

	// Ore: the ore's first image (not the type's own) through the ore's
	// colour, brightness 1000, 12 up and the view's 4 down (not its 8
	// across), 2 + 1 nearer (the cell is at 832).
	overlay->Type = &oreSecond;
	overlay->DrawAgain(where, bounds);
	Check("ore: the ore's first image, its colour, 1000", OneDraw(spy, oreLight, orePicture.Get(), 100, 42, -3, 1000));
	// That image missing: the drawn type's CellAnim's picture; neither:
	// nothing.
	static AnimTypeClass anim;
	anim.Image = animPicture.Get();
	oreFirst.Image = nullptr;
	oreSecond.CellAnim = &anim;
	spy.Clear();
	overlay->DrawAgain(where, bounds);
	Check("ore: no image, the type's CellAnim's picture", OneDraw(spy, oreLight, animPicture.Get(), 100, 42, -3, 1000));
	oreSecond.CellAnim = nullptr;
	spy.Clear();
	overlay->DrawAgain(where, bounds);
	Check("ore: no picture at all, nothing", spy.Count() == 0);
	oreFirst.Image = orePicture.Get();
	anim.Image = nullptr;

	// Veins: the type's picture through the player's colour at the cell's
	// brightness; no offset for this type, 38 up for type 0xA7.
	overlay->Type = &veins;
	spy.Clear();
	overlay->DrawAgain(where, bounds);
	Check("veins: the player's colour, the cell's brightness", OneDraw(spy, playerLight, picture.Get(), 100, 54, -3,
		BrightnessOf(5, 5)));
	veins.ArrayIndex = 0xA7;
	spy.Clear();
	overlay->DrawAgain(where, bounds);
	Check("veins: type 0xA7 38 up", OneDraw(spy, playerLight, picture.Get(), 100, 16, -3, BrightnessOf(5, 5)));
	veins.ArrayIndex = 3;

	// The rest: the cell's light and brightness; a wall 12 up, railroad 1.
	overlay->Type = &wall;
	spy.Clear();
	overlay->DrawAgain(where, bounds);
	Check("wall: the cell's light, 12 up", OneDraw(spy, cellLight, picture.Get(), 100, 42, -3, BrightnessOf(5, 5)));
	overlay->Type = &rail;
	spy.Clear();
	overlay->DrawAgain(where, bounds);
	Check("railroad: 1 up", OneDraw(spy, cellLight, picture.Get(), 100, 53, -3, BrightnessOf(5, 5)));
	overlay->Type = &plain;
	overlay->Location = CoordStruct{7 * 256 + 10, 6 * 256 + 250, 0};
	spy.Clear();
	overlay->DrawAgain(where, bounds);
	Check("plain: the cell under it, at height 0", OneDraw(spy, cellLight, picture.Get(), 100, 54, -2,
		BrightnessOf(7, 6)));

	// Off the legal cells (0, 0): the cell under the screen point when that
	// is legal, else (1, MapRect.Width) = (1, 4). Points over the screen
	// until one of each is met.
	overlay->Location = CoordStruct{128, 128, 0};
	bool legalSeen = false;
	bool fallbackSeen = false;
	for (int y = 20; y < 380 && !(legalSeen && fallbackSeen); y += 10) {
		for (int x = 20; x < 620 && !(legalSeen && fallbackSeen); x += 10) {
			Point2D const at{x, y};
			Point2D const drawn{x, y + 4};
			CellStruct cell;
			TacticalClass::Instance->CoordsToCell(&cell, &drawn);
			bool const legal = MapClass::Instance.CoordinatesLegal(cell);
			if (legal ? legalSeen : fallbackSeen) {
				continue;
			}
			spy.Clear();
			overlay->DrawAgain(at, bounds);
			if (legal) {
				legalSeen = true;
				Check("off the map: the legal cell under the screen point",
					OneDraw(spy, cellLight, picture.Get(), x, y + 4, -2, BrightnessOf(cell.X, cell.Y)));
			} else {
				fallbackSeen = true;
				Check("off the map: neither legal, (1, 4)",
					OneDraw(spy, cellLight, picture.Get(), x, y + 4, -2, BrightnessOf(1, 4)));
			}
		}
	}
	Check("off the map: both cases met", legalSeen && fallbackSeen);

	// A type missing from the array: the executable reads Items[-1] (FIX
	// OverlayDrawNotInArray), so only the fix is run: nothing.
	if constexpr (Fixes::Enabled) {
		overlay->Type = &stray;
		spy.Clear();
		overlay->DrawAgain(where, bounds);
		Check("a type not in the array: nothing (fix)", spy.Count() == 0);
	}

	overlay->Type = nullptr;
	HouseClass::CurrentPlayer = nullptr;
	oreScheme.LightConvert = nullptr;
	playerScheme.LightConvert = nullptr;
	for (int i = 0; i < 6; ++i) {
		types[i]->Image = nullptr;
	}
	stray.Image = nullptr;
	std::size_t at = 0;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).LightConvert = savedLights[at++];
		}
	}
	world.At(5, 5).Level = 0;
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	TacticalClass::HeightToPixelFactor = savedFactor;
}

} // namespace

int main()
{
	static World theWorld;
	TestDraw();
	TestDrawAgain(theWorld);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
