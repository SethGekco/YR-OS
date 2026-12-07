// The gauges (wave 13a, surface pass): GaugeClass and TriColorGaugeClass,
// their limits, the pixel and value conversions under the game's x87
// rounding, the thumb, the drawing (seen as the boxes Draw_Box draws,
// converted in wave 13b and pinned in w13l_drawbox_test, read back from
// their edges on DSurface::Temp, and the other rectangles filled there)
// and the mouse handling.
// VERIFIES 0x4E2500
// VERIFIES 0x4E30D0
// VERIFIES 0x4E2580
// VERIFIES 0x4E25A0
// VERIFIES 0x4E30A0
// VERIFIES 0x4E30B0
// VERIFIES 0x4E30C0
// VERIFIES 0x4E25D0
// VERIFIES 0x4E2650
// VERIFIES 0x4E29A0
// VERIFIES 0x4E2690
// VERIFIES 0x4E2830
// VERIFIES 0x4E2A50
// VERIFIES 0x4E30F0
// VERIFIES 0x4E2AF0
// VERIFIES 0x4E2B20
// VERIFIES 0x4E2B50
//
// The pixel and value conversions' expected values come from a small
// Python model of the chopped arithmetic (fractions, rounded toward zero
// to 53 bits: /tmp/w13s_py/gauge.py, not kept); the rectangles are worked
// by hand from those pixels and the disassembly's formulas.
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "graphics/surface.h"
#include "lighting/lightconvertclass.h"
#include "ui/gaugeclass.h"
#include "ui/shapebuttonclass.h"
#include "ui/wwmouseclass.h"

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
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

struct Rect
{
	int X, Y, Width, Height;
	bool operator==(Rect const & other) const
	{
		return X == other.X && Y == other.Y && Width == other.Width && Height == other.Height;
	}
};

struct FillCall
{
	Rect Where;
	unsigned Color;
};

struct Box
{
	Rect Where;
	int Style;
	bool Filled;
};

// The pixels of the gadget scheme's shades in its LightConvert's table
// (entries 0x200 + i): Draw_Box fills with +0x320's and draws the bottom
// and right edges of style 0 in +0x328's, of style 1 in +0x31C's.
constexpr unsigned BoxFill = 0x202;
constexpr unsigned Style0Edge = 0x204;
constexpr unsigned Style1Edge = 0x201;

// DSurface::Temp: records the filled rectangles; a box Draw_Box draws
// (its fill, then four edges: bottom, right, top, left) is read back into
// `boxes` instead.
struct Recorder : Surface
{
	Recorder() : Surface(0, 0) {}
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		if (color == BoxFill) {
			BoxFilled = true;
			LastBoxFill = Rect{rect.X, rect.Y, rect.Width, rect.Height};
			return true;
		}
		Fills.push_back(FillCall{{rect.X, rect.Y, rect.Width, rect.Height}, color});
		return true;
	}
	bool DrawLine(Point2D const * start, Point2D const * end, unsigned color) override;
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return Bytes; }
	std::vector<FillCall> Fills;
	int Bytes = 2;
	bool BoxFilled = false;
	Rect LastBoxFill = {};
	std::vector<Rect> Edges; // start x, start y, end x, end y
	std::vector<unsigned> EdgeColors;
};

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void func_20(RectangleStruct rect) override
	{
		++Hides;
		Hidden = Rect{rect.X, rect.Y, rect.Width, rect.Height};
	}
	void CallFunc10() override { ++Shows; }
	int GetX() const override
	{
		++Reads;
		return X;
	}
	int GetY() const override
	{
		++Reads;
		return Y;
	}
	int Hides = 0;
	int Shows = 0;
	Rect Hidden = {};
	int X = 0;
	int Y = 0;
	mutable int Reads = 0;
};

Recorder * temp = nullptr;
Mouse * mouse = nullptr;
std::vector<Box> boxes;

bool Recorder::DrawLine(Point2D const * start, Point2D const * end, unsigned color)
{
	Edges.push_back(Rect{start->X, start->Y, end->X, end->Y});
	EdgeColors.push_back(color);
	if (Edges.size() == 4) {
		// Bottom, right, top, left: the top edge gives the corner, the
		// bottom one the far corner.
		Rect const & bottom = Edges[0];
		Rect const & top = Edges[2];
		Rect const where{top.X, top.Y, bottom.Width - top.X, bottom.Y - top.Y};
		int const style = EdgeColors[0] == Style0Edge ? 0 : EdgeColors[0] == Style1Edge ? 1 : -1;
		boxes.push_back(Box{where, style, BoxFilled && LastBoxFill == where});
		Edges.clear();
		EdgeColors.clear();
		BoxFilled = false;
	}
	return true;
}

void Reset()
{
	temp->Fills.clear();
	temp->Edges.clear();
	temp->EdgeColors.clear();
	temp->BoxFilled = false;
	boxes.clear();
	mouse->Hides = 0;
	mouse->Shows = 0;
	mouse->Reads = 0;
}

bool FillIs(size_t i, Rect where, unsigned color)
{
	return i < temp->Fills.size() && temp->Fills[i].Where == where && temp->Fills[i].Color == color;
}

bool BoxIs(size_t i, Rect where, int style)
{
	return i < boxes.size() && boxes[i].Where == where && boxes[i].Style == style && boxes[i].Filled;
}

// The palette pixels: entry i is 0x100 + i (a word a pixel).
unsigned short words[16];
unsigned char bytes[16];

void Gauge()
{
	// 102 by 8 at (10, 20): horizontal, 100 pixels long.
	GaugeClass gauge(5, 10, 20, 102, 8);
	Check("gauge fields", gauge.ID == 5 && gauge.Flags == 7 && gauge.IsSticky && gauge.MaxValue == 255
		&& gauge.CurrentValue == 0 && gauge.HasThumb && gauge.IsColorized && gauge.IsHorizontal
		&& gauge.ClickDiff == 0 && gauge.NeedsRedraw);
	GaugeClass tall(7, 30, 5, 6, 52);
	Check("tall is vertical", !tall.IsHorizontal);

	// Limits.
	gauge.NeedsRedraw = false;
	Check("same maximum", !gauge.SetMaximum(255) && !gauge.NeedsRedraw);
	Check("new maximum", gauge.SetMaximum(10) && gauge.MaxValue == 10 && gauge.NeedsRedraw);
	gauge.NeedsRedraw = false;
	Check("value clamped to 0", !gauge.SetValue(-5) && gauge.CurrentValue == 0 && !gauge.NeedsRedraw);
	Check("value clamped to the maximum", gauge.SetValue(300) && gauge.CurrentValue == 10 && gauge.NeedsRedraw);
	Check("maximum does not clamp", gauge.SetMaximum(5) && gauge.CurrentValue == 10);
	gauge.SetMaximum(-3);
	Check("negative maximum", gauge.SetValue(4) && gauge.CurrentValue == -3);
	CheckIs("get value", gauge.GetValue(), -3);
	gauge.SetThumb(false);
	Check("thumb off", !gauge.HasThumb);
	gauge.SetThumb(true);
	CheckIs("thumb pixel", gauge.GetThumbPixel(), 4);
	gauge.SetMaximum(255);
	gauge.CurrentValue = 0;

	// Conversions (the chopped results; nearest rounding would give 30,
	// 51 and 153).
	CheckIs("v2p 0", gauge.ValueToPixel(0), 10);
	CheckIs("v2p 51", gauge.ValueToPixel(51), 29);
	CheckIs("v2p 127", gauge.ValueToPixel(127), 59);
	CheckIs("v2p 255", gauge.ValueToPixel(255), 110);
	CheckIs("p2v before", gauge.PixelToValue(0), 0);
	CheckIs("p2v 31", gauge.PixelToValue(31), 50);
	CheckIs("p2v 61", gauge.PixelToValue(61), 127);
	CheckIs("p2v 71", gauge.PixelToValue(71), 152);
	CheckIs("p2v past", gauge.PixelToValue(200), 255);
	CheckIs("tall v2p 255", tall.ValueToPixel(255), 55);
	// A maximum of 0: the x87's indefinite, whose low dword is 0.
	GaugeClass empty(1, 0, 0, 40, 4);
	empty.MaxValue = 0;
	CheckIs("v2p over 0", empty.ValueToPixel(3), 0);
	CheckIs("p2v of length 0", GaugeClass(1, 0, 0, 2, 1).PixelToValue(1), 0);

	// The thumb.
	Reset();
	gauge.CurrentValue = 51;
	gauge.DrawThumb();
	Check("thumb", boxes.size() == 1 && BoxIs(0, {29, 20, 4, 8}, 1));
	Reset();
	gauge.CurrentValue = 255;
	gauge.DrawThumb();
	Check("thumb at the end", boxes.size() == 1 && BoxIs(0, {108, 20, 4, 8}, 1));
	Reset();
	tall.DrawThumb();
	// Quirk: the vertical thumb's 5 is kept from before X (30).
	Check("tall thumb", boxes.size() == 1 && BoxIs(0, {30, 30, 6, 4}, 1));

	// Draw.
	Reset();
	gauge.CurrentValue = 51;
	gauge.NeedsRedraw = false;
	Check("draw not needed", !gauge.Draw(false) && boxes.empty() && mouse->Hides == 0);
	Check("draw", gauge.Draw(true));
	Check("draw cursor", mouse->Hides == 1 && mouse->Shows == 1 && mouse->Hidden == Rect{10, 20, 102, 8});
	Check("draw boxes", boxes.size() == 2 && BoxIs(0, {10, 20, 102, 8}, 0) && BoxIs(1, {29, 20, 4, 8}, 1));
	Check("draw fill", temp->Fills.size() == 1 && FillIs(0, {11, 21, 18, 6}, 0x109));
	Reset();
	gauge.CurrentValue = 0;
	gauge.Draw(true);
	Check("draw empty", temp->Fills.empty() && boxes.size() == 2);
	Reset();
	gauge.IsColorized = false;
	gauge.HasThumb = false;
	gauge.CurrentValue = 255;
	gauge.Draw(true);
	Check("draw plain", temp->Fills.empty() && boxes.size() == 1);
	gauge.IsColorized = true;
	gauge.HasThumb = true;
	Reset();
	tall.CurrentValue = 255;
	tall.Draw(true);
	Check("tall fill", temp->Fills.size() == 1 && FillIs(0, {31, 6, 4, 49}, 0x109));
	// One byte a pixel.
	Reset();
	ShapeButtonClass::PalettePal->BytesPerPixel = 1;
	ShapeButtonClass::PalettePal->PaletteData = bytes;
	tall.Draw(true);
	Check("byte pixel", temp->Fills.size() == 1 && temp->Fills[0].Color == 0x49);
	ShapeButtonClass::PalettePal->BytesPerPixel = 2;
	ShapeButtonClass::PalettePal->PaletteData = words;

	// Action.
	unsigned key = 77;
	gauge.HasThumb = false;
	GadgetClass::StuckOn = nullptr;
	Check("no thumb", !gauge.Action(1, &key, KeyModifier::None) && key == 77 && GadgetClass::StuckOn == nullptr);
	gauge.HasThumb = true;
	// A press 2 pixels into the thumb at 29: the offset shrinks to 0 (the
	// values at 29, 30 and 31 are 45, 48 and 50, all below 51), and 50 is
	// taken.
	Reset();
	mouse->X = 31;
	gauge.CurrentValue = 51;
	Check("press", gauge.Action(1, &key, KeyModifier::Shift));
	Check("press value", gauge.CurrentValue == 50 && gauge.ClickDiff == 0 && key == 0x8005);
	CheckIs("press reads", mouse->Reads, 5);
	Check("press sticks", GadgetClass::StuckOn == &gauge);
	// A press on the thumb that keeps the value: 61 is 127 itself.
	Reset();
	key = 77;
	mouse->X = 61;
	gauge.CurrentValue = 127;
	Check("press same", gauge.Action(1, &key, KeyModifier::None) && key == 0 && gauge.CurrentValue == 127
		&& gauge.ClickDiff == 0);
	// A press 3 pixels into the thumb at 57 (value 122): the values at 57
	// and 58 (117, 119) are below, at 59 not, so the offset stops at 1 and
	// the value stays.
	Reset();
	key = 77;
	mouse->X = 60;
	gauge.CurrentValue = 122;
	Check("offset kept", gauge.Action(1, &key, KeyModifier::None) && key == 0);
	CheckIs("offset kept offset", gauge.ClickDiff, 1);
	CheckIs("offset kept value", gauge.CurrentValue, 122);
	// A press away from the thumb.
	key = 77;
	mouse->X = 61;
	gauge.CurrentValue = 0;
	Check("press away", gauge.Action(1, &key, KeyModifier::None) && gauge.CurrentValue == 127 && gauge.ClickDiff == 0
		&& key == 0x8005);
	// Held while holding the mouse.
	key = 77;
	mouse->X = 111;
	Check("held", gauge.Action(2, &key, KeyModifier::None) && gauge.CurrentValue == 255 && key == 0x8005);
	// Held without holding it: ControlClass with the held bit dropped.
	GadgetClass::StuckOn = nullptr;
	key = 77;
	mouse->X = 11;
	Check("held elsewhere", !gauge.Action(2, &key, KeyModifier::None) && gauge.CurrentValue == 255 && key == 77);
	// A release.
	GadgetClass::StuckOn = &gauge;
	Check("release", gauge.Action(4, &key, KeyModifier::None) && key == 0x8005 && GadgetClass::StuckOn == nullptr);
	// Vertical: the Y (55 is 249).
	mouse->Y = 55;
	tall.CurrentValue = 0;
	Check("tall press", tall.Action(1, &key, KeyModifier::None) && tall.CurrentValue == 249);
	GadgetClass::StuckOn = nullptr;
}

void TriColor()
{
	TriColorGaugeClass bar(9, 10, 20, 102, 8);
	Check("tri fields", bar.MaxValue == 255 && bar.RedLimit == 0 && bar.YellowLimit == 0 && bar.HasThumb
		&& bar.IsHorizontal && bar.ID == 9);
	bar.SetMaximum(100);
	bar.NeedsRedraw = false;
	Check("red", bar.SetRedLimit(20) && bar.RedLimit == 20 && bar.NeedsRedraw);
	Check("red at the maximum", !bar.SetRedLimit(100) && !bar.SetRedLimit(-1) && bar.RedLimit == 20);
	Check("yellow", bar.SetYellowLimit(60) && bar.YellowLimit == 60);
	Check("yellow at the maximum", !bar.SetYellowLimit(100) && bar.YellowLimit == 60);

	// Pixels: red 29, yellow 69; values 10, 40, 80 at 19, 49, 89.
	Reset();
	bar.CurrentValue = 10;
	Check("tri draw", bar.Draw(true));
	Check("tri cursor", mouse->Hides == 2 && mouse->Shows == 2);
	Check("tri boxes", boxes.size() == 4 && BoxIs(0, {10, 20, 102, 8}, 0) && BoxIs(1, {19, 20, 4, 8}, 1)
		&& BoxIs(2, {10, 20, 102, 8}, 0) && BoxIs(3, {19, 20, 4, 8}, 1));
	Check("tri red", temp->Fills.size() == 2 && FillIs(0, {11, 21, 8, 6}, 0x109) && FillIs(1, {11, 21, 10, 6}, 0x106));
	Reset();
	bar.CurrentValue = 40;
	bar.Disabled = true;
	bar.Draw(true);
	Check("tri disabled box", BoxIs(2, {10, 20, 102, 8}, 1));
	Check("tri yellow", temp->Fills.size() == 3 && FillIs(1, {11, 21, 20, 6}, 0x106) && FillIs(2, {20, 21, 38, 6}, 0x105));
	bar.Disabled = false;
	Reset();
	bar.CurrentValue = 80;
	bar.Draw(true);
	Check("tri green", temp->Fills.size() == 4 && FillIs(1, {11, 21, 20, 6}, 0x106) && FillIs(2, {29, 21, 60, 6}, 0x105)
		&& FillIs(3, {69, 21, 80, 6}, 0x103));
	Reset();
	bar.CurrentValue = 101;
	bar.Draw(true);
	Check("tri past the maximum", temp->Fills.size() == 1 && boxes.size() == 4);
	Reset();
	bar.NeedsRedraw = false;
	Check("tri not needed", !bar.Draw(false) && boxes.empty() && mouse->Hides == 0);

	// Vertical, at (2, 3), 8 by 52: red 12, yellow 32; values 10, 40, 80
	// at 7, 22, 42.
	TriColorGaugeClass column(9, 2, 3, 8, 52);
	column.SetMaximum(100);
	column.SetRedLimit(20);
	column.SetYellowLimit(60);
	Reset();
	column.CurrentValue = 10;
	column.Draw(true);
	Check("column red", temp->Fills.size() == 2 && FillIs(1, {3, 4, 6, 5}, 0x106));
	Reset();
	column.CurrentValue = 40;
	column.Draw(true);
	Check("column yellow", temp->Fills.size() == 3 && FillIs(1, {3, 4, 6, 10}, 0x106) && FillIs(2, {3, 10, 8, 20}, 0x105));
	Reset();
	column.CurrentValue = 80;
	column.Draw(true);
	Check("column green", temp->Fills.size() == 4 && FillIs(0, {3, 4, 6, 38}, 0x109) && FillIs(1, {3, 4, 6, 10}, 0x106)
		&& FillIs(2, {3, 12, 6, 30}, 0x105) && FillIs(3, {3, 32, 6, 40}, 0x103));

	// The destructors through the base.
	GaugeClass * const made = new TriColorGaugeClass(3, 0, 0, 10, 2);
	delete made;
}

} // namespace

int main()
{
	for (int i = 0; i < 16; ++i) {
		words[i] = static_cast<unsigned short>(0x100 + i);
		bytes[i] = static_cast<unsigned char>(0x40 + i);
	}
	Recorder surface;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &surface;
	temp = &surface;
	Mouse pointer;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &pointer;
	mouse = &pointer;

	BytePalette palette = {};
	ConvertClass * const convert = new ConvertClass(palette, palette, &surface, 1, true);
	void * const savedData = convert->PaletteData;
	convert->PaletteData = words;
	ConvertClass * const savedPal = ShapeButtonClass::PalettePal;
	ShapeButtonClass::PalettePal = convert;

	ColorScheme * const scheme = new ColorScheme();
	// Named, as every scheme of the game is (the executable hands each
	// listed name to _stricmp), and not the gadgets' "Grey".
	scheme->ID = strdup("Plain");
	ColorScheme * const gadgets = ColorScheme::Array.Items[GadgetClass::GetColorScheme()];
	gadgets->MainShadeIndex = 9;
	// The shades Draw_Box reads, and a LightConvert whose table answers
	// 0x200 + i for entry i.
	static unsigned short boxWords[16];
	for (int i = 0; i < 16; ++i) {
		boxWords[i] = static_cast<unsigned short>(0x200 + i);
	}
	gadgets->unknown_31C = 1;
	gadgets->unknown_320 = 2;
	gadgets->unknown_324 = 3;
	gadgets->unknown_328 = 4;
	gadgets->unknown_32C = 5;
	LightConvertClass * const boxConvert
		= new LightConvertClass(&palette, &palette, &surface, 1000, 1000, 1000, false, nullptr, 1);
	void * const savedBoxData = boxConvert->PaletteData;
	int const savedBoxBytes = boxConvert->BytesPerPixel;
	boxConvert->PaletteData = boxWords;
	boxConvert->BytesPerPixel = 2;
	LightConvertClass * const savedLight = gadgets->LightConvert;
	gadgets->LightConvert = boxConvert;

	Gauge();
	TriColor();

	boxConvert->PaletteData = savedBoxData;
	boxConvert->BytesPerPixel = savedBoxBytes;
	gadgets->LightConvert = savedLight;
	delete boxConvert;
	delete scheme;
	ShapeButtonClass::PalettePal = savedPal;
	convert->PaletteData = savedData;
	delete convert;
	WWMouseClass::Instance = savedMouse;
	DSurface::Temp = savedTemp;
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w13s_gauge_test: all passed\n");
	return 0;
}
