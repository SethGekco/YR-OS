#pragma once

#include "platform/systemcall.h"
#include "core/basicstructures.h"

#include <cstdint>

struct AudioController;
class AudioStream;

// (?) The game's debug pages: eight text pages of 80 x 25 characters (the
// blocks at 0xABF168) shown in a dialog window in Courier (template 0xF8,
// made by 0x5BC530), page 4 filled by the network event code while
// Game::Network::DebugView is set. Wave 18a (foundation pass) declared what
// the converted code reached; wave 20a converts the page itself (cursor,
// clear, print, repaint) and the shutdown's free (Destroy); wave 20b the
// rest: the pages made (Init, 0x5BC180, called once at start-up from
// 0x6BDD6B), the window made (Make_Window) and shown (Show), and its dialog
// procedure (Dialog_Proc, 0x5BC6E0, with the sound test keys). Named by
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
	// while the window is up. The executable prints through a null page
	// and its vsprintf writes a longer text past the 256 bytes (FIX
	// DebugPagePrintfNullPage, DebugPagePrintfBound).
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

	// ---- Wave 25b (middle range): the members no caller reaches (out of
	// line copies of inline members; no reference in the executable).

	// The page's number (Index).
	int Get_Index() const;

	// The window set to `width` columns and `height` lines from column
	// `x`, line `y`; nothing redrawn.
	void Set_Window(int x, int y, int width, int height);

	// Changed.
	bool Is_Changed() const;

	// While the window is up: this page made the one it shows (when it was
	// not, every cell cleared as Clear does, Changed set and the page
	// repainted), then the whole page repainted.
	void Make_Current();

	// While the window is up, the colour Print gives (Color).
	void Set_Color(int color);

	// While the window is up: the cells of the window's columns x ..
	// x+width-1, lines y .. y+height-1 (relative to the window, not
	// clipped) given colour `color` and repainted there.
	void Color_Area(int x, int y, int width, int height, int color);

	// While the window is up: for `lines` above 0 the window's lines
	// moved up by one (its last line blanked), below 0 down by one (its
	// first line blanked; however many `lines` ask); then the whole page
	// repainted.
	void Scroll(int lines);

	// The same for the window's columns: above 0 moved left by one (the
	// last column blanked), below 0 right by one (the first blanked).
	void Scroll_Sideways(int columns);

	// While the window is up: the cursor at `x`, `y`, the colour `color`,
	// then `text` printed.
	void Print_At(char const * text, int x, int y, int color);

	// The same for a wide text, narrowed first (sprintf "%S" into 0x400
	// bytes).
	void Print_At(WideChar const * text, int x, int y, int color);

	// Printf for a wide format: vswprintf into 0x100 characters, narrowed
	// (sprintf "%S" into 0x100 bytes) and printed; only while the window
	// is up (cdecl, the page the first stack argument, read unchecked).
	static void Printf_Wide(DebugPage * page, WideChar const * format, ...);
};
static_assert(sizeof(DebugPage) == 0x2738, "DebugPage is 0x2738 bytes");

namespace DebugPages {

// (?) The eight pages (Init makes them; null until it runs). Named by
// behavior.
extern DebugPage * Pages[8]; // 0xABF168

// (?) Whether the pages are asked for (Request sets it, Hide and the
// window's WM_COMMAND clear it; Init shows the window when it is set).
// Named by behavior.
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
// An index outside 0 .. 7 reads past the table (FIX DebugPagesPageBound:
// null).
DebugPage * Page(int index);

// (?) The module and the main window the pages' window is made for (and
// gives the focus back to), and whether the pages may be shown at all:
// Init's three arguments. Named by behavior.
extern void * Instance; // 0xABF230  an HINSTANCE
extern void * Parent;   // 0xABF234  an HWND
extern bool Enabled;    // 0xABF238

// (?) The sound test keys of the window (Dialog_Proc): the sound handle
// (the AudioController at 0xABF198, made on the first key), the next
// announcement asked for (Q, W, E, O), the priority keys 1 .. 4 set (0 ..
// 3), the streams [ starts and ] ends (at most five), and a flag N turns
// over that nothing reads. Named by behavior.
extern AudioController * Sound;   // 0xABF224
extern int NextAnnouncement;      // 0xABF220
extern int AnnouncementPriority;  // 0xABF22C
extern int StreamCount;           // 0xABF228
extern AudioStream * Streams[5];  // 0xABF114
extern int Flag;                  // 0xABF21C

// (?) The pages made at start-up (a __fastcall: `instance` in ECX, `parent`
// in EDX, `enabled` on the stack): the three arguments kept, eight pages
// made (Index 0 .. 7, the cursor and window at 0, the window 80 x 25,
// cleared) and the first made the current one; every page cleared once
// more, and the window shown (as Show) when Shown and `enabled`.
// The colours Color and DrawnColor are left as operator new found them
// (FIX DebugPageColorsZeroed: 0), and a page that could not be made is
// cleared through null by the second clear (FIX DebugPagesNullPage:
// skipped).
void Init(void * instance, void * parent, bool enabled);

// (?) The pages asked for: without a main window only Shown is set (Init
// shows them later); otherwise shown as Show does. No caller in the
// executable.
void Request();

// (?) The window shown when the pages may be (Enabled): made first when
// there is none (Make_Window), marked Visible, shown (SW_SHOWNORMAL) and
// the focus given back to the main window. Game::Process_Network_Events
// calls it every 128 frames under Game::Network::DebugView.
void Show();

// (?) Whether the window is up or the pages are asked for (Visible or
// Shown). No caller in the executable.
bool Wanted();

// (?) The page the window shows (CurrentPage). No caller in the
// executable.
DebugPage * Current();

// (?) Page `index` made the one the window shows, cleared (Clear in line)
// and drawn again (a __fastcall, ECX = index). No caller in the
// executable. The table is read at any index (past it outside 0 .. 7)
// and a page that was never made is cleared through null (FIX
// DebugPagesIndexBound: nothing; DebugPagesNullPage: only made current).
void Select(int index);

// (?) Every page cleared (Clear in line, each drawn when it is the one
// shown); a page that was never made is cleared through null (FIX
// DebugPagesNullPage: skipped). No caller in the executable.
void Clear_All();

// (?) The window made: the dialog (template 0xF8 of Instance, owned by
// Parent, Dialog_Proc its procedure) given to the session's window list
// (SessionIpb::RegisterHwnd); the font Courier 8 points high for the
// screen's LOGPIXELSY (MulDiv), its metrics read into CharHeight,
// CharLeading and CharWidth; the colours from GetSysColor; the window
// sized for 79 characters by 25 lines plus 20 pixels each way (as
// AdjustWindowRect grows it for a caption) and moved 5 pixels right of the
// main window at the top of the screen; then hidden and the focus given
// back to Parent.
void Make_Window();

// (?) The window's dialog procedure (stdcall in the executable):
// WM_PAINT (0x0F) invalidates the whole window, paints the current page
// when Visible (Repaint between BeginPaint and EndPaint) and answers 1;
// WM_COMMAND (0x111) hides the window as Hide does and answers 1; WM_CHAR
// (0x102) makes the sound handle on the first key and acts on the keys
// ',' to 'w' (every other answers 0 as well): '1' .. '4' set
// AnnouncementPriority 0 .. 3; Q, W, E and O ask for NextAnnouncement
// (VoxClass::PlayIndex with type 1, 0, 2 and with the priority set; O
// with -1 and -1), NextAnnouncement starting again at 0 past 16 or the
// announcement count, then counted on; L ends the sound handle's sound or
// plays "TestEnvelopeFShift" on it (VocClass::PlayGlobal, 0x2000, 1.0); T plays
// "TestEffect" without a handle; [ starts a stream (Audio::GetDevice,
// AudioStream::Create of 5000) playing "intro.wav" (destroyed when it does
// not play), at most five; ] halts and destroys the last; N turns Flag
// over; S stops every sound (Audio::StopAll); A, M and I show pages 5, 6
// and 7, ',' and '<' the next page, '.' and '>' the one before (around the
// eight), each cleared. Upper and lower case act alike.
std::intptr_t OPENYR_CALLBACK Dialog_Proc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

} // namespace DebugPages
