#include "ui/dial8class.h"

#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "ui/shapebuttonclass.h"
#include "ui/wwmouseclass.h"

static_assert(sizeof(void *) != 4 || sizeof(Dial8Class) == 0xC0);

// 0x8A0148; no initializer (zero at start).
int Dial8Class::Pressed = 0;

namespace {

// The facing (0 to 7) of a byte direction: the byte made the high half of
// a 16-bit direction, that shifted right 12, plus 1, shifted right 1,
// masked with 7. (The original builds the 16 bits in a stack word whose
// upper half is whatever the slot held; the mask drops it.)
int Facing_Of(int direction)
{
	unsigned const raw = (static_cast<unsigned>(direction) & 0xFFu) << 8;
	return static_cast<int>((((raw >> 12) + 1) >> 1) & 7u);
}

// The display palette's colour `index` (PALETTE_PAL, 0x87F6C4): a byte of
// PaletteData on an 8-bit palette (BytesPerPixel 1), else a word.
unsigned Palette_Color(int index)
{
	ConvertClass const * const palette = ShapeButtonClass::PalettePal;
	if (palette->BytesPerPixel == 1) { // +0x04
		return static_cast<unsigned char const *>(palette->PaletteData)[index]; // +0x174
	}
	return static_cast<unsigned short const *>(palette->PaletteData)[index];
}

} // namespace

// gamemd 0x4A53B0 Dial8Class::Dial8Class(unsigned int, int, int, int, int, int) (?)
Dial8Class::Dial8Class(unsigned id, int x, int y, int width, int height, int direction)
	: ControlClass(id, x, y, width, height, 7u, true) // 0x48E520
{
	Centre.X = X + Width / 2;  // +0x0C, +0x14
	Centre.Y = Y + Height / 2; // +0x10, +0x18
	Direction = direction;
	Facing = Facing_Of(direction);
	ShownFacing = Facing;

	// Each distance halved and then divided, toward zero, as the original
	// does it: the dots at 0.4 of the size straight and 0.28 aslant, the
	// needle's ends at 0.3 and 0.21.
	int const cx = Centre.X;
	int const cy = Centre.Y;
	int const dotTall = height * 8 / 2 / 10;
	int const dotSlantX = width * 56 / 2 / 100;
	int const dotSlantY = height * 56 / 2 / 100;
	int const dotWide = width * 8 / 2 / 10;
	Dots[0] = Point2D{cx, cy - dotTall};
	Dots[1] = Point2D{cx + dotSlantX, cy - dotSlantY};
	Dots[2] = Point2D{cx + dotWide, cy};
	Dots[3] = Point2D{cx + dotSlantX, cy + dotSlantY};
	Dots[4] = Point2D{cx, cy + dotTall};
	Dots[5] = Point2D{cx - dotSlantX, cy + dotSlantY};
	Dots[6] = Point2D{cx - dotWide, cy};
	Dots[7] = Point2D{cx - dotSlantX, cy - dotSlantY};

	int const endTall = height * 6 / 2 / 10;
	int const endSlantX = width * 42 / 2 / 100;
	int const endSlantY = height * 42 / 2 / 100;
	int const endWide = width * 6 / 2 / 10;
	Ends[0] = Point2D{cx, cy - endTall};
	Ends[1] = Point2D{cx + endSlantX, cy - endSlantY};
	Ends[2] = Point2D{cx + endWide, cy};
	Ends[3] = Point2D{cx + endSlantX, cy + endSlantY};
	Ends[4] = Point2D{cx, cy + endTall};
	Ends[5] = Point2D{cx - endSlantX, cy + endSlantY};
	Ends[6] = Point2D{cx - endWide, cy};
	Ends[7] = Point2D{cx - endSlantX, cy - endSlantY};
}

// gamemd 0x4A59A0 Dial8Class::~Dial8Class() (deleting)
Dial8Class::~Dial8Class() = default;

// gamemd 0x4A57B0 Dial8Class::Draw(bool) (?)
bool Dial8Class::Draw(bool forced)
{
	int const scheme = GadgetClass::GetColorScheme(); // 0x4E12D0, asked first
	if (!ControlClass::Draw(forced)) { // 0x48E620
		return false;
	}
	WWMouseClass::Instance->HideCursor(); // 0x887640; slot 3

	RectangleStruct const face{X, Y, Width, Height};
	Draw_Box(&face, 0, true); // 0x4A5A50
	for (Point2D const & dot : Dots) {
		RectangleStruct const mark{dot.X - 1, dot.Y - 1, 3, 3};
		Draw_Box(&mark, 1, false);
	}

	ColorScheme const * const colors = ColorScheme::Array.Items[scheme]; // 0xB054D4
	Point2D const & end = Ends[Facing]; // +0xB8
	Point2D const shadowFrom{Centre.X + 1, Centre.Y + 1};
	Point2D const shadowTo{end.X + 1, end.Y + 1};
	DSurface::Temp->DrawLine(&shadowFrom, &shadowTo, Palette_Color(colors->unknown_31C)); // 0x887314; slot 12
	Point2D const from = Centre;
	Point2D const to = end;
	DSurface::Temp->DrawLine(&from, &to, Palette_Color(colors->unknown_328));

	WWMouseClass::Instance->ShowCursor(); // slot 4
	return true;
}

// gamemd 0x4A5660 Dial8Class::Action(unsigned int, unsigned int *, KeyModifier) (?)
bool Dial8Class::Action(unsigned flags, unsigned * key, KeyModifier modifier)
{
	(void)modifier;
	StickyProcess(flags); // slot 30
	if ((flags & 0x01u) != 0) {
		Pressed = 1;
	}
	if ((flags & 0x01u) == 0 && ((flags & 0x02u) == 0 || Pressed == 0)) {
		if ((flags & 0x04u) != 0) {
			*key = 0;
			Pressed = 0;
		}
		return ControlClass::Action(0, key, KeyModifier::None); // 0x48E5A0
	}

	// The original reads the position through slot 13's answer, which is
	// the buffer it was handed.
	Point2D mouse;
	WWMouseClass::Instance->GetCoords(&mouse); // slot 13
	// fild / fisub: both differences are exact.
	double const rise = static_cast<double>(Centre.Y) - static_cast<double>(mouse.Y);
	double const run = static_cast<double>(mouse.X) - static_cast<double>(Centre.X);
	double const angle = Math::atan2(rise, run); // 0x4CAE30
	// fsub 0x7E2820 (PI/2), fmul 0x7E2818 (-65534 / (2 PI)), _ftol; the low
	// 16 bits are the direction's.
	double const turned = FPU::Chop_Subtract(angle, 0x1.921fb54442d18p+0);
	double const scaled = FPU::Chop_Multiply(turned, -0x1.45f07af68ecefp+13);
	unsigned const raw = static_cast<unsigned short>(FPU::Ftol(scaled));
	Direction = static_cast<int>((((raw >> 7) + 1) >> 1) & 0xFFu); // +0xB4
	Facing = Facing_Of(Direction); // +0xB8
	if (Facing != ShownFacing) { // +0xBC
		ShownFacing = Facing;
		ControlClass::Action(flags, key, KeyModifier::None);
		return true;
	}
	*key = 0;
	ControlClass::Action(0, key, KeyModifier::None);
	return true;
}

// gamemd 0x4A5950 Dial8Class::Get_Direction() const (?)
int Dial8Class::Get_Direction() const
{
	return Direction;
}

// gamemd 0x4A5960 Dial8Class::Set_Direction(int) (?)
void Dial8Class::Set_Direction(int direction)
{
	Direction = direction;
	Facing = Facing_Of(direction);
	ShownFacing = Facing;
	MarkRedraw(); // slot 18
}
