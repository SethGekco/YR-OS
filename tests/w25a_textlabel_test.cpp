// TextLabelClass's drawing slot and its destructor (wave 25a): the label
// drawn through the real OwnerDraw::DrawEditText, BitFont and colour
// schemes on a 16-bit canvas that is DSurface::Temp; nothing drawn when
// skipped, not due, without schemes or with a null scheme, or when the box
// cut at the surface's right edge keeps no width (or the font no height);
// the scheme index outside 1 .. count - 1 read as 0; the animation's
// position and time; the focus passed on (the caret). The destructor is
// checked through heap labels deleted through the base (out of their
// list, the focus gone). Expected values by hand from the disassembly:
// the font is made up (as in tests/w23d_ownerdraw_test.cpp), one row high,
// 'A' 3 wide and 'B' 2 wide, one pixel between glyphs; the schemes' base
// colours are hue/saturation/value (0, 255, 255), red (255, 0, 0), and
// (170, 255, 255), blue (0, 0, 255), by HsvColor::ToRgb's sextants.
// VERIFIES 0x72A4A0
// VERIFIES 0x72A670
#include "ui/textlabelclass.h"

#include "bitfont/bitfont.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "platform/time.h"
#include "rules/rulesclass.h"
#include "ui/ownerdraw.h"
#include "w15a_ownedfont.h"

#include <cstdio>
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

using Word = unsigned short;

class Canvas : public Surface
{
public:
	static constexpr int W = 48;
	static constexpr int H = 8;
	Canvas() : Surface(W, H) { Clear(); }
	void Clear()
	{
		for (Word & pixel : Pixels) {
			pixel = 0;
		}
		Fills.clear();
	}
	void * Lock(int x, int y) override { return &Pixels[y * W + x]; }
	bool Unlock() override { return true; }
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		Fills.push_back(rect);
		FillColor = color;
		return true;
	}
	int GetPitch() const override { return W * 2; }
	int GetWidth() const override { return W; }
	int GetHeight() const override { return H; }
	int GetBytesPerPixel() const override { return 2; }
	Word At(int x, int y) const { return Pixels[y * W + x]; }
	std::string Row(int y) const
	{
		std::string row;
		for (int x = 0; x < W; ++x) {
			row += At(x, y) != 0 ? '#' : '.';
		}
		row.erase(row.find_last_not_of('.') + 1);
		return row;
	}
	Word Pixels[W * H];
	std::vector<RectangleStruct> Fills;
	unsigned FillColor = 0xDEAD;
};

std::vector<unsigned short> symbols(0x10000, 0);
unsigned char bitmaps[2 * 2] = {
	3, 0xE0, // 1 'A'
	2, 0xC0, // 2 'B'
};

void Make_Font(BitFont & font)
{
	BitFont::InternalData data{};
	data.SymbolDataSize = 2;
	data.FontHeight = 1;
	data.SymbolTable = symbols.data();
	data.Bitmaps = bitmaps;
	symbols[u'A'] = 1;
	symbols[u'B'] = 2;
	W15aFont::Own(font, data, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.GlyphRowBytes = 1;
	font.LineHeight = 2;
	font.TabWidth = 4;
	font.CharSpacing = 1;
}

constexpr Word RedPixel = 0xF800;  // 0x0000FF (R in the low byte) in 5:6:5
constexpr Word BluePixel = 0x001F; // 0xFF0000
// 0xFFFF blended over 0 at 0xFF out of 255 (tests/w23d_ownerdraw_test.cpp).
constexpr Word CaretPixel = 0xF7DE;

bool Same(RectangleStruct const & rect, int x, int y, int w, int h)
{
	return rect.X == x && rect.Y == y && rect.Width == w && rect.Height == h;
}

unsigned Now = 0;

unsigned Clock()
{
	return Now;
}

WideChar Text[] = u"AB";

void TestDraw()
{
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	InitUIColorShifts();
	DSurface::IsFocused = true;
	OwnerDraw::CaretColor = 0xFFFF;

	Canvas canvas;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &canvas;
	BitFont font;
	Make_Font(font);
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = &font;
	int const width = font.GetTextWidth(u"AB", 0);

	TextLabelClass label(Text, 2, 1, 1, 0);
	label.PixWidth = 30;

	// No schemes: GadgetClass::Draw first (the flag cleared), then false.
	label.NeedsRedraw = true;
	Check("no schemes: false", !label.Draw(false));
	Check("no schemes: asked GadgetClass first", !label.NeedsRedraw && canvas.Fills.empty());

	ColorScheme * const red = new ColorScheme();
	red->BaseColor = ColorStruct{0, 255, 255};
	ColorScheme * const blue = new ColorScheme();
	blue->BaseColor = ColorStruct{170, 255, 255};

	// Skipped: nothing asked.
	label.SkipDraw = true;
	label.NeedsRedraw = true;
	Check("skipped: false", !label.Draw(true));
	Check("skipped: the redraw flag kept", label.NeedsRedraw && canvas.Fills.empty());
	label.SkipDraw = false;

	// Not forced and not due: false.
	label.NeedsRedraw = false;
	Check("not due: false", !label.Draw(false));
	Check("not due: nothing drawn", canvas.Fills.empty() && canvas.Row(1).empty());

	// Drawn: the scheme 1, the box (2, 1) 30 wide and the font's line
	// high, its background one pixel out (the text's width plus 5).
	Check("drawn: true", label.Draw(true));
	Check("drawn: the text in scheme 1's colour", canvas.Row(1) == "..###.##" && canvas.At(2, 1) == BluePixel
		&& canvas.At(7, 1) == BluePixel);
	Check("drawn: the background", canvas.Fills.size() == 1 && Same(canvas.Fills[0], 1, 0, width + 5, 4)
		&& canvas.FillColor == 0);
	Check("drawn: no caret, the scroll kept", canvas.At(9, 1) == 0 && label.anim_dword3C == 0);

	// The scheme index: 0, below it or past the last: scheme 0.
	for (int index : {0, -3, 2, 50}) {
		canvas.Clear();
		label.ColorSchemeIndex = index;
		label.Draw(true);
		Check("an index outside 1 .. count - 1: scheme 0", canvas.Row(1) == "..###.##" && canvas.At(2, 1) == RedPixel);
	}
	// A null scheme there: false.
	ColorScheme::Array.Items[0] = nullptr;
	canvas.Clear();
	Check("a null scheme: false", !label.Draw(true) && canvas.Fills.empty());
	ColorScheme::Array.Items[0] = red;
	label.ColorSchemeIndex = 1;

	// The right edge: cut there (drawn while width is left), nothing drawn
	// when none is left; the height checked only then.
	canvas.Clear();
	label.X = 30;
	label.PixWidth = 20;
	Check("cut at the edge: true", label.Draw(true) && canvas.Fills.size() == 1
		&& Same(canvas.Fills[0], 29, 0, width + 5, 4) && label.anim_dword3C == 0);
	canvas.Clear();
	label.X = 48;
	label.PixWidth = 10;
	Check("cut to no width: false", !label.Draw(true) && canvas.Fills.empty());
	label.X = 30;
	label.PixWidth = 20;
	font.LineHeight = 0;
	Check("cut, no font height: false", !label.Draw(true) && canvas.Fills.empty());
	label.X = 2;
	label.PixWidth = 30;
	Check("not cut, no font height: drawn", label.Draw(true) && canvas.Fills.size() == 1
		&& Same(canvas.Fills[0], 1, 0, width + 5, 2));
	font.LineHeight = 2;

	// PixWidth below 0: the surface's width, then cut by the label's X.
	canvas.Clear();
	label.X = 0;
	label.PixWidth = -1;
	Check("the surface's width: drawn", label.Draw(true) && Same(canvas.Fills[0], -1, 0, width + 5, 4));
	canvas.Clear();
	label.X = 50;
	Check("the surface's width past the edge: false", !label.Draw(true) && canvas.Fills.empty());
	label.X = 2;
	label.PixWidth = 30;

	// The focus: the caret after the text (x 9), on the one row the box
	// has above two from its bottom.
	canvas.Clear();
	label.SetFocus();
	Check("focused: drawn", label.Draw(true));
	Check("focused: the caret", canvas.At(2 + width, 1) == CaretPixel && canvas.At(3 + width, 1) == CaretPixel
		&& canvas.Row(2).empty());
	label.KillFocus();

	// The animation: 1 at the start, then on by the milliseconds over 16;
	// the time taken whenever the position changes. The rules' typing
	// sound plays while the position is within the text (no sound here:
	// voices are off).
	RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	TimeGetTimeHandler = Clock;
	label.Animate = true;
	Now = 5000;
	label.Draw(true);
	Check("animation: 1, the time taken", label.AnimPos == 1 && label.AnimTiming == 5000);
	Now = 5040;
	label.Draw(true);
	Check("animation: 40 ms on, 1 + 2", label.AnimPos == 3 && label.AnimTiming == 5040);
	Now = 5055;
	label.Draw(true);
	Check("animation: 15 ms, unchanged, the time kept", label.AnimPos == 3 && label.AnimTiming == 5040);
	Now = 5039; // the clock behind: the unsigned difference over 16
	label.Draw(true);
	Check("animation: the clock behind, a wrapped step", label.AnimPos == static_cast<int>(0xFFFFFFFFu / 16 + 3)
		&& label.AnimTiming == 5039);
	TimeGetTimeHandler = nullptr;
	RulesClass::Instance = savedRules;
	label.Animate = false;

	delete blue;
	delete red;
	BitFont::Instance = savedFont;
	DSurface::Temp = savedTemp;
}

// The destructor: GadgetClass's (the gadget leaves its list) and the block
// freed, through the base's slot 0.
void TestDestructor()
{
	TextLabelClass * const first = new TextLabelClass(Text, 0, 0, 0, 0);
	TextLabelClass * const second = new TextLabelClass(Text, 0, 0, 0, 0);
	second->AddTail(*first);
	Check("listed", first->GetNext() == second && second->GetPrev() == first);
	GadgetClass * const asGadget = second;
	delete asGadget;
	Check("deleted through the base: out of the list", first->GetNext() == nullptr);
	first->SetFocus();
	delete first;
	Check("deleted focused: the focus gone", GadgetClass::Focused == nullptr);
}

} // namespace

int main()
{
	TestDraw();
	TestDestructor();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
