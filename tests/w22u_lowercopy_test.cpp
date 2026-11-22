// VERIFIES 0x7B7740
// WideWstring::LowerCopy (wave 22u): 'A' to 'Z' lowered (the runtime's
// tolower on its ASCII path, so plus 0x20), every other code unit kept
// (accented capitals and the characters around the range included), the
// source untouched, a null string giving a null result. Expected values
// by hand from the disassembly.
#include "runtime/wstring.h"

#include <cstdio>
#include <string>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::u16string Text(WideWstring const & text)
{
	return text.Buffer != nullptr ? std::u16string(text.Buffer) : std::u16string(u"<null>");
}

} // namespace

int main()
{
	WideWstring const mixed(u"HeLLo Z@[`a WORLD Éİ");
	WideWstring const lower = mixed.LowerCopy();
	Check("lower: A to Z only", Text(lower) == u"hello z@[`a world Éİ");
	Check("lower: the source kept", Text(mixed) == u"HeLLo Z@[`a WORLD Éİ");
	Check("lower: a buffer of its own", lower.Buffer != mixed.Buffer);

	WideWstring const empty(u"");
	WideWstring const emptyLower = empty.LowerCopy();
	Check("lower: an empty string stays empty, not null", emptyLower.Buffer != nullptr && emptyLower.Buffer[0] == 0);

	WideWstring const none;
	Check("lower: null gives null", none.LowerCopy().Buffer == nullptr);

	if (failures == 0) {
		std::printf("w22u_lowercopy: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
