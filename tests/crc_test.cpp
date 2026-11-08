// VERIFIES 0x4A1DE0 (CRCEngine::operator()) and VERIFIES 0x4A1FB0 (Crc32_Words).
// Expected values come from a step-by-step model of the pseudocode; whole
// words agree with the standard CRC-32 of the same bytes, short words show
// the game's padding.
#include "runtime/crc.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, unsigned got, unsigned want)
{
	if (got != want) {
		std::printf("FAIL %s: got %08x want %08x\n", what, got, want);
		++failures;
	}
}

unsigned Of(char const * text)
{
	CRCEngine crc;
	return crc(text, static_cast<int>(std::strlen(text)));
}

} // namespace

int main()
{
	Check("empty", Of(""), 0x00000000u);
	Check("two whole words", Of("12345678"), 0x9ae0daafu);        // = standard CRC-32
	Check("two words and one byte", Of("123456789"), 0x279637b1u); // padded, not 0xcbf43926
	Check("one byte", Of("A"), 0xeb978531u);
	Check("two bytes", Of("AB"), 0x421faa6eu);
	Check("three bytes", Of("ABC"), 0x33aff496u);
	Check("RULESMD.INI", Of("RULESMD.INI"), 0x8218f9f4u);
	Check("RA2MD.MIX", Of("RA2MD.MIX"), 0x33519c3au);

	CRCEngine split;
	split("123", 3);
	Check("split 123|45678", split("45678", 5), 0x9ae0daafu);

	CRCEngine aligned;
	aligned("1234", 4);
	Check("split 1234|5678", aligned("5678", 4), 0x9ae0daafu);

	CRCEngine staged;
	staged("AB", 2);
	Check("value while staged", staged(), 0x421faa6eu);
	Check("value asked twice", staged(), 0x421faa6eu);
	Check("staged then finished", staged("CD", 2), Of("ABCD"));

	unsigned char const word[4] = {'1', '2', '3', '4'};
	Check("words from zero", Crc32_Words(0, word, 4), Of("1234"));

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
