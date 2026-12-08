// The codecs against the executable: LCW (src/movie/lcw.cpp), LZO1X
// (src/runtime/lzo.cpp) and Base64 (src/runtime/base64.cpp). Round trips
// first (both sides pack the same data; each decoder reads what the packer
// made), then damaged streams: a few bytes of a packed stream changed, or
// its end cut off.
//
// The decoders trust their stream (only the FIXes bound them): a damaged
// one copies from anywhere up to 64 KB before or after the output and
// writes as long as its counts say. Each side's output lies 64 KB into a
// buffer of its own with room after it, both filled alike first, and the
// whole buffer is compared. LCW streams whose commands would reach outside
// those buffers are kept out (a walk over the commands checks); an LZO
// stream that runs off is the executable's fault, and the run is skipped.
#include "match.h"

#include <algorithm>
#include <vector>

#include "movie/lcw.h"
#include "runtime/base64.h"
#include "runtime/lzo.h"

using Match::Cdecl;
using Match::Fastcall;

namespace {

// Data the packers see: runs, repeats of earlier stretches, text, noise.
int Any_Data(Match::Context & c, unsigned char * data, int longest)
{
	int const length = c.Random.Chance(20) ? c.Random.Range(0, 20) : c.Random.Range(0, longest);
	int i = 0;
	while (i < length) {
		int const piece = std::min(length - i, c.Random.Range(1, c.Random.Chance(20) ? 600 : 40));
		switch (c.Random.Range(0, 3)) {
		case 0: {
			unsigned char const value = static_cast<unsigned char>(c.Random.Chance(50) ? 0 : c.Random.Bits());
			std::memset(data + i, value, piece);
			break;
		}
		case 1:
			if (i > 0) {
				int const from = c.Random.Range(0, i - 1);
				for (int k = 0; k < piece; ++k)
					data[i + k] = data[from + k];
				break;
			}
			[[fallthrough]];
		case 2:
			for (int k = 0; k < piece; ++k)
				data[i + k] = static_cast<unsigned char>('a' + c.Random.Range(0, 5));
			break;
		default:
			c.Random.Fill(data + i, piece);
			break;
		}
		i += piece;
	}
	return length;
}

// A packed stream damaged: bytes changed or its end cut off.
int Damage(Match::Context & c, unsigned char * stream, int length)
{
	if (length > 0 && c.Random.Chance(70)) {
		for (int k = c.Random.Range(1, 3); k > 0; --k)
			stream[c.Random.Range(0, length - 1)] = static_cast<unsigned char>(c.Random.Bits());
		c.Note("bytes changed");
		return length;
	}
	int const cut = length > 0 ? c.Random.Range(0, length - 1) : 0;
	c.Note("cut at %d of %d", cut, length);
	return cut;
}

// One side's output: 64 KB before it (what a copy from behind may read),
// the room after it.
constexpr int Before = 0x10000;
constexpr int After = 0x30000;

struct Output
{
	std::vector<unsigned char> Bytes = std::vector<unsigned char>(Before + After);
	unsigned char * At() { return Bytes.data() + Before; }
	void Fill() { std::fill(Bytes.begin(), Bytes.end(), static_cast<unsigned char>(0xA5)); }
};

Output & Their_Output()
{
	static Output output;
	return output;
}

Output & My_Output()
{
	static Output output;
	return output;
}

void Compare_Outputs(Match::Context & c)
{
	c.Expect_Bytes("output", Their_Output().Bytes.data(), My_Output().Bytes.data(), Before + After);
}

// ---------------------------------------------------------------------------
// LCW

// The LCW decoders' walk over a stream: false when a command would read
// the stream past `inLength` + 16 (its padding), copy from outside the
// output buffer, or write past its room (a fill's eight-byte stores
// counted). `size` bounds the count as LCW_Uncompress and
// LCW_Uncompress_Absolute do (negative: unbounded, the other two).
bool Lcw_Fits(unsigned char const * in, int inLength, int size, bool mayBeRelative)
{
	long at = 0, pos = 0;
	bool relative = false;
	if (mayBeRelative && inLength > 0 && in[0] == 0) {
		relative = true;
		at = 1;
	}
	long const inLimit = inLength + 16;
	long const outLimit = After - 16;
	auto left = [&]() -> long { return size < 0 ? 0x7FFFFFFF : size - pos; };
	auto clamp = [&](long count) { return size < 0 ? count : std::min(count, left()); };
	for (int commands = 0; commands < 100000; ++commands) {
		if (size >= 0 && left() <= 0)
			return true;
		if (at >= inLimit)
			return false;
		unsigned const command = in[at++];
		if ((command & 0x80) == 0) {
			if (at >= inLimit)
				return false;
			long const back = (static_cast<long>(command & 0x0F) << 8) | in[at++];
			long const count = clamp(static_cast<long>(command >> 4) + 3);
			if (pos - back < -Before + 16 || pos + count > outLimit)
				return false;
			pos += count;
			continue;
		}
		if ((command & 0x40) == 0) {
			if (command == 0x80)
				return true;
			long const count = clamp(command & 0x3F);
			if (at + count > inLimit || pos + count > outLimit)
				return false;
			at += count;
			pos += count;
			continue;
		}
		if (command == 0xFE) {
			if (at + 3 > inLimit)
				return false;
			long const count = clamp(static_cast<long>(in[at]) | (static_cast<long>(in[at + 1]) << 8));
			at += 3;
			if (pos + count + 16 > outLimit)
				return false;
			pos += count;
			continue;
		}
		long count = (command & 0x3F) + 3;
		if (command == 0xFF) {
			if (at + 2 > inLimit)
				return false;
			count = static_cast<long>(in[at]) | (static_cast<long>(in[at + 1]) << 8);
			at += 2;
		}
		if (at + 2 > inLimit)
			return false;
		long const place = static_cast<long>(in[at]) | (static_cast<long>(in[at + 1]) << 8);
		at += 2;
		count = clamp(count);
		long const from = relative ? pos - place : place;
		if (from < -Before + 16 || from + count > outLimit || pos + count > outLimit)
			return false;
		pos += count;
	}
	return false;
}

// A stream for the decoders: packed data (by our LCW_Comp, which the case
// of 0x551E50 compares), damaged a third of the time, padded with 16
// bytes of the end command. `relative`: LCW_Uncompress's form, a 0 first
// and the long copies counted back from the output.
struct Lcw_Stream
{
	unsigned char Data[5000];
	unsigned char Bytes[LCW_Worst_Size(5000) + 32];
	int DataLength = 0;
	int Length = 0;
	bool Damaged = false;

	Lcw_Stream(Match::Context & c, bool mayBeRelative)
	{
		do {
			DataLength = Any_Data(c, Data, 2000);
		} while (DataLength < 2);
		bool const relative = mayBeRelative && c.Random.Chance(10);
		int const offset = relative ? 1 : 0;
		Bytes[0] = 0;
		Length = offset + LCW_Comp(Data, Bytes + offset, DataLength);
		if (relative) {
			// The packer's copies are absolute: as relative ones they mean
			// other places. Taken as a damaged stream.
			Damaged = true;
		}
		if (c.Random.Chance(33)) {
			Length = Damage(c, Bytes, Length);
			Damaged = true;
		}
		std::memset(Bytes + Length, 0x80, 16);
		c.Note("%d bytes of data, %d packed%s", DataLength, Length, relative ? ", relative" : "");
	}
};

} // namespace

// At least two bytes: with fewer the executable packs bytes past the
// source (FIX LcwCompShortSource). At most 2,000: the packer measures every
// earlier match at every place, and some texts of 4 KB take the executable
// seconds (ours, unoptimized in build-win32, longer), past the watchdog.
MATCH(0x551E50, "LCW_Comp", 1500)
{
	static unsigned char data[5000];
	int length;
	do {
		length = Any_Data(c, data, 2000);
	} while (length < 2);
	static unsigned char theirs[LCW_Worst_Size(5000) + 64], mine[LCW_Worst_Size(5000) + 64];
	std::memset(theirs, 0xA5, sizeof theirs);
	std::memset(mine, 0xA5, sizeof mine);
	c.Note("%d bytes", length);
	int a = 0, b = 0;
	if (!c.Theirs([&] { a = Fastcall<int>(0x551E50, static_cast<void const *>(data), static_cast<void *>(theirs), length); })
		|| !c.Ours([&] { b = LCW_Comp(data, mine, length); }))
		return;
	c.Expect("size", a, b);
	c.Expect_Bytes("packed", theirs, mine, sizeof mine);
}

namespace {

template<class Theirs, class Ours>
void Lcw_Decode(Match::Context & c, bool mayBeRelative, bool bounded, Theirs theirs, Ours ours)
{
	static Lcw_Stream * stream = nullptr;
	delete stream;
	stream = new Lcw_Stream(c, mayBeRelative);
	int const size = !bounded ? -1 : stream->Damaged || c.Random.Chance(30) ? c.Random.Range(0, 0xFFFF) : stream->DataLength;
	if (bounded)
		c.Note("size %d", size);
	if (!Lcw_Fits(stream->Bytes, stream->Length, size, mayBeRelative))
		return; // reaches outside the buffers: kept out
	Their_Output().Fill();
	My_Output().Fill();
	int a = 0, b = 0;
	if (!c.Theirs([&] { a = theirs(stream->Bytes, Their_Output().At(), size, stream->Length); })
		|| !c.Ours([&] { b = ours(stream->Bytes, My_Output().At(), size, stream->Length); }))
		return;
	c.Expect("bytes written", a, b);
	Compare_Outputs(c);
	if (!stream->Damaged && (!bounded || size == stream->DataLength))
		c.Expect_Bytes("round trip", stream->Data, My_Output().At(), stream->DataLength);
}

} // namespace

// The decoders' room is not passed (0x551C60's third argument is never
// read); ours take the stream's length and the room only for their FIX.
MATCH(0x551C60, "LCW_Uncomp", 1500)
{
	Lcw_Decode(c, false, false,
		[](void const * in, void * out, int, int) { return Fastcall<int>(0x551C60, in, out, 0); },
		[](void const * in, void * out, int, int length) { return LCW_Uncomp(in, length + 16, out, After); });
}

MATCH(0x552640, "LCW_Uncomp_Cdecl", 1500)
{
	Lcw_Decode(c, false, false,
		[](void const * in, void * out, int, int) { return Cdecl<int>(0x552640, in, out); },
		[](void const * in, void * out, int, int length) { return LCW_Uncomp_Cdecl(in, length + 16, out, After); });
}

// Sizes below 64 KB: with 64 KB or more left the executable's copies read
// from the count's high bits too (FIX LCWAbsoluteOffsetHigh), outside any
// buffer.
MATCH(0x7C8110, "LCW_Uncompress_Absolute", 1500)
{
	Lcw_Decode(c, false, true,
		[](void const * in, void * out, int size, int) { return Cdecl<int>(0x7C8110, in, out, size); },
		[](void const * in, void * out, int size, int) { return LCW_Uncompress_Absolute(in, out, size); });
}

MATCH(0x7C81DB, "LCW_Uncompress", 1500)
{
	Lcw_Decode(c, true, true,
		[](void const * in, void * out, int size, int) { return Cdecl<int>(0x7C81DB, in, out, size); },
		[](void const * in, void * out, int size, int) { return LCW_Uncompress(in, out, size); });
}

// ---------------------------------------------------------------------------
// LZO1X-1. Both sides pack the same input (its address is in the
// dictionary's entries); each dictionary starts zeroed, or holding the
// same stale entries into the input.

namespace {

struct Lzo_Work
{
	std::vector<unsigned char const *> Theirs = std::vector<unsigned char const *>(LZO::DictionaryEntries);
	std::vector<unsigned char const *> Mine = std::vector<unsigned char const *>(LZO::DictionaryEntries);

	void Set(Match::Context & c, unsigned char const * in, int length)
	{
		std::fill(Theirs.begin(), Theirs.end(), nullptr);
		if (length > 0 && c.Random.Chance(30)) {
			for (int k = 0; k < 2000; ++k)
				Theirs[c.Random.Range(0, LZO::DictionaryEntries - 1)] = in + c.Random.Range(0, length - 1);
			c.Note("stale dictionary");
		}
		Mine = Theirs;
	}
};

Lzo_Work & Work()
{
	static Lzo_Work work;
	return work;
}

unsigned char Lzo_Data[0x8000];
unsigned char Lzo_Packed[LZO::Worst_Size(0x8000) + 64];

} // namespace

MATCH(0x55BB90, "LZO::lzo1x_1_compress", 1000)
{
	int const length = Any_Data(c, Lzo_Data, 0x8000);
	Work().Set(c, Lzo_Data, length);
	static unsigned char theirs[LZO::Worst_Size(0x8000) + 64], mine[LZO::Worst_Size(0x8000) + 64];
	std::memset(theirs, 0xA5, sizeof theirs);
	std::memset(mine, 0xA5, sizeof mine);
	unsigned theirLength = 0xA5A5A5A5u, myLength = 0xA5A5A5A5u;
	c.Note("%d bytes", length);
	int a = 0, b = 0;
	if (!c.Theirs([&] { a = Fastcall<int>(0x55BB90, static_cast<unsigned char const *>(Lzo_Data), static_cast<unsigned>(length), theirs, &theirLength, Work().Theirs.data()); })
		|| !c.Ours([&] { b = LZO::lzo1x_1_compress(Lzo_Data, static_cast<unsigned>(length), mine, &myLength, Work().Mine.data()); }))
		return;
	c.Expect("result", a, b);
	c.Expect("packed length", theirLength, myLength);
	c.Expect_Bytes("packed", theirs, mine, sizeof mine);
	c.Expect_Bytes("dictionary", Work().Theirs.data(), Work().Mine.data(), sizeof(void *) * LZO::DictionaryEntries);
}

// More than 13 bytes (the wrapper packs fewer itself).
MATCH(0x55BC00, "LZO::lzo1x_1_do_compress", 1000)
{
	int length;
	do {
		length = Any_Data(c, Lzo_Data, 0x8000);
	} while (length <= 13);
	Work().Set(c, Lzo_Data, length);
	static unsigned char theirs[LZO::Worst_Size(0x8000) + 64], mine[LZO::Worst_Size(0x8000) + 64];
	std::memset(theirs, 0xA5, sizeof theirs);
	std::memset(mine, 0xA5, sizeof mine);
	unsigned theirLength = 0xA5A5A5A5u, myLength = 0xA5A5A5A5u;
	c.Note("%d bytes", length);
	int a = 0, b = 0;
	if (!c.Theirs([&] { a = Fastcall<int>(0x55BC00, static_cast<unsigned char const *>(Lzo_Data), static_cast<unsigned>(length), theirs, &theirLength, Work().Theirs.data()); })
		|| !c.Ours([&] { b = LZO::lzo1x_1_do_compress(Lzo_Data, static_cast<unsigned>(length), mine, &myLength, Work().Mine.data()); }))
		return;
	c.Expect("result", a, b);
	c.Expect("packed length", theirLength, myLength);
	c.Expect_Bytes("packed", theirs, mine, sizeof mine);
	c.Expect_Bytes("dictionary", Work().Theirs.data(), Work().Mine.data(), sizeof(void *) * LZO::DictionaryEntries);
}

// A packed stream (by our compressor, compared above), damaged a third of
// the time; padded after with end markers. `*outLength` is set to the room
// (ours reads it only under its FIX).
MATCH(0x55C0E0, "LZO::lzo1x_decompress", 1500)
{
	int const length = Any_Data(c, Lzo_Data, 0x8000);
	unsigned packed = 0;
	LZO::lzo1x_1_compress(Lzo_Data, static_cast<unsigned>(length), Lzo_Packed, &packed, Work().Mine.data());
	bool damaged = false;
	if (c.Random.Chance(33)) {
		packed = static_cast<unsigned>(Damage(c, Lzo_Packed, static_cast<int>(packed)));
		damaged = true;
	}
	for (int k = 0; k < 16; ++k) {
		Lzo_Packed[packed + 3 * k] = 0x11;
		Lzo_Packed[packed + 3 * k + 1] = 0;
		Lzo_Packed[packed + 3 * k + 2] = 0;
	}
	c.Note("%d bytes, %u packed", length, packed);
	Their_Output().Fill();
	My_Output().Fill();
	unsigned theirLength = After - 64, myLength = After - 64;
	int a = 0, b = 0;
	if (!c.Theirs([&] { a = Fastcall<int>(0x55C0E0, static_cast<unsigned char const *>(Lzo_Packed), packed, Their_Output().At(), &theirLength, static_cast<void *>(nullptr)); })
		|| !c.Ours([&] { b = LZO::lzo1x_decompress(Lzo_Packed, packed, My_Output().At(), &myLength, nullptr); }))
		return;
	c.Expect("result", a, b);
	c.Expect("length", theirLength, myLength);
	Compare_Outputs(c);
	if (!damaged)
		c.Expect_Bytes("round trip", Lzo_Data, My_Output().At(), length);
}

// ---------------------------------------------------------------------------
// Base64: a __fastcall of the source and its length, the destination and
// its room on the stack.

MATCH(0x42FD30, "Base64Encode", 3000)
{
	unsigned char data[300];
	int const length = Any_Data(c, data, 300);
	int const room = c.Random.Chance(70) ? (length + 2) / 3 * 4 + c.Random.Range(0, 2) : c.Random.Range(0, 420);
	bool const nulls = c.Random.Chance(3);
	unsigned char theirs[440], mine[440];
	std::memset(theirs, 0xA5, sizeof theirs);
	std::memset(mine, 0xA5, sizeof mine);
	c.Note("%d bytes, room %d%s", length, room, nulls ? ", null source" : "");
	void const * const source = nulls ? nullptr : data;
	int a = 0, b = 0;
	if (!c.Theirs([&] { a = Fastcall<int>(0x42FD30, source, length, static_cast<void *>(theirs), room); })
		|| !c.Ours([&] { b = Base64Encode(source, length, mine, room); }))
		return;
	c.Expect("size", a, b);
	c.Expect_Bytes("text", theirs, mine, sizeof mine);
}

// Text the encoder made, damaged, or any bytes.
MATCH(0x42FE50, "Base64Decode", 3000)
{
	unsigned char data[300];
	char text[440];
	int length;
	if (c.Random.Chance(70)) {
		int const bytes = Any_Data(c, data, 300);
		length = Base64Encode(data, bytes, text, sizeof text);
		if (length > 0 && c.Random.Chance(30))
			text[c.Random.Range(0, length - 1)] = static_cast<char>(c.Random.Bits());
		if (c.Random.Chance(20))
			length = length > 0 ? c.Random.Range(0, length) : 0;
	} else {
		length = c.Random.Range(0, 400);
		c.Random.Fill(text, static_cast<std::size_t>(length));
	}
	int const room = c.Random.Chance(70) ? 300 : c.Random.Range(0, 300);
	unsigned char theirs[320], mine[320];
	std::memset(theirs, 0xA5, sizeof theirs);
	std::memset(mine, 0xA5, sizeof mine);
	c.Note("%d characters, room %d", length, room);
	int a = 0, b = 0;
	if (!c.Theirs([&] { a = Fastcall<int>(0x42FE50, static_cast<void const *>(text), length, static_cast<void *>(theirs), room); })
		|| !c.Ours([&] { b = Base64Decode(text, length, mine, room); }))
		return;
	c.Expect("size", a, b);
	c.Expect_Bytes("bytes", theirs, mine, sizeof mine);
}
