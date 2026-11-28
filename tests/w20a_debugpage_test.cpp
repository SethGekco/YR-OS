// The debug pages (wave 20a, game/debugpages.h): the page table's lookup
// 0x5BC450, a page's cursor 0x5BCC40, clear 0x5BCC90, print 0x5BD0D0 and
// printf 0x5BD1F0, the character map 0x5BD360, a cell drawn 0x5BD3D0 and a
// rectangle repainted 0x5BD490. The page is a real block set up as
// 0x5BC180 makes it; the GDI calls go to handlers of this test's that log
// them (platform/gdi.h). Expected values by hand from the disassembly:
// the cells column * 25 + row, TextOutA at (tmMaxCharWidth * x + 10,
// (tmHeight + tmExternalLeading) * y + 10), colour 1 inverted, the line
// feed's cursor quirk, the 255-character cut.
// VERIFIES 0x5BC450
// VERIFIES 0x5BCC40
// VERIFIES 0x5BCC90
// VERIFIES 0x5BD0D0
// VERIFIES 0x5BD1F0
// VERIFIES 0x5BD360
// VERIFIES 0x5BD3D0
// VERIFIES 0x5BD490
#include "game/debugpages.h"
#include "runtime/fixes.h"
#include "platform/gdi.h"

#include <cstdio>
#include <cstring>
#include <string>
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

using V = std::vector<std::string>;
V Log;
int TextOuts = 0;
std::string Drawn; // the characters TextOut drew, in order
int LastX = 0;
int LastY = 0;

char Dc;
char FontObject;
char OldFont;
char WindowObject;
void * GiveDc = &Dc;

std::string Hex(unsigned value)
{
	char text[16];
	std::snprintf(text, sizeof text, "%x", value);
	return text;
}

void Install_Gdi()
{
	Platform::GetDCHandler = [](void * window) -> void * {
		Log.push_back(window == &WindowObject ? "getdc" : "getdc?");
		return GiveDc;
	};
	Platform::ReleaseDCHandler = [](void * window, void * dc) {
		Log.push_back(window == &WindowObject && dc == &Dc ? "release" : "release?");
		return 1;
	};
	Platform::SetBkModeHandler = [](void * dc, int mode) {
		Log.push_back(std::string(dc == &Dc ? "" : "null ") + "mode " + std::to_string(mode));
		return 0;
	};
	Platform::SetBkColorHandler = [](void * dc, unsigned color) {
		Log.push_back(std::string(dc == &Dc ? "" : "null ") + "bk " + Hex(color));
		return 0u;
	};
	Platform::SetTextColorHandler = [](void * dc, unsigned color) {
		Log.push_back(std::string(dc == &Dc ? "" : "null ") + "text " + Hex(color));
		return 0u;
	};
	Platform::SelectObjectHandler = [](void * dc, void * object) -> void * {
		Log.push_back(dc != &Dc ? "select?" : object == &FontObject ? "select font" : object == &OldFont ? "select old" : "select other");
		return &OldFont;
	};
	Platform::TextOutHandler = [](void * dc, int x, int y, char const * text, int count) {
		++TextOuts;
		if (dc == &Dc && count == 1) {
			Drawn += text[0];
		} else {
			Drawn += '?';
		}
		LastX = x;
		LastY = y;
		return 1;
	};
}

// A page as 0x5BC180 makes it.
void Fresh(DebugPage & page, int index)
{
	std::memset(page.Text, ' ', sizeof page.Text);
	std::memset(page.Colors, 0, sizeof page.Colors);
	page.Color = 0;
	page.DrawnColor = 0;
	page.Index = index;
	page.CursorX = page.CursorY = page.WindowX = page.WindowY = 0;
	page.Width = DebugPage::Columns;
	page.Height = DebugPage::Rows;
	page.Changed = false;
}

char Cell(DebugPage const & page, int column, int row)
{
	return page.Text[column * DebugPage::Rows + row];
}

int CellColor(DebugPage const & page, int column, int row)
{
	return page.Colors[column * DebugPage::Rows + row];
}

std::string Row(DebugPage const & page, int row, int from, int count)
{
	std::string line;
	for (int column = from; column < from + count; ++column) {
		line += Cell(page, column, row);
	}
	return line;
}

void Reset()
{
	Log.clear();
	TextOuts = 0;
	Drawn.clear();
	GiveDc = &Dc;
}

DebugPage page;
DebugPage other;

void TestTable()
{
	for (DebugPage *& slot : DebugPages::Pages) {
		slot = nullptr;
	}
	DebugPages::Pages[4] = &page;
	DebugPages::Pages[7] = &other;
	Check("Page 4 is the table's fifth", DebugPages::Page(4) == &page);
	Check("Page 7 the last", DebugPages::Page(7) == &other);
	Check("Page 0 null (none made)", DebugPages::Page(0) == nullptr);
	// Outside the table: the executable reads past it; FIX
	// DebugPagesPageBound answers null.
	if constexpr (Fixes::Enabled) {
		Check("Page -1 and 8 null (fix)", DebugPages::Page(-1) == nullptr && DebugPages::Page(8) == nullptr);
	}

	page.Set_Cursor(12, -3);
	Check("Set_Cursor: x and y as given", page.CursorX == 12 && page.CursorY == -3);
}

void TestMapChar()
{
	struct Pair
	{
		unsigned char In;
		char Out;
	};
	Pair const pairs[] = {
		{0x0A, ' '}, {0xB3, '|'}, {0xC4, '-'}, {0xCD, '='},
		{0xDA, '+'}, {0xC2, '+'}, {0xBF, '+'}, {0xC6, '+'}, {0xC3, '+'}, {0xD1, '+'}, {0xC5, '+'},
		{0xD8, '+'}, {0xB5, '+'}, {0xC0, '+'}, {0xC1, '+'}, {0xD9, '+'}, {0xD5, '+'}, {0xB4, '+'},
		{'A', 'A'}, {0x0D, 0x0D}, {0xBA, static_cast<char>(0xBA)}, {0xC9, static_cast<char>(0xC9)}, {0, 0},
	};
	bool all = true;
	for (Pair const & pair : pairs) {
		if (page.Map_Char(static_cast<char>(pair.In)) != pair.Out) {
			std::printf("  map %02x -> %02x\n", pair.In, static_cast<unsigned char>(page.Map_Char(static_cast<char>(pair.In))));
			all = false;
		}
	}
	Check("Map_Char: the line feed a space, the box lines ASCII, the rest as it is (0xBA, 0xC9 too)", all);
}

void TestRepaint()
{
	Fresh(page, 4);
	DebugPages::Window = &WindowObject;
	DebugPages::Font = &FontObject;
	DebugPages::TextColor = 0x111111;
	DebugPages::BackColor = 0xC0C0C0;
	DebugPages::CharHeight = 13;
	DebugPages::CharLeading = 2;
	DebugPages::CharWidth = 8;

	// Not up, or not the page shown: nothing.
	DebugPages::Visible = false;
	DebugPages::CurrentPage = &page;
	Reset();
	page.Repaint(0, 0, 2, 2);
	Check("Repaint: the window not up, no GDI", Log.empty() && TextOuts == 0);
	DebugPages::Visible = true;
	DebugPages::CurrentPage = &other;
	page.Repaint(0, 0, 2, 2);
	Check("Repaint: another page shown, no GDI", Log.empty() && TextOuts == 0);

	// Up and shown: two columns of three lines from (5, 1).
	DebugPages::CurrentPage = &page;
	page.Text[5 * 25 + 1] = 'a';
	page.Text[5 * 25 + 2] = 'b';
	page.Text[5 * 25 + 3] = 'c';
	page.Text[6 * 25 + 1] = 'd';
	page.Text[6 * 25 + 2] = 'e';
	page.Text[6 * 25 + 3] = 'f';
	page.Colors[6 * 25 + 2] = 1;
	page.DrawnColor = 0;
	Reset();
	page.Repaint(5, 1, 2, 3);
	Check("Repaint: the context's mode, colours, font, then line by line, the colour 1 cell inverted, the font back",
		Log == V{"getdc", "mode 2", "bk c0c0c0", "text 111111", "select font",
					"bk 111111", "text c0c0c0", "bk c0c0c0", "text 111111", "select old", "release"});
	Check("Repaint: the cells line by line, left to right", Drawn == "adbecf" && TextOuts == 6);
	Check("Repaint: the last cell (6, 3) at (8 * 6 + 10, 15 * 3 + 10)", LastX == 58 && LastY == 55);
	Check("Repaint: the colour last drawn kept (0)", page.DrawnColor == 0);

	// Quirk kept: DrawnColor is not reset by the context's colours, so a
	// colour-1 first cell after a colour-1 last one draws with the normal
	// colours the repaint set.
	page.Colors[5 * 25 + 1] = 1;
	page.DrawnColor = 1;
	Reset();
	page.Repaint(5, 1, 1, 1);
	Check("Repaint: a cell of the colour last drawn sets no colours (quirk kept)",
		Log == V{"getdc", "mode 2", "bk c0c0c0", "text 111111", "select font", "select old", "release"} && Drawn == "a");

	// No context: the mode and colours still set (on null), nothing more.
	GiveDc = nullptr;
	Log.clear();
	TextOuts = 0;
	page.Repaint(0, 0, 80, 25);
	Check("Repaint: GetDC failing, the mode and colours set on null, nothing drawn or released (quirk kept)",
		Log == V{"getdc", "null mode 2", "null bk c0c0c0", "null text 111111"} && TextOuts == 0);

	// A width or height of 0 or less draws nothing.
	Reset();
	page.Repaint(3, 3, 0, 5);
	page.Repaint(3, 3, 5, -1);
	Check("Repaint: an empty rectangle draws no cell", TextOuts == 0 && Log.size() == 14);
}

void TestDrawCell()
{
	Fresh(page, 4);
	page.Text[79 * 25 + 24] = 'z';
	page.Colors[79 * 25 + 24] = 1;
	page.Colors[0] = 7;
	page.DrawnColor = 0;
	Reset();
	page.Draw_Cell(&Dc, 79, 24);
	Check("Draw_Cell: colour 1 inverted, DrawnColor 1, at (8 * 79 + 10, 15 * 24 + 10)",
		Log == V{"bk 111111", "text c0c0c0"} && page.DrawnColor == 1 && Drawn == "z" && LastX == 642 && LastY == 370);
	Reset();
	page.Draw_Cell(&Dc, 0, 0);
	Check("Draw_Cell: any other colour (7) normal, DrawnColor 7", Log == V{"bk c0c0c0", "text 111111"}
		&& page.DrawnColor == 7 && Drawn == " " && LastX == 10 && LastY == 10);
	Reset();
	page.Draw_Cell(&Dc, 0, 0);
	Check("Draw_Cell: the same colour sets none", Log.empty() && TextOuts == 1);
	// A cell past the page: the executable reads it; FIX DebugPageCellBound
	// draws nothing.
	if constexpr (Fixes::Enabled) {
		Reset();
		page.Draw_Cell(&Dc, 80, 0);
		page.Draw_Cell(&Dc, 0, -1);
		Check("a cell past the page is not drawn (fix)", Log.empty() && TextOuts == 0);
	}
	// A line of 25 or more inside the 2,000 cells is the next column's.
	page.Text[1 * 25 + 0] = 'q';
	Reset();
	page.Draw_Cell(&Dc, 0, 25);
	Check("Draw_Cell: line 25 of column 0 is column 1's first cell, drawn below the page", Drawn == "q"
		&& LastX == 10 && LastY == 15 * 25 + 10);
}

void TestClear()
{
	Fresh(page, 4);
	std::memset(page.Text, 'x', sizeof page.Text);
	for (int & color : page.Colors) {
		color = 1;
	}
	page.Set_Cursor(9, 9);
	DebugPages::Visible = false;
	Reset();
	page.Clear();
	bool spaces = true;
	for (int i = 0; i < DebugPage::Cells; ++i) {
		spaces = spaces && page.Text[i] == ' ' && page.Colors[i] == 0;
	}
	Check("Clear: every cell a space of colour 0, Changed set, the cursor left, nothing drawn (not up)",
		spaces && page.Changed && page.CursorX == 9 && page.CursorY == 9 && Log.empty());

	DebugPages::Visible = true;
	DebugPages::CurrentPage = &page;
	page.DrawnColor = 1;
	Reset();
	page.Clear();
	Check("Clear: up and shown, the whole page drawn (2,000 cells, the last at (79, 24))", TextOuts == 2000
		&& LastX == 642 && LastY == 370 && Drawn == std::string(2000, ' '));
	Check("Clear: the colours set once for the first cell (DrawnColor 1 to 0)", Log.size() == 9
		&& Log[5] == "bk c0c0c0" && Log[6] == "text 111111" && page.DrawnColor == 0);
}

void TestPrint()
{
	Fresh(page, 4);
	DebugPages::CurrentPage = nullptr; // nothing drawn

	// Not up: nothing, Changed as it was.
	DebugPages::Visible = false;
	page.Changed = true;
	page.Print("hello");
	Check("Print: not up, nothing", Row(page, 0, 0, 5) == "     " && page.Changed && page.CursorX == 0);

	// Up: at the cursor in the window, in the page's colour.
	DebugPages::Visible = true;
	page.WindowX = 2;
	page.WindowY = 1;
	page.Set_Cursor(3, 4);
	page.Color = 1;
	page.Print("Hi\xC4!");
	Check("Print: at column 2 + 3, line 1 + 4, the box line mapped", Row(page, 5, 5, 4) == "Hi-!"
		&& CellColor(page, 5, 5) == 1 && CellColor(page, 8, 5) == 1 && CellColor(page, 9, 5) == 0);
	Check("Print: the cursor moved on by four, Changed cleared", page.CursorX == 7 && page.CursorY == 4 && !page.Changed);

	// The line feed quirk: the rest stays on this line, the cursor counts
	// on from column 0 of the next.
	page.Set_Cursor(0, 10);
	page.WindowX = page.WindowY = 0;
	page.Color = 0;
	page.Print("ab\ncd");
	Check("Print: a line feed a space, the rest on the same line (quirk kept)", Row(page, 10, 0, 6) == "ab cd ");
	Check("Print: the cursor at column 2 of the next line", page.CursorX == 2 && page.CursorY == 11);

	// Cut at the window's right edge (Width + WindowX).
	Fresh(page, 4);
	page.WindowX = 10;
	page.Width = 5;
	page.Set_Cursor(3, 0);
	page.Print("abcdef");
	Check("Print: cut at column 15: two characters from column 13", Row(page, 0, 12, 5) == " ab  "
		&& page.CursorX == 5);
	page.Print("xyz");
	Check("Print: the cursor past the edge prints nothing", Row(page, 0, 12, 5) == " ab  " && page.CursorX == 5);

	// Drawn: the row's printed columns only, as one line.
	Fresh(page, 4);
	DebugPages::CurrentPage = &page;
	page.Set_Cursor(4, 2);
	Reset();
	page.Print("xyz");
	Check("Print: the three cells repainted, the last at (8 * 6 + 10, 15 * 2 + 10)", Drawn == "xyz"
		&& LastX == 58 && LastY == 40);
	Reset();
	page.Set_Cursor(90, 2);
	page.Print("q");
	Check("Print: nothing in the window still repaints (an empty rectangle: no cell)", TextOuts == 0
		&& !Log.empty() && Log[0] == "getdc");
	DebugPages::CurrentPage = nullptr;
}

void TestPrintf()
{
	Fresh(page, 4);
	DebugPages::Visible = false;
	DebugPage::Printf(&page, "House %s:%x\n", "Americans", 0xBEEF);
	Check("Printf: not up, nothing", Row(page, 0, 0, 5) == "     " && page.CursorX == 0);

	DebugPages::Visible = true;
	DebugPage::Printf(&page, "House %s:%x\n", "Americans", 0xBEEF);
	Check("Printf: formatted and printed", Row(page, 0, 0, 21) == "House Americans:beef "
		&& page.CursorX == 0 && page.CursorY == 1);
	DebugPage::Printf(&page, "Processing Ticks:%03d Frames:%03d\n", 7, 128);
	Check("Printf: %03d", Row(page, 1, 0, 30) == "Processing Ticks:007 Frames:12" && page.CursorY == 2);

	// A null page and a text past the 256 bytes: the executable prints
	// through null and writes past its buffer; only the fixes run them
	// (FIX DebugPagePrintfNullPage, DebugPagePrintfBound, and
	// DebugPageCellBound for the cells past column 79, which the cursor
	// still counts).
	if constexpr (Fixes::Enabled) {
	DebugPage::Printf(nullptr, "x");
	Check("a null page prints nothing (fix)", true);

	// 300 characters: cut at 255. The window made wide enough that only
	// the cut stops it.
	Fresh(page, 4);
	page.Width = 1000;
	std::string const longText(300, 'w');
	DebugPage::Printf(&page, "%s", longText.c_str());
	Check("Printf: cut at 255 characters", page.CursorX == 255);
	Check("Printf: the page's 80 columns of line 0 written", Row(page, 0, 0, 80) == std::string(80, 'w')
		&& Cell(page, 0, 1) == ' ');
	// Column 80 of line 0 would be cell 2,000: past the page, not written;
	// the colours behind the text untouched.
	bool colors = true;
	for (int i = 0; i < DebugPage::Cells; ++i) {
		colors = colors && page.Colors[i] == 0;
	}
	Check("nothing written past the page (fix)", colors);
	}
}

} // namespace

int main()
{
	Install_Gdi();
	TestTable();
	TestMapChar();
	TestRepaint();
	TestDrawCell();
	TestClear();
	TestPrint();
	TestPrintf();

	Platform::GetDCHandler = nullptr;
	Platform::ReleaseDCHandler = nullptr;
	Platform::SetBkModeHandler = nullptr;
	Platform::SetBkColorHandler = nullptr;
	Platform::SetTextColorHandler = nullptr;
	Platform::SelectObjectHandler = nullptr;
	Platform::TextOutHandler = nullptr;
	for (DebugPage *& slot : DebugPages::Pages) {
		slot = nullptr;
	}
	DebugPages::Visible = false;
	DebugPages::CurrentPage = nullptr;
	DebugPages::Window = nullptr;
	DebugPages::Font = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w20a_debugpage: all passed\n");
	return 0;
}
