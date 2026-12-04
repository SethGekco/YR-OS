// The owner-drawn track bar's window procedure (wave 25b). Expected values
// by hand from the disassembly (the track 113 - 13 = 100 pixels without
// the value box, 113 - 50 - 13 = 50 with it; the positions and thumbs
// worked out by hand); the painted screen from a twin surface the same
// verified helpers draw on in the executable's order (XSurface's
// CopyFromPart 0x7BBB90, BlendRect 0x621B80, TileToSurface 0x6BA3E0,
// DrawBeveledBorder 0x6208F0), with the pieces' placing checked by hand.
// The click (VocClass::PlayGlobal of GenericClick) cannot be heard here:
// RulesClass is there so the read does not fault.
// VERIFIES 0x61D950
#include "w25w_od_world.h"

#include "bitfont/bitfont.h"
#include "platform/mouse.h"
#include "platform/windowops.h"
#include "platform/wintimer.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "ui/pcx.h"

#include <cstring>

namespace {

using W25wOd::Check;

unsigned short PixelAt(Surface & surface, int x, int y)
{
	auto const * const pixels = static_cast<unsigned char const *>(surface.Lock(0, 0));
	unsigned short value;
	std::memcpy(&value, pixels + (y * surface.GetWidth() + x) * 2, 2);
	surface.Unlock();
	return value;
}

void Fill(Surface & surface, unsigned short color)
{
	auto * const pixels = static_cast<unsigned char *>(surface.Lock(0, 0));
	for (int i = 0; i < surface.GetWidth() * surface.GetHeight(); ++i) {
		std::memcpy(pixels + i * 2, &color, 2);
	}
	surface.Unlock();
}

bool Same(Surface & a, Surface & b)
{
	for (int y = 0; y < a.GetHeight(); ++y) {
		for (int x = 0; x < a.GetWidth(); ++x) {
			if (PixelAt(a, x, y) != PixelAt(b, x, y)) {
				return false;
			}
		}
	}
	return true;
}

std::intptr_t At(int x, int y)
{
	return static_cast<std::intptr_t>((static_cast<unsigned>(y) << 16) | static_cast<unsigned>(x));
}

std::intptr_t Send(void * bar, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return OwnerDraw::TrackBarHandlerProc(bar, message, wParam, lParam);
}

// The control's own procedure: the range 10 to 60 and the position 25
// (TBM_GETRANGEMAX, TBM_GETRANGEMIN, TBM_GETPOS), 0x99 for WM_GETDLGCODE;
// every call logged as the world logs it.
int RangeTop = 60;
int RangeBottom = 10;

void InstallOwnProcedure()
{
	Platform::CallWindowProcHandler = [](std::uintptr_t procedure, void * window, unsigned message,
		std::uintptr_t wParam, std::intptr_t) -> std::intptr_t {
		W19a::Log.push_back("call " + W19a::Hex(procedure) + " " + W19a::Name(window) + " " + W19a::Hex(message) + " "
			+ W19a::Hex(wParam));
		switch (message) {
		case 0x402:
			return RangeTop;
		case 0x401:
			return RangeBottom;
		case 0x400:
			return 25;
		case 0x87:
			return 0x99;
		default:
			return 0;
		}
	};
}

void TestMessages()
{
	W25wOd::Reset();
	InstallOwnProcedure();
	static RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	W19a::Add(nullptr, "#32770", 0, W19a::Box(0, 0, 200, 100));
	void * const dialog = W19a::Handle(0);
	W19a::Add(dialog, "msctls_trackbar32", 0, W19a::Box(10, 20, 113, 30));
	void * const bar = W19a::Handle(1);
	Check(Send(bar, 0x400, 0, 0) == 0 && W19a::Log.empty(), "not in Dialogs: 0, nothing");
	OwnerDrawDialogElement * const element = W25wOd::Enter(bar, 7);
	OwnerDraw::DialogProcs.Insert(bar, std::uintptr_t{0x4321});

	// Not set up: the range (50 from 10) and position (15) asked of the
	// control's own procedure and stored at once; the thumb 100 * 15 / 50
	// = 30. TBM_GETPOS answers (10 + 15) rounded to the step 1 (0 made 1),
	// the step and value box not written back (it answers at once).
	Check(Send(bar, 0x400, 0, 0) == 25, "TBM_GETPOS, not set up: 25");
	Check(W19a::Since(0) == "call 0x4321 w1 0x402 0x0\ncall 0x4321 w1 0x401 0x0\ncall 0x4321 w1 0x400 0x0\n",
		"not set up: the range and position asked");
	Check(element->Word(0xF0) == 50 && element->Word(0xF8) == 10 && element->Word(0xF4) == 15
			&& element->Word(0xFC) == 30 && element->Word(0x100) == 0 && element->Word(0x104) == 0,
		"not set up: stored");
	W19a::Log.clear();
	// 0x4AB: the step 5; the value box shown with the step that was 0.
	Send(bar, 0x4AB, 0, 5);
	Check(element->Word(0x100) == 5 && element->Word(0x104) == 1 && element->Word(0xFC) == 30 && W19a::Log.empty(),
		"0x4AB: the step, the value box shown");
	Check(Send(bar, 0x400, 0, 0) == 25, "TBM_GETPOS: 25 in steps of 5");

	// TBM_SETPOS (the track now 50): 37 is 27 from the bottom, the thumb
	// 27; the parent told (WM_HSCROLL, 37 high, TB_THUMBTRACK), no click.
	Send(bar, 0x405, 1, 37);
	Check(element->Word(0xF4) == 27 && element->Word(0xFC) == 27
			&& W19a::Since(0) == "invalidate w1 all 0\nsend w0 0x114 0x250005 ptr\n",
		"TBM_SETPOS 37");
	W19a::Log.clear();
	Send(bar, 0x405, 1, 5);
	Send(bar, 0x405, 1, 61);
	Check(element->Word(0xF4) == 27 && W19a::Log.empty(), "TBM_SETPOS: below and past the range refused");
	// TBM_SETRANGE 20 to 40: the position held to the width 20, the thumb
	// 50 * 20 / 20.
	Send(bar, 0x406, 1, (40 << 16) | 20);
	Check(element->Word(0xF8) == 20 && element->Word(0xF0) == 20 && element->Word(0xF4) == 20
			&& element->Word(0xFC) == 50 && W19a::Since(0) == "invalidate w1 all 0\nsend w0 0x114 0x280005 ptr\n",
		"TBM_SETRANGE 20 to 40");
	W19a::Log.clear();
	// 100 to 130: the position 20 held up to the bottom 100 (quirk kept),
	// the thumb 50 * 100 / 30 = 166.
	Send(bar, 0x406, 1, (130 << 16) | 100);
	Check(element->Word(0xF4) == 100 && element->Word(0xFC) == 166
			&& W19a::Since(0) == "invalidate w1 all 0\nsend w0 0x114 0xC80005 ptr\n",
		"TBM_SETRANGE: the position held to the bottom (quirk kept)");
	Send(bar, 0x406, 1, (60 << 16) | 10);
	Check(element->Word(0xF4) == 50 && element->Word(0xFC) == 50 && Send(bar, 0x400, 0, 0) == 60,
		"TBM_SETRANGE 10 to 60: the top");
	W19a::Log.clear();

	Check(Send(bar, 0x14, 0, 0) == 0 && W19a::Log.empty(), "WM_ERASEBKGND: 0");
	Check(Send(bar, 0x84, 0, 0) == 0 && Send(bar, 0x87, 2, 0) == 0x99
			&& W19a::Since(0) == "call 0x4321 w1 0x84 0x0\ncall 0x4321 w1 0x87 0x2\n",
		"WM_NCHITTEST, WM_GETDLGCODE: the old procedure's answers");
	W19a::Log.clear();
	Send(bar, 0xA, 1, 0);
	Check(W19a::Since(0) == "invalidate w1 all 0\n", "WM_ENABLE: redrawn");
	W19a::Log.clear();
	Send(bar, 0x4AC, 0, 0);
	Check(element->Word(0x104) == 0, "0x4AC 0: no value box");
	Send(bar, 0x4AC, 0, 1);
	Send(bar, 0x4AE, 0, 0);
	Check(element->Word(0x108) == 1 && element->Word(0x104) == 1, "0x4AE 0: silent");
	Send(bar, 0x4AE, 1, 0);
	Check(element->Word(0x108) == 0 && W19a::Log.empty(), "0x4AE 1: clicks");

	// The thumb at 50 (51 to 62). A click above the bottom 18 rows only
	// takes the mouse.
	Send(bar, 0x201, 1, At(20, 5));
	Check(element->Word(0xE8) == 1 && Platform::Mouse_CaptureWindow == bar && element->Word(0xF4) == 50
			&& W19a::Log.empty(),
		"click above the bottom rows: held, the mouse taken");
	Send(bar, 0x202, 0, At(20, 5));
	Check(element->Word(0xE8) == 0 && Platform::Mouse_CaptureWindow == nullptr, "button up: let go");
	// Beside the thumb: (20 - 6 - 1) * 51 / 50 = 13, (13 + 10) rounded
	// down to 5 is 20: the position 10, the thumb 10.
	Send(bar, 0x201, 1, At(20, 20));
	Check(element->Word(0xF4) == 10 && element->Word(0xFC) == 10 && element->Word(0xE8) == 1
			&& W19a::Since(0) == "invalidate w1 all 0\nsend w0 0x114 0x140005 ptr\n",
		"click beside the thumb: moved there");
	Send(bar, 0x202, 0, At(20, 20));
	W19a::Log.clear();
	// On the thumb (11 to 22): dragged.
	Send(bar, 0x201, 1, At(15, 20));
	Check(element->Word(0xEC) == 1 && element->Word(0xF4) == 10 && W19a::Log.empty(), "click on the thumb: dragged");
	// Dragged, the position follows the cursor: (40 - 7) * 51 / 50 = 33,
	// 43 down to 40: 30. The client area invalidated first.
	Platform::Cursor_ScreenPosition = Point2D{40, 20};
	Send(bar, 0x200, 1, At(40, 20));
	Check(element->Word(0xF4) == 30 && element->Word(0xFC) == 30
			&& W19a::Since(0) == "invalidate w1 0,0,113,30 0\ninvalidate w1 all 0\nsend w0 0x114 0x280005 ptr\n",
		"drag: the position at the cursor");
	W19a::Log.clear();
	// Past the end: held to 113 - 50 - 12 = 51, the share 51 held to 50.
	Platform::Cursor_ScreenPosition = Point2D{200, 20};
	Send(bar, 0x200, 1, At(200, 20));
	Check(element->Word(0xF4) == 50 && W19a::Since(0) == "invalidate w1 0,0,113,30 0\ninvalidate w1 all 0\nsend w0 0x114 0x3C0005 ptr\n",
		"drag past the end: the top");
	W19a::Log.clear();
	// A move without the button lets go.
	Send(bar, 0x200, 0, At(200, 20));
	Check(element->Word(0xEC) == 0 && element->Word(0xE8) == 0 && W19a::Since(0) == "invalidate w1 0,0,113,30 0\n",
		"move without the button: let go");
	W19a::Log.clear();
	// A double click moves the thumb as a click, without holding or
	// dragging.
	Send(bar, 0x203, 1, At(20, 20));
	Check(element->Word(0xF4) == 10 && element->Word(0xE8) == 0
			&& W19a::Since(0) == "invalidate w1 all 0\nsend w0 0x114 0x140005 ptr\n",
		"double click: moved");
	Send(bar, 0x203, 1, At(15, 20));
	Check(element->Word(0xEC) == 0 && element->Word(0xE8) == 0, "double click on the thumb: not dragged");

	if constexpr (Fixes::Enabled) {
		// FIX TrackBarZeroRange: an empty range puts the thumb at the start.
		W19a::Log.clear();
		Send(bar, 0x406, 1, (30 << 16) | 30);
		Check(element->Word(0xF0) == 0 && element->Word(0xFC) == 0, "FIX TrackBarZeroRange: TBM_SETRANGE");
		RangeTop = RangeBottom;
		Send(bar, 0x14, 0, 0);
		Check(element->Word(0xF0) == 100 && element->Word(0xFC) == 0, "FIX TrackBarZeroRange: asked, 100");
		RangeTop = 60;
	}

	RulesClass::Instance = savedRules;
	W25wOd::Uninstall();
}

// The executable's drawing, on the twin: the picture copied back, the value
// box's pieces, the grip (blended when disabled), the two frames.
void DrawTwin(Surface & twin, Surface & picture, Surface & middle, Surface & leftEnd, Surface & rightEnd,
	Surface & grip, bool disabled)
{
	RectangleStruct const place{10, 20, 114, 31};
	RectangleStruct const whole{0, 0, 114, 31};
	twin.CopyFromPart(&place, &picture, &whole, false, true);
	RectangleStruct const tile{74, 19, 50, 8};
	PCX::Instance.TileToSurface(&tile, &twin, &middle, 0, 0);
	RectangleStruct const leftPlace{74, 19, 6, 20};
	RectangleStruct const endWhole{0, 0, 6, 20};
	twin.CopyFromPart(&leftPlace, &leftEnd, &endWhole, false, true);
	RectangleStruct const rightPlace{118, 19, 6, 20};
	twin.CopyFromPart(&rightPlace, &rightEnd, &endWhole, false, true);
	RectangleStruct const gripPlace{36, 20, 12, 30};
	RectangleStruct const gripWhole{0, 0, 12, 30};
	twin.CopyFromPart(&gripPlace, &grip, &gripWhole, false, true);
	if (disabled) {
		OwnerDraw::BlendRect(&gripPlace, &twin, 0, 0x80);
	}
	RectangleStruct frame{10, 20, 63, 30};
	OwnerDraw::DrawBeveledBorder(&twin, &frame, 2, disabled ? 0xF800 : 0x001F);
	RectangleStruct valueFrame{75, 20, 48, 30};
	OwnerDraw::DrawBeveledBorder(&twin, &valueFrame, 2, disabled ? 0xF800 : 0x001F);
}

void TestPaint()
{
	W25wOd::Reset();
	unsigned const savedBorder = OwnerDraw::DefaultBorderColor;
	unsigned const savedDisabledBorder = OwnerDraw::DisabledBorderColor;
	unsigned const savedText = OwnerDraw::PrimaryTextColor;
	unsigned const savedDisabledText = OwnerDraw::DisabledTextColor;
	int const savedOverlay = OwnerDraw::DisabledOverlayAlpha;
	unsigned short const savedRed = OwnerDraw::ColorShiftRed;
	unsigned short const savedGreen = OwnerDraw::ColorShiftGreen;
	unsigned short const savedBlue = OwnerDraw::ColorShiftBlue;
	OwnerDraw::ColorShiftRed = 0xF800;
	OwnerDraw::ColorShiftGreen = 0x07E0;
	OwnerDraw::ColorShiftBlue = 0x001F;
	OwnerDraw::DefaultBorderColor = 0x00FF0000;  // blue: 0x001F
	OwnerDraw::DisabledBorderColor = 0x000000FF; // red: 0xF800
	OwnerDraw::PrimaryTextColor = 0x00FFFFFF;    // 0xFFFF
	OwnerDraw::DisabledTextColor = 0x0000FF00;   // green: 0x07E0
	OwnerDraw::DisabledOverlayAlpha = 0x80;

	// The bar 10,20, 113 by 30: the display rectangle 10,20 to 123,50.
	W19a::Add(nullptr, "#32770", 0, W19a::Box(0, 0, 200, 100));
	void * const dialog = W19a::Handle(0);
	W19a::Add(dialog, "msctls_trackbar32", 0, W19a::Box(10, 20, 113, 30));
	void * const bar = W19a::Handle(1);
	OwnerDrawDialogElement * element = W25wOd::Enter(bar, 7);
	element->SetWord(0xF0, 50);
	element->SetWord(0xF8, 10);
	element->SetWord(0xF4, 25);
	element->SetWord(0xFC, 25);
	element->SetWord(0x100, 5);
	element->SetWord(0x104, 1);
	element->SetAlpha(0x40);
	static BitFont font;
	element->Font = &font;

	BSurface screen(200, 100);
	BSurface twin(200, 100);
	Fill(screen, 0x7BEF);
	Fill(twin, 0x7BEF);
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Alternate = &screen;

	// The pictures: the value box's middle 4 by 8, its ends 6 by 20, the
	// grip 12 by 30.
	auto * const middle = new BSurface(4, 8);
	auto * const leftEnd = new BSurface(6, 20);
	auto * const rightEnd = new BSurface(6, 20);
	auto * const grip = new BSurface(12, 30);
	Fill(*middle, 0x1111);
	Fill(*leftEnd, 0x2222);
	Fill(*rightEnd, 0x3333);
	Fill(*grip, 0x4444);
	PCX::Entry entry;
	entry.Surface = middle;
	PCX::Instance.Pictures.Insert(Wstring("trofm.pcx"), entry);
	entry.Surface = leftEnd;
	PCX::Instance.Pictures.Insert(Wstring("trofl.pcx"), entry);
	entry.Surface = rightEnd;
	PCX::Instance.Pictures.Insert(Wstring("trofr.pcx"), entry);
	entry.Surface = grip;
	PCX::Instance.Pictures.Insert(Wstring("trakgrip.pcx"), entry);

	int const count = OwnerDraw::CacheSurfaceCount;
	Check(Send(bar, 0xF, 0, 0) == 0 && W19a::Since(0) == "validate w1 all\n", "paint: 0, validated");
	element = OwnerDraw::Dialogs.Find(bar);
	Surface * const picture = element->CacheSurface;
	Check(picture != nullptr && picture->GetWidth() == 114 && picture->GetHeight() == 31
			&& OwnerDraw::CacheSurfaceCount == count + 1,
		"paint: the picture made at the client area's size plus one");
	// The twin's picture: the screen under the display rectangle, dimmed.
	BSurface dimmed(114, 31);
	Fill(dimmed, 0x7BEF);
	RectangleStruct const dimmedWhole{0, 0, 114, 31};
	OwnerDraw::BlendRect(&dimmedWhole, &dimmed, 0, 0x40);
	Check(Same(*picture, dimmed), "paint: the picture dimmed");
	DrawTwin(twin, dimmed, *middle, *leftEnd, *rightEnd, *grip, false);
	Check(Same(screen, twin), "paint: the screen as the twin");
	// By hand: the value box's middle from the row above the bar (19), its
	// left end from 74 and right end from 118 (their columns clear of the
	// frames' rings), the grip at 10 + 26, the dimmed picture beside it.
	Check(PixelAt(screen, 90, 23) == 0x1111 && PixelAt(screen, 78, 32) == 0x2222 && PixelAt(screen, 119, 32) == 0x3333
			&& PixelAt(screen, 40, 30) == 0x4444 && PixelAt(screen, 35, 30) == PixelAt(dimmed, 25, 10)
			&& PixelAt(dimmed, 25, 10) != 0x7BEF,
		"paint: the pieces' places");
	// The value: the font's bounds the 49 columns at the right, its colour
	// the text's.
	Check(font.Bounds.Left == 74 && font.Bounds.Top == 20 && font.Bounds.Right == 123 && font.Bounds.Bottom == 50
			&& font.Color == 0xFFFF,
		"paint: the value's box and colour");

	// Disabled: the grip blended, the disabled border and text colours; the
	// picture kept.
	Platform::Set_Window_Long(bar, -16, 0x08000000);
	W19a::Log.clear();
	Send(bar, 0xF, 0, 0);
	Check(OwnerDraw::Dialogs.Find(bar)->CacheSurface == picture && OwnerDraw::CacheSurfaceCount == count + 1,
		"disabled: the picture kept");
	DrawTwin(twin, dimmed, *middle, *leftEnd, *rightEnd, *grip, true);
	Check(Same(screen, twin), "disabled: the screen as the twin");
	Check(font.Color == 0x07E0, "disabled: the disabled text colour");

	PCX::Entry out;
	PCX::Instance.Pictures.Remove(Wstring("trofm.pcx"), &out);
	PCX::Instance.Pictures.Remove(Wstring("trakgrip.pcx"), &out);
	if constexpr (Fixes::Enabled) {
		// FIX TrackBarNoPicture: a missing picture leaves its piece out.
		W19a::Log.clear();
		Check(Send(bar, 0xF, 0, 0) == 0 && W19a::Since(0) == "validate w1 all\n", "FIX TrackBarNoPicture: drawn");
	}
	PCX::Instance.Pictures.Remove(Wstring("trofl.pcx"), &out);
	PCX::Instance.Pictures.Remove(Wstring("trofr.pcx"), &out);
	delete middle;
	delete grip;
	delete leftEnd;
	delete rightEnd;
	element = OwnerDraw::Dialogs.Find(bar);
	delete element->CacheSurface;
	element->CacheSurface = nullptr;
	OwnerDraw::CacheSurfaceCount = count;

	DSurface::Alternate = savedAlternate;
	OwnerDraw::DefaultBorderColor = savedBorder;
	OwnerDraw::DisabledBorderColor = savedDisabledBorder;
	OwnerDraw::PrimaryTextColor = savedText;
	OwnerDraw::DisabledTextColor = savedDisabledText;
	OwnerDraw::DisabledOverlayAlpha = savedOverlay;
	OwnerDraw::ColorShiftRed = savedRed;
	OwnerDraw::ColorShiftGreen = savedGreen;
	OwnerDraw::ColorShiftBlue = savedBlue;
	W25wOd::Uninstall();
}

} // namespace

int main()
{
	TestMessages();
	TestPaint();
	if (W25wOd::Failures != 0) {
		std::printf("%d failure(s)\n", W25wOd::Failures);
		return 1;
	}
	std::printf("w25w_od_trackbar: ok\n");
	return 0;
}
