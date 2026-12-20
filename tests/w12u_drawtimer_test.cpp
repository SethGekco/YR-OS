// A countdown is drawn in the corner of the view (wave 12b, upper range).
// VERIFIES 0x6D4B50
//
// Expected values by hand from the disassembly. The font is a made-up one:
// every character drawn is one pixel wide with no spacing (a text's width
// is its length); letters, digits, ':' and '%' put one pixel in the top
// row, a space none. The pixel format is 5-6-5: the scheme of hue,
// saturation and value 0, 0, 255 is white (0xFFFF), the blinking one
// 0, 255, 255 red (0xF800). The view is 96 by 24 pixels; a line is the
// font's height 4 + 2 high.
#include "bitfont/bitfont.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "library/delta6.h"
#include "runtime/vectorclass.h"
#include "tactical/tacticalclass.h"
#include "w15a_ownedfont.h"

#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

using Word = unsigned short;

class Canvas : public Surface
{
public:
	static constexpr int W = 96;
	static constexpr int H = 24;
	Canvas() : Surface(W, H) { Clear(); }
	void Clear()
	{
		for (Word & pixel : Pixels) {
			pixel = 0;
		}
		Fills.clear();
	}
	void * Lock(int, int) override { return Pixels; }
	bool Unlock() override { return true; }
	int GetPitch() const override { return W * 2; }
	int GetWidth() const override { return W; }
	int GetHeight() const override { return H; }
	bool FillRect(RectangleStruct const & rect, unsigned) override
	{
		Fills.push_back(rect);
		return true;
	}
	Word At(int x, int y) const { return Pixels[y * W + x]; }
	int Count() const
	{
		int n = 0;
		for (Word pixel : Pixels) {
			n += pixel != 0;
		}
		return n;
	}
	// The pixels of row `y` from `from` to `to` (inclusive) are all `colour`.
	bool Row(int y, int from, int to, Word colour) const
	{
		for (int x = from; x <= to; ++x) {
			if (At(x, y) != colour) {
				return false;
			}
		}
		return true;
	}
	Word Pixels[W * H];
	std::vector<RectangleStruct> Fills;
};

bool Box(RectangleStruct const & box, int x, int y, int width, int height)
{
	return box.X == x && box.Y == y && box.Width == width && box.Height == height;
}

constexpr Word White = 0xFFFF;
constexpr Word Red = 0xF800;

std::vector<unsigned short> symbols(0x10000, 0);
unsigned char bitmaps[2 * 2] = {
	1, 0x80, // ink
	1, 0x00, // space
};
BitFont::InternalData data{};
BitFont font;
Canvas canvas;

alignas(ColorScheme) unsigned char whiteStorage[sizeof(ColorScheme)];
alignas(ColorScheme) unsigned char redStorage[sizeof(ColorScheme)];
ColorScheme * const white = reinterpret_cast<ColorScheme *>(whiteStorage);
ColorScheme * const red = reinterpret_cast<ColorScheme *>(redStorage);

unsigned long long clockNow = 0;
unsigned long long Clock()
{
	// Each reading 10 later: the timer is set from the second one.
	unsigned long long const now = clockNow;
	clockNow += 10;
	return now;
}

void Setup()
{
	data.SymbolDataSize = 2;
	data.FontHeight = 1;
	data.SymbolTable = symbols.data();
	data.Bitmaps = bitmaps;
	for (WideChar c = u'0'; c <= u'9'; ++c) {
		symbols[c] = 1;
	}
	for (WideChar c : {u':', u'%', u'A', u'B', u'C'}) {
		symbols[c] = 1;
	}
	symbols[u' '] = 2;
	// Data of its own: the destructor frees it.
	W15aFont::Own(font, data, sizeof bitmaps);
	font.GlyphRowBytes = 1;
	font.LineHeight = 4;
	font.TabWidth = 8;
	font.CharSpacing = 0;
	BitFont::Instance = &font;

	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	white->BaseColor = ColorStruct{0, 0, 255};
	red->BaseColor = ColorStruct{0, 255, 255};

	DSurface::ViewBounds = RectangleStruct{7, 9, Canvas::W, Canvas::H}; // the corner is not read
	DSurface::Composite = &canvas;
	Game::AudioGetTimeCallback = &Clock;
}

void TestHours()
{
	canvas.Clear();
	// 1:02:05 on the bottom line: the top at 24 - 6 = 18. The time (7
	// wide) ends at 96 - 3 = 93; the label "AB  " (4 wide) ends where the
	// time starts.
	TacticalClass::DrawTimer(0, white, 3725, u"AB", nullptr, nullptr);
	Check("hours: the time from 86 to 92", canvas.Row(18, 86, 92, White) && canvas.At(85, 18) == 0
		&& canvas.At(93, 18) == 0);
	Check("hours: the label at 82 and 83, its spaces blank", canvas.Row(18, 82, 83, White) && canvas.At(84, 18) == 0
		&& canvas.At(81, 18) == 0);
	Check("hours: nothing else drawn", canvas.Count() == 9);
	Check("hours: the backgrounds, label first", canvas.Fills.size() == 2 && Box(canvas.Fills[0], 81, 17, 6, 6)
		&& Box(canvas.Fills[1], 85, 17, 9, 6));
	Check("the font's colour left at the time's", font.Color == White);
}

void TestMinutes()
{
	canvas.Clear();
	// 02:05 on the second line up: the top at 24 - 12 = 12.
	TacticalClass::DrawTimer(1, white, 125, u"ABC", nullptr, nullptr);
	Check("minutes: the time 02:05 from 88 to 92", canvas.Row(12, 88, 92, White) && canvas.At(87, 12) == 0);
	Check("minutes: the label from 83 to 85", canvas.Row(12, 83, 85, White) && canvas.At(86, 12) == 0
		&& canvas.At(82, 12) == 0);
	Check("minutes: nothing else drawn", canvas.Count() == 8 && canvas.Fills.size() == 2
		&& Box(canvas.Fills[0], 82, 11, 7, 6) && Box(canvas.Fills[1], 87, 11, 7, 6));

	// Under a minute: still mm:ss. Line 3: the top at 24 - 24 = 0.
	canvas.Clear();
	TacticalClass::DrawTimer(3, white, 59, u"A", nullptr, nullptr);
	Check("seconds: 00:59 at the top", canvas.Row(0, 88, 92, White) && canvas.Row(0, 85, 85, White)
		&& canvas.Count() == 6 && Box(canvas.Fills[1], 87, -1, 7, 6));
}

void TestLabelIsAFormat()
{
	// The label is formatted twice: "A%%" becomes "A%  " when printed.
	canvas.Clear();
	TacticalClass::DrawTimer(0, white, 7, u"A%%", nullptr, nullptr);
	Check("format: the label 4 wide, '%' once", canvas.Row(18, 84, 85, White) && canvas.At(86, 18) == 0
		&& canvas.At(83, 18) == 0 && canvas.Count() == 7);
}

void TestBlink()
{
	ColorScheme::Array.Clear();
	for (int i = 0; i < 5; ++i) {
		ColorScheme::Array.AddItem(white);
	}
	ColorScheme::Array.AddItem(red); // the sixth

	unsigned long long timer = 500;
	bool state = false;
	clockNow = 700;
	canvas.Clear();
	TacticalClass::DrawTimer(0, white, 0, u"A", &timer, &state);
	Check("blink: the timer reached, set from the second reading", timer == 1710 && state);
	Check("blink: the time in the sixth scheme, the label not", canvas.Row(18, 88, 92, Red)
		&& canvas.At(87, 18) == 0 && canvas.At(85, 18) == White);
	Check("blink: the font's colour left red", font.Color == Red);

	clockNow = 800;
	canvas.Clear();
	TacticalClass::DrawTimer(0, white, 0, u"A", &timer, &state);
	Check("blink: not reached, still on", timer == 1710 && state && canvas.Row(18, 88, 92, Red));

	clockNow = 1710; // equal is reached
	canvas.Clear();
	TacticalClass::DrawTimer(0, white, 0, u"A", &timer, &state);
	Check("blink: reached again, off", timer == 2720 && !state && canvas.Row(18, 88, 92, White));

	// Not at 0, or without the timer or the state: no blinking.
	state = true;
	clockNow = 5000;
	canvas.Clear();
	TacticalClass::DrawTimer(0, white, 1, u"A", &timer, &state);
	Check("blink: not at 0, the scheme", timer == 2720 && state && canvas.Row(18, 88, 92, White));
	canvas.Clear();
	TacticalClass::DrawTimer(0, white, 0, u"A", nullptr, &state);
	Check("blink: no timer, the scheme", state && canvas.Row(18, 88, 92, White));
	bool * const noState = nullptr;
	canvas.Clear();
	TacticalClass::DrawTimer(0, white, 0, u"A", &timer, noState);
	Check("blink: no state, the timer kept", timer == 2720 && canvas.Row(18, 88, 92, White));

	// Deliberate: a list shorter than six keeps the scheme.
	ColorScheme::Array.Clear();
	ColorScheme::Array.AddItem(red);
	clockNow = 9000;
	state = true;
	canvas.Clear();
	TacticalClass::DrawTimer(0, white, 0, u"A", &timer, &state);
	Check("blink: a short list, flipped off and the scheme", !state && timer == 10010
		&& canvas.Row(18, 88, 92, White));
	state = false;
	timer = 0;
	canvas.Clear();
	TacticalClass::DrawTimer(0, white, 0, u"A", &timer, &state);
	Check("blink: a short list, on but the scheme", state && canvas.Row(18, 88, 92, White));
	ColorScheme::Array.Clear();
}

// LIBRARY Delta6 SuperWeaponTimer.Percentage=, ShowTimer.Percentage=
// (Phobos 0.5): the handed percentage in place of the time, the label
// right of it as before.
void TestPercent()
{
	canvas.Clear();
	Library::Delta6::Set_Timer_Percent(42);
	TacticalClass::DrawTimer(0, white, 59, u"A", nullptr, nullptr);
	Check("percent: 42% from 90 to 92", canvas.Row(18, 90, 92, White) && canvas.At(89, 18) == 0);
	Check("percent: the label at 87", canvas.At(87, 18) == White && canvas.At(86, 18) == 0 && canvas.Count() == 4);
	canvas.Clear();
	Library::Delta6::Set_Timer_Percent(100);
	TacticalClass::DrawTimer(0, white, 0, u"A", nullptr, nullptr);
	Check("percent: 100% from 89 to 92", canvas.Row(18, 89, 92, White) && canvas.At(88, 18) == 0);
	Library::Delta6::Set_Timer_Percent(-1);
	canvas.Clear();
	TacticalClass::DrawTimer(0, white, 59, u"A", nullptr, nullptr);
	Check("percent: -1 is the time again", canvas.Row(18, 88, 92, White));
}

void TestMissing()
{
	// No surface: nothing drawn, the blink still kept.
	ColorScheme::Array.Clear();
	DSurface::Composite = nullptr;
	unsigned long long timer = 0;
	bool state = false;
	clockNow = 100;
	canvas.Clear();
	TacticalClass::DrawTimer(0, white, 0, u"A", &timer, &state);
	Check("no surface: nothing drawn, the blink kept", canvas.Count() == 0 && canvas.Fills.empty() && state
		&& timer == 1110);
	DSurface::Composite = &canvas;

	// Deliberate: no font, nothing at all.
	BitFont::Instance = nullptr;
	state = false;
	timer = 0;
	TacticalClass::DrawTimer(0, white, 0, u"A", &timer, &state);
	Check("no font: nothing at all", canvas.Count() == 0 && canvas.Fills.empty() && !state && timer == 0);
	BitFont::Instance = &font;
}

} // namespace

int main()
{
	Setup();
	TestHours();
	TestMinutes();
	TestLabelIsAFormat();
	TestBlink();
	TestPercent();
	TestMissing();
	DSurface::Composite = nullptr;
	BitFont::Instance = nullptr;
	Game::AudioGetTimeCallback = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
