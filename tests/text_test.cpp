// VERIFIES 0x735060
// VERIFIES 0x735090
// VERIFIES 0x7350C0
// VERIFIES 0x735120
// VERIFIES 0x727CF0
// VERIFIES 0x735060 (CharToWideString), 0x735090 (WideToCharString),
// 0x7350C0 (WideToCharRing), 0x735120 (CharToWideRing) and 0x727CF0
// (strtrim). Expected values worked out by hand from the pseudocode.
#include "text/convert.h"
#include "text/strtrim.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool WideEquals(WideChar const * got, WideChar const * want)
{
	while (*got != 0 && *got == *want) {
		++got;
		++want;
	}
	return *got == *want;
}

void CheckTrim(char const * input, char const * want)
{
	char buffer[64];
	std::strcpy(buffer, input);
	strtrim(buffer);
	if (std::strcmp(buffer, want) != 0) {
		std::printf("FAIL strtrim(\"%s\"): got \"%s\" want \"%s\"\n", input, buffer, want);
		++failures;
	}
}

} // namespace

int main()
{
	// CharToWideString
	{
		WideChar wide[8] = {u'z', u'z', u'z', u'z', u'z', u'z', u'z', u'z'};
		CharToWideString(wide, "abc", -1);
		Check("widen unlimited", WideEquals(wide, u"abc"));
		CharToWideString(wide, "abcdef", 2);
		Check("widen capped at 2", WideEquals(wide, u"ab"));
		// The terminator lands at [capacity]; [3] keeps the earlier terminator.
		Check("widen cap terminator at [capacity]", wide[2] == 0 && wide[3] == 0 && wide[4] == u'z');
		CharToWideString(wide, "\x80\xff", -1);
		Check("widen is unsigned", wide[0] == 0x80 && wide[1] == 0xFF && wide[2] == 0);
		CharToWideString(wide, "abc", 0);
		Check("widen cap 0 writes only a terminator", wide[0] == 0 && wide[1] == 0xFF);
	}
	// WideToCharString
	{
		char narrow[8];
		std::memset(narrow, 'z', sizeof(narrow));
		WideToCharString(narrow, u"hi", -1);
		Check("narrow unlimited", std::strcmp(narrow, "hi") == 0);
		WideChar const mixed[] = {u'h', 0x0141, 0x4E2D, 0};
		WideToCharString(narrow, mixed, -1);
		Check("narrow keeps the low byte", narrow[0] == 'h' && narrow[1] == 0x41 && narrow[2] == 0x2D && narrow[3] == 0);
		WideToCharString(narrow, u"abcdef", 3);
		Check("narrow capped at 3", std::strcmp(narrow, "abc") == 0);
	}
	// WideToCharRing
	{
		Check("ring narrow null", WideToCharRing(nullptr) == nullptr);
		char * first = WideToCharRing(u"abc");
		Check("ring narrow text", std::strcmp(first, "abc") == 0);
		char * slots[7];
		for (int i = 0; i < 7; ++i) {
			slots[i] = WideToCharRing(u"x");
			Check("ring narrow slots differ", slots[i] != first);
			Check("ring narrow slot spacing", slots[i] == first + 0x400 * (i + 1));
		}
		Check("ring narrow wraps after 8", WideToCharRing(u"wrapped") == first);
		Check("ring narrow wrapped text", std::strcmp(first, "wrapped") == 0);

		static WideChar longText[3000];
		for (int i = 0; i < 2999; ++i) {
			longText[i] = u'q';
		}
		longText[2999] = 0;
		char * slot = WideToCharRing(longText);
		Check("ring narrow truncates to 1023", std::strlen(slot) == 1023);
		Check("ring narrow last byte zero", slot[0x3FF] == 0);
	}
	// CharToWideRing
	{
		Check("ring wide null", CharToWideRing(nullptr) == nullptr);
		WideChar * first = CharToWideRing("abc");
		Check("ring wide text", WideEquals(first, u"abc"));
		WideChar * second = CharToWideRing("\xff");
		Check("ring wide spacing", second == first + 0x400);
		Check("ring wide is unsigned", second[0] == 0xFF && second[1] == 0);
		for (int i = 0; i < 6; ++i) {
			CharToWideRing("x");
		}
		Check("ring wide wraps after 8", CharToWideRing("w") == first);

		static char longText[3000];
		std::memset(longText, 'q', 2999);
		longText[2999] = 0;
		WideChar * slot = CharToWideRing(longText);
		int length = 0;
		while (slot[length] != 0) {
			++length;
		}
		Check("ring wide truncates to 1023", length == 1023);
	}
	// strtrim
	CheckTrim("  hello  ", "hello");
	CheckTrim("\t\nabc", "abc");
	CheckTrim("abc  \t", "abc");
	CheckTrim("   ", "");
	CheckTrim("", "");
	CheckTrim("a", "a");
	CheckTrim(" a ", "a");
	CheckTrim("x y", "x y");
	CheckTrim(" \x80 ", "\x80");
	// The quirk (see strtrim.cpp): the trailing trim watches text[lead].
	CheckTrim("\x01\x1f z \x1f", "z \x1f");  // rest exactly as long as the lead: no trailing trim
	CheckTrim("    ab ", "ab");             // lead longer than the rest: full trim
	CheckTrim("   ab  ", "ab ");            // stops after zeroing index 3
	CheckTrim("  x   ", "x ");              // stops after zeroing index 2
	CheckTrim("  ab  ", "ab");              // index 2 is the last trailing space anyway
	CheckTrim(" abc   ", "abc");
	strtrim(nullptr);  // tolerated

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
