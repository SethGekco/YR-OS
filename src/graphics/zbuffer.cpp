#include "graphics/zbuffer.h"

#include "graphics/surface.h"
#include "runtime/fixes.h"

#include <new>

// 0x887644
ZBuffer * ZBuffer::Instance = nullptr;

// gamemd 0x7BC970 ZBuffer::ZBuffer(RectangleStruct)
ZBuffer::ZBuffer(RectangleStruct bounds)
{
	Height = bounds.Height;
	Bounds = bounds;
	Width = bounds.Width;
	BufferSize = bounds.Height * bounds.Width * 2;
	// BSurface's constructor, inline in the original, after operator new;
	// a failed allocation (null) is filled through below (a fault).
	this->Surface = new (std::nothrow) BSurface(Width, Height);
	if constexpr (Fixes::Enabled) {
		// FIX ZBufferSurfaceNoMemory: the executable fills, locks and
		// unlocks the null answer of a failed surface allocation (a
		// fault); this leaves the buffer without a surface.
		if (this->Surface == nullptr) {
			return;
		}
	}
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

// gamemd 0x7BCB50 ZBuffer::BlitAt(int, int, COLORREF)
void ZBuffer::BlitAt(int x, int y, unsigned color)
{
	unsigned const word = color & 0xFFFF;
	// The column the ring starts in, before anything moves (signed
	// halving and remainder).
	int const column = (BufferOffset / 2) % Width; // +0x10, +0x28
	if ((x < 0 ? -x : x) > Width || (y < 0 ? -y : y) > Height) { // +0x2C
		RectangleStruct const all{0, 0, Width, Height};
		this->Surface->FillRect(all, word); // slot 5
		Unknown24 = 0x8000;
		return;
	}
	char * const head = static_cast<char *>(BufferHead); // +0x18
	int const size = Width * Height * 2;
	if (x != 0) {
		// The start moves x words, kept inside the ring (the original
		// compares the addresses; the offsets here, the same thing).
		int position = BufferOffset + x * 2;
		if (position < 0) {
			position += BufferSize; // +0x20
		}
		if (position >= static_cast<char *>(BufferTail) - head) { // +0x1C
			position -= BufferSize;
		}
		BufferOffset = position;
		// The columns that came into view, as surface columns.
		int const end = column + x;
		if (x < 0) {
			if (end < 0) {
				RectangleStruct const left{0, 0, column, Height};
				this->Surface->FillRect(left, word);
				RectangleStruct const right{end + Width, 0, Width - (end + Width), Height};
				this->Surface->FillRect(right, word);
			} else {
				RectangleStruct const rect{end, 0, -x, Height};
				this->Surface->FillRect(rect, word);
			}
		} else if (end >= Width) {
			RectangleStruct const right{column, 0, Width - column, Height};
			this->Surface->FillRect(right, word);
			RectangleStruct const left{0, 0, end - Width, Height};
			this->Surface->FillRect(left, word);
		} else {
			RectangleStruct const rect{column, 0, x, Height};
			this->Surface->FillRect(rect, word);
		}
	}
	if (y == 0) {
		return;
	}
	int const before = BufferOffset;
	Unknown24 -= y; // +0x24
	int const row = before / 2 / Width + y;
	int position = before + Width * y * 2;
	if (position < 0) {
		position += BufferSize;
	}
	if (position >= static_cast<char *>(BufferTail) - head) {
		position -= BufferSize;
	}
	BufferOffset = position;
	// The rows that came into view: the words between the old start and
	// the new one, around the ring's end where they cross it (0x7BCAF0).
	if (y < 0) {
		if (row < 0) {
			Blitter(reinterpret_cast<unsigned short *>(head), static_cast<unsigned>(before / 2), word);
			Blitter(reinterpret_cast<unsigned short *>(head + position), static_cast<unsigned>((size - position) / 2), word);
		} else {
			Blitter(reinterpret_cast<unsigned short *>(head + position), static_cast<unsigned>((before - position) / 2), word);
		}
	} else if (row < Height) {
		Blitter(reinterpret_cast<unsigned short *>(head + before), static_cast<unsigned>((position - before) / 2), word);
	} else {
		Blitter(reinterpret_cast<unsigned short *>(head + before), static_cast<unsigned>((size - before) / 2), word);
		Blitter(reinterpret_cast<unsigned short *>(head), static_cast<unsigned>(position / 2), word);
	}
}

// gamemd 0x7BCFB0 ZBuffer::BlitRect(RectangleStruct)
void ZBuffer::BlitRect(RectangleStruct rect)
{
	char * const pixel = static_cast<char *>(this->Surface->Lock(rect.X, rect.Y)); // slot 23
	this->Surface->Unlock(); // slot 24
	char * line = pixel + BufferOffset;
	char * const tail = static_cast<char *>(BufferTail);
	if (line >= tail) {
		line -= BufferSize;
	}
	// A negative width would run the inlined fill over all of memory in
	// the original; nothing is written here.
	if (rect.Width < 0) {
		return;
	}
	for (int rows = rect.Height; rows > 0; --rows) {
		if (line + rect.Width * 2 < tail) {
			Blitter(reinterpret_cast<unsigned short *>(line), static_cast<unsigned>(rect.Width), 0xFFFF);
		} else {
			// The line runs to the ring's end and goes on at its start
			// (a line ending exactly at the end takes this path too, with
			// nothing left for the start).
			unsigned const first = static_cast<unsigned>(tail - line) >> 1;
			Blitter(reinterpret_cast<unsigned short *>(line), first, 0xFFFF);
			Blitter(static_cast<unsigned short *>(BufferHead), static_cast<unsigned>(rect.Width) - first, 0xFFFF);
		}
		line += Width * 2;
		if (line >= tail) {
			line -= BufferSize;
		}
	}
}
