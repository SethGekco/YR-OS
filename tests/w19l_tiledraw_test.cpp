// The cells' tile drawing (wave 19b): CellClass::DrawTile, DrawTileExtra
// and DrawBlankTile, and IsometricTileTypeClass::DrawCliffShadow.
//
// Expected values by hand from the disassembly. The tiles and blank tiles
// are seen at the tile type's cell picture they draw through (DrawCell,
// 0x547CF0, real since wave 19b) with tests/w19l_cellprobe.h: each draw's
// corner on the work surface, the light it went through, the picture's
// byte (which tile of a chain and which of its cells) and the alpha level
// its intensity gives (intensity 1000: row 127, level 127; none below 1:
// level 0; 0xFFF0 read unsigned would be row 254, level 255). The smudge
// type's drawing (slot 40, real since its owner converted 0x6B55F0) is
// reached through the vtable, so a smudge type that records what it is
// asked to draw stands in. The cliff shadows are drawn for real
// (CC_Draw_Shape, 0x4AED70): the spy screen, palette and sprite of
// tests/w12u_shapespy.h read back what was drawn. The variants by hand
// from GetTileVariant's 4 x 4 table (0x81CCA8): entry ((y & 3) << 2) |
// (x & 3).
// VERIFIES 0x480350
// VERIFIES 0x4802A0
// VERIFIES 0x480180
// VERIFIES 0x547230
#include "w10a_world.h"
#include "w12a_typerules.h"
#include "w12u_shapespy.h"
#include "w19l_cellprobe.h"

#include "cell/cellclass.h"
#include "convert/convertclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "lighting/lightconvertclass.h"
#include "runtime/fixes.h"
#include "smudge/smudgetypeclass.h"

#include <cstdio>
#include <vector>

using CellProbe::Word;
using W10a::LentArray;

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

// One draw noted, at (x, y), of `word`.
bool Drew(std::vector<CellProbe::Draw> const & draws, int x, int y, unsigned short word)
{
	return draws.size() == 1 && draws[0].X == x && draws[0].Y == y && draws[0].Mark == word;
}

// One smudge drawn (SmudgeTypeClass slot 40).
struct Smudge
{
	SmudgeTypeClass const * Type;
	Point2D Point;
	RectangleStruct const * Rect;
	int Data;
	int Height;
	CellStruct const * Cell;
};
std::vector<Smudge> smudges;

// A smudge type that notes what slot 40 is asked to draw.
class RecordingSmudgeType : public SmudgeTypeClass
{
public:
	void DrawIt(Point2D const * point, RectangleStruct const * bounds, int smudgeData, int height,
		CellStruct const * mapCoords) const override
	{
		smudges.push_back(Smudge{this, *point, bounds, smudgeData, height, mapCoords});
	}
};

// A chain of tile types (NextVariant), each with its picture.
struct Chain
{
	Chain(int length, int cells, int first) : Types(static_cast<std::size_t>(length))
	{
		for (int i = 0; i < length; ++i) {
			Pictures.emplace_back(new CellProbe::Picture(cells, first + i * cells));
		}
		for (int i = 0; i < length; ++i) {
			Types[static_cast<std::size_t>(i)].Image = Pictures[static_cast<std::size_t>(i)]->AsImage();
			Types[static_cast<std::size_t>(i)].VariantCount = length - i;
			Types[static_cast<std::size_t>(i)].NextVariant = i + 1 < length ? &Types[static_cast<std::size_t>(i + 1)] : nullptr;
		}
	}
	~Chain()
	{
		// The links point into the vector: cut them, or each type's
		// destructor (real since wave 20a) deletes the next.
		for (IsometricTileTypeClass & type : Types) {
			type.NextVariant = nullptr;
		}
		for (CellProbe::Picture * picture : Pictures) {
			delete picture;
		}
	}
	Chain(Chain const &) = delete;
	Chain & operator=(Chain const &) = delete;

	std::vector<IsometricTileTypeClass> Types;
	std::vector<CellProbe::Picture *> Pictures;
};

void TestTile()
{
	CellProbe::Canvas canvas;
	CellProbe::Buffers buffers;
	CellProbe::Light cellLight(&canvas, 1);
	CellProbe::Light firstLight(&canvas, 2);
	std::vector<CellProbe::Draw> & draws = canvas.Draws;
	// Tile 0 (the clear tile): one cell, a chain of four (bytes 7 to 10).
	// Tile 1: two cells, a chain of three (bytes 1 and 2, 3 and 4, 5 and
	// 6). Tile 2: no picture.
	Chain clear(4, 1, 7);
	Chain pair(3, 2, 1);
	IsometricTileTypeClass bare;
	IsometricTileTypeClass * items[3] = {&clear.Types[0], &pair.Types[0], &bare};
	LentArray<IsometricTileTypeClass *> lent(IsometricTileTypeClass::Array, items, 3);
	int const savedClear = IsometricTileTypeClass::ClearTile;
	IsometricTileTypeClass::ClearTile = 0;
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{7, 20, 640, 400};
	RectangleStruct const clip{1, 2, 700, 500};
	Point2D const where{100, 200};

	CellClass cell;
	cell.MapCoords = CellStruct{1, 2};
	cell.LightConvert = cellLight.Convert;
	cell.Level = 2;
	cell.Intensity_Terrain = 0xFFF0; // read as a signed word: -16, level 0
	cell.IsoTileTypeIndex = 0xFFFF;

	// No tile: the clear tile's cell 0 at (100, 20 + 200 - 30) through the
	// cell's light; its variant GetTileVariant(0, 4): (1, 2) is entry 9 of
	// the small table, 3: the chain's fourth tile (byte 10).
	draws.clear();
	int const before = CellClass::TilesDrawn;
	cell.DrawTile(&where, &clip, false);
	Check("clear: the chain's fourth tile at (100, 190), the cell's light, level 0",
		Drew(draws, 100, 190, Word(0, 1, 10)));
	Check("clear: one tile counted", CellClass::TilesDrawn == before + 1);
	// The clip given: its corner cuts the picture's.
	RectangleStruct const corner{110, 195, 700, 500};
	draws.clear();
	cell.DrawTile(&where, &corner, false);
	Check("clear: cut at the clip's corner (110, 195)", Drew(draws, 110, 195, Word(0, 1, 10)));
	// Intensity 1000: level 127.
	cell.Intensity_Terrain = 1000;
	draws.clear();
	cell.DrawTile(&where, &clip, false);
	Check("clear: intensity 1000 at level 127", Drew(draws, 100, 190, Word(127, 1, 10)));
	cell.Intensity_Terrain = 0xFFF0;

	// Skipped: nothing, not counted.
	draws.clear();
	cell.DrawTile(&where, &clip, true);
	Check("skip: nothing", draws.empty() && CellClass::TilesDrawn == before + 3);

	// Tile 1, cell 1 whose picture has flag 4: variant bit 13 of Flags (1):
	// the chain's second tile, its cell 1 (byte 4).
	cell.IsoTileTypeIndex = 1;
	cell.SubTileIndex = 1;
	cell.Flags = 1u << 13;
	pair.Pictures[0]->Cell(1)->Flags = 4;
	draws.clear();
	cell.DrawTile(&where, &clip, false);
	Check("flag 4: tile 1's second, cell 1", Drew(draws, 100, 190, Word(0, 1, 4)));
	// Without flag 4: GetTileVariant(1, 3): the tile's first cell (0, 2),
	// in tiles (0, 2): entry 8, 2: the third tile (byte 6).
	pair.Pictures[0]->Cell(1)->Flags = 0;
	draws.clear();
	cell.DrawTile(&where, &clip, false);
	Check("no flag 4: GetTileVariant's 2", Drew(draws, 100, 190, Word(0, 1, 6)));
	// A chain of one tile: variant 0 (byte 2), the flags not asked.
	pair.Types[0].VariantCount = 1;
	pair.Pictures[0]->Cell(1)->Flags = 4;
	draws.clear();
	cell.DrawTile(&where, &clip, false);
	Check("one tile in the chain: variant 0", Drew(draws, 100, 190, Word(0, 1, 2)));
	pair.Types[0].VariantCount = 3;

	// A tile without a picture: counted, not drawn.
	cell.IsoTileTypeIndex = 2;
	cell.SubTileIndex = 0;
	draws.clear();
	int const counted = CellClass::TilesDrawn;
	cell.DrawTile(&where, &clip, false);
	Check("no picture: counted, nothing drawn", draws.empty() && CellClass::TilesDrawn == counted + 1);

	// A smudge: its type (slot 40) at (100 + 30 - 1, 20 + 170 - 2), the
	// clip itself, SmudgeData, the level in leptons, the cell.
	// Never deleted: the type's destructor tells the rules (none here) the
	// pointer expired.
	SmudgeTypeClass & smudgeType = *new RecordingSmudgeType();
	SmudgeTypeClass * smudgeItems[1] = {&smudgeType};
	LentArray<SmudgeTypeClass *> lentSmudges(SmudgeTypeClass::Array, smudgeItems, 1);
	cell.SmudgeTypeIndex = 0;
	cell.SmudgeData = 5;
	smudges.clear();
	cell.DrawTile(&where, &clip, false);
	Check("smudge: drawn once", smudges.size() == 1);
	if (smudges.size() == 1) {
		Smudge const & s = smudges[0];
		Check("smudge: the type, the point", s.Type == &smudgeType && s.Point.X == 129 && s.Point.Y == 188);
		Check("smudge: the clip, data 5, two levels, the cell", s.Rect == &clip && s.Data == 5
			&& s.Height == 2 * Unsorted::LevelHeight && s.Cell == &cell.MapCoords);
	}
	cell.SmudgeTypeIndex = -1;

	// A cell without a light is given one first: at (0, 0), the stand-in
	// rule (the plain light: with a screen and a first light, that light),
	// Intensity_Terrain 1000, which the draw then uses: the clear tile
	// (variant 0 at (0, 0): byte 7) at (100, 220), level 127.
	LightConvertClass * lights[1] = {firstLight.Convert};
	LentArray<LightConvertClass *> lentLights(LightConvertClass::Array, lights, 1);
	Surface * const savedScreen = ScreenSurface::Primary;
	ScreenSurface::Primary = &canvas;
	CellClass standIn;
	standIn.MapCoords = CellStruct{0, 0};
	standIn.IsoTileTypeIndex = 0xFFFF;
	standIn.Intensity_Terrain = 5;
	draws.clear();
	standIn.DrawTile(&where, &clip, false);
	Check("no light: the first light given, its intensity drawn", standIn.LightConvert == firstLight.Convert
		&& standIn.Intensity_Terrain == 1000 && Drew(draws, 100, 220, Word(127, 2, 7)));
	ScreenSurface::Primary = savedScreen;

	DSurface::ViewBounds = savedView;
	IsometricTileTypeClass::ClearTile = savedClear;
}

void TestBlank()
{
	CellProbe::Canvas canvas;
	CellProbe::Buffers buffers;
	CellProbe::Light cellLight(&canvas, 1);
	CellProbe::Light firstLight(&canvas, 2);
	std::vector<CellProbe::Draw> & draws = canvas.Draws;
	CellProbe::Picture firstPicture(2, 3);
	CellProbe::Picture secondPicture(1, 5);
	IsometricTileTypeClass first;
	first.Image = firstPicture.AsImage();
	first.VariantCount = 1;
	IsometricTileTypeClass second;
	second.Image = secondPicture.AsImage();
	second.VariantCount = 1;
	IsometricTileTypeClass * items[2] = {&first, &second};
	LightConvertClass * lights[1] = {firstLight.Convert};
	RectangleStruct const clip{1, 2, 700, 500};
	Point2D const where{100, 200};
	CellClass cell;
	cell.MapCoords = CellStruct{3, 4};
	cell.LightConvert = cellLight.Convert;
	cell.IsoTileTypeIndex = 1;
	cell.SubTileIndex = 1;
	cell.Level = 3;
	cell.Intensity_Terrain = 0x8001; // -32767: level 0
	{
		LentArray<IsometricTileTypeClass *> lent(IsometricTileTypeClass::Array, items, 2);
		LentArray<LightConvertClass *> lentLights(LightConvertClass::Array, lights, 1);
		// The first tile type's cell 0 (byte 3) through the first light, at
		// the point as given. (The picture has no depth bytes, so the blank
		// draw shows it.)
		draws.clear();
		cell.DrawBlankTile(&where, &clip);
		Check("blank: the first tile type's cell 0 through the first light at (100, 200)",
			Drew(draws, 100, 200, Word(0, 2, 3)));
		RectangleStruct const corner{105, 203, 700, 500};
		draws.clear();
		cell.DrawBlankTile(&where, &corner);
		Check("blank: cut at the clip's corner", Drew(draws, 105, 203, Word(0, 2, 3)));
		cell.Intensity_Terrain = 1000;
		draws.clear();
		cell.DrawBlankTile(&where, &clip);
		Check("blank: the cell's intensity", Drew(draws, 100, 200, Word(127, 2, 3)));
		// No light counted: the executable reads the first place regardless
		// of the count (here the storage is still there, so it draws); FIX
		// CellBlankTileEmptyVectors draws nothing.
		LentArray<LightConvertClass *> none(LightConvertClass::Array, lights, 0);
		draws.clear();
		cell.DrawBlankTile(&where, &clip);
		if constexpr (Fixes::Enabled) {
			Check("blank without a light: nothing", draws.empty());
		} else {
			Check("blank without a light counted: the first place still read", Drew(draws, 100, 200, Word(127, 2, 3)));
		}
	}
	LentArray<IsometricTileTypeClass *> noTiles(IsometricTileTypeClass::Array, items, 0);
	LentArray<LightConvertClass *> lentLights(LightConvertClass::Array, lights, 1);
	draws.clear();
	cell.DrawBlankTile(&where, &clip);
	if constexpr (Fixes::Enabled) {
		Check("blank without a tile type: nothing", draws.empty());
	} else {
		Check("blank without a tile type counted: the first place still read", Drew(draws, 100, 200, Word(127, 2, 3)));
	}
}

void TestShadows()
{
	ShapeSpy::Spy spy;
	ShapeSpy::Palette palette;
	ShapeSpy::Sprite shadow(4, 2, 15);
	spy.Watch(shadow);
	LightConvertClass * lights[1] = {palette.Get()};
	LentArray<LightConvertClass *> lentLights(LightConvertClass::Array, lights, 1);
	SHPStruct * const savedShape = IsometricTileTypeClass::ShadowShape;
	IsometricTileTypeClass::ShadowShape = shadow.Get();
	int const savedFirst = IsometricTileTypeClass::SlopeSetPieces;
	int const savedSecond = IsometricTileTypeClass::SlopeSetPieces2;
	int savedSets[5];
	for (int i = 0; i < 5; ++i) {
		savedSets[i] = IsometricTileTypeClass::ShadowCasterSets[i];
	}
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{0, 0, ShapeSpy::Spy::Width, ShapeSpy::Spy::Height};

	// Tile 7 of the array, a ShadowCaster; the first slope set from tile 3
	// (tile 7 is its fifth: the entry for cell 6, frame 12 at (48, 12)).
	IsometricTileTypeClass caster;
	caster.ArrayIndex = 7;
	caster.ShadowCaster = true;
	std::vector<IsometricTileTypeClass *> items(8, &caster);
	LentArray<IsometricTileTypeClass *> lent(IsometricTileTypeClass::Array, items.data(), 8);
	IsometricTileTypeClass::SlopeSetPieces = 3;
	IsometricTileTypeClass::SlopeSetPieces2 = 100;
	CellClass cell;
	cell.MapCoords = CellStruct{2, 2};
	cell.IsoTileTypeIndex = 7;
	cell.SubTileIndex = 6;
	cell.Level = 1;
	RectangleStruct const clip{10, 20, 600, 500};
	Point2D const where{100, 200};

	// At (100 + 48 + 30 - 10, 200 - 15 + 12 + 15 - 20) relative to the
	// clip's corner, depth adjust 0x3A - 15.
	spy.Clear();
	cell.DrawTileExtra(&where, &clip);
	std::vector<ShapeSpy::Drawn> draws = spy.Draws(Point2D{clip.X, clip.Y});
	Check("slope 4, cell 6: one shadow", draws.size() == 1);
	if (draws.size() == 1) {
		ShapeSpy::Drawn const & d = draws[0];
		Check("slope 4: frame 12 of the shadows' shape", d.Shape == shadow.Get() && d.Frame == 12);
		Check("slope 4: at (168, 192)", d.Where.X == 168 && d.Where.Y == 192);
		Check("slope 4: through the first light, flags 0x4601", d.Convert == palette.Get()
			&& d.Entry == palette.EntryFor(0x4601));
		Check("slope 4: depth adjust 0x3A - 15", d.Depth == ShapeSpy::Spy::DepthAt(d.Pixel.Y, 0x3A - 15, 0));
	}
	// Another cell of the tile: nothing.
	cell.SubTileIndex = 5;
	spy.Clear();
	cell.DrawTileExtra(&where, &clip);
	Check("slope 4, cell 5: nothing", spy.Count() == 0);

	// The second slope set: tile 7 its seventh (from 1): cell 1, frame 13
	// at (48, 12). The first set no longer holds it (from 50).
	IsometricTileTypeClass::SlopeSetPieces = 50;
	IsometricTileTypeClass::SlopeSetPieces2 = 1;
	cell.SubTileIndex = 1;
	cell.Level = 0;
	spy.Clear();
	cell.DrawTileExtra(&where, &clip);
	draws = spy.Draws(Point2D{clip.X, clip.Y});
	Check("second set, tile 6, cell 1: frame 13 at (168, 207)", draws.size() == 1 && draws[0].Frame == 13
		&& draws[0].Where.X == 168 && draws[0].Where.Y == 207);

	// Quirk kept: with no first set (-1) its ten places are tiles -1 to 8,
	// so tile 5 is its seventh.
	IsometricTileTypeClass::SlopeSetPieces = -1;
	IsometricTileTypeClass::SlopeSetPieces2 = -1;
	caster.ArrayIndex = 5;
	spy.Clear();
	cell.DrawTileExtra(&where, &clip);
	Check("no slope sets: tile 5 is the seventh of the first", spy.Count() == 1);

	// Not in a slope set: a ShadowCaster set's entry, entry 10 (an empty
	// one; the table's shadows are seen in tests/w24a_isotile_test.cpp).
	caster.ArrayIndex = 20;
	IsometricTileTypeClass::ShadowCasterSets[0] = 10;
	cell.SubTileIndex = 0;
	spy.Clear();
	cell.DrawTileExtra(&where, &clip);
	Check("shadow caster set: nothing drawn", spy.Count() == 0);

	// Not a ShadowCaster: DrawCliffShadow not called (even a slope tile).
	caster.ArrayIndex = 7;
	IsometricTileTypeClass::SlopeSetPieces = 3;
	caster.ShadowCaster = false;
	cell.SubTileIndex = 6;
	spy.Clear();
	cell.DrawTileExtra(&where, &clip);
	Check("no ShadowCaster: nothing", spy.Count() == 0);

	// Called directly, a tile not of a ShadowCaster set still draws its
	// slope shadow.
	spy.Clear();
	caster.DrawCliffShadow(6, DSurface::Temp, 100, 185, clip, 43);
	Check("DrawCliffShadow: the slope entry needs no ShadowCaster", spy.Count() == 1);

	// No light at all: the executable draws with the first place of the
	// empty vector (here a light still lying there; through null storage a
	// fault); FIX IsoTileShadowNoConvert draws nothing.
	{
		LentArray<LightConvertClass *> none(LightConvertClass::Array, lights, 0);
		spy.Clear();
		caster.DrawCliffShadow(6, DSurface::Temp, 100, 185, clip, 43);
		if constexpr (Fixes::Enabled) {
			Check("DrawCliffShadow without a light: nothing (fix)", spy.Count() == 0);
		} else {
			Check("DrawCliffShadow without a light: drawn with the vector's first place", spy.Count() == 1);
		}
	}

	// No tile (the clear tile, cell 0), a ShadowCaster in the slope set:
	// cell 0 has no entry there.
	caster.ShadowCaster = true;
	int const savedClear = IsometricTileTypeClass::ClearTile;
	IsometricTileTypeClass::ClearTile = 7;
	cell.IsoTileTypeIndex = 0xFFFF;
	spy.Clear();
	cell.DrawTileExtra(&where, &clip);
	Check("the clear tile, cell 0: nothing", spy.Count() == 0);
	IsometricTileTypeClass::ClearTile = savedClear;

	DSurface::ViewBounds = savedView;
	for (int i = 0; i < 5; ++i) {
		IsometricTileTypeClass::ShadowCasterSets[i] = savedSets[i];
	}
	IsometricTileTypeClass::SlopeSetPieces = savedFirst;
	IsometricTileTypeClass::SlopeSetPieces2 = savedSecond;
	IsometricTileTypeClass::ShadowShape = savedShape;
}

} // namespace

int main()
{
	RulesToTheEnd(); // type destructors announce themselves (wave 20a)
	TestTile();
	TestBlank();
	TestShadows();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
