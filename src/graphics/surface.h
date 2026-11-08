#pragma once

// The drawing-surface interface (YRpp Surface.h). Only the virtuals the
// converted code calls are declared: the deleting destructor at slot 0,
// which ZBuffer::ReleaseSurface calls, and Lock (slot 0x5C of the real
// vtable) and Unlock (slot 0x60), which ZBuffer::GetBuffer pairs. The full
// class is a later conversion from 0x7B8000-0x7BE000; FillRect (slot 0x14)
// waits for it.
class Surface
{
public:
	virtual ~Surface() = default;  // +0x00

	// A pointer to pixel (x, y); must be paired with Unlock().
	virtual void * Lock(int x, int y) = 0;
	virtual bool Unlock() = 0;
};
