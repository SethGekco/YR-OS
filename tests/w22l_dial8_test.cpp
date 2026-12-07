// The eight-way dial (wave 22b, lower range): its constructor's dots and
// needle ends (halves and tenths rounded toward zero), the facing of a
// direction, the drawing (boxes read back from their edges on
// DSurface::Temp as tests/w13s_gauge_test.cpp does, the needle's two lines
// and their palette colours) and the mouse handling. The directions the
// mouse gives come from a small Python model (math.atan2, the two
// constants, truncation, the 16-to-8-bit rounding; /tmp/w22l_s, not kept);
// none of the cases is within a rounding step of a boundary. The rest by
// hand from the disassembly. The constructor (0x4A53B0) and the direction's
// getter and setter (0x4A5950, 0x4A5960) are not in the ledger.
// VERIFIES 0x4A59A0
// VERIFIES 0x4A57B0
// VERIFIES 0x4A5660
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "graphics/surface.h"
#include "lighting/lightconvertclass.h"
#include "ui/dial8class.h"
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

struct Rect
{
	int X, Y, Width, Height;
	bool operator==(Rect const & other) const
	{
		return X == other.X && Y == other.Y && Width == other.Width && Height == other.Height;
	}
};

struct Box
{
	Rect Where;
	int Style;
	bool Filled;
};

struct Line
{
	Rect Ends; // start x, start y, end x, end y
	unsigned Color;
};

// The pixels of the gadget scheme's shades in its LightConvert's table
// (entries 0x200 + i): Draw_Box fills with +0x320's and draws the bottom
// and right edges of style 0 in +0x328's, of style 1 in +0x31C's.
constexpr unsigned BoxFill = 0x202;
constexpr unsigned Style0Edge = 0x204;
constexpr unsigned Style1Edge = 0x201;

// DSurface::Temp: a box Draw_Box draws (its fill, then four edges: bottom,
// right, top, left) is read back into `boxes`; lines in other colours (the
// needle, through PALETTE_PAL, whose entries are 0x100 + i) go to `lines`.
struct Recorder : Surface
{
	Recorder() : Surface(0, 0) {}
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		if (color == BoxFill) {
			BoxFilled = true;
			LastBoxFill = Rect{rect.X, rect.Y, rect.Width, rect.Height};
		}
		return true;
	}
	bool DrawLine(Point2D const * start, Point2D const * end, unsigned color) override;
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
	bool BoxFilled = false;
	Rect LastBoxFill = {};
	std::vector<Rect> Edges;
	std::vector<unsigned> EdgeColors;
	std::vector<Box> Boxes;
	std::vector<Line> Lines;
};

bool Recorder::DrawLine(Point2D const * start, Point2D const * end, unsigned color)
{
	if (color < 0x200) {
		Lines.push_back(Line{Rect{start->X, start->Y, end->X, end->Y}, color});
		return true;
	}
	Edges.push_back(Rect{start->X, start->Y, end->X, end->Y});
	EdgeColors.push_back(color);
	if (Edges.size() == 4) {
		Rect const & bottom = Edges[0];
		Rect const & top = Edges[2];
		Rect const where{top.X, top.Y, bottom.Width - top.X, bottom.Y - top.Y};
		int const style = EdgeColors[0] == Style0Edge ? 0 : EdgeColors[0] == Style1Edge ? 1 : -1;
		Boxes.push_back(Box{where, style, BoxFilled && LastBoxFill == where});
		Edges.clear();
		EdgeColors.clear();
		BoxFilled = false;
	}
	return true;
}

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void HideCursor() override { ++Hides; }
	void ShowCursor() override { ++Shows; }
	int Hides = 0;
	int Shows = 0;
};

bool Is(Point2D const & point, int x, int y)
{
	return point.X == x && point.Y == y;
}

void TestConstruct()
{
	// 41 by 31 at (100, 50), direction 0x40 (east).
	Dial8Class dial(5, 100, 50, 41, 31, 0x40);
	Check("control: id, place, flags, sticky", dial.ID == 5 && dial.X == 100 && dial.Y == 50 && dial.Width == 41
		&& dial.Height == 31 && dial.Flags == 7 && dial.IsSticky);
	Check("centre", Is(dial.Centre, 120, 65));
	Check("direction and facing", dial.Direction == 0x40 && dial.Facing == 2 && dial.ShownFacing == 2);
	// 0.4 straight (12 tall, 16 wide), 0.28 aslant (11, 8).
	Check("dots", Is(dial.Dots[0], 120, 53) && Is(dial.Dots[1], 131, 57) && Is(dial.Dots[2], 136, 65)
		&& Is(dial.Dots[3], 131, 73) && Is(dial.Dots[4], 120, 77) && Is(dial.Dots[5], 109, 73)
		&& Is(dial.Dots[6], 104, 65) && Is(dial.Dots[7], 109, 57));
	// 0.3 straight (9, 12), 0.21 aslant (8, 6).
	Check("ends", Is(dial.Ends[0], 120, 56) && Is(dial.Ends[1], 128, 59) && Is(dial.Ends[2], 132, 65)
		&& Is(dial.Ends[3], 128, 71) && Is(dial.Ends[4], 120, 74) && Is(dial.Ends[5], 112, 71)
		&& Is(dial.Ends[6], 108, 65) && Is(dial.Ends[7], 112, 59));

	// A negative size: every step rounds toward zero (-41 / 2 is -20,
	// -248 / 2 / 10 is -12, not -13).
	Dial8Class odd(0, 0, 0, -41, -31, 0);
	Check("negative: centre", Is(odd.Centre, -20, -15));
	Check("negative: dots", Is(odd.Dots[0], -20, -3) && Is(odd.Dots[1], -31, -7) && Is(odd.Dots[2], -36, -15));
	Check("negative: ends", Is(odd.Ends[0], -20, -6) && Is(odd.Ends[1], -28, -9) && Is(odd.Ends[2], -32, -15));

	// The facing of a direction: its low byte, (byte / 16 + 1) / 2, mod 8.
	struct Case { int Direction; int Facing; };
	Case const cases[] = {{0x00, 0}, {0x0F, 0}, {0x10, 1}, {0x2F, 1}, {0x30, 2}, {0x80, 4}, {0xEF, 7}, {0xF0, 0},
		{0x1F30, 2}, {-1, 0}};
	bool all = true;
	for (Case const & c : cases) {
		Dial8Class made(1, 0, 0, 10, 10, c.Direction);
		all = all && made.Facing == c.Facing && made.ShownFacing == c.Facing && made.Direction == c.Direction;
	}
	Check("facings", all);

	// The setter: stored whole, both facings, a redraw asked.
	dial.NeedsRedraw = false;
	dial.Set_Direction(0x1FB0);
	Check("set: stored whole", dial.Get_Direction() == 0x1FB0 && dial.Facing == 6 && dial.ShownFacing == 6
		&& dial.NeedsRedraw);
}

void TestDraw(Recorder & temp, Mouse & mouse)
{
	Dial8Class dial(5, 100, 50, 41, 31, 0x40);
	// Not to be drawn: nothing.
	dial.NeedsRedraw = false;
	Check("draw: not now", !dial.Draw(false) && temp.Boxes.empty() && temp.Lines.empty() && mouse.Hides == 0);

	Check("draw: forced", dial.Draw(true));
	Check("draw: the mouse hidden and shown", mouse.Hides == 1 && mouse.Shows == 1);
	bool dots = temp.Boxes.size() == 9;
	Check("draw: the face, filled", !temp.Boxes.empty() && temp.Boxes[0].Where == Rect{100, 50, 41, 31}
		&& temp.Boxes[0].Style == 0 && temp.Boxes[0].Filled);
	for (int i = 0; dots && i < 8; ++i) {
		Box const & box = temp.Boxes[i + 1];
		dots = box.Where == Rect{dial.Dots[i].X - 1, dial.Dots[i].Y - 1, 3, 3} && box.Style == 1 && !box.Filled;
	}
	Check("draw: a 3 x 3 box round each dot", dots);
	// The needle to the east end (132, 65): first one pixel right and
	// down in PALETTE_PAL's entry +0x31C (1), then in place in +0x328's (4).
	Check("draw: the needle", temp.Lines.size() == 2 && temp.Lines[0].Ends == Rect{121, 66, 133, 66}
		&& temp.Lines[0].Color == 0x101 && temp.Lines[1].Ends == Rect{120, 65, 132, 65} && temp.Lines[1].Color == 0x104);
	temp.Boxes.clear();
	temp.Lines.clear();

	// A byte palette: its bytes.
	ConvertClass * const palette = ShapeButtonClass::PalettePal;
	int const savedBytes = palette->BytesPerPixel;
	void * const savedData = palette->PaletteData;
	static unsigned char bytes[16];
	for (int i = 0; i < 16; ++i) {
		bytes[i] = static_cast<unsigned char>(0x40 + i);
	}
	palette->BytesPerPixel = 1;
	palette->PaletteData = bytes;
	dial.Set_Direction(0x80); // south: the end (120, 74)
	dial.Draw(false);
	Check("draw: byte colours", temp.Lines.size() == 2 && temp.Lines[0].Color == 0x41 && temp.Lines[1].Color == 0x44
		&& temp.Lines[1].Ends == Rect{120, 65, 120, 74});
	palette->BytesPerPixel = savedBytes;
	palette->PaletteData = savedData;
	temp.Boxes.clear();
	temp.Lines.clear();
	mouse.Hides = 0;
	mouse.Shows = 0;
}

void TestAction(Mouse & mouse)
{
	Dial8Class dial(5, 100, 50, 41, 31, 0x40);
	Dial8Class::Pressed = 0;
	unsigned key = 0x77;

	// No event: ControlClass's action with nothing (false), the key kept.
	Check("action: nothing", !dial.Action(0, &key, KeyModifier::None) && key == 0x77 && Dial8Class::Pressed == 0);
	// A hold without a press: the same.
	Check("action: a hold alone", !dial.Action(0x02, &key, KeyModifier::None) && key == 0x77 && dial.Facing == 2);
	// A release without a press: the key cleared.
	Check("action: a release alone", !dial.Action(0x04, &key, KeyModifier::None) && key == 0
		&& Dial8Class::Pressed == 0);

	// A press straight above the centre: north, a new facing reported
	// (ControlClass's key code), the mouse taken (StickyProcess).
	mouse.SetCoords(Point2D{120, 40});
	key = 0x77;
	Check("action: press north", dial.Action(0x01, &key, KeyModifier::None) && Dial8Class::Pressed == 1
		&& dial.Direction == 0 && dial.Facing == 0 && dial.ShownFacing == 0 && key == 0x8005
		&& GadgetClass::StuckOn == &dial);

	// A hold a pixel to the right: direction 2, still facing north: the
	// key cleared, true.
	mouse.SetCoords(Point2D{121, 40});
	key = 0x77;
	Check("action: the same facing", dial.Action(0x02, &key, KeyModifier::None) && dial.Direction == 2
		&& dial.Facing == 0 && key == 0);
	// A pixel to the left: 254, which wraps back to north.
	mouse.SetCoords(Point2D{119, 40});
	Check("action: 254 is north", dial.Action(0x02, &key, KeyModifier::None) && dial.Direction == 254
		&& dial.Facing == 0 && key == 0);

	// East, south-west, north-west, south.
	struct Case { int X, Y, Direction, Facing; };
	Case const cases[] = {{150, 65, 64, 2}, {100, 85, 160, 5}, {100, 45, 224, 7}, {120, 90, 128, 4}};
	bool all = true;
	for (Case const & c : cases) {
		mouse.SetCoords(Point2D{c.X, c.Y});
		key = 0;
		bool const answer = dial.Action(0x02, &key, KeyModifier::None);
		all = all && answer && dial.Direction == c.Direction && dial.Facing == c.Facing && dial.ShownFacing == c.Facing
			&& key == 0x8005;
	}
	Check("action: holds round the dial", all);

	// The release: Pressed and the key cleared, the mouse let go.
	key = 0x77;
	Check("action: release", !dial.Action(0x04, &key, KeyModifier::None) && key == 0 && Dial8Class::Pressed == 0
		&& GadgetClass::StuckOn == nullptr);
	// Now a hold does nothing.
	mouse.SetCoords(Point2D{150, 65});
	Check("action: a hold after the release", !dial.Action(0x02, &key, KeyModifier::None) && dial.Facing == 4);
	GadgetClass::StuckOn = nullptr;
}

void TestDelete()
{
	// The deleting destructor through the base.
	GadgetClass * const gadget = new Dial8Class(3, 0, 0, 20, 20, 0);
	delete gadget;
	Check("delete: through the base", true);
}

} // namespace

int main()
{
	static unsigned short words[16];
	for (int i = 0; i < 16; ++i) {
		words[i] = static_cast<unsigned short>(0x100 + i);
	}
	Recorder surface;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &surface;
	Mouse pointer;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &pointer;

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

	TestConstruct();
	TestDraw(surface, pointer);
	TestAction(pointer);
	TestDelete();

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
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
