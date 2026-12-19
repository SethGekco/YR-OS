#pragma once

#include "core/basicstructures.h"
#include "platform/ddraw.h"
#include "runtime/buffer.h"
#include "runtime/structures.h"

// The drawing-surface interface (YRpp Surface.h; vtable 0x7E2198, 34
// slots), declared in the vtable's order (the executable's compiler lays
// the slots out as declared): the deleting destructor at slot 0, which
// ZBuffer::ReleaseSurface calls, the drawing slots 1 to 22 (FillRect, slot
// 5 at +0x14, is what ZBuffer::Fill and FillRect call), Lock (slot 23,
// +0x5C) and Unlock (slot 24, +0x60), which ZBuffer::GetBuffer pairs, and
// the questions of slots 25 to 33. Slots 1 to 24 and 27 to 29 of
// Surface's own vtable are the shared return-zero stub 0x4C9150. The
// drawing slots 1 to 22 are a later conversion from 0x7B8000-0x7BE000.
class Surface
{
public:
	Surface() = default;

	// The long dash of the dashed lines (YRpp Surface::PatternLong): five
	// on, three off, twice. Data in the executable, not written by
	// anything converted.
	static bool PatternLong[16]; // 0x843128

	// Stores the size; the vtable is Surface's (0x7E2198).
	// gamemd 0x4AEC60 Surface::Surface(int, int)
	Surface(int width, int height) : Width(width), Height(height) {}

	// Slot 0 (+0x00): the deleting destructor, which restores the vtable
	// (0x7E2198) and frees the object when asked to (bit 0).
	// gamemd 0x4115D0 Surface::~Surface() (deleting)
	virtual ~Surface() {}

	// Slot 1 (+0x04), YRpp CopyFromWhole: Surface's entry is the
	// return-zero stub.
	virtual bool CopyFromWhole(Surface * source, bool unknown1, bool unknown2)
	{
		(void)source;
		(void)unknown1;
		(void)unknown2;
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

	// Slot 4 (+0x10), YRpp FillRectEx: Surface's entry is the return-zero
	// stub as well; XSurface's fills.
	virtual bool FillRectEx(RectangleStruct const & clip, RectangleStruct const & rect, unsigned color)
	{
		(void)clip;
		(void)rect;
		(void)color;
		return false;
	}

	// Slot 5 (+0x14): fills `rect` with `color`. A default that fills
	// nothing (Surface's entry is the return-zero stub), which also lets
	// the test doubles of the other graphics code compile; XSurface's
	// (0x7BB020) fills, and with it a BSurface; DSurface's own (0x4BB5F0)
	// lets DirectDraw fill.
	virtual bool FillRect(RectangleStruct const & rect, unsigned color)
	{
		(void)rect;
		(void)color;
		return false;
	}

	// Slot 6 (+0x18), YRpp Fill: the return-zero stub as well; XSurface's
	// fills.
	virtual bool Fill(unsigned color)
	{
		(void)color;
		return false;
	}

	// Slot 7 (+0x1C), YRpp FillRectTrans: the return-zero stub as well.
	virtual bool FillRectTrans(RectangleStruct const * clip, ColorStruct const * color, int opacity)
	{
		(void)clip;
		(void)color;
		(void)opacity;
		return false;
	}

	// Slot 8 (+0x20), YRpp DrawEllipse: Surface's entry is the return-zero
	// stub; XSurface's (0x7BB350) draws.
	virtual bool DrawEllipse(int xOffset, int yOffset, int radiusX, int radiusY, RectangleStruct clip, unsigned color)
	{
		(void)xOffset; (void)yOffset; (void)radiusX; (void)radiusY; (void)clip; (void)color;
		return false;
	}

	// The other drawing slots XSurface's converted bodies fill (YRpp's
	// names; Surface's entries are the return-zero stub): slots 9 and 10
	// (+0x24, +0x28) SetPixel and GetPixel, slot 11 (+0x2C) DrawLineEx
	// (XSurface's body is 0x7BA610), slots 13 to 16 (+0x34 .. +0x40) the
	// four "_AZ" line variants, slots 19 and 20 (+0x4C, +0x50)
	// DrawDashedLine_ and DrawLine_, slots 21 and 22 (+0x54, +0x58)
	// DrawRectEx and DrawRect; slot 12 (+0x30) DrawLine follows DrawLineEx
	// below.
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

	// Slot 0: the same body as Surface's (the vtable put back is
	// Surface's, 0x7E2198: XSurface's own destructor is empty).
	// gamemd 0x4115A0 XSurface::~XSurface() (deleting)
	~XSurface() override {}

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

	// Slot 8 (+0x20, also BSurface's and DSurface's): the outline of an
	// ellipse of radii `radiusX`, `radiusY` around (xOffset, yOffset) in
	// `color`, only its points inside `clip` (a rectangle in surface
	// coordinates, given by value). The top and bottom points go through
	// SetPixel (slot 9); then the surface is locked at (0, 0) (slot 23)
	// and the midpoint ellipse's two regions are written as 16-bit words
	// four points a step at the row stride GetPitch() / 2 (slot 29, asked
	// first): the region near the top and bottom with decision rx^2 / 4 -
	// rx^2 ry (division toward zero) until ry^2-steps reach the rx^2-steps
	// (that last point not drawn), then the left and right points through
	// SetPixel and the region near the sides from (rx, 0) the same way.
	// Answers Unlock's answer (slot 24). The words are written unchecked,
	// through a null pointer from Lock or outside the surface's memory
	// (FIX EllipseNullLock and EllipseSurfaceBound in the body skip them).
	bool DrawEllipse(int xOffset, int yOffset, int radiusX, int radiusY, RectangleStruct clip, unsigned color) override;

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

	// The voxel renderer's buffer (YRpp's name; 0xB2D928): 256 x 256, one
	// byte per pixel, over VoxelDraw::Pixels (graphics/voxeldraw.cpp).
	static BSurface VoxelSurface;
};

// The DirectDraw surface class (YRpp Surface.h; vtable 0x7E85D4, 38 slots,
// 0x24 bytes): an XSurface whose pixels belong to a DirectDraw surface
// (platform/ddraw.h). Every drawing slot first makes sure the surface is
// not lost: with neither GameOptionsClass::WindowedMode nor the focus
// flag set it does nothing (false); a lost surface is restored and, when
// it was locked, locked again at the same count (RestoreIfLost below).
// Its own slots: 0, 2 to 5, 7, 13 to 16, 19, 20, 23 to 25, 28, 29, 33
// and the two new ones 36 (DrawGradientLine) and 37 (CanBlit); slot 1 is
// a thunk to XSurface's, the others are XSurface's entries.
class DSurface : public XSurface
{
public:
	// An off-screen surface of `width` x `height`: the description asks
	// for system memory with `system`, or (when AllowDirect3D is set and
	// `video` is) an off-screen 3D-device surface, otherwise nothing more;
	// DirectDraw makes it, and its description gives the bytes per pixel
	// (bit count + 7 >> 3) and IsInVideoRam (caps bit 0x4000). A failed
	// creation leaves VideoSurfacePtr null; a failed allocation of the
	// description leaves it null too. Without a DirectDraw object
	// (Platform::DirectDraw null) it calls through null (FIX
	// DSurfaceNoDirectDraw in the body makes no surface then).
	DSurface(int width, int height, bool system, bool video);

	// (?) A surface still to be made: no DirectDraw surface, a zeroed
	// description of size 0x6C (unchecked allocation in the original).
	DSurface();

	// (?) A surface around an existing DirectDraw surface (an attached
	// back buffer): its description gives the size, the bytes per pixel
	// and IsInVideoRam; with a null surface there is no description.
	explicit DSurface(Platform::IDirectDrawSurface * surface);

	// (?) The primary surface, made from the DirectDraw object and
	// answered (a __fastcall static with `backBuffer` in ECX; null when
	// the creation fails). Named by behavior after its log lines. First
	// the hardware's capabilities (Video_Hardware_Caps, 0x4A4620):
	// Game::CanStretchBlit is bit 0x40; without bit 0x10
	// AllowSoftwareBlitFills is cleared. A new DSurface() asks for the
	// primary surface (DDSD_CAPS, DDSCAPS_PRIMARYSURFACE); with
	// `backBuffer` a flipping chain of one back buffer (FLIP, COMPLEX,
	// DDSD_BACKBUFFERCOUNT 1), whose attached back buffer
	// (GetAttachedSurface, DDSCAPS_BACKBUFFER) goes into `*backBuffer` as
	// a DSurface around it (left alone when that fails). A failed
	// CreateSurface is reported (Report_DirectDraw_Result with the success
	// box asked for), the surface deleted, null answered. Otherwise the
	// description is read again (a failure goes on with what it holds):
	// bytes per pixel, IsAllocated, IsInVideoRam, the size, and the
	// DirectDraw surface noted in Platform::PaletteSurface. A clipper is
	// made (into Platform::Clipper), set to the active window and, when
	// both work, given to the surface. The pixel format is copied to
	// Platform::PrimaryPixelFormat; at two bytes per pixel (slot 28) the
	// Drawing shifts are taken from its masks (left: the mask's trailing
	// zero bits, at most 16; right: how far the mask moved down by them
	// goes up until bit 7 is set, at most 8), Drawing::HalfbrightMask,
	// QuarterbrightMask and EighthbrightMask built from 0x7F, 0x3F and
	// 0x1F per component (moved right by its right shift and left by its
	// left one) and Drawing::ColorMode set (see drawing/drawing.h). The
	// log lines are dropped. Without a DirectDraw object it calls through
	// null (FIX PrimaryNoDirectDraw in the body deletes the new surface and
	// answers null then).
	static DSurface * Create_Primary(DSurface ** backBuffer);

	// Slot 0: drops the primary surface's clipper (IsAllocated set, a
	// DirectDraw surface and a clipper: SetClipper(null), Release, the
	// global cleared), frees the description and releases the DirectDraw
	// surface.
	~DSurface() override;

	// Slot 1: XSurface's (a thunk).
	bool CopyFromWhole(Surface * source, bool unknown1, bool unknown2) override;

	// Slot 2: CopyFrom (slot 3) with both surfaces' whole rectangles as
	// the clips.
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect,
		bool transparent, bool unknown2) override;

	// Slot 3: `fromRect` of `source` (within `fromClip`) to `toRect` (within
	// `toClip`). False when any of the four is empty. The software copy
	// (XSurface's CopyFromPart, called directly with the rectangles alone:
	// the clips are dropped, the last flag true) when the source is no
	// DSurface, is locked, the copy is `transparent`, the pixel sizes
	// differ, or `unknown2` asks for it (forced off for the primary
	// surface in a window) while either surface is not in video memory
	// and the two rectangles have the same size. Otherwise, once the
	// surface is not lost, a DirectDraw Blt (wait) of the clipped
	// rectangles: each clip cut to its surface's rectangle (an empty cut
	// is a zero rectangle), then Drawing::BlitClip; its answer.
	bool CopyFrom(RectangleStruct const * toClip, RectangleStruct const * toRect, Surface * source,
		RectangleStruct const * fromClip, RectangleStruct const * fromRect, bool transparent, bool unknown2) override;

	// Slot 4: fills `rect` (relative to `clip`) with `color`. False
	// without a DirectDraw surface or for an empty `rect`. With
	// AllowSoftwareBlitFills set (the name is YRpp's; the flag lets
	// DirectDraw fill), the surface not locked and DirectDraw ready to
	// blit, a colour-fill Blt of `rect` moved by `clip`'s corner, cut to
	// `clip` cut to the surface (false when nothing is left, after the
	// lost check); otherwise XSurface's fill (called directly).
	bool FillRectEx(RectangleStruct const & clip, RectangleStruct const & rect, unsigned color) override;

	// Slot 5: FillRectEx (called directly) with the whole surface as the
	// clip: unlike XSurface's, no corner quirk.
	bool FillRect(RectangleStruct const & rect, unsigned color) override;

	// Slot 7: darkens `clip` toward `color` by `opacity` percent (at most
	// 100) on a surface of two or more bytes per pixel.
	bool FillRectTrans(RectangleStruct const * clip, ColorStruct const * color, int opacity) override;

	// Slots 13, 14 and 16: lines through the view's depth buffer
	// (ZBuffer::Instance) on a 16-bit surface, the shared frame of
	// DrawBlendedLine_AZ below: `clip` cut to the surface (Drawing::
	// Intersect; nothing and false when both its width and height are 0),
	// the ends moved by its corner, swapped to run left to right with
	// their depths, clipped (Line_In_Bounds; false when off it) and an end
	// the clipping moved given its depth by the share of the line (the same
	// x87 sums); the surface locked at the left end (slot 23; false when
	// there is no ZBuffer, the lock left as it is, or when the lock fails);
	// a Bresenham walk along the longest of x, y and depth that visits that
	// many points (the far end not drawn), the depth one nearer (lower) per
	// row down. A point is drawn when its depth, as a word, is below the
	// ZBuffer's word. True after the Unlock.
	//
	// Slot 13: in `color` (16 bits) where the alpha buffer's word is not 0:
	// alpha 0x7F the colour as it is, any other alpha each component of
	// `color` (unpacked with the Drawing shifts) times alpha / 128, packed
	// back unmasked; `writeDepth` also stores the depth into the ZBuffer.
	bool DrawLineColor_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end, unsigned color,
		unsigned startZ, unsigned endZ, bool writeDepth) override;
	// Slot 14: brightens the pixels: each component c of the old pixel
	// becomes c + c * multiplier / 256 (arithmetic shift), at most 255 (no
	// floor); no alpha buffer; `writeDepth` as above.
	bool DrawMultiplyingLine_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end,
		unsigned multiplier, unsigned startZ, unsigned endZ, bool writeDepth) override;
	// Slot 15: a soft two-pixel line of `color` (the YRpp name says
	// subtractive; nothing is taken away). Its own frame: `clip` is cut to
	// the surface less a pixel all round; the alpha word is found with the
	// ABuffer's corner taken off x as well as y; the surface is unlocked on
	// every failure after the lock (no ZBuffer, a failed lock, a point
	// line). Each point writes two pixels, the second a row on (2 *
	// (pitch / 2), x the longer) or one to the right (y the longer), their
	// weights `near` and `far` (starting at 0x100 and 0, adding up to 0x100)
	// moved by the slope * 256 a point, a row (or column) step when `far`
	// passes 0x100. A point is drawn where its depth is below the ZBuffer's
	// word and the alpha word a is not 0: with T the falloff curve (257
	// entries, ((i / 128 - 1) cubed + 1) * 128, built on the first call), n
	// and f the weights times `intensity`, each channel whose flag (`red`,
	// `green`, `blue`) is set becomes (old * T[256 - n] + T[n] * colour) * a
	// >> 15 in the first pixel and with f in the second, at most 255;
	// `writeDepth` stores the depth. The depth steps one a point when it is
	// the longest of x, y and depth, else by its own Bresenham error. Quirks
	// kept: x the longer, the first pixel takes the second's old value and
	// the other way round; with the depth also the longest, the column moves
	// two a point while everything else moves one (every other column drawn,
	// half the rise). Without an ABuffer it faults, and a weight times
	// `intensity` outside 0..256 reads around the table (FIX
	// SubtractiveLineNoABuffer in the body answers false after the Unlock;
	// FIX SubtractiveFalloffBound clamps the weight to the table).
	bool DrawSubtractiveLine_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end,
		ColorStruct const * color, unsigned startZ, unsigned endZ, bool writeDepth, bool red, bool green, bool blue,
		float intensity) override;
	// Slot 16: adds `color` times `intensity` (each channel through the x87,
	// truncated; nothing and false when all three are below 8, before
	// anything else) times the alpha word / 128 to each old pixel through
	// Drawing::AddColorSpill (the overflow of a channel spread over the
	// others). The depth is not written, and the alpha word is not 0-tested
	// (alpha 0 repacks the old pixel). Quirk kept: the alpha pointer moves
	// with the rows only, never to the right.
	bool DrawRGBMultiplyingLine_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end,
		ColorStruct const * color, float intensity, unsigned startZ, unsigned endZ) override;

	// Slot 19: a dashed line from `start` to `end` in `color` (16 bits),
	// drawn only where the alpha buffer's word is set (`unknown` false) or
	// is 0 (`unknown` true), and only where `pattern[index]` is set: the
	// index starts at `offset` and moves by one a point, kept within 0..15
	// by one add or subtract of 16. The coordinates are not clipped (the
	// callers clip). A line given right to left is drawn left to right with
	// the index running down from (offset + its length) % 16 (C remainder;
	// the length is the larger of the x span and the y span plus one).
	// Answers the index after the last point (not normalized: -1 to 16 for
	// a normal offset), the offset as computed without a drawing when the
	// lock fails, 0 on a surface not of two bytes per pixel. The point
	// counts: a horizontal line both ends, a vertical one both ends, any
	// other one the longer span's count (the right or the far end not
	// drawn).
	int DrawDashedLine_(Point2D const * start, Point2D const * end, int color, bool const * pattern, int offset,
		bool unknown) override;

	// Slot 20: the same line without a pattern, clipped to the surface's
	// rectangle (Line_In_Bounds) after both ends are moved by its corner;
	// false on a surface not of two bytes per pixel, for a line off the
	// surface or when the lock fails; true otherwise.
	bool DrawLine_(Point2D const * start, Point2D const * end, int color, bool unknown) override;

	// Slot 23: the address of pixel (x, y). Null with neither the window
	// mode nor the focus flag, when a lost surface cannot be restored, for
	// a negative x or y, or when the first lock fails. The first lock
	// (count 0) locks the DirectDraw surface (wait), keeps its description
	// and takes the pixel pointer, bytes per pixel and IsInVideoRam from
	// it; every lock counts. Without a DirectDraw surface the first lock
	// calls through null (FIX DSurfaceLockNoSurface in the body answers
	// null then).
	void * Lock(int x, int y) override;

	// Slot 24: after the lost check (only with the window mode or the
	// focus flag and a DirectDraw surface), takes one lock off; the last
	// one unlocks the DirectDraw surface and forgets the pointer. False
	// when nothing was locked.
	bool Unlock() override;

	// (?) 0x4BACF0: a GDI device context for the DirectDraw surface: null
	// while the surface is locked (IsLocked, slot 27) or when the surface
	// gives none (its GetDC, +0x44, failing); otherwise the context, and
	// the lock count goes up by one. The DirectDraw surface is not checked.
	// Nothing calls it. Named by behavior.
	void * GetDC();

	// (?) 0x4BAD30: `dc` handed back to the DirectDraw surface (ReleaseDC,
	// +0x68); when it takes it and a lock is counted, the count goes down
	// by one. Always true. Nothing calls it. Named by behavior.
	bool ReleaseDC(void * dc);

	// Slot 25: whether the surface can be locked now: true while it is
	// locked; otherwise a lock without waiting is tried and given back.
	bool CanLock(unsigned unknown1 = 0, unsigned unknown2 = 0) override;

	// Slots 28 and 29: the bytes per pixel (+0x10) and the pitch of the
	// description (+0x10 of it).
	int GetBytesPerPixel() const override;
	int GetPitch() const override;

	// Slot 33: yes.
	bool IsDSurface() const override;

	// Slot 36 (+0x90, YRpp's name): a line from `start` to `end` whose
	// colour runs between `startColor` and `endColor`: each point is
	// ColorStruct::Blend of the two at `*amount` (0x661020), packed with the
	// Drawing shifts into 16 bits, then `*amount` moves by `*step` (an x87
	// sum stored as a float) and bounces: a sum below 0 while `*step` is
	// negative makes it 0, one above 1 while `*step` is positive makes it
	// 1, and either turns `*step` round. Both are pointers the line
	// updates (YRpp declares a float and an int). The ends are moved by
	// the corner of `clip` cut to the surface (Drawing::Intersect) and
	// clipped to that overlap (Line_In_Bounds); every walk visits both ends
	// (a horizontal one dx + 1 points, a vertical one |dy| + 1, any other
	// one the longer span plus one). False for a line off the overlap, a
	// surface not of two bytes per pixel or a failed lock; true after the
	// Unlock.
	virtual bool DrawGradientLine(RectangleStruct const * clip, Point2D const * start, Point2D const * end,
		ColorStruct const * startColor, ColorStruct const * endColor, float * step, float * amount);

	// Slot 37 (+0x94, YRpp's name): whether DirectDraw can blit to the
	// surface now (GetBltStatus(DDGBS_CANBLT) is DD_OK).
	virtual bool CanBlit();

	// (?) Whether the DirectDraw surface is lost (false without one).
	bool IsSurfaceLost() const;

	// (?) The check every drawing slot starts with: false with neither
	// the window mode nor the focus flag; true without a DirectDraw
	// surface or when it is not lost; a lost one is restored (false when
	// Restore fails or it is still lost) and, when it was locked, locked
	// again: the count is set to 0, Lock(0, 0) and Unlock() run through
	// the slots with the count raised by one between them, and the count
	// is put back.
	bool RestoreIfLost();

	void * Buffer = nullptr;                                     // +0x14  the locked pixels
	bool IsAllocated = false;                                    // +0x18  YRpp's name: the primary surface (it holds the clipper)
	bool IsInVideoRam = false;                                   // +0x19
	Platform::IDirectDrawSurface * VideoSurfacePtr = nullptr;    // +0x1C
	Platform::DDSurfaceDesc * VideoSurfaceDescription = nullptr; // +0x20

	// YRpp Unsorted::bAllowDirect3D: off-screen surfaces may be 3D-device
	// surfaces in video memory. Zero until the display code sets it.
	static bool AllowDirect3D; // 0x8A0DEF

	// YRpp Drawing::AllowSoftwareBlitFills: FillRectEx may let DirectDraw
	// fill (the executable's data has it set; Create_Primary clears it
	// when the hardware cannot fill).
	static bool AllowSoftwareBlitFills; // 0x8205D4

	// Stand-ins, MERGE: YRpp GameOptionsClass::WindowedMode (0x89F978)
	// and Unsorted::IsFocused (0xA8ED80, the game window has the focus)
	// belong to the game options and the shared globals; declared here
	// until their owners declare them. Zero until the display code sets
	// them.
	static bool WindowedMode; // 0x89F978
	static bool IsFocused;    // 0xA8ED80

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

	// YRpp: DSurface::Hidden, an off-screen surface; the main-menu
	// animations restore their old place on it from Alternate. Null until
	// the display code makes it.
	static Surface * Hidden; // 0x88730C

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

namespace Drawing {

// The display mode's size in pixels (YRpp Drawing::RenderWidth /
// RenderHeight): stored by the mode switch 0x4A42F0 (width from EDX,
// height from the stack), zeroed by 0x4A44F0; the dialog code asks
// whether the width is 640 or above 799. No initializer: zero until the
// display code stores them. MERGE: declared here by the surface pass of
// wave 13a for the foundation pass; their home is drawing/drawing.h.
extern int RenderWidth;  // 0x8A00A4
extern int RenderHeight; // 0x8A00A8

// (?) The six shift globals of drawing/drawing.h as functions (each
// `mov eax, [global]; ret`). Named by behavior; the drawing code's own
// home for them is drawing/drawing.h (MERGE).
int GetRedShiftLeft();    // 0x8A0DD0
int GetRedShiftRight();   // 0x8A0DD4
int GetGreenShiftLeft();  // 0x8A0DE0
int GetGreenShiftRight(); // 0x8A0DE4
int GetBlueShiftLeft();   // 0x8A0DD8
int GetBlueShiftRight();  // 0x8A0DDC

// (?) `color` brightened by `red`, `green` and `blue` and packed with the
// Drawing shifts (unmasked, arithmetic right shifts): each channel that
// reaches 255 adds what it has over 255 to a spill, halved when only one
// channel spills; with one or two spilling channels the spill is added to
// each channel still below 255; then every channel is held to at most 255
// (no floor). A __fastcall (color in ECX, red in EDX) in the original.
// Named by behavior.
unsigned AddColorSpill(ColorStruct const * color, int red, int green, int blue);

} // namespace Drawing
