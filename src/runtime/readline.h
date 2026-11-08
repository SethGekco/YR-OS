#pragma once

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
