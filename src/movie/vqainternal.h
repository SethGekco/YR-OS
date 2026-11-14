#pragma once

// Not game code: helpers the VQA library's files share (movie/vqaopen.cpp,
// vqaload.cpp, vqaplay.cpp, vqaaudio.cpp), the chunk ids and the handler
// calls the executable repeats inline everywhere.

#include "movie/vqalibrary.h"

#include <cstring>
#include <vector>

namespace VQAInternal {

// The chunk ids as the executable compares them (the four characters as a
// little-endian dword).
constexpr unsigned Id(char a, char b, char c, char d)
{
	return static_cast<unsigned>(static_cast<unsigned char>(a)) | (static_cast<unsigned>(static_cast<unsigned char>(b)) << 8)
		| (static_cast<unsigned>(static_cast<unsigned char>(c)) << 16) | (static_cast<unsigned>(static_cast<unsigned char>(d)) << 24);
}

// The size words of chunk headers are big-endian.
inline unsigned Swap(unsigned value)
{
	return (value >> 24) | ((value >> 8) & 0xFF00u) | ((value << 8) & 0xFF0000u) | (value << 24);
}

// Chunks are padded to an even size.
inline unsigned Even(unsigned size)
{
	return (size + 1) & ~1u;
}

inline int Stream(VQAHandle * handle, int command, void * buffer, int size)
{
	return handle->Config.StreamHandler(handle, command, buffer, size); // +0x40
}

// A read of `size` bytes: 0 when it worked.
inline int Read(VQAHandle * handle, void * buffer, unsigned size)
{
	return Stream(handle, 5, buffer, static_cast<int>(size));
}

// Command 7 from the current place (the origin 1 travels in the buffer
// argument).
inline int Skip(VQAHandle * handle, unsigned size)
{
	return Stream(handle, 7, reinterpret_cast<void *>(1), static_cast<int>(size));
}

// Command 7 from the start of the file.
inline int SeekTo(VQAHandle * handle, int place)
{
	return Stream(handle, 7, nullptr, place);
}

// A read into a buffer of `room` bytes. Changed: the executable reads
// whatever the chunk says, past the buffer's end; a chunk bigger than the
// room fails here as a read does.
inline int ReadInto(VQAHandle * handle, void * buffer, unsigned room, unsigned size)
{
	if (size > room) {
		return 1;
	}
	return Read(handle, buffer, size);
}

// A read into a fixed region of the handle (the LINH, MFHC, MSHC, CINH,
// PINH and CLIP headers). Changed: the executable reads the whole chunk
// over the fields that follow the region; the bytes past `room` are read
// and dropped here (bytes the chunk does not have stay as they were).
inline int ReadRegion(VQAHandle * handle, void * region, unsigned room, unsigned size)
{
	if (size <= room) {
		return Read(handle, region, size);
	}
	std::vector<unsigned char> bytes(size);
	int const result = Read(handle, bytes.data(), size);
	if (result == 0) {
		std::memcpy(region, bytes.data(), room);
	}
	return result;
}

// A block from the memory handler: allocated (command 2), locked (4) and
// counted in MemoryUsed when it came. `size` is asked for; `counted` is
// what the executable's block is (they differ for blocks holding
// pointers).
inline void * Allocate(VQAHandle * handle, int size, int counted)
{
	void * const block = handle->Config.MemoryHandler(handle, 2, nullptr, size); // +0x44
	if (block != nullptr) {
		handle->Config.MemoryHandler(handle, 4, block, size);
		handle->MemoryUsed += counted; // +0x30
	}
	return block;
}

// Unlocked (command 5) and freed (3).
inline void Free(VQAHandle * handle, void * block, int size)
{
	handle->Config.MemoryHandler(handle, 5, block, size);
	handle->Config.MemoryHandler(handle, 3, block, 0);
}

// A frame's place in the file in bytes (the table's low 28 bits are
// words).
inline int Place(VQAHandle const * handle, int frame)
{
	return static_cast<int>((handle->FrameOffsets[frame] & 0xFFFFFFFu) << 1); // +0x764
}

// The CINF table's entries (6 bytes: the first frame, a word; the size, a
// dword).
inline unsigned CodebookInfoFrame(VQAHandle const * handle, int index)
{
	unsigned short frame;
	std::memcpy(&frame, handle->CodebookInfo + index * 6, 2); // +0x754
	return frame;
}
inline int CodebookInfoSize(VQAHandle const * handle, int index)
{
	int size;
	std::memcpy(&size, handle->CodebookInfo + index * 6 + 2, 4);
	return size;
}

// Whether `frame` starts one of the markers (the loop the executable
// repeats inline: only with markers whose flags say so; frame 0 is not
// special here).
inline bool StartsMarker(VQAHandle const * handle, int frame)
{
	int const count = handle->MarkerCount; // +0x714
	if (count <= 0 || (handle->MarkerFlags & 3) == 0) { // +0x716
		return false;
	}
	for (int i = 0; i < count; ++i) {
		if (frame == static_cast<int>(handle->Markers[i].Start)) { // +0x71C
			return true;
		}
	}
	return false;
}

// The clock time (60ths of a second) at which `frame` shows, at the
// configuration's clock rate (Config.Unknown34, +0x74). Changed: a rate
// of 0 (a header without a frame rate) divides by zero in the executable;
// it counts as 1 here.
inline int FrameTime(VQAHandle const * handle, int frame)
{
	int const rate = handle->Config.Unknown34 != 0 ? handle->Config.Unknown34 : 1;
	return frame * 60 / rate;
}

inline void * Event(VQAHandle * handle, int command, void * data, int size)
{
	return handle->Config.EventHandler(handle, command, data, size); // +0x48
}

// `size` bytes of palette become the handle's (+0x1C4, its size +0x1C0),
// new for the presenters (DrawFlags2 1). Changed: the executable copies
// whatever size the chunk had over the fields after the palette; at most
// 0x300 bytes are copied here.
inline void TakePalette(VQAHandle * handle, unsigned char const * palette, int size)
{
	unsigned const bytes = size < 0 ? 0u : static_cast<unsigned>(size);
	std::memcpy(handle->Palette, palette, bytes < sizeof(handle->Palette) ? bytes : sizeof(handle->Palette));
	handle->PaletteSize = size;
	handle->DrawFlags2 |= 1;
}

// The executable's sizes of the blocks that hold pointers.
int const HandleSize = 0x7DC;
int const CodebookHeader = 0x18;
int const FrameHeader = 0x2C;
int const SlotSize = 0xC;

} // namespace VQAInternal
