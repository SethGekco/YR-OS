#pragma once

// The 7-bit packed wide text of the game options lines unpacked (wave 22w,
// WOL pass): the inverse of Wstring::PackedFromWide (0x7B82E0) and
// Wstring::PackSevenBits (0x4335E0). MERGE: the executable's places are
// beside those (0x7B83E0 among WideWstring's, 0x433770 after the packer);
// they may move to runtime/wstring as WideWstring and Wstring members.

#include "runtime/wstring.h"

#include <cstddef>

namespace WOL {

// (?) The inverse of Wstring::PackSevenBits into `out`, at most `count`
// 16-bit characters: the first bit is bit 0 of `packed`'s first byte, then
// each further bit the next of `packed` (bit 7 of each byte, the marker,
// passed over: after every seventh bit read one more is skipped), put into
// `out` bit by bit (each byte zeroed as it is reached). After each 16 bits
// put in (the first bit of the next character written) one more character
// is counted, and a zero character ends it there. Else, `count` reached,
// the last character (count - 1) is zeroed. Answers the characters
// counted. A __fastcall (`packed` in ECX, `out` in EDX, `count` on the
// stack, ret 4). Named by behavior (0x433770). The executable reads
// `packed` unchecked (past the packed string's end) and, for a `count` of
// 0, writes the zero word before `out`; `size` is read only by FIX
// PackedReadBound in the body (zeros past it), and FIX PackedZeroCountWord
// leaves the word before `out` alone.
unsigned Unpack_Seven_Bits(unsigned char const * packed, std::size_t size, unsigned char * out, unsigned count);

// (?) The wide text packed by Wstring::PackedFromWide unpacked (the
// lobby's map description): ((length + 1) * 7 / 8 + 1) / 2 characters of
// room (2 more bytes allocated), Unpack_Seven_Bits into it, then the text
// up to its first zero character copied twice (wcslen each time) into the
// answer; a null `packed` reads as "". A packed text of a single
// character's room has that character zeroed (a two-byte text unpacks to
// ""). A __fastcall (the answer in ECX, `packed` in EDX). Named by
// behavior (0x7B83E0). The executable's block is not initialized, and
// for a packed text of no characters only its first byte is written
// before wcslen reads it; FIX PackedRoomUninitialized in the body zeroes
// the room first.
WideWstring Wide_From_Packed(Wstring const & packed);

} // namespace WOL
