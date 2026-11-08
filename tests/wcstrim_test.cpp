// VERIFIES 0x727D60
// VERIFIES 0x727D60 (wcstrim). Expected values worked out by hand from the
// pseudocode, including the trailing-trim quirk shared with strtrim.
#include "text/strtrim.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Equals(WideChar const * text, char16_t const * expected)
{
	for (; *text == *expected; ++text, ++expected) {
		if (*text == 0) {
			return true;
		}
	}
	return false;
}

} // namespace

int main()
{
	wcstrim(nullptr);  // tolerated

	WideChar hello[] = u"  hello  ";
	wcstrim(hello);
	Check("both ends", Equals(hello, u"hello"));

	// Lead 3: "ab  " remains, `first` points at index 3 (a space): that one
	// is zeroed, then `first` reads 0 and the loop stops: "ab ".
	WideChar ab[] = u"   ab  ";
	wcstrim(ab);
	Check("trailing quirk", Equals(ab, u"ab "));

	WideChar x[] = u"x";
	wcstrim(x);
	Check("single character", Equals(x, u"x"));

	WideChar empty[] = u"";
	wcstrim(empty);
	Check("empty", empty[0] == 0);

	WideChar blank[] = u"\t\n ";
	wcstrim(blank);
	Check("all whitespace", blank[0] == 0);

	WideChar trailing[] = u"abc \t";
	wcstrim(trailing);
	Check("trailing only", Equals(trailing, u"abc"));

	WideChar inner[] = u"a b";
	wcstrim(inner);
	Check("inner space kept", Equals(inner, u"a b"));

	// Units above 0x20 are not whitespace, including those above 0x7F.
	WideChar high[] = u" x ";
	wcstrim(high);
	Check("non-breaking space is not whitespace", Equals(high, u" x "));

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
