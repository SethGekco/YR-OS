// The string classes' code between the functions (wave 25b): the narrow
// Wstring's counted and string appends 0x7B4AC0 and 0x7B4B50, the padded
// copy 0x7B53B0, the inserts 0x7B54D0 and 0x7B5640, the character set
// 0x7B5AB0, the line reader 0x7B60E0, the character test 0x7B6670 and the
// two byte-for-byte copies of GetChar 0x7B5450 and 0x7B5480; the wide
// WideWstring's two operator!= 0x7B6800 and 0x7B6840, its appends 0x7B69F0
// and 0x7B6A60, the leading trim 0x7B6EE0, the padded copy 0x7B70B0, the
// line reader 0x7B7C00 (the low byte decides a line's end) and the two
// character tests 0x7B8250 and 0x7B8290. Expected values by hand from the
// pseudocode. The null-buffer faults of 0x7B53B0, 0x7B5AB0 and 0x7B70B0
// run only under Fixes.
// VERIFIES 0x7B4AC0
// VERIFIES 0x7B4B50
// VERIFIES 0x7B53B0
// VERIFIES 0x7B54D0
// VERIFIES 0x7B5640
// VERIFIES 0x7B5AB0
// VERIFIES 0x7B60E0
// VERIFIES 0x7B6670
// VERIFIES 0x7B5450
// VERIFIES 0x7B5480
// VERIFIES 0x7B6800
// VERIFIES 0x7B6840
// VERIFIES 0x7B69F0
// VERIFIES 0x7B6A60
// VERIFIES 0x7B6EE0
// VERIFIES 0x7B70B0
// VERIFIES 0x7B7C00
// VERIFIES 0x7B8250
// VERIFIES 0x7B8290
#include "runtime/fixes.h"
#include "runtime/wstring.h"

#include <cstdio>
#include <cstring>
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

bool Is(Wstring const & s, char const * text)
{
	return s.Buffer != nullptr && std::strcmp(s.Buffer, text) == 0;
}

bool Is(WideWstring const & s, char16_t const * text)
{
	return s.Buffer != nullptr && std::u16string(s.Buffer) == text;
}

void TestNarrow()
{
	// Counted append: at most `count` characters.
	Wstring a("abc");
	Check("concat count: true", a.Concat(2, "XYZ"));
	Check("concat count: two taken", Is(a, "abcXY"));
	a.Concat(10, "!");
	Check("concat count: a shorter text whole", Is(a, "abcXY!"));
	a.Concat(3, nullptr);
	Check("concat count: no text, kept", Is(a, "abcXY!"));
	Wstring none;
	none.Concat(1, "pq");
	Check("concat count: onto a null string", Is(none, "p"));

	// Append another string; a null one adds nothing.
	Wstring b("12");
	Wstring const c("34");
	Check("concat string: true", b.Concat(c));
	Check("concat string: appended", Is(b, "1234"));
	Wstring const empty;
	b.Concat(empty);
	Check("concat string: a null one adds nothing", Is(b, "1234"));

	// Padded copy: cut or padded with spaces to `size`, then a terminator.
	char out[16];
	std::memset(out, 'z', sizeof out);
	Wstring const pad("ab");
	pad.Copy_Padded(out, 5);
	Check("padded: spaces after", std::strcmp(out, "ab   ") == 0);
	Wstring const longer("abcdefgh");
	longer.Copy_Padded(out, 4);
	Check("padded: cut to the size", std::strcmp(out, "abcd") == 0);
	if constexpr (Fixes::Enabled) {
		Wstring const missing;
		missing.Copy_Padded(out, 3);
		Check("padded: a null string all spaces (FIX WstringPaddedNull)", std::strcmp(out, "   ") == 0);
	}

	// Insert: at the position, clamped to the length.
	Wstring d("held");
	Check("insert: true", d.Insert("XY", 2));
	Check("insert: in the middle", Is(d, "heXYld"));
	d.Insert("!", 99);
	Check("insert: past the end, at the end", Is(d, "heXYld!"));
	d.Insert("<", 0);
	Check("insert: at the start", Is(d, "<heXYld!"));
	Wstring e;
	e.Insert("new", 3);
	Check("insert: into a null string, the text", Is(e, "new"));

	// One character.
	Wstring f("ace");
	Check("insert char: true", f.InsertChar('b', 1));
	Check("insert char: placed", Is(f, "abce"));
	f.InsertChar('z', 50);
	Check("insert char: past the end", Is(f, "abcez"));
	Wstring g;
	g.InsertChar('q', 0);
	Check("insert char: into a null string", Is(g, "q"));

	// Set a character: only inside the length.
	Wstring h("abc");
	Check("set char: inside", h.SetChar('X', 1) && Is(h, "aXc"));
	Check("set char: at the length, false", !h.SetChar('Y', 3) && Is(h, "aXc"));
	if constexpr (Fixes::Enabled) {
		Wstring missing;
		Check("set char: a null string fails (FIX WstringSetCharNull)", !missing.SetChar('a', 0));
	}

	// The three copies of GetChar.
	Check("get char: inside and past", h.GetChar(0) == 'a' && h.GetChar(2) == 'c' && h.GetChar(3) == 0 && h[1] == 'X');

	// Lines: each with its end (a CR LF pair as one), the next start.
	Wstring const text("one\r\ntwo\nthree");
	Wstring line;
	int next = text.GetLine(0, line);
	Check("line: the first with its CR LF", next == 5 && Is(line, "one\r\n"));
	next = text.GetLine(next, line);
	Check("line: the second with its LF", next == 9 && Is(line, "two\n"));
	next = text.GetLine(next, line);
	Check("line: the last, to the end", next == 15 && Is(line, "three"));
	Check("line: at or past the length, -1", text.GetLine(next, line) == -1 && text.GetLine(14, line) == -1
		&& text.GetLine(13, line) == 15 && Is(line, "e"));
	Wstring const lone("a\rb");
	Check("line: a lone CR ends one", lone.GetLine(0, line) == 2 && Is(line, "a\r"));
	Wstring const missing;
	Check("line: a null string, -1", missing.GetLine(0, line) == -1);

	// Contains: any character of the other string.
	Wstring const word("hello");
	Check("contains: one shared", word.Contains(Wstring("xyzl")));
	Check("contains: none shared", !word.Contains(Wstring("abc")));
	Check("contains: a null other, none", !word.Contains(Wstring()));
	Check("contains: a null string, false", !Wstring().Contains(Wstring("h")));
}

void TestWide()
{
	WideWstring const a(u"abc");
	WideWstring const same(u"abc");
	WideWstring const other(u"abd");
	WideWstring const none;
	Check("not equal text: same", !(a != u"abc"));
	Check("not equal text: differs", a != u"abd");
	Check("not equal text: null against text", none != u"abc" && a != static_cast<WideChar const *>(nullptr));
	Check("not equal text: both null", !(none != static_cast<WideChar const *>(nullptr)));
	Check("not equal string: same", !(a != same));
	Check("not equal string: differs", a != other);
	Check("not equal string: one null", none != a && a != none);
	Check("not equal string: both null", !(none != WideWstring()));

	WideWstring b(u"ab");
	Check("concat count: true", b.Concat(1, u"XYZ"));
	Check("concat count: one taken", Is(b, u"abX"));
	b.Concat(5, u"12");
	Check("concat count: a shorter text whole", Is(b, u"abX12"));
	b.Concat(2, nullptr);
	Check("concat count: no text", Is(b, u"abX12"));
	WideWstring c;
	c.Concat(2, u"pqr");
	Check("concat count: onto a null string", Is(c, u"pq"));
	Check("concat string: true", c.Concat(WideWstring(u"!")));
	Check("concat string: appended", Is(c, u"pq!"));
	c.Concat(none);
	Check("concat string: a null one adds nothing", Is(c, u"pq!"));

	WideWstring d(u"  \t x y");
	d.TrimToFirstDifference(WideWstring(u" \t"));
	Check("trim: the leading run cut", Is(d, u"x y"));
	d.TrimToFirstDifference(WideWstring(u"q"));
	Check("trim: nothing to cut", Is(d, u"x y"));
	WideWstring e(u"aaa");
	e.TrimToFirstDifference(WideWstring(u"a"));
	Check("trim: all of it", e.Buffer != nullptr && e.Buffer[0] == 0);
	WideWstring f(u"abc");
	f.TrimToFirstDifference(none);
	Check("trim: a null set, nothing", Is(f, u"abc"));

	WideChar out[16];
	for (WideChar & ch : out) {
		ch = u'z';
	}
	WideWstring const pad(u"ab");
	pad.Copy_Padded(out, 4);
	Check("padded: spaces after", std::u16string(out) == u"ab  ");
	WideWstring const longer(u"abcdef");
	longer.Copy_Padded(out, 3);
	Check("padded: cut to the size", std::u16string(out) == u"abc");
	if constexpr (Fixes::Enabled) {
		none.Copy_Padded(out, 2);
		Check("padded: a null string all spaces (FIX WideWstringPaddedNull)", std::u16string(out) == u"  ");
	}

	WideWstring const text(u"one\r\ntwo\nend");
	WideWstring line;
	int next = text.GetLine(0, line);
	Check("line: the first with its CR LF", next == 5 && Is(line, u"one\r\n"));
	next = text.GetLine(next, line);
	Check("line: the second", next == 9 && Is(line, u"two\n"));
	next = text.GetLine(next, line);
	Check("line: the last, to the end", next == 13 && Is(line, u"end"));
	Check("line: past the end, -1", text.GetLine(next, line) == -1);
	// Quirk kept: only the low byte is looked at, so U+010A and U+010D end
	// a line, and so does U+0100 (its low byte is the terminator's).
	WideWstring const wide(u"aĊbčcĀd");
	next = wide.GetLine(0, line);
	Check("line: U+010A ends a line", next == 2 && Is(line, u"aĊ"));
	next = wide.GetLine(next, line);
	Check("line: U+010D ends a line", next == 4 && Is(line, u"bč"));
	next = wide.GetLine(next, line);
	Check("line: U+0100 ends a line", next == 6 && Is(line, u"cĀ"));

	WideWstring const word(u"hello");
	Check("contains text: one shared", word.Contains(u"xyzo"));
	Check("contains text: none shared", !word.Contains(u"abc"));
	Check("contains text: no text, false", !word.Contains(static_cast<WideChar const *>(nullptr)));
	Check("contains text: a null string, false", !none.Contains(u"h"));
	Check("contains string: one shared", word.Contains(WideWstring(u"e")));
	Check("contains string: none shared", !word.Contains(WideWstring(u"q")));
	Check("contains string: a null other, none", !word.Contains(none));
	Check("contains string: a null string, false", !none.Contains(WideWstring(u"h")));
}

} // namespace

int main()
{
	TestNarrow();
	TestWide();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w25u_a_wstring: all checks passed\n");
	return 0;
}
