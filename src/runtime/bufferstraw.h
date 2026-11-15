#pragma once

#include "runtime/buffer.h"
#include "runtime/straw.h"

// The straw over a block of memory (YRpp's Straws.h names the class and its
// two fields; vtable 0x7E61E0: slot 0 0x4AEC30, slot 1 Straw::Get_From,
// slot 2 0x7BA4D0): Get hands out the block's bytes from Index on. Its
// users build it inline (the Straw part, Buffer::Buffer 0x43AD00, Index 0):
// the preview reader (PreviewClass), INIClass::WriteUUBlock and
// OverlayClass::Read_INI. (The shell pass of wave 17a converted it in
// src/scenario/previewclass.cpp; merged here.)
class BufferStraw : public Straw
{
public:
	BufferStraw(void * block, int size)
		: Block(block, size)
	{
	}

	// The block's Buffer goes (0x43AE50), then the Straw part unchains
	// (0x6C9850); the executable's entry is the deleting form (delete with
	// flag bit 0).
	~BufferStraw() override;

	// Up to `length` bytes from Index on: all of them for a block of size
	// 0 (no end known), else no more than the block holds past Index;
	// Index moves by the answer. 0 without a block, a buffer or a positive
	// length. Quirk kept: with Index past the end the answer is negative
	// (nothing is copied) and Index moves back to the end.
	int Get(void * buffer, int length) override;

	::Buffer Block;  // +0x0C
	int Index = 0;   // +0x18
};
