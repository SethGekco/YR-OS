// The debug pages (game/debugpages.h), waves 18a and 20a.

#include "platform/systemcall.h"
#include "game/debugpages.h"

#include "runtime/fixes.h"

#include "audio/audiocontroller.h"
#include "audio/audiostream.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "platform/gdi.h"
#include "platform/gdiwindow.h"
#include "platform/wprintf.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "ui/dialogshims.h"
#include "ui/sessionipb.h"

#include <cstdarg>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <new>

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
void * DebugPages::Instance = nullptr;        // 0xABF230
void * DebugPages::Parent = nullptr;          // 0xABF234
bool DebugPages::Enabled = false;             // 0xABF238
AudioController * DebugPages::Sound = nullptr; // 0xABF224
int DebugPages::NextAnnouncement = 0;         // 0xABF220
int DebugPages::AnnouncementPriority = 0;     // 0xABF22C
int DebugPages::StreamCount = 0;              // 0xABF228
AudioStream * DebugPages::Streams[5] = {};    // 0xABF114
int DebugPages::Flag = 0;                     // 0xABF21C

namespace {

// The cells are column * 25 + row with no check in the executable; a
// column or row past the page (a cursor moved off it, a window rectangle
// larger than the page) writes into the colours or past the block (FIX
// DebugPageCellBound: such a cell is neither written nor drawn). A row of
// 25 or more inside the 2,000 cells still lands in the next column, as in
// the executable.
bool In_Page(int cell)
{
	return cell >= 0 && cell < DebugPage::Cells;
}

// The sound handle the window's keys use (0xABF198), made in place on the
// first key.
alignas(AudioController) unsigned char SoundStorage[sizeof(AudioController)];

// A page's every cell a space of colour 0, Changed set, the page drawn
// (DebugPage::Clear, which the executable repeats in line here and there).
void Clear_In_Line(DebugPage * page)
{
	page->Clear();
}

// The window shown as Show, Request and Init do it (the same lines in each).
void Show_Window()
{
	if (DebugPages::Window == nullptr) { // 0xABF240
		DebugPages::Make_Window(); // 0x5BC530
	}
	DebugPages::Visible = true; // 0xABF23A
	Platform::Show_Window(DebugPages::Window, 1); // 0x7E1498; SW_SHOWNORMAL
	Platform::Set_Focus(DebugPages::Parent); // 0x7E13CC; 0xABF234
}

// The page shown made `page`, cleared and drawn again (the keys A, M, I
// and the page keys).
void Show_Page(DebugPage * page)
{
	DebugPages::CurrentPage = page; // 0xABF23C
	if constexpr (Fixes::Enabled) {
		if (page == nullptr) {
			return; // FIX DebugPagesNullPage (the executable clears through null)
		}
	}
	Clear_In_Line(page);
	page->Repaint(0, 0, DebugPage::Columns, DebugPage::Rows); // 0x5BD490
}

} // namespace

// gamemd 0x5BC180 DebugPages::Init(HINSTANCE, HWND, bool) (?)
void DebugPages::Init(void * instance, void * parent, bool enabled)
{
	Instance = instance; // 0xABF230
	Parent = parent;     // 0xABF234
	Enabled = enabled;   // 0xABF238
	for (int index = 0; index < 8; ++index) {
		void * const block = ::operator new(sizeof(DebugPage), std::nothrow); // 0x7C8E17, 0x2738 bytes
		DebugPage * page = nullptr;
		if (block != nullptr) {
			page = new (block) DebugPage;
			page->CursorX = 0;   // +0x271C
			page->Index = index; // +0x2718
			page->CursorY = 0;   // +0x2720
			page->WindowX = 0;   // +0x2724
			page->WindowY = 0;   // +0x2728
			page->Width = DebugPage::Columns; // +0x272C
			page->Height = DebugPage::Rows;   // +0x2730
			// Color (+0x2710) and DrawnColor (+0x2714) are not written: the
			// heap's bytes, as operator new left them.
			if constexpr (Fixes::Enabled) {
				// FIX DebugPageColorsZeroed: the executable leaves the two
				// colours as the heap left them (garbage C++ cannot
				// reproduce); this starts them at 0.
				page->Color = 0;
				page->DrawnColor = 0;
			}
			Clear_In_Line(page);
		}
		Pages[index] = page; // 0xABF168
	}
	CurrentPage = Pages[0]; // 0xABF23C
	for (DebugPage * page : Pages) {
		if constexpr (Fixes::Enabled) {
			// FIX DebugPagesNullPage: the executable clears a page that
			// could not be made through null; this skips it.
			if (page == nullptr) {
				continue;
			}
		}
		Clear_In_Line(page);
	}
	if (Shown && Enabled) { // 0xABF239, 0xABF238
		Show_Window();
	}
}

// gamemd 0x5BC370 DebugPages::Request() (?)
void DebugPages::Request()
{
	if (Parent == nullptr) { // 0xABF234
		Shown = true; // 0xABF239
		return;
	}
	if (Enabled) {
		Show_Window();
	}
}

// gamemd 0x5BC3C0 DebugPages::Show() (?)
void DebugPages::Show()
{
	if (Enabled) { // 0xABF238
		Show_Window();
	}
}

// gamemd 0x5BC420 DebugPages::Wanted() (?)
bool DebugPages::Wanted()
{
	return Visible || Shown; // 0xABF23A, 0xABF239
}

// gamemd 0x5BC440 DebugPages::Current() (?)
DebugPage * DebugPages::Current()
{
	return CurrentPage; // 0xABF23C
}

// gamemd 0x5BC460 DebugPages::Select(int) (?)
void DebugPages::Select(int index)
{
	if constexpr (Fixes::Enabled) {
		// FIX DebugPagesIndexBound: the executable reads the table at any
		// index (past it for one outside 0 .. 7); this does nothing then.
		if (index < 0 || index >= 8) {
			return;
		}
	}
	Show_Page(Pages[index]); // FIX DebugPagesNullPage (see Show_Page)
}

// gamemd 0x5BC4D0 DebugPages::Clear_All() (?)
void DebugPages::Clear_All()
{
	for (DebugPage * page : Pages) { // 0xABF168 .. 0xABF187
		if constexpr (Fixes::Enabled) {
			if (page == nullptr) { // FIX DebugPagesNullPage
				continue;
			}
		}
		Clear_In_Line(page);
	}
}

// gamemd 0x5BC530 DebugPages::Make_Window() (?)
void DebugPages::Make_Window()
{
	Window = Platform::Create_Dialog_Param(Instance, reinterpret_cast<char const *>(0xF8), Parent, Dialog_Proc,
		0); // 0x7E1508; 0xABF240
	SessionIpb::RegisterHwnd(Window); // 0x53E3C0, the window in ECX
	void * const dc = Platform::Get_DC(Window); // 0x7E13A4
	Platform::LogFont font;
	font.Height = -Platform::Mul_Div(8, Platform::Get_Device_Caps(dc, 0x5A), 72); // 0x7E110C, 0x7E1070; LOGPIXELSY
	std::strcpy(font.FaceName, "Courier"); // 0x7EDF8C
	Font = Platform::Create_Font_Indirect(&font); // 0x7E1060; 0xABF244
	void * const old = Platform::Select_Object(dc, Font); // 0x7E105C
	// The whole TEXTMETRICA goes to 0xABF1C8; three of its fields are read.
	Platform::TextMetric metrics;
	metrics.Height = CharHeight;
	metrics.ExternalLeading = CharLeading;
	metrics.MaxCharWidth = CharWidth;
	Platform::Get_Text_Metrics(dc, &metrics); // 0x7E1064
	CharHeight = metrics.Height;               // 0xABF1C8
	CharLeading = metrics.ExternalLeading;     // 0xABF1D8
	CharWidth = metrics.MaxCharWidth;          // 0xABF1E0
	Platform::Select_Object(dc, old);
	BackColor = Platform::Get_Sys_Color(15); // 0x7E140C; COLOR_BTNFACE, 0xABF128
	TextColor = Platform::Get_Sys_Color(8);  // COLOR_WINDOWTEXT, 0xABF110
	// Quirk kept: 79 character widths across for an 80-column page.
	LTRBStruct size{0, 0, CharWidth * 79 + 20, (CharLeading + CharHeight) * 25 + 20};
	Platform::Adjust_Window_Rect(&size, 0xC00000, 0); // 0x7E1408; WS_CAPTION
	LTRBStruct parent{};
	Platform::Get_Window_Rect(Parent, &parent); // 0x7E13BC
	Platform::Move_Window(Window, parent.Right + 5, 0, size.Right - size.Left, size.Bottom - size.Top, 1); // 0x7E1398
	Platform::Show_Window(Window, 0); // 0x7E1498; SW_HIDE
	Platform::Set_Focus(Parent); // 0x7E13CC
	Platform::Release_DC(Window, dc); // 0x7E1464
}

// No ledger row (the executable's procedure has no pseudocode); read from
// the disassembly.
// gamemd 0x5BC6E0 DebugPages::Dialog_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK DebugPages::Dialog_Proc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	(void)lParam;
	if (message == 0x0F) { // WM_PAINT
		Platform::Invalidate_Rect(window, nullptr, 1); // 0x7E149C
		Platform::PaintStruct paint;
		Platform::Begin_Paint(window, &paint); // 0x7E1500
		DebugPage * const page = CurrentPage; // 0xABF23C
		if (page != nullptr && Visible) {
			// (A Clear for a page other than itself is compiled in and
			// never taken.)
			page->Repaint(0, 0, DebugPage::Columns, DebugPage::Rows); // 0x5BD490
		}
		Platform::End_Paint(window, &paint); // 0x7E1504
		return 1;
	}
	if (message == 0x111) { // WM_COMMAND: Hide, in line
		Shown = false; // 0xABF239
		if (Window != nullptr) {
			Visible = false;
			Platform::Show_Window(Window, 0); // SW_HIDE
		}
		return 1;
	}
	if (message != 0x102) { // WM_CHAR
		return 0;
	}
	if (Sound == nullptr) { // 0xABF224
		Sound = new (SoundStorage) AudioController; // 0x405BE0 on 0xABF198
	}
	int const key = static_cast<int>(wParam);
	// The announcement keys start again at 0 past 16 or the count.
	auto const next = [] {
		if (NextAnnouncement > 0x10 || NextAnnouncement >= VoxClass::Array.Count) { // 0xB1D4B0
			NextAnnouncement = 0;
		}
	};
	switch (key) {
	case '1': case '2': case '3': case '4':
		AnnouncementPriority = key - '1'; // 0xABF22C
		break;
	case 'Q': case 'q':
		next();
		VoxClass::PlayIndex(NextAnnouncement, 1, AnnouncementPriority); // 0x752480
		++NextAnnouncement;
		break;
	case 'W': case 'w':
		next();
		VoxClass::PlayIndex(NextAnnouncement, 0, AnnouncementPriority);
		++NextAnnouncement;
		break;
	case 'E': case 'e':
		next();
		VoxClass::PlayIndex(NextAnnouncement, 2, AnnouncementPriority);
		++NextAnnouncement;
		break;
	case 'O': case 'o':
		next();
		VoxClass::PlayIndex(NextAnnouncement, -1, -1);
		++NextAnnouncement;
		break;
	case 'L': case 'l':
		if (Sound->GetEvent() != nullptr) { // 0x406130
			Sound->End(); // 0x405FD0
		} else {
			VocClass::PlayGlobal(VocClass::FindIndex("TestEnvelopeFShift"), 0x2000, 1.0f, Sound); // 0x82D00C; 0x7514D0, 0x750920
		}
		break;
	case 'T': case 't':
		VocClass::PlayGlobal(VocClass::FindIndex("TestEffect"), 0x2000, 1.0f, nullptr); // 0x82D000
		break;
	case '[':
		if (StreamCount < 5) { // 0xABF228
			AudioStream * const stream = AudioStream::Create(Audio::GetDevice(), 5000); // 0x407010, 0x407860
			Streams[StreamCount] = stream; // 0xABF114
			if (stream != nullptr) {
				if (stream->PlayWAV("intro.wav", true)) { // 0x82CFF4; 0x407B60
					++StreamCount;
				} else {
					stream->Destroy(); // 0x407A90; the slot keeps the freed pointer
				}
			}
		}
		break;
	case ']':
		if (StreamCount > 0) {
			--StreamCount;
			Streams[StreamCount]->Halt();    // 0x407F40
			Streams[StreamCount]->Destroy(); // 0x407A90; the slot keeps the freed pointer
		}
		break;
	case 'N': case 'n':
		Flag = Flag == 0 ? 1 : 0; // 0xABF21C
		break;
	case 'S': case 's':
		Audio::StopAll(); // 0x406EE0
		break;
	case 'A': case 'a':
		Show_Page(Pages[5]); // 0xABF17C
		break;
	case 'M': case 'm':
		Show_Page(Pages[6]); // 0xABF180
		break;
	case 'I': case 'i':
		Show_Page(Pages[7]); // 0xABF184
		break;
	case ',': case '<':
		if constexpr (Fixes::Enabled) {
			if (CurrentPage == nullptr) { // FIX DebugPagesNullPage (the executable reads the Index through null)
				break;
			}
		}
		{
			int const index = CurrentPage->Index + 1 == 8 ? 0 : CurrentPage->Index + 1; // +0x2718
			Show_Page(Pages[index]);
		}
		break;
	case '.': case '>':
		if constexpr (Fixes::Enabled) {
			if (CurrentPage == nullptr) { // FIX DebugPagesNullPage
				break;
			}
		}
		{
			int const index = CurrentPage->Index - 1 < 0 ? 7 : CurrentPage->Index - 1;
			Show_Page(Pages[index]);
		}
		break;
	default:
		break;
	}
	return 0;
}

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
	if constexpr (Fixes::Enabled) {
		// FIX DebugPagesPageBound: the executable reads past the table
		// for an index outside 0 .. 7; this answers null.
		if (index < 0 || index >= 8) {
			return nullptr;
		}
	}
	return Pages[index]; // 0xABF168, unchecked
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

// ---- Wave 25b (middle range): the members no caller reaches.

// gamemd 0x5BCC30 DebugPage::Get_Index() const (?)
int DebugPage::Get_Index() const
{
	return Index; // +0x2718
}

// gamemd 0x5BCC60 DebugPage::Set_Window(int, int, int, int) (?)
void DebugPage::Set_Window(int x, int y, int width, int height)
{
	WindowX = x;      // +0x2724
	WindowY = y;      // +0x2728
	Width = width;    // +0x272C
	Height = height;  // +0x2730
}

// gamemd 0x5BCCE0 DebugPage::Is_Changed() const (?)
bool DebugPage::Is_Changed() const
{
	return Changed; // +0x2734
}

// gamemd 0x5BCCF0 DebugPage::Make_Current() (?)
void DebugPage::Make_Current()
{
	if (!DebugPages::Visible) { // 0xABF23A
		return;
	}
	if (DebugPages::CurrentPage != this) { // 0xABF23C
		DebugPages::CurrentPage = this;
		// Clear in line (its loops the other way round).
		for (int row = 0; row < Rows; ++row) {
			for (int column = 0; column < Columns; ++column) {
				Text[column * Rows + row] = ' ';
				Colors[column * Rows + row] = 0;
			}
		}
		Changed = true;
		Repaint(0, 0, Columns, Rows); // 0x5BD490
	}
	Repaint(0, 0, Columns, Rows);
}

// gamemd 0x5BCD70 DebugPage::Set_Color(int) (?)
void DebugPage::Set_Color(int color)
{
	if (DebugPages::Visible) {
		Color = color; // +0x2710
	}
}

// gamemd 0x5BCD90 DebugPage::Color_Area(int, int, int, int, int) (?)
void DebugPage::Color_Area(int x, int y, int width, int height, int color)
{
	if (!DebugPages::Visible) {
		return;
	}
	int const left = WindowX + x; // the window's corner added, nothing clipped
	int const top = WindowY + y;
	for (int row = top; row < top + height; ++row) {
		for (int column = left; column < left + width; ++column) {
			Colors[column * Rows + row] = color;
		}
	}
	Repaint(left, top, width, height);
}

// gamemd 0x5BCE10 DebugPage::Scroll(int) (?)
void DebugPage::Scroll(int lines)
{
	if (!DebugPages::Visible) {
		return;
	}
	int const left = WindowX;
	int const top = WindowY;
	int const bottom = WindowY + Height - 1; // the window's last line
	int const right = WindowX + Width;
	if (lines > 0) {
		for (int column = left; column < right; ++column) {
			for (int row = top; row < bottom; ++row) {
				Text[column * Rows + row] = Text[column * Rows + row + 1];
				Colors[column * Rows + row] = Colors[column * Rows + row + 1];
			}
			Text[column * Rows + bottom] = ' ';
			Colors[column * Rows + bottom] = 0;
		}
	} else if (lines < 0) {
		for (int column = left; column < right; ++column) {
			for (int row = bottom; row > top; --row) {
				Text[column * Rows + row] = Text[column * Rows + row - 1];
				Colors[column * Rows + row] = Colors[column * Rows + row - 1];
			}
			Text[column * Rows + top] = ' ';
			Colors[column * Rows + top] = 0;
		}
	}
	Repaint(0, 0, Columns, Rows);
}

// gamemd 0x5BCF90 DebugPage::Scroll_Sideways(int) (?)
void DebugPage::Scroll_Sideways(int columns)
{
	if (!DebugPages::Visible) {
		return;
	}
	int const left = WindowX;
	int const last = WindowX + Width - 1; // the window's last column
	int const top = WindowY;
	int const end = WindowY + Height;
	if (columns > 0) {
		for (int row = top; row < end; ++row) {
			for (int column = left; column < last; ++column) {
				Text[column * Rows + row] = Text[(column + 1) * Rows + row];
				Colors[column * Rows + row] = Colors[(column + 1) * Rows + row];
			}
			Text[last * Rows + row] = ' ';
			Colors[last * Rows + row] = 0;
		}
	} else if (columns < 0) {
		for (int row = top; row < end; ++row) {
			for (int column = last; column > left; --column) {
				Text[column * Rows + row] = Text[(column - 1) * Rows + row];
				Colors[column * Rows + row] = Colors[(column - 1) * Rows + row];
			}
			Text[left * Rows + row] = ' ';
			Colors[left * Rows + row] = 0;
		}
	}
	Repaint(0, 0, Columns, Rows);
}

namespace {

// sprintf "%S" (0x7C8EF4, format 0x82D020) of `text` into the `capacity`
// bytes at `out`. Modelling: the runtime narrows each character with
// wctomb in the "C" locale, which takes the characters below 0x100 as
// bytes and fails at any other, ending the text there; the executable's
// copy has no bound (cut here at `capacity` with the terminator).
void Narrow_S(char * out, std::size_t capacity, WideChar const * text)
{
	std::size_t n = 0;
	for (; n + 1 < capacity && text[n] != 0 && text[n] < 0x100; ++n) {
		out[n] = static_cast<char>(text[n]);
	}
	out[n] = 0;
}

} // namespace

// gamemd 0x5BD2A0 DebugPage::Print_At(char const *, int, int, int) (?)
void DebugPage::Print_At(char const * text, int x, int y, int color)
{
	if (!DebugPages::Visible) {
		return;
	}
	Set_Cursor(x, y); // in line
	Set_Color(color); // in line, Visible read again
	Print(text);      // 0x5BD0D0
}

// gamemd 0x5BD2E0 DebugPage::Print_At(wchar_t const *, int, int, int) (?)
void DebugPage::Print_At(WideChar const * text, int x, int y, int color)
{
	if (!DebugPages::Visible) {
		return;
	}
	CursorX = x;
	CursorY = y;
	if (DebugPages::Visible) {
		Color = color;
	}
	char buffer[0x400];
	Narrow_S(buffer, sizeof buffer, text);
	Print(buffer);
}

// gamemd 0x5BD240 DebugPage::Printf_Wide(DebugPage *, wchar_t const *, ...) (?)
void DebugPage::Printf_Wide(DebugPage * page, WideChar const * format, ...)
{
	if (!DebugPages::Visible) {
		return;
	}
	WideChar wide[0x100];
	std::va_list arguments;
	va_start(arguments, format);
	// The runtime's vswprintf (0x7CA858) into the 0x100 characters, no
	// bound in the executable (FIX DebugPagePrintfBound, as for Printf:
	// cut there).
	Platform_Vswprintf(wide, Fixes::Enabled ? std::size_t{0x100} : static_cast<std::size_t>(-1) / 2, format, arguments);
	va_end(arguments);
	char buffer[0x100];
	Narrow_S(buffer, sizeof buffer, wide);
	page->Print(buffer); // 0x5BD0D0, the page read unchecked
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
		if constexpr (Fixes::Enabled) {
			// FIX DebugPageCellBound: the executable writes the cell
			// whatever it is (into the colours or past the block for one
			// past the page); this writes only the page's cells.
			if (In_Page(cell)) {
				Text[cell] = Map_Char(c); // 0x5BD360
				Colors[cell] = Color;     // +0x2710
			}
		} else {
			Text[cell] = Map_Char(c); // 0x5BD360, unchecked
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
	if constexpr (Fixes::Enabled) {
		// FIX DebugPagePrintfNullPage: the executable prints through a
		// null page; this prints nothing.
		if (page == nullptr) {
			return;
		}
	}
	char buffer[0x100];
	std::va_list arguments;
	va_start(arguments, format);
	// The runtime's vsprintf (0x7CB7BA) into the 256 bytes, then the text
	// cut at 255 characters.
	if constexpr (Fixes::Enabled) {
		// FIX DebugPagePrintfBound: the executable's vsprintf writes a
		// longer text past the buffer; this cuts it there (vsnprintf).
		std::vsnprintf(buffer, sizeof(buffer), format, arguments);
	} else {
		std::vsprintf(buffer, format, arguments);
	}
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
	if constexpr (Fixes::Enabled) {
		if (!In_Page(cell)) {
			return; // FIX DebugPageCellBound (the executable reads the cell past the page)
		}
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
