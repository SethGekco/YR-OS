#pragma once

#include "core/basicstructures.h"

#include <cstdint>

class Surface;

// The depth buffer the voxel and shape drawers test against: a 16-bit
// surface the size of the view, addressed as a ring. Names from YRpp's
// ZBuffer.h; only the members the converted functions touch are declared.
// Converted from gamemd 0x7BD130 / 0x7BCAE0 / 0x7BCAF0.
class ZBuffer
{
public:
	// The buffer of a view of `bounds`: a new BSurface of the rectangle's
	// width and height, filled with 0xFFFF (the farthest depth) through
	// the surface's FillRect slot, the ring starting at its first word
	// (BufferOffset 0) and the word at +0x24 0x8000. The surface is locked
	// for its address and unlocked again. (A failed surface allocation is
	// filled through, a fault; FIX ZBufferSurfaceNoMemory leaves the
	// buffer without a surface.)
	explicit ZBuffer(RectangleStruct bounds);

	// The tests' own buffers (`ZBuffer buffer{}` is all zero).
	ZBuffer() = default;

	// Copies the view's first `width` by `height` words out of the ring
	// to pixel (x, y) of `target`, row after row from the ring's start:
	// the ring is read as one run of words (wrapping at BufferTail), so a
	// `width` narrower than the view does not skip the rest of each view
	// row. The target advances by its pitch (in words, halved toward
	// zero). The target is locked for the copy and unlocked after; a
	// target that cannot be locked (null from Lock) gets nothing. The
	// same code as ABuffer's (0x410DC0).
	void BlitTo(class Surface * target, int x, int y, int width, int height);

	// The depth word of view pixel (x, y): the surface's pixel address plus
	// BufferOffset, wrapped back by BufferSize when it runs past BufferTail.
	void * GetBuffer(int x, int y);

	// Deletes the surface (through its deleting destructor) when there is
	// one; the pointer is left dangling, as in the original.
	void ReleaseSurface();

	// Fills the whole surface / `rect` with the depth word `value`, through
	// the surface's FillRect slot.
	void Fill(unsigned short value);
	void FillRect(unsigned short value, RectangleStruct rect);

	// Scrolls the view by (x, y) pixels: the ring's start (BufferOffset)
	// moves x words and y rows; the columns that come into view are
	// filled with the low word of `color` through the surface (whole
	// surface columns, from the ring's old start column) and the rows
	// that come into view are written directly (Blitter). A step longer
	// than the view in either direction fills the whole surface and puts
	// Unknown24 back to 0x8000; any other one lowers Unknown24 by y. The
	// same code as ABuffer::BlitAt (0x410ED0), instruction for
	// instruction.
	void BlitAt(int x, int y, unsigned color);

	// Sets the words of a view rectangle to 0xFFFF (the farthest depth),
	// row by row, each row wrapping from BufferTail to BufferHead where it
	// must (see Blitter for the words a short run loses). The rectangle's
	// corner is found through the surface (Lock, then Unlock at once).
	// ABuffer::BlitRect's code with 0xFFFF for 0x7F, the fills inlined.
	void BlitRect(RectangleStruct rect);

	// Writes `count` copies of `value` at `dest`: a leading word to align
	// to a dword, then dword pairs, then a trailing word. (The trailing
	// word is skipped when no dword pair was written and the leading word
	// did not run: quirk kept.)
	static void Blitter(unsigned short * dest, unsigned count, unsigned value);

	// A pointer into the ring after it was advanced: back by BufferSize
	// bytes once it reaches BufferTail (an unsigned compare of addresses).
	// Inline in every blitter that walks the depth buffer (the ...ZRead
	// classes, 0x492A10 on: cmp [Instance+0x1C] / sub [Instance+0x20]); the
	// name is YRpp's.
	unsigned short * AdjustPointer(unsigned short * word) const
	{
		if (reinterpret_cast<std::uintptr_t>(word) >= reinterpret_cast<std::uintptr_t>(BufferTail)) {
			word = reinterpret_cast<unsigned short *>(reinterpret_cast<char *>(word) - BufferSize);
		}
		return word;
	}

	// The one depth buffer the blitters read (0x887644); null until the
	// code that builds the view's buffers is converted, tests point it at
	// their own.
	static ZBuffer * Instance;

	RectangleStruct Bounds;  // +0x00
	int BufferOffset;        // +0x10
	class Surface * Surface; // +0x14 a BSurface in YRpp (member named as in YRpp)
	void * BufferHead;       // +0x18
	void * BufferTail;       // +0x1C
	int BufferSize;          // +0x20
	int Unknown24;           // +0x24  (?) the constructor sets it to 0x8000 (ABuffer's MaxValue is at the same place)
	int Width;               // +0x28  the surface's width, from the constructor's rectangle
	int Height;              // +0x2C  and its height
};
