#pragma once

#include "core/basicstructures.h"

#include <cstdint>

class Surface;

// The alpha buffer the shape and voxel drawers shade through: a 16-bit
// surface the size of the view, addressed as a ring, so that scrolling the
// view moves the ring's start and not the words. The twin of ZBuffer (the
// depth buffer, 0x7BC970 on). Names from YRpp's Drawing.h; the constructor
// (0x410CE0, which makes a BSurface) and BlitTo (0x410DC0, which asks the
// target surface's pitch) are not converted yet: BSurface and
// Surface::GetPitch, which they waited for, are in graphics/surface.h.
class ABuffer
{
public:
	// The word of view pixel (x, y): the surface's pixel address plus
	// BufferPosition, wrapped back by BufferSize when it runs past
	// BufferTail.
	void * GetBuffer(int x, int y);

	// Deletes the surface (through its deleting destructor) when there is
	// one, and forgets it.
	void ReleaseSurface();

	// Fills the whole surface / `rect` with `value`, through the surface's
	// FillRect slot; the surface's answer.
	bool Fill(unsigned short value);
	bool FillRect(unsigned short value, RectangleStruct rect);

	// Writes `count` copies of `value` at `dest`: a leading word to align
	// to a dword, then dword pairs, then a trailing word. Quirk: the
	// trailing word is written only when a dword pair was, so a run of one
	// word at a dword-aligned address (or of two at an unaligned one) loses
	// its last word.
	static void Blitter(unsigned short * dest, int count, unsigned value);

	// Scrolls the view by (x, y) pixels: the ring's start moves x words and
	// y rows, the columns that come into view are filled with `color`
	// through the surface (whole surface columns, from the ring's old start
	// column) and the rows that come into view are written directly (see
	// Blitter). A step longer than the view in either direction fills the
	// whole surface and resets MaxValue; any other one lowers MaxValue by y.
	void BlitAt(int x, int y, unsigned color);

	// Sets the words of a view rectangle to 0x7F, row by row, each row
	// wrapping from BufferTail to BufferHead where it must (see Blitter for
	// the words a short run loses).
	void BlitRect(RectangleStruct rect);

	// A pointer into the ring after it was advanced: back by BufferSize
	// bytes once it reaches BufferTail (an unsigned compare of addresses).
	// Inline in every blitter that walks the buffer (graphics/
	// xlatblitters.h); the name is YRpp's.
	unsigned short * AdjustPointer(unsigned short * word) const
	{
		if (reinterpret_cast<std::uintptr_t>(word) >= reinterpret_cast<std::uintptr_t>(BufferTail)) {
			word = reinterpret_cast<unsigned short *>(reinterpret_cast<char *>(word) - BufferSize);
		}
		return word;
	}

	// The one alpha buffer the blitters read (0x87E8A4); null until the
	// constructor is converted, tests point it at their own.
	static ABuffer * Instance;

	RectangleStruct Bounds;  // +0x00
	int BufferPosition;      // +0x10  the ring's start, in bytes from BufferHead
	class Surface * Surface; // +0x14  a BSurface in YRpp (member named as in YRpp)
	void * BufferHead;       // +0x18
	void * BufferTail;       // +0x1C
	int BufferSize;          // +0x20  bytes: Width * Height * 2
	int MaxValue;            // +0x24  0x8000 after a full fill, less the rows scrolled since
	int Width;               // +0x28
	int Height;              // +0x2C
};
