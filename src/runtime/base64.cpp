#include "runtime/base64.h"

namespace {

// The alphabet (0x8189C8) and the pad text (0x818A0C), both read through
// pointers in the data (0x7E3910 and 0x7E390C) that nothing changes.
char const Alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
char const Pad[] = "=";

// The decoder's table at 0x7E3914: each alphabet character's six bits,
// 0xFF for '=' and 0xFE (skipped) for every other byte.
struct CodeTable
{
	unsigned char Code[256];
};

constexpr CodeTable MakeCodes()
{
	CodeTable table{};
	for (unsigned char & code : table.Code) {
		code = 0xFE;
	}
	for (int i = 0; i < 64; ++i) {
		table.Code[static_cast<unsigned char>(Alphabet[i])] = static_cast<unsigned char>(i);
	}
	table.Code[static_cast<unsigned char>('=')] = 0xFF;
	return table;
}

constexpr CodeTable Codes = MakeCodes();

} // namespace

// gamemd 0x42FD30 Base64Encode(void const *, int, void *, int) (?)
int Base64Encode(void const * source, int slen, void * dest, int dlen)
{
	if (source == nullptr || slen == 0 || dest == nullptr || dlen == 0) {
		return 0;
	}
	unsigned char const * from = static_cast<unsigned char const *>(source);
	char * to = static_cast<char *>(dest);
	int total = 0;
	while (slen > 0 && dlen >= 4) {
		// Up to three bytes, the first one highest; `pad` counts the
		// missing ones.
		unsigned int packet = static_cast<unsigned int>(*from++) << 16;
		int pad;
		if (--slen == 0) {
			pad = 2;
		} else {
			packet |= static_cast<unsigned int>(*from++) << 8;
			if (--slen == 0) {
				pad = 1;
			} else {
				packet |= *from++;
				--slen;
				pad = 0;
			}
		}
		*to++ = Alphabet[(packet >> 18) & 0x3F];
		*to++ = Alphabet[(packet >> 12) & 0x3F];
		*to++ = pad < 2 ? Alphabet[(packet >> 6) & 0x3F] : Pad[0];
		*to++ = pad < 1 ? Alphabet[packet & 0x3F] : Pad[0];
		total += 4;
		dlen -= 4;
	}
	if (dlen > 0) {
		*to = '\0';
	}
	return total;
}

// gamemd 0x42FE50 Base64Decode(void const *, int, void *, int) (?)
int Base64Decode(void const * source, int slen, void * dest, int dlen)
{
	if (source == nullptr || slen == 0 || dest == nullptr || dlen == 0) {
		return 0;
	}
	unsigned char const * from = static_cast<unsigned char const *>(source);
	unsigned char * to = static_cast<unsigned char *>(dest);
	int total = 0;
	while (slen > 0 && dlen > 0) {
		unsigned int packet = 0;
		int count = 0;
		while (slen > 0) {
			unsigned char const code = Codes.Code[*from++];
			--slen;
			if (code == 0xFF) {
				slen = 0; // '=': the text ends here
				break;
			}
			if (code != 0xFE) {
				// The executable masks the six bits out before it ORs them
				// in; they are still clear.
				packet |= static_cast<unsigned int>(code & 0x3F) << (18 - 6 * count);
				++count;
				if (count >= 4) {
					break;
				}
			}
		}
		*to++ = static_cast<unsigned char>(packet >> 16);
		--dlen;
		++total;
		if (dlen > 0 && count > 2) {
			*to++ = static_cast<unsigned char>(packet >> 8);
			--dlen;
			++total;
		}
		if (dlen > 0 && count > 3) {
			*to++ = static_cast<unsigned char>(packet);
			--dlen;
			++total;
		}
	}
	return total;
}
