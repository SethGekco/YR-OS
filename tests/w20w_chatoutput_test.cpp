// The network dialogs' chat output (wave 20a, WOL pass):
// NetShare::List_Add_Line (the line cut at its count, at a carriage return
// or a line feed; the redraw switched off and back; more than 500 items:
// the first deleted; the colour unless -1; scrolled to the end only when
// the items from the top one fitted the box; under the fixes the
// 511-character bound and the zero item height), NetShare::List_Add_Text (lines broken
// at blanks to fit the box less 18 + 4 pixels, 1 + 4 when the box answers
// 0x4A0; through a line feed; 10 characters at a time while twice too
// wide; a box too narrow adds nothing; a tab is a blank that is not
// skipped) and Print_To_Chat_Output / Print_To_Chat_Output_5B5 (formatted,
// to control 0x53F / 0x5B5 of the top dialog that has one, walking the
// dialog stack down; nothing without one). The list boxes are the stand-ins
// of w20w_chatlist.h, the font the one-column font of w15a_textspy.h
// (each character from ' ' to '~' one pixel wide, no spacing). Expected
// values by hand from the disassembly; the line breaks of List_Add_Text
// also from a small Python model of 0x5E2820 (below:
// "hello world foo" in 30 pixels gives hello / world / foo; 40 x in 30
// pixels 7, 7, 6, 7, 7, 6; "abcde\tfgh" abcde / tab / fgh;
// "abcdefghijklmnop" in 20 pixels with margin 1 abcdefghijklmn / op). The
// model: count = len(text); while count: if count < 0: stop; cut count at
// the first line feed + 1; w = the font's width of text[:count]; room =
// right - margin; w < room - 4: add the line, skip it and the spaces
// after; else step = 10 (and count -= 10) when w // 2 > room, else 1, then
// count = the last index > 0 below count that is not iswgraph, or count -
// step).
// VERIFIES 0x5E29A0
// VERIFIES 0x5E2820
// VERIFIES 0x5E2700
// VERIFIES 0x5E2790
#include "session/netsharechat.h"
#include "platform/window.h"
#include "runtime/fixes.h"
#include "ui/ui.h"
#include "w15a_textspy.h"
#include "w20w_chatlist.h"

#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

WideChar const * W(char16_t const * text)
{
	return reinterpret_cast<WideChar const *>(text);
}

std::vector<std::u16string> Texts(W20wChat::Box const & box)
{
	std::vector<std::u16string> texts;
	for (auto const & item : box.Items) {
		texts.push_back(item.Text);
	}
	return texts;
}

void Fill(W20wChat::Box & box, int count)
{
	box.Items.clear();
	for (int i = 0; i < count; ++i) {
		box.Items.push_back(W20wChat::Box::Item{u"old", -1, 0});
	}
}

void TestLine()
{
	W20wChat::Box box;
	W20wChat::Boxes() = {&box};

	// Five items from the top: all fit (100 / 10 = 10 rows), so the box is
	// scrolled to the old count; the line cut at its count; colour -1 sends
	// no colour.
	Fill(box, 5);
	box.Redraw = 7;
	NetShare::List_Add_Line(&box, W(u"hello there"), 5, -1);
	Check("line: cut at the count", box.Items.size() == 6 && box.Items[5].Text == u"hello" && box.Items[5].Color == -1);
	Check("line: the messages", box.Messages == std::vector<unsigned>{0x49D, 0x18E, 0x18B, 0x1A1, 0x4CD, 0x197, 0x49D});
	Check("line: scrolled to the old count", box.Top == 5);
	Check("line: the redraw setting put back", box.Redraw == 7);
	Check("line: the line buffer", std::u16string(reinterpret_cast<char16_t const *>(NetShare::ListLineText)) == u"hello");

	// A carriage return ends the line before a line feed; a colour is set
	// on the new item.
	Fill(box, 0);
	box.Messages.clear();
	NetShare::List_Add_Line(&box, W(u"ab\ncd\ref"), 8, 3);
	Check("line: cut at the carriage return", box.Items.size() == 1 && box.Items[0].Text == u"ab\ncd"
		&& box.Items[0].Color == 3);
	Check("line: the colour message", box.Messages == std::vector<unsigned>{0x49D, 0x18E, 0x18B, 0x1A1, 0x4CD, 0x498,
		0x197, 0x49D});
	Fill(box, 0);
	NetShare::List_Add_Line(&box, W(u"ab\ncd"), 5, -1);
	Check("line: else cut at the line feed", box.Items.size() == 1 && box.Items[0].Text == u"ab");

	// Twenty items, top 5: 15 do not fit 10 rows, so the box stays; top 10:
	// 10 fit, scrolled to 20.
	Fill(box, 20);
	box.Top = 5;
	NetShare::List_Add_Line(&box, W(u"x"), 1, -1);
	Check("line: not at the end, not scrolled", box.Items.size() == 21 && box.Top == 5);
	Fill(box, 20);
	box.Top = 10;
	NetShare::List_Add_Line(&box, W(u"x"), 1, -1);
	Check("line: at the end, scrolled", box.Top == 20);

	// 501 items: the first deleted (the stand-in moves the top up one), the
	// line added, scrolled to the old count less one.
	Fill(box, 501);
	box.Items[0].Text = u"first";
	box.Top = 491;
	box.Messages.clear();
	NetShare::List_Add_Line(&box, W(u"new"), 3, -1);
	Check("line: over 500, the first deleted", box.Items.size() == 501 && box.Items[0].Text == u"old"
		&& box.Items[500].Text == u"new");
	Check("line: over 500, the messages", box.Messages == std::vector<unsigned>{0x49D, 0x18E, 0x18B, 0x1A1, 0x182,
		0x4CD, 0x197, 0x49D});
	Check("line: over 500, scrolled to 500", box.Top == 500);
	Fill(box, 500);
	box.Top = 490;
	NetShare::List_Add_Line(&box, W(u"new"), 3, -1);
	Check("line: 500 is not over", box.Items.size() == 501 && box.Top == 500);

	if constexpr (Fixes::Enabled) {
		// At most 511 characters, the buffer's room (the executable
		// copies past it).
		std::u16string const longLine(600, u'y');
		Fill(box, 0);
		NetShare::List_Add_Line(&box, W(longLine.c_str()), 600, -1);
		Check("line: bound to 511 (fix)", box.Items.size() == 1 && box.Items[0].Text == std::u16string(511, u'y'));

		// An item height of 0 counts as no rows (the executable divides
		// by it): scrolled only when nothing is below the top item.
		box.ItemHeight = 0;
		Fill(box, 3);
		box.Top = 2;
		NetShare::List_Add_Line(&box, W(u"z"), 1, -1);
		Check("line: no height, one below the top (fix)", box.Top == 2);
		Fill(box, 3);
		box.Top = 3;
		box.Messages.clear();
		NetShare::List_Add_Line(&box, W(u"z"), 1, -1);
		Check("line: no height, none below the top (fix)", box.Messages.size() == 7 && box.Messages[5] == 0x197
			&& box.Top == 3);
	}
	W20wChat::Boxes().clear();
}

void TestText()
{
	W20wChat::Box box;
	W20wChat::Boxes() = {&box};

	// 30 pixels: 30 - 18 = 12 of room, a line fits below 8 pixels.
	box.Rect = LTRBStruct{0, 0, 30, 100};
	NetShare::List_Add_Text(5, W(u"hello world foo"), &box);
	Check("text: broken at blanks", Texts(box) == std::vector<std::u16string>{u"hello", u"world", u"foo"});
	Check("text: each line coloured", box.Items.size() == 3 && box.Items[0].Color == 5 && box.Items[2].Color == 5);
	Check("text: the device context", box.Context == 0xDC && box.Messages.front() == 0x4A0 && box.Messages[1] == 0x49E);

	// Through a line feed (with a carriage return before it, cut there).
	box.Items.clear();
	box.Rect = LTRBStruct{0, 0, 200, 100};
	NetShare::List_Add_Text(-1, W(u"ab\ncd"), &box);
	NetShare::List_Add_Text(-1, W(u"ab\r\ncd"), &box);
	Check("text: line feeds", Texts(box) == std::vector<std::u16string>{u"ab", u"cd", u"ab", u"cd"});

	// The spaces at the start of the text stay; only those after a line
	// break are skipped.
	box.Items.clear();
	NetShare::List_Add_Text(-1, W(u"  lead"), &box);
	Check("text: leading spaces stay", Texts(box) == std::vector<std::u16string>{u"  lead"});

	// No blank: 40 characters in 12 pixels of room: 10 off at a time while
	// the width is over twice the room, then 1.
	box.Items.clear();
	box.Rect = LTRBStruct{0, 0, 30, 100};
	NetShare::List_Add_Text(-1, W(std::u16string(40, u'x').c_str()), &box);
	Check("text: no blanks", Texts(box) == std::vector<std::u16string>{u"xxxxxxx", u"xxxxxxx", u"xxxxxx", u"xxxxxxx",
		u"xxxxxxx", u"xxxxxx"});

	// A tab is a blank (not iswgraph) but not skipped: it starts the next
	// line, alone (the font's tab adds no width by itself).
	box.Items.clear();
	NetShare::List_Add_Text(-1, W(u"abcde\tfgh"), &box);
	Check("text: a tab", Texts(box) == std::vector<std::u16string>{u"abcde", u"\t", u"fgh"});

	// Too narrow: 20 pixels leave 2 of room, the count runs down to 0:
	// nothing. No room at all: the count goes below 0 (the fix drops the
	// text where the executable writes before its copy).
	box.Items.clear();
	box.Rect = LTRBStruct{0, 0, 20, 100};
	NetShare::List_Add_Text(-1, W(u"abc"), &box);
	Check("text: too narrow", box.Items.empty());
	if constexpr (Fixes::Enabled) {
		box.Rect = LTRBStruct{0, 0, 0, 100};
		NetShare::List_Add_Text(-1, W(u"xxxxx"), &box);
		Check("text: no room (fix)", box.Items.empty());
	}

	// A box that answers 0x4A0 has a margin of 1: 19 of room at 20 pixels.
	box.Rect = LTRBStruct{0, 0, 20, 100};
	box.Answer4A0 = 1;
	NetShare::List_Add_Text(-1, W(u"abcdefghijklmnop"), &box);
	Check("text: margin 1", Texts(box) == std::vector<std::u16string>{u"abcdefghijklmn", u"op"});
	box.Answer4A0 = 0;
	box.Items.clear();
	if constexpr (Fixes::Enabled) {
		// The count goes below 0 here too (16 - 10 - 10).
		NetShare::List_Add_Text(-1, W(u"abcdefghijklmnop"), &box);
		Check("text: margin 18 (fix)", box.Items.empty());

		// No text, nothing (the executable's wcslen reads through null).
		box.Messages.clear();
		NetShare::List_Add_Text(-1, nullptr, &box);
		Check("text: none (fix)", box.Messages.empty());
	}
	W20wChat::Boxes().clear();
}

// Three dialogs on the stack: the bottom one has both outputs, the middle
// one none, the top one only 0x5B5.
char Bottom = 0;
char Middle = 0;
char Top = 0;
char Spare = 0;
W20wChat::Box BottomOutput;
W20wChat::Box BottomOutput5B5;
W20wChat::Box TopOutput5B5;
std::vector<std::pair<void *, int>> Asked;

void * Item(void * dialog, int id)
{
	Asked.emplace_back(dialog, id);
	if (dialog == &Bottom) {
		return id == 0x53F ? &BottomOutput : id == 0x5B5 ? &BottomOutput5B5 : nullptr;
	}
	if (dialog == &Top && id == 0x5B5) {
		return &TopOutput5B5;
	}
	return nullptr;
}

void TestPrint()
{
	W20wChat::Boxes() = {&BottomOutput, &BottomOutput5B5, &TopOutput5B5};
	auto * const savedItems = Platform::DialogItemHandler;
	Platform::DialogItemHandler = &Item;

	// No dialog: nothing asked.
	W20wChat::Log().clear();
	UI::TopDialog = nullptr;
	UI::DialogCount = 0;
	NetShare::Print_To_Chat_Output(2, W(u"lost"));
	Check("print: no dialog", Asked.empty() && W20wChat::Log().empty());

	UI::DialogStack[0].Window = &Bottom;
	UI::DialogStack[1].Window = &Middle;
	UI::DialogStack[2].Window = &Top;
	UI::DialogCount = 3;
	UI::TopDialog = &Top;
	NetShare::Print_To_Chat_Output(2, W(u"%d players %s"), 4, W(u"in"));
	Check("print: walked down to the bottom", Asked == std::vector<std::pair<void *, int>>{{&Top, 0x53F},
		{&Middle, 0x53F}, {&Bottom, 0x53F}});
	Check("print: formatted, coloured", BottomOutput.Items.size() == 1 && BottomOutput.Items[0].Text == u"4 players in"
		&& BottomOutput.Items[0].Color == 2);
	Asked.clear();
	NetShare::Print_To_Chat_Output_5B5(-1, W(u"100%%"));
	Check("print 5B5: the top dialog's", Asked == std::vector<std::pair<void *, int>>{{&Top, 0x5B5}}
		&& TopOutput5B5.Items.size() == 1 && TopOutput5B5.Items[0].Text == u"100%" && BottomOutput5B5.Items.empty());

	// No dialog below has it: nothing. (A window twice on the stack would
	// make GetDialogBelow answer it again and the walk never end: a spare
	// dialog without outputs at the bottom.)
	Asked.clear();
	UI::DialogStack[0].Window = &Spare;
	W20wChat::Log().clear();
	NetShare::Print_To_Chat_Output(1, W(u"nobody"));
	Check("print: none has it", Asked.size() == 3 && W20wChat::Log().empty());

	UI::TopDialog = nullptr;
	UI::DialogCount = 0;
	UI::DialogStack[0].Window = nullptr;
	UI::DialogStack[1].Window = nullptr;
	UI::DialogStack[2].Window = nullptr;
	Platform::DialogItemHandler = savedItems;
	W20wChat::Boxes().clear();
}

} // namespace

int main()
{
	W15aText::Font font;
	{
		W20wChat::Scope boxes;
		TestLine();
		TestText();
		TestPrint();
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
