// The game's LCW codec (LCW_Comp, LCW_Uncomp) and the LCWPipe / LCWStraw
// block streams (wave 16b, middle range). The small packed streams are
// worked out by hand from the compressor's rules (written next to each);
// the block streams come from a model, LCW_Comp run block by block behind
// each block's 4-byte header; counts and fields by hand.
#include "movie/lcw.h"
#include "runtime/fixes.h"
#include "runtime/lcwpipe.h"

#include <cstdio>
#include <cstring>
#include <utility>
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

Bytes Pack(Bytes const & data)
{
	Bytes out(static_cast<size_t>(LCW_Worst_Size(static_cast<int>(data.size()))));
	int const size = LCW_Comp(data.data(), out.data(), static_cast<int>(data.size()));
	out.resize(static_cast<size_t>(size));
	return out;
}

Bytes Text(char const * text)
{
	return Bytes(text, text + std::strlen(text));
}

// An 8-aligned output buffer, filled with '.'.
struct Output
{
	alignas(8) unsigned char Data[256];
	Output()
	{
		std::memset(Data, '.', sizeof(Data));
	}
};

int Unpack(Bytes const & stream, Output & out, int room = 256)
{
	return LCW_Uncomp(stream.data(), static_cast<int>(stream.size()), out.Data, room);
}

bool Same(Output const & out, char const * text)
{
	return std::memcmp(out.Data, text, std::strlen(text)) == 0;
}

void TestComp()
{
	// "ABCABCABC": A, B, C as one literal (0x81 grown to 0x83), then 6
	// bytes 3 back: ((6 - 3) << 4) | 0, 3. The end mark.
	Check("comp: relative copy", Pack(Text("ABCABCABC")) == Bytes({0x83, 'A', 'B', 'C', 0x30, 0x03, 0x80}));

	// "abcQabcRabc": abcQ literal, abc 4 back, R a new literal, then abc
	// again: places 0 and 4 match 3 bytes each and the later one wins
	// (4 back, not 8).
	Check("comp: the last match of a length wins", Pack(Text("abcQabcRabc"))
		== Bytes({0x84, 'a', 'b', 'c', 'Q', 0x00, 0x04, 0x81, 'R', 0x00, 0x04, 0x80}));

	// 100 'Z': the literal Z, then a run to the end, which stops a byte
	// short (98 = 0x62), then that byte as a new literal.
	Bytes zs(100, 'Z');
	Check("comp: fill, a byte short at the end", Pack(zs)
		== Bytes({0x81, 'Z', 0xFE, 0x62, 0x00, 'Z', 0x81, 'Z', 0x80}));

	// 0 .. 19 twice: a literal of 20 (0x94), then 20 bytes from place 0,
	// longer than 10: (20 - 3) | 0xC0 = 0xD1 and the place.
	Bytes twenty;
	for (int i = 0; i < 20; ++i) {
		twenty.push_back(static_cast<unsigned char>(i));
	}
	Bytes twice = twenty;
	twice.insert(twice.end(), twenty.begin(), twenty.end());
	Bytes expected{0x94};
	expected.insert(expected.end(), twenty.begin(), twenty.end());
	expected.insert(expected.end(), {0xD1, 0x00, 0x00, 0x80});
	Check("comp: absolute copy", Pack(twice) == expected);

	// 0 .. 69 twice: literals of 63 (0xBF) and 7 (0x87), then 70 bytes
	// from place 0: 0xFF, 70, 0.
	Bytes seventy;
	for (int i = 0; i < 70; ++i) {
		seventy.push_back(static_cast<unsigned char>(i));
	}
	Bytes twiceLong = seventy;
	twiceLong.insert(twiceLong.end(), seventy.begin(), seventy.end());
	Bytes expectedLong{0xBF};
	expectedLong.insert(expectedLong.end(), seventy.begin(), seventy.begin() + 63);
	expectedLong.push_back(0x87);
	expectedLong.insert(expectedLong.end(), seventy.begin() + 63, seventy.end());
	expectedLong.insert(expectedLong.end(), {0xFF, 70, 0x00, 0x00, 0x00, 0x80});
	Check("comp: long copy, literal rolls over at 63", Pack(twiceLong) == expectedLong);

	// A fill in the middle: x, 70 'q', y. The run is 70 (0x46) bytes.
	Bytes middle{'x'};
	middle.insert(middle.end(), 70, 'q');
	middle.push_back('y');
	Check("comp: fill then a new literal", Pack(middle)
		== Bytes({0x81, 'x', 0xFE, 0x46, 0x00, 'q', 0x81, 'y', 0x80}));

	// One byte and none: the executable packs past the source; with the
	// fix the literal and the end mark, the end mark alone.
	if constexpr (Fixes::Enabled) {
		unsigned char out[8] = {};
		unsigned char const one = 'k';
		Check("comp: one byte (fix)", LCW_Comp(&one, out, 1) == 3 && out[0] == 0x81 && out[1] == 'k' && out[2] == 0x80);
		Check("comp: no byte (fix)", LCW_Comp(&one, out, 0) == 1 && out[0] == 0x80);
	}
}

void TestUncomp()
{
	// Round trips of the streams above.
	Bytes const sources[] = {Text("ABCABCABC"), Text("abcQabcRabc"), Bytes(100, 'Z')};
	for (Bytes const & source : sources) {
		Output out;
		Check("uncomp: round trip", Unpack(Pack(source), out) == static_cast<int>(source.size())
			&& std::memcmp(out.Data, source.data(), source.size()) == 0);
	}

	// A relative copy overlapping what it writes: A then 3 from 1 back.
	{
		Output out;
		Check("uncomp: overlapping copy", Unpack(Bytes({0x81, 'A', 0x00, 0x01, 0x80}), out) == 4 && Same(out, "AAAA."));
	}

	// The fill on a 4-byte boundary, 9 bytes: four, then eight more at
	// once (to byte 12), then the count stands at 9.
	{
		Output out;
		Check("uncomp: fill writes past its count", Unpack(Bytes({0xFE, 0x09, 0x00, 'Z', 0x80}), out) == 9
			&& Same(out, "ZZZZZZZZZZZZ."));
	}

	// Quirk kept: one byte filled at place 1 writes 1 .. 3 (to the 4-byte
	// boundary), then rewrites 0 .. 1 (from the boundary before): the
	// literal a is lost. The next command writes on at place 2.
	{
		Output out;
		Check("uncomp: short fill rewrites the bytes before", Unpack(Bytes({0x81, 'a', 0xFE, 0x01, 0x00, 'Z', 0x81, 'q', 0x80}), out) == 3
			&& Same(out, "ZZqZ."));
	}

	// A fill of 2 at place 4 (on a boundary): writes 4 .. 7 then the
	// count stands at 6; the rest are past it.
	{
		Output out;
		Check("uncomp: fill shorter than four", Unpack(Bytes({0x84, 'a', 'b', 'c', 'd', 0xFE, 0x02, 0x00, 'Z', 0x80}), out) == 6
			&& Same(out, "abcdZZZZ."));
	}

	// Absolute copies: 0xC0 (3 + low bits) from place 1, overlapping what
	// it writes (y z, then the y just written), and 0xFF (word count).
	{
		Output out;
		Check("uncomp: absolute copy", Unpack(Bytes({0x83, 'x', 'y', 'z', 0xC0, 0x01, 0x00, 0xFF, 0x02, 0x00, 0x00, 0x00, 0x80}), out) == 8
			&& Same(out, "xyzyzyxy."));
	}

	// Damaged streams: with the fixes each stops where it is (the
	// executable trusts the stream; not run in the default build).
	if constexpr (Fixes::Enabled) {
		{
			Output out;
			Check("guard: relative copy before the start", Unpack(Bytes({0x81, 'a', 0x00, 0x05, 0x80}), out) == 1 && Same(out, "a."));
		}
		{
			Output out;
			Check("guard: literal past the room", Unpack(Bytes({0x81, 'a', 0x83, 'b', 'c', 'd', 0x80}), out, 3) == 1);
		}
		{
			Output out;
			Check("guard: absolute copy from past the room", Unpack(Bytes({0x81, 'a', 0xC0, 0x10, 0x00, 0x80}), out, 16) == 1);
		}
		{
			Output out;
			Check("guard: fill past the room", Unpack(Bytes({0xFE, 0x20, 0x00, 'Z', 0x80}), out, 16) == 0 && out.Data[0] == '.');
		}
		{
			Output out;
			Check("guard: stream without its end", Unpack(Bytes({0x82, 'a', 'b', 0xFE, 0x05}), out) == 2 && Same(out, "ab."));
		}
		{
			Output out;
			Check("guard: literal cut short", Unpack(Bytes({0x85, 'a', 'b'}), out) == 0);
		}
	}
}

// The end of a pipe chain: keeps what it is given.
class Sink : public Pipe
{
public:
	int Put(void const * source, int length) override
	{
		++Puts;
		if (source != nullptr && length > 0) {
			unsigned char const * from = static_cast<unsigned char const *>(source);
			Data.insert(Data.end(), from, from + length);
		}
		return length;
	}
	int Flush() override
	{
		++Flushes;
		return 7;
	}

	Bytes Data;
	int Puts = 0;
	int Flushes = 0;
};

// The start of a straw chain: hands out its bytes.
class Source : public Straw
{
public:
	explicit Source(Bytes data)
		: Data(std::move(data))
	{
	}
	int Get(void * buffer, int length) override
	{
		int left = static_cast<int>(Data.size()) - At;
		int count = length < left ? length : left;
		if (count > 0) {
			std::memcpy(buffer, Data.data() + At, static_cast<size_t>(count));
			At += count;
		}
		return count < 0 ? 0 : count;
	}

	Bytes Data;
	int At = 0;
};

constexpr int Block = 256;

// 868 bytes: three whole blocks and 100 more, packing well.
Bytes Sample()
{
	Bytes data(3 * Block + 100);
	unsigned seed = 777;
	for (size_t i = 0; i < data.size(); ++i) {
		if (i % 50 < 8) {
			seed = seed * 1103515245u + 12345u;
			data[i] = static_cast<unsigned char>(seed >> 16);
		} else if (i % 50 < 30) {
			data[i] = static_cast<unsigned char>(i % 5);
		} else {
			data[i] = 0;
		}
	}
	return data;
}

Bytes Blocks(Bytes const & data, std::vector<int> * sizes = nullptr)
{
	Bytes out;
	for (size_t at = 0; at < data.size(); at += Block) {
		int length = static_cast<int>(data.size() - at) < Block ? static_cast<int>(data.size() - at) : Block;
		Bytes packed = Pack(Bytes(data.begin() + static_cast<long>(at), data.begin() + static_cast<long>(at) + length));
		int size = static_cast<int>(packed.size());
		out.insert(out.end(), {static_cast<unsigned char>(size), static_cast<unsigned char>(size >> 8),
			static_cast<unsigned char>(length), static_cast<unsigned char>(length >> 8)});
		out.insert(out.end(), packed.begin(), packed.end());
		if (sizes != nullptr) {
			sizes->push_back(size);
		}
	}
	return out;
}

void TestConstruction()
{
	LCWPipe small(0, Block);
	Check("pipe: margin at least 0x80", small.SafetyMargin == 0x80 && small.BlockSize == Block && small.Control == 0
		&& small.Buffer != nullptr && small.Buffer2 != nullptr && small.BlockHeader.CompCount == 0xFFFF);
	LCWPipe big(1, 0x10000);
	Check("pipe: margin a 128th and one", big.SafetyMargin == 0x201);
	LCWStraw overlay(1, 0x2000);
	Check("straw: margin a 128th and one, no floor", overlay.SafetyMargin == 65 && overlay.Buffer != nullptr
		&& overlay.Buffer2 == nullptr);
	LCWStraw packing(0, Block);
	Check("straw 0: both buffers", packing.SafetyMargin == 3 && packing.Buffer2 != nullptr);
	LCWStraw other(2, Block);
	Check("straw 2: no Buffer2", other.Buffer2 == nullptr);

	Sink sink;
	Pipe * pipe = new LCWPipe(0, Block);
	pipe->Put_To(&sink);
	Bytes data = Sample();
	Check("pipe: a short put is held", pipe->Put(data.data(), 10) == 0);
	delete pipe;
	Check("pipe destructor: unchained, nothing put", sink.ChainFrom == nullptr && sink.Data.empty());

	Source source(data);
	Straw * straw = new LCWStraw(1, Block);
	straw->Get_From(&source);
	delete straw;
	Check("straw destructor: unchained", source.ChainFrom == nullptr);
}

void TestPipe()
{
	Bytes data = Sample();
	std::vector<int> sizes;
	Bytes stream = Blocks(data, &sizes);
	Check("model: four blocks, packed small", sizes.size() == 4 && sizes[0] < Block && sizes[3] < 100);

	LCWPipe pipe(0, Block);
	Sink sink;
	pipe.Put_To(&sink);
	Check("put 100: held", pipe.Put(data.data(), 100) == 0 && pipe.Counter == 100);
	Check("put 600: two blocks", pipe.Put(data.data() + 100, 600) == 4 + sizes[0] + 4 + sizes[1] && pipe.Counter == 188);
	Check("put 168: one block", pipe.Put(data.data() + 700, 168) == 4 + sizes[2] && pipe.Counter == 100);
	Check("flush: the tail and the sink's answer", pipe.Flush() == 4 + sizes[3] + 7 && pipe.Counter == 0);
	Check("flush: the tail's header", pipe.BlockHeader.CompCount == sizes[3] && pipe.BlockHeader.UncompCount == 100);
	Check("packed stream as the model", sink.Data == stream);
	Check("put null: passed on", pipe.Put(nullptr, 5) == 5 && pipe.Put(data.data(), 0) == 0);

	LCWPipe unpack(1, Block);
	Sink plain;
	unpack.Put_To(&plain);
	int total = 0;
	int step = 3;
	for (size_t at = 0; at < stream.size();) {
		int count = static_cast<int>(stream.size() - at) < step ? static_cast<int>(stream.size() - at) : step;
		total += unpack.Put(stream.data() + at, count);
		at += static_cast<size_t>(count);
		step = step % 13 + 1;
	}
	Check("unpacked: the bytes and the count", plain.Data == data && total == static_cast<int>(data.size()));
	Check("unpacked: no block open", unpack.Counter == 0 && unpack.BlockHeader.CompCount == 0xFFFF);

	// Flush inside a block: the header and the packed bytes so far.
	LCWPipe partial(1, Block);
	Sink held;
	partial.Put_To(&held);
	Check("header and 5 bytes: held", partial.Put(stream.data(), 9) == 0 && partial.Counter == 5);
	Check("flush: as they came", partial.Flush() == 9 + 7 && held.Data == Bytes(stream.begin(), stream.begin() + 9));

	// A header too big for the buffers: the executable overruns them;
	// with the fix it stops the pipe.
	if constexpr (Fixes::Enabled) {
		LCWPipe broken(1, Block);
		unsigned char const bad[6] = {0x00, 0x04, 0x10, 0x00, 0x80, 0x80}; // 1024 packed bytes
		Check("guard: nothing taken (fix)", broken.Put(bad, 6) == 0 && broken.Counter == 0);
	}
}

void TestStraw()
{
	Bytes data = Sample();
	Bytes stream = Blocks(data);

	Source source(data);
	LCWStraw packing(0, Block);
	packing.Get_From(&source);
	Bytes out;
	unsigned char chunk[45];
	for (int got; (got = packing.Get(chunk, 45)) != 0;) {
		out.insert(out.end(), chunk, chunk + got);
	}
	Check("straw packed: as the model", out == stream);

	// Unpacked in place at the end of Buffer.
	Source packed(stream);
	LCWStraw unpacking(1, Block);
	unpacking.Get_From(&packed);
	Bytes plain;
	for (int got; (got = unpacking.Get(chunk, 45)) != 0;) {
		plain.insert(plain.end(), chunk, chunk + got);
	}
	Check("straw unpacked: the bytes", plain == data);
	Check("get null: 0", unpacking.Get(nullptr, 3) == 0 && unpacking.Get(chunk, 0) == 0);

	// A stream cut in its last block: the whole blocks.
	Source cut(Bytes(stream.begin(), stream.end() - 3));
	LCWStraw cutStraw(1, Block);
	cutStraw.Get_From(&cut);
	Bytes all(data.size());
	Check("cut stream: three blocks", cutStraw.Get(all.data(), static_cast<int>(all.size())) == 3 * Block);

	// A damaged header, and control 2 without Buffer2: the executable
	// overruns its block and packs through null; the fixes end the read.
	if constexpr (Fixes::Enabled) {
		unsigned char const tall[4] = {0x04, 0x00, 0x04, 0x01}; // 260 unpacked, the room is 259
		Source tallSource(Bytes(tall, tall + 4));
		LCWStraw tallStraw(1, Block);
		tallStraw.Get_From(&tallSource);
		Check("guard: too many unpacked bytes (fix)", tallStraw.Get(all.data(), 4) == 0);
		Source other(data);
		LCWStraw odd(2, Block);
		odd.Get_From(&other);
		Check("guard: control 2 reads nothing (fix)", odd.Get(all.data(), 4) == 0 && other.At == 0);
	}
}

} // namespace

int main()
{
	// VERIFIES 0x551E50
	TestComp();
	// VERIFIES 0x551C60
	TestUncomp();
	// VERIFIES 0x551FF0
	// VERIFIES 0x552060
	// VERIFIES 0x552390
	// VERIFIES 0x5523E0
	// VERIFIES 0x552450
	// VERIFIES 0x5525F0
	TestConstruction();
	// VERIFIES 0x5520A0
	// VERIFIES 0x5522D0
	TestPipe();
	// VERIFIES 0x552490
	TestStraw();
	if (failures == 0) {
		std::printf("all passed\n");
		return 0;
	}
	std::printf("%d failure(s)\n", failures);
	return 1;
}
