// The 7-bit packed wide text unpacked (wave 22w, WOL pass):
// WOL::Unpack_Seven_Bits (0x433770) and WOL::Wide_From_Packed (0x7B83E0).
// Expected values by hand from the disassembly's loop (the first bit bit
// 0 of the first byte; then per bit read one more, after every seventh
// read one skipped; a character counted after each 16 bits put in, when
// the first bit of the next is written; the last character zeroed when
// the count is reached):
//  - "\xC1\x80\x80\x80" (u"A" as the packer makes it, 4 bytes): room
//    ((5 * 7 >> 3) + 1) / 2 = 2; bits 0..15 are 0x41, 0x00, the second
//    character zero: 2 counted, u"A";
//  - "PK": room ((3 * 7 >> 3) + 1) / 2 = 1; bits 0..15 are 0xD0, 0x25
//    (P's bits 0 to 6, K's 0 to 6, the terminator's 0 and 1), not zero:
//    1 counted, then character 0 zeroed: u"";
//  - "": room 0, only the first byte written (bit 0 of the terminator):
//    u"".
// And a round trip through Wstring::PackedFromWide (0x7B82E0).
// VERIFIES 0x433770
// VERIFIES 0x7B83E0
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "wol/packedtext.h"

#include <cstdio>
#include <cstring>
#include <string>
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

std::u16string Text(WideWstring const & wide)
{
	std::u16string out;
	for (WideChar const * c = wide.PeekBuffer(); c != nullptr && *c != 0; ++c) {
		out.push_back(static_cast<char16_t>(*c));
	}
	return out;
}

} // namespace

int main()
{
	// The unpacking itself.
	{
		unsigned char const packed[] = {0xC1, 0x80, 0x80, 0x80, 0x00};
		std::vector<unsigned char> out(6, 0xEE);
		unsigned const counted = WOL::Unpack_Seven_Bits(packed, sizeof packed, out.data(), 2);
		Check("A: two counted, the zero character found", counted == 2);
		Check("A: 0x41 0x00 0x00 0x00, the next byte's first bit", out[0] == 0x41 && out[1] == 0 && out[2] == 0
			&& out[3] == 0 && out[4] == 0 && out[5] == 0xEE);
	}
	{
		unsigned char const packed[] = {'P', 'K', 0};
		std::vector<unsigned char> out(4, 0xEE);
		unsigned const counted = WOL::Unpack_Seven_Bits(packed, sizeof packed, out.data(), 1);
		Check("PK: one counted, the last character zeroed", counted == 1 && out[0] == 0 && out[1] == 0
			&& out[2] == 0 && out[3] == 0xEE);
	}
	{
		// Two zero bytes after the string: what the executable reads past
		// its end here (FIX PackedReadBound reads zeros past `size`).
		unsigned char const packed[] = {'P', 'K', 0, 0, 0};
		std::vector<unsigned char> out(6, 0xEE);
		// Room for two: 0x25D0, then the terminator's bits (0) found.
		unsigned const counted = WOL::Unpack_Seven_Bits(packed, 3, out.data(), 2);
		Check("PK, room for two: 0x25D0 then zero", counted == 2 && out[0] == 0xD0 && out[1] == 0x25 && out[2] == 0
			&& out[3] == 0);
	}
	{
		// No room: the first bit only; the word before `out` zeroed (the
		// executable's count * 2 - 2), which FIX PackedZeroCountWord leaves.
		unsigned char const packed[] = {0x03};
		unsigned char buffer[4] = {0xEE, 0xEE, 0xEE, 0xEE};
		unsigned char * const out = buffer + 2;
		Check("no room: the first bit only", WOL::Unpack_Seven_Bits(packed, sizeof packed, out, 0) == 0
			&& out[0] == 1 && out[1] == 0xEE);
		if constexpr (Fixes::Enabled) {
			Check("no room: the word before left (fix)", buffer[0] == 0xEE && buffer[1] == 0xEE);
		} else {
			Check("no room: the word before zeroed", buffer[0] == 0 && buffer[1] == 0);
		}
	}

	// The wide text.
	Check("A", Text(WOL::Wide_From_Packed(Wstring("\xC1\x80\x80\x80"))) == u"A");
	Check("PK: the only room zeroed", Text(WOL::Wide_From_Packed(Wstring("PK"))) == u"");
	if constexpr (Fixes::Enabled) {
		// FIX PackedRoomUninitialized: an empty or null packed text reads
		// an uninitialized byte in the executable.
		Check("empty", Text(WOL::Wide_From_Packed(Wstring(""))) == u"");
		Check("null", Text(WOL::Wide_From_Packed(Wstring())) == u"");
	}
	for (char16_t const * text : {u"New", u"A", u"Map of the Week", u"été 你"}) {
		Wstring const packed = Wstring::PackedFromWide(WideWstring(reinterpret_cast<WideChar const *>(text)));
		Check("round trip", Text(WOL::Wide_From_Packed(packed)) == text);
	}

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w22w_packedtext: all passed\n");
	return 0;
}
