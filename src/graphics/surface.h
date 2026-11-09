#pragma once

#include "core/basicstructures.h"

// The drawing-surface interface (YRpp Surface.h). Only the virtuals the
// converted code calls are declared: the deleting destructor at slot 0,
// which ZBuffer::ReleaseSurface calls, FillRect (slot 5, +0x14), which
// ZBuffer::Fill and FillRect call, and Lock (slot 0x5C of the real vtable)
// and Unlock (slot 0x60), which ZBuffer::GetBuffer pairs, and GetWidth
// (+0x7C) and GetHeight (+0x80), which RadarClass::RefreshCrd asks. The
// declared order is not the vtable's. The full class is a later conversion from
// 0x7B8000-0x7BE000.
class Surface
{
public:
	virtual ~Surface() = default;  // +0x00

	// Fills `rect` with `color`. A default that fills nothing, so the
	// test doubles of the other graphics code compile; the real surfaces
	// (XSurface's 0x7BB020) override it.
	virtual bool FillRect(RectangleStruct const & rect, unsigned color)
	{
		(void)rect;
		(void)color;
		return false;
	}

	// A pointer to pixel (x, y); must be paired with Unlock().
	virtual void * Lock(int x, int y) = 0;
	virtual bool Unlock() = 0;

	// The surface's size in pixels (+0x7C, +0x80). Defaults of 0, so the
	// test doubles of the other graphics code compile; the real surfaces
	// (XSurface's 0x411540 / 0x411550, in the lower range) override them.
	virtual int GetWidth() const { return 0; }
	virtual int GetHeight() const { return 0; }
};
