#pragma once

// The drawing-surface interface. Only the two virtuals ZBuffer::GetBuffer
// calls are declared (Lock is slot 0x5C and Unlock slot 0x60 of the real
// vtable); the full class is a later conversion from 0x7B8000-0x7BE000.
class Surface
{
public:
	virtual ~Surface() = default;

	// A pointer to pixel (x, y); must be paired with Unlock().
	virtual void * Lock(int x, int y) = 0;
	virtual bool Unlock() = 0;
};
