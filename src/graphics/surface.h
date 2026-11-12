#pragma once

#include "core/basicstructures.h"
#include "runtime/buffer.h"
#include "runtime/structures.h"

// The drawing-surface interface (YRpp Surface.h; vtable 0x7E2198, 34
// slots). Only the virtuals the converted code calls are declared, and the
// declared order is not the vtable's: the deleting destructor at slot 0,
// which ZBuffer::ReleaseSurface calls, FillRect (slot 5, +0x14), which
// ZBuffer::Fill and FillRect call, Lock (slot 23, +0x5C) and Unlock (slot
// 24, +0x60), which ZBuffer::GetBuffer pairs, and the questions of slots
// 25 to 33. Slots 1 to 24 and 27 to 29 of Surface's own vtable are the
// shared return-zero stub 0x4C9150. The drawing slots 1 to 22 are a later
// conversion from 0x7B8000-0x7BE000.
class Surface
{
public:
	Surface() = default;
	Surface(int width, int height) : Width(width), Height(height) {}

	// Slot 0 (+0x00). 0x4115D0 is vtable-only: it restores the vtable and
	// frees the object when asked to.
	virtual ~Surface() = default;

	// Slot 5 (+0x14): fills `rect` with `color`. A default that fills
	// nothing (Surface's entry is the return-zero stub), which also lets
	// the test doubles of the other graphics code compile; XSurface's
	// (0x7BB020) fills, and with it a BSurface. DSurface's own (0x4BB5F0)
	// is not converted: a DSurface fills nothing meanwhile.
	virtual bool FillRect(RectangleStruct const & rect, unsigned color)
	{
		(void)rect;
		(void)color;
		return false;
	}

	// Slots 4 and 6 (+0x10, +0x18), YRpp FillRectEx and Fill: Surface's
	// entries are the return-zero stub as well; XSurface's fill.
	virtual bool FillRectEx(RectangleStruct const & clip, RectangleStruct const & rect, unsigned color)
	{
		(void)clip;
		(void)rect;
		(void)color;
		return false;
	}
	virtual bool Fill(unsigned color)
	{
		(void)color;
		return false;
	}

	// Slot 2 (+0x08), YRpp CopyFromPart: copies `fromRect` of `source`
	// to `toRect` of this surface. Surface's entry is the return-zero stub
	// as well; XSurface's (0x7BBB90) copies, and with it a BSurface's.
	virtual bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect,
		bool unknown1, bool unknown2)
	{
		(void)toRect;
		(void)source;
		(void)fromRect;
		(void)unknown1;
		(void)unknown2;
		return false;
	}

	// Slot 3 (+0x0C), YRpp CopyFrom: copies `fromRect` of `source`, kept
	// within `fromClip`, to `toRect` of this surface, kept within `toClip`.
	// Surface's entry is the return-zero stub.
	virtual bool CopyFrom(RectangleStruct const * toClip, RectangleStruct const * toRect, Surface * source,
		RectangleStruct const * fromClip, RectangleStruct const * fromRect, bool transparent, bool unknown2)
	{
		(void)toClip;
		(void)toRect;
		(void)source;
		(void)fromClip;
		(void)fromRect;
		(void)transparent;
		(void)unknown2;
		return false;
	}

	// The other drawing slots XSurface's converted bodies fill (YRpp's
	// names; Surface's entries are the return-zero stub): slot 1 (+0x04)
	// CopyFromWhole, slot 7 (+0x1C) FillRectTrans, slots 9 and 10 (+0x24,
	// +0x28) SetPixel and GetPixel, slot 11 (+0x2C) DrawLineEx (XSurface's
	// body is 0x7BA610), slots 13 to 16 (+0x34 .. +0x40) the four "_AZ" line
	// variants, slots 19 and 20 (+0x4C, +0x50) DrawDashedLine_ and
	// DrawLine_, slots 21 and 22 (+0x54, +0x58) DrawRectEx and DrawRect;
	// slot 12 (+0x30) DrawLine follows DrawLineEx below.
	virtual bool CopyFromWhole(Surface * source, bool unknown1, bool unknown2)
	{
		(void)source;
		(void)unknown1;
		(void)unknown2;
		return false;
	}
	virtual bool FillRectTrans(RectangleStruct const * clip, ColorStruct const * color, int opacity)
	{
		(void)clip;
		(void)color;
		(void)opacity;
		return false;
	}
	virtual bool SetPixel(Point2D const * point, unsigned color)
	{
		(void)point;
		(void)color;
		return false;
	}
	virtual unsigned GetPixel(Point2D const * point)
	{
		(void)point;
		return 0;
	}
	virtual bool DrawLineEx(RectangleStruct const * clip, Point2D const * start, Point2D const * end, unsigned color)
	{
		(void)clip;
		(void)start;
		(void)end;
		(void)color;
		return false;
	}
	// Slot 12 (+0x30), YRpp's DrawLine: a line from `start` to `end` in
	// `color` (Surface's entry is the return-zero stub; XSurface's,
	// 0x7BA5E0, draws through slot 11 with the surface's own rectangle).
	virtual bool DrawLine(Point2D const * start, Point2D const * end, unsigned color)
	{
		(void)start;
		(void)end;
		(void)color;
		return false;
	}
	virtual bool DrawLineColor_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end, unsigned color,
		unsigned unknown1, unsigned unknown2, bool unknown3)
	{
		(void)clip; (void)start; (void)end; (void)color; (void)unknown1; (void)unknown2; (void)unknown3;
		return false;
	}
	virtual bool DrawMultiplyingLine_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end,
		unsigned multiplier, unsigned unknown1, unsigned unknown2, bool unknown3)
	{
		(void)clip; (void)start; (void)end; (void)multiplier; (void)unknown1; (void)unknown2; (void)unknown3;
		return false;
	}
	virtual bool DrawSubtractiveLine_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end,
		ColorStruct const * color, unsigned unknown1, unsigned unknown2, bool unknown3, bool unknown4, bool unknown5,
		bool unknown6, float unknown7)
	{
		(void)clip; (void)start; (void)end; (void)color; (void)unknown1; (void)unknown2; (void)unknown3; (void)unknown4;
		(void)unknown5; (void)unknown6; (void)unknown7;
		return false;
	}
	virtual bool DrawRGBMultiplyingLine_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end,
		ColorStruct const * color, float intensity, unsigned unknown1, unsigned unknown2)
	{
		(void)clip; (void)start; (void)end; (void)color; (void)intensity; (void)unknown1; (void)unknown2;
		return false;
	}
	// Slot 17 (+0x44), YRpp PlotLine: hands each point of a line to
	// `plot`. Slot 18 (+0x48), YRpp DrawDashedLine: a line through a
	// 16-entry on/off pattern, answering where the pattern stopped. Both
	// are Surface's return-zero stub; XSurface's draw.
	virtual bool PlotLine(RectangleStruct const * clip, Point2D const * start, Point2D const * end,
		bool (*plot)(Point2D * point))
	{
		(void)clip; (void)start; (void)end; (void)plot;
		return false;
	}
	virtual int DrawDashedLine(Point2D const * start, Point2D const * end, int color, bool const * pattern, int offset)
	{
		(void)start; (void)end; (void)color; (void)pattern; (void)offset;
		return 0;
	}
	virtual int DrawDashedLine_(Point2D const * start, Point2D const * end, int color, bool const * pattern, int offset,
		bool unknown)
	{
		(void)start; (void)end; (void)color; (void)pattern; (void)offset; (void)unknown;
		return 0;
	}
	virtual bool DrawLine_(Point2D const * start, Point2D const * end, int color, bool unknown)
	{
		(void)start; (void)end; (void)color; (void)unknown;
		return false;
	}
	virtual bool DrawRectEx(RectangleStruct const * clip, RectangleStruct const * rect, unsigned color)
	{
		(void)clip;
		(void)rect;
		(void)color;
		return false;
	}
	virtual bool DrawRect(RectangleStruct const * rect, unsigned color)
	{
		(void)rect;
		(void)color;
		return false;
	}

	// A pointer to pixel (x, y); must be paired with Unlock(). Pure here
	// (Surface's entries are the return-zero stub; no bare Surface is
	// made).
	virtual void * Lock(int x, int y) = 0;
	virtual bool Unlock() = 0;

	// Slot 25 (+0x64): always (mov al, 1; ret 8).
	// gamemd 0x4114F0 Surface::CanLock(unsigned, unsigned)
	virtual bool CanLock(unsigned unknown1 = 0, unsigned unknown2 = 0)
	{
		(void)unknown1;
		(void)unknown2;
		return true;
	}

	// Slot 26 (+0x68), YRpp's name: always true as well.
	// gamemd 0x411500 Surface::vt_entry_68(unsigned, unsigned)
	virtual bool vt_entry_68(unsigned unknown1, unsigned unknown2)
	{
		(void)unknown1;
		(void)unknown2;
		return true;
	}

	// Slot 27 (+0x6C): whether a Lock is outstanding. Surface's entry is
	// the return-zero stub.
	virtual bool IsLocked() const { return false; }

	// Slots 28 and 29 (+0x70, +0x74): bytes per pixel and per row.
	// Surface's and XSurface's entries are the return-zero stub; BSurface
	// (0x411630, 0x411640) and DSurface (0x4BAD60, 0x4BAD70) answer.
	virtual int GetBytesPerPixel() const { return 0; }
	virtual int GetPitch() const { return 0; }

	// Slot 30 (+0x78): the whole surface as a rectangle at (0, 0), written
	// into `rect`, which is also the answer.
	// gamemd 0x411510 Surface::GetRect(RectangleStruct *) const
	virtual RectangleStruct * GetRect(RectangleStruct * rect) const
	{
		*rect = RectangleStruct{0, 0, Width, Height};
		return rect;
	}

	// Slots 31 and 32 (+0x7C, +0x80): the surface's size in pixels.
	// gamemd 0x411540 Surface::GetWidth() const
	virtual int GetWidth() const { return Width; }
	// gamemd 0x411550 Surface::GetHeight() const
	virtual int GetHeight() const { return Height; }

	// Slot 33 (+0x84), YRpp's guess at the name: no (xor al, al). Only
	// DSurface's entry (0x4C1AB0) differs.
	// gamemd 0x4115C0 Surface::IsDSurface() const
	virtual bool IsDSurface() const { return false; }

	int Width = 0;  // +0x04
	int Height = 0; // +0x08
};

// A surface that counts its locks (YRpp XSurface; vtable 0x7E2104, 36
// slots, 0x14 bytes): the base of the memory and DirectDraw surfaces. Of
// its drawing slots 1 to 22 (0x7BA5E0 to 0x7BBCF0) these are converted:
// 1, the three fills (4, 5 and 6), 7, 9 to 16, 19 to 22, and its two own
// slots 34 and 35 (PutPixelClip, GetPixelClip). Slots 2, 3, 8, 17 and 18
// are not: a call to one answers Surface's meanwhile (MERGE).
class XSurface : public Surface
{
public:
	// LockLevel starts at 0; BytesPerPixel is not written by the
	// constructor (the classes built on it store theirs right after), 0
	// here.
	// gamemd 0x5FE020 XSurface::XSurface(int, int)
	XSurface(int width, int height) : Surface(width, height) {}

	// Slot 0. 0x4115A0 is vtable-only: the same as Surface's.
	~XSurface() override = default;

	// Slot 23 (+0x5C): counts the lock and answers null: an XSurface has
	// no pixels of its own.
	// gamemd 0x411560 XSurface::Lock(int, int)
	void * Lock(int x, int y) override
	{
		(void)x;
		(void)y;
		++LockLevel;
		return nullptr;
	}

	// Slot 24 (+0x60): takes one lock off the count, without a floor, and
	// answers true.
	// gamemd 0x411570 XSurface::Unlock()
	bool Unlock() override
	{
		--LockLevel;
		return true;
	}

	// Slot 27 (+0x6C): any count but zero (a negative one too).
	// gamemd 0x411580 XSurface::IsLocked() const
	bool IsLocked() const override { return LockLevel != 0; }

	// Slot 33 (+0x84): no.
	// gamemd 0x411590 XSurface::IsDSurface() const
	bool IsDSurface() const override { return false; }

	// Slot 1 (+0x04): the whole of `source` onto the whole of this
	// surface: CopyFromPart (slot 2) with both surfaces' rectangles moved
	// to (0, 0) and the two flags handed on.
	bool CopyFromWhole(Surface * source, bool unknown1, bool unknown2) override;

	// Slot 2 (+0x08): `fromRect` of `source` onto `toRect` of this surface,
	// the two clipped together to the surfaces' whole rectangles
	// (Drawing::BlitClip, the source's rectangle asked first); nothing and
	// false when nothing is left. Then Drawing::BitBlit through a plain
	// copier, or with `transparent` one that skips zero pixels, of this
	// surface's pixel size (one byte, else two), depth gradient 3 and
	// brightness 1000; its answer. `unknown2` is not read.
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect,
		bool transparent, bool unknown2) override;

	// Slot 3 (+0x0C): the same with the rectangles kept within `toClip` and
	// `fromClip` instead of the whole surfaces.
	bool CopyFrom(RectangleStruct const * toClip, RectangleStruct const * toRect, Surface * source,
		RectangleStruct const * fromClip, RectangleStruct const * fromRect, bool transparent, bool unknown2) override;

	// Slots 7, 13 to 16, 19 and 20: an XSurface does none of these
	// (xor al, al / xor eax, eax and a return that drops the arguments).
	// gamemd 0x7BB340 XSurface::FillRectTrans(RectangleStruct *, ColorStruct *, int)
	bool FillRectTrans(RectangleStruct const *, ColorStruct const *, int) override { return false; }
	// gamemd 0x7BAB50 XSurface::DrawLineColor_AZ(RectangleStruct *, Point2D *, Point2D *, COLORREF, DWORD, DWORD, bool)
	bool DrawLineColor_AZ(RectangleStruct const *, Point2D const *, Point2D const *, unsigned, unsigned, unsigned, bool) override
	{
		return false;
	}
	// gamemd 0x7BAB60 XSurface::DrawMultiplyingLine_AZ(RectangleStruct *, Point2D *, Point2D *, DWORD, DWORD, DWORD, bool)
	bool DrawMultiplyingLine_AZ(RectangleStruct const *, Point2D const *, Point2D const *, unsigned, unsigned, unsigned,
		bool) override
	{
		return false;
	}
	// gamemd 0x7BAB70 XSurface::DrawSubtractiveLine_AZ(RectangleStruct *, Point2D *, Point2D *, ColorStruct *, DWORD, DWORD, bool, bool, bool, bool, float)
	bool DrawSubtractiveLine_AZ(RectangleStruct const *, Point2D const *, Point2D const *, ColorStruct const *, unsigned,
		unsigned, bool, bool, bool, bool, float) override
	{
		return false;
	}
	// gamemd 0x7BAB80 XSurface::DrawRGBMultiplyingLine_AZ(RectangleStruct *, Point2D *, Point2D *, ColorStruct *, float, DWORD, DWORD)
	bool DrawRGBMultiplyingLine_AZ(RectangleStruct const *, Point2D const *, Point2D const *, ColorStruct const *, float,
		unsigned, unsigned) override
	{
		return false;
	}
	// Slot 17: the line from `start` to `end`, both moved by the corner of
	// `clip` cut to the surface (Drawing::Intersect), is clipped to that
	// rectangle (Line_In_Bounds); false when nothing is left. Otherwise
	// each of its points goes to `plot` (a __fastcall in the original, its
	// answer ignored), from the left end: Bresenham's steps, every point
	// of a level or upright line (top down), else one per column or row
	// of the longer span. Then Unlock (slot 24), though nothing was
	// locked here; true.
	bool PlotLine(RectangleStruct const * clip, Point2D const * start, Point2D const * end,
		bool (*plot)(Point2D * point)) override;

	// Slot 18: the line from `start` to `end` drawn from its left end, the
	// pixel locked there (nothing without a pointer, and no Unlock then),
	// in `color` where pattern[index] is set: the index starts at
	// `offset` and steps by one (wrapped into 0..15 before each read). A
	// line given right to left is drawn from its other end with the index
	// starting at (offset + the longer of |dx| and |dy| + 1) % 16
	// (remainder toward zero) and stepping back, so the dashes fall as
	// given. A level line is all its points, a sloped one |dx| (or |dy|)
	// points by Bresenham's steps (the far end left out), an upright one
	// all its points. Pixels are one byte on a one-byte surface, else two;
	// quirk: a level line always writes two-byte pixels. Unlocked after;
	// the index reached is answered.
	int DrawDashedLine(Point2D const * start, Point2D const * end, int color, bool const * pattern, int offset) override;

	// gamemd 0x7BAB30 XSurface::DrawDashedLine_(Point2D *, Point2D *, int, bool *, int, bool)
	int DrawDashedLine_(Point2D const *, Point2D const *, int, bool const *, int, bool) override { return 0; }
	// gamemd 0x7BAB40 XSurface::DrawLine_(Point2D *, Point2D *, int, bool)
	bool DrawLine_(Point2D const *, Point2D const *, int, bool) override { return false; }

	// Slots 9 and 10 (+0x24, +0x28): writes / reads pixel `point` through
	// Lock and Unlock: a 16-bit word on a surface of two bytes per pixel,
	// one byte on any other. SetPixel answers false, GetPixel 0, when the
	// surface gives no pointer (the failed lock is not given back).
	bool SetPixel(Point2D const * point, unsigned color) override;
	unsigned GetPixel(Point2D const * point) override;

	// Slot 11 (+0x2C, also BSurface's and DSurface's): a line from `start`
	// to `end` in `color`, both given relative to the corner of `clip`
	// cut to the surface, and clipped to that (Line_In_Bounds). Drawn from
	// the left end: a row or a column in full, any other line by
	// Bresenham's steps along the longer side, which leave out its last
	// pixel (a quirk kept). One byte of the colour a pixel on a surface of
	// one byte per pixel, the low word on any other. False when nothing is
	// left after clipping or the surface gives no pointer (the failed lock
	// is not given back); true otherwise.
	bool DrawLineEx(RectangleStruct const * clip, Point2D const * start, Point2D const * end, unsigned color) override;

	// Slot 12 (+0x30, also BSurface's and DSurface's): DrawLineEx (called
	// directly, not through the slot) with the surface's own rectangle
	// (slot 30) as the clip; its answer.
	bool DrawLine(Point2D const * start, Point2D const * end, unsigned color) override;

	// (?) A filled circle of `radius` around (x, y): the midpoint
	// circle's rows drawn as lines through slot 11 (DrawLineEx, so given
	// relative to the corner of `clip` and clipped to it), four a step
	// (rows y + b, y + a, y - b and y - a, from x - a to x + a or x - b
	// to x + b, starting with a = radius, b = 0 and the decision 3 - 2
	// radius; +6 + 4b while it is negative, else +10 + 4(b - a) and a one
	// less), b counting up while a is at least b. Rows are drawn more than
	// once where the steps meet. Not a slot (called directly); named by
	// behavior.
	void FillCircle(int x, int y, int radius, RectangleStruct clip, unsigned color);

	// Slot 21 (+0x54): the outline of `rect` in `color`: four lines
	// through slot 11 with `clip` - top, left, right, bottom - between the
	// corners (X, Y), (X + Width - 1, Y), (X + Width - 1, Y + Height - 1)
	// and (X, Y + Height - 1). Always true.
	bool DrawRectEx(RectangleStruct const * clip, RectangleStruct const * rect, unsigned color) override;

	// Slot 22 (+0x58): DrawRectEx with the surface's own rectangle (slot
	// 30) as the clip.
	bool DrawRect(RectangleStruct const * rect, unsigned color) override;

	// Slot 4 (+0x10): fills with `color` the part of `rect` that is inside
	// `clip` and inside the surface; `rect` is given relative to `clip`'s
	// corner. One byte of the colour per pixel on a surface of one byte
	// per pixel, a 16-bit word on any other. False when `rect` or what is
	// left of it is empty or the surface cannot be locked.
	bool FillRectEx(RectangleStruct const & clip, RectangleStruct const & rect, unsigned color) override;

	// Slot 5 (+0x14): the part of `rect` that is on the surface: FillRectEx
	// with `rect` as the clip and the whole surface as the rectangle.
	// Quirk: that rectangle is moved to `rect`'s corner, so for a `rect`
	// that starts k columns left of (rows above) the surface the fill
	// never reaches the surface's last k columns (rows), however large
	// `rect` is.
	bool FillRect(RectangleStruct const & rect, unsigned color) override;

	// Slot 6 (+0x18): the whole surface, through slot 4.
	bool Fill(unsigned color) override;

	// Slot 34 (+0x88): writes pixel `point` when it is inside `clip` (the
	// surface's own size is not asked): the low byte of `color` on a
	// surface that does not have two bytes per pixel. False when outside
	// or when the surface cannot be locked.
	virtual bool PutPixelClip(Point2D const & point, unsigned short color, RectangleStruct const & clip);

	// Slot 35 (+0x8C): reads pixel `point` the same way; 0 when outside
	// `clip` or without a lock.
	virtual unsigned short GetPixelClip(Point2D const & point, RectangleStruct const & clip);

	int LockLevel = 0;     // +0x0C
	int BytesPerPixel = 0; // +0x10
};

// A surface in ordinary memory (YRpp BSurface; vtable 0x7E2070, 36 slots,
// 0x20 bytes): the alpha and depth buffers draw into one. It overrides
// slots 0, 23, 28 and 29 of XSurface. The constructor is inline where one
// is made (ABuffer's 0x410CE0, ZBuffer's 0x7BC970): XSurface's, two bytes
// per pixel, and a buffer of width * height * 2 bytes of its own.
class BSurface : public XSurface
{
public:
	BSurface(int width, int height) : XSurface(width, height), Buffer(nullptr, width * height * 2)
	{
		BytesPerPixel = 2;
	}

	// The other inline constructor (WWMouseClass 0x7B8C60 and 0x7B93F0):
	// `bytesPerPixel` bytes a pixel and a buffer of width * height *
	// bytesPerPixel bytes, `block` when one is given (then not the
	// surface's own), else allocated.
	BSurface(int width, int height, int bytesPerPixel, void * block)
		: XSurface(width, height), Buffer(block, width * height * bytesPerPixel)
	{
		BytesPerPixel = bytesPerPixel;
	}

	// Slot 0 (+0x00): frees the buffer when it is the surface's own
	// (Buffer's destructor, 0x43AE50), then XSurface's.
	// gamemd 0x411650 BSurface::~BSurface()
	~BSurface() override = default;

	// Slot 23 (+0x5C): counts the lock and answers the address of pixel
	// (x, y): the buffer plus y rows (slot 29) plus x pixels (slot 28),
	// unchecked. A buffer that could not be allocated gives that offset
	// alone in the original; null here.
	// gamemd 0x4115F0 BSurface::Lock(int, int)
	void * Lock(int x, int y) override
	{
		++LockLevel;
		char * const base = static_cast<char *>(Buffer.Block);
		int const bytesPerPixel = GetBytesPerPixel();
		int const pitch = GetPitch();
		if (base == nullptr) {
			return nullptr;
		}
		return base + pitch * y + bytesPerPixel * x;
	}

	// Slot 28 (+0x70).
	// gamemd 0x411630 BSurface::GetBytesPerPixel() const
	int GetBytesPerPixel() const override { return BytesPerPixel; }

	// Slot 29 (+0x74): bytes per row: the width (asked through slot 31)
	// times the bytes per pixel.
	// gamemd 0x411640 BSurface::GetPitch() const
	int GetPitch() const override { return GetWidth() * BytesPerPixel; }

	class Buffer Buffer; // +0x14  YRpp: MemoryBuffer Buffer (member named as in YRpp)
};

// The DirectDraw surface class (YRpp Surface.h), a later conversion from
// 0x4BA000-0x4BB000 and 0x7B8000-0x7BE000 (an XSurface there). Only the
// statics the converted code reads are declared.
class DSurface : public Surface
{
public:
	// The battlefield's rectangle on the screen (YRpp: ViewBounds); its
	// initializer (0x40DA20) stores {0, 0, 640, 400}.
	static RectangleStruct ViewBounds; // 0x886FA0

	// The sidebar's rectangle on the screen (YRpp: SidebarBounds); its
	// initializer (0x40DA80) leaves it {0, 0, 0, 0}.
	static RectangleStruct SidebarBounds; // 0x886F90

	// The whole game window's rectangle (YRpp: WindowBounds); its
	// initializer (0x40DA50) stores {0, 0, 640, 400}.
	static RectangleStruct WindowBounds; // 0x886FB0

	// The screen's two main surfaces (YRpp: DSurface::Primary, the one
	// shown, and DSurface::Alternate, an off-screen one). References to
	// the pointers convert/convertclass.h keeps as ScreenSurface::Primary
	// and ScreenSurface::Alternate (declared there before these existed;
	// MERGE: that namespace can go once its users name these). Null until
	// the display code makes the surfaces.
	static Surface *& Primary;   // 0x887308
	static Surface *& Alternate; // 0x887310

	// YRpp: DSurface::Sidebar, the surface the sidebar is drawn on (the
	// sidebar's shape buttons draw there). Null until the display code
	// makes it.
	static Surface * Sidebar; // 0x887300

	// YRpp: DSurface::Temp, the surface the frame is composed on before it
	// is shown (MessageListClass::Draw hands it to the gadgets). Null until
	// the display code makes it.
	static Surface * Temp; // 0x887314

	// YRpp: DSurface::Composite, the surface the tactical view is drawn on
	// (LineTrail::Draw draws its lines there). Null until the display code
	// makes it.
	static Surface * Composite; // 0x88731C

	// (?) A fading line through the view's depth and alpha buffers, on a
	// 16-bit surface: a non-virtual member in the original (thiscall on
	// the surface, which `surface` stands for). Nothing is drawn, and the
	// answer is false, for an `intensity` below 8, a `clip` that does not
	// overlap the surface (GetRect, slot 30), or a line that misses the
	// overlap after both ends are moved by its origin. The ends are swapped
	// so the line runs left to right, their depths `startZ` and `endZ`
	// with them; an end the clipping moved gets the depth interpolated from
	// the other one by the lengths (Magnitude) of the two spans, through
	// the x87 (chopped divide and multiply, truncated). The surface is
	// locked at the left end (slot 23) and stays locked when there is no
	// ZBuffer (quirk kept: false without an Unlock); null from Lock is
	// false too. A Bresenham walk along the longest of x, y and depth
	// visits that many points (the last end is not drawn; a point line
	// draws nothing, a line that only changes depth draws its pixel once
	// per step). A point is drawn when its depth, as a 16-bit word
	// (ZBuffer's word at +0x24 plus its Bounds.Y, less the point's row and
	// the overlap's Y, plus the depth), is below the ZBuffer word and the
	// ABuffer word is not 0: each component of the old pixel, unpacked
	// with the Drawing shifts, becomes (old * (256 - intensity) / 256 +
	// colour * intensity / 256) * alpha / 128, packed back without
	// masking. The depth goes down by one per row down (up by one per row
	// up). Both buffers step by ZBuffer's Width a row and wrap as rings.
	// True after the Unlock (slot 24). Slots 28 and 29 are asked; the
	// bytes per pixel is not used (2 always).
	static bool DrawBlendedLine_AZ(Surface * surface, RectangleStruct const * clip, Point2D const * start,
		Point2D const * end, ColorStruct const * color, int intensity, int startZ, int endZ);
};
