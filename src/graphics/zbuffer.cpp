#include "graphics/zbuffer.h"

#include "graphics/surface.h"

// gamemd 0x7BD130 ZBuffer::GetBuffer(int x, int y)
void * ZBuffer::GetBuffer(int x, int y)
{
	// Locked only to learn the address; the pointer is used after Unlock().
	char * pixel = static_cast<char *>(this->Surface->Lock(x, y));
	this->Surface->Unlock();
	char * depth = pixel + BufferOffset;
	// Unsigned address compare in the original.
	if (reinterpret_cast<unsigned long>(depth) >= reinterpret_cast<unsigned long>(BufferTail)) {
		depth -= BufferSize;
	}
	return depth;
}

// gamemd 0x7BCAE0 ZBuffer::ReleaseSurface()
void ZBuffer::ReleaseSurface()
{
	if (this->Surface != nullptr) {
		delete this->Surface;  // the deleting destructor, vtable +0x00
	}
}

// gamemd 0x7BCAF0 ZBuffer::Blitter(unsigned short*, int, unsigned short)
void ZBuffer::Blitter(unsigned short * dest, unsigned count, unsigned value)
{
	// A word first when the address is not dword-aligned.
	if ((reinterpret_cast<unsigned long>(dest) & 2) != 0 && count != 0) {
		*dest++ = static_cast<unsigned short>(value);
		--count;
	}
	unsigned short * tail = nullptr;
	unsigned const pairs = static_cast<unsigned>(static_cast<int>(count) >> 1);
	if (pairs != 0) {
		unsigned const pair = value * 0x10000 + (value & 0xFFFF);
		unsigned * cursor = reinterpret_cast<unsigned *>(dest);
		for (unsigned i = 0; i < pairs; ++i) {
			*cursor++ = pair;
		}
		tail = dest + pairs * 2;
	}
	// Quirk: the odd word at the end is written only when a dword pair was
	// (the pointer it goes through stays null otherwise).
	if ((count & 1) != 0 && tail != nullptr) {
		*tail = static_cast<unsigned short>(value);
	}
}
