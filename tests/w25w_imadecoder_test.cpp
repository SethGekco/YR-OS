// The IMA ADPCM stream decoder (audio/imadecoder.h, wave 25a): hand-written
// assembly without source, tested over small buffers. Expected values come
// from a Python model of the instructions (the slow decoder field by field
// as the assembly keeps them at +0x10 .. +0x3A; the fast one register by
// register, the jump tables at 0x7C6B58 and 0x7C6B38 entered as the
// assembly enters them), with the tables read from the executable's bytes.
// Covered: both set-ups; the slow decoder for 16 and 8 bits, one and two
// channels, two calls in a row (each starting on a new byte), the clamp at
// both ends; the fast one with the source on and off a 4-byte boundary
// (every alignment step and every rest of 0 to 7 samples), an odd count, a
// count of 0, the formats it leaves alone; its agreement with the slow one;
// the tables. Under Fixes: the counts that run on.
// VERIFIES 0x7C6270
// VERIFIES 0x7C62AC
// VERIFIES 0x7C6730
// VERIFIES 0x7C6752
#include "audio/imadecoder.h"

#include "runtime/fixes.h"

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

unsigned char const Codes[16] = {0x17, 0x8F, 0x3C, 0xA5, 0x70, 0x0E, 0xD2, 0x49, 0x6B, 0xF1, 0x23, 0x84, 0x5A, 0xC7,
	0x9E, 0x31};

alignas(16) unsigned char In[64];
alignas(16) unsigned char Out[128];

// The codes at In + `at`, Out filled with 0xEE, the stream pointed at them.
IMAStreamTag Fresh(unsigned at, unsigned short bits, unsigned short channels)
{
	std::memset(In, 0xEE, sizeof In);
	std::memcpy(In + at, Codes, sizeof Codes);
	std::memset(Out, 0xEE, sizeof Out);
	IMAStreamTag stream;
	std::memset(&stream, 0x5A, sizeof stream);
	stream.Source = In + at;
	stream.Dest = Out;
	stream.Bits = bits;
	stream.Channels = channels;
	return stream;
}

bool Same(unsigned char const * got, std::vector<unsigned char> const & want)
{
	return std::memcmp(got, want.data(), want.size()) == 0;
}

std::vector<unsigned char> const Twenty = {0x0B, 0x00, 0x11, 0x00, 0xF8, 0xFF, 0xF5, 0xFF, 0xD6, 0xFF, 0xF3, 0xFF, 0x1C,
	0x00, 0x01, 0x00, 0x06, 0x00, 0x4A, 0x00, 0xC8, 0xFF, 0xD9, 0xFF, 0x2A, 0x00, 0x89, 0xFF, 0x49, 0xFF, 0xF9, 0xFF,
	0x54, 0xFF, 0x6C, 0x00, 0xDE, 0x00, 0xD5, 0xFE};

// The first `n` bytes of Twenty, then two bytes untouched.
std::vector<unsigned char> First(std::size_t n)
{
	std::vector<unsigned char> want(Twenty.begin(), Twenty.begin() + static_cast<std::ptrdiff_t>(n));
	want.push_back(0xEE);
	want.push_back(0xEE);
	return want;
}

void TestInit()
{
	IMAStreamTag stream;
	std::memset(&stream, 0x5A, sizeof stream);
	IMADecoder::Init_Stream(&stream);
	bool ok = true;
	for (IMAChannelTag const & channel : stream.Channel) {
		ok = ok && channel.Index == 0 && channel.Step == 7 && channel.Sample == 0 && channel.Nibbles == 0
			&& channel.Difference == 0x5A5A5A5A && channel.Byte == 0x5A5A && channel.Code == 0x5A5A;
	}
	Check("init: index 0, step 7, sample 0, no codes; the rest left", ok && stream.Bits == 0x5A5A);

	std::memset(&stream, 0x5A, sizeof stream);
	IMADecoder::Init_Fast(&stream);
	ok = true;
	for (IMAChannelTag const & channel : stream.Channel) {
		ok = ok && channel.Index == 0 && channel.Sample == 0 && channel.Step == 0x5A5A
			&& channel.Nibbles == 0x5A5A5A5Au;
	}
	Check("fast init: index and sample 0; the step and counter left", ok);
}

void TestSlow()
{
	// One channel of 16 bits: 12 bytes, six samples from three bytes.
	IMAStreamTag stream = Fresh(0, 16, 1);
	IMADecoder::Init_Stream(&stream);
	Check("slow, 16 bits: the count returned", IMADecoder::Decode(&stream, 12) == 12);
	Check("slow, 16 bits: six samples", Same(Out, First(12)));
	IMAChannelTag const & one = stream.Channel[0];
	Check("slow, 16 bits: the state", one.Sample == -13 && one.Index == 15 && one.Step == 31 && one.Difference == 29
		&& one.Byte == 0x3C && one.Code == 3 && one.Nibbles == 6);
	Check("slow: the pointers left", stream.Source == In && stream.Dest == Out);
	// The next call goes on from the state, on a new byte (the fourth).
	stream.Source = In + 3;
	stream.Dest = Out + 32;
	IMADecoder::Decode(&stream, 8);
	Check("slow, again: four samples from the state", Same(Out + 32, {0x1C, 0x00, 0x01, 0x00, 0x06, 0x00, 0x4A,
		0x00, 0xEE, 0xEE}) && one.Sample == 74 && one.Index == 25 && one.Step == 80 && one.Nibbles == 4);

	// One channel of 8 bits: five samples (the third byte's high code left).
	stream = Fresh(0, 8, 1);
	IMADecoder::Init_Stream(&stream);
	IMADecoder::Decode(&stream, 5);
	Check("slow, 8 bits: the high bytes with the sign flipped", Same(Out, {0x80, 0x80, 0x7F, 0x7F, 0x7F, 0xEE, 0xEE})
		&& stream.Channel[0].Sample == -42 && stream.Channel[0].Index == 16 && stream.Channel[0].Nibbles == 5);

	// Two channels of 16 bits: 16 bytes, four samples each, the first from
	// bytes 0 and 2, the second from bytes 1 and 3.
	stream = Fresh(0, 16, 2);
	IMADecoder::Init_Stream(&stream);
	Check("slow, two channels: the count returned", IMADecoder::Decode(&stream, 16) == 16);
	Check("slow, two channels of 16 bits: interleaved", Same(Out, {0x0B, 0x00, 0xF5, 0xFF, 0x11, 0x00, 0xF3, 0xFF,
		0x02, 0x00, 0x05, 0x00, 0x10, 0x00, 0xF9, 0xFF, 0xEE, 0xEE}));
	Check("slow, two channels: each state", stream.Channel[0].Sample == 16 && stream.Channel[0].Index == 8
		&& stream.Channel[1].Sample == -7 && stream.Channel[1].Index == 10 && stream.Channel[0].Nibbles == 4
		&& stream.Channel[1].Nibbles == 4);
	stream = Fresh(0, 8, 2);
	IMADecoder::Init_Stream(&stream);
	IMADecoder::Decode(&stream, 8);
	Check("slow, two channels of 8 bits: interleaved", Same(Out, {0x80, 0x7F, 0x80, 0x7F, 0x80, 0x80, 0x80, 0x7F,
		0xEE, 0xEE}) && stream.Channel[1].Sample == -7);

	// The clamp: index 88 from 0x7000, codes 7, 7, 15, 15.
	stream = Fresh(0, 16, 1);
	IMADecoder::Init_Stream(&stream);
	In[40] = 0x77;
	In[41] = 0xFF;
	stream.Source = In + 40;
	stream.Channel[0].Index = 88;
	stream.Channel[0].Step = IMADecoder::StepTable[88];
	stream.Channel[0].Sample = 0x7000;
	IMADecoder::Decode(&stream, 8);
	Check("slow: held to 0x7FFF and -0x8000", Same(Out, {0xFF, 0x7F, 0xFF, 0x7F, 0x03, 0x90, 0x00, 0x80})
		&& stream.Channel[0].Sample == -0x8000 && stream.Channel[0].Index == 88);
}

void TestFast()
{
	struct Case
	{
		unsigned At;
		int Count;
		std::size_t Bytes;
		int Sample;
		unsigned short State;
	};
	// The source at In + At: 0 on the boundary; 1, 2 and 3 off it (6, 4
	// or 2 samples first when the count is 16 or more). The rests:
	// 40 → 4; (1, 40) → 6; (2, 36) → 6; (3, 30) → 5; 14 → 7; (2, 10)
	// → 5 (below 16: no step first); 2 → 1; (1, 16) → 2; (3, 17) → 6.
	Case const cases[] = {{0, 40, 40, -299, 1472}, {1, 40, 40, -299, 1472}, {2, 36, 36, 108, 1248},
		{3, 30, 30, -183, 1024}, {0, 14, 14, 28, 608}, {2, 10, 10, -42, 512}, {0, 2, 2, 11, 256},
		{1, 16, 16, 1, 576}, {3, 17, 16, 1, 576}};
	for (Case const & c : cases) {
		IMAStreamTag stream = Fresh(c.At, 16, 1);
		IMADecoder::Init_Fast(&stream);
		bool const returned = IMADecoder::Decode_Fast(&stream, c.Count) == c.Count;
		char what[96];
		std::snprintf(what, sizeof what, "fast at +%u, %d bytes", c.At, c.Count);
		Check(what, returned && Same(Out, First(c.Bytes)) && stream.Channel[0].Sample == c.Sample
			&& stream.Channel[0].Index == c.State);
	}
	// From a state: sample 5, index 2 (64): a rest of 3; a whole 32 (rest
	// 0); none; and off the boundary below 16.
	std::vector<unsigned char> const fromState = {0x15, 0x00, 0x1B, 0x00, 0xFC, 0xFF, 0xF8, 0xFF, 0xD2, 0xFF, 0xF5,
		0xFF, 0x27, 0x00, 0x06, 0x00, 0x0C, 0x00, 0x5F, 0x00, 0xC2, 0xFF, 0xD7, 0xFF, 0x38, 0x00, 0x75, 0xFF, 0x27, 0xFF,
		0xFC, 0xFF, 0xEE, 0xEE};
	struct Again
	{
		unsigned At;
		int Count;
		int Sample;
		unsigned short State;
	};
	Again const again[] = {{0, 6, -4, 544}, {0, 32, -4, 1152}, {0, 0, 5, 64}, {1, 6, -4, 544}};
	for (Again const & c : again) {
		IMAStreamTag stream = Fresh(c.At, 16, 1);
		stream.Channel[0].Sample = 5;
		stream.Channel[0].Index = 64;
		IMADecoder::Decode_Fast(&stream, c.Count);
		std::vector<unsigned char> want(fromState.begin(), fromState.begin() + c.Count);
		want.push_back(0xEE);
		want.push_back(0xEE);
		char what[96];
		std::snprintf(what, sizeof what, "fast from a state at +%u, %d bytes", c.At, c.Count);
		Check(what, Same(Out, want) && stream.Channel[0].Sample == c.Sample && stream.Channel[0].Index == c.State);
	}

	// The fast and slow decoders agree for 16-bit mono.
	IMAStreamTag fast = Fresh(3, 16, 1);
	IMADecoder::Init_Fast(&fast);
	IMADecoder::Decode_Fast(&fast, 30);
	std::vector<unsigned char> const fastOut(Out, Out + 30);
	IMAStreamTag slow = Fresh(3, 16, 1);
	IMADecoder::Init_Stream(&slow);
	IMADecoder::Decode(&slow, 30);
	Check("fast and slow agree", Same(Out, fastOut) && fast.Channel[0].Sample == slow.Channel[0].Sample
		&& fast.Channel[0].Index == slow.Channel[0].Index * 32);

	// Other formats: nothing decoded, the state left.
	unsigned short const formats[][2] = {{8, 1}, {8, 2}, {16, 2}, {4, 1}};
	bool left = true;
	for (auto const & format : formats) {
		IMAStreamTag stream = Fresh(0, format[0], format[1]);
		IMADecoder::Init_Fast(&stream);
		IMADecoder::Decode_Fast(&stream, 16);
		left = left && Out[0] == 0xEE && stream.Channel[0].Sample == 0 && stream.Channel[0].Index == 0;
	}
	Check("fast: other formats left alone", left);
}

void TestTables()
{
	short const moves[16] = {-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8};
	Check("tables: the index moves", std::memcmp(IMADecoder::IndexTable, moves, sizeof moves) == 0);
	Check("tables: the steps", IMADecoder::StepTable[0] == 7 && IMADecoder::StepTable[1] == 8
		&& IMADecoder::StepTable[44] == 494 && IMADecoder::StepTable[88] == 32767);
	// The fast tables agree with the steps and moves (worked as the slow
	// decoder works a code).
	bool agree = true;
	for (int i = 0; i < 89; ++i) {
		for (int c = 0; c < 16; ++c) {
			int const step = IMADecoder::StepTable[i];
			int d = step >> 3;
			d += (c & 4) != 0 ? step : 0;
			d += (c & 2) != 0 ? step >> 1 : 0;
			d += (c & 1) != 0 ? step >> 2 : 0;
			d = (c & 8) != 0 ? -d : d;
			int n = i + IMADecoder::IndexTable[c];
			n = n < 0 ? 0 : (n > 88 ? 88 : n);
			agree = agree && IMADecoder::FastDifference[i * 16 + c] == d && IMADecoder::FastNextIndex[i * 16 + c] == n * 32;
		}
	}
	for (int b = 0; b < 256; ++b) {
		agree = agree && IMADecoder::LowNibble[b] == (b & 15) * 2 && IMADecoder::HighNibble[b] == (b >> 4) * 2;
	}
	Check("tables: the fast ones agree", agree);
}

void TestFixes()
{
	if constexpr (Fixes::Enabled) {
		IMAStreamTag stream = Fresh(0, 16, 1);
		IMADecoder::Init_Stream(&stream);
		Check("fix: no samples", IMADecoder::Decode(&stream, 1) == 1 && Out[0] == 0xEE);
		stream = Fresh(0, 16, 2);
		IMADecoder::Init_Stream(&stream);
		Check("fix: an odd count for two channels", IMADecoder::Decode(&stream, 6) == 6 && Out[0] == 0xEE);
		stream = Fresh(0, 16, 1);
		IMADecoder::Init_Fast(&stream);
		Check("fix: a negative count", IMADecoder::Decode_Fast(&stream, -2) == -2 && Out[0] == 0xEE);
	}
}

} // namespace

int main()
{
	TestInit();
	TestSlow();
	TestFast();
	TestTables();
	TestFixes();
	if (failures == 0) {
		std::printf("w25w_imadecoder: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
