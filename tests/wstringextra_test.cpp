// VERIFIES 0x7B57A0 (Wstring::ReplaceAll), VERIFIES 0x7B5F10 (GetToken),
// VERIFIES 0x7B7F90 (FromWide), VERIFIES 0x7B7600 (WideWstring::Set),
// VERIFIES 0x7B71D0 (Insert), VERIFIES 0x7B7D90 (IsNarrowable) and VERIFIES
// 0x7B7ED0 (FromNarrow). Expected values worked out by hand from the
// pseudocode.
#include "runtime/fixes.h"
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

bool WideEquals(WideChar const * a, char16_t const * b)
{
	while (*a != 0 || *b != 0) {
		if (*a++ != *b++) {
			return false;
		}
	}
	return true;
}

} // namespace

int main()
{
	// ReplaceAll.
	Wstring text("abcabc");
	Check("replace", text.ReplaceAll("b", "XY") && std::strcmp(text.PeekBuffer(), "aXYcaXYc") == 0);
	Check("remove", text.ReplaceAll("XY", nullptr) && std::strcmp(text.PeekBuffer(), "acac") == 0);
	Check("not found", text.ReplaceAll("zz", "q") && std::strcmp(text.PeekBuffer(), "acac") == 0);
	Check("the whole string", text.ReplaceAll("acac", "") && std::strcmp(text.PeekBuffer(), "") == 0 && text.Buffer != nullptr);
	Wstring empty;
	Check("a null string becomes empty", empty.ReplaceAll("a", "b") && empty.Buffer != nullptr && empty.Buffer[0] == '\0');
	if constexpr (Fixes::Enabled) {
		// FIX WstringReplaceEmpty: the executable loops forever on an
		// empty needle, so only the fixed build is asked.
		Wstring loop("aaa");
		Check("empty needle: nothing (FIX WstringReplaceEmpty)", loop.ReplaceAll("", "b") && std::strcmp(loop.PeekBuffer(), "aaa") == 0);
	}

	// GetToken.
	Wstring list("  foo, bar,baz  ");
	Wstring token;
	Check("negative start", list.GetToken(-1, " ,", token) == -1);
	int next = list.GetToken(0, " ,", token);
	Check("first token", next == 5 && std::strcmp(token.PeekBuffer(), "foo") == 0);
	next = list.GetToken(next, " ,", token);
	Check("second token", next == 10 && std::strcmp(token.PeekBuffer(), "bar") == 0);
	next = list.GetToken(next, " ,", token);
	Check("third token", next == 14 && std::strcmp(token.PeekBuffer(), "baz") == 0);
	Check("nothing left", list.GetToken(next, " ,", token) == -1 && list.GetToken(100, " ,", token) == -1);
	Check("a null string has no token", empty.GetToken(0, " ", token) == -1);

	// WideWstring.
	WideWstring wide;
	Check("Set", wide.Set(u"HelloWorld") && WideEquals(wide.Buffer, u"HelloWorld"));
	Check("Insert in the middle", wide.Insert(u" ", 5) && WideEquals(wide.Buffer, u"Hello World"));
	Check("Insert past the end appends", wide.Insert(u"!", 99) && WideEquals(wide.Buffer, u"Hello World!"));
	Check("Insert at the start", wide.Insert(u">", 0) && WideEquals(wide.Buffer, u">Hello World!"));
	WideWstring fresh;
	Check("Insert into a null string copies", fresh.Insert(u"abc", 2) && WideEquals(fresh.Buffer, u"abc"));
	Check("Set null gives empty", fresh.Set(nullptr) && fresh.Buffer != nullptr && fresh.Buffer[0] == 0);
	Check("narrowable", wide.IsNarrowable() && fresh.IsNarrowable() && WideWstring().IsNarrowable());
	WideWstring accented;
	accented.Set(u"café");
	Check("Latin-1 is narrowable", accented.IsNarrowable());
	WideWstring far;
	far.Set(u"abĀ");
	Check("beyond a byte is not", !far.IsNarrowable());

	// Conversions.
	Wstring narrow("xyz");
	WideWstring converted;
	converted.FromNarrow(narrow);
	Check("FromNarrow", WideEquals(converted.Buffer, u"xyz"));
	converted.FromNarrow(empty);
	Check("FromNarrow of a null string", converted.Buffer != nullptr && converted.Buffer[0] == 0);
	Wstring back;
	back.FromWide(accented);
	Check("FromWide", std::strcmp(back.PeekBuffer(), "caf\xE9") == 0);
	WideWstring none;
	back.FromWide(none);
	Check("FromWide of a null string", back.Buffer != nullptr && back.Buffer[0] == '\0');

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
