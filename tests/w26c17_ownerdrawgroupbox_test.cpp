// The owner-drawn group box's window procedure (0x61E700; wave 26,
// w26c17). Expected values by hand from the disassembly: the messages'
// answers and calls; for WM_PAINT the title's box and colour (the bounds
// and colour PrintTextFixedLength gives BitFont::Instance: 10 right of the
// display rectangle's corner, the rectangle's width and height) and the
// two rings, pixel by pixel by hand (the game's bevel colours 0xC5BEA7 and
// 0x807A68 on a 5-6-5 screen: light 0xA5F8, shadow 0x6BD0, their average
// 0xA29C87 as 0x84F4) and against a twin surface the verified XSurface
// DrawLine and SetPixel (slots 12 and 9) draw on in the executable's
// order. The element's font measures the title: a default glyph 6 wide
// and CharSpacing 1, so "Go" is 14 wide and the top line's gap ends 14 +
// 12 right of the corner.
// VERIFIES 0x61E700
#include "w25w_od_world.h"
#include "w15a_ownedfont.h"

#include "bitfont/bitfont.h"
#include "runtime/fixes.h"

#include <cstring>
#include <string>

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

std::intptr_t Send(void * box, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return OwnerDraw::GroupBoxButtonHandlerProc(box, message, wParam, lParam);
}

unsigned short const Background = 0x7BEF;
unsigned short const Light = 0xA5F8;
unsigned short const Shadow = 0x6BD0;
unsigned short const Average = 0x84F4;

// The executable's rings on the twin, the corner (left, top) and the
// far corner (right, bottom) of the display rectangle, the line's row
// `middle`, the top line broken from left + 8 to `restLeft` (none when
// `restLeft` is negative).
void DrawRingsTwin(Surface & twin, int left, int bottom, int right, int middle, int restLeft)
{
	unsigned const ring[2] = {Light, Shadow};
	for (int i = 0; i < 2; ++i) {
		int const row = middle + i;
		auto line = [&twin](int x1, int y1, int x2, int y2, unsigned color) {
			Point2D const start{x1, y1};
			Point2D const end{x2, y2};
			twin.DrawLine(&start, &end, color);
		};
		if (restLeft < 0) {
			line(left + i, row, right - i - 1, row, ring[i]);
		} else {
			line(left + i, row, left + 8, row, ring[i]);
			line(restLeft, row, right - i - 1, row, ring[i]);
		}
		line(left + i, row + 1, left + i, bottom - i - 1, ring[i]);
		line(left + i, bottom - i - 1, right - i - 1, bottom - i - 1, ring[1 - i]);
		line(right - i - 1, row, right - i - 1, bottom - i - 2, ring[1 - i]);
		Point2D const topRight{right - i - 1, row};
		twin.SetPixel(&topRight, Average);
		Point2D const bottomLeft{left + i, bottom - i - 1};
		twin.SetPixel(&bottomLeft, Average);
	}
}

// The world's CallWindowProc (it logs) answering 0x55.
std::intptr_t (*worldCall)(std::uintptr_t, void *, unsigned, std::uintptr_t, std::intptr_t) = nullptr;

void TestMessages()
{
	W25wOd::Reset();
	worldCall = Platform::CallWindowProcHandler;
	Platform::CallWindowProcHandler = [](std::uintptr_t procedure, void * window, unsigned message,
		std::uintptr_t wParam, std::intptr_t lParam) -> std::intptr_t {
		worldCall(procedure, window, message, wParam, lParam);
		return 0x55;
	};
	W19a::Add(nullptr, "#32770", 0, W19a::Box(0, 0, 200, 100));
	void * const dialog = W19a::Handle(0);
	W19a::Add(dialog, "Button", 0x7, W19a::Box(20, 10, 60, 30));
	void * const box = W19a::Handle(1);

	// Not in Dialogs: WM_PAINT 0 and nothing else (not even validated);
	// the other messages as for any window.
	Check(Send(box, 0xF, 0, 0) == 0 && W19a::Log.empty(), "paint, not in Dialogs: 0, nothing");
	Check(Send(box, 0x14, 0, 0) == 1 && Send(box, 0x85, 0, 0) == 0 && W19a::Log.empty(),
		"WM_ERASEBKGND 1, WM_NCPAINT 0");
	Check(Send(box, 0x200, 7, 0) == 0x55 && W19a::Since(0) == "call 0x0 w1 0x200 0x7\n", "no old procedure: 0 called");
	W19a::Log.clear();
	W25wOd::Enter(box, 0);
	OwnerDraw::DialogProcs.Insert(box, std::uintptr_t{0x4321});
	Check(Send(box, 0x14, 0, 0) == 1 && Send(box, 0x85, 0, 0) == 0 && W19a::Log.empty(),
		"in Dialogs: WM_ERASEBKGND 1, WM_NCPAINT 0");
	for (unsigned message : {0x1u, 0xEu, 0x10u, 0x13u, 0x15u, 0x84u, 0x86u, 0x201u, 0x497u}) {
		Check(Send(box, message, 3, 0) == 0x55, "the rest: the old procedure's answer");
	}
	Check(W19a::Since(0) == "call 0x4321 w1 0x1 0x3\ncall 0x4321 w1 0xE 0x3\ncall 0x4321 w1 0x10 0x3\n"
							"call 0x4321 w1 0x13 0x3\ncall 0x4321 w1 0x15 0x3\ncall 0x4321 w1 0x84 0x3\n"
							"call 0x4321 w1 0x86 0x3\ncall 0x4321 w1 0x201 0x3\ncall 0x4321 w1 0x497 0x3\n",
		"the rest: the old procedure");
	Platform::CallWindowProcHandler = worldCall;
	W25wOd::Uninstall();
}

void TestPaint()
{
	W25wOd::Reset();
	unsigned const savedText = OwnerDraw::PrimaryTextColor;
	unsigned const savedLight = OwnerDraw::BevelLightColor;
	unsigned const savedShadow = OwnerDraw::BevelShadowColor;
	bool const savedFocus = DSurface::IsFocused;
	BitFont * const savedInstance = BitFont::Instance;
	OwnerDraw::PrimaryTextColor = 0x00FFFFFF; // 0xFFFF
	OwnerDraw::BevelLightColor = 0xC5BEA7;
	OwnerDraw::BevelShadowColor = 0x807A68;
	DSurface::IsFocused = true; // PrintTextFixedLength prints only then

	// The title's font (BitFont::Instance, no glyphs: nothing drawn) and
	// the element's measuring font.
	static BitFont title;
	BitFont::Instance = &title;
	static BitFont measure;
	BitFont::InternalData const shape{6, 1, 9, 9, 0, 1, nullptr, nullptr, 0};
	W15aFont::Own(measure, shape, 0);
	unsigned char const glyph[1] = {6};
	W15aFont::Glyph(measure, glyph, 1);
	measure.CharSpacing = 1;
	measure.LineHeight = 9;

	BSurface screen(200, 100);
	BSurface twin(200, 100);
	Fill(screen, Background);
	Fill(twin, Background);
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Alternate = &screen;

	W19a::Add(nullptr, "#32770", 0, W19a::Box(0, 0, 200, 100));
	void * const dialog = W19a::Handle(0);
	W19a::Add(dialog, "Button", 0x7, W19a::Box(20, 10, 60, 30)); // display (20, 10) to (80, 40)
	void * const box = W19a::Handle(1);
	OwnerDrawDialogElement * const element = W25wOd::Enter(box, 0);
	element->Font = &measure;
	element->SetTextBuffer(u"Go");
	OwnerDraw::DialogProcs.Insert(box, std::uintptr_t{0x4321});

	// "Go": the title from (30, 10), 60 by 30, in white; the rings from
	// the middle row 10 + 9 / 2 = 14, the top broken from 28 to 20 + 14 +
	// 12 = 46; validated, 0, the old procedure not called.
	Check(Send(box, 0xF, 0, 0) == 0 && W19a::Since(0) == "validate w1 all\n", "paint: 0, validated");
	Check(title.Bounds.Left == 30 && title.Bounds.Top == 10 && title.Bounds.Right == 90 && title.Bounds.Bottom == 40
			&& title.Color == 0xFFFF,
		"paint: the title's box and colour");
	DrawRingsTwin(twin, 20, 40, 80, 14, 46);
	Check(Same(screen, twin), "paint: the screen as the twin");
	// By hand: ring 0 light top and left, shadow bottom and right; ring 1
	// the other way round; the corners where they meet the average.
	Check(PixelAt(screen, 20, 14) == Light && PixelAt(screen, 28, 14) == Light && PixelAt(screen, 29, 14) == Background
			&& PixelAt(screen, 45, 14) == Background && PixelAt(screen, 46, 14) == Light
			&& PixelAt(screen, 78, 14) == Light && PixelAt(screen, 79, 14) == Average && PixelAt(screen, 80, 14) == Background
			&& PixelAt(screen, 20, 13) == Background,
		"paint: ring 0's top, broken by the title");
	Check(PixelAt(screen, 20, 15) == Light && PixelAt(screen, 20, 38) == Light && PixelAt(screen, 20, 39) == Average
			&& PixelAt(screen, 21, 39) == Shadow && PixelAt(screen, 79, 39) == Shadow && PixelAt(screen, 79, 38) == Shadow
			&& PixelAt(screen, 79, 15) == Shadow && PixelAt(screen, 20, 40) == Background,
		"paint: ring 0's sides");
	Check(PixelAt(screen, 21, 15) == Shadow && PixelAt(screen, 28, 15) == Shadow && PixelAt(screen, 29, 15) == Background
			&& PixelAt(screen, 46, 15) == Shadow && PixelAt(screen, 77, 15) == Shadow && PixelAt(screen, 78, 15) == Average
			&& PixelAt(screen, 21, 16) == Shadow && PixelAt(screen, 21, 37) == Shadow && PixelAt(screen, 21, 38) == Average
			&& PixelAt(screen, 22, 38) == Light && PixelAt(screen, 78, 38) == Light && PixelAt(screen, 78, 37) == Light
			&& PixelAt(screen, 78, 16) == Light && PixelAt(screen, 22, 16) == Background,
		"paint: ring 1 the other way round");
	W19a::Log.clear();

	// No text: the empty string, the top line whole; the title printed
	// (nothing) all the same.
	element->SetTextBuffer(nullptr);
	title.Bounds = LTRBStruct{};
	Fill(screen, Background);
	Fill(twin, Background);
	Send(box, 0xF, 0, 0);
	DrawRingsTwin(twin, 20, 40, 80, 14, -1);
	Check(Same(screen, twin) && PixelAt(screen, 30, 14) == Light && PixelAt(screen, 30, 15) == Shadow,
		"no text: the top lines whole");
	Check(title.Bounds.Left == 30 && title.Bounds.Right == 90, "no text: the title printed all the same");

	// A title the element's font gives no width (no glyph at all): the
	// gap stays 0, the rest of the line from the corner.
	element->SetTextBuffer(u"Go");
	unsigned char * const savedGlyph = measure.DefaultGlyph;
	measure.DefaultGlyph = nullptr;
	Fill(screen, Background);
	Fill(twin, Background);
	Send(box, 0xF, 0, 0);
	DrawRingsTwin(twin, 20, 40, 80, 14, 20);
	Check(Same(screen, twin) && PixelAt(screen, 30, 14) == Light, "no width: no gap");
	measure.DefaultGlyph = savedGlyph;

	// A line 8 high: its middle 4 below the top; the rectangle elsewhere.
	measure.LineHeight = 8;
	W19a::Add(dialog, "Button", 0x7, W19a::Box(100, 30, 50, 20)); // (100, 30) to (150, 50)
	void * const other = W19a::Handle(2);
	OwnerDrawDialogElement * const second = W25wOd::Enter(other, 0);
	second->Font = &measure;
	second->SetTextBuffer(u"G");
	Fill(screen, Background);
	Fill(twin, Background);
	Check(Send(other, 0xF, 0, 0) == 0, "second box: 0");
	DrawRingsTwin(twin, 100, 50, 150, 34, 100 + 7 + 12);
	Check(Same(screen, twin) && PixelAt(screen, 100, 34) == Light && PixelAt(screen, 118, 34) == Background
			&& PixelAt(screen, 119, 34) == Light && PixelAt(screen, 149, 34) == Average,
		"second box: the middle 4 down, the gap to 7 + 12");
	Check(title.Bounds.Left == 110 && title.Bounds.Top == 30 && title.Bounds.Right == 160 && title.Bounds.Bottom == 50,
		"second box: the title's box");

	DSurface::Alternate = savedAlternate;
	W15aFont::Drop(measure);
	BitFont::Instance = savedInstance;
	DSurface::IsFocused = savedFocus;
	OwnerDraw::PrimaryTextColor = savedText;
	OwnerDraw::BevelLightColor = savedLight;
	OwnerDraw::BevelShadowColor = savedShadow;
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
	std::printf("ok\n");
	return 0;
}
