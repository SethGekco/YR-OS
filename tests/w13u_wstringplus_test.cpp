// Wstring::operator+(char const *) (wave 13b, upper range): a new string
// of this one with the text after it; this one unchanged; a null text
// copies, a null string takes the text, two nulls stay null. Expected
// values by hand from the disassembly. The member string + string
// (0x7B4ED0) and the free wide string + wide string (0x7B8170) are the
// same steps as the free (0x7B64E0) and member (0x7B6CB0) forms one
// definition stands for: a copy of the left (null stays null) with the
// right's text ("" for null) catted on, never null.
// VERIFIES 0x7B4DA0
// VERIFIES 0x7B4ED0
// VERIFIES 0x7B8170
#include "runtime/wstring.h"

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

bool Holds(Wstring const & string, char const * text)
{
	char const * const buffer = string.Buffer;
	return buffer != nullptr && std::strcmp(buffer, text) == 0;
}

void Test()
{
	Wstring const left("ab");
	Wstring const joined = left + "cd";
	Check("joined", Holds(joined, "abcd"));
	Check("the left string unchanged", Holds(left, "ab"));
	Check("a buffer of its own", joined.Buffer != left.Buffer);

	Wstring const copy = left + nullptr;
	Check("null text: a copy", Holds(copy, "ab") && copy.Buffer != left.Buffer);

	Wstring const empty;
	Wstring const taken = empty + "xy";
	Check("null string: the text", Holds(taken, "xy") && empty.Buffer == nullptr);

	Wstring const none = empty + nullptr;
	Check("two nulls: null", none.Buffer == nullptr);

	Wstring const blank("");
	Wstring const blanks = blank + "";
	Check("two empties: empty, not null", Holds(blanks, ""));

	Wstring const chained = left + "c" + "d" + "e";
	Check("chained", Holds(chained, "abcde"));
}

} // namespace

bool WideHolds(WideWstring const & string, WideChar const * text)
{
	WideChar const * const buffer = string.Buffer;
	if (buffer == nullptr) {
		return false;
	}
	int i = 0;
	for (; text[i] != 0; ++i) {
		if (buffer[i] != text[i]) {
			return false;
		}
	}
	return buffer[i] == 0;
}

void TestTwins()
{
	Wstring const ab("ab");
	Wstring const cd("cd");
	Wstring none;
	Check("string + string", Holds(ab + cd, "abcd") && Holds(ab, "ab") && Holds(cd, "cd"));
	Check("string + null", Holds(ab + none, "ab"));
	Check("null + string", Holds(none + cd, "cd"));
	Wstring const both = none + none;
	Check("null + null: empty, not null", both.Buffer != nullptr && both.Buffer[0] == 0);
	Check("the results are new blocks", (ab + cd).Buffer != ab.Buffer);

	WideWstring const wab(u"ab");
	WideWstring const wcd(u"cd");
	WideWstring wnone;
	Check("wide + wide", WideHolds(wab + wcd, u"abcd") && WideHolds(wab, u"ab"));
	Check("wide + null", WideHolds(wab + wnone, u"ab"));
	Check("null + wide", WideHolds(wnone + wcd, u"cd"));
	WideWstring const wboth = wnone + wnone;
	Check("wide null + null: empty, not null", wboth.Buffer != nullptr && wboth.Buffer[0] == 0);
}

int main()
{
	Test();
	TestTwins();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
