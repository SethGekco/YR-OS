#pragma once

#include "runtime/pipe.h"
#include "runtime/straw.h"

// The LZO block format the map's packed sections (0x56B3F0 and its kin,
// blocks of 0x2000 bytes) and the scenario preview pack (PreviewClass) go
// through: each block is a
// 4-byte header, the packed size then the unpacked size as 16-bit words,
// followed by the block packed with LZO1X-1 (runtime/lzo.h). Class names
// from the executable's RTTI (vtables 0x7ED37C and 0x7ED394); the fields
// are YRpp's names (Pipes.h / Straws.h).
struct LZOBlockHeader
{
	unsigned short CompCount;   // +0x00 the packed bytes that follow; 0xFFFF while none is read
	unsigned short UncompCount; // +0x02 the bytes they unpack to
};

// A pipe that packs (or unpacks) what is put into it, a block at a time,
// and puts the result into the next pipe.
class LZOPipe : public Pipe
{
public:
	// 1 unpacks; anything else packs blocks of `blockSize` bytes. Allocates
	// the two buffers, twice `blockSize` bytes each.
	LZOPipe(int control, int blockSize);

	// Frees the buffers, then unchains.
	~LZOPipe() override;

	// Packing: buffers up to a block, puts every full block (header, then
	// packed bytes) and keeps the tail. Unpacking: collects a header and
	// its packed bytes, puts the unpacked block. Answers what the next pipe
	// took. Without a source or a positive length it is Pipe::Put.
	int Put(void const * source, int length) override;

	// Puts what is held: packing, the tail as a last (short) block;
	// unpacking, the bytes of an unfinished block as they are (with their
	// header when it was read). Then flushes the next pipe; answers the
	// sum.
	int Flush() override;

	int Control;                         // +0x0C 1 unpacks, else packs
	int Counter = 0;                     // +0x10 bytes held in Buffer
	unsigned char * Buffer = nullptr;    // +0x14 the block being gathered
	unsigned char * Buffer2 = nullptr;   // +0x18 the block packed or unpacked
	int BlockSize;                       // +0x1C
	int SafetyMargin;                    // +0x20 = BlockSize; Buffer2 holds BlockSize + SafetyMargin
	LZOBlockHeader BlockHeader;          // +0x24

private:
	// Packs `length` bytes at `data` into Buffer2 and puts the header and
	// the packed bytes; answers what the next pipe took.
	int Put_Block(unsigned char const * data, int length);
};

// A straw that packs (or unpacks) what it reads from its source, a block
// at a time.
class LZOStraw : public Straw
{
public:
	// 1 unpacks, 0 packs blocks of `blockSize` bytes. Allocates Buffer
	// (twice `blockSize` bytes) and, for 0 only, Buffer2 (as much again).
	LZOStraw(int control, int blockSize);

	// Frees the buffers, then unchains.
	~LZOStraw() override;

	// Up to `length` bytes: what is left of the current block, then block
	// after block read from the source (packing: a block of source bytes
	// handed out as header and packed bytes; unpacking: a header and its
	// packed bytes, handed out unpacked). Stops short when the source runs
	// dry. 0 without a buffer or a positive length.
	int Get(void * buffer, int length) override;

	int Control;                         // +0x0C 1 unpacks, 0 packs
	int Counter = 0;                     // +0x10 bytes of the current block not handed out yet
	unsigned char * Buffer = nullptr;    // +0x14 unpacked bytes
	unsigned char * Buffer2 = nullptr;   // +0x18 header and packed bytes (packing only)
	int BlockSize;                       // +0x1C
	int SafetyMargin;                    // +0x20 = BlockSize
	LZOBlockHeader BlockHeader;          // +0x24
};
