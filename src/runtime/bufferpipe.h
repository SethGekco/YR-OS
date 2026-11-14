#pragma once

#include "runtime/buffer.h"
#include "runtime/pipe.h"

// A pipe that writes into a block of memory (YRpp's Pipes.h names the class
// and its two fields). Each Put copies what still fits after Index and
// moves Index on. The vtable at 0x7E6200 keeps Pipe's Flush, End and
// Put_To; the constructor is inlined (INIClass::ReadUUBlock 0x526FB0).
class BufferPipe : public Pipe
{
public:
	// Writes into `block` of `size` bytes (a Buffer: with a null block and
	// a positive size the pipe allocates its own and frees it when it
	// dies). A size of 0 puts no limit on the writes.
	BufferPipe(void * block, int size);

	~BufferPipe() override;

	// Copies `length` bytes to Block + Index (no more than Size - Index
	// when Size is not 0), moves Index on and answers the count; 0 without
	// a block or a source or with a length below 1.
	int Put(void const * source, int length) override;

	::Buffer Buffer;  // +0x0C
	int Index = 0;    // +0x18
};
