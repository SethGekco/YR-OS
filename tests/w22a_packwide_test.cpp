// A wide text packed seven bits a byte (wave 22a foundation):
// Wstring::PackSevenBits (0x4335E0) and Wstring::PackedFromWide (0x7B82E0,
// the packing the map description of WOL::Options_Text and
// NetShare::LAN_Options_Text goes through; the WOL forwarder calls it
// since wave 22a). Expected bytes from a small Python model of the
// disassembly's loop (bits taken low first from each byte, seven a byte,
// bit 7 a 1 before each further seven).
// VERIFIES 0x4335E0
// VERIFIES 0x7B82E0
#include "runtime/wstring.h"

#include <cstdio>
#include <cstring>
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

bool Bytes(char const * text, std::vector<unsigned> const & expected)
{
	if (text == nullptr || std::strlen(text) != expected.size()) {
		return false;
	}
	for (std::size_t i = 0; i < expected.size(); ++i) {
		if (static_cast<unsigned char>(text[i]) != expected[i]) {
			return false;
		}
	}
	return true;
}

} // namespace

int main()
{
	// The packer alone: "AB" with its terminator, 48 bits into 7 bytes,
	// 7 reached; the last byte only the terminator's zeros.
	{
		WideChar const ab[] = u"AB";
		unsigned char packed[8];
		std::memset(packed, 0xEE, sizeof packed);
		int const reached = Wstring::PackSevenBits(reinterpret_cast<unsigned char const *>(ab), packed, 48);
		unsigned const expected[7] = {0xC1, 0x80, 0x88, 0x82, 0x80, 0x80, 0x00};
		Check("pack: 7 bytes reached", reached == 7);
		Check("pack: the bytes", packed[0] == expected[0]
			&& packed[1] == expected[1] && packed[2] == expected[2] && packed[3] == expected[3]
			&& packed[4] == expected[4] && packed[5] == expected[5] && packed[6] == expected[6]);
		Check("pack: nothing past the block", packed[7] == 0xEE);
		// One bit: the first byte only.
		unsigned char one[2] = {0xEE, 0xEE};
		unsigned char const source = 0x03;
		Check("pack: one bit", Wstring::PackSevenBits(&source, one, 1) == 1 && one[0] == 1 && one[1] == 0xEE);
	}

	// The wide text through the packing.
	WideWstring const ab(u"AB");
	Wstring const packedAB = Wstring::PackedFromWide(ab);
	Check("text AB", Bytes(packedAB.Buffer, {0xC1, 0x80, 0x88, 0x82, 0x80, 0x80}));

	WideWstring const map(u"Map 1");
	Wstring const packedMap = Wstring::PackedFromWide(map);
	Check("text Map 1", Bytes(packedMap.Buffer,
		{0xCD, 0x80, 0x84, 0x83, 0x80, 0x8E, 0x80, 0x90, 0x80, 0xE2, 0x80, 0x80, 0x80}));

	// Empty and null wide strings: the terminator alone, two bytes.
	WideWstring empty;
	Wstring const packedNull = Wstring::PackedFromWide(empty);
	Check("null wide string", Bytes(packedNull.Buffer, {0x80, 0x80}));
	WideWstring const blank(u"");
	Wstring const packedEmpty = Wstring::PackedFromWide(blank);
	Check("empty wide string", Bytes(packedEmpty.Buffer, {0x80, 0x80}));

	if (failures == 0) {
		std::printf("w22a packwide: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
