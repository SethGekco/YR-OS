// The debug pages (game/debugpages.h), waves 18a and 20a.

#include "game/debugpages.h"

#include "platform/gdi.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "ui/sessionipb.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

DebugPage * DebugPages::Pages[8] = {};        // 0xABF168
bool DebugPages::Shown = false;               // 0xABF239
bool DebugPages::Visible = false;             // 0xABF23A
DebugPage * DebugPages::CurrentPage = nullptr; // 0xABF23C
void * DebugPages::Window = nullptr;          // 0xABF240
void * DebugPages::Font = nullptr;            // 0xABF244
unsigned DebugPages::TextColor = 0;           // 0xABF110
unsigned DebugPages::BackColor = 0;           // 0xABF128
int DebugPages::CharHeight = 0;               // 0xABF1C8
int DebugPages::CharLeading = 0;              // 0xABF1D8
int DebugPages::CharWidth = 0;                // 0xABF1E0

namespace {

// Deliberate: the cells are column * 25 + row with no check in the
// executable; a column or row past the page (a cursor moved off it, a
// window rectangle larger than the page) writes into the colours or past
// the block. Here such a cell is neither written nor drawn. A row of 25 or
// more inside the 2,000 cells still lands in the next column, as in the
// executable.
bool In_Page(int cell)
{
	return cell >= 0 && cell < DebugPage::Cells;
}

} // namespace

// gamemd 0x5BC300 DebugPages::Destroy() (?)
void DebugPages::Destroy()
{
	for (DebugPage *& page : Pages) { // 0xABF168 .. 0xABF187
		if (page != nullptr) {
			::operator delete(page); // 0x7C8B3D
			page = nullptr;
		}
	}
	if (Window != nullptr) {
		Platform::Delete_Object(Font);     // 0x7E10AC
		SessionIpb::UnregisterHwnd(Window); // 0x53E420, the window in ECX
		Platform::Destroy_Window(Window);   // 0x7E13F4
		Font = nullptr;
		Window = nullptr;
	}
}

// gamemd 0x5BC400 DebugPages::Hide() (?)
void DebugPages::Hide()
{
	Shown = false;
	if (Window != nullptr) {
		Visible = false;
		Platform::Show_Window(Window, 0); // 0x7E1498; SW_HIDE
	}
}

// gamemd 0x5BC450 DebugPages::Page(int) (?)
DebugPage * DebugPages::Page(int index)
{
	if (index < 0 || index >= 8) {
		return nullptr; // deliberate, see the header
	}
	return Pages[index]; // 0xABF168
}

// gamemd 0x5BCC40 DebugPage::Set_Cursor(int, int) (?)
void DebugPage::Set_Cursor(int x, int y)
{
	CursorX = x; // +0x271C
	CursorY = y; // +0x2720
}

// gamemd 0x5BCC90 DebugPage::Clear() (?)
void DebugPage::Clear()
{
	// The whole page, whatever the window rectangle; the cursor is left
	// where it was.
	for (int row = 0; row < Rows; ++row) {
		for (int column = 0; column < Columns; ++column) {
			Text[column * Rows + row] = ' ';
			Colors[column * Rows + row] = 0;
		}
	}
	Changed = true; // +0x2734
	Repaint(0, 0, Columns, Rows); // 0x5BD490
}

// gamemd 0x5BD0D0 DebugPage::Print(char const *) (?)
void DebugPage::Print(char const * text)
{
	if (!DebugPages::Visible) { // 0xABF23A
		return;
	}
	int const row = WindowY + CursorY;     // +0x2728, +0x2720
	int const start = WindowX + CursorX;   // +0x2724, +0x271C
	int const limit = Width + WindowX;     // +0x272C
	Changed = false;                       // +0x2734
	int end = static_cast<int>(std::strlen(text)) + start;
	if (end > limit) { // signed
		end = limit;
	}
	for (int column = start; column < end; ++column) {
		char const c = text[column - start];
		int const cell = column * Rows + row;
		if (In_Page(cell)) { // deliberate, see In_Page
			Text[cell] = Map_Char(c); // 0x5BD360
			Colors[cell] = Color;     // +0x2710
		}
		if (c == '\n') {
			// Quirk kept: a line feed moves the cursor to the next line's
			// start, but the rest of this text stays on this line (the
			// row and column were fixed before the loop) while the cursor
			// counts on from column 0; the line feed itself shows as a
			// space.
			CursorX = 0;
			++CursorY;
		} else {
			++CursorX;
		}
	}
	// Quirk kept: repainted even when nothing was written (a width of 0 or
	// less draws nothing).
	Repaint(start, row, end - start, 1); // 0x5BD490
}

// gamemd 0x5BD1F0 DebugPage::Printf(char const *, ...) (?)
void DebugPage::Printf(DebugPage * page, char const * format, ...)
{
	if (!DebugPages::Visible) { // 0xABF23A
		return;
	}
	if (page == nullptr) {
		return; // deliberate, see the header
	}
	char buffer[0x100];
	std::va_list arguments;
	va_start(arguments, format);
	// The runtime's vsprintf (0x7CB7BA) into the 256 bytes. Deliberate: a
	// longer text is cut at 255 characters here (vsnprintf); the executable
	// writes past the buffer and then cuts the text at 255 characters too.
	std::vsnprintf(buffer, sizeof(buffer), format, arguments);
	va_end(arguments);
	buffer[0xFF] = '\0';
	page->Print(buffer); // 0x5BD0D0
}

// gamemd 0x5BD360 DebugPage::Map_Char(char) (?)
char DebugPage::Map_Char(char c) const
{
	switch (static_cast<unsigned char>(c)) {
	case 0x0A: return ' ';
	case 0xB3: return '|'; // the single vertical line
	case 0xC4: return '-'; // the single horizontal line
	case 0xCD: return '='; // the double horizontal line
	// The corners, tees and the cross, single and mixed.
	case 0xDA: case 0xC2: case 0xBF: case 0xC6: case 0xC3: case 0xD1: case 0xC5:
	case 0xD8: case 0xB5: case 0xC0: case 0xC1: case 0xD9: case 0xD5: case 0xB4:
		return '+';
	default:
		return c;
	}
}

// gamemd 0x5BD3D0 DebugPage::Draw_Cell(HDC, int, int) (?)
void DebugPage::Draw_Cell(void * dc, int x, int y)
{
	int const cell = x * Rows + y;
	if (!In_Page(cell)) {
		return; // deliberate, see In_Page
	}
	int const color = Colors[cell];
	if (color != DrawnColor) { // +0x2714
		if (color == 1) {
			// Inverted: the text colour behind, the face colour in front.
			Platform::Set_Bk_Color(dc, DebugPages::TextColor);   // 0x7E107C; 0xABF110
			Platform::Set_Text_Color(dc, DebugPages::BackColor); // 0x7E106C; 0xABF128
		} else {
			Platform::Set_Bk_Color(dc, DebugPages::BackColor);
			Platform::Set_Text_Color(dc, DebugPages::TextColor);
		}
		DrawnColor = color;
	}
	// Ten pixels of margin; a line is tmHeight + tmExternalLeading high, a
	// column tmMaxCharWidth wide.
	char const shown = Text[cell];
	Platform::Text_Out(dc, DebugPages::CharWidth * x + 10, // 0x7E1068; 0xABF1E0
		(DebugPages::CharHeight + DebugPages::CharLeading) * y + 10, // 0xABF1C8, 0xABF1D8
		&shown, 1);
}

// gamemd 0x5BD490 DebugPage::Repaint(int, int, int, int) (?)
void DebugPage::Repaint(int x, int y, int width, int height)
{
	if (!DebugPages::Visible || DebugPages::CurrentPage != this) { // 0xABF23A, 0xABF23C
		return;
	}
	void * const dc = Platform::Get_DC(DebugPages::Window); // 0x7E13A4; 0xABF240
	// Quirk kept: the mode and colours are set before the context is
	// checked (on a null one when GetDC failed).
	Platform::Set_Bk_Mode(dc, 2);                         // 0x7E1074; OPAQUE
	Platform::Set_Bk_Color(dc, DebugPages::BackColor);   // 0x7E107C; 0xABF128
	Platform::Set_Text_Color(dc, DebugPages::TextColor); // 0x7E106C; 0xABF110
	if (dc == nullptr) {
		return;
	}
	// Quirk kept: DrawnColor is not reset to the colours just set, so a
	// cell whose colour equals the last one drawn keeps these normal
	// colours even when it is inverted.
	void * const font = Platform::Select_Object(dc, DebugPages::Font); // 0x7E105C; 0xABF244
	for (int row = y; row < y + height; ++row) {       // signed
		for (int column = x; column < x + width; ++column) {
			Draw_Cell(dc, column, row); // 0x5BD3D0
		}
	}
	Platform::Select_Object(dc, font);
	Platform::Release_DC(DebugPages::Window, dc); // 0x7E1464
}
