#pragma once

#include "runtime/buffer.h"
#include "runtime/straw.h"

// A straw that reads its source a block at a time and hands the bytes out
// of the block, so a reader may pull one character per Get (the INI parser
// does). Layout from the constructor INIClass::Load (0x525A60) inlines: the
// Straw, a Buffer, then the position in the block and the bytes left in it.
// (?) Named by behavior: YRpp has no header for it. The destructor is
// 0x52AE70; Get is the function at 0x4A2780 the vtable at 0x7EB754 points
// to, for which Ghidra made no function (vtable-only, docs/PLAN.md), so it
// is written from the disassembly.
class CacheStraw : public Straw
{
public:
	// A block of `size` bytes of its own (Buffer(int), 0x43ADC0, called
	// from the inlined constructor).
	explicit CacheStraw(int size);
	~CacheStraw() override;

	// Up to `length` bytes: what is left in the block, then more blocks from
	// the source. Stops short when the source runs dry. 0 without a block,
	// a buffer or a positive length.
	int Get(void * buffer, int length) override;

	Buffer Block;    // +0x0C
	int Index = 0;   // +0x18  next byte to hand out
	int Length = 0;  // +0x1C  bytes left in the block
};
