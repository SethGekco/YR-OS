#pragma once

#include "core/basicstructures.h"

class Surface;

// The depth buffer behind the tactical view: a surface used as a ring of
// 16-bit depth values. Names from YRpp's Drawing.h (class ZBuffer); only the
// fields GetBuffer reads are declared. Converted from gamemd 0x7BD130.
class ZBuffer
{
public:
	// The depth-buffer address for pixel (x, y): the surface pixel shifted by
	// BufferOffset, wrapped back by BufferSize when it runs past BufferTail.
	void * GetBuffer(int x, int y);

	RectangleStruct Bounds;  // +0x00
	int BufferOffset;        // +0x10
	class Surface * Surface; // +0x14 a BSurface in YRpp (member named as in YRpp)
	void * BufferHead;       // +0x18
	void * BufferTail;       // +0x1C
	int BufferSize;          // +0x20
};
