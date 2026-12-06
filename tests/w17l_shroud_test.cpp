// VERIFIES 0x47EFE0
// VERIFIES 0x47F250
// VERIFIES 0x4801F0
//
// A cell's shroud and fog drawn into the alpha buffer (wave 17b, lower
// range). Expected words by hand from the disassembly: the clip, the frame
// rows and columns copied (0xFE left out by the shroud, anything above 0x7F
// by the fog), the fog's darkening sum, the ring wrapping, and the quirk of
// the shroud's straight path that writes one row even when the clip leaves
// none. The cell's pictures are TacticalClass::GetOcclusion's (verified
// elsewhere), asked again after the call.
#include "w10a_world.h"

#include "graphics/abuffer.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "mix/mixfileclass.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"

#include <cstdint>
#include <cstring>
#include <vector>

using namespace W10a;

namespace {

int IdOf(char const * name)
{
	CRCEngine crc;
	return static_cast<int>(crc(name, static_cast<int>(std::strlen(name))));
}

// A shape in memory: `frames` frames of the rectangle {2, 1, 4, 3} in a
// 10 x 6 frame area; frame f's pixel i is `base + f * 16 + i`, with pixel 5
// of every frame `hole`. Frame `empty` (if any) has no pixels.
struct Shape
{
	Shape(int frames, int base, unsigned char hole, int empty = -1)
		: Bytes(8 + frames * sizeof(SHPFrame) + frames * 12 + 8, 0)
	{
		auto * header = reinterpret_cast<SHPStruct *>(Bytes.data());
		header->Type = 0;
		header->Width = 10;
		header->Height = 6;
		header->Frames = static_cast<short>(frames);
		for (int f = 0; f < frames; ++f) {
			SHPFrame frame{};
			frame.Left = 2;
			frame.Top = 1;
			frame.Width = 4;
			frame.Height = 3;
			int const offset = 8 + frames * static_cast<int>(sizeof(SHPFrame)) + f * 12;
			frame.Offset = f == empty ? 0 : offset;
			std::memcpy(Bytes.data() + 8 + f * sizeof(SHPFrame), &frame, sizeof frame);
			for (int i = 0; i < 12; ++i) {
				Bytes[static_cast<std::size_t>(offset + i)] = static_cast<unsigned char>(i == 5 ? hole : base + f * 16 + i);
			}
		}
	}
	SHPStruct * Get() { return reinterpret_cast<SHPStruct *>(Bytes.data()); }
	unsigned char Pixel(int frame, int row, int column) const
	{
		int const frames = reinterpret_cast<SHPStruct const *>(Bytes.data())->Frames;
		return Bytes[static_cast<std::size_t>(8 + frames * static_cast<int>(sizeof(SHPFrame)) + frame * 12 + row * 4 + column)];
	}
	std::vector<unsigned char> Bytes;
};

// The alpha buffer: 16 x 8 words, the view starting 10 rows down the
// screen.
struct Alpha
{
	Alpha() : Buffer(RectangleStruct{0, 0, 16, 8})
	{
		Saved = ABuffer::Instance;
		ABuffer::Instance = &Buffer;
	}
	~Alpha()
	{
		ABuffer::Instance = Saved;
		Buffer.ReleaseSurface();
	}
	// Every word 0x7F again, the ring at `rows` rows.
	void Reset(int rows = 0)
	{
		auto * words = static_cast<unsigned short *>(Buffer.BufferHead);
		for (int i = 0; i < 16 * 8; ++i) {
			words[i] = 0x7F;
		}
		Buffer.BufferPosition = rows * 16 * 2;
	}
	// The word of surface row `row`, column `column` (not the view's).
	unsigned short & Word(int row, int column)
	{
		return static_cast<unsigned short *>(Buffer.BufferHead)[row * 16 + column];
	}
	// How many words are not 0x7F.
	int Written()
	{
		int count = 0;
		for (int i = 0; i < 16 * 8; ++i) {
			count += static_cast<unsigned short *>(Buffer.BufferHead)[i] != 0x7F ? 1 : 0;
		}
		return count;
	}
	ABuffer Buffer;
	ABuffer * Saved;
};

RectangleStruct const View{0, 10, 16, 8};

void TestShroud(Shape & shroud, Shape & fog)
{
	Alpha alpha;
	ScenarioClass & scenario = *ScenarioClass::Instance;
	unsigned const fogFlag = static_cast<unsigned>(ScenarioFlag::FogOfWar);
	scenario.SpecialFlags &= ~fogFlag;

	// The frame at (3, 12): its pixels at x 5 .. 8, screen y 13 .. 15,
	// view rows 3 .. 5.
	alpha.Reset();
	CellClass::BlitShroud(Point2D{3, 12}, View, 1);
	Check("shroud: both pictures fetched", CellClass::ShroudShapesFetched && CellClass::ShroudShape == shroud.Get()
		&& CellClass::ShroudFogShape == fog.Get());
	bool same = true;
	for (int row = 0; row < 3; ++row) {
		for (int column = 0; column < 4; ++column) {
			unsigned char const pixel = shroud.Pixel(1, row, column);
			unsigned short const expected = pixel == 0xFE ? 0x7F : pixel;
			same = same && alpha.Word(3 + row, 5 + column) == expected;
		}
	}
	Check("shroud: the frame's pixels replace the words", same);
	Check("shroud: 0xFE is left out", alpha.Word(4, 6) == 0x7F && alpha.Written() == 11);

	// A clip of x 6 .. 7 on screen row 14 only: the frame's second row,
	// its second and third columns.
	alpha.Reset();
	CellClass::BlitShroud(Point2D{3, 12}, RectangleStruct{6, 14, 2, 1}, 0);
	Check("shroud clipped: one word, the 0xFE one left out", alpha.Written() == 1
		&& alpha.Word(4, 7) == shroud.Pixel(0, 1, 2) && alpha.Word(4, 6) == 0x7F);
	alpha.Reset();
	CellClass::BlitShroud(Point2D{3, 12}, RectangleStruct{7, 13, 2, 2}, 2);
	Check("shroud clipped: a corner", alpha.Written() == 4 && alpha.Word(3, 7) == shroud.Pixel(2, 0, 2)
		&& alpha.Word(3, 8) == shroud.Pixel(2, 0, 3) && alpha.Word(4, 7) == shroud.Pixel(2, 1, 2)
		&& alpha.Word(4, 8) == shroud.Pixel(2, 1, 3));

	// Wholly outside the clip: nothing. The frame spans x 5 .. 8 and
	// screen rows 13 .. 15 from the point (3, 12).
	alpha.Reset();
	CellClass::BlitShroud(Point2D{3, 12}, RectangleStruct{0, 16, 16, 2}, 1);
	Check("shroud: a clip below the frame", alpha.Written() == 0);
	CellClass::BlitShroud(Point2D{3, 12}, RectangleStruct{0, 10, 16, 2}, 1);
	Check("shroud: a clip ending at the point's row", alpha.Written() == 0);
	CellClass::BlitShroud(Point2D{3, 12}, RectangleStruct{9, 10, 7, 8}, 1);
	Check("shroud: a clip right of the frame", alpha.Written() == 0);
	CellClass::BlitShroud(Point2D{3, 12}, RectangleStruct{0, 10, 3, 8}, 1);
	Check("shroud: a clip ending at the point's column", alpha.Written() == 0);

	// Quirk: the tests look at the point, not the frame's corner. A clip
	// of screen rows 10 .. 12 holds the point's row but none of the
	// frame's (from 13); the straight path still writes the frame's first
	// row, at view row 3.
	alpha.Reset();
	CellClass::BlitShroud(Point2D{3, 12}, RectangleStruct{0, 10, 16, 3}, 3);
	Check("shroud quirk: no rows in the clip, one row written", alpha.Written() == 4
		&& alpha.Word(3, 5) == shroud.Pixel(3, 0, 0) && alpha.Word(3, 8) == shroud.Pixel(3, 0, 3));
	// The same across: a clip of x 0 .. 4 holds the point but none of the
	// frame's columns (from 5); one pixel a row is written, each row then
	// stepping a whole frame row in the picture and a whole view row in
	// the buffer from one past it, so the rows go down a diagonal.
	alpha.Reset();
	CellClass::BlitShroud(Point2D{3, 12}, RectangleStruct{0, 12, 5, 6}, 1);
	Check("shroud quirk: no columns in the clip, a diagonal", alpha.Written() == 2
		&& alpha.Word(3, 5) == shroud.Pixel(1, 0, 0) && alpha.Word(4, 6) == 0x7F // pixel 5: 0xFE
		&& alpha.Word(5, 7) == shroud.Pixel(1, 2, 2));

	// The ring: started 6 rows on, view rows 3 .. 5 are surface rows 9 ..
	// 11, which wrap to 1 .. 3.
	alpha.Reset(6);
	CellClass::BlitShroud(Point2D{3, 12}, View, 1);
	same = true;
	for (int row = 0; row < 3; ++row) {
		for (int column = 0; column < 4; ++column) {
			unsigned char const pixel = shroud.Pixel(1, row, column);
			same = same && alpha.Word(1 + row, 5 + column) == (pixel == 0xFE ? 0x7F : pixel);
		}
	}
	Check("shroud ring: wrapped to the surface's top", same && alpha.Written() == 11);
	// Started 4 rows on: view row 3 is surface row 7, rows 4 and 5 wrap to
	// 0 and 1 (the run's end passes the tail, so every word is checked).
	alpha.Reset(4);
	CellClass::BlitShroud(Point2D{3, 12}, View, 1);
	Check("shroud ring: across the tail", alpha.Word(7, 5) == shroud.Pixel(1, 0, 0) && alpha.Word(0, 5) == shroud.Pixel(1, 1, 0)
		&& alpha.Word(1, 8) == shroud.Pixel(1, 2, 3) && alpha.Written() == 11);
	// The wrapping path keeps to the clip: the point (9, 16) puts the
	// frame at x 11 .. 14 from screen row 17, outside a clip ending at row
	// 16; its first word (view row 7, column 11, word 123) plus 4 + 2
	// passes the tail at 128, so the wrapping path runs and writes nothing.
	alpha.Reset();
	CellClass::BlitShroud(Point2D{9, 16}, RectangleStruct{0, 10, 16, 7}, 1);
	Check("shroud ring: no rows in the clip, nothing", alpha.Written() == 0);

	// A fog-of-war scenario draws FOG.SHP instead.
	alpha.Reset();
	scenario.SpecialFlags |= fogFlag;
	CellClass::BlitShroud(Point2D{3, 12}, View, 0);
	Check("shroud fog of war: FOG.SHP", alpha.Word(3, 5) == fog.Pixel(0, 0, 0) && alpha.Word(5, 8) == fog.Pixel(0, 2, 3));
	scenario.SpecialFlags &= ~fogFlag;

	// A frame without pixels, or past the frames: nothing (FIX
	// ShroudNoPixels; the executable faults).
	if constexpr (Fixes::Enabled) {
		alpha.Reset();
		CellClass::BlitShroud(Point2D{3, 12}, View, 4);
		CellClass::BlitShroud(Point2D{3, 12}, View, 40);
		Check("shroud: no pixels, nothing", alpha.Written() == 0);
		// No picture: nothing (FIX ShroudNoPicture; the executable
		// faults).
		SHPStruct * const kept = CellClass::ShroudShape;
		CellClass::ShroudShape = nullptr;
		CellClass::BlitShroud(Point2D{3, 12}, View, 1);
		Check("shroud: no picture, nothing", alpha.Written() == 0);
		CellClass::ShroudShape = kept;
	}
}

void TestFog(Shape & fog)
{
	Alpha alpha;
	ScenarioClass & scenario = *ScenarioClass::Instance;
	scenario.SpecialFlags &= ~static_cast<unsigned>(ScenarioFlag::FogOfWar);

	// Frame 1 of FOG.SHP: pixels 0x40 + 16 + i (pixel 5 is 0x90, above
	// 0x7F: left out). Words: 0x7F takes the pixel; 0x90 adds pixel -
	// 0x7F; a small word goes to 0.
	alpha.Reset();
	alpha.Word(3, 6) = 0x90;      // frame pixel (0, 1) = 0x51
	alpha.Word(3, 7) = 0x20;      // frame pixel (0, 2) = 0x52: 0x20 + 0x52 - 0x7F < 0
	alpha.Word(3, 8) = 0x2D;      // frame pixel (0, 3) = 0x53: exactly 0x7F - 0x53 -> 1
	alpha.Word(4, 6) = 0x10;      // the 0x90 pixel: untouched
	CellClass::BlitFog(Point2D{3, 12}, View, 1);
	Check("fog: FOG.SHP fetched", CellClass::FogShapeFetched && CellClass::FogShape == fog.Get());
	Check("fog: on 0x7F the pixel", alpha.Word(3, 5) == fog.Pixel(1, 0, 0) && alpha.Word(5, 8) == fog.Pixel(1, 2, 3));
	Check("fog: word + pixel - 0x7F", alpha.Word(3, 6) == 0x90 + 0x51 - 0x7F);
	Check("fog: not above 0 is 0", alpha.Word(3, 7) == 0);
	Check("fog: just above 0", alpha.Word(3, 8) == 1);
	Check("fog: a pixel above 0x7F is left out", alpha.Word(4, 6) == 0x10);

	// Unlike the shroud's, the straight path writes no row the clip
	// leaves out.
	alpha.Reset();
	CellClass::BlitFog(Point2D{3, 12}, RectangleStruct{0, 10, 16, 3}, 1);
	Check("fog: no rows in the clip, nothing", alpha.Written() == 0);
	alpha.Reset();
	CellClass::BlitFog(Point2D{3, 12}, RectangleStruct{7, 13, 2, 2}, 2);
	Check("fog clipped: a corner", alpha.Written() == 4 && alpha.Word(3, 7) == fog.Pixel(2, 0, 2)
		&& alpha.Word(4, 8) == fog.Pixel(2, 1, 3));

	// Across the ring's tail.
	alpha.Reset(4);
	CellClass::BlitFog(Point2D{3, 12}, View, 0);
	Check("fog ring: across the tail", alpha.Word(7, 5) == fog.Pixel(0, 0, 0) && alpha.Word(0, 5) == fog.Pixel(0, 1, 0)
		&& alpha.Word(1, 8) == fog.Pixel(0, 2, 3) && alpha.Written() == 11);

	// FIX FogNoPixels (the executable faults).
	if constexpr (Fixes::Enabled) {
		alpha.Reset();
		CellClass::BlitFog(Point2D{3, 12}, View, 4);
		Check("fog: no pixels, nothing", alpha.Written() == 0);
	}
}

void TestDraw(World & world, Shape & shroud, Shape & fog)
{
	Alpha alpha;
	ScenarioClass & scenario = *ScenarioClass::Instance;
	unsigned const fogFlag = static_cast<unsigned>(ScenarioFlag::FogOfWar);
	HouseClass player;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &player;
	int const savedRedraw = MapClass::Instance.RedrawBitfield;

	CellClass & cell = world.At(6, 6);
	auto frameOf = [](int picture) { return picture == -2 ? 15 : (picture == -1 ? 0 : picture); };
	auto picture = [&](bool withFog) {
		return static_cast<int>(TacticalClass::Instance->GetOcclusion(cell.MapCoords, withFog));
	};

	// Nothing mapped (the shroud reads AltFlags) or revealed (the fog
	// reads Flags): covered (-2), frame 15.
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).Flags = 0;
			world.At(x, y).AltFlags = 0;
		}
	}
	scenario.SpecialFlags &= ~fogFlag;
	alpha.Reset();
	cell.Visibility = 5;
	cell.Foggedness = 5;
	cell.DrawShroudAndFog(Point2D{3, 12}, View);
	Check("draw: the shroud picture kept", cell.Visibility == picture(false) && picture(false) == -2);
	Check("draw: the fog picture kept", cell.Foggedness == picture(true));
	Check("draw: covered is frame 15, no fog drawn", alpha.Word(3, 5) == shroud.Pixel(15, 0, 0)
		&& alpha.Word(5, 8) == shroud.Pixel(15, 2, 3) && alpha.Written() == 11);

	// Everything mapped and revealed: clear (-1), frame 0; with fog of war both
	// FOG.SHP frames, the second darkening the first.
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).Flags = static_cast<unsigned>(CellFlag::CenterRevealed) | static_cast<unsigned>(CellFlag::EdgeRevealed);
			world.At(x, y).AltFlags = static_cast<unsigned>(AltCellFlag::Mapped);
		}
	}
	scenario.SpecialFlags |= fogFlag;
	alpha.Reset();
	cell.DrawShroudAndFog(Point2D{3, 12}, View);
	int const shroudFrame = frameOf(picture(false));
	int const fogFrame = frameOf(picture(true));
	Check("draw: the pictures noted", cell.Visibility == picture(false) && cell.Foggedness == picture(true)
		&& picture(false) == -1);
	unsigned const first = fog.Pixel(shroudFrame, 0, 0);
	unsigned const second = fog.Pixel(fogFrame, 0, 0);
	unsigned const darkened = second > 0x7F ? first : (first + second <= 0x7F ? 0 : first + second - 0x7F);
	Check("draw: fog of war: the fog over the shroud's FOG.SHP frame", alpha.Word(3, 5) == darkened
		&& first == 0x40 && second <= 0x7F);

	// A defeated player sees no fog.
	player.Defeated = true;
	alpha.Reset();
	cell.DrawShroudAndFog(Point2D{3, 12}, View);
	Check("draw: defeated: the shroud alone", alpha.Word(3, 5) == first);
	player.Defeated = false;

	scenario.SpecialFlags &= ~fogFlag;
	HouseClass::CurrentPlayer = savedPlayer;
	MapClass::Instance.RedrawBitfield = savedRedraw;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).Flags = 0;
			world.At(x, y).AltFlags = 0;
		}
	}
}

} // namespace

int main()
{
	static World world;
	// SHROUD.SHP's pixels from 0x10, pixel 5 left out (0xFE); FOG.SHP's
	// from 0x40, pixel 5 0x90 (left out by the fog); frame 4 of each empty.
	static Shape shroud(16, 0x10, 0xFE, 4);
	static Shape fog(16, 0x40, 0x90, 4);
	MixFileClass::CacheNode * const savedRoot = MixFileClass::CacheRoot;
	MixFileClass::CacheRoot = nullptr;
	MixFileClass::CacheNode shroudNode{nullptr, nullptr, IdOf("SHROUD.SHP"), shroud.Get()};
	MixFileClass::CacheNode fogNode{nullptr, nullptr, IdOf("FOG.SHP"), fog.Get()};
	MixFileClass::CacheInsert(&shroudNode, &MixFileClass::CacheRoot);
	MixFileClass::CacheInsert(&fogNode, &MixFileClass::CacheRoot);
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = View;

	TestShroud(shroud, fog);
	TestFog(fog);
	TestDraw(world, shroud, fog);

	DSurface::ViewBounds = savedView;
	MixFileClass::CacheRoot = savedRoot;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
