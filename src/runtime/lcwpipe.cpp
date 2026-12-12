#include "runtime/lcwpipe.h"

#include "runtime/fixes.h"

#include "movie/lcw.h"
#include "runtime/fixes.h"

#include <cstring>

namespace {

constexpr unsigned short NoHeader = 0xFFFF;

// The room for LCW_Comp's output: BlockSize + SafetyMargin, as the
// executable makes it.
// FIX LcwPackingRoom: the packed block can be larger (a 63rd more for
// bytes that do not pack, a quarter at worst), and the executable then
// writes past its heap block; this makes the buffers big enough for the
// worst case (the fields keep the executable's sizes).
unsigned Packing_Room(int blockSize, int safetyMargin, int extra)
{
	int const executable = blockSize + safetyMargin;
	if constexpr (!Fixes::Enabled) {
		(void)extra;
		return static_cast<unsigned>(executable);
	}
	int const worst = LCW_Worst_Size(blockSize) + extra;
	return static_cast<unsigned>(executable > worst ? executable : worst);
}

} // namespace

// gamemd 0x551FF0 LCWPipe::LCWPipe(int control, int blockSize)
LCWPipe::LCWPipe(int control, int blockSize)
	: Control(control)
	, BlockSize(blockSize)
	, SafetyMargin(blockSize / 128 + 1)
{
	if (SafetyMargin < 0x80) {
		SafetyMargin = 0x80;
	}
	Buffer = new unsigned char[static_cast<unsigned>(SafetyMargin + BlockSize)];
	Buffer2 = new unsigned char[Packing_Room(BlockSize, SafetyMargin, 0)];
	BlockHeader.CompCount = NoHeader;
	BlockHeader.UncompCount = 0;
}

// gamemd 0x552060 LCWPipe::~LCWPipe()
// gamemd 0x552390 LCWPipe::~LCWPipe() (deleting)
LCWPipe::~LCWPipe()
{
	delete[] Buffer;
	Buffer = nullptr;
	delete[] Buffer2;
	Buffer2 = nullptr;
	// Pipe's destructor unchains.
}

int LCWPipe::Put_Block(unsigned char const * data, int length)
{
	int const packed = LCW_Comp(data, Buffer2, length); // 0x551E50
	BlockHeader.CompCount = static_cast<unsigned short>(packed);
	BlockHeader.UncompCount = static_cast<unsigned short>(length);
	int total = Pipe::Put(&BlockHeader, 4);
	total += Pipe::Put(Buffer2, packed);
	return total;
}

// gamemd 0x5520A0 LCWPipe::Put(void const * source, int length)
int LCWPipe::Put(void const * source, int length)
{
	if (source == nullptr || length < 1) {
		return Pipe::Put(source, length);
	}
	unsigned char const * from = static_cast<unsigned char const *>(source);
	int total = 0;
	int const room = SafetyMargin + BlockSize;

	if (Control == 1) {
		while (length > 0) {
			if (BlockHeader.CompCount == NoHeader) {
				// The header gathers in Buffer first (an unsigned
				// comparison, as in the executable).
				unsigned want = 4u - static_cast<unsigned>(Counter);
				int count = static_cast<unsigned>(length) < want ? length : static_cast<int>(want);
				std::memmove(Buffer + Counter, from, static_cast<size_t>(count));
				Counter += count;
				from += count;
				length -= count;
				if (Counter == 4) {
					std::memmove(&BlockHeader, Buffer, 4);
					Counter = 0;
				}
			}
			if (length <= 0) {
				break;
			}
			if constexpr (Fixes::Enabled) {
				// FIX LcwPipeHeaderBound: for a header claiming more packed
				// or unpacked bytes than the buffers hold (only a damaged
				// stream) the executable overruns its heap blocks; this
				// stops the pipe: this Put and every later one take nothing
				// more and answer what went through so far.
				if (BlockHeader.CompCount > room || BlockHeader.UncompCount > room) {
					break;
				}
			}
			int count = BlockHeader.CompCount - Counter;
			if (length < count) {
				count = length;
			}
			std::memmove(Buffer + Counter, from, static_cast<size_t>(count));
			Counter += count;
			length -= count;
			from += count;
			if (Counter == BlockHeader.CompCount) {
				// The decoder's answer is dropped; the header's size is put.
				LCW_Uncomp(Buffer, BlockHeader.CompCount, Buffer2, room); // 0x551C60
				total += Pipe::Put(Buffer2, BlockHeader.UncompCount);
				Counter = 0;
				BlockHeader.CompCount = NoHeader;
			}
		}
		return total;
	}

	if (Counter > 0) {
		int count = BlockSize - Counter;
		if (length < count) {
			count = length;
		}
		std::memmove(Buffer + Counter, from, static_cast<size_t>(count));
		Counter += count;
		from += count;
		length -= count;
		if (Counter == BlockSize) {
			total = Put_Block(Buffer, BlockSize);
			Counter = 0;
		}
	}
	while (length >= BlockSize) {
		// Whole blocks are packed straight from the source.
		total += Put_Block(from, BlockSize);
		from += BlockSize;
		length -= BlockSize;
	}
	if (length > 0) {
		std::memmove(Buffer, from, static_cast<size_t>(length));
		Counter = length;
	}
	return total;
}

// gamemd 0x5522D0 LCWPipe::Flush()
int LCWPipe::Flush()
{
	int total = 0;
	if (Counter > 0) {
		if (Control == 1) {
			if (BlockHeader.CompCount == NoHeader) {
				// Part of a header: put as it is.
				total = Pipe::Put(Buffer, Counter);
				Counter = 0;
			}
			if (Counter > 0) {
				// An unfinished block: its header and the packed bytes so
				// far, still packed.
				total += Pipe::Put(&BlockHeader, 4);
				total += Pipe::Put(Buffer, Counter);
				Counter = 0;
				BlockHeader.CompCount = NoHeader;
			}
		} else {
			total = Put_Block(Buffer, Counter);
			Counter = 0;
		}
	}
	return Pipe::Flush() + total; // 0x631D30, not through the vtable
}

// gamemd 0x5523E0 LCWStraw::LCWStraw(int control, int blockSize)
LCWStraw::LCWStraw(int control, int blockSize)
	: Control(control)
	, BlockSize(blockSize)
	, SafetyMargin(blockSize / 128 + 1)
{
	Buffer = new unsigned char[static_cast<unsigned>(SafetyMargin + BlockSize)];
	if (Control == 0) {
		// The executable's room (with FIX LcwPackingRoom, the header's
		// and the worst packed block's; see Packing_Room).
		Buffer2 = new unsigned char[Packing_Room(BlockSize, SafetyMargin, 4)];
	}
	// The executable leaves the header unset; cleared here.
	BlockHeader.CompCount = 0;
	BlockHeader.UncompCount = 0;
}

// gamemd 0x552450 LCWStraw::~LCWStraw()
// gamemd 0x5525F0 LCWStraw::~LCWStraw() (deleting)
LCWStraw::~LCWStraw()
{
	delete[] Buffer;
	Buffer = nullptr;
	delete[] Buffer2;
	Buffer2 = nullptr;
	// Straw's destructor unchains.
}

// gamemd 0x552490 LCWStraw::Get(void * buffer, int length)
int LCWStraw::Get(void * buffer, int length)
{
	if (buffer == nullptr || length < 1) {
		return 0;
	}
	unsigned char * to = static_cast<unsigned char *>(buffer);
	int total = 0;
	int const room = SafetyMargin + BlockSize;

	while (length > 0) {
		if (Counter > 0) {
			int count = length < Counter ? length : Counter;
			unsigned char const * from = Control == 1
				? Buffer + BlockHeader.UncompCount - Counter
				: Buffer2 + BlockHeader.CompCount + 4 - Counter;
			std::memmove(to, from, static_cast<size_t>(count));
			to += count;
			length -= count;
			Counter -= count;
			total += count;
		}
		if (length == 0) {
			break;
		}

		if (Control == 1) {
			if (Straw::Get(&BlockHeader, 4) != 4) {
				break;
			}
			if constexpr (Fixes::Enabled) {
				// FIX LcwStrawHeaderBound: for a header claiming more packed
				// or unpacked bytes than Buffer holds (only a damaged
				// stream) the executable reads before its heap block, or
				// hands out bytes from past it; this ends the read there.
				if (BlockHeader.CompCount > room || BlockHeader.UncompCount > room) {
					break;
				}
			}
			// The packed block goes to the end of Buffer and is unpacked
			// from there to its start.
			unsigned char * packed = Buffer + room - BlockHeader.CompCount;
			if (Straw::Get(packed, BlockHeader.CompCount) != BlockHeader.CompCount) {
				break;
			}
			LCW_Uncomp(packed, BlockHeader.CompCount, Buffer, room); // 0x551C60; answer dropped
			Counter = BlockHeader.UncompCount;
		} else {
			if constexpr (Fixes::Enabled) {
				// FIX LcwStrawNoBuffer2: without Buffer2 (a control other
				// than 0 or 1) the executable packs through the null
				// pointer; this packs nothing and ends the read.
				if (Buffer2 == nullptr) {
					break;
				}
			}
			// Quirk kept: only the low 16 bits of the count are looked at.
			BlockHeader.UncompCount = static_cast<unsigned short>(Straw::Get(Buffer, BlockSize));
			if (BlockHeader.UncompCount == 0) {
				break;
			}
			BlockHeader.CompCount = static_cast<unsigned short>(LCW_Comp(Buffer, Buffer2 + 4, BlockHeader.UncompCount)); // 0x551E50
			std::memmove(Buffer2, &BlockHeader, 4);
			Counter = BlockHeader.CompCount + 4;
		}
	}
	return total;
}
