// The fading link (wave 26 c16): ObjectClass::DrawFadingLinkTo, a line
// that fades from black at its start to a colour at its end in 64 pieces.
// Expected values by hand from the disassembly, the pieces' ends from a
// small model of its arithmetic ((from * (64 - k) + to * k) / 64, the sum
// divided toward zero) put through the converted TacticalClass::
// CoordsToClient (separately verified) as the wave 12a link test does.
// The client points of the hand cases come from CoordsToClient's formula
// on the wave 10a world (30 (X - Y) / 256 across, 15 (X + Y) / 256 down),
// the colours from AdjustColor's (c - c ratio / 256 toward black, then
// 5:6:5).
// VERIFIES 0x705270
#include "w10a_world.h"

#include "convert/convertclass.h"
#include "game/initialvalues.h"
#include "object/objectclass.h"
#include "convert/bytepalette.h"
#include "ui/shapebuttonclass.h"

#include <cstdio>
#include <vector>

using namespace W10a;

namespace {

bool Same(Point2D const & a, Point2D const & b)
{
	return a.X == b.X && a.Y == b.Y;
}

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

// What the recording surface was asked, in order: 'F' FillRect, 'L'
// DrawLine.
struct Event
{
	char Kind = 0;
	Point2D A{};
	Point2D B{};
	RectangleStruct Rect{};
	unsigned Color = 0;
};

bool IsLine(Event const & event, Point2D a, Point2D b, unsigned color)
{
	return event.Kind == 'L' && Same(event.A, a) && Same(event.B, b) && event.Color == color;
}

bool IsFill(Event const & event, RectangleStruct rect, unsigned color)
{
	return event.Kind == 'F' && Same(event.Rect, rect) && event.Color == color;
}

struct Pen : Surface
{
	Pen() : Surface(640, 400) {}
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		Event event;
		event.Kind = 'F';
		event.Rect = rect;
		event.Color = color;
		Events.push_back(event);
		return true;
	}
	bool DrawLine(Point2D const * start, Point2D const * end, unsigned color) override
	{
		Event event;
		event.Kind = 'L';
		event.A = *start;
		event.B = *end;
		event.Color = color;
		Events.push_back(event);
		return true;
	}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	std::vector<Event> Events;
};

// A palette of words, entry 0 0x0841; of bytes, entry 0 0x37.
struct Palette
{
	BytePalette Colours{};
	BSurface Pixels16{1, 1};
	ConvertClass Convert{Colours, Colours, &Pixels16, 1, true};
	unsigned char Bytes[256] = {};
	void * SavedData = nullptr;
	Palette()
	{
		static_cast<unsigned short *>(Convert.PaletteData)[0] = 0x0841;
		Bytes[0] = 0x37;
	}
	void UseBytes()
	{
		SavedData = Convert.PaletteData;
		Convert.BytesPerPixel = 1;
		Convert.PaletteData = Bytes;
	}
	void UseWords()
	{
		Convert.BytesPerPixel = 2;
		Convert.PaletteData = SavedData;
	}
};

Point2D Client(CoordStruct const & coords)
{
	Point2D point;
	TacticalClass::Instance->CoordsToClient(&coords, &point);
	point.Y += DSurface::ViewBounds.Y;
	return point;
}

// The model: a sum divided by 64 toward zero, written apart from the
// conversion's `/`.
int Sixty4th(int sum)
{
	int const magnitude = (sum < 0 ? -sum : sum) >> 6;
	return sum < 0 ? -magnitude : magnitude;
}

CoordStruct PieceEnd(CoordStruct const & from, CoordStruct const & to, int k)
{
	return CoordStruct{Sixty4th(from.X * (64 - k) + to.X * k), Sixty4th(from.Y * (64 - k) + to.Y * k),
		Sixty4th(from.Z * (64 - k) + to.Z * k)};
}

// 5:6:5 of a colour moved (0x100 - 4k)/256 toward black.
unsigned PieceColour(ColorStruct const & color, int k)
{
	int const ratio = 0x100 - 4 * k;
	int const r = color.R - color.R * ratio / 256;
	int const g = color.G - color.G * ratio / 256;
	int const b = color.B - color.B * ratio / 256;
	return static_cast<unsigned>((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3));
}

void Shifts565()
{
	Drawing::RedShiftRight = 3;
	Drawing::RedShiftLeft = 11;
	Drawing::GreenShiftRight = 2;
	Drawing::GreenShiftLeft = 5;
	Drawing::BlueShiftRight = 3;
	Drawing::BlueShiftLeft = 0;
}

CoordStruct const From{1920, 640, 0};      // (150, 150), (150, 170) on the view
CoordStruct const To{2176, 384, 0};        // (210, 150), (210, 170)
ColorStruct const Colour{200, 100, 40};
unsigned const Packed = (25u << 11) | (25u << 5) | 5u;

// The 64 pieces from events[first]: each from the last end to the model's,
// in the model's colour, all inside the view.
bool PiecesInside(Pen const & pen, std::size_t first, CoordStruct const & from, CoordStruct const & to)
{
	if (pen.Events.size() != first + 64) {
		return false;
	}
	CoordStruct last = from;
	for (int k = 1; k <= 64; ++k) {
		CoordStruct const next = PieceEnd(from, to, k);
		if (!IsLine(pen.Events[first + static_cast<std::size_t>(k - 1)], Client(last), Client(next),
				PieceColour(Colour, k))) {
			std::printf("piece %d\n", k);
			return false;
		}
		last = next;
	}
	return true;
}

void TestFadingLink(Palette & palette)
{
	RectangleStruct const savedBounds = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{10, 20, 300, 200};
	Surface * const savedComposite = DSurface::Composite;
	ConvertClass * const savedPal = ShapeButtonClass::PalettePal;
	ShapeButtonClass::PalettePal = &palette.Convert;
	Pen pen;
	DSurface::Composite = &pen;

	Check("model: the end points by hand", Same(Client(From), Point2D{150, 170}) && Same(Client(To), Point2D{210, 170}));
	Check("model: the colours by hand", PieceColour(Colour, 1) == 0u && PieceColour(Colour, 64) == Packed
		&& PieceColour(Colour, 32) == ((12u << 11) | (12u << 5) | 2u));
	Check("model: toward zero", Sixty4th(-100) == -1 && Sixty4th(100) == 1 && Sixty4th(-64) == -1);

	// No shadow: a black box at the start, a box in the colour at the end,
	// then the 64 pieces from (150, 170) to (210, 170), black to the colour.
	ObjectClass::DrawFadingLinkTo(From, To, Colour, false);
	Check("link: the boxes, black then the colour", pen.Events.size() == 66
		&& IsFill(pen.Events[0], RectangleStruct{148, 168, 3, 3}, 0u)
		&& IsFill(pen.Events[1], RectangleStruct{208, 168, 3, 3}, Packed));
	Check("link: 64 pieces from the model", PiecesInside(pen, 2, From, To));
	Check("link: first and last ends by hand", pen.Events.size() == 66
		&& Same(pen.Events[2].A, Point2D{150, 170}) && Same(pen.Events[65].B, Point2D{210, 170})
		&& pen.Events[2].Color == 0u && pen.Events[65].Color == Packed);

	// The shadow: a row lower first, the colour's box at the start and
	// black's at the end (the reverse of the link's), the line in palette
	// entry 0.
	pen.Events.clear();
	ObjectClass::DrawFadingLinkTo(From, To, Colour, true);
	Check("shadow: boxes reversed, line in entry 0, then the link", pen.Events.size() == 69
		&& IsFill(pen.Events[0], RectangleStruct{148, 169, 3, 3}, Packed)
		&& IsFill(pen.Events[1], RectangleStruct{208, 169, 3, 3}, 0u)
		&& IsLine(pen.Events[2], {150, 171}, {210, 171}, 0x0841)
		&& IsFill(pen.Events[3], RectangleStruct{148, 168, 3, 3}, 0u)
		&& IsFill(pen.Events[4], RectangleStruct{208, 168, 3, 3}, Packed));
	Check("shadow: the 64 pieces after", PiecesInside(pen, 5, From, To));

	// Off to the right: the far end at (400, 170). A byte palette. The far
	// boxes cut away (all zero, still filled), the shadow line cut at the
	// view's right edge (X 309), the pieces drawn only while their near end
	// is inside, the one across the edge cut there.
	pen.Events.clear();
	palette.UseBytes();
	CoordStruct const far{2987, -427, 0};
	ObjectClass::DrawFadingLinkTo(From, far, Colour, true);
	palette.UseWords();
	int inside = 0;
	for (int k = 1; k <= 64; ++k) {
		if (Client(PieceEnd(From, far, k - 1)).X <= 309) {
			++inside;
		}
	}
	bool cut = pen.Events.size() == static_cast<std::size_t>(5 + inside) && inside > 0 && inside < 64;
	for (std::size_t i = 5; cut && i < pen.Events.size(); ++i) {
		int const k = static_cast<int>(i) - 4;
		Point2D const near = Client(PieceEnd(From, far, k - 1));
		Point2D const end = Client(PieceEnd(From, far, k));
		cut = pen.Events[i].Kind == 'L' && Same(pen.Events[i].A, near) && pen.Events[i].Color == PieceColour(Colour, k)
			&& (end.X <= 309 ? Same(pen.Events[i].B, end) : pen.Events[i].B.X == 309);
	}
	Check("off view: boxes cut, shadow cut at 309", pen.Events.size() >= 5
		&& IsFill(pen.Events[0], RectangleStruct{148, 169, 3, 3}, Packed)
		&& IsFill(pen.Events[1], RectangleStruct{0, 0, 0, 0}, 0u)
		&& IsLine(pen.Events[2], {150, 171}, {309, 171}, 0x37)
		&& IsFill(pen.Events[3], RectangleStruct{148, 168, 3, 3}, 0u)
		&& IsFill(pen.Events[4], RectangleStruct{0, 0, 0, 0}, Packed));
	Check("off view: the pieces inside, the last one cut at 309", cut);

	// Both ends left of the view, (0, 20) and (-120, 20): four empty boxes,
	// no line.
	pen.Events.clear();
	ObjectClass::DrawFadingLinkTo(CoordStruct{0, 0, 0}, CoordStruct{-512, 512, 0}, Colour, true);
	bool empty = pen.Events.size() == 4;
	for (std::size_t i = 0; empty && i < 4; ++i) {
		empty = pen.Events[i].Kind == 'F' && Same(pen.Events[i].Rect, RectangleStruct{0, 0, 0, 0});
	}
	Check("out of view: only empty boxes", empty);

	// A negative Y and a height: the Y sums divided toward zero
	// (-200 * 63 - 330 is -12930, a 64th of it -202, not -203).
	pen.Events.clear();
	CoordStruct const low{1500, -200, 0};
	CoordStruct const high{1400, -330, 104};
	Check("rising: the model toward zero", PieceEnd(low, high, 1).Y == -202 && PieceEnd(low, high, 1).Z == 1);
	ObjectClass::DrawFadingLinkTo(low, high, Colour, false);
	Check("rising: two boxes and 64 pieces from the model", pen.Events.size() == 66 && PiecesInside(pen, 2, low, high));

	ShapeButtonClass::PalettePal = savedPal;
	DSurface::Composite = savedComposite;
	DSurface::ViewBounds = savedBounds;
}

} // namespace

int main()
{
	World world;
	Shifts565();
	Palette palette;
	TestFadingLink(palette);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w26c16_fadinglink: all passed\n");
	return 0;
}
