// The base64 coding, its pipe and the memory pipe (wave 14a). Expected
// values by hand from the disassembly; the base64 texts are the standard
// ones (Python's base64 module gives the same: "Man" -> "TWFu", "hello" ->
// "aGVsbG8=", "M" -> "TQ==", "Ma" -> "TWE=").
// VERIFIES 0x42FD30
// VERIFIES 0x42FE50
// VERIFIES 0x42DDB0
// VERIFIES 0x42DF40
// VERIFIES 0x52AEE0
// VERIFIES 0x7BA3C0
// VERIFIES 0x4AECA0
// VERIFIES 0x4AEC80
// VERIFIES 0x477740
#include "runtime/base64.h"
#include "runtime/base64pipe.h"
#include "runtime/bufferpipe.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::string Text(char const * buffer, int length)
{
	return std::string(buffer, static_cast<std::size_t>(length));
}

void TestEncode()
{
	char out[16];
	std::memset(out, '#', sizeof(out));
	Check("encode: one group", Base64Encode("Man", 3, out, 16) == 4 && Text(out, 5) == std::string("TWFu\0", 5));
	std::memset(out, '#', sizeof(out));
	Check("encode: two bytes", Base64Encode("Ma", 2, out, 16) == 4 && Text(out, 4) == "TWE=");
	Check("encode: one byte", Base64Encode("M", 1, out, 16) == 4 && Text(out, 4) == "TQ==");
	// Exactly the room: no 0 after.
	std::memset(out, '#', sizeof(out));
	Check("encode: no room for the 0", Base64Encode("hello", 5, out, 8) == 8 && Text(out, 9) == "aGVsbG8=#");
	// Room for one group and a half: the group, then the 0.
	std::memset(out, '#', sizeof(out));
	Check("encode: the room stops it", Base64Encode("hello", 5, out, 6) == 4 && Text(out, 6) == std::string("aGVs\0#", 6));
	// Room below four: nothing coded, only the 0.
	std::memset(out, '#', sizeof(out));
	Check("encode: room for no group", Base64Encode("hello", 5, out, 3) == 0 && out[0] == '\0' && out[1] == '#');
	// A negative length codes nothing (only 0 is refused).
	std::memset(out, '#', sizeof(out));
	Check("encode: a negative length", Base64Encode("hello", -1, out, 8) == 0 && out[0] == '\0');
	std::memset(out, '#', sizeof(out));
	Check("encode: refused", Base64Encode(nullptr, 3, out, 8) == 0 && Base64Encode("M", 0, out, 8) == 0
		&& Base64Encode("M", 1, nullptr, 8) == 0 && Base64Encode("M", 1, out, 0) == 0 && out[0] == '#');
	// Every alphabet position: 0x00 0x10 0x83 0x10 0x51 0x87 ... spelled
	// by the 64 characters in order.
	unsigned char all[48];
	for (int i = 0; i < 16; ++i) {
		unsigned int const packet = static_cast<unsigned int>(4 * i) << 18 | static_cast<unsigned int>(4 * i + 1) << 12
			| static_cast<unsigned int>(4 * i + 2) << 6 | static_cast<unsigned int>(4 * i + 3);
		all[3 * i] = static_cast<unsigned char>(packet >> 16);
		all[3 * i + 1] = static_cast<unsigned char>(packet >> 8);
		all[3 * i + 2] = static_cast<unsigned char>(packet);
	}
	char alphabet[65];
	Check("encode: the alphabet", Base64Encode(all, 48, alphabet, 65) == 64
		&& std::string(alphabet) == "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/");
	unsigned char back[48];
	Check("decode: the alphabet", Base64Decode(alphabet, 64, back, 48) == 48 && std::memcmp(back, all, 48) == 0);
}

void TestDecode()
{
	unsigned char out[16];
	std::memset(out, '#', sizeof(out));
	Check("decode: one group", Base64Decode("TWFu", 4, out, 16) == 3 && Text(reinterpret_cast<char *>(out), 4) == "Man#");
	Check("decode: '=' ends it", Base64Decode("TQ==", 4, out, 16) == 1 && out[0] == 'M');
	Check("decode: two bytes", Base64Decode("TWE=", 4, out, 16) == 2 && out[0] == 'M' && out[1] == 'a');
	Check("decode: two groups", Base64Decode("aGVsbG8=", 8, out, 16) == 5
		&& Text(reinterpret_cast<char *>(out), 5) == "hello");
	// Characters outside the alphabet are skipped.
	Check("decode: skipped characters", Base64Decode("T W\nF.u", 7, out, 16) == 3
		&& Text(reinterpret_cast<char *>(out), 3) == "Man");
	// What follows '=' is never read.
	Check("decode: the end", Base64Decode("TQ==TWFu", 8, out, 16) == 1);
	// A group that finds no character still gives its first byte (0).
	std::memset(out, '#', sizeof(out));
	Check("decode: a trailing newline gives a 0", Base64Decode("TWFu\n", 5, out, 16) == 4
		&& Text(reinterpret_cast<char *>(out), 5) == std::string("Man\0#", 5));
	// Two characters and the text runs out: one byte.
	Check("decode: a short group", Base64Decode("TWF", 3, out, 16) == 2 && out[0] == 'M' && out[1] == 'a');
	// The room stops the bytes of a group, then the groups.
	std::memset(out, '#', sizeof(out));
	Check("decode: room for two", Base64Decode("aGVsbG8=", 8, out, 2) == 2 && out[0] == 'h' && out[1] == 'e'
		&& out[2] == '#');
	Check("decode: refused", Base64Decode(nullptr, 4, out, 4) == 0 && Base64Decode("TWFu", 0, out, 4) == 0
		&& Base64Decode("TWFu", 4, nullptr, 4) == 0 && Base64Decode("TWFu", 4, out, 0) == 0);
}

void TestBufferPipe()
{
	char block[8];
	std::memset(block, '#', sizeof(block));
	{
		BufferPipe pipe(block, 5);
		Check("buffer: limited", pipe.Put("abcdefg", 7) == 5 && pipe.Index == 5 && Text(block, 6) == "abcde#");
		Check("buffer: full", pipe.Put("xy", 2) == 0 && pipe.Index == 5);
		Check("buffer: nothing to put", pipe.Put(nullptr, 2) == 0 && pipe.Put("x", 0) == 0 && pipe.Put("x", -3) == 0);
	}
	std::memset(block, '#', sizeof(block));
	{
		BufferPipe pipe(block, 0);
		Check("buffer: a size of 0 has no limit", pipe.Put("abc", 3) == 3 && pipe.Put("de", 2) == 2 && pipe.Index == 5
			&& Text(block, 6) == "abcde#");
	}
	{
		BufferPipe pipe(nullptr, 0);
		Check("buffer: no block", pipe.Put("abc", 3) == 0 && pipe.Index == 0);
	}
	{
		// A null block with a size: the pipe's own.
		BufferPipe pipe(nullptr, 4);
		Check("buffer: its own block", pipe.Buffer.Block != nullptr && pipe.Buffer.IsAllocated
			&& pipe.Put("abcdef", 6) == 4 && std::memcmp(pipe.Buffer.Block, "abcd", 4) == 0);
	}
}

void TestPipe()
{
	char block[32];
	{
		std::memset(block, '#', sizeof(block));
		Base64Pipe coder(Base64Pipe::Encode);
		BufferPipe out(block, sizeof(block));
		coder.Put_To(&out);
		Check("pipe: two bytes wait", coder.Put("he", 2) == 0 && coder.Counter == 2 && out.Index == 0);
		// One more fills the block (coded, 4), "lo" waits.
		Check("pipe: a block coded", coder.Put("llo", 3) == 4 && coder.Counter == 2 && Text(block, 4) == "aGVs");
		Check("pipe: the flush codes the rest", coder.Flush() == 4 && coder.Counter == 0
			&& Text(block, 9) == "aGVsbG8=#");
		// A whole block and more in one Put.
		Check("pipe: blocks from the source", coder.Put("Man Man", 7) == 8 && coder.Counter == 1
			&& Text(block, 16) == "aGVsbG8=TWFuIE1h");
		// End is Flush through the vtable.
		Pipe & asPipe = coder;
		Check("pipe: End flushes", asPipe.End() == 4 && Text(block, 21) == "aGVsbG8=TWFuIE1hbg==#");
		Check("pipe: nothing waits", coder.Flush() == 0);
		// A null source goes to Pipe::Put, then to the BufferPipe: 0.
		Check("pipe: a null source", coder.Put(nullptr, 3) == 0);
	}
	{
		std::memset(block, '#', sizeof(block));
		Base64Pipe decoder(Base64Pipe::Decode);
		BufferPipe out(block, sizeof(block));
		decoder.Put_To(&out);
		Check("pipe: decoding", decoder.Put("aGVsbG", 6) == 3 && decoder.Counter == 2);
		Check("pipe: decoding the rest", decoder.Put("8=", 2) == 2 && decoder.Counter == 0
			&& Text(block, 6) == "hello#");
		Check("pipe: a short block flushed", decoder.Put("TW", 2) == 0 && decoder.Flush() == 1 && block[5] == 'M');
		// Mode 1 is not the only decoding one.
		Base64Pipe other(7);
		BufferPipe tail(block + 10, 4);
		other.Put_To(&tail);
		Check("pipe: any other mode decodes", other.Put("TWFu", 4) == 3 && Text(block + 10, 3) == "Man");
	}
	{
		// Nothing chained: Pipe::Put counts the coded block as written.
		Base64Pipe coder(Base64Pipe::Encode);
		Check("pipe: nothing chained", coder.Put("abc", 3) == 4 && coder.Put("d", 1) == 0 && coder.Flush() == 4);
	}
	{
		// The deleting destructors: the chain is mended around the pipe.
		BufferPipe out(block, sizeof(block));
		Pipe * coder = new Base64Pipe(Base64Pipe::Encode);
		coder->Put_To(&out);
		Check("delete: chained", out.ChainFrom == coder);
		delete coder;
		Check("delete: the base64 pipe let go", out.ChainFrom == nullptr);
		Base64Pipe head(Base64Pipe::Encode);
		Pipe * middle = new BufferPipe(block, sizeof(block));
		head.Put_To(middle);
		delete middle;
		Check("delete: the buffer pipe let go", head.ChainTo == nullptr);
		Pipe * plain = new Pipe;
		head.Put_To(plain);
		Check("delete: a plain pipe passes on", head.Put("abc", 3) == 4 && plain->End() == 0);
		delete plain;
		Check("delete: the plain pipe let go", head.ChainTo == nullptr);
	}
}

} // namespace

int main()
{
	TestEncode();
	TestDecode();
	TestBufferPipe();
	TestPipe();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
