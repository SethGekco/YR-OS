// The owner-drawn scroll bar's window procedure (wave 25b). Expected
// values by hand from the disassembly (thumb sizes from a small Python
// model of ln, the chopped products and _ftol: 100 rows, range 20: thumb
// 21, track 35; 118 rows, range 10: thumb 38, track 36); the painted
// screen from a twin surface the same verified helpers draw on in the
// executable's order (DrawBeveledBorder 0x6208F0, TileToSurface 0x6BA3E0,
// DrawBlendedBevel 0x6205D0, Draw_Scroll_Arrow 0x620720, XSurface's
// CopyFromPart 0x7BBB90), with the dimmed picture and the grip pictures'
// placing checked by hand.
// VERIFIES 0x61C690
// VERIFIES 0x61D513
// VERIFIES 0x61D4F0
// VERIFIES 0x61D450
#include "w25w_od_world.h"

#include "platform/mouse.h"
#include "platform/wintimer.h"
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
	return OwnerDraw::ScrollBarHandlerProc(bar, message, wParam, lParam);
}

void TestMessages()
{
	W25wOd::Reset();
	int const savedInset = OwnerDraw::ControlInsetPx;
	OwnerDraw::ControlInsetPx = 0;
	W19a::Add(nullptr, "ScrollBar", 0, W19a::Box(10, 5, 16, 100));
	W19a::Add(nullptr, "#32770", 0, W19a::Box(0, 0, 200, 200));
	void * const bar = W19a::Handle(0);
	void * const owner = W19a::Handle(1);
	Check(Send(bar, 0xE1, 0, 0) == 0 && W19a::Log.empty(), "not in Dialogs: 0, nothing");
	OwnerDrawDialogElement * const element = W25wOd::Enter(bar, 5);
	element->ScrollOwner = owner;

	// The range and position messages; each change sent to the owner as
	// WM_VSCROLL (the position in the high word, the code low), the bar
	// invalidated.
	Check(Send(bar, 0xE2, 0, 20) == 0 && element->Word(0xF0) == 20 && element->Word(0xF4) == 0,
		"SBM_SETRANGE: the top 20");
	Check(W19a::Since(0) == "send w1 0x115 0x0 ptr\ninvalidate w0 all 0\n", "SBM_SETRANGE: the owner told");
	W19a::Log.clear();
	Send(bar, 0xE0, 3, 0);
	Check(element->Word(0xF4) == 3 && W19a::Since(0) == "send w1 0x115 0x30000 ptr\ninvalidate w0 all 0\n",
		"SBM_SETPOS 3");
	W19a::Log.clear();
	Send(bar, 0xE0, 0, 0);
	Send(bar, 0xE0, 21, 0);
	Check(element->Word(0xF4) == 3 && W19a::Log.empty(), "SBM_SETPOS: 0 (quirk kept) and past the top refused");
	Check(Send(bar, 0xE1, 0, 0) == 3 && W19a::Log.empty(), "SBM_GETPOS: 3");
	int info[7] = {28, 0x17, 0, 12, 0, 7, 0};
	Send(bar, 0xE9, 0, reinterpret_cast<std::intptr_t>(info));
	Check(element->Word(0xF0) == 12 && element->Word(0xF4) == 7 && W19a::Since(0) == "send w1 0x115 0x70000 ptr\ninvalidate w0 all 0\n",
		"SBM_SETSCROLLINFO: nMax and nPos");
	W19a::Log.clear();
	Send(bar, 0xE2, 0, 5);
	Check(element->Word(0xF0) == 5 && element->Word(0xF4) == 5, "SBM_SETRANGE: the position held to the top");
	info[3] = 20;
	Send(bar, 0xE9, 0, reinterpret_cast<std::intptr_t>(info));
	W19a::Log.clear();
	Check(Send(bar, 0x14, 0, 0) == 0 && W19a::Log.empty(), "WM_ERASEBKGND: 0");
	OwnerDraw::DialogProcs.Insert(bar, std::uintptr_t{0x4321});
	Send(bar, 0x84, 0, 0);
	Send(bar, 0x87, 2, 0);
	Check(W19a::Since(0) == "call 0x4321 w0 0x84 0x0\ncall 0x4321 w0 0x87 0x2\n", "WM_NCHITTEST, WM_GETDLGCODE: the old procedure");
	W19a::Log.clear();
	Send(bar, 0x4D2, 0, 1);
	Send(bar, 0x4F1, 0, 1);
	Check(element->Word(0x100) == 1 && element->Byte(0xCD) == 1 && W19a::Log.empty(), "0x4D2, 0x4F1: set");
	Send(bar, 0x4F1, 0, 2);
	Check(element->Byte(0xCD) == 0, "0x4F1: only 1 sets the look");

	// The arrows (rows 0 to 21 and 79 to 99): a line, the button held, the
	// mouse taken and a half-second timer.
	Send(bar, 0x201, 1, At(5, 10));
	Check(element->Word(0xF4) == 6 && element->Word(0xE8) == 1 && element->Word(0xF8) == 1
			&& Platform::Mouse_CaptureWindow == bar && Platform::Timer_Window == bar && Platform::Timer_Delay == 500,
		"up arrow: a line up, held, the mouse and the timer");
	Check(W19a::Since(0) == "send w1 0x115 0x60000 ptr\ninvalidate w0 all 0\n", "up arrow: SB_LINEUP");
	W19a::Log.clear();
	int const kills = Platform::Timer_Kills;
	Send(bar, 0x202, 0, At(5, 10));
	Check(element->Word(0xE8) == 0 && element->Word(0xF8) == 0 && Platform::Timer_Kills == kills + 1
			&& Platform::Mouse_CaptureWindow == owner,
		"button up: let go, the timer killed, the mouse back to the owner");
	Check(W19a::Since(0) == "invalidate w0 all 0\n", "button up: redrawn for the arrow, SB_ENDSCROLL not sent");
	W19a::Log.clear();
	Send(bar, 0x201, 1, At(5, 90));
	Check(element->Word(0xF4) == 7 && element->Word(0xFC) == 1 && W19a::Since(0) == "send w1 0x115 0x70001 ptr\ninvalidate w0 all 0\n",
		"down arrow: SB_LINEDOWN");
	Send(bar, 0x202, 0, At(5, 90));
	W19a::Log.clear();
	// x 0 is not past the bar's left edge: nothing.
	Send(bar, 0x201, 1, At(0, 90));
	Check(element->Word(0xF4) == 7 && W19a::Log.empty(), "x 0: not on the bar");
	Send(bar, 0x202, 0, At(0, 90));

	// The track: the thumb at 35 * 7 / 20 + 22 = 34 to 55; a click below
	// it centres the thumb there (60 - 10 = 50: (50 - 22) * 20 / 35 = 16).
	W19a::Log.clear();
	Send(bar, 0x201, 1, At(5, 60));
	Check(element->Word(0xF4) == 16 && W19a::Since(0) == "send w1 0x115 0x100005 ptr\ninvalidate w0 all 0\n",
		"track: the thumb moved to the click");
	Send(bar, 0x202, 0, At(5, 60));
	// The thumb now 50 to 71: a click on it drags.
	W19a::Log.clear();
	Send(bar, 0x201, 1, At(5, 60));
	Check(element->Word(0xEC) == 1 && element->Word(0xF4) == 16 && W19a::Log.empty(), "thumb: dragged");
	// Dragged, the position follows the cursor (40 - 10 = 30: 8 * 20 / 35
	// = 4), the column invalidated.
	Platform::Cursor_ScreenPosition = Point2D{5, 40};
	Send(bar, 0x200, 1, At(5, 40));
	Check(element->Word(0xF4) == 4
			&& W19a::Since(0) == "invalidate w0 0,0,16,100 0\nsend w1 0x115 0x40005 ptr\ninvalidate w0 all 0\n",
		"drag: SB_THUMBTRACK");
	W19a::Log.clear();
	Send(bar, 0x200, 0, At(5, 40));
	Check(element->Word(0xEC) == 0 && element->Word(0xE8) == 0 && W19a::Since(0) == "invalidate w0 0,0,16,100 0\n",
		"move without the button: let go");
	Platform::Cursor_ScreenPosition = Point2D{5, 0};
	Send(bar, 0x201, 1, At(5, 60)); // the thumb 22 + 35 * 4 / 20 = 29 to 50: below it, 16 again
	Send(bar, 0x201, 1, At(5, 60)); // on it (50 to 71): dragged
	W19a::Log.clear();
	Send(bar, 0x200, 1, At(5, 0));
	Check(element->Word(0xF4) == 0 && W19a::Since(0) == "invalidate w0 0,0,16,100 0\nsend w1 0x115 0x5 ptr\ninvalidate w0 all 0\n",
		"drag past the top: held at the arrow");
	Send(bar, 0x202, 0, At(5, 0));

	// The timer repeats the arrow under the cursor while held.
	Send(bar, 0xE0, 4, 0);
	Send(bar, 0x201, 1, At(0, 50));
	W19a::Log.clear();
	Platform::Cursor_ScreenPosition = Point2D{5, 10};
	Send(bar, 0x113, 0, 0);
	Check(element->Word(0xF4) == 3 && element->Word(0xF8) == 1 && Platform::Timer_Delay == 0x19
			&& W19a::Since(0) == "send w1 0x115 0x30000 ptr\ninvalidate w0 all 0\n",
		"timer on the up arrow: a line up, 25 ms");
	W19a::Log.clear();
	Platform::Cursor_ScreenPosition = Point2D{5, 90};
	Send(bar, 0x113, 0, 0);
	Check(element->Word(0xF4) == 4 && element->Word(0xF8) == 0 && element->Word(0xFC) == 1
			&& W19a::Since(0) == "send w1 0x115 0x40001 ptr\ninvalidate w0 all 0\n",
		"timer on the down arrow: a line down");
	W19a::Log.clear();
	Platform::Cursor_ScreenPosition = Point2D{0, 10};
	Send(bar, 0x113, 0, 0);
	Check(element->Word(0xF4) == 4 && element->Word(0xFC) == 0 && W19a::Log.empty(), "timer off the bar: nothing");
	Send(bar, 0x202, 0, 0);

	// A double click is two clicks, the button not held.
	W19a::Log.clear();
	Send(bar, 0x203, 1, At(5, 90));
	Check(element->Word(0xF4) == 6 && element->Word(0xE8) == 0 && Platform::Mouse_CaptureWindow == owner
			&& W19a::Since(0) == "send w1 0x115 0x60001 ptr\ninvalidate w0 all 0\n",
		"double click: two lines");

	// A stored range of 0 counts as 100 and is written back (the owner told).
	element->SetWord(0xF0, 0);
	W19a::Log.clear();
	Send(bar, 0x4F1, 0, 0);
	Check(element->Word(0xF0) == 100 && W19a::Since(0) == "send w1 0x115 0x60000 ptr\ninvalidate w0 all 0\n",
		"range 0: 100");
	// Without an owner nothing is sent.
	element->ScrollOwner = nullptr;
	W19a::Log.clear();
	Send(bar, 0xE0, 2, 0);
	Check(element->Word(0xF4) == 2 && W19a::Log.empty(), "no owner: nothing sent");
	// With 0x4D2 clear the mouse is not handed back.
	Send(bar, 0x4D2, 0, 0);
	Platform::Mouse_SetCapture(nullptr);
	Send(bar, 0x201, 1, At(0, 50));
	Send(bar, 0x202, 0, At(0, 50));
	Check(Platform::Mouse_CaptureWindow == nullptr, "0x4D2 clear: the mouse let go only");
	Platform::Timer_Kill(bar, 0);

	OwnerDraw::ControlInsetPx = savedInset;
	W25wOd::Uninstall();
}

void TestPaint()
{
	W25wOd::Reset();
	int const savedInset = OwnerDraw::ControlInsetPx;
	int const savedBevel = OwnerDraw::ScrollButtonBevelAlpha;
	unsigned const savedBorder = OwnerDraw::DefaultBorderColor;
	unsigned short const savedRed = OwnerDraw::ColorShiftRed;
	unsigned short const savedGreen = OwnerDraw::ColorShiftGreen;
	unsigned short const savedBlue = OwnerDraw::ColorShiftBlue;
	OwnerDraw::ControlInsetPx = 1;
	OwnerDraw::ScrollButtonBevelAlpha = 0x60;
	OwnerDraw::DefaultBorderColor = 0x00FF0000; // blue: 0x001F
	OwnerDraw::ColorShiftRed = 0xF800;
	OwnerDraw::ColorShiftGreen = 0x07E0;
	OwnerDraw::ColorShiftBlue = 0x001F;

	// The dialog 0,0 to 40,130 with its picture; the bar 4,3, 16 by 120:
	// the client area 14 by 118 and the display rectangle 5,4 to 19,122
	// after the inset of 1.
	W19a::Add(nullptr, "#32770", 0, W19a::Box(0, 0, 40, 130));
	void * const dialog = W19a::Handle(0);
	W19a::Add(dialog, "ScrollBar", 0, W19a::Box(4, 3, 16, 120));
	void * const bar = W19a::Handle(1);
	BSurface parentPicture(40, 130);
	Fill(parentPicture, 0x0841);
	W25wOd::Enter(dialog, 0)->CacheSurface = &parentPicture;
	OwnerDrawDialogElement * element = W25wOd::Enter(bar, 5);
	element->SetWord(0xF0, 10);
	element->SetWord(0xF4, 5);
	element->SetAlpha(0x40);

	BSurface screen(40, 130);
	BSurface twin(40, 130);
	Fill(screen, 0x7BEF);
	Fill(twin, 0x7BEF);
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Alternate = &screen;

	// Skipped or waiting for its control image: nothing drawn.
	element->SetSkipDraw(true);
	Check(Send(bar, 0xF, 0, 0) == 0 && W19a::Since(0) == "validate w1 all\n" && element->CacheSurface == nullptr,
		"SkipDraw: validated only");
	element->SetSkipDraw(false);
	element->NeedsControlImage = 1;
	W19a::Log.clear();
	Check(Send(bar, 0xF, 0, 0) == 0 && W19a::Log.empty() && element->CacheSurface == nullptr,
		"NeedsControlImage: nothing");
	element->NeedsControlImage = 0;

	// The grip pictures: middle 12 by 4, top and bottom 12 by 3.
	auto * const middle = new BSurface(12, 4);
	auto * const top = new BSurface(12, 3);
	auto * const bottom = new BSurface(12, 3);
	Fill(*middle, 0x1111);
	Fill(*top, 0x2222);
	Fill(*bottom, 0x3333);
	PCX::Entry entry;
	entry.Surface = middle;
	PCX::Instance.Pictures.Insert(Wstring("sbgripm.pcx"), entry);
	entry.Surface = top;
	PCX::Instance.Pictures.Insert(Wstring("sbgript.pcx"), entry);
	entry.Surface = bottom;
	PCX::Instance.Pictures.Insert(Wstring("sbgripb.pcx"), entry);

	// A picture of the wrong size is replaced (not counted off: quirk kept).
	element->CacheSurface = new BSurface(3, 3);
	int const count = OwnerDraw::CacheSurfaceCount;
	W19a::Log.clear();
	Check(Send(bar, 0xF, 0, 0) == 0 && W19a::Since(0) == "validate w1 all\n", "paint: 0, validated");
	element = OwnerDraw::Dialogs.Find(bar);
	Surface * const picture = element->CacheSurface;
	Check(picture != nullptr && picture->GetWidth() == 14 && picture->GetHeight() == 118
			&& OwnerDraw::CacheSurfaceCount == count + 1,
		"paint: the picture remade at the client area's size");
	// The dialog's picture under the bar, dimmed towards the masks by 0x40
	// of 0xFF: 0x0841 gives 0x4000 | 0x0220 | 0x0008. (BlendAlpha and
	// BlendInverse were 0x40 and 0xBF then; the arrows' bevels, drawn last,
	// leave them 0x60 and 0x9F.)
	Check(PixelAt(*picture, 0, 0) == 0x4228 && PixelAt(*picture, 13, 117) == 0x4228
			&& OwnerDraw::BlendAlpha == 0x60 && OwnerDraw::BlendInverse == 0x9F,
		"paint: the picture dimmed");

	// The twin: the dialog's picture at the place, the border, the thumb
	// (40 to 78: 36 * 5 / 10 + 22, 38 rows; at 44 on the screen), the
	// arrows.
	RectangleStruct const place{5, 4, 14, 118};
	RectangleStruct const behind{5, 4, 14, 118};
	twin.CopyFromPart(&place, &parentPicture, &behind, false, true);
	RectangleStruct frame = place;
	OwnerDraw::DrawBeveledBorder(&twin, &frame, 2, 0x001F);
	RectangleStruct const tile{5, 44, 12, 38};
	PCX::Instance.TileToSurface(&tile, &twin, middle, 0, 0);
	RectangleStruct const pictureRect{0, 0, 4, 12};
	RectangleStruct grip{5, 44, 14, 3};
	twin.CopyFromPart(&grip, top, &pictureRect, false, true);
	grip.Y = 79;
	twin.CopyFromPart(&grip, bottom, &pictureRect, false, true);
	RectangleStruct const upSource{0, 0, 14, 22};
	RectangleStruct const upPlace{5, 4, 14, 22};
	twin.CopyFromPart(&upPlace, picture, &upSource, false, true);
	OwnerDraw::DrawBlendedBevel(&twin, &upPlace, true, 2, 0x60, 0x60, 0x60, 0x60);
	OwnerDraw::Draw_Scroll_Arrow(&twin, &upPlace, true, false, false);
	RectangleStruct const downSource{0, 96, 14, 22};
	RectangleStruct const downPlace{5, 100, 14, 22};
	twin.CopyFromPart(&downPlace, picture, &downSource, false, true);
	OwnerDraw::DrawBlendedBevel(&twin, &downPlace, true, 2, 0x60, 0x60, 0x60, 0x60);
	OwnerDraw::Draw_Scroll_Arrow(&twin, &downPlace, false, false, false);
	Check(Same(screen, twin), "paint: the screen as the twin");
	// The top and bottom pictures copied through the middle one's height
	// as their width (quirk kept): 4 columns, the middle tile beside them.
	Check(PixelAt(screen, 5, 44) == 0x2222 && PixelAt(screen, 8, 46) == 0x2222 && PixelAt(screen, 9, 44) == 0x1111
			&& PixelAt(screen, 5, 79) == 0x3333 && PixelAt(screen, 9, 81) == 0x1111 && PixelAt(screen, 5, 60) == 0x1111,
		"paint: the grip pictures 4 columns wide");
	// Nothing away from the place and its border (DrawBeveledBorder's
	// rings reach past the rectangle's edges, as the twin's do).
	Check(PixelAt(screen, 0, 0) == 0x7BEF && PixelAt(screen, 30, 60) == 0x7BEF && PixelAt(screen, 5, 127) == 0x7BEF
			&& PixelAt(screen, 39, 129) == 0x7BEF,
		"paint: only the place and its border");

	// Pressed, the up arrow's bevel sunk; the picture kept.
	element->SetWord(0xF8, 1);
	Fill(screen, 0x7BEF);
	Send(bar, 0xF, 0, 0);
	Check(OwnerDraw::Dialogs.Find(bar)->CacheSurface == picture && OwnerDraw::CacheSurfaceCount == count + 1,
		"paint again: the picture kept");
	Fill(twin, 0x7BEF);
	twin.CopyFromPart(&place, &parentPicture, &behind, false, true);
	frame = place;
	OwnerDraw::DrawBeveledBorder(&twin, &frame, 2, 0x001F);
	PCX::Instance.TileToSurface(&tile, &twin, middle, 0, 0);
	grip.Y = 44;
	twin.CopyFromPart(&grip, top, &pictureRect, false, true);
	grip.Y = 79;
	twin.CopyFromPart(&grip, bottom, &pictureRect, false, true);
	twin.CopyFromPart(&upPlace, picture, &upSource, false, true);
	OwnerDraw::DrawBlendedBevel(&twin, &upPlace, false, 2, 0x60, 0x60, 0x60, 0x60);
	OwnerDraw::Draw_Scroll_Arrow(&twin, &upPlace, true, true, false);
	twin.CopyFromPart(&downPlace, picture, &downSource, false, true);
	OwnerDraw::DrawBlendedBevel(&twin, &downPlace, true, 2, 0x60, 0x60, 0x60, 0x60);
	OwnerDraw::Draw_Scroll_Arrow(&twin, &downPlace, false, false, false);
	Check(Same(screen, twin), "paint pressed: the screen as the twin");

	element = OwnerDraw::Dialogs.Find(bar);
	delete element->CacheSurface;
	element->CacheSurface = nullptr;
	OwnerDraw::Dialogs.Find(dialog)->CacheSurface = nullptr;
	OwnerDraw::CacheSurfaceCount = count;
	PCX::Entry out;
	PCX::Instance.Pictures.Remove(Wstring("sbgripm.pcx"), &out);
	PCX::Instance.Pictures.Remove(Wstring("sbgript.pcx"), &out);
	PCX::Instance.Pictures.Remove(Wstring("sbgripb.pcx"), &out);
	delete middle;
	delete top;
	delete bottom;
	DSurface::Alternate = savedAlternate;
	OwnerDraw::ControlInsetPx = savedInset;
	OwnerDraw::ScrollButtonBevelAlpha = savedBevel;
	OwnerDraw::DefaultBorderColor = savedBorder;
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
		std::printf("%d failures\n", W25wOd::Failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
