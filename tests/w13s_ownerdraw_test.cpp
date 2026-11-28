// The owner-drawn dialogs' painting (wave 13a, surface pass): the channel
// masks, the halving, blending and gradient fills on a 16-bit buffer
// surface, the tooltip's background, the fixed-length print (its bounds,
// colour and answer; the font has no glyphs, so the alignment reaches
// BitText::Print unobserved) and the bevelled border (its lines and corner
// pixels recorded).
// VERIFIES 0x61F190
// VERIFIES 0x72B050
// VERIFIES 0x72F4B0
// VERIFIES 0x778120
// VERIFIES 0x6219D0
// VERIFIES 0x621B80
// VERIFIES 0x6217E0
// VERIFIES 0x610B50
// VERIFIES 0x6211D0
// VERIFIES 0x6208F0
// VERIFIES 0x623340
// VERIFIES 0x6233A0
//
// Expected values by hand from the disassembly (5:6:5 shifts: red 11/3,
// green 5/2, blue 0/3; masks 0xF800, 0x07E0, 0x001F).
#include "bitfont/bitfont.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "ui/ownerdraw.h"

#include <cstdio>
#include <cstring>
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

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got 0x%llX, expected 0x%llX\n", what, got, expected);
		++failures;
	}
}

void SetShifts(int redLeft, int redRight, int greenLeft, int greenRight, int blueLeft, int blueRight)
{
	Drawing::RedShiftLeft = redLeft;
	Drawing::RedShiftRight = redRight;
	Drawing::GreenShiftLeft = greenLeft;
	Drawing::GreenShiftRight = greenRight;
	Drawing::BlueShiftLeft = blueLeft;
	Drawing::BlueShiftRight = blueRight;
}

unsigned short PixelAt(BSurface & surface, int x, int y)
{
	unsigned short value;
	std::memcpy(&value, static_cast<char *>(surface.Buffer.Block) + (y * surface.Width + x) * 2, 2);
	return value;
}

void Fill(BSurface & surface, unsigned short value)
{
	for (int y = 0; y < surface.Height; ++y) {
		for (int x = 0; x < surface.Width; ++x) {
			std::memcpy(static_cast<char *>(surface.Buffer.Block) + (y * surface.Width + x) * 2, &value, 2);
		}
	}
}

// A surface that records lines, pixels and copies.
struct Recorder : Surface
{
	Recorder() : Surface(0, 0) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool DrawLine(Point2D const * start, Point2D const * end, unsigned color) override
	{
		Lines.push_back(Line{*start, *end, color});
		return true;
	}
	bool SetPixel(Point2D const * point, unsigned color) override
	{
		Pixels.push_back(Line{*point, *point, color});
		return true;
	}
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect, bool unknown1,
		bool unknown2) override
	{
		To = *toRect;
		Source = source;
		From = *fromRect;
		Flags = (unknown1 ? 1 : 0) | (unknown2 ? 2 : 0);
		++Copies;
		return true;
	}
	struct Line
	{
		Point2D Start;
		Point2D End;
		unsigned Color;
	};
	std::vector<Line> Lines;
	std::vector<Line> Pixels;
	RectangleStruct To{0, 0, 0, 0};
	RectangleStruct From{0, 0, 0, 0};
	Surface * Source = nullptr;
	int Flags = 0;
	int Copies = 0;
};

bool Is(Recorder::Line const & line, int x0, int y0, int x1, int y1, unsigned color)
{
	return line.Start.X == x0 && line.Start.Y == y0 && line.End.X == x1 && line.End.Y == y1 && line.Color == color;
}

bool Same(RectangleStruct const & a, int x, int y, int w, int h)
{
	return a.X == x && a.Y == y && a.Width == w && a.Height == h;
}

void Masks()
{
	SetShifts(10, 3, 5, 3, 0, 3);
	InitUIColorShifts();
	CheckIs("555 red", OwnerDraw::ColorShiftRed, 0x7C00);
	CheckIs("555 green", OwnerDraw::ColorShiftGreen, 0x03E0);
	CheckIs("555 blue", OwnerDraw::ColorShiftBlue, 0x001F);
	// 0xFF << 12 kept in 16 bits.
	SetShifts(12, 0, 5, 2, 0, 3);
	InitUIColorShifts();
	CheckIs("cut to 16 bits", OwnerDraw::ColorShiftRed, 0xF000);
	SetShifts(11, 3, 5, 2, 0, 3);
	InitUIColorShifts();
	CheckIs("565 red", OwnerDraw::ColorShiftRed, 0xF800);
	CheckIs("565 green", OwnerDraw::ColorShiftGreen, 0x07E0);
	CheckIs("565 blue", OwnerDraw::ColorShiftBlue, 0x001F);
}

void Getters()
{
	ConvertClass * const a = reinterpret_cast<ConvertClass *>(16);
	ConvertClass * const b = reinterpret_cast<ConvertClass *>(32);
	OwnerDraw::CloseButtonConvert = a;
	OwnerDraw::SideButtonConvert = b;
	OwnerDraw::IMEResult = 77;
	Check("getters", OwnerDraw::GetCloseButtonConvert() == a && OwnerDraw::GetSideButtonConvert() == b
		&& OwnerDraw::GetIMEResult() == 77);
	OwnerDraw::CloseButtonConvert = nullptr;
	OwnerDraw::SideButtonConvert = nullptr;
}

void Dim()
{
	BSurface surface(8, 6);
	Fill(surface, 0xFFFF);
	RectangleStruct const rect{1, 1, 5, 4};
	OwnerDraw::DimBands(&rect, &surface, 2, 1);
	// White halved: 0x7FFF & 0x7BEF.
	bool ok = true;
	for (int y = 0; y < 6; ++y) {
		for (int x = 0; x < 8; ++x) {
			bool const left = x >= 1 && x <= 2 && y >= 1 && y <= 4;
			bool const top = y == 1 && x >= 3 && x <= 5;
			ok = ok && PixelAt(surface, x, y) == ((left || top) ? 0x7BEF : 0xFFFF);
		}
	}
	Check("dim bands", ok);
	Check("dim unlocked", surface.LockLevel == 0);
}

void Blend()
{
	BSurface surface(6, 4);
	Fill(surface, 0);
	RectangleStruct const rect{2, 2, 2, 1};
	OwnerDraw::BlendRect(&rect, &surface, 0xFFFF, 0x180);
	// White over black at 128: 0x7800 | 0x3E0 | 0xF.
	Check("blend rect", PixelAt(surface, 2, 2) == 0x7BEF && PixelAt(surface, 3, 2) == 0x7BEF
		&& PixelAt(surface, 1, 2) == 0 && PixelAt(surface, 4, 2) == 0 && PixelAt(surface, 2, 1) == 0);
	CheckIs("blend weights", OwnerDraw::BlendAlpha * 1000 + OwnerDraw::BlendInverse, 128127);
}

void Gradient()
{
	BSurface surface(6, 8);
	Fill(surface, 0);
	RectangleStruct rect{0, 0, 4, 8};
	OwnerDraw::BlendGradientRect(&rect, &surface, 0xFFFF, 0x10000);
	// Weights 63, 127, 191, 255 from the left on rows 0, 1, 6 and 7;
	// rows 2 to 5 plain.
	unsigned short const ramp[4] = {0x39E7, 0x7BEF, 0xBDF7, 0xF7DE};
	bool ok = true;
	for (int y = 0; y < 8; ++y) {
		bool const plain = y >= 2 && y <= 5;
		for (int x = 0; x < 4; ++x) {
			ok = ok && PixelAt(surface, x, y) == (plain ? 0xFFFF : ramp[x]);
		}
		ok = ok && PixelAt(surface, 4, y) == 0 && PixelAt(surface, 5, y) == 0;
	}
	Check("gradient", ok);
	CheckIs("gradient weights", OwnerDraw::BlendAlpha * 1000 + OwnerDraw::BlendInverse, 255000);

	// Half the width: two pixels a row.
	Fill(surface, 0);
	OwnerDraw::BlendGradientRect(&rect, &surface, 0xFFFF, 0x8000);
	Check("gradient half", PixelAt(surface, 0, 0) == 0x39E7 && PixelAt(surface, 1, 0) == 0x7BEF
		&& PixelAt(surface, 2, 0) == 0 && PixelAt(surface, 1, 3) == 0xFFFF && PixelAt(surface, 2, 3) == 0);

	// Under four rows every row is plain.
	Fill(surface, 0);
	RectangleStruct const low{0, 0, 4, 3};
	OwnerDraw::BlendGradientRect(const_cast<RectangleStruct *>(&low), &surface, 0x1234, 0x10000);
	Check("gradient low", PixelAt(surface, 0, 0) == 0x1234 && PixelAt(surface, 3, 2) == 0x1234
		&& PixelAt(surface, 0, 3) == 0);

	// A negative share draws nothing (not even a lock); a share of 0 is
	// one pixel.
	Fill(surface, 0);
	OwnerDraw::BlendGradientRect(&rect, &surface, 0xFFFF, -0x10000);
	Check("gradient negative", PixelAt(surface, 0, 3) == 0 && surface.LockLevel == 0);
	OwnerDraw::BlendGradientRect(&rect, &surface, 0xFFFF, 0);
	Check("gradient zero", PixelAt(surface, 0, 3) == 0xFFFF && PixelAt(surface, 1, 3) == 0
		&& PixelAt(surface, 0, 0) == 0x39E7);

	if constexpr (Fixes::Enabled) {
		// A zero width: stopped at the first blended pixel (FIX
		// BlendGradientZeroWidth: the executable divides by zero).
		Fill(surface, 0);
		RectangleStruct zero{0, 0, 0, 8};
		OwnerDraw::BlendGradientRect(&zero, &surface, 0xFFFF, 0x10000);
		Check("gradient zero width", PixelAt(surface, 0, 0) == 0 && surface.LockLevel == 0);
	}
}

void Tooltip()
{
	Surface * const savedPrimary = DSurface::Primary;
	Recorder primary;
	DSurface::Primary = &primary;
	Recorder backing;
	OwnerDraw::TooltipBlitStateStruct & state = OwnerDraw::TooltipBlitState;
	state.Rect = RectangleStruct{5, 6, 70, 20};
	state.Active = 0;
	state.BackgroundRestored = 0;
	state.BackingSurface = &backing;
	Check("tooltip inactive", !OwnerDraw::RestoreTooltipBackground() && primary.Copies == 0);
	state.Active = 1;
	state.BackgroundRestored = 1;
	Check("tooltip restored", !OwnerDraw::RestoreTooltipBackground() && primary.Copies == 0);
	state.BackgroundRestored = 0;
	state.BackingSurface = nullptr;
	Check("tooltip no background", !OwnerDraw::RestoreTooltipBackground() && primary.Copies == 0);
	state.BackingSurface = &backing;
	Check("tooltip restore", OwnerDraw::RestoreTooltipBackground() && primary.Copies == 1
		&& Same(primary.To, 5, 6, 70, 20) && Same(primary.From, 0, 0, 70, 20) && primary.Source == &backing
		&& primary.Flags == 2 && state.BackgroundRestored == 1);
	state = OwnerDraw::TooltipBlitStateStruct{};
	DSurface::Primary = savedPrimary;
}

void Print()
{
	BitFont font;
	BSurface surface(100, 100);
	RectangleStruct rect{10, 20, 30, 15};
	bool const savedFocus = DSurface::IsFocused;
	DSurface::IsFocused = false;
	CheckIs("print unfocused", OwnerDraw::PrintTextFixedLength(0x00FF00, &font, &rect, u"", 0, 1, 1, &surface, 0), 0);
	Check("print unfocused untouched", font.Color == 0 && !font.field_41);
	DSurface::IsFocused = true;
	// The COLORREF's green as a pixel: 0x7E0; the bounds one past the
	// right and bottom edges.
	CheckIs("print width", OwnerDraw::PrintTextFixedLength(0x00FF00, &font, &rect, u"", 3, 1, 1, &surface, 2), 0);
	CheckIs("print color", font.Color, 0x07E0);
	Check("print field 41", font.field_41);
	Check("print bounds", font.Bounds.Left == 10 && font.Bounds.Top == 20 && font.Bounds.Right == 40
		&& font.Bounds.Bottom == 35);
	Check("print unlocked", surface.LockLevel == 0);
	// A null surface prints on DSurface::Alternate; a null font is
	// BitFont::Instance.
	Surface * const savedAlternate = DSurface::Alternate;
	BitFont * const savedFont = BitFont::Instance;
	BSurface alternate(50, 50);
	DSurface::Alternate = &alternate;
	BitFont instance;
	BitFont::Instance = &instance;
	OwnerDraw::PrintTextFixedLength(0x0000FF, nullptr, &rect, u"", 0, 0, 0, nullptr, 0);
	CheckIs("print instance color", instance.Color, 0xF800);
	// Clipped to the alternate surface's 50 x 50 by the font's lock.
	Check("print alternate", instance.Bounds.Right == 40 && instance.Bounds.Bottom == 35);
	// No font at all: nothing (FIX PrintTextFixedNoFont: the executable
	// calls through null).
	BitFont::Instance = nullptr;
	if constexpr (Fixes::Enabled) {
		CheckIs("print no font", OwnerDraw::PrintTextFixedLength(0, nullptr, &rect, u"", 0, 0, 0, nullptr, 0), 0);
	}
	BitFont::Instance = savedFont;
	DSurface::Alternate = savedAlternate;
	DSurface::IsFocused = savedFocus;
}

void Border()
{
	unsigned const saved[3] = {OwnerDraw::DefaultBorderColor, OwnerDraw::BevelLightColor, OwnerDraw::BevelShadowColor};
	RectangleStruct rect{10, 20, 5, 4};
	{
		Recorder surface;
		OwnerDraw::DrawBeveledBorder(&surface, &rect, 1, 0x1234);
		Check("border one", surface.Lines.size() == 4 && surface.Pixels.empty());
		if (surface.Lines.size() == 4) {
			Check("border one lines", Is(surface.Lines[0], 9, 19, 14, 19, 0x1234) && Is(surface.Lines[1], 9, 20, 9, 24, 0x1234)
				&& Is(surface.Lines[2], 9, 24, 15, 24, 0x1234) && Is(surface.Lines[3], 15, 19, 15, 23, 0x1234));
		}
	}
	{
		// Bevelled: light blue, shadow red; the corners their average
		// (0x7F007F: 0x780F).
		OwnerDraw::BevelLightColor = 0x00FF0000;
		OwnerDraw::BevelShadowColor = 0x000000FF;
		Recorder surface;
		OwnerDraw::DrawBeveledBorder(&surface, &rect, 2, 0x1234);
		Check("border two", surface.Lines.size() == 8 && surface.Pixels.size() == 4);
		if (surface.Lines.size() == 8 && surface.Pixels.size() == 4) {
			Check("border outer", Is(surface.Lines[0], 8, 18, 15, 18, 0x1F) && Is(surface.Lines[1], 8, 19, 8, 25, 0x1F)
				&& Is(surface.Lines[2], 8, 25, 16, 25, 0xF800) && Is(surface.Lines[3], 16, 18, 16, 24, 0xF800));
			Check("border outer corners", Is(surface.Pixels[0], 16, 18, 16, 18, 0x780F)
				&& Is(surface.Pixels[1], 8, 25, 8, 25, 0x780F));
			Check("border inner", Is(surface.Lines[4], 9, 19, 14, 19, 0xF800) && Is(surface.Lines[5], 9, 20, 9, 24, 0xF800)
				&& Is(surface.Lines[6], 9, 24, 15, 24, 0x1F) && Is(surface.Lines[7], 15, 19, 15, 23, 0x1F));
			Check("border inner corners", Is(surface.Pixels[2], 15, 19, 15, 19, 0x780F)
				&& Is(surface.Pixels[3], 9, 24, 9, 24, 0x780F));
		}
		// A light colour of "none" stays -1.
		OwnerDraw::BevelLightColor = 0xFFFFFFFFu;
		Recorder none;
		OwnerDraw::DrawBeveledBorder(&none, &rect, 2, 0);
		Check("border none", none.Lines.size() == 8 && none.Lines[0].Color == 0xFFFFFFFFu);
	}
	{
		// -1 takes the default border colour (green: 0x7E0) unless that
		// is -1 too.
		OwnerDraw::DefaultBorderColor = 0x0000FF00;
		Recorder surface;
		OwnerDraw::DrawBeveledBorder(&surface, &rect, 3, -1);
		Check("border default", surface.Lines.size() == 12 && surface.Lines[0].Color == 0x7E0
			&& Is(surface.Lines[8], 9, 19, 14, 19, 0x7E0));
		OwnerDraw::DefaultBorderColor = 0xFFFFFFFFu;
		Recorder minus;
		OwnerDraw::DrawBeveledBorder(&minus, &rect, 1, -1);
		Check("border minus", minus.Lines.size() == 4 && minus.Lines[0].Color == 0xFFFFFFFFu);
		Recorder zero;
		OwnerDraw::DrawBeveledBorder(&zero, &rect, 0, 5);
		Check("border zero", zero.Lines.empty());
	}
	OwnerDraw::DefaultBorderColor = saved[0];
	OwnerDraw::BevelLightColor = saved[1];
	OwnerDraw::BevelShadowColor = saved[2];
}

void Element()
{
	BitFont * const savedFont = BitFont::Instance;
	BitFont font;
	BitFont::Instance = &font;
	OwnerDrawDialogElement * const element = new OwnerDrawDialogElement();
	Check("element fields", element->ControlType == 0xB && element->Font == &font && element->NewEditText != nullptr
		&& element->NewEditText->PeekBuffer()[0] == 0 && element->NewEditCaretIndex == 0
		&& element->StaticLoopMovie == 0 && element->StaticSoundIndex == -1 && element->TextBuffer == nullptr
		&& element->List == nullptr && element->DialogID == 0 && element->Unknown_094[0x16B] == 0);
	// The destructor frees the text buffer and every node.
	element->TextBuffer = static_cast<WideChar *>(::operator new(16));
	for (int i = 0; i < 3; ++i) {
		auto * const node = static_cast<OwnerDrawDialogElement::ListNode *>(::operator new(16));
		node->Next = element->List;
		element->List = node;
	}
	delete element;
	BitFont::Instance = savedFont;
}

} // namespace

int main()
{
	int const saved[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Masks();
	Getters();
	Dim();
	Blend();
	Gradient();
	Tooltip();
	Print();
	Border();
	Element();
	SetShifts(saved[0], saved[1], saved[2], saved[3], saved[4], saved[5]);
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w13s_ownerdraw_test: all passed\n");
	return 0;
}
