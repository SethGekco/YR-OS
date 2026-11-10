#include "graphics/zbuffer.h"

#include "graphics/surface.h"

// 0x887644
ZBuffer * ZBuffer::Instance = nullptr;

// gamemd 0x7BC970 ZBuffer::ZBuffer(RectangleStruct)
ZBuffer::ZBuffer(RectangleStruct bounds)
{
	Height = bounds.Height;
	Bounds = bounds;
	Width = bounds.Width;
	BufferSize = bounds.Height * bounds.Width * 2;
	// BSurface's constructor, inline in the original.
	this->Surface = new BSurface(Width, Height);
	RectangleStruct const whole(0, 0, Width, Height);
	this->Surface->FillRect(whole, 0xFFFF); // slot 5
	BufferHead = this->Surface->Lock(0, 0); // slot 23
	BufferOffset = 0;
	Unknown24 = 0x8000;
	BufferTail = static_cast<char *>(BufferHead) + Height * Width * 2;
	this->Surface->Unlock(); // slot 24
}

// gamemd 0x7BCA50 ZBuffer::BlitTo(Surface*, int, int, int, int)
void ZBuffer::BlitTo(class Surface * target, int x, int y, int width, int height)
{
	unsigned short * dest = static_cast<unsigned short *>(target->Lock(x, y)); // slot 23
	unsigned short * source = reinterpret_cast<unsigned short *>(static_cast<char *>(BufferHead) + BufferOffset);
	// The words left of a target row after `width` of them.
	int const skip = target->GetPitch() / 2 - width; // slot 29
	if (dest != nullptr && height > 0) {
		for (int row = height; row != 0; --row) {
			for (int column = width; column > 0; --column) {
				*dest++ = *source++;
				source = AdjustPointer(source);
			}
			dest += skip;
		}
	}
	target->Unlock(); // slot 24
}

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

// gamemd 0x7BCF50 ZBuffer::Fill(unsigned short)
void ZBuffer::Fill(unsigned short value)
{
	// The whole surface: a rectangle from the origin of the buffer's width
	// and height, filled through the surface's vtable (slot 5).
	RectangleStruct rect{0, 0, Width, Height};
	this->Surface->FillRect(rect, value);
}

// gamemd 0x7BCF90 ZBuffer::FillRect(unsigned short, RectangleStruct)
void ZBuffer::FillRect(unsigned short value, RectangleStruct rect)
{
	// The rectangle is passed on by its address on the stack.
	this->Surface->FillRect(rect, value);
}
