#pragma once

// (?) The game's base64 coding (the INI blocks ReadUUBlock reads, the keys
// of the public-key cipher). Both are __fastcall functions: the source in
// ECX, its length in EDX, the destination and its room on the stack. Named
// by behavior.

// (?) Codes `slen` bytes as base64 text (0x42FD30), three bytes to four
// characters with '=' for a short last group, while bytes are left and the
// room holds four characters. When room is left after the last group a 0
// follows (not counted). Answers the characters written; 0 for a null
// pointer or a length or room of 0.
int Base64Encode(void const * source, int slen, void * dest, int dlen);

// (?) Decodes base64 text (0x42FE50): characters outside the alphabet are
// skipped, '=' ends the text. Each group of up to four characters gives
// its first byte always (even a group that found no characters gives a 0),
// the second after three characters and the third after four, while room
// is left. Answers the bytes written; 0 for a null pointer or a length or
// room of 0.
int Base64Decode(void const * source, int slen, void * dest, int dlen);
