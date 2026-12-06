// The VQA library's frame drawers and sound (movie/vqadrawers.cpp,
// movie/vqaaudio.cpp), wave 16b, middle range. The drawers' pictures are
// worked by hand from the disassembly's loops (in the comments); the IMA
// and Westwood ADPCM samples come from a small Python model of the two
// decoders' disassembly (/tmp/w16m/w16m_adpcm.py: the standard IMA step
// and index tables, the Westwood 2- and 4-bit delta tables, codes as the
// comments say); the sound ring by hand.
#include "movie/vqalibrary.h"
#include "runtime/fixes.h"
#include "w16m_vqafixture.h"

#include <cstdio>
#include <cstring>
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
using Pixels = std::vector<unsigned short>;

// --- 8-bit byte-table drawers ----------------------------------------------------

void TestDrawBlocks4x2()
{
	// Two blocks across, one down, a buffer 10 wide: entry 1 (0x11 ..
	// 0x18) and a solid 0x55 (high byte 0xFF); the last two columns stay.
	Bytes const book = W16m::Codebook(2);
	Bytes const pointers = {1, 0x55, 0, 0xFF};
	Bytes buffer(20, 0xEE);
	VQA::DrawBlocks4x2(book.data(), pointers.data(), buffer.data(), 2, 1, 10);
	Bytes const expected = {0x11, 0x12, 0x13, 0x14, 0x55, 0x55, 0x55, 0x55, 0xEE, 0xEE,
		0x15, 0x16, 0x17, 0x18, 0x55, 0x55, 0x55, 0x55, 0xEE, 0xEE};
	Check("4x2: the blocks", buffer == expected);
	// No rows: the high bytes start where the low ones do (no blocks
	// between them), so 0xFF bytes give solid 0xFF blocks.
	Bytes const solid = {0xFF, 0xFF};
	Bytes untouched(20, 0xEE);
	VQA::DrawBlocks4x2(book.data(), solid.data(), untouched.data(), 2, 0, 10);
	if constexpr (Fixes::Enabled) {
		// No blocks across or down: nothing drawn.
		VQA::DrawBlocks4x2(book.data(), pointers.data(), untouched.data(), 0, 1, 10);
		Check("4x2: none (fixed)", untouched == Bytes(20, 0xEE));
	} else {
		// The executable draws one row for none (none across would draw
		// four billion blocks, not run here).
		Bytes const row = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xEE, 0xEE,
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xEE, 0xEE};
		Check("4x2: no rows draws one", untouched == row);
	}
}

void TestDrawBlocks4x4()
{
	// One across, two down, 4 wide: entry 0 (bytes 1 .. 16, rows of four),
	// then a solid 0x77 block.
	Bytes book(16);
	for (int i = 0; i < 16; ++i) {
		book[static_cast<std::size_t>(i)] = static_cast<unsigned char>(i + 1);
	}
	Bytes const pointers = {0, 0x77, 0, 0xFF};
	Bytes buffer(32, 0xEE);
	VQA::DrawBlocks4x4(book.data(), pointers.data(), buffer.data(), 1, 2, 4);
	Bytes expected(32, 0x77);
	for (int i = 0; i < 16; ++i) {
		expected[static_cast<std::size_t>(i)] = static_cast<unsigned char>(i + 1);
	}
	Check("4x4: the blocks", buffer == expected);
}

void TestDrawBlocks4x8And8x4()
{
	Bytes book(64);
	for (int i = 0; i < 64; ++i) {
		book[static_cast<std::size_t>(i)] = static_cast<unsigned char>(i);
	}
	// 4x8: entry 1 is bytes 32 .. 63, eight rows of four.
	Bytes tall(32, 0xEE);
	Bytes const one = {1, 0};
	VQA::DrawBlocks4x8(book.data(), one.data(), tall.data(), 1, 1, 4);
	Bytes expected(32);
	for (int i = 0; i < 32; ++i) {
		expected[static_cast<std::size_t>(i)] = static_cast<unsigned char>(32 + i);
	}
	Check("4x8: entry 1", tall == expected);
	Bytes const solid = {0x21, 0xFF};
	VQA::DrawBlocks4x8(book.data(), solid.data(), tall.data(), 1, 1, 4);
	Check("4x8: solid", tall == Bytes(32, 0x21));
	// 8x4: two across, 16 wide; entry 0 (rows of eight) and solid 0x9A.
	Bytes wide(64, 0xEE);
	Bytes const pointers = {0, 0x9A, 0, 0xFF};
	VQA::DrawBlocks8x4(book.data(), pointers.data(), wide.data(), 2, 1, 16);
	bool ok = true;
	for (int line = 0; line < 4; ++line) {
		for (int x = 0; x < 16; ++x) {
			unsigned char const want = x < 8 ? static_cast<unsigned char>(line * 8 + x) : 0x9A;
			ok = ok && wide[static_cast<std::size_t>(line * 16 + x)] == want;
		}
	}
	Check("8x4: the blocks", ok);
}

void TestDrawHalf()
{
	Bytes book(32);
	for (int i = 0; i < 32; ++i) {
		book[static_cast<std::size_t>(i)] = static_cast<unsigned char>(i);
	}
	// 0x7C6E94: entry 1 (16 .. 31) at half size: its bytes 0, 2, 8 and 10;
	// then a solid 2x2 of 0x42.
	Bytes const pointers = {1, 0x42, 0, 0xFF};
	Bytes buffer(8, 0xEE);
	VQA::DrawBlocks4x4Half(book.data(), pointers.data(), buffer.data(), 2, 1, 4);
	Check("half: entry 1", buffer == Bytes({16, 18, 0x42, 0x42, 24, 26, 0x42, 0x42}));
	// 0x7C6F2E steps entries by 8 (the quirk): entry 1 starts at byte 8.
	Bytes odd(8, 0xEE);
	VQA::DrawBlocks4x4HalfOdd(book.data(), pointers.data(), odd.data(), 2, 1, 4);
	Check("half odd: entry 1 at 8", odd == Bytes({8, 10, 0x42, 0x42, 16, 18, 0x42, 0x42}));
}

// --- 16-bit byte-table drawers ---------------------------------------------------

// Two 16-pixel entries: pixel i is 0x100 + i.
Pixels WordBook()
{
	Pixels book(32);
	for (int i = 0; i < 32; ++i) {
		book[static_cast<std::size_t>(i)] = static_cast<unsigned short>(0x100 + i);
	}
	return book;
}

void TestDrawBlocks16()
{
	Pixels const book = WordBook();
	// Entry 1, then a solid code 0x8443: through the colour table its entry
	// 0x443 (format 2: 0x883), raw its low 15 bits (0x443).
	Bytes const pointers = {1, 0x43, 0, 0x84};
	VQA::BuildColorTable(2);
	Pixels table(32, 0xEEEE);
	VQA::DrawBlocks4x4Table(book.data(), pointers.data(), table.data(), 2, 1, 8);
	bool ok = true;
	for (int line = 0; line < 4; ++line) {
		for (int x = 0; x < 8; ++x) {
			unsigned short const want = x < 4 ? static_cast<unsigned short>(0x100 + 16 + line * 4 + x) : 0x883;
			ok = ok && table[static_cast<std::size_t>(line * 8 + x)] == want;
		}
	}
	Check("4x4 table: the blocks", ok);
	// Interlaced: lines 0 and 2 only, from the entry's rows 0 and 2.
	Pixels interlaced(32, 0xEEEE);
	VQA::DrawBlocks4x4TableInterlaced(book.data(), pointers.data(), interlaced.data(), 2, 1, 8);
	ok = true;
	for (int line = 0; line < 4; ++line) {
		for (int x = 0; x < 8; ++x) {
			unsigned short want = 0xEEEE;
			if (line == 0 || line == 2) {
				want = x < 4 ? static_cast<unsigned short>(0x100 + 16 + line * 4 + x) : 0x883;
			}
			ok = ok && interlaced[static_cast<std::size_t>(line * 8 + x)] == want;
		}
	}
	Check("4x4 interlaced: lines 0 and 2", ok);
	Pixels raw(32, 0xEEEE);
	VQA::DrawBlocks4x4Raw(book.data(), pointers.data(), raw.data(), 2, 1, 8);
	Check("4x4 raw: the solid block", raw[4] == 0x443 && raw[31] == 0x443 && raw[0] == 0x110 && raw[27] == 0x11F);
	// 4x2 raw: 8-pixel entries; entry 1 is pixels 8 .. 15.
	Pixels low(16, 0xEEEE);
	VQA::DrawBlocks4x2Raw(book.data(), pointers.data(), low.data(), 2, 1, 8);
	Check("4x2 raw: the blocks", low[0] == 0x108 && low[3] == 0x10B && low[8] == 0x10C && low[11] == 0x10F
		&& low[4] == 0x443 && low[15] == 0x443);
	VQA::FreeColorTable();
	if constexpr (Fixes::Enabled) {
		// Without a colour table the solid block is left (the executable
		// reads through a null pointer; not run in the default build).
		Pixels none(32, 0xEEEE);
		VQA::DrawBlocks4x4Table(book.data(), pointers.data(), none.data(), 2, 1, 8);
		Check("4x4 table: no table, the solid block left (fixed)", none[4] == 0xEEEE && none[0] == 0x110);
	}
}

// --- Word-stream drawers ---------------------------------------------------------

// Entry 0: 0x200 + i; entry 1: 0x8000 + i where i % 3 == 0, else 0x300 + i.
Pixels StreamBook()
{
	Pixels book(32);
	for (int i = 0; i < 16; ++i) {
		book[static_cast<std::size_t>(i)] = static_cast<unsigned short>(0x200 + i);
		book[static_cast<std::size_t>(16 + i)] = static_cast<unsigned short>(i % 3 == 0 ? 0x8000 + i : 0x300 + i);
	}
	return book;
}

void TestDrawWords()
{
	Pixels const book = StreamBook();
	// 0x7C3D60: entry 0 copied, then entry 1 with pixels of exactly 0x8000
	// left (only its pixel 0).
	Pixels const words = {0x0000, 0x2001};
	Pixels buffer(32, 0xEEEE);
	VQA::DrawWords4x4(book.data(), words.data(), buffer.data(), 2, 1, 8);
	bool ok = true;
	for (int line = 0; line < 4; ++line) {
		for (int x = 0; x < 4; ++x) {
			int const i = line * 4 + x;
			ok = ok && buffer[static_cast<std::size_t>(line * 8 + x)] == 0x200 + i;
			unsigned short const want = i == 0 ? 0xEEEE : book[static_cast<std::size_t>(16 + i)];
			ok = ok && buffer[static_cast<std::size_t>(line * 8 + 4 + x)] == want;
		}
	}
	Check("words 4x4: copy and see-through", ok);
	// A skip (0x4000) leaves a block; a word of another kind (0x6000) moves
	// nothing; then entry 1 copied whole.
	Pixels const skipping = {0x4000, 0x6000, 0x0001};
	Pixels second(32, 0xEEEE);
	VQA::DrawWords4x4(book.data(), skipping.data(), second.data(), 2, 1, 8);
	Check("words 4x4: skip, other kinds", second[0] == 0xEEEE && second[27] == 0xEEEE && second[4] == 0x8000
		&& second[5] == 0x301 && second[31] == 0x800F);
	// 0x7C4260: 4x2 blocks of 8-pixel entries (entry 1 is pixels 8 .. 15).
	Pixels const pairs = {0x0001, 0x2000};
	Pixels low(16, 0xEEEE);
	VQA::DrawWords4x2(book.data(), pairs.data(), low.data(), 2, 1, 8);
	Check("words 4x2", low[0] == 0x208 && low[3] == 0x20B && low[8] == 0x20C && low[11] == 0x20F && low[4] == 0x200
		&& low[15] == 0x207);
	// 0x748AF0: rows 0 and 2 of the block from the entry's rows 0 and 2;
	// every pixel with bit 15 is left.
	Pixels inter(32, 0xEEEE);
	VQA::DrawWords4x4Interlaced(book.data(), words.data(), inter.data(), 2, 1, 8);
	ok = true;
	for (int line = 0; line < 4; ++line) {
		for (int x = 0; x < 4; ++x) {
			int const i = line * 4 + x;
			bool const drawn = line == 0 || line == 2;
			ok = ok && inter[static_cast<std::size_t>(line * 8 + x)] == (drawn ? 0x200 + i : 0xEEEE);
			unsigned short const one = book[static_cast<std::size_t>(16 + i)];
			unsigned short const want = drawn && (one & 0x8000) == 0 ? one : 0xEEEE;
			ok = ok && inter[static_cast<std::size_t>(line * 8 + 4 + x)] == want;
		}
	}
	Check("words interlaced", ok);
	if constexpr (Fixes::Enabled) {
		// None across: the executable runs on along the buffer (not run
		// in the default build).
		Pixels none(32, 0xEEEE);
		VQA::DrawWords4x4(book.data(), words.data(), none.data(), 0, 1, 8);
		Check("words: no blocks across, nothing (fixed)", none == Pixels(32, 0xEEEE));
	}
}

// --- The ADPCM decoders ----------------------------------------------------------

void TestDecodeIMA()
{
	unsigned char state[12];
	std::memset(state, 0x5A, sizeof(state));
	VQA::ResetAdpcm(state);
	Check("adpcm: reset", std::memcmp(state, std::vector<unsigned char>(12, 0).data(), 12) == 0);
	Bytes const codes = {0x07, 0x7F, 0x8C, 0x31, 0xF0, 0x29};
	// Mono, 24 bytes of samples: 12 (the Python model).
	short mono[12] = {};
	VQA::DecodeIMA(codes.data(), mono, 16, 1, 24, state);
	short const monoWant[12] = {11, 13, -12, 44, -30, -40, -13, 44, 51, -50, -93, -27};
	Check("ima: mono", std::memcmp(mono, monoWant, sizeof(mono)) == 0);
	int sample;
	unsigned short index;
	std::memcpy(&sample, state, 4);
	std::memcpy(&index, state + 4, 2);
	Check("ima: the state kept (index x 32)", sample == -27 && index == 864);
	// Stereo, 16 bytes: four samples a channel, the right channel's codes
	// from byte 2 (16 >> 3); interleaved.
	VQA::ResetAdpcm(state);
	short stereo[8] = {};
	VQA::DecodeIMA(codes.data(), stereo, 16, 2, 16, state);
	short const stereoWant[8] = {11, -7, 13, -8, -12, -5, 44, -1};
	Check("ima: stereo", std::memcmp(stereo, stereoWant, sizeof(stereo)) == 0);
	std::memcpy(&sample, state + 6, 4);
	std::memcpy(&index, state + 10, 2);
	Check("ima: the right channel's state", sample == -1 && index == 0);
	// From a state: sample 1000, index 40.
	sample = 1000;
	index = 40 * 32;
	std::memcpy(state, &sample, 4);
	std::memcpy(state + 4, &index, 2);
	Bytes const more = {0x88, 0x17};
	short four[4] = {};
	VQA::DecodeIMA(more.data(), four, 16, 1, 8, state);
	short const fourWant[4] = {958, 920, 1441, 1664};
	std::memcpy(&index, state + 4, 2);
	Check("ima: from a state", std::memcmp(four, fourWant, sizeof(four)) == 0 && index == 1440);
	// 8-bit sound is not decoded.
	short untouched[2] = {7, 7};
	VQA::DecodeIMA(codes.data(), untouched, 8, 1, 4, state);
	Check("ima: 8-bit, nothing", untouched[0] == 7 && untouched[1] == 7);
}

void TestDecodeWW()
{
	// Four raw bytes (0x83), +3 (0xA3), -2 (0xBE), two bytes of 4-bit
	// deltas (0x41), one of 2-bit deltas (0x00), three repeats (0xC2).
	Bytes const source = {0x83, 0x10, 0x20, 0x30, 0x40, 0xA3, 0xBE, 0x41, 0x8F, 0x07, 0x00, 0xE4, 0xC2};
	Bytes samples(17, 0);
	Check("ww: bytes read", VQA::DecodeWW(source.data(), samples.data(), 17, static_cast<int>(source.size())) == 13);
	Check("ww: the samples", samples == Bytes({0x10, 0x20, 0x30, 0x40, 0x43, 0x41, 0x49, 0x49, 0x48, 0x3F, 0x3D, 0x3C,
		0x3C, 0x3D, 0x3D, 0x3D, 0x3D}));
	// Saturation of the 4-bit deltas at 0, the 5-bit delta wrapping past
	// 255, and a code whose samples run past the size (the executable
	// writes the whole run; the fix cuts it there).
	Bytes const second = {0x80, 0x02, 0x40, 0xF0, 0x80, 0xFE, 0xA5, 0x00, 0xFF};
	Bytes out(10, 0xEE);
	Check("ww: read all", VQA::DecodeWW(second.data(), out.data(), 8, static_cast<int>(second.size())) == 9);
	unsigned char const ninth = Fixes::Enabled ? 0xEE : 0x07;
	Check("ww: saturated and wrapped", out == Bytes({0x02, 0x00, 0x08, 0xFE, 0x03, 0x04, 0x05, 0x06, ninth, 0xEE}));
	if constexpr (Fixes::Enabled) {
		// Reads stop at the data's end.
		Bytes cut(8, 0xEE);
		Check("ww: the data's end (fixed)", VQA::DecodeWW(source.data(), cut.data(), 8, 3) == 3 && cut[0] == 0x10
			&& cut[1] == 0x20 && cut[2] == 0x00);
	} else {
		// The executable reads past the data's end and writes the 4-bit
		// code's four samples, two past the size.
		Bytes cut(12, 0xEE);
		Check("ww: past the data's end", VQA::DecodeWW(source.data(), cut.data(), 8, 3) == 10
			&& cut == Bytes({0x10, 0x20, 0x30, 0x40, 0x43, 0x41, 0x49, 0x49, 0x48, 0x3F, 0xEE, 0xEE}));
	}
	Bytes cut(8, 0xEE);
	Check("ww: nothing to do", VQA::DecodeWW(nullptr, cut.data(), 8, 3) == 0 && VQA::DecodeWW(source.data(), cut.data(), 0, 3) == 0);
}

// --- The sound ring --------------------------------------------------------------

struct SoundCall
{
	int Command;
	void * Data;
	int Size;
};

std::vector<SoundCall> SoundCalls;
int SoundAnswer = 0;
VQAAudioFormat LastFormat;

int SoundHandler(VQAHandle *, int command, void * data, int size)
{
	SoundCalls.push_back(SoundCall{command, data, size});
	if (command == 2) {
		LastFormat = *static_cast<VQAAudioFormat *>(data);
	}
	return SoundAnswer;
}

// A handle with a 300-byte ring of three 100-byte slots, a 64-byte chunk
// buffer and the stream fixture.
struct Ring
{
	unsigned char Buffer[300] = {};
	unsigned char Full[3] = {};
	unsigned short Plays[3] = {};
	unsigned char Chunk[64] = {};
	unsigned char Silence[100] = {};
	VQAHandle Handle;

	Ring()
	{
		Handle.Config.StreamHandler = &W16m::StreamHandler;
		Handle.Config.SoundHandler = &SoundHandler;
		Handle.Config.OptionFlags = 1;
		Handle.Config.Unknown58 = 300;
		Handle.Config.Unknown5C = 100;
		Handle.AudioBuffer = Buffer;
		Handle.AudioSlotFull = Full;
		Handle.AudioSlotPlays = Plays;
		Handle.AudioSlots = 3;
		Handle.AudioChunk = Chunk;
		Handle.AudioChunkRoom = sizeof(Chunk);
		Handle.AudioSilence = Silence;
		SoundCalls.clear();
	}
};

void TestOpenCloseAudio()
{
	Ring ring;
	VQAHandle & handle = ring.Handle;
	handle.AudioRate = 22050;
	handle.AudioChannels = 2;
	handle.AudioBits = 16;
	handle.Unknown7A4 = 5;
	SoundAnswer = 0;
	Check("open audio: -1", VQA::OpenAudio(&handle) == -1);
	Check("open audio: the format", SoundCalls.size() == 1 && SoundCalls[0].Command == 2 && SoundCalls[0].Size == 0x10
		&& LastFormat.Rate == 22050 && LastFormat.Channels == 2 && LastFormat.Bits == 16 && LastFormat.Fill == &VQA::FillAudio
		&& LastFormat.Release == &VQA::ReleaseAudio);
	Check("open audio: the ring's places", handle.Unknown7A0 == 0 && handle.Unknown7A4 == -1 && handle.Unknown7C4 == 0
		&& handle.Unknown7BC == 0x80000000u);
	SoundAnswer = -5;
	Check("open audio: refused", VQA::OpenAudio(&handle) == -5);
	SoundAnswer = 0;
	handle.AudioBuffer = nullptr;
	Check("open audio: no ring", VQA::OpenAudio(&handle) == -0xD);
	handle.AudioBuffer = ring.Buffer;
	SoundCalls.clear();
	VQA::StartAudio(&handle);
	Check("start: 4, playing", SoundCalls.back().Command == 4 && (handle.Unknown7BC & 0x40) != 0);
	VQA::PauseAudio(&handle);
	Check("pause: 6", SoundCalls.back().Command == 6 && (handle.Unknown7BC & 0x40) == 0);
	VQA::StartAudio(&handle);
	VQA::StopAudio(&handle);
	Check("stop: 7", SoundCalls.back().Command == 7 && (handle.Unknown7BC & 0x40) == 0);
	VQA::StartAudio(&handle);
	SoundCalls.clear();
	VQA::CloseAudio(&handle);
	// Stopped (7) while playing, then closed (3); the open bit stays (the
	// comparison with 1 that never matches).
	Check("close audio", SoundCalls.size() == 2 && SoundCalls[0].Command == 7 && SoundCalls[1].Command == 3
		&& handle.Unknown7BC == 0x80000000u);
}

void TestCopyAudio()
{
	Ring ring;
	VQAHandle & handle = ring.Handle;
	for (int i = 0; i < 64; ++i) {
		ring.Chunk[i] = static_cast<unsigned char>(i + 1);
	}
	// 60 bytes at 0: slot 0 .. 0, none full yet.
	handle.AudioChunkSize = 60;
	Check("copy: -1", VQA::CopyAudio(&handle) == -1);
	Check("copy: into the ring", handle.AudioWrite == 60 && ring.Buffer[0] == 1 && ring.Buffer[59] == 60 && ring.Full[0] == 0
		&& handle.AudioChunkSize == 0);
	// 50 more (from byte 10 of the chunk): 60 .. 110 passes slot 0's end.
	handle.AudioChunkSize = 60;
	handle.AudioChunkRead = 10;
	VQA::CopyAudio(&handle);
	Check("copy: slot 0 full", handle.AudioWrite == 110 && ring.Buffer[60] == 11 && ring.Full[0] == 1 && ring.Full[1] == 0
		&& handle.AudioChunkRead == 0);
	// To 250: slot 1 full.
	handle.AudioChunkSize = 64;
	VQA::CopyAudio(&handle);
	handle.AudioChunkSize = 64;
	VQA::CopyAudio(&handle);
	Check("copy: slot 1", handle.AudioWrite == 238 && ring.Full[1] == 1 && ring.Full[2] == 0);
	// 64 more ends at 302, slot 0 (full): the ring is full.
	handle.AudioChunkSize = 64;
	Check("copy: full", VQA::CopyAudio(&handle) == -11 && handle.AudioWaits == 1 && handle.AudioWrite == 238);
	// Slot 0 played: the chunk wraps, 62 bytes at the end and 2 at the start.
	ring.Full[0] = 0;
	Check("copy: wrapped", VQA::CopyAudio(&handle) == -1 && handle.AudioWrite == 2 && ring.Buffer[238] == 1
		&& ring.Buffer[299] == 62 && ring.Buffer[0] == 63 && ring.Buffer[1] == 64 && ring.Full[2] == 1 && ring.Full[0] == 0);
	// Without sound nothing is copied.
	handle.Config.OptionFlags = 0;
	handle.AudioChunkSize = 10;
	Check("copy: no sound", VQA::CopyAudio(&handle) == -1 && handle.AudioChunkSize == 10);
}

void TestFillAndRelease()
{
	Ring ring;
	VQAHandle & handle = ring.Handle;
	ring.Full[0] = 1;
	ring.Full[1] = 1;
	handle.Unknown7A4 = -1;
	// Slot 0, then slot 1, then silence (slot 2 is empty).
	Check("fill: slot 0", VQA::FillAudio(&handle) == 100 && SoundCalls.back().Command == 5
		&& SoundCalls.back().Data == ring.Buffer && SoundCalls.back().Size == 100);
	Check("fill: the release place", handle.Unknown7A4 == 0 && handle.AudioReleaseAt == 0 && handle.Unknown7A0 == 1
		&& handle.Unknown7C4 == 100);
	VQA::FillAudio(&handle);
	Check("fill: slot 1", SoundCalls.back().Data == ring.Buffer + 100 && handle.Unknown7A0 == 2 && handle.Unknown7C4 == 200);
	Check("fill: silence", VQA::FillAudio(&handle) == 100 && SoundCalls.back().Data == ring.Silence
		&& (handle.Unknown7BC & 0x80) != 0 && handle.Unknown38 == 1 && ring.Plays[1] == 1 && handle.Unknown7A0 == 2);
	// Releases: slot 0 (slot 1 follows), slot 1's silence, slot 1.
	Check("release: slot 0", VQA::ReleaseAudio(&handle, ring.Buffer) == -1 && ring.Full[0] == 0
		&& handle.AudioReleaseAt == 100 && handle.Unknown7A4 == 1);
	Check("release: the silence", VQA::ReleaseAudio(&handle, ring.Buffer + 100) == -1 && ring.Plays[1] == 0 && ring.Full[1] == 1);
	Check("release: slot 1", VQA::ReleaseAudio(&handle, ring.Silence) == -1 && ring.Full[1] == 0 && handle.Unknown7A4 == -1);
	Check("release: nothing held", VQA::ReleaseAudio(&handle, ring.Buffer + 100) == -0x14);
	Check("release: a stranger", VQA::ReleaseAudio(&handle, ring.Buffer + 7) == -0x13);
	// The last sound in: the rest up to the write place, then drained.
	handle.Unknown7BC = 0x100;
	handle.AudioWrite = 250;
	Check("fill: the rest", VQA::FillAudio(&handle) == 50 && SoundCalls.back().Data == ring.Buffer + 200
		&& (handle.Unknown7BC & 0x200) != 0);
	Check("fill: drained", VQA::FillAudio(&handle) == 0);
}

void TestReadSound()
{
	Ring ring;
	VQAHandle & handle = ring.Handle;
	// Three chunks' bodies one after another: 40 bytes, 201 bytes (padded),
	// 6 bytes.
	W16m::ByteList file;
	for (int i = 0; i < 40; ++i) {
		file.push_back(static_cast<unsigned char>(i));
	}
	for (int i = 0; i < 202; ++i) {
		file.push_back(static_cast<unsigned char>(0x80 + (i & 0x3F)));
	}
	for (int i = 0; i < 6; ++i) {
		file.push_back(0xAA);
	}
	W16m::Use(file);
	Check("sound: a frame's", VQA::ReadSound(&handle, 40) == -1 && handle.AudioChunkSize == 40 && ring.Chunk[39] == 39);
	// Bigger than the chunk buffer with nothing written yet: into the ring,
	// its whole slots marked.
	Check("sound: ahead", VQA::ReadSound(&handle, 201) == -1 && handle.AudioWrite == 201 && ring.Buffer[0] == 0x80
		&& ring.Full[0] == 1 && ring.Full[1] == 1 && ring.Full[2] == 0 && W16m::Stream.Place == 242);
	// Sound off: skipped.
	handle.AudioBuffer = nullptr;
	Check("sound: skipped", VQA::ReadSound(&handle, 5) == -1 && W16m::Stream.Place == 248);
}

void TestReadSoundCodecs()
{
	Ring ring;
	VQAHandle & handle = ring.Handle;
	// SND1: 17 samples from 13 bytes (the header words 17 and 13), the
	// chunk 17 bytes (padded to 18).
	W16m::ByteList file = W16m::Words({17, 13});
	W16m::ByteList const packed = {0x83, 0x10, 0x20, 0x30, 0x40, 0xA3, 0xBE, 0x41, 0x8F, 0x07, 0x00, 0xE4, 0xC2, 0};
	file.insert(file.end(), packed.begin(), packed.end());
	// Raw: the words equal.
	W16m::ByteList const raw = W16m::Words({4, 4});
	file.insert(file.end(), raw.begin(), raw.end());
	for (unsigned char b : {9, 8, 7, 6}) {
		file.push_back(b);
	}
	// SND2: six bytes of codes.
	for (unsigned char b : {0x07, 0x7F, 0x8C, 0x31, 0xF0, 0x29}) {
		file.push_back(b);
	}
	W16m::Use(file);
	Check("ww chunk: -1", VQA::ReadSoundWW(&handle, 17) == -1);
	Check("ww chunk: decoded", handle.AudioChunkSize == 17 && ring.Chunk[0] == 0x10 && ring.Chunk[4] == 0x43
		&& ring.Chunk[9] == 0x3F && ring.Chunk[16] == 0x3D);
	Check("ww chunk: raw", VQA::ReadSoundWW(&handle, 8) == -1 && handle.AudioChunkSize == 4 && ring.Chunk[0] == 9
		&& ring.Chunk[3] == 6);
	handle.AudioBits = 16;
	handle.AudioChannels = 1;
	VQA::ResetAdpcm(handle.AdpcmState);
	// Six bytes of codes make (16 >> 2) * 6 = 24 bytes of samples.
	Check("ima chunk: -1", VQA::ReadSoundIMA(&handle, 6) == -1 && handle.AudioChunkSize == 24);
	short samples[12];
	std::memcpy(samples, ring.Chunk, sizeof(samples));
	Check("ima chunk: decoded", samples[0] == 11 && samples[3] == 44 && samples[11] == -27);
	// A chunk shorter than its header (the deliberate failure).
	W16m::Use(W16m::Words({1, 1}));
	Check("ww chunk: too short", VQA::ReadSoundWW(&handle, 2) == -4);
}

} // namespace

int main()
{
	// VERIFIES 0x7C6D40
	TestDrawBlocks4x2();
	// VERIFIES 0x7C6DD6
	TestDrawBlocks4x4();
	// VERIFIES 0x7C7174
	// VERIFIES 0x7C726A
	TestDrawBlocks4x8And8x4();
	// VERIFIES 0x7C6E94
	// VERIFIES 0x7C6F2E
	TestDrawHalf();
	// VERIFIES 0x7C6B70
	// VERIFIES 0x7C6C79
	// VERIFIES 0x7C6FC8
	// VERIFIES 0x7C70C4
	TestDrawBlocks16();
	// VERIFIES 0x7C3D60
	// VERIFIES 0x7C4260
	// VERIFIES 0x748AF0
	TestDrawWords();
	// VERIFIES 0x7C7350
	// VERIFIES 0x7C7371
	TestDecodeIMA();
	// VERIFIES 0x7C7F20
	TestDecodeWW();
	// VERIFIES 0x7BD170
	// VERIFIES 0x7BD210
	// VERIFIES 0x7BD270
	// VERIFIES 0x7BD290
	// VERIFIES 0x7BD2B0
	TestOpenCloseAudio();
	// VERIFIES 0x7BD2D0
	TestCopyAudio();
	// VERIFIES 0x7BD470
	// VERIFIES 0x7BD5C0
	TestFillAndRelease();
	// VERIFIES 0x7C2180
	TestReadSound();
	// VERIFIES 0x7C2250
	// VERIFIES 0x7C2410
	TestReadSoundCodecs();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
