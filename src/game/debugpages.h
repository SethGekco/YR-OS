#pragma once

// (?) The game's debug pages: eight text pages of 80 x 25 characters (the
// blocks at 0xABF168) shown in a dialog window in Courier (template 0xF8,
// made by 0x5BC530), page 4 filled by the network event code while
// Game::Network::DebugView is set. Wave 18a (foundation pass) declared what
// the converted code reached; wave 20a converts the page itself (cursor,
// clear, print, repaint) and the shutdown's free (Destroy). Not converted: the pages made (0x5BC180, called
// once at start-up from 0x6BDD6B, so the executable always has its pages;
// here nothing makes them, the table stays null until a test fills it),
// the window made (0x5BC530) and shown (0x5BC3C0, still a seam in
// pending/seams_net.h) and its dialog procedure (0x5BC6E0). Named by
// behavior: YRpp names none of this.

// (?) One debug page (0x2738 bytes, operator new in 0x5BC180): 80 columns
// of 25 characters and the cells' colours, stored column by column (cell
// `column * 25 + row`), a cursor relative to the page's window (the
// rectangle Print stays inside) and the colours last drawn. Named by
// behavior.
struct DebugPage
{
	static constexpr int Columns = 80; // 0x50
	static constexpr int Rows = 25;    // 0x19
	static constexpr int Cells = Columns * Rows;

	char Text[Cells];   // +0x0000 the characters, column by column
	int Colors[Cells];  // +0x07D0 the cells' colours: 1 inverted, else normal
	int Color;          // +0x2710 the colour Print gives the cells it writes
	int DrawnColor;     // +0x2714 the colour last set on the device context
	int Index;          // +0x2718 the page's number in the table (0x5BC180)
	int CursorX;        // +0x271C the cursor's column in the window
	int CursorY;        // +0x2720 the cursor's line in the window
	int WindowX;        // +0x2724 the window's first column (0 from 0x5BC180)
	int WindowY;        // +0x2728 the window's first line (0)
	int Width;          // +0x272C the window's columns (0x50)
	int Height;         // +0x2730 the window's lines (0x19)
	bool Changed;       // +0x2734 set by Clear, cleared by Print
	// +0x2735 three bytes of padding to 0x2738

	// The cursor set to column `x`, line `y` (thiscall, 23 bytes).
	void Set_Cursor(int x, int y);

	// Every cell a space of colour 0, Changed set, the whole page repainted
	// (thiscall, 72 bytes).
	void Clear();

	// `text` written at the cursor, cut at the window's right edge, while
	// the window is up (thiscall, 0x120 bytes). See the definition for the
	// quirks.
	void Print(char const * text);

	// Formats into 255 characters and prints (cdecl: in the executable the
	// page is the variadic member's first stack argument, 76 bytes). Only
	// while the window is up. Deliberate: a null page prints nothing (the
	// executable would print through it).
	static void Printf(DebugPage * page, char const * format, ...);

	// The character a page cell shows for `c`: a line feed a space and the
	// code page 437 box-drawing characters ASCII (thiscall, the page
	// unused).
	char Map_Char(char c) const;

	// Cell (x, y) drawn on `dc` with its colour (thiscall).
	void Draw_Cell(void * dc, int x, int y);

	// The cells of columns x .. x+width-1 on lines y .. y+height-1 drawn
	// when the window is up and this is the page it shows (thiscall).
	void Repaint(int x, int y, int width, int height);
};
static_assert(sizeof(DebugPage) == 0x2738, "DebugPage is 0x2738 bytes");

namespace DebugPages {

// (?) The eight pages (0x5BC180 makes them; null here until a test
// installs one). Named by behavior.
extern DebugPage * Pages[8]; // 0xABF168

// (?) Whether the pages are to be shown (0x5BC3C0 shows the window, 0x5BC400
// clears it). Named by behavior.
extern bool Shown; // 0xABF239

// (?) Whether the window is up (ShowWindow called with SW_SHOWNORMAL or
// SW_HIDE); the pages print and draw only then. Named by behavior.
extern bool Visible; // 0xABF23A

// (?) The page the window shows (0x5BC180 starts it at page 0); the others
// keep their text without drawing it. Named by behavior.
extern DebugPage * CurrentPage; // 0xABF23C

// (?) The pages' window (an HWND), null until 0x5BC530 makes it. Named by
// behavior.
extern void * Window; // 0xABF240

// (?) The window's font (an HFONT, Courier, made by 0x5BC530). Named by
// behavior.
extern void * Font; // 0xABF244

// (?) The window's colours as 0x5BC530 reads them: GetSysColor(8)
// (COLOR_WINDOWTEXT) and GetSysColor(15) (COLOR_BTNFACE). Colour 1 cells
// swap them. Named by behavior.
extern unsigned TextColor; // 0xABF110
extern unsigned BackColor; // 0xABF128

// (?) Three fields of the font's TEXTMETRICA at 0xABF1C8 (GetTextMetricsA
// in 0x5BC530): tmHeight (+0x00), tmExternalLeading (+0x10) and
// tmMaxCharWidth (+0x18), the cell size the pages draw with. Named by
// behavior.
extern int CharHeight;   // 0xABF1C8
extern int CharLeading;  // 0xABF1D8
extern int CharWidth;    // 0xABF1E0

// (?) Shown cleared; the window, when there is one, hidden (ShowWindow
// SW_HIDE) with Visible cleared. A __fastcall without arguments. Named by
// behavior.
void Hide();

// (?) The pages freed and the window taken down: each of the eight
// pages deleted (operator delete) and its slot cleared; then, when there
// is a window, its font deleted (DeleteObject), the window taken off the
// session's list (SessionIpb::UnregisterHwnd) and destroyed
// (DestroyWindow), and both forgotten. Shown, Visible and CurrentPage are
// left as they are (CurrentPage still names a freed page). Game::
// FreeGameData calls it. Named by behavior.
void Destroy();

// (?) Page `index` from the table (a __fastcall, ECX = index, 8 bytes).
// Deliberate: an index outside 0 .. 7 answers null (the executable reads
// past the table).
DebugPage * Page(int index);

} // namespace DebugPages
