// The VQA library's default file stream (0x7BF240) and the readers of the
// info chunks VQA::Open hands on (movie/vqaopen.cpp), wave 27, batch b23.
// Expected values by hand from the disassembly:
// - FileStream (handle, command, buffer, size), the descriptor at +0xB8:
//   commands 1 to 9 through the table at 0x7BF374, any other 0. 1 and 2:
//   0. 3: _open(buffer, 0x8000); -1 when it fails, else the descriptor
//   kept and 0. 4: _close, 0. 5: _read(size) != size. 6: 1. 7: _lseek(size,
//   whence = buffer) == -1. 8: a size above 0 seeks to size - 1 and answers
//   whether one byte cannot be read; otherwise seeks to size, reads one byte
//   and seeks back one (from the current place), 1 at the first failure.
//   9: the file's length into the buffer, 0.
// - Every reader reads an 8-byte chunk header (failing: -2), checks its id
//   (else -4) and reads the even-rounded big-endian size into its region
//   (failing: -4). A table is allocated (memory command 2, then 4 on the
//   block, MemoryUsed +0x30 counting the bytes; none: -8), its own header
//   read (-2) and checked (-4) and the table read (-4). -1 when done.
// - ReadClip: Even(size) bytes into +0x112; 0 -> -1, else -4.
// - ReadMarkers: LINH into +0x714; MarkerCount (a word) x 4 bytes of LIND.
// - ReadChunkInfo: "MFCH" (0x4843464D) into +0x720; ChunkFrameCount x 0x18
//   bytes of MFCD, ChunkTypeCount x 0x10 of MFCT, then a slot (0xC bytes)
//   per type. A type with frames-between-buffers (Value4) 0 gets none;
//   otherwise (Config.Unknown48 - 1) / Value4 + 1 buffers (unsigned), one
//   more (and the markers left) when for a marker the first entry of the
//   type within it starts head > 0 frames in (entries with a frame before
//   the marker passed over, one after its end stops the look) and
//   head + tail + 1 (tail: the marker's end less the last entry's frame) is
//   below Value4. The slot: the count, next 0, an array of count x 0xC
//   (MemoryUsed), a data block of count x Even(Value8), each buffer's data
//   Value8 bytes after the last (not rounded) and its frame -1.
// - ReadStreamInfo: "MSCH" (0x4843534D) into +0x73C; StreamTypeCount x 0x10
//   of MSCT; a slot per type of Config.Unknown48 buffers (none when that is
//   0 or less) of Value4 bytes each.
// - CodebookGroup (handle, frame in EDX, first, last): over the
//   CodebookInfoCount (+0x74C) 6-byte entries (+0x754, a word frame each)
//   the first i from 1 with entry[i-1] <= frame < entry[i] (signed against
//   the zero-extended words) gives group i - 1, else count - 1; first
//   (when asked) gets entry[group - 1] (entry[0] for group 0), last
//   entry[group] - 1.
// - ReadCodebookInfo: CINH into +0x74C; with CodebookParts (+0xF5) 0 and a
//   count, count x 6 bytes of CIND.
// - ReadGroupInfo: PINH into +0x758; GroupCount x 2 bytes of PIND.
// The stream is a byte list served in order; the memory handler records
// its calls and can fail an allocation. Blocks holding pointers are asked
// at this build's size (MemoryUsed counts the executable's 0xC).
#include "movie/vqalibrary.h"
#include "runtime/fixes.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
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

using Bytes = std::vector<unsigned char>;

// --- The stream ---------------------------------------------------------------

Bytes file;
std::size_t place = 0;
std::vector<int> reads;

int StreamHandler(VQAHandle *, int command, void * buffer, int size)
{
	if (command != 5) {
		return 0;
	}
	reads.push_back(size);
	if (size < 0 || place + static_cast<std::size_t>(size) > file.size()) {
		return 1;
	}
	std::memcpy(buffer, file.data() + place, static_cast<std::size_t>(size));
	place += static_cast<std::size_t>(size);
	return 0;
}

void Le16(Bytes & b, unsigned v)
{
	b.push_back(static_cast<unsigned char>(v));
	b.push_back(static_cast<unsigned char>(v >> 8));
}

void Le32(Bytes & b, unsigned v)
{
	Le16(b, v & 0xFFFF);
	Le16(b, v >> 16);
}

// A chunk header: the id's characters and the size big-endian.
void Header(Bytes & b, char const * id, unsigned size)
{
	b.insert(b.end(), id, id + 4);
	b.push_back(static_cast<unsigned char>(size >> 24));
	b.push_back(static_cast<unsigned char>(size >> 16));
	b.push_back(static_cast<unsigned char>(size >> 8));
	b.push_back(static_cast<unsigned char>(size));
}

void Serve(Bytes const & bytes)
{
	file = bytes;
	place = 0;
	reads.clear();
}

// --- The memory -----------------------------------------------------------------

struct MemoryCall
{
	int Command;
	void * Block;
	int Size;
};
std::vector<MemoryCall> memoryCalls;
std::vector<void *> blocks;
int allocations = 0;
int failAllocation = -1; // the allocation (from 0) answered null

void * Memory(VQAHandle *, int command, void * block, int size)
{
	if (command == 2) {
		void * answer = nullptr;
		if (allocations++ != failAllocation) {
			answer = std::calloc(static_cast<std::size_t>(size) + 16, 1);
			blocks.push_back(answer);
		}
		memoryCalls.push_back(MemoryCall{command, answer, size});
		return answer;
	}
	memoryCalls.push_back(MemoryCall{command, block, size});
	return command == 4 || command == 5 ? block : nullptr;
}

void FreeBlocks()
{
	for (void * b : blocks) {
		std::free(b);
	}
	blocks.clear();
}

// A handle with the stream and memory above, nothing read yet.
std::unique_ptr<VQAHandle> Fresh(int frameBuffers = 6)
{
	auto handle = std::make_unique<VQAHandle>();
	handle->Config.StreamHandler = &StreamHandler;
	handle->Config.MemoryHandler = &Memory;
	handle->Config.Unknown48 = frameBuffers;
	memoryCalls.clear();
	allocations = 0;
	failAllocation = -1;
	return handle;
}

// The allocation calls asked for: command 2 of `size`, then 4 on its block.
bool Allocated(std::size_t at, int size)
{
	return at + 1 < memoryCalls.size() && memoryCalls[at].Command == 2 && memoryCalls[at].Size == size
		&& memoryCalls[at + 1].Command == 4 && memoryCalls[at + 1].Block == memoryCalls[at].Block
		&& memoryCalls[at + 1].Size == size;
}

// --- FileStream -----------------------------------------------------------------

char const * const Dir = "w27b23_vqaopen.d";
char const * const Name = "SIXTEEN.BIN";

// VERIFIES 0x7BF240
void TestFileStream()
{
	::mkdir(Dir, 0755);
	if (::chdir(Dir) != 0) {
		Check("file: the directory", false);
		return;
	}
	{
		std::FILE * out = std::fopen(Name, "wb");
		for (int i = 0; i < 16; ++i) {
			std::fputc(0x40 + i, out);
		}
		std::fclose(out);
	}
	auto const handle = std::make_unique<VQAHandle>();
	VQAHandle * const h = handle.get();
	handle->Config.Unknown78 = 77;
	Check("file 3: a missing file, -1", VQA::FileStream(h, 3, const_cast<char *>("MISSING.BIN"), 0) == -1);
	Check("file 3: the descriptor kept", handle->Config.Unknown78 == 77);
	Check("file 3: opened, 0", VQA::FileStream(h, 3, const_cast<char *>(Name), 0) == 0);
	int const fd = handle->Config.Unknown78;
	Check("file 3: the descriptor stored", fd != 77 && fd >= 0);

	for (int command : {0, 1, 2, 10, -1, 0x7FFFFFFF}) {
		Check("file: commands outside 3..9 answer 0", VQA::FileStream(h, command, nullptr, 5) == 0);
	}
	Check("file 6: 1", VQA::FileStream(h, 6, nullptr, 0) == 1);

	unsigned char got[32] = {};
	Check("file 5: four read, 0", VQA::FileStream(h, 5, got, 4) == 0 && got[0] == 0x40 && got[3] == 0x43);
	Check("file 9: the length, 0", [&] {
		int length = -1;
		return VQA::FileStream(h, 9, &length, 0) == 0 && length == 16;
	}());
	// 7: seek from the start (0), the current place (1), the end (2).
	Check("file 7: to 10 from the start", VQA::FileStream(h, 7, reinterpret_cast<void *>(0), 10) == 0
		&& VQA::FileStream(h, 5, got, 1) == 0 && got[0] == 0x4A);
	Check("file 7: back 3 from here", VQA::FileStream(h, 7, reinterpret_cast<void *>(1), -3) == 0
		&& VQA::FileStream(h, 5, got, 1) == 0 && got[0] == 0x48);
	Check("file 7: before the start fails, 1", VQA::FileStream(h, 7, reinterpret_cast<void *>(0), -5) == 1);
	Check("file 5: more than is left, 1", VQA::FileStream(h, 7, reinterpret_cast<void *>(2), -2) == 0
		&& VQA::FileStream(h, 5, got, 4) == 1 && got[0] == 0x4E && got[1] == 0x4F);
	// 8 with a size above 0: the byte before it read, the place there.
	Check("file 8: to 6 checked", VQA::FileStream(h, 8, reinterpret_cast<void *>(0), 6) == 0
		&& VQA::FileStream(h, 5, got, 1) == 0 && got[0] == 0x46);
	Check("file 8: to 16 (the end) checked", VQA::FileStream(h, 8, reinterpret_cast<void *>(0), 16) == 0);
	Check("file 8: past the end, the byte before it missing, 1",
		VQA::FileStream(h, 8, reinterpret_cast<void *>(0), 18) == 1);
	// 8 with a size of 0 or less: the byte at it read and stepped back.
	Check("file 8: 3 before the end", VQA::FileStream(h, 8, reinterpret_cast<void *>(2), -3) == 0
		&& VQA::FileStream(h, 5, got, 1) == 0 && got[0] == 0x4D);
	Check("file 8: the start", VQA::FileStream(h, 8, reinterpret_cast<void *>(0), 0) == 0
		&& VQA::FileStream(h, 5, got, 1) == 0 && got[0] == 0x40);
	Check("file 8: the end itself, nothing to read, 1", VQA::FileStream(h, 8, reinterpret_cast<void *>(2), 0) == 1);
	Check("file 8: before the start, 1", VQA::FileStream(h, 8, reinterpret_cast<void *>(0), -2) == 1);

	Check("file 4: closed, 0", VQA::FileStream(h, 4, nullptr, 0) == 0);
	Check("file 5: closed, 1", VQA::FileStream(h, 5, got, 1) == 1);
	std::remove(Name);
	Check("file: back out", ::chdir("..") == 0);
	::rmdir(Dir);
}

// --- The readers ----------------------------------------------------------------

// VERIFIES 0x7C1130
void TestReadClip()
{
	auto const handle = Fresh();
	Bytes b;
	for (int i = 0; i < 12; ++i) {
		b.push_back(static_cast<unsigned char>(0xA0 + i));
	}
	std::memset(handle->ClipData, 0x11, sizeof handle->ClipData);
	Serve(b);
	Check("clip 7: eight read, -1", VQA::ReadClip(handle.get(), 7) == -1 && reads == std::vector<int>{8});
	Check("clip 7: the bytes", handle->ClipData[0] == 0xA0 && handle->ClipData[7] == 0xA7
		&& handle->ClipData[8] == 0x11 && handle->ClipData[9] == 0x11);
	Serve(b);
	Check("clip 10: ten, -1", VQA::ReadClip(handle.get(), 10) == -1 && reads == std::vector<int>{10}
		&& handle->ClipData[9] == 0xA9);
	Serve(Bytes(4, 0));
	Check("clip: the read fails, -4", VQA::ReadClip(handle.get(), 6) == -4);
}

Bytes Markers(unsigned count, unsigned linhSize = 8)
{
	Bytes b;
	Header(b, "LINH", linhSize);
	Le16(b, count);
	Le16(b, 3);
	Le32(b, 0x44332211);
	Header(b, "LIND", count * 4);
	for (unsigned i = 0; i < count; ++i) {
		Le16(b, 10 * i + 1);
		Le16(b, 10 * i + 9);
	}
	return b;
}

// VERIFIES 0x7C1150
void TestReadMarkers()
{
	{
		auto const handle = Fresh();
		handle->MemoryUsed = 100;
		Serve(Markers(2, 7));
		Check("markers: -1", VQA::ReadMarkers(handle.get(), 0) == -1);
		Check("markers: the header, LINH's 7 read as 8, the table", reads == std::vector<int>{8, 8, 8, 8});
		Check("markers: the LINH fields", handle->MarkerCount == 2 && handle->MarkerFlags == 3
			&& handle->LinhRest[0] == 0x11 && handle->LinhRest[3] == 0x44);
		Check("markers: 8 bytes allocated and counted", memoryCalls.size() == 2 && Allocated(0, 8)
			&& handle->MemoryUsed == 108 && handle->Markers == memoryCalls[0].Block);
		Check("markers: the table", handle->Markers != nullptr && handle->Markers[0].Start == 1
			&& handle->Markers[0].End == 9 && handle->Markers[1].Start == 11 && handle->Markers[1].End == 19);
		FreeBlocks();
	}
	{
		auto const handle = Fresh();
		Serve(Markers(0));
		Check("markers: none, -1", VQA::ReadMarkers(handle.get(), 0) == -1);
		Check("markers: none, LIND not read, nothing allocated", reads.size() == 2 && memoryCalls.empty()
			&& handle->Markers == nullptr);
	}
	{
		auto const handle = Fresh();
		Serve(Bytes(5, 0));
		Check("markers: no header, -2", VQA::ReadMarkers(handle.get(), 0) == -2);
		Bytes b = Markers(1);
		b[3] = 'X';
		Serve(b);
		Check("markers: not LINH, -4", VQA::ReadMarkers(handle.get(), 0) == -4 && reads.size() == 1);
		b = Markers(1);
		b.resize(12);
		Serve(b);
		Check("markers: LINH short, -4", VQA::ReadMarkers(handle.get(), 0) == -4);
		failAllocation = 0;
		Serve(Markers(1));
		Check("markers: no memory, -8", VQA::ReadMarkers(handle.get(), 0) == -8 && memoryCalls.size() == 1
			&& handle->MemoryUsed == 0);
		failAllocation = -1;
		b = Markers(1);
		b.resize(20);
		Serve(b);
		Check("markers: no LIND header, -2", VQA::ReadMarkers(handle.get(), 0) == -2);
		b = Markers(1);
		b[19] = 'X';
		Serve(b);
		Check("markers: not LIND, -4", VQA::ReadMarkers(handle.get(), 0) == -4);
		b = Markers(1);
		b.resize(26);
		Serve(b);
		Check("markers: LIND short, -4", VQA::ReadMarkers(handle.get(), 0) == -4);
		FreeBlocks();
	}
}

// One MFCD entry and one MFCT/MSCT type.
void Entry(Bytes & b, unsigned frame, char const * type)
{
	Le32(b, frame);
	b.insert(b.end(), type, type + 4);
	for (int i = 0; i < 16; ++i) {
		b.push_back(0);
	}
}

void Type(Bytes & b, char const * id, unsigned value4, unsigned value8)
{
	b.insert(b.end(), id, id + 4);
	Le32(b, value4);
	Le32(b, value8);
	Le32(b, 0);
}

unsigned IdOf(char const * id)
{
	return static_cast<unsigned char>(id[0]) | static_cast<unsigned>(static_cast<unsigned char>(id[1])) << 8
		| static_cast<unsigned>(static_cast<unsigned char>(id[2])) << 16
		| static_cast<unsigned>(static_cast<unsigned char>(id[3])) << 24;
}

Bytes ChunkInfo(char const * id = "MFCH")
{
	Bytes b;
	Header(b, id, 16);
	Le32(b, 7);
	Le32(b, 4);
	Le32(b, 0x0D0C0B0A);
	Le32(b, 0x11100F0E);
	Header(b, "MFCD", 7 * 0x18);
	Entry(b, 12, "CCCC");
	Entry(b, 30, "AAAA");
	Entry(b, 25, "CCCC");
	Entry(b, 15, "CCCC");
	Entry(b, 45, "CCCC");
	Entry(b, 50, "CCCC");
	Entry(b, 10, "DDDD");
	Header(b, "MFCT", 4 * 0x10);
	Type(b, "AAAA", 4, 5);
	Type(b, "BBBB", 0, 9);
	Type(b, "CCCC", 10, 2);
	Type(b, "DDDD", 50, 4);
	return b;
}

bool SlotIs(VQAChunkSlot const & slot, int count, unsigned stride)
{
	if (slot.Count != count || slot.Next != 0 || slot.Buffers == nullptr) {
		return false;
	}
	for (int i = 0; i < count; ++i) {
		if (slot.Buffers[i].Data != slot.Buffers[0].Data + i * stride || slot.Buffers[i].Frame != -1) {
			return false;
		}
	}
	return true;
}

// VERIFIES 0x7C12B0
void TestReadChunkInfo()
{
	// Markers (10, 20) and (40, 48); six frame buffers.
	VQAMarker markers[3] = {{10, 20}, {40, 48}, {100, 101}};
	{
		auto const handle = Fresh(6);
		handle->MarkerCount = 3;
		handle->Markers = markers;
		Serve(ChunkInfo());
		Check("chunk info: -1", VQA::ReadChunkInfo(handle.get(), 0) == -1);
		Check("chunk info: the MFCH fields", handle->ChunkFrameCount == 7 && handle->ChunkTypeCount == 4
			&& handle->MfhcRest[0] == 0x0A && handle->MfhcRest[7] == 0x11);
		Check("chunk info: the reads", reads == std::vector<int>{8, 16, 8, 7 * 0x18, 8, 0x40});
		Check("chunk info: the tables", handle->ChunkFrames != nullptr && handle->ChunkFrames[6].Frame == 10
			&& handle->ChunkFrames[6].Type == IdOf("DDDD") && handle->ChunkTypes != nullptr
			&& handle->ChunkTypes[2].Id == IdOf("CCCC") && handle->ChunkTypes[2].Value4 == 10);
		// AAAA: 5 / 4 + 1 = 2; its entry at 30 ends the first marker's look.
		// BBBB: none. CCCC: 5 / 10 + 1 = 1; the first marker: 12 (head 2,
		// tail 8), AAAA's 30 passed over, 25 past the end stops the look
		// before 15: 11 is not below 10; the second: 45 (head 5, tail 3),
		// 50 stops: 9 < 10, one more. DDDD: 1; its 10 is the marker's
		// start (head 0): none more.
		Check("chunk info: AAAA two buffers of 5", SlotIs(handle->ChunkSlots[0], 2, 5));
		Check("chunk info: CCCC two buffers of 2", SlotIs(handle->ChunkSlots[2], 2, 2));
		Check("chunk info: DDDD one buffer of 4", SlotIs(handle->ChunkSlots[3], 1, 4));
		Check("chunk info: BBBB none", handle->ChunkSlots[1].Count == 0);
		// 7 x 24 + 4 x 16 + 4 x 12, then per slot count x 12 and the data
		// (count x Even(stride)): 2 x 12 + 12, 2 x 12 + 4, 12 + 4.
		Check("chunk info: MemoryUsed", handle->MemoryUsed == 168 + 64 + 48 + 36 + 28 + 16);
		int const pointers = static_cast<int>(sizeof(VQAChunkBuffer));
		Check("chunk info: the allocations in order", memoryCalls.size() == 18 && Allocated(0, 168)
			&& Allocated(2, 64) && Allocated(4, static_cast<int>(sizeof(VQAChunkSlot)) * 4)
			&& Allocated(6, 2 * pointers) && Allocated(8, 12) && Allocated(10, 2 * pointers) && Allocated(12, 4)
			&& Allocated(14, pointers) && Allocated(16, 4));
		Check("chunk info: the data blocks", handle->ChunkSlots[0].Buffers[0].Data == memoryCalls[8].Block
			&& handle->ChunkSlots[2].Buffers[0].Data == memoryCalls[12].Block
			&& handle->ChunkSlots[3].Buffers[0].Data == memoryCalls[16].Block);
		FreeBlocks();
	}
	{
		// One frame buffer: (1 - 1) / interval + 1 = 1 each; no markers.
		auto const handle = Fresh(1);
		Serve(ChunkInfo());
		Check("chunk info, one buffer: -1", VQA::ReadChunkInfo(handle.get(), 0) == -1);
		Check("chunk info, one buffer: one each", SlotIs(handle->ChunkSlots[0], 1, 5)
			&& SlotIs(handle->ChunkSlots[2], 1, 2) && SlotIs(handle->ChunkSlots[3], 1, 4));
		FreeBlocks();
	}
	{
		auto const handle = Fresh();
		Serve(ChunkInfo("MFHC"));
		Check("chunk info: MFHC is not the id, -4", VQA::ReadChunkInfo(handle.get(), 0) == -4 && reads.size() == 1);
		Serve(Bytes(3, 0));
		Check("chunk info: no header, -2", VQA::ReadChunkInfo(handle.get(), 0) == -2);
		Bytes b;
		Header(b, "MFCH", 16);
		b.resize(b.size() + 16, 0);
		Serve(b);
		Check("chunk info: no frames, no types, -1", VQA::ReadChunkInfo(handle.get(), 0) == -1 && memoryCalls.empty()
			&& reads.size() == 2);
		failAllocation = 2;
		Serve(ChunkInfo());
		Check("chunk info: no memory for the slots, -8", VQA::ReadChunkInfo(handle.get(), 0) == -8);
		allocations = 0;
		failAllocation = 4;
		Serve(ChunkInfo());
		Check("chunk info: no memory for a slot's data, -8", VQA::ReadChunkInfo(handle.get(), 0) == -8);
		failAllocation = -1;
		b = ChunkInfo();
		b[24 + 8 + 7 * 0x18 + 3] = 'X';
		Serve(b);
		Check("chunk info: not MFCT, -4", VQA::ReadChunkInfo(handle.get(), 0) == -4);
		FreeBlocks();
	}
}

Bytes StreamInfo(char const * id = "MSCH")
{
	Bytes b;
	Header(b, id, 8);
	Le32(b, 2);
	Le32(b, 0x55443322);
	Header(b, "MSCT", 2 * 0x10);
	Type(b, "SSSS", 7, 1);
	Type(b, "TTTT", 4, 9);
	return b;
}

// VERIFIES 0x7C1730
void TestReadStreamInfo()
{
	{
		auto const handle = Fresh(3);
		Serve(StreamInfo());
		Check("stream info: -1", VQA::ReadStreamInfo(handle.get(), 0) == -1);
		Check("stream info: the MSCH fields", handle->StreamTypeCount == 2 && handle->MshcRest[0] == 0x22
			&& handle->MshcRest[3] == 0x55);
		Check("stream info: the reads", reads == std::vector<int>{8, 8, 8, 0x20});
		// Three buffers each of Value4 bytes: 7 (data 3 x 8) and 4 (3 x 4).
		Check("stream info: SSSS", SlotIs(handle->StreamSlots[0], 3, 7));
		Check("stream info: TTTT", SlotIs(handle->StreamSlots[1], 3, 4));
		Check("stream info: MemoryUsed", handle->MemoryUsed == 32 + 24 + 36 + 24 + 36 + 12);
		int const pointers = static_cast<int>(sizeof(VQAChunkBuffer));
		Check("stream info: the allocations", memoryCalls.size() == 12 && Allocated(0, 32)
			&& Allocated(2, static_cast<int>(sizeof(VQAChunkSlot)) * 2) && Allocated(4, 3 * pointers)
			&& Allocated(6, 24) && Allocated(8, 3 * pointers) && Allocated(10, 12));
		FreeBlocks();
	}
	{
		// No frame buffers: the slots array only.
		auto const handle = Fresh(0);
		Serve(StreamInfo());
		Check("stream info, no buffers: -1", VQA::ReadStreamInfo(handle.get(), 0) == -1);
		Check("stream info, no buffers: two allocations", memoryCalls.size() == 4 && handle->MemoryUsed == 32 + 24);
		FreeBlocks();
	}
	{
		auto const handle = Fresh();
		Serve(StreamInfo("MSHC"));
		Check("stream info: MSHC is not the id, -4", VQA::ReadStreamInfo(handle.get(), 0) == -4);
		Bytes b;
		Header(b, "MSCH", 8);
		b.resize(b.size() + 8, 0);
		Serve(b);
		Check("stream info: no types, -1", VQA::ReadStreamInfo(handle.get(), 0) == -1 && memoryCalls.empty());
		Serve(Bytes(1, 0));
		Check("stream info: no header, -2", VQA::ReadStreamInfo(handle.get(), 0) == -2);
		failAllocation = 0;
		Serve(StreamInfo());
		Check("stream info: no memory, -8", VQA::ReadStreamInfo(handle.get(), 0) == -8);
		failAllocation = -1;
		b = StreamInfo();
		b.resize(20);
		Serve(b);
		Check("stream info: no MSCT, -2", VQA::ReadStreamInfo(handle.get(), 0) == -2);
		b = StreamInfo();
		b.resize(30);
		Serve(b);
		Check("stream info: MSCT short, -4", VQA::ReadStreamInfo(handle.get(), 0) == -4);
		FreeBlocks();
	}
}

// A CINF table of frames.
Bytes Table(std::vector<unsigned> const & frames)
{
	Bytes b;
	for (unsigned f : frames) {
		Le16(b, f);
		Le32(b, 0x1000 + f);
	}
	return b;
}

// VERIFIES 0x7C19F0
void TestCodebookGroup()
{
	auto const handle = std::make_unique<VQAHandle>();
	Bytes table = Table({0, 10, 25});
	handle->CodebookInfo = table.data();
	handle->CodebookInfoCount = 3;
	struct Case
	{
		int Frame;
		int Group;
		int First;
		int Last;
	};
	// Group 0: first entry[0]; else entry[group - 1]. Last entry[group] - 1.
	Case const cases[] = {
		{0, 0, 0, -1},
		{5, 0, 0, -1},
		{9, 0, 0, -1},
		{10, 1, 0, 9},
		{24, 1, 0, 9},
		{25, 2, 10, 24},
		{99, 2, 10, 24},
		{-1, 2, 10, 24},
	};
	for (Case const & c : cases) {
		int first = 777;
		int last = 777;
		int const group = VQA::CodebookGroup(handle.get(), c.Frame, &first, &last);
		if (group != c.Group || first != c.First || last != c.Last) {
			std::printf("FAIL codebook group: frame %d -> %d (%d, %d)\n", c.Frame, group, first, last);
			++failures;
		}
	}
	int untouched = 555;
	Check("codebook group: no places asked", VQA::CodebookGroup(handle.get(), 12, nullptr, nullptr) == 1);
	Check("codebook group: only last asked", VQA::CodebookGroup(handle.get(), 12, nullptr, &untouched) == 1
		&& untouched == 9);
	// The frames are words: 0xFFFF is 65535.
	table = Table({0, 0xFFFF});
	handle->CodebookInfo = table.data();
	handle->CodebookInfoCount = 2;
	int first = 0;
	int last = 0;
	Check("codebook group: a word frame zero-extended", VQA::CodebookGroup(handle.get(), 65534, &first, &last) == 0
		&& first == 0 && last == -1 && VQA::CodebookGroup(handle.get(), 65535, &first, &last) == 1
		&& first == 0 && last == 65534);
	// One entry: group 0, last entry[0] - 1.
	table = Table({4});
	handle->CodebookInfo = table.data();
	handle->CodebookInfoCount = 1;
	Check("codebook group: one entry", VQA::CodebookGroup(handle.get(), 0, &first, &last) == 0 && first == 4
		&& last == 3);
	// No entries: -1 (nothing read when no place is asked).
	handle->CodebookInfo = nullptr;
	handle->CodebookInfoCount = 0;
	Check("codebook group: no entries, -1", VQA::CodebookGroup(handle.get(), 3, nullptr, nullptr) == -1);
	if constexpr (Fixes::Enabled) {
		// The executable reads before the (null) table here.
		first = 31;
		last = 32;
		Check("codebook group (fix): no entries, the places left",
			VQA::CodebookGroup(handle.get(), 3, &first, &last) == -1 && first == 31 && last == 32);
	}
}

Bytes CodebookInfo(unsigned count, char const * id = "CINH")
{
	Bytes b;
	Header(b, id, 8);
	Le16(b, count);
	Le16(b, 0x0102);
	Le32(b, 0x0A090807);
	Header(b, "CIND", count * 6);
	Bytes const t = Table({0, 8, 16, 24});
	b.insert(b.end(), t.begin(), t.begin() + count * 6);
	return b;
}

// VERIFIES 0x7C1A70
void TestReadCodebookInfo()
{
	{
		auto const handle = Fresh();
		Serve(CodebookInfo(3));
		Check("codebook info: -1", VQA::ReadCodebookInfo(handle.get(), 0) == -1);
		Check("codebook info: the CINH fields", handle->CodebookInfoCount == 3 && handle->CodebookInfoParts == 0x0102
			&& handle->CinhRest[0] == 0x07 && handle->CinhRest[3] == 0x0A);
		Check("codebook info: 18 bytes", reads == std::vector<int>{8, 8, 8, 18} && Allocated(0, 18)
			&& handle->MemoryUsed == 18 && handle->CodebookInfo == memoryCalls[0].Block);
		Check("codebook info: the table", handle->CodebookInfo[6] == 8 && handle->CodebookInfo[12] == 16);
		FreeBlocks();
	}
	{
		// CodebookParts set: the table not read, even with a count.
		auto const handle = Fresh();
		handle->CodebookParts = 8;
		Serve(CodebookInfo(3));
		Check("codebook info: parts set, -1", VQA::ReadCodebookInfo(handle.get(), 0) == -1 && reads.size() == 2
			&& memoryCalls.empty() && handle->CodebookInfo == nullptr && handle->CodebookInfoCount == 3);
	}
	{
		auto const handle = Fresh();
		Serve(CodebookInfo(0));
		Check("codebook info: no entries, -1", VQA::ReadCodebookInfo(handle.get(), 0) == -1 && reads.size() == 2
			&& memoryCalls.empty());
		Serve(CodebookInfo(3, "CINX"));
		Check("codebook info: not CINH, -4", VQA::ReadCodebookInfo(handle.get(), 0) == -4);
		Serve(Bytes{});
		Check("codebook info: no header, -2", VQA::ReadCodebookInfo(handle.get(), 0) == -2);
		failAllocation = 0;
		Serve(CodebookInfo(3));
		Check("codebook info: no memory, -8", VQA::ReadCodebookInfo(handle.get(), 0) == -8);
		failAllocation = -1;
		Bytes b = CodebookInfo(3);
		b[19] = 'X';
		Serve(b);
		Check("codebook info: not CIND, -4", VQA::ReadCodebookInfo(handle.get(), 0) == -4);
		FreeBlocks();
	}
}

Bytes GroupInfo(unsigned count, unsigned pinhSize = 8)
{
	Bytes b;
	Header(b, "PINH", pinhSize);
	Le16(b, count);
	for (int i = 0; i < 6; ++i) {
		b.push_back(static_cast<unsigned char>(0x61 + i));
	}
	Header(b, "PIND", count * 2);
	for (unsigned i = 0; i < count; ++i) {
		Le16(b, 5 * i);
	}
	return b;
}

// VERIFIES 0x7C1BE0
void TestReadGroupInfo()
{
	{
		auto const handle = Fresh();
		Serve(GroupInfo(3, 7));
		Check("group info: -1", VQA::ReadGroupInfo(handle.get(), 0) == -1);
		Check("group info: the PINH fields, 7 read as 8", handle->GroupCount == 3 && handle->PinhRest[0] == 0x61
			&& handle->PinhRest[5] == 0x66 && reads == std::vector<int>{8, 8, 8, 6});
		Check("group info: 6 bytes", Allocated(0, 6) && handle->MemoryUsed == 6
			&& handle->GroupStarts == memoryCalls[0].Block && handle->GroupStarts[1] == 5
			&& handle->GroupStarts[2] == 10);
		FreeBlocks();
	}
	{
		auto const handle = Fresh();
		Serve(GroupInfo(0));
		Check("group info: none, -1", VQA::ReadGroupInfo(handle.get(), 0) == -1 && reads.size() == 2
			&& memoryCalls.empty());
		Bytes b = GroupInfo(2);
		b[1] = 'X';
		Serve(b);
		Check("group info: not PINH, -4", VQA::ReadGroupInfo(handle.get(), 0) == -4);
		failAllocation = 0;
		Serve(GroupInfo(2));
		Check("group info: no memory, -8", VQA::ReadGroupInfo(handle.get(), 0) == -8);
		failAllocation = -1;
		b = GroupInfo(2);
		b[16] = 'X';
		Serve(b);
		Check("group info: not PIND, -4", VQA::ReadGroupInfo(handle.get(), 0) == -4);
		b = GroupInfo(2);
		b.resize(26);
		Serve(b);
		Check("group info: PIND short, -4", VQA::ReadGroupInfo(handle.get(), 0) == -4);
		FreeBlocks();
	}
}

} // namespace

int main()
{
	TestFileStream();
	TestReadClip();
	TestReadMarkers();
	TestReadChunkInfo();
	TestReadStreamInfo();
	TestCodebookGroup();
	TestReadCodebookInfo();
	TestReadGroupInfo();
	if (failures == 0) {
		std::printf("w27b23 vqa open: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
