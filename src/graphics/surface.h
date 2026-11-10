#pragma once

#include "core/basicstructures.h"
#include "runtime/buffer.h"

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
// its drawing slots 1 to 22 (0x7BA5E0 to 0x7BBCF0) the three fills (4, 5
// and 6) are converted, and its two own slots 34 and 35 (PutPixelClip,
// GetPixelClip); the others are not declared, a call to one answers
// Surface's meanwhile (MERGE).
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
};
