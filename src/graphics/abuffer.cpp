#include "graphics/abuffer.h"

#include "graphics/surface.h"
#include "runtime/fixes.h"

#include <cstdint>
#include <new>

// 0x87E8A4
ABuffer * ABuffer::Instance = nullptr;

// gamemd 0x4114B0 ABuffer::GetBuffer(int, int)
void * ABuffer::GetBuffer(int x, int y)
{
	// Locked only to learn the address; the pointer is used after Unlock().
	char * const pixel = static_cast<char *>(this->Surface->Lock(x, y));
	this->Surface->Unlock();
	char * word = pixel + BufferPosition;
	// Unsigned address compare in the original.
	if (reinterpret_cast<std::uintptr_t>(word) >= reinterpret_cast<std::uintptr_t>(BufferTail)) {
		word -= BufferSize;
	}
	return word;
}

// gamemd 0x410E50 ABuffer::ReleaseSurface()
void ABuffer::ReleaseSurface()
{
	if (this->Surface != nullptr) {
		delete this->Surface; // the deleting destructor, vtable +0x00
	}
	this->Surface = nullptr;
}

// gamemd 0x410E70 ABuffer::Blitter(unsigned short*, int, unsigned short)
void ABuffer::Blitter(unsigned short * dest, int count, unsigned value)
{
	// A negative count would run the original's fill loop over all of
	// memory; nothing is written here.
	if (count < 0) {
		return;
	}
	// A word first when the address is not dword-aligned.
	if ((reinterpret_cast<std::uintptr_t>(dest) & 2) != 0 && count != 0) {
		*dest++ = static_cast<unsigned short>(value);
		--count;
	}
	unsigned short * tail = nullptr;
	int const pairs = count >> 1;
	if (pairs != 0) {
		// Two words at a time (a dword of value * 0x10000 + value).
		for (int i = 0; i < pairs * 2; ++i) {
			dest[i] = static_cast<unsigned short>(value);
		}
		tail = dest + pairs * 2;
	}
	// Quirk: the odd word at the end is written only when a dword pair was
	// (the pointer it goes through stays null otherwise).
	if ((count & 1) != 0 && tail != nullptr) {
		*tail = static_cast<unsigned short>(value);
	}
}

// gamemd 0x410ED0 ABuffer::BlitAt(int, int, COLORREF)
void ABuffer::BlitAt(int x, int y, unsigned color)
{
	unsigned const word = color & 0xFFFF;
	// The column the ring starts in, before anything moves.
	int const column = (BufferPosition / 2) % Width;
	if ((x < 0 ? -x : x) > Width || (y < 0 ? -y : y) > Height) {
		RectangleStruct const all{0, 0, Width, Height};
		this->Surface->FillRect(all, word);
		MaxValue = 0x8000;
		return;
	}
	char * const head = static_cast<char *>(BufferHead);
	int const size = Width * Height * 2;
	if (x != 0) {
		// The start moves x words, kept inside the ring. (The original
		// compares addresses; here the offsets, which is the same thing.)
		int position = BufferPosition + x * 2;
		if (position < 0) {
			position += BufferSize;
		}
		if (position >= static_cast<char *>(BufferTail) - head) {
			position -= BufferSize;
		}
		BufferPosition = position;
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
	int const before = BufferPosition;
	MaxValue -= y;
	int const row = before / 2 / Width + y;
	int position = before + Width * y * 2;
	if (position < 0) {
		position += BufferSize;
	}
	if (position >= static_cast<char *>(BufferTail) - head) {
		position -= BufferSize;
	}
	BufferPosition = position;
	// The rows that came into view: the words between the old start and
	// the new one, around the ring's end where they cross it.
	if (y < 0) {
		if (row < 0) {
			Blitter(reinterpret_cast<unsigned short *>(head), before / 2, word);
			Blitter(reinterpret_cast<unsigned short *>(head + position), (size - position) / 2, word);
		} else {
			Blitter(reinterpret_cast<unsigned short *>(head + position), (before - position) / 2, word);
		}
	} else if (row < Height) {
		Blitter(reinterpret_cast<unsigned short *>(head + before), (position - before) / 2, word);
	} else {
		Blitter(reinterpret_cast<unsigned short *>(head + before), (size - before) / 2, word);
		Blitter(reinterpret_cast<unsigned short *>(head), position / 2, word);
	}
}

// gamemd 0x4112D0 ABuffer::Fill(unsigned short)
bool ABuffer::Fill(unsigned short value)
{
	RectangleStruct const rect{0, 0, Width, Height};
	return this->Surface->FillRect(rect, value);
}

// gamemd 0x411310 ABuffer::FillRect(unsigned short, RectangleStruct)
bool ABuffer::FillRect(unsigned short value, RectangleStruct rect)
{
	// The rectangle is passed on by its address on the stack.
	return this->Surface->FillRect(rect, value);
}

// gamemd 0x411330 ABuffer::BlitRect(RectangleStruct)
void ABuffer::BlitRect(RectangleStruct rect)
{
	char * const pixel = static_cast<char *>(this->Surface->Lock(rect.X, rect.Y));
	this->Surface->Unlock();
	char * line = pixel + BufferPosition;
	char * const tail = static_cast<char *>(BufferTail);
	if (line >= tail) {
		line -= BufferSize;
	}
	for (int rows = rect.Height; rows > 0; --rows) {
		if (line + rect.Width * 2 < tail) {
			Blitter(reinterpret_cast<unsigned short *>(line), rect.Width, 0x7F);
		} else {
			// The line runs to the ring's end and goes on at its start.
			// (A line ending exactly at the end takes this path too, with
			// nothing left for the start.)
			int const first = static_cast<int>(static_cast<unsigned>(tail - line) >> 1);
			Blitter(reinterpret_cast<unsigned short *>(line), first, 0x7F);
			Blitter(static_cast<unsigned short *>(BufferHead), rect.Width - first, 0x7F);
		}
		line += Width * 2;
		if (line >= tail) {
			line -= BufferSize;
		}
	}
}

// gamemd 0x410CE0 ABuffer::ABuffer(RectangleStruct)
ABuffer::ABuffer(RectangleStruct bounds)
{
	Height = bounds.Height;
	Bounds = bounds;
	Width = bounds.Width;
	BufferSize = bounds.Height * bounds.Width * 2;
	// BSurface's constructor, inline in the original, after operator new;
	// a failed allocation (null) is filled through below (a fault).
	Surface = new (std::nothrow) BSurface(Width, Height);
	if constexpr (Fixes::Enabled) {
		// FIX ABufferSurfaceNoMemory: the executable fills, locks and
		// unlocks the null answer of a failed surface allocation (a
		// fault); this leaves the buffer without a surface.
		if (Surface == nullptr) {
			return;
		}
	}
	RectangleStruct const whole(0, 0, Width, Height);
	Surface->FillRect(whole, 0x7F); // slot 5
	BufferHead = Surface->Lock(0, 0); // slot 23
	BufferPosition = 0;
	MaxValue = 0x8000;
	BufferTail = static_cast<char *>(BufferHead) + Height * Width * 2;
	Surface->Unlock(); // slot 24
}

// gamemd 0x410DC0 ABuffer::BlitTo(Surface*, int, int, int, int)
void ABuffer::BlitTo(class Surface * target, int x, int y, int width, int height)
{
	unsigned short * dest = static_cast<unsigned short *>(target->Lock(x, y)); // slot 23
	unsigned short * source = reinterpret_cast<unsigned short *>(static_cast<char *>(BufferHead) + BufferPosition);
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
