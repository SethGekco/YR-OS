// The voxel picture cache's memory and its row packing (wave 14b, upper
// range).
#include "graphics/voxelcachepool.h"

#include "graphics/surface.h"
#include "graphics/voxelcachestruct.h"
#include "graphics/voxeldraw.h"
#include "runtime/fixes.h"
#include "types/objecttypeclass.h"

#include <cstddef>
#include <cstring>
#include <new>
#include <vector>

// gamemd 0x6C89B0 VoxelCachePool::VoxelCachePool(int) (?)
VoxelCachePool::VoxelCachePool(int size)
	: Size(size)
	, Block(static_cast<unsigned char *>(::operator new(static_cast<std::size_t>(size), std::nothrow))) // 0x7C8E17
{
	// Buffer and Cursor both take the block.
	ObjectTypeClass::VoxelCacheBaseline = 0; // 0x887464
	ObjectTypeClass::VoxelCacheLevel = 0;    // 0x887468
}

// gamemd 0x6C89D0 VoxelCachePool::~VoxelCachePool() (?)
VoxelCachePool::~VoxelCachePool()
{
	if (Block != nullptr) {
		::operator delete(Block); // 0x7C8B3D
	}
}

// gamemd 0x40F270 VoxelCachePool::Instance initializer (?)
// gamemd 0x40F290 VoxelCachePool::Instance exit routine (?)
VoxelCachePool VoxelCachePool::Instance(0x3D0900); // 0x887460; the initializer 0x40F270

unsigned char * VoxelCachePool::GetBuffer() const
{
	return Block != nullptr ? Block + ObjectTypeClass::VoxelCacheBaseline : nullptr;
}

unsigned char * VoxelCachePool::GetCursor() const
{
	return Block != nullptr ? Block + ObjectTypeClass::VoxelCacheLevel : nullptr;
}

unsigned char * VoxelCachePool::Take(int count)
{
	int const at = ObjectTypeClass::VoxelCacheLevel;
	// An unsigned comparison of the addresses in the original.
	if (static_cast<unsigned>(at + count) > static_cast<unsigned>(ObjectTypeClass::VoxelCacheBaseline + Size)) {
		return nullptr;
	}
	ObjectTypeClass::VoxelCacheLevel = at + count;
	if (Block == nullptr) {
		return nullptr;
	}
	return Block + at;
}

namespace {

// The packed row before it is copied into the pool: 256 bytes at
// 0xB0BDD0, which a row packing to more than that overruns (a row of
// single zeros between other bytes packs to half as much again as its
// width) into the globals after it.
unsigned char PackedRow[0x100]; // 0xB0BDD0

// The buffer the VoxelCacheRowBound fix packs each row into: it grows to
// the most a row can pack to.
std::vector<unsigned char> & RowBuffer()
{
	static std::vector<unsigned char> buffer;
	return buffer;
}

// The executable's 12-byte header goes right at the cursor, unaligned, and
// so does the 32-bit build's (the same 12 bytes, read unaligned as the
// executable reads them). Modelling: the 64-bit build's wider header is
// put on its own alignment (up to 7 bytes more a picture).
constexpr int HeaderAlignment = sizeof(VoxelCacheStruct) == 0xC ? 1 : static_cast<int>(alignof(VoxelCacheStruct));

} // namespace

// gamemd 0x6C8B10 VoxelCachePool::Store(Surface *, RectangleStruct const &, int, int) (?)
VoxelCacheStruct * VoxelCachePool::Store(Surface * surface, RectangleStruct const & rect, int x, int y)
{
	int const level = ObjectTypeClass::VoxelCacheLevel;
	int const aligned = (level + HeaderAlignment - 1) / HeaderAlignment * HeaderAlignment;
	if (static_cast<unsigned>(aligned + static_cast<int>(sizeof(VoxelCacheStruct)))
		> static_cast<unsigned>(ObjectTypeClass::VoxelCacheBaseline + Size)) {
		return nullptr;
	}
	ObjectTypeClass::VoxelCacheLevel = aligned;
	unsigned char * const at = Take(static_cast<int>(sizeof(VoxelCacheStruct)));
	if (at == nullptr) {
		return nullptr;
	}
	VoxelCacheStruct * const header = reinterpret_cast<VoxelCacheStruct *>(at);
	header->X = static_cast<short>(x);
	header->Y = static_cast<short>(y);
	header->Width = static_cast<unsigned short>(rect.Width);   // +0x08
	header->Height = static_cast<unsigned short>(rect.Height); // +0x0C
	header->Buffer = GetCursor();

	Point2D const corner{rect.X, rect.Y}; // RectangleStruct::TopLeft, 0x437F30
	// The rectangle is not checked against the surface (it must lie in it).
	unsigned char * row = static_cast<unsigned char *>(surface->Lock(corner.X, corner.Y)); // slot 23
	if (row == nullptr && rect.Height > 0) {
		// A surface without pixels: the original reads its rows from
		// address 0.
		surface->Unlock(); // slot 24
		return nullptr;
	}
	std::vector<unsigned char> line;
	for (int i = 0; i < rect.Height; ++i) {
		int const width = rect.Width;
		unsigned char * packed = PackedRow;
		if constexpr (Fixes::Enabled) {
			// FIX VoxelCacheRowBound: the executable packs each row into
			// its 256-byte buffer unbounded (a row packing to more, as a
			// wide row of single zeros between other bytes does, writes
			// over the globals after it); this packs into a buffer that
			// grows to the most a row can pack to.
			std::vector<unsigned char> & grown = RowBuffer();
			if (grown.size() < static_cast<std::size_t>(2 * width + 4)) {
				grown.resize(static_cast<std::size_t>(2 * width + 4));
			}
			packed = grown.data();
		}
		// ZeroRun::Encode may read the byte after the row: the next one of
		// the surface's memory, which is its own unless this is the last
		// row and the rectangle reaches the surface's right side.
		// Modelling: there the executable reads whatever follows the
		// DirectDraw surface's pixels (memory C++ cannot reproduce); 0
		// here.
		long const left = static_cast<long>(surface->GetPitch()) * (surface->GetHeight() - (corner.Y + i))
			- static_cast<long>(corner.X) * surface->GetBytesPerPixel(); // slots 29, 32, 28
		unsigned char const * source = row;
		if (width >= left) {
			line.assign(row, row + (width > 0 ? width : 0));
			line.push_back(0);
			source = line.data();
		}
		int const length = ZeroRun::EncodeLine(source, packed, width); // 0x661590
		unsigned char * const to = Take(length);
		if (to == nullptr) {
			surface->Unlock();
			return nullptr;
		}
		std::memcpy(to, packed, static_cast<std::size_t>(length));
		row += surface->GetPitch();
	}
	surface->Unlock();
	return header;
}

// gamemd 0x6C89E0 VoxelCachePool::Store(Surface *, VoxelDraw::DrawnArea const &) (?)
VoxelCacheStruct * VoxelCachePool::Store(Surface * surface, VoxelDraw::DrawnArea const & area)
{
	// 0x6C8B10's steps with the area's rectangle (+0x08) and offset
	// (+0x00, +0x04): the executable has the two as separate copies.
	return Store(surface, area.Rect, area.Offset.X, area.Offset.Y);
}

namespace ZeroRun {

// gamemd 0x661530 ZeroRun::Encode(unsigned char const *, unsigned char *, int) (?)
int Encode(unsigned char const * source, unsigned char * dest, int count)
{
	int written = 0;
	while (count > 0) {
		unsigned char const byte = *source;
		if (byte != 0) {
			if (dest != nullptr) {
				*dest++ = byte;
			}
			++source;
			++written;
			--count;
			continue;
		}
		// The zeros from here: up to source[count] (count + 1 of them when
		// that byte, the one after the row, is zero too).
		int run = 1;
		while (run <= count && source[run] == 0) {
			++run;
		}
		if (run >= 0xFF) {
			run = 0xFF;
		}
		if (dest != nullptr) {
			*dest++ = 0;
			*dest++ = static_cast<unsigned char>(run);
		}
		written += 2;
		source += run;
		count -= run;
	}
	return written;
}

// gamemd 0x661590 ZeroRun::EncodeLine(unsigned char const *, unsigned char *, int) (?)
int EncodeLine(unsigned char const * source, unsigned char * dest, int count)
{
	if (dest == nullptr) {
		return Encode(source, nullptr, count) + 2; // 0x661530
	}
	int const length = Encode(source, dest + 2, count) + 2;
	// The length's low 16 bits, little-endian (an unaligned word store).
	dest[0] = static_cast<unsigned char>(length & 0xFF);
	dest[1] = static_cast<unsigned char>((length >> 8) & 0xFF);
	return length;
}

// gamemd 0x6615D0 ZeroRun::Decode(unsigned char const *, unsigned char *, int) (?)
int Decode(unsigned char const * source, unsigned char * dest, int count)
{
	unsigned char * out = dest;
	while (count > 0) {
		unsigned char const byte = *source++;
		--count;
		if (byte != 0) {
			*out++ = byte;
			continue;
		}
		int const run = *source++; // read even when count was 1
		--count;
		for (int i = 0; i < run; ++i) { // rep stosd, rep stosb
			*out++ = 0;
		}
	}
	return static_cast<int>(out - dest);
}

// gamemd 0x661640 ZeroRun::DecodeLine(unsigned char const *, unsigned char *) (?)
int DecodeLine(unsigned char const * source, unsigned char * dest)
{
	int const length = (source[0] | (source[1] << 8)) - 2; // a 16-bit word, zero-extended
	return Decode(source + 2, dest, length);
}

} // namespace ZeroRun
