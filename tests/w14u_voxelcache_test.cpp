// The voxel picture cache's memory (wave 14b, upper range): the zero-run
// row packing, the pool's construction and its two Store copies. Expected
// bytes by hand from the disassembly (the original's header is 12 bytes,
// anywhere, as in a 32-bit build; on a 64-bit host it is 16 bytes, put on
// an 8-byte boundary).
// VERIFIES 0x661530
// VERIFIES 0x661590
// VERIFIES 0x6C89B0
// VERIFIES 0x6C89D0
// VERIFIES 0x6C89E0
// VERIFIES 0x6C8B10
#include "graphics/surface.h"
#include "graphics/voxelcachepool.h"
#include "graphics/voxelcachestruct.h"
#include "graphics/voxeldraw.h"
#include "types/objecttypeclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// Packs `bytes` (the last one is the byte after the row, not counted) and
// compares with `expected`, with and without a destination.
bool Packs(std::initializer_list<int> bytes, std::initializer_list<int> expected)
{
	std::vector<unsigned char> source;
	for (int b : bytes) {
		source.push_back(static_cast<unsigned char>(b));
	}
	int const count = static_cast<int>(source.size()) - 1;
	std::vector<unsigned char> dest(static_cast<std::size_t>(2 * count + 8), 0xEE);
	int const written = ZeroRun::Encode(source.data(), dest.data(), count);
	int const counted = ZeroRun::Encode(source.data(), nullptr, count);
	if (written != static_cast<int>(expected.size()) || counted != written) {
		return false;
	}
	int i = 0;
	for (int e : expected) {
		if (dest[static_cast<std::size_t>(i++)] != e) {
			return false;
		}
	}
	return dest[static_cast<std::size_t>(i)] == 0xEE;
}

void TestEncode()
{
	Check("bytes copied", Packs({1, 2, 3, 9}, {1, 2, 3}));
	Check("a zero run inside", Packs({5, 0, 0, 7, 9}, {5, 0, 2, 7}));
	Check("a single zero", Packs({5, 0, 7, 9}, {5, 0, 1, 7}));
	Check("a run at the end, a byte after it: its length", Packs({4, 0, 0, 8}, {4, 0, 2}));
	Check("a run at the end, zero after it: one longer (quirk)", Packs({4, 0, 0, 0}, {4, 0, 3}));
	Check("only zeros, zero after: count + 1", Packs({0, 0, 0, 0}, {0, 4}));
	Check("only zeros, a byte after: count", Packs({0, 0, 0, 8}, {0, 3}));
	Check("nothing", Packs({9}, {}));

	// 300 zeros then a 1 (the byte after): 255, then the 45 left.
	std::vector<unsigned char> zeros(301, 0);
	zeros[300] = 1;
	unsigned char out[8] = {};
	int const length = ZeroRun::Encode(zeros.data(), out, 300);
	Check("a long run: 255, then the rest", length == 4 && out[0] == 0 && out[1] == 255 && out[2] == 0 && out[3] == 45);

	// The line: the length (bytes plus two) little-endian, then the bytes.
	unsigned char const row[5] = {5, 0, 0, 7, 9};
	unsigned char line[8];
	std::memset(line, 0xEE, sizeof line);
	int const lineLength = ZeroRun::EncodeLine(row, line, 4);
	Check("line: the length counts itself", lineLength == 6 && line[0] == 6 && line[1] == 0);
	Check("line: the packed row after it", line[2] == 5 && line[3] == 0 && line[4] == 2 && line[5] == 7
		&& line[6] == 0xEE);
	Check("line: counted without a destination", ZeroRun::EncodeLine(row, nullptr, 4) == 6);
	Check("line: an empty row is the length alone", ZeroRun::EncodeLine(row, nullptr, 0) == 2);
	// A length above 255 needs the high byte.
	std::vector<unsigned char> wide(301);
	for (int i = 0; i < 300; ++i) {
		wide[static_cast<std::size_t>(i)] = static_cast<unsigned char>(1 + i % 7);
	}
	std::vector<unsigned char> wideLine(400);
	int const wideLength = ZeroRun::EncodeLine(wide.data(), wideLine.data(), 300);
	Check("line: a 16-bit length", wideLength == 302 && wideLine[0] == (302 & 0xFF) && wideLine[1] == 1);
}

void TestConstruct()
{
	int const savedBaseline = ObjectTypeClass::VoxelCacheBaseline;
	int const savedLevel = ObjectTypeClass::VoxelCacheLevel;
	ObjectTypeClass::VoxelCacheBaseline = 5;
	ObjectTypeClass::VoxelCacheLevel = 9;
	{
		VoxelCachePool pool(64);
		Check("built: the size, a block", pool.Size == 64 && pool.Block != nullptr);
		Check("built: buffer and cursor at the block", ObjectTypeClass::VoxelCacheBaseline == 0
			&& ObjectTypeClass::VoxelCacheLevel == 0 && pool.GetBuffer() == pool.Block
			&& pool.GetCursor() == pool.Block);
	}
	Check("the game's pool: 4,000,000 bytes", VoxelCachePool::Instance.Size == 4000000
		&& VoxelCachePool::Instance.Block != nullptr);
	ObjectTypeClass::VoxelCacheBaseline = savedBaseline;
	ObjectTypeClass::VoxelCacheLevel = savedLevel;
}

// An 8 x 4 surface of one byte a pixel over `pixels`.
struct Picture
{
	Picture() : surface(8, 4, 1, pixels) {}
	unsigned char pixels[32] = {
		0, 0, 0, 0, 0, 0, 0, 0,
		0, 0, 4, 0, 0, 0, 0, 0,
		0, 0, 0, 6, 0, 7, 0, 0,
		0, 0, 0, 0, 0, 0, 0, 0,
	};
	BSurface surface;
};

bool Bytes(unsigned char const * at, std::initializer_list<int> expected)
{
	int i = 0;
	for (int e : expected) {
		if (at[i++] != e) {
			return false;
		}
	}
	return true;
}

// The header: 0xC bytes right at the cursor as in the executable (the
// 32-bit build); 16 bytes on a 64-bit host, put on its 8-byte alignment.
constexpr int HeaderBytes = static_cast<int>(sizeof(VoxelCacheStruct));
constexpr int AfterThree = HeaderBytes == 0xC ? 3 : 8; // where a header goes with the cursor at 3

void TestStore()
{
	VoxelCachePool & pool = VoxelCachePool::Instance;
	int const savedSize = pool.Size;
	int const savedLevel = ObjectTypeClass::VoxelCacheLevel;
	ObjectTypeClass::VoxelCacheBaseline = 0;

	// Rows 1 and 2, columns 2 to 4: [4 0 0] with 0 after (the run counted
	// 3), [0 6 0] with 7 after.
	{
		Picture picture;
		ObjectTypeClass::VoxelCacheLevel = 3;
		VoxelDraw::DrawnArea area{};
		area.Offset = Point2D{-5, 7};
		area.Rect = RectangleStruct{2, 1, 3, 2};
		VoxelCacheStruct * const entry = pool.Store(&picture.surface, area);
		Check("store: the header at the next boundary", entry == reinterpret_cast<VoxelCacheStruct *>(pool.Block + AfterThree));
		Check("store: offset and size", entry != nullptr && entry->X == -5 && entry->Y == 7 && entry->Width == 3
			&& entry->Height == 2);
		Check("store: the rows right after the header",
			entry != nullptr && entry->Buffer == pool.Block + AfterThree + HeaderBytes);
		unsigned char const * const rows = pool.Block + AfterThree + HeaderBytes;
		Check("store: row 1", Bytes(rows, {5, 0, 4, 0, 3}));
		Check("store: row 2", Bytes(rows + 5, {7, 0, 0, 1, 6, 0, 1}));
		Check("store: the cursor past them", ObjectTypeClass::VoxelCacheLevel == AfterThree + HeaderBytes + 12);
		Check("store: unlocked", picture.surface.LockLevel == 0);
	}

	// The other copy: the offset given apart.
	{
		Picture picture;
		ObjectTypeClass::VoxelCacheLevel = 0;
		VoxelCacheStruct * const entry = pool.Store(&picture.surface, RectangleStruct{2, 1, 3, 2}, 300, -2);
		Check("other copy: the header at the start", entry == reinterpret_cast<VoxelCacheStruct *>(pool.Block));
		Check("other copy: the offset given", entry != nullptr && entry->X == 300 && entry->Y == -2
			&& entry->Width == 3 && entry->Height == 2);
		Check("other copy: the same rows", Bytes(pool.Block + HeaderBytes, {5, 0, 4, 0, 3, 7, 0, 0, 1, 6, 0, 1}));
		Check("other copy: the cursor", ObjectTypeClass::VoxelCacheLevel == HeaderBytes + 12);
	}

	// The byte after a row at the surface's right side: the next row's
	// first pixel; after the last row, nothing (0 here).
	{
		Picture picture;
		picture.pixels[2 * 8 + 6] = 0; // row 2: [7 0 0] at columns 5 to 7
		picture.pixels[2 * 8 + 7] = 0;
		picture.pixels[3 * 8 + 0] = 9;
		ObjectTypeClass::VoxelCacheLevel = 0;
		pool.Store(&picture.surface, RectangleStruct{5, 2, 3, 1}, 0, 0);
		Check("right side: the next row's pixel ends the run", Bytes(pool.Block + HeaderBytes, {5, 0, 7, 0, 2}));
		picture.pixels[3 * 8 + 0] = 0;
		ObjectTypeClass::VoxelCacheLevel = 0;
		pool.Store(&picture.surface, RectangleStruct{5, 2, 3, 1}, 0, 0);
		Check("right side: a zero there lengthens it", Bytes(pool.Block + HeaderBytes, {5, 0, 7, 0, 3}));
		ObjectTypeClass::VoxelCacheLevel = 0;
		pool.Store(&picture.surface, RectangleStruct{5, 3, 3, 1}, 0, 0);
		Check("last row, right side: nothing after (0)", Bytes(pool.Block + HeaderBytes, {4, 0, 0, 4}));
	}

	// Full: the header does not fit (nothing taken), or a row does not
	// (the header and the rows before it stay taken).
	{
		Picture picture;
		VoxelDraw::DrawnArea area{};
		area.Rect = RectangleStruct{2, 1, 3, 2};
		pool.Size = 8 + HeaderBytes - 1;
		ObjectTypeClass::VoxelCacheLevel = 8;
		Check("full: no header", pool.Store(&picture.surface, area) == nullptr
			&& ObjectTypeClass::VoxelCacheLevel == 8 && picture.surface.LockLevel == 0);
		pool.Size = HeaderBytes + 9;
		ObjectTypeClass::VoxelCacheLevel = 0;
		Check("full: the second row does not fit", pool.Store(&picture.surface, area) == nullptr);
		Check("full: the header and first row stay taken", ObjectTypeClass::VoxelCacheLevel == HeaderBytes + 5);
		Check("full: unlocked", picture.surface.LockLevel == 0);
		pool.Size = HeaderBytes + 12;
		ObjectTypeClass::VoxelCacheLevel = 0;
		Check("full: exactly enough", pool.Store(&picture.surface, area) != nullptr
			&& ObjectTypeClass::VoxelCacheLevel == HeaderBytes + 12);
		// A buffer at an offset: the end is the buffer's end.
		ObjectTypeClass::VoxelCacheBaseline = 8;
		ObjectTypeClass::VoxelCacheLevel = 8;
		pool.Size = HeaderBytes + 12;
		Check("full: the end from the buffer", pool.Store(&picture.surface, area) != nullptr
			&& ObjectTypeClass::VoxelCacheLevel == 8 + HeaderBytes + 12);
		ObjectTypeClass::VoxelCacheBaseline = 0;
	}

	pool.Size = savedSize;
	ObjectTypeClass::VoxelCacheLevel = savedLevel;
}

} // namespace

int main()
{
	TestEncode();
	TestConstruct();
	TestStore();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
