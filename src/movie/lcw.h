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

// (?) The VQA library's other LCW decoder (0x7C8110, hand-written assembly
// with no source, named by behavior): LCW_Uncompress's commands without
// the relative form (a first byte of 0 is the copy command 0x00), at most
// `size` bytes written, the answer how many were. Nothing in the executable
// calls it. Quirks kept: the count left lives in EAX, and the offset of a
// short copy (0x00 .. 0x7F) and the place of a copy 0xC0 .. 0xFD are loaded
// into its low half only, so with 64 KB or more left their high half is
// the count left's (a copy from 64 KB further back, or further on; FIX
// LCWAbsoluteOffsetHigh, see LCW_Uncompress_Absolute); a negative `size`
// bounds nothing (FIX LCWAbsoluteNegativeSize, see there).
int LCW_Uncompress_Absolute(void const * source, void * dest, int size);

// (?) The game's own LCW codec, used by LCWPipe and LCWStraw (the map's
// OverlayPack and OverlayDataPack, 0x5FD2E0 / 0x5FD6A0): the absolute
// form only, no size given to the decoder.
// Named after Westwood's later library (LCW_Comp / LCW_Uncomp); the
// executable has no names for them.
//
// Packs `length` bytes of `source` into `dest`; answers the bytes written.
// The output opens with a one-byte literal (0x81 and the first byte);
// then, byte by byte: a run of more than 0x40 equal bytes is a fill
// (0xFE); otherwise the longest earlier match (the last one of that
// length) found from the start of the source is a relative copy (3 .. 10
// bytes no more than 0xFFF back), an absolute copy (0xC0 .. 0xFD up to
// 0x40 bytes, 0xFF beyond), or for less than 3 bytes the byte joins a
// literal run (up to 63). The end mark 0x80 closes it. Offsets and counts
// are 16-bit words (a source over 64 KB wraps them). A run reaching the
// last byte leaves that byte out of the fill. The output can be larger
// than the source (by a quarter at worst; LCW_Worst_Size).
int LCW_Comp(void const * source, void * dest, int length);

// Room enough for LCW_Comp's output from `length` bytes (a command byte
// for every short literal after a copy at worst: five bytes for four).
constexpr int LCW_Worst_Size(int length)
{
	return length + length / 4 + 16;
}

// Unpacks the stream at `source` into `dest` up to its end mark (0x80);
// answers the bytes written. The commands are LCW_Uncompress's absolute
// form; the fill (0xFE) stores its byte four at a time on 4-byte
// addresses, as the executable does: it writes from the fill's start up
// to the next 4-byte address even when the count is smaller, may write up
// to four bytes past its count (the next command writes over them), and
// for a fill shorter than its way to that address rewrites the bytes
// before it back to the previous one with the fill byte. Packing in place
// (the source at the end of `dest`, as LCWStraw does) sees those stores.
//
// The executable's third argument is never read and the game passes 0;
// its stream is trusted. With FIX LcwDamagedStream `sourceLength` bytes
// are the stream and `room` the bytes at `dest`: a command that would
// read past the stream, write past the room or copy from outside it
// (before `dest` for a relative copy) stops the decoder there, answering
// the bytes written so far, and the fill's stores outside the room are
// dropped.
int LCW_Uncomp(void const * source, int sourceLength, void * dest, int room);

// (?) A second copy of LCW_Uncomp's code (0x552640, beside LCWStraw's
// functions), a __cdecl taking only the source and the destination; no
// caller in the executable. It decodes exactly as LCW_Uncomp, with the
// same change: `sourceLength` and `room` bound what the executable trusts.
// Named by behavior.
int LCW_Uncomp_Cdecl(void const * source, int sourceLength, void * dest, int room);
