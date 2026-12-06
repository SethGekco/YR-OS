// Read_ColorAdd's entries past the sixteen (wave 27c).
//
// VERIFIES 0x66D480
//
// From the disassembly: entry i of [ColorAdd] goes to +0x1874 + 3 * i
// (mov word [edx], ax; mov byte [edx+2], cl, edx stepping by 3) for every
// key of the section, with no bound. Entries 16 to 23 land byte by byte in
// LaserTargetColor (+0x18A4), IronCurtainColor (+0x18A8), BerserkColor
// (+0x18AC), ForceShieldColor (+0x18B0), DirectRockingCoefficient
// (+0x18B4) and FallBackCoefficient (+0x18B8). FIX ColorAddPastTable keeps
// only the sixteen.

#include "ini/cciniclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/straw.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int Failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++Failures;
	}
}

class TextStraw : public Straw
{
public:
	explicit TextStraw(std::string text) : Text(std::move(text)) {}
	int Get(void * buffer, int length) override
	{
		int const left = static_cast<int>(Text.size()) - Position;
		int const count = length < left ? length : left;
		std::memcpy(buffer, Text.data() + Position, static_cast<std::size_t>(count));
		Position += count;
		return count;
	}
	std::string Text;
	int Position = 0;
};

unsigned Bits(float value)
{
	unsigned bits = 0;
	std::memcpy(&bits, &value, 4);
	return bits;
}

} // namespace

int main()
{
	// Entries 0..15 then 16 = 1,2,3; 17 = 4,5,6; 18 = 7,8,9; 19..23 = 0x10+k.
	std::string text = "[ColorAdd]\r\n";
	for (int i = 0; i < 16; ++i) {
		text += "C" + std::to_string(i) + "=" + std::to_string(i) + ",0,0\r\n";
	}
	text += "C16=1,2,3\r\nC17=4,5,6\r\nC18=7,8,9\r\n";
	for (int i = 19; i < 25; ++i) {
		int const b = 0x10 + 3 * (i - 19);
		text += "C" + std::to_string(i) + "=" + std::to_string(b) + "," + std::to_string(b + 1) + ","
			+ std::to_string(b + 2) + "\r\n";
	}
	TextStraw straw(text);
	CCINIClass ini;
	Check("the text loads", ini.Load(straw, false));

	static RulesClass rules;
	rules.LaserTargetColor = 0x11223344;
	rules.IronCurtainColor = 0x55667788;
	rules.BerserkColor = 0x7EADBEEF;
	rules.ForceShieldColor = 0x01020304;
	rules.DirectRockingCoefficient = 1.0f;
	rules.FallBackCoefficient = 1.0f;
	Check("read", rules.Read_ColorAdd(&ini));
	Check("the sixteen", rules.ColorAdd[0].R == 0 && rules.ColorAdd[15].R == 15 && rules.ColorAdd[15].G == 0);
	if constexpr (Fixes::Enabled) {
		Check("FIX ColorAddPastTable: the fields after the table stay",
			rules.LaserTargetColor == 0x11223344 && rules.IronCurtainColor == 0x55667788
				&& rules.BerserkColor == 0x7EADBEEF && rules.ForceShieldColor == 0x01020304
				&& rules.DirectRockingCoefficient == 1.0f && rules.FallBackCoefficient == 1.0f);
	} else {
		// Bytes from +0x18A4: 01 02 03 | 04 05 06 | 07 08 09 | 10 11 12 |
		// 13 14 15 | 16 17 18 | 19 1A 1B | 1C 1D 1E (entry 23 ends at
		// +0x18BB); entry 24 falls in the object's last bytes.
		Check("LaserTargetColor from entries 16 and 17", static_cast<unsigned>(rules.LaserTargetColor) == 0x04030201u);
		Check("IronCurtainColor from entries 17 and 18", static_cast<unsigned>(rules.IronCurtainColor) == 0x08070605u);
		Check("BerserkColor from entries 18 and 19", static_cast<unsigned>(rules.BerserkColor) == 0x12111009u);
		Check("ForceShieldColor from entries 20 and 21", static_cast<unsigned>(rules.ForceShieldColor) == 0x16151413u);
		Check("DirectRockingCoefficient from entries 21 and 22", Bits(rules.DirectRockingCoefficient) == 0x1A191817u);
		Check("FallBackCoefficient from entries 22 and 23", Bits(rules.FallBackCoefficient) == 0x1E1D1C1Bu);
	}
	std::printf("%s\n", Failures == 0 ? "ok" : "FAILED");
	return Failures == 0 ? 0 : 1;
}
