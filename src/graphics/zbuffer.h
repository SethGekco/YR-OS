#pragma once

#include "core/basicstructures.h"

class Surface;

// The depth buffer the voxel and shape drawers test against: a 16-bit
// surface the size of the view, addressed as a ring. Names from YRpp's
// ZBuffer.h; only the members the converted functions touch are declared.
// Converted from gamemd 0x7BD130 / 0x7BCAE0 / 0x7BCAF0.
class ZBuffer
{
public:
	// The depth word of view pixel (x, y): the surface's pixel address plus
	// BufferOffset, wrapped back by BufferSize when it runs past BufferTail.
	void * GetBuffer(int x, int y);

	// Deletes the surface (through its deleting destructor) when there is
	// one; the pointer is left dangling, as in the original.
	void ReleaseSurface();

	// Fill (0x7BCF50) and FillRect (0x7BCF90) wait for Surface's FillRect
	// slot (+0x14), which the Surface-deriving tests of another range do
	// not provide yet.

	// Writes `count` copies of `value` at `dest`: a leading word to align
	// to a dword, then dword pairs, then a trailing word. (The trailing
	// word is skipped when no dword pair was written and the leading word
	// did not run: quirk kept.)
	static void Blitter(unsigned short * dest, unsigned count, unsigned value);

	RectangleStruct Bounds;  // +0x00
	int BufferOffset;        // +0x10
	class Surface * Surface; // +0x14 a BSurface in YRpp (member named as in YRpp)
	void * BufferHead;       // +0x18
	void * BufferTail;       // +0x1C
	int BufferSize;          // +0x20
};
