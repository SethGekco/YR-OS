// The 7-bit packed wide text of the game options lines unpacked (wave 22w,
// WOL pass).

#include "wol/packedtext.h"

#include <cstring>
#include <string>
#include <vector>

// gamemd 0x433770 WOL::Unpack_Seven_Bits(unsigned char const *, std::size_t, unsigned char *, unsigned) (?)
unsigned WOL::Unpack_Seven_Bits(unsigned char const * packed, std::size_t size, unsigned char * out, unsigned count)
{
	std::size_t at = 0;      // ESI, as an index
	unsigned inBit = 0;      // BL
	unsigned outBit = 0;     // [esp+0x20]
	unsigned read = 0;       // [esp+0x18]
	int written = 0;         // [esp+0x14]
	unsigned counted = 0;    // [esp+0x10]
	auto const byte = [packed, size](std::size_t index) -> unsigned {
		return index < size ? packed[index] : 0u;
	};
	unsigned char * to = out; // EDI
	*to = static_cast<unsigned char>(byte(0) & 1);
	if (count == 0) {
		return 0; // the word at out - 2 zeroed in the executable
	}
	do {
		++read;
		if (read % 7 == 0) { // the marker bit passed over
			if (++inBit == 8) {
				inBit = 0;
				++at;
			}
		}
		if (++inBit == 8) {
			inBit = 0;
			++at;
		}
		unsigned const bit = (byte(at) & (1u << inBit)) != 0 ? 1u : 0u; // test, setg
		if (++outBit == 8) {
			++to;
			outBit = 0;
			*to = 0;
		}
		*to = static_cast<unsigned char>(*to | (bit << outBit));
		++written;
		if (written % 16 == 0) { // and 0x8000000F, the signed remainder
			++counted;
			if ((to[-2] | to[-1]) == 0) { // the word before the byte being filled
				return counted;
			}
		}
	} while (counted < count);
	out[count * 2 - 2] = 0;
	out[count * 2 - 1] = 0;
	return counted;
}

// gamemd 0x7B83E0 WOL::Wide_From_Packed(Wstring const &) (?)
WideWstring WOL::Wide_From_Packed(Wstring const & packed)
{
	char const * const text = packed.Buffer != nullptr ? packed.Buffer : ""; // 0x889F64 for null
	std::size_t const length = packed.Buffer != nullptr ? std::strlen(packed.Buffer) : 0; // repnz scasb
	unsigned const room = static_cast<unsigned>(((length + 1) * 7 >> 3) + 1) / 2; // cdq, sar
	std::vector<unsigned char> block(room * 2 + 2, 0); // 0x7C8E17
	Unpack_Seven_Bits(reinterpret_cast<unsigned char const *>(text), length + 1, block.data(), room);
	// The two copies (wcslen 0x7CA405, wcscpy 0x7CA489 each, the blocks
	// freed with 0x7C8B3D) are one here.
	WideChar unit = 0;
	std::u16string copy;
	for (std::size_t i = 0; i + 1 < block.size(); i += 2) {
		unit = static_cast<WideChar>(block[i] | block[i + 1] << 8);
		if (unit == 0) {
			break;
		}
		copy.push_back(static_cast<char16_t>(unit));
	}
	WideWstring result;
	result.Buffer = new WideChar[copy.size() + 1];
	for (std::size_t i = 0; i < copy.size(); ++i) {
		result.Buffer[i] = static_cast<WideChar>(copy[i]);
	}
	result.Buffer[copy.size()] = 0;
	return result;
}
