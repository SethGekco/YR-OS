// VERIFIES 0x7B4620
// VERIFIES 0x7B4630
// VERIFIES 0x7B4690
// VERIFIES 0x7B46F0
// VERIFIES 0x7B4710
// VERIFIES 0x7B4780
// VERIFIES 0x7B47F0
// VERIFIES 0x7B4860
// VERIFIES 0x7B48D0
// VERIFIES 0x7B4940
// VERIFIES 0x7B4A10
// VERIFIES 0x7B4C20
// VERIFIES 0x7B4CD0
// VERIFIES 0x7B5020
// VERIFIES 0x7B50F0
// VERIFIES 0x7B51B0
// VERIFIES 0x7B51D0
// VERIFIES 0x7B5230
// VERIFIES 0x7B5340
// VERIFIES 0x7B5360
// VERIFIES 0x7B5400
// VERIFIES 0x7B5410
// VERIFIES 0x7B5440
// VERIFIES 0x7B54B0
// VERIFIES 0x7B5A40
// VERIFIES 0x7B5AE0
// VERIFIES 0x7B5B30
// VERIFIES 0x7B5B80
// VERIFIES 0x7B5C50
// VERIFIES 0x7B5CA0
// VERIFIES 0x7B5D70
// VERIFIES 0x7B5E30
// VERIFIES 0x7B6280
// VERIFIES 0x7B6290
// VERIFIES 0x7B6320
// VERIFIES 0x7B63C0
// VERIFIES 0x7B64E0
// VERIFIES 0x7B6630
// VERIFIES 0x7B66C0
// VERIFIES 0x7B66D0
// VERIFIES 0x7B6720
// VERIFIES 0x7B6760
// VERIFIES 0x7B6780
// VERIFIES 0x7B67C0
// VERIFIES 0x7B6880
// VERIFIES 0x7B68E0
// VERIFIES 0x7B6970
// VERIFIES 0x7B6AE0
// VERIFIES 0x7B6B60
// VERIFIES 0x7B6BE0
// VERIFIES 0x7B6CB0
// VERIFIES 0x7B6D90
// VERIFIES 0x7B6E20
// VERIFIES 0x7B6EC0
// VERIFIES 0x7B6F40
// VERIFIES 0x7B7040
// VERIFIES 0x7B7060
// VERIFIES 0x7B7100
// VERIFIES 0x7B7110
// VERIFIES 0x7B7140
// VERIFIES 0x7B7150
// VERIFIES 0x7B7180
// VERIFIES 0x7B71B0
// VERIFIES the Wstring methods 0x7B4620-0x7B6630 and the WideWstring
// methods 0x7B66C0-0x7B71B0 listed above. Expected values worked out by
// hand from the pseudocode.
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

bool Is(Wstring const & s, char const * text)
{
	return s.Buffer != nullptr && std::strcmp(s.Buffer, text) == 0;
}

bool WideIs(WideWstring const & s, char16_t const * text)
{
	if (s.Buffer == nullptr) {
		return false;
	}
	for (std::size_t i = 0;; ++i) {
		if (s.Buffer[i] != text[i]) {
			return false;
		}
		if (text[i] == 0) {
			return true;
		}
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

	// operator!=(Wstring const &)
	Check("null != null (Wstring) is false", !(none != copyOfNull));
	Check("null != abc (Wstring)", none != abc && abc != none);
	Check("abc != abc (Wstring) is false", !(abc != copy));
	Check("abc != abd (Wstring)", abc != Wstring("abd"));

	// Byte compare, not signed char: 0x80 sorts after 'a'.
	Wstring high("\x80");
	Check("high byte equal", high == "\x80");
	Check("high byte differs", high != "a");

	// operator=(char const *)
	{
		Wstring s("old");
		s = "new";
		Check("assign text", Is(s, "new"));
		s = static_cast<char const *>(nullptr);
		Check("assign null text gives empty", s.Buffer != nullptr && s.Buffer[0] == 0);
		Wstring n;
		n = "x";
		Check("assign to null string", Is(n, "x"));
	}
	// operator=(Wstring const &)
	{
		Wstring a("alpha");
		Wstring b("beta");
		a = b;
		Check("assign string", Is(a, "beta") && a.Buffer != b.Buffer);
		Wstring n1;
		Wstring n2;
		n1 = n2;
		Check("null = null stays null", n1.Buffer == nullptr);
		a = n1;
		Check("string = null becomes empty, not null", a.Buffer != nullptr && a.Buffer[0] == 0);
		n1 = b;
		Check("null = string copies", Is(n1, "beta"));
		char * before = n1.Buffer;
		n1 = Wstring("beta");
		Check("equal text keeps the buffer", n1.Buffer == before);
	}
	// Concat and operator+=
	{
		Wstring s("ab");
		Check("Concat answers true", s.Concat("cd") && Is(s, "abcd"));
		Check("Concat null is a no-op", s.Concat(nullptr) && Is(s, "abcd"));
		Wstring n;
		n.Concat("x");
		Check("Concat on null string", Is(n, "x"));
		s += "e";
		Check("+= text", Is(s, "abcde"));
		s += static_cast<char const *>(nullptr);
		Check("+= null text is a no-op", Is(s, "abcde"));
		s += Wstring("f");
		Check("+= string", Is(s, "abcdef"));
		Wstring nothing;
		s += nothing;
		Check("+= null string appends nothing", Is(s, "abcdef"));
		Wstring n2;
		n2 += nothing;
		Check("null += null gives empty", n2.Buffer != nullptr && n2.Buffer[0] == 0);
	}
	// TrimRange
	{
		Wstring s("0123456789");
		Check("TrimRange middle", s.TrimRange(2, 3) && Is(s, "0156789"));
		Check("TrimRange past the end pulls back", s.TrimRange(5, 10) && Is(s, ""));
		Wstring t("abcdef");
		Check("TrimRange negative start shrinks the count", t.TrimRange(-2, 4) && Is(t, "cdef"));
		Check("TrimRange zero count", !t.TrimRange(1, 0) && Is(t, "cdef"));
		Check("TrimRange count beyond the length", t.TrimRange(0, 100) && Is(t, ""));
		Wstring n;
		Check("TrimRange on null", !n.TrimRange(0, 1));
	}
	// RemoveCharacter / RemoveSpaces
	{
		Wstring s("a b  c\td");
		Check("RemoveCharacter", s.RemoveCharacter(' ') && Is(s, "abc\td"));
		Check("RemoveCharacter absent", !s.RemoveCharacter('z') && Is(s, "abc\td"));
		Wstring n;
		Check("RemoveCharacter on null", !n.RemoveCharacter('a'));
		Wstring t(" x\t y ");
		t.RemoveSpaces();
		Check("RemoveSpaces", Is(t, "xy"));
		Check("RemoveCharacter NUL does nothing", !t.RemoveCharacter(0) && Is(t, "xy"));
	}
	// TrimToFirstDifference / TrimTrailingCharacters
	{
		Wstring s("  \t hello  ");
		s.TrimToFirstDifference(Wstring(" \t"));
		Check("TrimToFirstDifference", Is(s, "hello  "));
		s.TrimTrailingCharacters(Wstring(" "));
		Check("TrimTrailingCharacters", Is(s, "hello"));
		Wstring all("xxxx");
		all.TrimTrailingCharacters(Wstring("x"));
		Check("TrimTrailingCharacters everything", Is(all, ""));
		Wstring n;
		n.TrimTrailingCharacters(Wstring("x"));
		Check("TrimTrailingCharacters on null gives empty", n.Buffer != nullptr && n.Buffer[0] == 0);
		Wstring u("abc");
		u.TrimToFirstDifference(none);
		Check("TrimToFirstDifference with a null set", Is(u, "abc"));
	}
	// ReleaseBuffer / Reverse / GetChar
	{
		Wstring s("abc");
		s.ReleaseBuffer();
		Check("ReleaseBuffer", s.Buffer == nullptr);
		s.Reverse(4);
		Check("Reverse allocates zeros", s.Buffer != nullptr && s.Buffer[0] == 0 && s.Buffer[3] == 0);
		s.Reverse(-1);
		Check("Reverse negative frees", s.Buffer == nullptr);
		Wstring t("xyz");
		Check("GetChar", t.GetChar(0) == 'x' && t.GetChar(2) == 'z' && t[1] == 'y');
		Check("GetChar past the end", t.GetChar(3) == 0 && t.GetChar(static_cast<unsigned>(-1)) == 0);
		Check("GetChar on null", s.GetChar(0) == 0);
	}
	// Set / Replace
	{
		Wstring s;
		Check("Set", s.Set("set") && Is(s, "set"));
		Check("Replace cuts", s.Replace(2, "hello") && Is(s, "he"));
		Check("Replace pads", s.Replace(4, "hi") && Is(s, "hi") && s.Buffer[3] == 0);
		Check("Replace null", s.Replace(3, nullptr) && s.Buffer[0] == 0 && s.Buffer[3] == 0);
	}
	// ToLower / ToUpper and copies
	{
		Wstring s("MiXeD 123 \xC9");
		Wstring lower = s.LowerCopy();
		Check("LowerCopy", Is(lower, "mixed 123 \xC9") && Is(s, "MiXeD 123 \xC9"));
		Wstring upper = s.UpperCopy();
		Check("UpperCopy", Is(upper, "MIXED 123 \xC9"));
		s.ToLower();
		Check("ToLower", Is(s, "mixed 123 \xC9"));
		s.ToUpper();
		Check("ToUpper", Is(s, "MIXED 123 \xC9"));
		Wstring n;
		n.ToLower();
		Check("ToLower on null", n.Buffer == nullptr);
		Check("LowerCopy of null is null", n.LowerCopy().Buffer == nullptr);
	}
	// Resize / ResizeToChar
	{
		Wstring s("filename.ext");
		Check("ResizeToChar", s.ResizeToChar('.') && Is(s, "filename"));
		Check("ResizeToChar absent", !s.ResizeToChar('.') && Is(s, "filename"));
		Check("Resize", s.Resize(4) && Is(s, "file"));
		Check("Resize longer keeps the text", s.Resize(6) && Is(s, "file"));
		Wstring n;
		Check("ResizeToChar on null", !n.ResizeToChar('a'));
		Check("Resize on null gives empty", n.Resize(2) && n.Buffer != nullptr && n.Buffer[0] == 0);
	}
	// FromInteger / ToInteger
	{
		Wstring s;
		s.FromInteger(-42);
		Check("FromInteger", Is(s, "-42"));
		Check("ToInteger", s.ToInteger() == -42);
		Wstring z;
		z.FromInteger(7, 3);
		Check("FromInteger with zeros", Is(z, "007"));
		Wstring w;
		w.FromInteger(12345, 2);
		Check("FromInteger width below the digits", Is(w, "12345"));
		Wstring n;
		Check("ToInteger of null", n.ToInteger() == 0);
		Check("ToInteger of text", Wstring("12abc").ToInteger() == 12);
	}
	// Contains
	{
		Wstring s("hello");
		Check("Contains", s.Contains("xyl") && !s.Contains("xyz") && !s.Contains(nullptr) && !s.Contains(""));
		Check("Contains on null", !none.Contains("h"));
	}
	// operator+
	{
		Wstring r = "ab" + Wstring("cd");
		Check("text + string", Is(r, "abcd"));
		Wstring r2 = static_cast<char const *>(nullptr) + Wstring("cd");
		Check("null text + string", Is(r2, "cd"));
		Wstring r3 = "ab" + none;
		Check("text + null string", Is(r3, "ab"));
		Wstring r4 = Wstring("ab") + Wstring("cd");
		Check("string + string", Is(r4, "abcd"));
		Wstring r5 = none + Wstring("cd");
		Check("null string + string", Is(r5, "cd"));
		Wstring r6 = none + none;
		Check("null + null gives empty", r6.Buffer != nullptr && r6.Buffer[0] == 0);
	}

	// --- WideWstring ---
	WideWstring wnone;
	Check("wide default is null", wnone.Buffer == nullptr);
	Check("wide null peeks empty", wnone.PeekBuffer()[0] == 0);
	Check("wide null peeks empty (mutable)", static_cast<WideWstring &>(wnone).PeekBuffer()[0] == 0);
	Check("wide null length", wnone.Length() == 0);
	WideWstring wtext;
	wtext.Buffer = new WideChar[3];
	wtext.Buffer[0] = u'h';
	wtext.Buffer[1] = u'i';
	wtext.Buffer[2] = 0;
	Check("wide peeks itself", wtext.PeekBuffer() == wtext.Buffer);
	Check("wide length", wtext.Length() == 2);
	{
		WideWstring w(u"abc");
		Check("wide from text", WideIs(w, u"abc"));
		WideWstring e(static_cast<WideChar const *>(nullptr));
		Check("wide from null text is empty", e.Buffer != nullptr && e.Buffer[0] == 0);
		WideWstring c(w);
		Check("wide copy", WideIs(c, u"abc") && c.Buffer != w.Buffer);
		WideWstring cn(wnone);
		Check("wide copy of null", cn.Buffer == nullptr);
		Check("wide == text", w == u"abc" && !(w == u"abd") && !(w == static_cast<WideChar const *>(nullptr)));
		Check("wide null == null text", wnone == static_cast<WideChar const *>(nullptr) && !(wnone == u""));
		Check("wide == string", w == c && !(w == wnone) && wnone == cn);
		w = u"xy";
		Check("wide assign text", WideIs(w, u"xy"));
		w = static_cast<WideChar const *>(nullptr);
		Check("wide assign null text gives empty", w.Buffer != nullptr && w.Buffer[0] == 0);
		w = c;
		Check("wide assign string", WideIs(w, u"abc"));
		WideChar * before = w.Buffer;
		w = c;
		Check("wide assign equal keeps the buffer", w.Buffer == before);
		w = wnone;
		Check("wide assign null string gives empty", w.Buffer != nullptr && w.Buffer[0] == 0);
		WideWstring n1;
		n1 = wnone;
		Check("wide null = null stays null", n1.Buffer == nullptr);
		Check("wide Concat", c.Concat(u"d") && WideIs(c, u"abcd") && c.Concat(nullptr) && WideIs(c, u"abcd"));
		c += u"e";
		c += static_cast<WideChar const *>(nullptr);
		c += WideWstring(u"f");
		c += wnone;
		Check("wide +=", WideIs(c, u"abcdef"));
		WideWstring n2;
		n2 += u"z";
		Check("wide += on null", WideIs(n2, u"z"));
		WideWstring p = c + u"g";
		Check("wide + text", WideIs(p, u"abcdefg"));
		WideWstring p2 = wnone + static_cast<WideChar const *>(nullptr);
		Check("wide null + null text is null", p2.Buffer == nullptr);
		WideWstring p3 = wnone + u"g";
		Check("wide null + text", WideIs(p3, u"g"));
		WideWstring p4 = c + WideWstring(u"h");
		Check("wide + string", WideIs(p4, u"abcdefh"));
		WideWstring p5 = wnone + wnone;
		Check("wide null + null string is empty", p5.Buffer != nullptr && p5.Buffer[0] == 0);
	}
	{
		WideWstring s(u"0123456789");
		Check("wide TrimRange", s.TrimRange(2, 3) && WideIs(s, u"0156789"));
		Check("wide TrimRange negative start", s.TrimRange(-1, 2) && WideIs(s, u"156789"));
		Check("wide TrimRange zero", !s.TrimRange(0, 0));
		Check("wide TrimRange on null", !wnone.TrimRange(0, 1));
		WideWstring r(u"a b  c\td");
		Check("wide RemoveCharacter", r.RemoveCharacter(u' ') && WideIs(r, u"abc\td"));
		Check("wide RemoveCharacter absent", !r.RemoveCharacter(u'z'));
		Check("wide RemoveCharacter NUL", !r.RemoveCharacter(0) && WideIs(r, u"abc\td"));
		r.RemoveSpaces();
		Check("wide RemoveSpaces", WideIs(r, u"abcd"));
		WideWstring t(u"hello  \t");
		t.TrimTrailingCharacters(WideWstring(u" \t"));
		Check("wide TrimTrailingCharacters", WideIs(t, u"hello"));
		WideWstring tn;
		tn.TrimTrailingCharacters(wnone);
		Check("wide TrimTrailingCharacters on null gives empty", tn.Buffer != nullptr && tn.Buffer[0] == 0);
		t.ReleaseBuffer();
		Check("wide ReleaseBuffer", t.Buffer == nullptr);
		t.Reverse(3);
		Check("wide Reverse", t.Buffer != nullptr && t.Buffer[0] == 0 && t.Buffer[2] == 0);
		t.Reverse(-5);
		Check("wide Reverse negative", t.Buffer == nullptr);
		WideWstring g(u"xyz");
		Check("wide GetChar", g.GetChar(0) == u'x' && g[2] == u'z' && g.GetChar(3) == 0 && g.GetChar(static_cast<unsigned>(-1)) == 0);
		Check("wide GetChar on null", wnone.GetChar(0) == 0);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
