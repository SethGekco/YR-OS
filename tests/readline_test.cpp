// VERIFIES 0x65D5C0 (Read_Line). Expected values worked out by hand from
// the pseudocode and the disassembly.
#include "runtime/readline.h"
#include "runtime/straw.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A straw over a byte array; Get hands out one byte at a time at most.
class MemoryStraw : public Straw
{
public:
	MemoryStraw(char const * data, int size) : Data(data), Size(size) {}
	int Get(void * buffer, int length) override
	{
		if (Position >= Size || length < 1) {
			return 0;
		}
		static_cast<char *>(buffer)[0] = Data[Position++];
		return 1;
	}
	char const * Data;
	int Size;
	int Position = 0;
};

} // namespace

int main()
{
	char buffer[16];
	bool eof = false;

	// Zero length or no buffer: nothing read, 0.
	{
		MemoryStraw straw("abc\n", 4);
		Check("zero length", Read_Line(straw, buffer, 0, eof) == 0 && straw.Position == 0);
		Check("null buffer", Read_Line(straw, nullptr, 16, eof) == 0 && straw.Position == 0);
		Check("eof untouched", !eof);
	}

	// Two lines with CRLF, then one without a newline.
	{
		char const text[] = "first\r\nsecond\nlast";
		MemoryStraw straw(text, static_cast<int>(sizeof(text) - 1));
		std::memset(buffer, 'x', sizeof(buffer));
		Check("first line", Read_Line(straw, buffer, 16, eof) == 5 && std::strcmp(buffer, "first") == 0);
		Check("CR dropped, LF consumed", straw.Position == 7 && !eof);
		Check("second line", Read_Line(straw, buffer, 16, eof) == 6 && std::strcmp(buffer, "second") == 0 && !eof);
		Check("last line sets eof", Read_Line(straw, buffer, 16, eof) == 4 && std::strcmp(buffer, "last") == 0 && eof);
		eof = false;
		Check("empty at end", Read_Line(straw, buffer, 16, eof) == 0 && buffer[0] == 0 && eof);
	}

	// eof is never cleared.
	{
		MemoryStraw straw("x\n", 2);
		eof = true;
		Read_Line(straw, buffer, 16, eof);
		Check("eof stays set", eof);
	}

	// A long line is cut to length - 1 characters and the rest consumed.
	{
		char const text[] = "0123456789abcdef\nnext\n";
		MemoryStraw straw(text, static_cast<int>(sizeof(text) - 1));
		eof = false;
		Check("cut to length - 1", Read_Line(straw, buffer, 5, eof) == 4 && std::strcmp(buffer, "0123") == 0);
		Check("rest of the line consumed", straw.Position == 17 && !eof);
		Check("next line follows", Read_Line(straw, buffer, 5, eof) == 4 && std::strcmp(buffer, "next") == 0);
	}

	// Length 1 keeps nothing; a negative length neither.
	{
		MemoryStraw straw("abc\nd\n", 6);
		buffer[0] = 'x';
		Check("length 1", Read_Line(straw, buffer, 1, eof) == 0 && buffer[0] == 0 && straw.Position == 4);
		buffer[0] = 'x';
		Check("negative length", Read_Line(straw, buffer, -1, eof) == 0 && buffer[0] == 0 && straw.Position == 6);
	}

	// An empty line.
	{
		MemoryStraw straw("\nZ", 2);
		buffer[0] = 'x';
		eof = false;
		Check("empty line", Read_Line(straw, buffer, 16, eof) == 0 && buffer[0] == 0 && !eof);
	}

	// A NUL byte in the line: kept in the buffer, but the result is strlen.
	{
		char const text[] = {'a', 0, 'b', '\n'};
		MemoryStraw straw(text, 4);
		Check("embedded NUL shortens the result",
			Read_Line(straw, buffer, 16, eof) == 1 && buffer[0] == 'a' && buffer[1] == 0 && buffer[2] == 'b' && buffer[3] == 0);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
