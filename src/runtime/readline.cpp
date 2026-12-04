#include "runtime/readline.h"

#include "file/filestraw.h"
#include "runtime/straw.h"

#include <cstring>

// gamemd 0x65D5C0 Read_Line(Straw & straw, char * buffer, int length, bool & eof)
// (?) named after the original source's routine; Ghidra's FUN_0065d5c0.
int Read_Line(Straw & straw, char * buffer, int length, bool & eof)
{
	if (length == 0 || buffer == nullptr) {
		return 0;
	}
	int count = 0;
	bool newline = false;
	char c = 0;
	if (straw.Get(&c, 1) == 1) {
		do {
			if (c == '\n') {
				newline = true;
				break;
			}
			// A '\r' is dropped; anything else is kept while it leaves room
			// for the terminator (count + 1 < length), otherwise discarded.
			if (c != '\r' && count + 1 < length) {
				buffer[count++] = c;
			}
		} while (straw.Get(&c, 1) == 1);
	}
	if (!newline) {
		// The straw ran dry: the caller's flag is set (it is never cleared
		// here) and the line terminated; the original writes the NUL twice
		// on this path.
		eof = true;
		buffer[count] = 0;
	}
	buffer[count] = 0;
	// The result is strlen of the buffer, not the count kept: a NUL byte
	// read from the straw shortens it.
	return static_cast<int>(std::strlen(buffer));
}

// gamemd 0x65D510 Read_Line(FileClass &, char *, int, bool &) (?)
// gamemd 0x65D5B0 Read_Line(FileClass &, char *, int, bool &) (?) (no function starts there: part of 0x65D510)
// Modelling: the executable holds the straw reader's body in line (its Get
// calls go to FileStraw's slot 2 directly); the straw's destructor
// (0x7BA590) runs on every path, the early return included.
int Read_Line(FileClass & file, char * buffer, int length, bool & eof)
{
	FileStraw straw(&file);
	return Read_Line(straw, buffer, length, eof);
}
