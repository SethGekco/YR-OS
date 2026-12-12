#include "runtime/lzopipe.h"

#include "runtime/fixes.h"

#include "runtime/lzo.h"

#include <cstring>

namespace {

constexpr unsigned short NoHeader = 0xFFFF;

} // namespace

// gamemd 0x55C2B0 LZOPipe::LZOPipe(int control, int blockSize)
LZOPipe::LZOPipe(int control, int blockSize)
	: Control(control)
	, BlockSize(blockSize)
	, SafetyMargin(blockSize)
{
	Buffer = new unsigned char[static_cast<unsigned>(BlockSize) * 2];
	Buffer2 = new unsigned char[static_cast<unsigned>(SafetyMargin + BlockSize)];
	BlockHeader.CompCount = NoHeader;
	BlockHeader.UncompCount = 0;
}

// gamemd 0x55C310 LZOPipe::~LZOPipe()
// gamemd 0x55C6D0 LZOPipe::~LZOPipe() (deleting)
LZOPipe::~LZOPipe()
{
	delete[] Buffer;
	Buffer = nullptr;
	delete[] Buffer2;
	Buffer2 = nullptr;
	// Pipe's destructor unchains.
}

int LZOPipe::Put_Block(unsigned char const * data, int length)
{
	// Modelling: the executable hands the compressor a 0x10000-byte
	// dictionary from operator new, freed right after; it is LZO::WorkSize
	// bytes here (host pointers may be wider).
	unsigned char * work = new unsigned char[LZO::WorkSize];
	unsigned int packed = 0;
	LZO::lzo1x_1_compress(data, static_cast<unsigned int>(length), Buffer2, &packed, work); // 0x55BB90
	delete[] work;
	BlockHeader.UncompCount = static_cast<unsigned short>(length);
	BlockHeader.CompCount = static_cast<unsigned short>(packed);
	int total = Pipe::Put(&BlockHeader, 4);
	total += Pipe::Put(Buffer2, static_cast<int>(packed));
	return total;
}

// gamemd 0x55C350 LZOPipe::Put(void const * source, int length)
int LZOPipe::Put(void const * source, int length)
{
	if (source == nullptr || length < 1) {
		return Pipe::Put(source, length);
	}
	unsigned char const * from = static_cast<unsigned char const *>(source);
	int total = 0;

	if (Control == 1) {
		while (length > 0) {
			if (BlockHeader.CompCount == NoHeader) {
				// The header gathers in Buffer first (an unsigned
				// comparison, as in the executable).
				unsigned room = 4u - static_cast<unsigned>(Counter);
				int count = static_cast<unsigned>(length) < room ? length : static_cast<int>(room);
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
				// FIX LzoPipeHeaderBound: for a header claiming more packed
				// bytes than Buffer holds, or more unpacked ones than
				// Buffer2 holds (only a damaged stream), the executable
				// overruns its heap blocks; this stops the pipe: this Put
				// and every later one take nothing more and answer what
				// went through so far.
				if (BlockHeader.CompCount > BlockSize * 2 || BlockHeader.UncompCount > SafetyMargin + BlockSize) {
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
				// The decompressor is handed 4 as the unpacked size, which
				// it never reads (with FIX LzoDamagedStream the room in
				// Buffer2, the most it may write). Its answer is dropped
				// and the header's size is put.
				unsigned int unpacked = Fixes::Enabled ? static_cast<unsigned int>(SafetyMargin + BlockSize) : 4u;
				LZO::lzo1x_decompress(Buffer, BlockHeader.CompCount, Buffer2, &unpacked, nullptr); // 0x55C0E0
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

// gamemd 0x55C5E0 LZOPipe::Flush()
int LZOPipe::Flush()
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

// gamemd 0x55C720 LZOStraw::LZOStraw(int control, int blockSize)
LZOStraw::LZOStraw(int control, int blockSize)
	: Control(control)
	, BlockSize(blockSize)
	, SafetyMargin(blockSize)
{
	Buffer = new unsigned char[static_cast<unsigned>(BlockSize) * 2];
	if (Control == 0) {
		Buffer2 = new unsigned char[static_cast<unsigned>(SafetyMargin + BlockSize)];
	}
	// The executable leaves the header unset; cleared here.
	BlockHeader.CompCount = 0;
	BlockHeader.UncompCount = 0;
}

// gamemd 0x55C780 LZOStraw::~LZOStraw()
// gamemd 0x55C990 LZOStraw::~LZOStraw() (deleting)
LZOStraw::~LZOStraw()
{
	delete[] Buffer;
	Buffer = nullptr;
	delete[] Buffer2;
	Buffer2 = nullptr;
	// Straw's destructor unchains.
}

// gamemd 0x55C7C0 LZOStraw::Get(void * buffer, int length)
int LZOStraw::Get(void * buffer, int length)
{
	if (buffer == nullptr || length < 1) {
		return 0;
	}
	unsigned char * to = static_cast<unsigned char *>(buffer);
	int total = 0;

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
				// FIX LzoStrawHeaderBound: for a header claiming more
				// unpacked bytes than Buffer holds (only a damaged stream)
				// the executable hands out bytes from past its heap block;
				// this ends the read there.
				if (BlockHeader.UncompCount > BlockSize * 2) {
					break;
				}
			}
			unsigned char * packed = new unsigned char[BlockHeader.CompCount];
			if (Straw::Get(packed, BlockHeader.CompCount) != BlockHeader.CompCount) {
				delete[] packed;
				break;
			}
			// The decompressor is handed 4 as the unpacked size, which it
			// never reads (with FIX LzoDamagedStream the room in Buffer).
			// Its answer is dropped and the header's size counts.
			unsigned int unpacked = Fixes::Enabled ? static_cast<unsigned int>(BlockSize) * 2 : 4u;
			LZO::lzo1x_decompress(packed, BlockHeader.CompCount, Buffer, &unpacked, nullptr); // 0x55C0E0
			delete[] packed;
			Counter = BlockHeader.UncompCount;
		} else {
			if constexpr (Fixes::Enabled) {
				// FIX LzoStrawNoBuffer2: without Buffer2 (a control other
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
			// Modelling: a dictionary of LZO::WorkSize bytes, not 0x10000
			// (see LZOPipe::Put_Block).
			unsigned char * work = new unsigned char[LZO::WorkSize];
			unsigned int packed = 0;
			LZO::lzo1x_1_compress(Buffer, BlockHeader.UncompCount, Buffer2 + 4, &packed, work); // 0x55BB90
			BlockHeader.CompCount = static_cast<unsigned short>(packed);
			delete[] work;
			std::memmove(Buffer2, &BlockHeader, 4);
			Counter = BlockHeader.CompCount + 4;
		}
	}
	return total;
}
