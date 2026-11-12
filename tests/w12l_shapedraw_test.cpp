// The shape drawer and the rectangle blits under it (item 1 of the wave
// 12b brief: CC_Draw_Shape and 0x4AF2A0).
// VERIFIES 0x437F10 (Point2D::operator+)
// VERIFIES 0x4373B0 (Drawing::BitBlitClip)
// VERIFIES 0x437350 (Drawing::BitBlit)
// VERIFIES 0x437A10 (Drawing::BitBlitRLE)
// VERIFIES 0x4AF2A0 (Drawing::DrawSurface)
// VERIFIES 0x4AED70 (CC_Draw_Shape)
//
// Expected values by hand from the disassembly. The blitters are
// recorders: each run they are handed is kept with all its words. The clip
// and the locks of 0x7BC040 (Drawing::ClipAndLock, converted in wave 12b,
// separately verified) run as they are: the rows' addresses show the
// clips and corners they used. Depth and
// alpha buffers are the converted ZBuffer and ABuffer over their own
// surfaces (base word 0x8000).
#include "w10a_world.h"

#include "convert/convertclass.h"
#include "drawing/clip.h"
#include "drawing/shapedraw.h"
#include "graphics/abuffer.h"
#include "graphics/blitters.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace W10a;

namespace {

struct Run
{
	int Slot;
	void * Dst;
	unsigned char * Src;
	int Len;
	int Line;
	int Z;
	unsigned short * ZBuf;
	unsigned short * ABuf;
	int Alvl;
	int Warp;
	unsigned char * ZAdjust;
	unsigned short Tint;
};

struct Recorder final : Blitter
{
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf, unsigned short * abuf,
		int alvl, int warp) override
	{
		Runs.push_back(Run{1, dst, src, len, 0, zval, zbuf, abuf, alvl, warp, nullptr, 0});
	}
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned short tint) override
	{
		Runs.push_back(Run{2, dst, src, len, 0, zval, zbuf, abuf, alvl, warp, nullptr, tint});
	}
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf, unsigned short * abuf,
		int alvl) override
	{
		Runs.push_back(Run{3, dst, src, len, 0, zval, zbuf, abuf, alvl, -1, nullptr, 0});
	}
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short * zbuf,
		unsigned short * abuf, int alvl, unsigned short tint) override
	{
		Runs.push_back(Run{4, dst, src, len, 0, zval, zbuf, abuf, alvl, -1, nullptr, tint});
	}
	std::vector<Run> Runs;
};

struct RLERecorder final : RLEBlitter
{
	void Blit_Copy(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust) override
	{
		Runs.push_back(Run{1, dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust, 0});
	}
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int line, int zbase, unsigned short * zbuf,
		unsigned short * abuf, int alvl, int warp, unsigned char * zadjust, unsigned short tint) override
	{
		Runs.push_back(Run{2, dst, src, len, line, zbase, zbuf, abuf, alvl, warp, zadjust, tint});
	}
	std::vector<Run> Runs;
};

unsigned char * Pixels(BSurface & surface)
{
	return static_cast<unsigned char *>(surface.Buffer.Block);
}

void * At(void * base, int bytes)
{
	return static_cast<char *>(base) + bytes;
}

// A one-frame shape in memory: the header, the frame's header at +8 and
// its pixels at +0x20.
struct ShapeBlock
{
	ShapeBlock(short width, short height, short left, short top, short frameWidth, short frameHeight, unsigned flags)
	{
		SHPStruct * const shape = Shape();
		shape->Type = 0;
		shape->Width = width;
		shape->Height = height;
		shape->Frames = 1;
		SHPFrame * const frame = reinterpret_cast<SHPFrame *>(Bytes + 8);
		frame->Left = left;
		frame->Top = top;
		frame->Width = frameWidth;
		frame->Height = frameHeight;
		frame->Flags = flags;
		frame->Offset = 0x20;
	}
	SHPStruct * Shape() { return reinterpret_cast<SHPStruct *>(Bytes); }
	unsigned char * Data() { return Bytes + 0x20; }
	alignas(8) unsigned char Bytes[0x80] = {};
};

// A palette whose tables hold recorders: `zremap` at entry 3 of the plain
// table (ZRemap without a depth test or alpha), `plain` everywhere else,
// `rle` in every run-length entry. Emptied before it goes.
struct Palette
{
	Palette(Blitter * plain, Blitter * zremap, RLEBlitter * rle) : Convert(Colours(), Colours(), &Screen, 1, true)
	{
		for (Blitter *& entry : Convert.Blitters) {
			entry = plain;
		}
		Convert.Blitters[3] = zremap;
		for (RLEBlitter *& entry : Convert.RLEBlitters) {
			entry = rle;
		}
	}
	~Palette()
	{
		for (Blitter *& entry : Convert.Blitters) {
			entry = nullptr;
		}
		for (RLEBlitter *& entry : Convert.RLEBlitters) {
			entry = nullptr;
		}
	}
	static BytePalette Colours()
	{
		BytePalette palette{};
		return palette;
	}
	BSurface Screen{1, 1, 1, nullptr};
	ConvertClass Convert;
};

void TestPointSum()
{
	Point2D const sum = Point2D(3, -4) + Point2D(10, 20);
	Check("point sum", sum.X == 13 && sum.Y == 16);
}

void TestWhole()
{
	Recorder blitter;
	BSurface dest(8, 4, 1, nullptr);
	BSurface source(8, 4, 1, nullptr);
	RectangleStruct const clip{0, 0, 8, 4};
	RectangleStruct const destRect{0, 1, 8, 2};
	RectangleStruct const sourceRect{0, 0, 8, 3};
	// Rows of the whole pitch, pitches alike: one run of the smaller count
	// (8 x 2 against 8 x 3), brightness 1000, no buffers.
	bool const drawn = Drawing::BitBlitClip(&dest, &clip, &destRect, &source, &clip, &sourceRect, &blitter, 7, 0, 600,
		5, 0);
	Check("whole: drawn", drawn && blitter.Runs.size() == 1);
	if (blitter.Runs.size() == 1) {
		Run const & r = blitter.Runs[0];
		Check("whole: one copy of 16", r.Slot == 1 && r.Dst == Pixels(dest) + 8 && r.Src == Pixels(source)
			&& r.Len == 16 && r.Z == 0 && r.ZBuf == nullptr && r.ABuf == nullptr && r.Alvl == 1000 && r.Warp == 0);
	}
	Check("whole: unlocked", dest.LockLevel == 0 && source.LockLevel == 0);

	// The same surface, the source above: the move slot.
	blitter.Runs.clear();
	RectangleStruct const lower{0, 1, 8, 2};
	RectangleStruct const upper{0, 0, 8, 2};
	Drawing::BitBlitClip(&dest, &clip, &lower, &dest, &clip, &upper, &blitter, 0, 0, 600, 0, 0);
	Check("whole overlap: one move", blitter.Runs.size() == 1 && blitter.Runs[0].Slot == 3
		&& blitter.Runs[0].Dst == Pixels(dest) + 8 && blitter.Runs[0].Src == Pixels(dest) && blitter.Runs[0].Len == 16
		&& blitter.Runs[0].Alvl == 1000 && dest.LockLevel == 0);

	// Nothing to clip into: no blit, false.
	blitter.Runs.clear();
	RectangleStruct const empty{0, 0, 0, 2};
	Check("whole: empty: false", !Drawing::BitBlitClip(&dest, &clip, &empty, &source, &clip, &sourceRect, &blitter, 0,
		0, 600, 0, 0) && blitter.Runs.empty());
}

void TestRows()
{
	Recorder blitter;
	BSurface dest(10, 6, 1, nullptr);
	BSurface source(4, 3, 1, nullptr);
	RectangleStruct const clip{1, 1, 9, 5};
	RectangleStruct const destRect{2, 1, 4, 3};
	RectangleStruct const sourceRect{0, 0, 4, 3};
	RectangleStruct const bounds{0, 0, 4, 3};
	Drawing::BitBlitClip(&dest, &clip, &destRect, &source, &bounds, &sourceRect, &blitter, 0, 0, 700, 0x10000, 0);
	// Locked at the clip's corner plus the rectangle's: (3, 2). The tint's
	// low word is zero: the plain copy.
	Check("rows: three copies", blitter.Runs.size() == 3);
	if (blitter.Runs.size() == 3) {
		for (int i = 0; i < 3; ++i) {
			Run const & r = blitter.Runs[i];
			char what[64];
			std::snprintf(what, sizeof what, "rows: row %d", i);
			Check(what, r.Slot == 1 && r.Dst == Pixels(dest) + 23 + 10 * i && r.Src == Pixels(source) + 4 * i
				&& r.Len == 4 && r.Z == 0 && r.ZBuf == nullptr && r.ABuf == nullptr && r.Alvl == 700
				&& r.Warp == (i == 1 ? 3 : 0));
		}
	}
	blitter.Runs.clear();
	Drawing::BitBlitClip(&dest, &clip, &destRect, &source, &bounds, &sourceRect, &blitter, 0, 0, 700, 0x10005, 0);
	Check("rows: tinted", blitter.Runs.size() == 3 && blitter.Runs[0].Slot == 2 && blitter.Runs[0].Tint == 5
		&& blitter.Runs[2].Slot == 2 && blitter.Runs[2].Warp == 0);
	Check("rows: unlocked", dest.LockLevel == 0 && source.LockLevel == 0);

	// Overlapping on one surface: bottom up through the move slots, no
	// dither word.
	blitter.Runs.clear();
	BSurface surface(10, 6, 1, nullptr);
	RectangleStruct const whole{0, 0, 10, 6};
	RectangleStruct const lower{1, 2, 4, 3};
	RectangleStruct const upper{0, 0, 4, 3};
	Drawing::BitBlitClip(&surface, &whole, &lower, &surface, &whole, &upper, &blitter, 0, 0, 900, 0, 0);
	Check("overlap rows: three moves", blitter.Runs.size() == 3);
	if (blitter.Runs.size() == 3) {
		for (int i = 0; i < 3; ++i) {
			Run const & r = blitter.Runs[i];
			char what[64];
			std::snprintf(what, sizeof what, "overlap rows: row %d", i);
			Check(what, r.Slot == 3 && r.Dst == Pixels(surface) + 41 - 10 * i && r.Src == Pixels(surface) + 20 - 10 * i
				&& r.Len == 4 && r.Alvl == 900);
		}
	}
	blitter.Runs.clear();
	Drawing::BitBlitClip(&surface, &whole, &lower, &surface, &whole, &upper, &blitter, 0, 0, 900, 9, 0);
	Check("overlap rows: tinted moves", blitter.Runs.size() == 3 && blitter.Runs[1].Slot == 4
		&& blitter.Runs[1].Tint == 9);
}

void TestBuffers()
{
	Recorder blitter;
	ZBuffer depth(RectangleStruct{0, 0, 10, 6});
	ABuffer alpha(RectangleStruct{0, 0, 10, 6});
	ZBuffer::Instance = &depth;
	ABuffer::Instance = &alpha;
	BSurface dest(10, 6, 1, nullptr);
	BSurface source(4, 4, 1, nullptr);
	RectangleStruct const clip{0, 0, 10, 6};
	RectangleStruct const bounds{0, 0, 4, 4};

	// Ground, from the top row: 0x8000 - 1 - 5, one less a row. The rows
	// of both buffers start at word (2, 1); the dither starts at 3 (odd
	// row, odd column parity against it).
	RectangleStruct const three{2, 1, 4, 3};
	RectangleStruct const threeSource{0, 0, 4, 3};
	Drawing::BitBlitClip(&dest, &clip, &three, &source, &bounds, &threeSource, &blitter, -5, 0, 1000, 0, 0);
	Check("ground: three rows", blitter.Runs.size() == 3);
	if (blitter.Runs.size() == 3) {
		for (int i = 0; i < 3; ++i) {
			Run const & r = blitter.Runs[i];
			char what[64];
			std::snprintf(what, sizeof what, "ground: row %d", i);
			Check(what, r.Z == 0x7FFA - i && r.ZBuf == At(depth.BufferHead, 24 + 20 * i)
				&& r.ABuf == At(alpha.BufferHead, 24 + 20 * i) && r.Warp == (i == 1 ? 0 : 3));
		}
	}

	// Deg90, counted from the bottom row: 0x7FFC rounded down to a third,
	// less 4 / 3, the counter at 3 - 4 % 3; up one after the first row.
	blitter.Runs.clear();
	RectangleStruct const four{2, 1, 4, 4};
	Drawing::BitBlitClip(&dest, &clip, &four, &source, &bounds, &bounds, &blitter, 0, 2, 1000, 0, 0);
	Check("deg90: four rows", blitter.Runs.size() == 4 && blitter.Runs[0].Z == 32762 && blitter.Runs[1].Z == 32763
		&& blitter.Runs[2].Z == 32763 && blitter.Runs[3].Z == 32763);

	// Deg45, from the top: 0x7FFF rounded down to a multiple of 3, two
	// thirds of a step down a row.
	blitter.Runs.clear();
	Drawing::BitBlitClip(&dest, &clip, &four, &source, &bounds, &bounds, &blitter, 0, 1, 1000, 0, 0);
	Check("deg45: four rows", blitter.Runs.size() == 4 && blitter.Runs[0].Z == 32766 && blitter.Runs[1].Z == 32766
		&& blitter.Runs[2].Z == 32765 && blitter.Runs[3].Z == 32764);

	// None (-1) reads the type name before the table: the start rounds to
	// 0, the first row's counter passes the period, the second wraps
	// negative.
	blitter.Runs.clear();
	Drawing::BitBlitClip(&dest, &clip, &three, &source, &bounds, &threeSource, &blitter, 0, -1, 1000, 0, 0);
	Check("none: the name's numbers", blitter.Runs.size() == 3 && blitter.Runs[0].Z == 0
		&& blitter.Runs[1].Z == 0x40737361 && blitter.Runs[2].Z == 0x40737361);

	// Bottom up with both buffers: the start moves (3 - 10) words, the
	// depth by 1 - 3; the rows go up a buffer width at a time and wrap
	// below the head by the ring's 120 bytes.
	blitter.Runs.clear();
	BSurface surface(10, 6, 1, nullptr);
	RectangleStruct const lower{1, 2, 4, 3};
	RectangleStruct const upper{0, 0, 4, 3};
	Drawing::BitBlitClip(&surface, &clip, &lower, &surface, &clip, &upper, &blitter, 0, 0, 1000, 0, 0);
	Check("overlap buffers: three rows", blitter.Runs.size() == 3);
	if (blitter.Runs.size() == 3) {
		int const offsets[3] = {28, 8, 108};
		for (int i = 0; i < 3; ++i) {
			Run const & r = blitter.Runs[i];
			char what[64];
			std::snprintf(what, sizeof what, "overlap buffers: row %d", i);
			Check(what, r.Slot == 3 && r.Z == 0x7FFC - i && r.ZBuf == At(depth.BufferHead, offsets[i])
				&& r.ABuf == At(alpha.BufferHead, offsets[i]));
		}
	}
	ZBuffer::Instance = nullptr;
	ABuffer::Instance = nullptr;
	depth.ReleaseSurface();
	alpha.ReleaseSurface();
}

void TestBitBlit()
{
	Recorder blitter;
	BSurface dest(6, 4, 1, nullptr);
	BSurface source(5, 3, 1, nullptr);
	RectangleStruct const destRect{1, 1, 2, 2};
	RectangleStruct const sourceRect{0, 0, 2, 2};
	bool const drawn = Drawing::BitBlit(&dest, &destRect, &source, &sourceRect, &blitter, 0, 0, 1000, 0);
	// The whole surfaces are the bounds: the rows start at the rectangles'
	// corners within them.
	Check("bitblit: two rows", drawn && blitter.Runs.size() == 2 && blitter.Runs[0].Dst == Pixels(dest) + 7
		&& blitter.Runs[1].Dst == Pixels(dest) + 13 && blitter.Runs[0].Src == Pixels(source)
		&& blitter.Runs[1].Src == Pixels(source) + 5);
	RectangleStruct const empty{0, 0, 2, 0};
	Check("bitblit: nothing: false", !Drawing::BitBlit(&dest, &empty, &source, &sourceRect, &blitter, 0, 0, 1000, 0)
		&& blitter.Runs.size() == 2);
}

void TestDrawSurface()
{
	Recorder plain;
	Recorder zremap;
	RLERecorder rle;
	Recorder given;
	Palette palette(&plain, &zremap, &rle);
	BSurface dest(6, 4, 1, nullptr);
	BSurface source(5, 3, 1, nullptr);
	RectangleStruct const sourceRect{1, 1, 2, 2};
	Point2D const where{3, 2};
	RectangleStruct const clip{0, 0, 6, 4};
	unsigned char table[256] = {};

	bool const drawn = Drawing::DrawSurface(&dest, &palette.Convert, &source, &sourceRect, &where, &clip, table, &given,
		0, 0, 1000, 0, 0);
	Check("surface: the remap kept", drawn && palette.Convert.CurrentZRemap == table);
	Check("surface: the given blitter, at where", given.Runs.size() == 2 && plain.Runs.empty() && zremap.Runs.empty()
		&& given.Runs[0].Dst == Pixels(dest) + 15 && given.Runs[1].Dst == Pixels(dest) + 21
		&& given.Runs[0].Src == Pixels(source) + 6 && given.Runs[1].Src == Pixels(source) + 11
		&& given.Runs[0].Len == 2 && given.Runs[0].Alvl == 1000);

	Drawing::DrawSurface(&dest, &palette.Convert, &source, &sourceRect, &where, &clip, table, nullptr, 0, 0, 1000, 0,
		0);
	Check("surface: no blitter, a remap: the ZRemap blitter", zremap.Runs.size() == 2 && plain.Runs.empty());
	Drawing::DrawSurface(&dest, &palette.Convert, &source, &sourceRect, &where, &clip, nullptr, nullptr, 0, 0, 1000,
		0, 0);
	Check("surface: no blitter, no remap: the plain one", plain.Runs.size() == 2
		&& palette.Convert.CurrentZRemap == nullptr);
}

void TestShapePlain()
{
	Recorder plain;
	Recorder zremap;
	RLERecorder rle;
	Palette palette(&plain, &zremap, &rle);
	BSurface surface(16, 12, 1, nullptr);
	ShapeBlock block(6, 4, 1, 1, 3, 2, 0);
	RectangleStruct const bounds{2, 1, 12, 10};
	Point2D const where{5, 4};

	// Centred: (5 - 3 + 1, 4 - 2 + 1) within the bounds, so pixel (5, 4)
	// of the surface; the frame's own 3 x 2 surface over the shape's data.
	CC_Draw_Shape(&surface, &palette.Convert, block.Shape(), 0, &where, &bounds, 0x200, nullptr, 0, 0, 800, 0,
		nullptr, 0, 0, 0);
	Check("plain: two rows", plain.Runs.size() == 2 && zremap.Runs.empty() && rle.Runs.empty());
	if (plain.Runs.size() == 2) {
		Check("plain: rows", plain.Runs[0].Dst == Pixels(surface) + 69 && plain.Runs[1].Dst == Pixels(surface) + 85
			&& plain.Runs[0].Src == block.Data() && plain.Runs[1].Src == block.Data() + 3 && plain.Runs[0].Len == 3
			&& plain.Runs[0].Alvl == 800 && plain.Runs[0].Warp == 0 && plain.Runs[1].Warp == 3);
	}

	// Not centred: (5 + 1, 4 + 1); with a remap the ZRemap blitter.
	unsigned char table[256] = {};
	CC_Draw_Shape(&surface, &palette.Convert, block.Shape(), 0, &where, &bounds, 0, table, 0, 0, 800, 0, nullptr, 0,
		0, 0);
	Check("plain: a remap", zremap.Runs.size() == 2 && palette.Convert.CurrentZRemap == table
		&& zremap.Runs[0].Dst == Pixels(surface) + 6 * 16 + 8);

	// Bounds off the surface: nothing, and the palette is not touched.
	plain.Runs.clear();
	unsigned char other[4] = {};
	palette.Convert.CurrentZRemap = other;
	RectangleStruct const away{20, 20, 5, 5};
	CC_Draw_Shape(&surface, &palette.Convert, block.Shape(), 0, &where, &away, 0, nullptr, 0, 0, 800, 0, nullptr, 0,
		0, 0);
	Check("plain: off the surface: nothing", plain.Runs.empty() && palette.Convert.CurrentZRemap == other);
	CC_Draw_Shape(&surface, &palette.Convert, nullptr, 0, &where, &bounds, 0, nullptr, 0, 0, 800, 0, nullptr, 0, 0, 0);
	Check("plain: no shape: nothing", plain.Runs.empty());

	// Through a loaded reference: the reference's shape.
	SHPReference * const first = SHPReference::First;
	{
		SHPReference reference;
		reference.Type = -1;
		reference.Loaded = true;
		reference.Data = block.Shape();
		CC_Draw_Shape(&surface, &palette.Convert, &reference, 0, &where, &bounds, 0x200, nullptr, 0, 0, 800, 0,
			nullptr, 0, 0, 0);
		Check("plain: a reference draws its shape", plain.Runs.size() == 2 && plain.Runs[0].Src == block.Data());
		plain.Runs.clear();
		reference.Data = nullptr;
		CC_Draw_Shape(&surface, &palette.Convert, &reference, 0, &where, &bounds, 0x200, nullptr, 0, 0, 800, 0,
			nullptr, 0, 0, 0);
		Check("plain: a reference without data: nothing", plain.Runs.empty());
		reference.Loaded = false;
	}
	SHPReference::First = first;
	Check("plain: unlocked", surface.LockLevel == 0);
}

// A compressed frame's lines: 5, 4 and 6 bytes with their counts.
void FillLines(ShapeBlock & block)
{
	unsigned short const lengths[3] = {5, 4, 6};
	int at = 0;
	for (unsigned short length : lengths) {
		std::memcpy(block.Data() + at, &length, sizeof(length));
		at += length;
	}
}

void TestShapeRLE()
{
	Recorder plain;
	Recorder zremap;
	RLERecorder rle;
	Palette palette(&plain, &zremap, &rle);
	BSurface surface(16, 12, 1, nullptr);
	ShapeBlock block(8, 6, 2, 1, 4, 3, 2);
	FillLines(block);
	RectangleStruct const bounds{0, 0, 16, 12};

	// At (6 + 2, -2 + 1): one line above the clip, skipped (the dither
	// flips for it); the two others from the surface's top row.
	Point2D const where{6, -2};
	CC_Draw_Shape(&surface, &palette.Convert, block.Shape(), 0, &where, &bounds, 0, nullptr, 0, 0, 1000, 0, nullptr,
		0, 0, 0);
	Check("rle: two lines", rle.Runs.size() == 2 && plain.Runs.empty());
	if (rle.Runs.size() == 2) {
		Run const & a = rle.Runs[0];
		Run const & b = rle.Runs[1];
		Check("rle: the second line first", a.Slot == 1 && a.Dst == Pixels(surface) + 8 && a.Src == block.Data() + 7
			&& a.Len == 4 && a.Line == 0 && a.Z == 0 && a.ZBuf == nullptr && a.ABuf == nullptr && a.Alvl == 1000
			&& a.Warp == 3 && a.ZAdjust == nullptr);
		Check("rle: the third line", b.Dst == Pixels(surface) + 24 && b.Src == block.Data() + 11 && b.Warp == 0);
	}
	rle.Runs.clear();
	CC_Draw_Shape(&surface, &palette.Convert, block.Shape(), 0, &where, &bounds, 0, nullptr, 0, 0, 1000, 0x20003,
		nullptr, 0, 0, 0);
	Check("rle: tinted", rle.Runs.size() == 2 && rle.Runs[0].Slot == 2 && rle.Runs[0].Tint == 3);

	// An alpha buffer without a depth buffer: its row does not move.
	rle.Runs.clear();
	ABuffer alpha(RectangleStruct{0, 0, 16, 12});
	ABuffer::Instance = &alpha;
	CC_Draw_Shape(&surface, &palette.Convert, block.Shape(), 0, &where, &bounds, 0, nullptr, 0, 0, 1000, 0, nullptr,
		0, 0, 0);
	Check("rle: alpha alone stays on its row", rle.Runs.size() == 2 && rle.Runs[0].ABuf == At(alpha.BufferHead, 16)
		&& rle.Runs[1].ABuf == At(alpha.BufferHead, 16) && rle.Runs[0].Warp == 3 && rle.Runs[1].Warp == 0);
	ABuffer::Instance = nullptr;
	alpha.ReleaseSurface();

	// A depth buffer: Deg90 from the unclipped rectangle's bottom row
	// (0x8000 - 3 + 1 + 1), rounded to a third, less 2 / 3; the flat
	// adjust row (zeros) for every line.
	rle.Runs.clear();
	ZBuffer depth(RectangleStruct{0, 0, 16, 12});
	ZBuffer::Instance = &depth;
	CC_Draw_Shape(&surface, &palette.Convert, block.Shape(), 0, &where, &bounds, 0, nullptr, 0, 2, 1000, 0, nullptr,
		0, 0, 0);
	Check("rle depth: two lines", rle.Runs.size() == 2);
	if (rle.Runs.size() == 2) {
		Run const & a = rle.Runs[0];
		Run const & b = rle.Runs[1];
		bool zeros = a.ZAdjust != nullptr;
		for (int i = 0; zeros && i < 0x200; ++i) {
			zeros = a.ZAdjust[i] == 0;
		}
		Check("rle depth: the depths", a.Z == 32766 && b.Z == 32766);
		Check("rle depth: the rows", a.ZBuf == At(depth.BufferHead, 16) && b.ZBuf == At(depth.BufferHead, 48));
		Check("rle depth: the flat adjust row", zeros && b.ZAdjust == a.ZAdjust && a.ABuf == nullptr);
	}
	ZBuffer::Instance = nullptr;
	depth.ReleaseSurface();
	Check("rle: unlocked", surface.LockLevel == 0);
}

void TestShapeDepth()
{
	Recorder plain;
	Recorder zremap;
	RLERecorder rle;
	Palette palette(&plain, &zremap, &rle);
	BSurface surface(16, 12, 1, nullptr);
	ShapeBlock block(8, 6, 2, 1, 4, 3, 2);
	FillLines(block);
	ShapeBlock under(8, 6, 1, 0, 6, 5, 0);
	RectangleStruct const bounds{0, 0, 16, 12};
	ZBuffer depth(RectangleStruct{0, 0, 16, 12});
	ZBuffer::Instance = &depth;

	// Centred at (10, 8): the frame at (8, 6). The depth shape's frame
	// lies at (-1, -1) against the frame: the frame is not cut, and the
	// adjust rows start at its pixel (1, 1), a width (6) further a row.
	// Ground from the top: 0x8000 - 6 + 3, not changed (a depth shape).
	Point2D const where{10, 8};
	CC_Draw_Shape(&surface, &palette.Convert, block.Shape(), 0, &where, &bounds, 0x200, nullptr, 3, 0, 1000, 0,
		under.Shape(), 0, 2, 3);
	Check("depth shape: three lines", rle.Runs.size() == 3);
	if (rle.Runs.size() == 3) {
		for (int i = 0; i < 3; ++i) {
			Run const & r = rle.Runs[i];
			char what[64];
			std::snprintf(what, sizeof what, "depth shape: line %d", i);
			Check(what, r.Dst == Pixels(surface) + 6 * 16 + 8 + 16 * i && r.Len == 4 && r.Z == 0x7FFD
				&& r.ZBuf == At(depth.BufferHead, 208 + 32 * i) && r.ZAdjust == under.Data() + 7 + 6 * i
				&& r.Warp == (i == 1 ? 3 : 0));
		}
	}

	// Without the offsets the depth frame lies at (1, 2): the frame is cut
	// to (1, 2, 3, 1), and the run-length clip then measures that corner
	// against the cut's own size: nothing is left (kept).
	rle.Runs.clear();
	CC_Draw_Shape(&surface, &palette.Convert, block.Shape(), 0, &where, &bounds, 0x200, nullptr, 3, 0, 1000, 0,
		under.Shape(), 0, 0, 0);
	Check("depth shape: the cut corner draws nothing", rle.Runs.empty());

	// Far away: the cut is empty.
	CC_Draw_Shape(&surface, &palette.Convert, block.Shape(), 0, &where, &bounds, 0x200, nullptr, 3, 0, 1000, 0,
		under.Shape(), 0, 40, 40);
	Check("depth shape: nothing under it", rle.Runs.empty());
	ZBuffer::Instance = nullptr;
	depth.ReleaseSurface();
	Check("depth shape: unlocked", surface.LockLevel == 0);
}

} // namespace

int main()
{
	TestPointSum();
	TestWhole();
	TestRows();
	TestBuffers();
	TestBitBlit();
	TestDrawSurface();
	TestShapePlain();
	TestShapeRLE();
	TestShapeDepth();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
