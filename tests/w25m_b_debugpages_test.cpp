// The debug page's members no caller reaches (wave 25b, middle range,
// game/debugpages.h): the index, the window rectangle, the changed flag,
// the page made current, the colour, an area coloured, the window
// scrolled up/down and sideways, text printed at a place (narrow and
// wide) and the wide printf. The repaints are counted by GetDC (answered
// null, so nothing is drawn). Expected values by hand from the
// disassembly.
// VERIFIES 0x5BCC30
// VERIFIES 0x5BCC60
// VERIFIES 0x5BCCE0
// VERIFIES 0x5BCCF0
// VERIFIES 0x5BCD70
// VERIFIES 0x5BCD90
// VERIFIES 0x5BCE10
// VERIFIES 0x5BCF90
// VERIFIES 0x5BD2A0
// VERIFIES 0x5BD2E0
// VERIFIES 0x5BD240
#include "game/debugpages.h"
#include "platform/gdi.h"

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

int Repaints = 0;
char WindowObject;

DebugPage Page;
DebugPage Other;

int Cell(int column, int row)
{
	return column * DebugPage::Rows + row;
}

// The page as 0x5BC180 makes it: blank, the whole window.
void Fresh(DebugPage & page)
{
	std::memset(&page, 0, sizeof page);
	std::memset(page.Text, ' ', sizeof page.Text);
	page.Width = DebugPage::Columns;
	page.Height = DebugPage::Rows;
}

void Up(DebugPage * current)
{
	DebugPages::Visible = true;
	DebugPages::CurrentPage = current;
	DebugPages::Window = &WindowObject;
	Repaints = 0;
}

void Down()
{
	DebugPages::Visible = false;
	DebugPages::CurrentPage = nullptr;
	DebugPages::Window = nullptr;
	Repaints = 0;
}

void Small_Members()
{
	Fresh(Page);
	Page.Index = 5;
	Check("index", Page.Get_Index() == 5);
	Page.Set_Window(1, 2, 3, 4);
	Check("window", Page.WindowX == 1 && Page.WindowY == 2 && Page.Width == 3 && Page.Height == 4);
	Page.Changed = true;
	Check("changed", Page.Is_Changed());
	Page.Changed = false;
	Check("not changed", !Page.Is_Changed());

	Down();
	Page.Color = 0;
	Page.Set_Color(1);
	Check("colour: not while the window is down", Page.Color == 0);
	Up(&Page);
	Page.Set_Color(1);
	Check("colour: set", Page.Color == 1);
	Check("colour: no repaint", Repaints == 0);
	Down();
}

void Make_Current()
{
	Fresh(Page);
	Fresh(Other);
	Page.Text[Cell(3, 4)] = 'x';
	Page.Colors[Cell(3, 4)] = 1;
	Down();
	Page.Make_Current();
	Check("current: not while the window is down", DebugPages::CurrentPage == nullptr && Page.Text[Cell(3, 4)] == 'x');

	Up(&Other);
	Page.Make_Current();
	Check("current: made the shown page", DebugPages::CurrentPage == &Page);
	Check("current: cleared", Page.Text[Cell(3, 4)] == ' ' && Page.Colors[Cell(3, 4)] == 0 && Page.Changed);
	Check("current: repainted twice", Repaints == 2);

	Page.Text[Cell(3, 4)] = 'y';
	Page.Changed = false;
	Repaints = 0;
	Page.Make_Current();
	Check("current again: kept", Page.Text[Cell(3, 4)] == 'y' && !Page.Changed);
	Check("current again: repainted once", Repaints == 1);
	Down();
}

void Color_Area()
{
	Fresh(Page);
	Page.Set_Window(2, 3, 10, 10);
	Down();
	Page.Color_Area(1, 1, 2, 2, 1);
	Check("area: not while the window is down", Page.Colors[Cell(3, 4)] == 0);
	Up(&Page);
	Page.Color_Area(1, 1, 2, 2, 1);
	Check("area: relative to the window", Page.Colors[Cell(3, 4)] == 1 && Page.Colors[Cell(4, 4)] == 1
		&& Page.Colors[Cell(3, 5)] == 1 && Page.Colors[Cell(4, 5)] == 1);
	Check("area: nothing else", Page.Colors[Cell(2, 3)] == 0 && Page.Colors[Cell(5, 4)] == 0
		&& Page.Colors[Cell(3, 6)] == 0);
	Check("area: one repaint", Repaints == 1);
	Down();
}

void Scroll()
{
	Fresh(Page);
	Page.Set_Window(0, 0, 2, 3);
	char const column[3] = {'p', 'q', 'r'};
	for (int x = 0; x < 3; ++x) {
		for (int y = 0; y < 3; ++y) {
			Page.Text[Cell(x, y)] = column[y];
			Page.Colors[Cell(x, y)] = y;
		}
	}
	Down();
	Page.Scroll(1);
	Check("scroll: not while the window is down", Page.Text[Cell(0, 0)] == 'p');

	Up(&Page);
	Page.Scroll(1);
	Check("scroll up: moved", Page.Text[Cell(0, 0)] == 'q' && Page.Text[Cell(0, 1)] == 'r'
		&& Page.Text[Cell(1, 0)] == 'q' && Page.Colors[Cell(0, 0)] == 1);
	Check("scroll up: the last line blank", Page.Text[Cell(0, 2)] == ' ' && Page.Colors[Cell(0, 2)] == 0);
	Check("scroll up: outside the window kept", Page.Text[Cell(2, 0)] == 'p' && Page.Text[Cell(0, 3)] == ' ');
	Check("scroll up: one repaint", Repaints == 1);

	Page.Scroll(-5); // one line whatever the count
	Check("scroll down: moved one", Page.Text[Cell(0, 1)] == 'q' && Page.Text[Cell(0, 2)] == 'r');
	Check("scroll down: the first line blank", Page.Text[Cell(0, 0)] == ' ' && Page.Colors[Cell(0, 0)] == 0);

	Repaints = 0;
	Page.Scroll(0);
	Check("scroll 0: unchanged, repainted", Page.Text[Cell(0, 1)] == 'q' && Repaints == 1);
	Down();
}

void Scroll_Sideways()
{
	Fresh(Page);
	Page.Set_Window(0, 0, 3, 1);
	Page.Text[Cell(0, 0)] = 'a';
	Page.Text[Cell(1, 0)] = 'b';
	Page.Text[Cell(2, 0)] = 'c';
	Page.Text[Cell(3, 0)] = 'd';
	Page.Text[Cell(0, 1)] = 'z';
	Page.Colors[Cell(1, 0)] = 1;
	Up(&Page);
	Page.Scroll_Sideways(1);
	Check("sideways left", Page.Text[Cell(0, 0)] == 'b' && Page.Text[Cell(1, 0)] == 'c'
		&& Page.Text[Cell(2, 0)] == ' ' && Page.Colors[Cell(0, 0)] == 1);
	Check("sideways: outside the window kept", Page.Text[Cell(3, 0)] == 'd' && Page.Text[Cell(0, 1)] == 'z');
	Page.Scroll_Sideways(-2);
	Check("sideways right", Page.Text[Cell(0, 0)] == ' ' && Page.Text[Cell(1, 0)] == 'b'
		&& Page.Text[Cell(2, 0)] == 'c' && Page.Colors[Cell(1, 0)] == 1);
	Check("sideways: two repaints", Repaints == 2);
	Down();
}

void Print_At()
{
	Fresh(Page);
	Down();
	Page.Print_At("hi", 3, 2, 1);
	Check("print at: not while the window is down", Page.Text[Cell(3, 2)] == ' ' && Page.CursorX == 0);

	Up(&Page);
	Page.Print_At("hi", 3, 2, 1);
	Check("print at: the text", Page.Text[Cell(3, 2)] == 'h' && Page.Text[Cell(4, 2)] == 'i');
	Check("print at: the colour", Page.Color == 1 && Page.Colors[Cell(3, 2)] == 1 && Page.Colors[Cell(5, 2)] == 0);
	Check("print at: the cursor", Page.CursorX == 5 && Page.CursorY == 2);

	// Wide: narrowed as "%S" does, ending at a character above 0xFF.
	WideChar const wide[] = {u'o', u'k', 0x263A, u'x', 0};
	Page.Print_At(wide, 0, 7, 0);
	Check("print at wide: the text", Page.Text[Cell(0, 7)] == 'o' && Page.Text[Cell(1, 7)] == 'k'
		&& Page.Text[Cell(2, 7)] == ' ');
	Check("print at wide: the cursor and colour", Page.CursorX == 2 && Page.CursorY == 7 && Page.Color == 0);
	WideChar const latin[] = {0xE9, 0};
	Page.Print_At(latin, 0, 8, 0);
	Check("print at wide: a character below 0x100 as its byte",
		static_cast<unsigned char>(Page.Text[Cell(0, 8)]) == 0xE9);
	Down();
}

void Printf_Wide()
{
	Fresh(Page);
	Down();
	DebugPage::Printf_Wide(&Page, u"%d", 4);
	Check("printf wide: not while the window is down", Page.Text[Cell(0, 0)] == ' ');
	Up(&Page);
	Page.Set_Cursor(1, 1);
	DebugPage::Printf_Wide(&Page, u"%d-%d", 4, 21);
	Check("printf wide: the text", Page.Text[Cell(1, 1)] == '4' && Page.Text[Cell(2, 1)] == '-'
		&& Page.Text[Cell(3, 1)] == '2' && Page.Text[Cell(4, 1)] == '1' && Page.Text[Cell(5, 1)] == ' ');
	Check("printf wide: the cursor", Page.CursorX == 5);
	Down();
}

} // namespace

int main()
{
	Platform::GetDCHandler = [](void *) -> void * {
		++Repaints;
		return nullptr;
	};
	Small_Members();
	Make_Current();
	Color_Area();
	Scroll();
	Scroll_Sideways();
	Print_At();
	Printf_Wide();
	Platform::GetDCHandler = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
