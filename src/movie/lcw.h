#pragma once

// (?) Westwood's LCW decompression (YRpp names the format in LCWStraw and
// LCWPipe; this function is the VQA library's copy, 0x7C81DB, named by
// behavior): `source` decoded into `dest`, at most `size` bytes written;
// the answer is how many were. The VQA frame decoders (0x7BEA80, 0x7BEFE0,
// 0x7C20B0) call it.
//
// The commands, each one byte (counts never run past `size`; a copy may
// overlap what it writes, byte by byte):
//   0x00 .. 0x7F  copy (bits 4 .. 6) + 3 bytes from `offset` bytes back,
//                 the offset the low 4 bits and the next byte (12 bits);
//   0x80          the end;
//   0x81 .. 0xBF  the next (low 6 bits) bytes of the source as they are;
//   0xC0 .. 0xFD  copy (low 6 bits) + 3 bytes from the next word;
//   0xFE          the next word's count of the byte after it;
//   0xFF          copy the next word's count from the word after it.
// The word of 0xC0 .. 0xFD and 0xFF is a place in `dest` (counted from its
// start); a source whose first byte is 0 (that byte skipped) counts it
// back from the place being written instead. With a negative `size`
// nothing is written in the first form; the second, which only stops at
// an exact end, is not given one by the game.
int LCW_Uncompress(void const * source, void * dest, int size);
