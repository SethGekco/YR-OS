#pragma once

class FileClass;
class Straw;

// Reads one text line from `straw` into `buffer`: bytes up to a '\n' (which
// is consumed and dropped), '\r' dropped, at most `length` - 1 characters
// kept (the rest of the line is read and discarded), NUL-terminated. `eof`
// is set when the straw ran dry before a newline; it is never cleared. The
// result is strlen(buffer). A zero length or a null buffer reads nothing
// and gives 0. The INI parser's line reader; converted from gamemd 0x65D5C0
// (__fastcall-like: straw in ECX, buffer in EDX, length and eof on the
// stack). (?) The name is the original source's for this routine.
int Read_Line(Straw & straw, char * buffer, int length, bool & eof);

// The same line read from `file` through a FileStraw on the stack (vtable
// 0x7E4D90; it opens the file for reading on the first Get when the file is
// not open, and closes it again when this straw opened it). The
// executable holds 0x65D5C0's body in line, with the same register use:
// file in ECX, buffer in EDX, length and eof on the stack. (?) Named after
// the original source's overload.
int Read_Line(FileClass & file, char * buffer, int length, bool & eof);
