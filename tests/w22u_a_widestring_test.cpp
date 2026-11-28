// The wide string's members of wave 22u (WideWstring, runtime/wstring.h):
// SetChar, Replace, ToLower, ToUpper, UpperCopy, Resize, ResizeToChar,
// InsertChar, GetToken, ToInteger, FromInteger with a width, and the
// free operator+(WideChar const *, WideWstring const &). Expected values
// by hand from the disassembly (the narrow twins' behaviour where the
// code is the same).
// VERIFIES 0x7B7660
// VERIFIES 0x7B7690
// VERIFIES 0x7B76F0
// VERIFIES 0x7B77E0
// VERIFIES 0x7B7830
// VERIFIES 0x7B78D0
// VERIFIES 0x7B7980
// VERIFIES 0x7B72F0
// VERIFIES 0x7B7A60
// VERIFIES 0x7B7D80
// VERIFIES 0x7B7E40
// VERIFIES 0x7B8090
#include "runtime/fixes.h"
#include "runtime/wstring.h"

#include <cstdio>
#include <string>

namespace {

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
	// SetChar.
	{
		WideWstring text(u"abc");
		Check("set: inside", text.SetChar(u'X', 1) && Text(text) == u"aXc");
		Check("set: at the end fails", !text.SetChar(u'Y', 3) && Text(text) == u"aXc");
		WideWstring none;
		if constexpr (Fixes::Enabled) {
			// FIX WideWstringSetCharNull: the executable measures through null.
			Check("set: null fails", !none.SetChar(u'Z', 0) && none.Buffer == nullptr);
		}
	}
	// Replace.
	{
		WideWstring text(u"old");
		Check("replace: cut", text.Replace(2, u"hello") && Text(text) == u"he");
		Check("replace: shorter text", text.Replace(7, u"hi") && Text(text) == u"hi");
		Check("replace: null text", text.Replace(4, nullptr) && Text(text) == u"");
	}
	// Case.
	{
		WideWstring text(u"HeLLo Z@[`a{");
		text.ToLower();
		Check("lower: A to Z only", Text(text) == u"hello z@[`a{");
		text.ToUpper();
		Check("upper: a to z only", Text(text) == u"HELLO Z@[`A{");
		WideWstring const mixed(u"aBcé");
		WideWstring const upper = mixed.UpperCopy();
		Check("upper copy", Text(upper) == u"ABCé" && Text(mixed) == u"aBcé" && upper.Buffer != mixed.Buffer);
		WideWstring const none;
		Check("upper copy: null gives null", none.UpperCopy().Buffer == nullptr);
		WideWstring nothing;
		nothing.ToLower();
		nothing.ToUpper();
		Check("case: null stays null", nothing.Buffer == nullptr);
	}
	// Resize and ResizeToChar.
	{
		WideWstring text(u"hello");
		Check("resize: cut", text.Resize(3) && Text(text) == u"hel");
		Check("resize: longer keeps it", text.Resize(10) && Text(text) == u"hel");
		WideWstring none;
		Check("resize: null becomes empty", none.Resize(2) && Text(none) == u"");
		WideWstring word(u"hello");
		Check("resize to char", word.ResizeToChar(u'l') && Text(word) == u"he");
		Check("resize to char: none", !word.ResizeToChar(u'z') && Text(word) == u"he");
		Check("resize to char: the terminator keeps all", word.ResizeToChar(0) && Text(word) == u"he");
		WideWstring null;
		Check("resize to char: null", !null.ResizeToChar(u'a') && null.Buffer == nullptr);
	}
	// InsertChar.
	{
		WideWstring text(u"abcd");
		Check("insert: inside", text.InsertChar(u'X', 2) && Text(text) == u"abXcd");
		Check("insert: past the end clamps", text.InsertChar(u'Y', 10) && Text(text) == u"abXcdY");
		Check("insert: at 0", text.InsertChar(u'Z', 0) && Text(text) == u"ZabXcdY");
		Check("insert: 0 inserts nothing", text.InsertChar(0, 1) && Text(text) == u"ZabXcdY");
		WideWstring none;
		Check("insert: null takes the character", none.InsertChar(u'Q', 5) && Text(none) == u"Q");
	}
	// GetToken.
	{
		WideWstring const text(u" ab, cd");
		WideWstring token(u"before");
		Check("token: first", text.GetToken(0, u" ,", token) == 3 && Text(token) == u"ab");
		Check("token: second", text.GetToken(3, u" ,", token) == 7 && Text(token) == u"cd");
		Check("token: none left keeps the token", text.GetToken(7, u" ,", token) == -1 && Text(token) == u"cd");
		Check("token: negative start", text.GetToken(-1, u" ,", token) == -1);
		WideWstring const none;
		Check("token: null", none.GetToken(0, u",", token) == -1);
	}
	// ToInteger.
	{
		Check("integer: blanks, sign, stops at a letter", WideWstring(u"  -42x").ToInteger() == -42);
		Check("integer: plus", WideWstring(u"+7").ToInteger() == 7);
		Check("integer: too big saturates", WideWstring(u"99999999999").ToInteger() == 0x7FFFFFFF);
		Check("integer: too small saturates", WideWstring(u"-99999999999").ToInteger() == -0x7FFFFFFF - 1);
		Check("integer: none", WideWstring(u"x1").ToInteger() == 0);
		if constexpr (Fixes::Enabled) {
			// FIX WideWstringToIntegerNull: the executable reads through null.
			Check("integer: null", WideWstring().ToInteger() == 0);
		}
	}
	// FromInteger with a width.
	{
		WideWstring text;
		text.FromInteger(5, 2);
		Check("from integer: padded", Text(text) == u"05");
		WideWstring wide;
		wide.FromInteger(12, 2);
		Check("from integer: as wide as the width", Text(wide) == u"12");
		WideWstring negative;
		negative.FromInteger(-3, 3);
		Check("from integer: negative", Text(negative) == u"-03");
	}
	// operator+.
	{
		WideWstring const right(u"cd");
		Check("plus", Text(u"ab" + right) == u"abcd");
		Check("plus: null right", Text(u"ab" + WideWstring()) == u"ab");
		Check("plus: null left", Text(static_cast<WideChar const *>(nullptr) + right) == u"cd");
		Check("plus: both empty", Text(static_cast<WideChar const *>(nullptr) + WideWstring()) == u"");
	}

	if (failures == 0) {
		std::printf("w22u_a_widestring: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
