// Wave 16v's VQA library leaves (movie/vqalibrary.h: DefaultMemoryHandler,
// ReadFrameInfo, IsMarkerStart, FrameGroup, MakeDrawBuffer) and the LCW
// decoder (movie/lcw.h). The LCW outputs come from a small Python model of
// the disassembly (the commands decoded one by one: "XY", a short copy of
// 4 from 2 back, a run of three 'Z', 4 from place 1, 2 from place 6); the
// rest by hand.
// VERIFIES 0x7C81DB
// VERIFIES 0x7BE5D0
// VERIFIES 0x7C1D40
// VERIFIES 0x7C04E0
// VERIFIES 0x7C06B0
// VERIFIES 0x7BE4A0
#include "movie/lcw.h"
#include "movie/vqalibrary.h"
#include "runtime/fixes.h"

#include <cstdio>
#include <cstring>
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

void TestLCW()
{
	unsigned char const absolute[] = {0x82, 'X', 'Y', 0x10, 0x02, 0xFE, 0x03, 0x00, 'Z', 0xC1, 0x01, 0x00,
		0xFF, 0x02, 0x00, 0x06, 0x00, 0x80};
	unsigned char out[32];
	std::memset(out, '.', sizeof out);
	int const n = LCW_Uncompress(absolute, out, 100 > 32 ? 32 : 100);
	Check("lcw: the whole stream", n == 15 && std::memcmp(out, "XYXYXYZZZYXYXZZ", 15) == 0 && out[15] == '.');
	std::memset(out, '.', sizeof out);
	Check("lcw: held to the size", LCW_Uncompress(absolute, out, 5) == 5 && std::memcmp(out, "XYXYX.", 6) == 0);
	std::memset(out, '.', sizeof out);
	Check("lcw: a negative size writes nothing", LCW_Uncompress(absolute, out, -3) == 0 && out[0] == '.');
	Check("lcw: size 0", LCW_Uncompress(absolute, out, 0) == 0 && out[0] == '.');

	unsigned char const relative[] = {0x00, 0x82, 'A', 'B', 0xC0, 0x02, 0x00, 0x80};
	std::memset(out, '.', sizeof out);
	Check("lcw: the relative form", LCW_Uncompress(relative, out, 32) == 5 && std::memcmp(out, "ABABA.", 6) == 0);
	unsigned char const relativeLong[] = {0x00, 0x81, 'Q', 0xFF, 0x04, 0x00, 0x01, 0x00, 0x80};
	std::memset(out, '.', sizeof out);
	Check("lcw: a long relative copy", LCW_Uncompress(relativeLong, out, 32) == 5 && std::memcmp(out, "QQQQQ.", 6) == 0);
	// The run is cut to what is left (3 of 5).
	unsigned char const run[] = {0xFE, 0x05, 0x00, 'R', 0x80};
	std::memset(out, '.', sizeof out);
	Check("lcw: a run held to the size", LCW_Uncompress(run, out, 3) == 3 && std::memcmp(out, "RRR.", 4) == 0);
}

struct StreamCall
{
	int Command;
	void * Buffer;
	int Size;
};
std::vector<StreamCall> Calls;
int StreamAnswer = 0;

int RecordStream(VQAHandle *, int command, void * buffer, int size)
{
	Calls.push_back(StreamCall{command, buffer, size});
	return StreamAnswer;
}

std::vector<StreamCall> MemoryCalls;
bool MemoryFails = false;
unsigned char Block[64];

void * RecordMemory(VQAHandle *, int command, void * block, int size)
{
	MemoryCalls.push_back(StreamCall{command, block, size});
	if (command == 2) {
		return MemoryFails ? nullptr : Block;
	}
	return block;
}

void TestHandlers()
{
	void * const block = VQA::DefaultMemoryHandler(nullptr, 2, nullptr, 16);
	Check("memory: 2 allocates", block != nullptr);
	Check("memory: 4 and 5 answer the block", VQA::DefaultMemoryHandler(nullptr, 4, block, 16) == block
		&& VQA::DefaultMemoryHandler(nullptr, 5, block, 16) == block);
	int limit = 7;
	Check("memory: 6 means no limit", VQA::DefaultMemoryHandler(nullptr, 6, &limit, 0) == nullptr && limit == -1);
	Check("memory: others answer null", VQA::DefaultMemoryHandler(nullptr, 1, block, 0) == nullptr
		&& VQA::DefaultMemoryHandler(nullptr, 9, block, 0) == nullptr);
	Check("memory: 3 frees", VQA::DefaultMemoryHandler(nullptr, 3, block, 0) == nullptr);

	VQAHandle handle;
	handle.Config.StreamHandler = RecordStream;
	unsigned offsets[4] = {};
	Calls.clear();
	Check("frame info: skipped without a table", VQA::ReadFrameInfo(&handle, 9) == -1 && Calls.size() == 1
		&& Calls[0].Command == 7 && Calls[0].Buffer == reinterpret_cast<void *>(1) && Calls[0].Size == 10);
	StreamAnswer = 1;
	Check("frame info: a failed skip", VQA::ReadFrameInfo(&handle, 8) == -6 && Calls[1].Size == 8);
	handle.FrameOffsets = offsets;
	Check("frame info: a failed read", VQA::ReadFrameInfo(&handle, 16) == -4 && Calls[2].Command == 5
		&& Calls[2].Buffer == offsets && Calls[2].Size == 16);
	StreamAnswer = 0;
	Check("frame info: read", VQA::ReadFrameInfo(&handle, 15) == -1 && Calls[3].Size == 16);
}

void TestMarkersAndGroups()
{
	VQAHandle handle;
	VQAMarker markers[2] = {{5, 9}, {12, 20}};
	handle.Markers = markers;
	Check("marker start: frame 0 always", VQA::IsMarkerStart(&handle, 0) == 1);
	Check("marker start: no markers", VQA::IsMarkerStart(&handle, 5) == 0);
	handle.MarkerCount = 2;
	Check("marker start: flags not set", VQA::IsMarkerStart(&handle, 5) == 0);
	handle.MarkerFlags = 2;
	Check("marker start: a marker's start", VQA::IsMarkerStart(&handle, 12) == 1 && VQA::IsMarkerStart(&handle, 5) == 1);
	Check("marker start: not its end", VQA::IsMarkerStart(&handle, 9) == 0 && VQA::IsMarkerStart(&handle, -1) == 0);

	unsigned short starts[3] = {0, 10, 25};
	handle.GroupStarts = starts;
	handle.GroupCount = 3;
	handle.Frames = 40;
	int first = -7;
	int last = -7;
	VQA::FrameGroup(&handle, 12, &first, &last);
	Check("group: the middle one", first == 10 && last == 24);
	VQA::FrameGroup(&handle, 0, &first, &last);
	Check("group: the first", first == 0 && last == 9);
	VQA::FrameGroup(&handle, 30, &first, &last);
	Check("group: the last ends at Frames", first == 25 && last == 40);
	VQA::FrameGroup(&handle, -5, &first, nullptr);
	Check("group: before all: the last", first == 25);
	last = -7;
	VQA::FrameGroup(&handle, 3, nullptr, &last);
	Check("group: only the last frame asked", last == 9);
	handle.GroupCount = 1;
	VQA::FrameGroup(&handle, 3, &first, &last);
	Check("group: one group", first == 0 && last == 40);
	// With no groups the executable reads the word before the table.
	unsigned short padded[4] = {77, 0, 10, 25};
	handle.GroupStarts = padded + 1;
	handle.GroupCount = 0;
	first = -7;
	last = -7;
	VQA::FrameGroup(&handle, 3, &first, &last);
	if constexpr (Fixes::Enabled) {
		Check("group: none (fixed): nothing stored", first == -7 && last == -7);
	} else {
		Check("group: none: the word before, Frames", first == 77 && last == 40);
	}
}

void TestDrawBuffer()
{
	VQAHandle handle;
	handle.Config.MemoryHandler = RecordMemory;
	handle.ImageWidth = 8;
	handle.ImageHeight = 4;
	handle.X = 2;
	handle.Y = 1;
	handle.Config.Unknown20 = -1;
	handle.Config.Unknown24 = -1;
	handle.Config.Unknown28 = 0;
	handle.Config.Unknown2C = 0;

	// No buffer and no 0x1 flag.
	Check("draw buffer: none to take", VQA::MakeDrawBuffer(&handle) == -9 && handle.Flags == 0);

	// The library makes one: the image plus the header's place (10 x 5),
	// 16-bit colour mode 1 doubles it.
	handle.Config.DrawFlags = 0x1 | 0x8;
	handle.HeaderColorMode = 1;
	std::memset(Block, 0xEE, sizeof Block);
	MemoryCalls.clear();
	Check("draw buffer: made", VQA::MakeDrawBuffer(&handle) == -1);
	Check("draw buffer: allocated and locked", MemoryCalls.size() == 2 && MemoryCalls[0].Command == 2
		&& MemoryCalls[0].Size == 100 && MemoryCalls[1].Command == 4 && MemoryCalls[1].Buffer == Block
		&& MemoryCalls[1].Size == 100);
	Check("draw buffer: zero-filled", Block[0] == 0 && Block[99] == 0);
	Check("draw buffer: kept", handle.OwnBuffer == Block && handle.OwnWidth == 10 && handle.OwnHeight == 5
		&& handle.MemoryUsed == 100 && (handle.Flags & 0x30) == 0x30);
	Check("draw buffer: handed to SetDrawBuffer", handle.DrawBuffer == Block && handle.DrawWidth == 10
		&& handle.DrawHeight == 5);

	// The configuration's size and buffer: nothing allocated; the place
	// does not count with an own size.
	VQAHandle given;
	unsigned char mine[8 * 3];
	given.Config.MemoryHandler = RecordMemory;
	given.Config.DrawFlags = 0x1 | 0x8;
	given.Config.Unknown1C = mine;
	given.Config.Unknown20 = 8;
	given.Config.Unknown24 = 3;
	given.Config.Unknown28 = 0;
	given.Config.Unknown2C = 0;
	given.X = 2;
	MemoryCalls.clear();
	Check("draw buffer: the configuration's", VQA::MakeDrawBuffer(&given) == -1 && MemoryCalls.empty()
		&& given.DrawBuffer == mine && given.DrawWidth == 8 && given.DrawHeight == 3 && (given.Flags & 0x30) == 0x10);
	// Only one of the two set: the image's size.
	given.Config.Unknown24 = -1;
	given.ImageWidth = 6;
	given.ImageHeight = 2;
	given.Flags = 0;
	Check("draw buffer: half a size counts as none", VQA::MakeDrawBuffer(&given) == -1 && given.DrawWidth == 8
		&& given.DrawHeight == 2);

	// The allocation fails.
	VQAHandle failing;
	failing.Config.MemoryHandler = RecordMemory;
	failing.Config.DrawFlags = 0x1;
	failing.ImageWidth = 4;
	failing.ImageHeight = 4;
	MemoryFails = true;
	Check("draw buffer: no memory", VQA::MakeDrawBuffer(&failing) == -8 && failing.Flags == 0 && failing.MemoryUsed == 0);
	MemoryFails = false;
}

} // namespace

int main()
{
	TestLCW();
	TestHandlers();
	TestMarkersAndGroups();
	TestDrawBuffer();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
