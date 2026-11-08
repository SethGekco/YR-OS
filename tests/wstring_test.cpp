// VERIFIES 0x7B4620
// VERIFIES 0x7B4630
// VERIFIES 0x7B4690
// VERIFIES 0x7B46F0
// VERIFIES 0x7B4710
// VERIFIES 0x7B4780
// VERIFIES 0x7B47F0
// VERIFIES 0x7B5400
// VERIFIES 0x7B5440
// VERIFIES 0x7B54B0
// VERIFIES 0x7B66C0
// VERIFIES 0x7B6760
// VERIFIES 0x7B7100
// VERIFIES 0x7B7140
// VERIFIES 0x7B4620, 0x7B4630, 0x7B4690, 0x7B46F0, 0x7B4710, 0x7B4780,
// 0x7B47F0, 0x7B5400, 0x7B5440, 0x7B54B0 (Wstring) and 0x7B66C0, 0x7B6760,
// 0x7B7100, 0x7B7140 (WideWstring). Expected values worked out by hand from
// the pseudocode.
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

} // namespace

int main()
{
	Wstring none;
	Check("default is null", none.Buffer == nullptr);
	Check("null length 0", none.Length() == 0);
	Check("null peeks empty", std::strcmp(none.PeekBuffer(), "") == 0);
	Check("null peeks empty (mutable)", std::strcmp(static_cast<Wstring &>(none).PeekBuffer(), "") == 0);
	Check("null == nullptr", none == static_cast<char const *>(nullptr));
	Check("null != \"\"", !(none == ""));
	Check("null != \"\" (operator!=)", none != "");
	Check("null == null (operator!=)", !(none != static_cast<char const *>(nullptr)));

	Wstring abc("abc");
	Check("abc buffer", abc.Buffer != nullptr && std::strcmp(abc.Buffer, "abc") == 0);
	Check("abc length", abc.Length() == 3);
	Check("abc == abc", abc == "abc");
	Check("abc != abd", abc != "abd");
	Check("abc == abd false", !(abc == "abd"));
	Check("abc != ab", abc != "ab");
	Check("abc != nullptr", abc != static_cast<char const *>(nullptr));
	Check("abc == nullptr false", !(abc == static_cast<char const *>(nullptr)));
	Check("abc peeks itself", abc.PeekBuffer() == abc.Buffer);

	Wstring fromNull(static_cast<char const *>(nullptr));
	Check("from nullptr allocates", fromNull.Buffer != nullptr);
	Check("from nullptr is empty", fromNull.Length() == 0 && fromNull.Buffer[0] == 0);
	Check("from nullptr == \"\"", fromNull == "");

	Wstring copy(abc);
	Check("copy has its own buffer", copy.Buffer != abc.Buffer);
	Check("copy == original", copy == abc);
	Check("copy == text", copy == "abc");

	Wstring copyOfNull(none);
	Check("copy of null stays null", copyOfNull.Buffer == nullptr);
	Check("null == null (Wstring)", copyOfNull == none);
	Check("null != abc (Wstring)", !(none == abc));
	Check("abc != null (Wstring)", !(abc == none));

	Wstring empty("");
	Check("\"\" == from nullptr", empty == fromNull);
	Check("\"\" != null string", !(empty == none));

	// Byte compare, not signed char: 0x80 sorts after 'a'.
	Wstring high("\x80");
	Check("high byte equal", high == "\x80");
	Check("high byte differs", high != "a");

	WideWstring wnone;
	Check("wide default is null", wnone.Buffer == nullptr);
	Check("wide null peeks empty", wnone.PeekBuffer()[0] == 0);
	Check("wide null peeks empty (mutable)", static_cast<WideWstring &>(wnone).PeekBuffer()[0] == 0);
	WideWstring wtext;
	wtext.Buffer = new WideChar[3];
	wtext.Buffer[0] = u'h';
	wtext.Buffer[1] = u'i';
	wtext.Buffer[2] = 0;
	Check("wide peeks itself", wtext.PeekBuffer() == wtext.Buffer);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
