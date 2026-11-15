// TechnoClass's line drawings (wave 17a): the flickering line, the action
// line with its end boxes, and the mark of a techno behind something.
// Expected values by hand from the disassembly. The client points come
// from TacticalClass::CoordsToClient's formula (30 (X - Y) / 256 across,
// 15 (X + Y) / 256 down, less the rise: 15 pixels for a height of 104),
// the blended pixels from DrawBlendedLine_AZ's (wave 12a) on black at
// alpha 128 (each component times the intensity / 256, then 5:6:5), the
// house colour from HsvColor::ToRgb at saturation 0 (value three times).
// VERIFIES 0x705860
// VERIFIES 0x7049C0
// VERIFIES 0x70F1D0
#include "w10a_world.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "game/gameoptionsclass.h"
#include "graphics/abuffer.h"
#include "graphics/zbuffer.h"
#include "techno/technoclass.h"
#include "ui/shapebuttonclass.h"

#include <algorithm>
#include <cstring>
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

// What a recording surface was asked, in order: 'F' FillRect, 'L'
// DrawLine, 'D' DrawDashedLine_, 'K' Lock.
struct Event
{
	char Kind = 0;
	Point2D A{};
	Point2D B{};
	RectangleStruct Rect{};
	unsigned Color = 0;
	bool const * Pattern = nullptr;
	int Offset = 0;
	bool Flag = false;
};

bool IsLine(Event const & event, char kind, Point2D a, Point2D b, unsigned color)
{
	return event.Kind == kind && Same(event.A, a) && Same(event.B, b) && event.Color == color;
}

bool IsFill(Event const & event, RectangleStruct rect, unsigned color)
{
	return event.Kind == 'F' && Same(event.Rect, rect) && event.Color == color;
}

bool IsLock(Event const & event, Point2D at)
{
	return event.Kind == 'K' && Same(event.A, at);
}

// A 640 x 400 surface that records, a DSurface while Direct is set. Its
// Lock answers null, so a blended line stops right after it (there is no
// ZBuffer then) and only its left end is seen.
struct Pen : Surface
{
	Pen() : Surface(640, 400) {}
	bool IsDSurface() const override { return Direct; }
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
	int DrawDashedLine_(Point2D const * start, Point2D const * end, int color, bool const * pattern, int offset,
		bool unknown) override
	{
		Event event;
		event.Kind = 'D';
		event.A = *start;
		event.B = *end;
		event.Color = static_cast<unsigned>(color);
		event.Pattern = pattern;
		event.Offset = offset;
		event.Flag = unknown;
		Events.push_back(event);
		return 0;
	}
	void * Lock(int x, int y) override
	{
		Event event;
		event.Kind = 'K';
		event.A = Point2D{x, y};
		Events.push_back(event);
		return nullptr;
	}
	bool Unlock() override { return true; }
	bool Direct = true;
	std::vector<Event> Events;
};

// The 5:6:5 shifts.
void Shifts565()
{
	Drawing::RedShiftRight = 3;
	Drawing::RedShiftLeft = 11;
	Drawing::GreenShiftRight = 2;
	Drawing::GreenShiftLeft = 5;
	Drawing::BlueShiftRight = 3;
	Drawing::BlueShiftLeft = 0;
}

// The screen of the pixel cases and its depth and alpha rings.
int const W = 72;
int const H = 24;

struct Ring : Surface
{
	explicit Ring(unsigned short fill) : Surface(W, H), Words(static_cast<std::size_t>(W + W * H + W), fill) {}
	void * Lock(int x, int y) override { return &Words[static_cast<std::size_t>(W + y * W + x)]; }
	bool Unlock() override { return true; }
	unsigned short & At(int x, int y) { return Words[static_cast<std::size_t>(W + y * W + x)]; }
	std::vector<unsigned short> Words;
};

// 16-bit pixels, a DSurface; its own lines (the red plus) only recorded.
struct Screen : BSurface
{
	Screen() : BSurface(W, H) { std::memset(Buffer.Block, 0, static_cast<std::size_t>(W * H * 2)); }
	bool IsDSurface() const override { return true; }
	bool DrawLine(Point2D const * start, Point2D const * end, unsigned color) override
	{
		Event event;
		event.Kind = 'L';
		event.A = *start;
		event.B = *end;
		event.Color = color;
		Lines.push_back(event);
		return true;
	}
	int Pixel(int x, int y) const { return static_cast<unsigned short const *>(Buffer.Block)[y * W + x]; }
	std::vector<Event> Lines;
};

// Depth 0xFFFF (everything nearer), alpha 128, Unknown24 0x8000: a left
// end's depth is 0x8000 - y + its depth.
struct Buffers
{
	Ring DepthWords{0xFFFF};
	Ring AlphaWords{128};
	ZBuffer Depth{};
	ABuffer Alpha{};
	Buffers()
	{
		Depth.Surface = &DepthWords;
		Depth.Bounds = RectangleStruct{0, 0, W, H};
		Depth.BufferOffset = 0;
		Depth.BufferHead = &DepthWords.Words[W];
		Depth.BufferTail = &DepthWords.Words[static_cast<std::size_t>(W + W * H)];
		Depth.BufferSize = W * H * 2;
		Depth.Unknown24 = 0x8000;
		Depth.Width = W;
		Depth.Height = H;
		Alpha.Surface = &AlphaWords;
		Alpha.Bounds = RectangleStruct{0, 0, W, H};
		Alpha.BufferPosition = 0;
		Alpha.BufferHead = &AlphaWords.Words[W];
		Alpha.BufferTail = &AlphaWords.Words[static_cast<std::size_t>(W + W * H)];
		Alpha.BufferSize = W * H * 2;
		Alpha.Width = W;
		Alpha.Height = H;
		ZBuffer::Instance = &Depth;
		ABuffer::Instance = &Alpha;
	}
	~Buffers()
	{
		ZBuffer::Instance = nullptr;
		ABuffer::Instance = nullptr;
	}
};

bool SameRandom(Randomizer const & a, Randomizer const & b)
{
	return a.Disabled == b.Disabled && a.Next1 == b.Next1 && a.Next2 == b.Next2
		&& std::memcmp(a.Table, b.Table, sizeof(a.Table)) == 0;
}

// (150, 150) on the screen, height 0.
CoordStruct const From{1920, 640, 0};

// --- 0x705860 --------------------------------------------------------------

// The pixel cases: (150, 150) to (210, 150 - 15) less (146, 132): (4, 18)
// to (64, 3). Depths -32 and -47 (span -15). Quarters toward zero: far
// ends (19, 15), (34, 11), (49, 7), (64, 3); far depths -15/4 - 32 = -35,
// -30/4 - 35 = -42, -45/4 - 42 = -53, -60/4 - 53 = -68 (each from the
// previous far depth: the quirk). Wider than high: side lines a row below
// (first) and above. Intensities 255, 192, 128, 64; sides 100, 75, 50, 25.
CoordStruct const Rising{2176, 384, 104};

void TestFlickerPixels(World & world)
{
	world.Tactical.TacticalPos = Point2D{146, 132};
	RectangleStruct const savedBounds = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{0, 0, W, H};
	Surface * const savedTemp = DSurface::Temp;

	// Disabled: the shade is the minimum, 190: red 190 alone.
	Randomizer::Global = Randomizer(5u);
	Randomizer::Global.Disabled = true;
	{
		Buffers buffers;
		Screen screen;
		DSurface::Temp = &screen;
		TechnoClass::DrawFlickerLine(From, Rising);
		// 190 * intensity / 256, then >> 3 into the red bits.
		CheckIs("flicker: first quarter, 255", screen.Pixel(4, 18), 23 << 11);
		CheckIs("flicker: first quarter, the row below at 100", screen.Pixel(4, 19), 9 << 11);
		CheckIs("flicker: first quarter, the row above at 100", screen.Pixel(4, 17), 9 << 11);
		CheckIs("flicker: second quarter, 192", screen.Pixel(19, 15), 17 << 11);
		CheckIs("flicker: second quarter, sides at 75", screen.Pixel(19, 16) + screen.Pixel(19, 14), 2 * (6 << 11));
		CheckIs("flicker: third quarter, 128", screen.Pixel(34, 11), 11 << 11);
		CheckIs("flicker: third quarter, sides at 50", screen.Pixel(34, 12) + screen.Pixel(34, 10), 2 * (4 << 11));
		CheckIs("flicker: last quarter, 64", screen.Pixel(49, 7), 5 << 11);
		CheckIs("flicker: last quarter, sides at 25", screen.Pixel(49, 8) + screen.Pixel(49, 6), 2 * (2 << 11));
		CheckIs("flicker: nothing past the far end", screen.Pixel(64, 3), 0);
		// The far end above the near one: a red plus there, 4 x 2 and 2 x 4.
		unsigned const red = 31u << 11;
		Check("flicker: the red plus at (64, 3)", screen.Lines.size() == 4
			&& IsLine(screen.Lines[0], 'L', {62, 4}, {65, 4}, red) && IsLine(screen.Lines[1], 'L', {62, 3}, {65, 3}, red)
			&& IsLine(screen.Lines[2], 'L', {63, 2}, {63, 5}, red) && IsLine(screen.Lines[3], 'L', {64, 2}, {64, 5}, red));
	}

	// The depths at the left ends: second quarter 0x8000 - 15 - 35, third
	// 0x8000 - 11 - 42, last 0x8000 - 7 - 53. Drawn only when nearer than
	// the depth word: not at the depth itself, at one more.
	{
		Buffers buffers;
		buffers.DepthWords.At(19, 15) = 0x8000 - 50;
		buffers.DepthWords.At(34, 11) = 0x8000 - 53;
		buffers.DepthWords.At(49, 7) = 0x8000 - 60;
		Screen screen;
		DSurface::Temp = &screen;
		TechnoClass::DrawFlickerLine(From, Rising);
		Check("flicker depths: none at their own depth", screen.Pixel(19, 15) == 0 && screen.Pixel(34, 11) == 0
			&& screen.Pixel(49, 7) == 0 && screen.Pixel(4, 18) == (23 << 11));
	}
	{
		Buffers buffers;
		buffers.DepthWords.At(19, 15) = 0x8000 - 49;
		buffers.DepthWords.At(34, 11) = 0x8000 - 52;
		buffers.DepthWords.At(49, 7) = 0x8000 - 59;
		Screen screen;
		DSurface::Temp = &screen;
		TechnoClass::DrawFlickerLine(From, Rising);
		Check("flicker depths: all one nearer", screen.Pixel(19, 15) == (17 << 11) && screen.Pixel(34, 11) == (11 << 11)
			&& screen.Pixel(49, 7) == (5 << 11));
	}

	// Shade 270 (the maximum): red 255, green (270 * 11 - 0xB00) * 10 / 14 =
	// 110, blue (270 * 3 - 0x300) * 10 / 14 = 30. At 255: 254, 109, 29.
	unsigned seed = 1;
	for (;; ++seed) {
		Randomizer probe(seed);
		if (probe.RandomRanged(0xBE, 0x10E) == 270) {
			break;
		}
	}
	Randomizer::Global = Randomizer(seed);
	{
		Buffers buffers;
		Screen screen;
		DSurface::Temp = &screen;
		TechnoClass::DrawFlickerLine(From, Rising);
		CheckIs("flicker: shade 270", screen.Pixel(4, 18), (31 << 11) | (27 << 5) | 3);
	}

	DSurface::Temp = savedTemp;
	DSurface::ViewBounds = savedBounds;
	world.Tactical.TacticalPos = Point2D{0, 0};
}

// Through the recording surface: each blended line's left end, in order.
void TestFlickerLines(World & world)
{
	world.Tactical.TacticalPos = Point2D{146, 132};
	RectangleStruct const savedBounds = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	Surface * const savedTemp = DSurface::Temp;
	ZBuffer::Instance = nullptr;
	Pen pen;
	DSurface::Temp = &pen;
	Randomizer::Global = Randomizer(77u);

	// Not a DSurface: nothing, and no random number drawn.
	pen.Direct = false;
	Randomizer const before = Randomizer::Global;
	TechnoClass::DrawFlickerLine(From, Rising);
	Check("flicker: not a DSurface, nothing", pen.Events.empty() && SameRandom(before, Randomizer::Global));
	pen.Direct = true;

	// The rising line: the plus, then main, below, above for each quarter.
	TechnoClass::DrawFlickerLine(From, Rising);
	Check("flicker: a random number drawn", !SameRandom(before, Randomizer::Global));
	Point2D const rising[12] = {
		{4, 18}, {4, 19}, {4, 17}, {19, 15}, {19, 16}, {19, 14}, {34, 11}, {34, 12}, {34, 10}, {49, 7}, {49, 8}, {49, 6},
	};
	bool ok = pen.Events.size() == 16;
	for (int i = 0; ok && i < 12; ++i) {
		ok = IsLock(pen.Events[static_cast<std::size_t>(4 + i)], rising[i]);
	}
	Check("flicker: the plus, then three lines a quarter", ok && pen.Events[0].Kind == 'L' && pen.Events[3].Kind == 'L');

	// Straight down, (4, 18) to (4, 78): no plus; side lines a column right
	// (first) and left.
	pen.Events.clear();
	TechnoClass::DrawFlickerLine(From, CoordStruct{2432, 1152, 0});
	Point2D const down[12] = {
		{4, 18}, {5, 18}, {3, 18}, {4, 33}, {5, 33}, {3, 33}, {4, 48}, {5, 48}, {3, 48}, {4, 63}, {5, 63}, {3, 63},
	};
	ok = pen.Events.size() == 12;
	for (int i = 0; ok && i < 12; ++i) {
		ok = IsLock(pen.Events[static_cast<std::size_t>(i)], down[i]);
	}
	Check("flicker: down, sides right and left", ok);

	// As wide as high, (4, 18) to (34, 48): sides right and left too.
	// Quarters 30/4 = 7, 15, 22.
	pen.Events.clear();
	TechnoClass::DrawFlickerLine(From, CoordStruct{2304, 768, 0});
	Point2D const diagonal[12] = {
		{4, 18}, {5, 18}, {3, 18}, {11, 25}, {12, 25}, {10, 25}, {19, 33}, {20, 33}, {18, 33}, {26, 40}, {27, 40}, {25, 40},
	};
	ok = pen.Events.size() == 12;
	for (int i = 0; ok && i < 12; ++i) {
		ok = IsLock(pen.Events[static_cast<std::size_t>(i)], diagonal[i]);
	}
	Check("flicker: a tie takes the columns", ok);

	DSurface::Temp = savedTemp;
	DSurface::ViewBounds = savedBounds;
	world.Tactical.TacticalPos = Point2D{0, 0};
}

// --- 0x7049C0 --------------------------------------------------------------

// A palette of words, entry 0 0x0841 and 12 0x1234.
struct Palette
{
	BytePalette Colours{};
	BSurface Pixels16{1, 1};
	ConvertClass Convert{Colours, Colours, &Pixels16, 1, true};
	unsigned char Bytes[256] = {};
	Palette()
	{
		static_cast<unsigned short *>(Convert.PaletteData)[0] = 0x0841;
		static_cast<unsigned short *>(Convert.PaletteData)[12] = 0x1234;
		Bytes[0] = 0x37;
		Bytes[12] = 0x56;
	}
	// Bytes for one pixel: Bytes for the palette data.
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
	void * SavedData = nullptr;
};

void TestActionLine(Palette & palette)
{
	RectangleStruct const savedBounds = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{10, 20, 300, 200};
	Surface * const savedComposite = DSurface::Composite;
	ConvertClass * const savedPal = ShapeButtonClass::PalettePal;
	ShapeButtonClass::PalettePal = &palette.Convert;
	Pen pen;
	DSurface::Composite = &pen;
	ColorStruct const colour{200, 100, 40};
	unsigned const packed = (25u << 11) | (25u << 5) | 5u;

	// (150, 150) to (210, 150), moved down by the view's Y (20) only.
	CoordStruct const to{2176, 384, 0};
	TechnoClass::DrawActionLine(From, to, colour, false, false);
	Check("action: the boxes, then the line", pen.Events.size() == 3
		&& IsFill(pen.Events[0], RectangleStruct{148, 168, 3, 3}, packed)
		&& IsFill(pen.Events[1], RectangleStruct{208, 168, 3, 3}, packed)
		&& IsLine(pen.Events[2], 'L', {150, 170}, {210, 170}, packed));

	// Shadow and dashes: palette entry 0 a row lower first; dashes offset
	// (0x7FFFFFFF - 100) % 15 = 12.
	pen.Events.clear();
	Unsorted::CurrentFrame = 100;
	TechnoClass::DrawActionLine(From, to, colour, true, true);
	Check("action: shadow boxes and line, boxes, dashes", pen.Events.size() == 6
		&& IsFill(pen.Events[0], RectangleStruct{148, 169, 3, 3}, 0x0841)
		&& IsFill(pen.Events[1], RectangleStruct{208, 169, 3, 3}, 0x0841)
		&& IsLine(pen.Events[2], 'L', {150, 171}, {210, 171}, 0x0841)
		&& IsFill(pen.Events[3], RectangleStruct{148, 168, 3, 3}, packed)
		&& IsFill(pen.Events[4], RectangleStruct{208, 168, 3, 3}, packed)
		&& IsLine(pen.Events[5], 'D', {150, 170}, {210, 170}, packed));
	Check("action: the long pattern at 12", pen.Events.size() == 6 && pen.Events[5].Pattern == Surface::PatternLong
		&& pen.Events[5].Offset == 12 && !pen.Events[5].Flag);

	// A byte palette, the far end at (400, 170): its boxes cut away (all
	// zero), both lines cut at the view's right edge, X 309.
	pen.Events.clear();
	palette.UseBytes();
	TechnoClass::DrawActionLine(From, CoordStruct{2987, -427, 0}, colour, false, true);
	palette.UseWords();
	Check("action: cut at the right edge", pen.Events.size() == 6
		&& IsFill(pen.Events[0], RectangleStruct{148, 169, 3, 3}, 0x37)
		&& IsFill(pen.Events[1], RectangleStruct{0, 0, 0, 0}, 0x37)
		&& IsLine(pen.Events[2], 'L', {150, 171}, {309, 171}, 0x37)
		&& IsFill(pen.Events[3], RectangleStruct{148, 168, 3, 3}, packed)
		&& IsFill(pen.Events[4], RectangleStruct{0, 0, 0, 0}, packed)
		&& IsLine(pen.Events[5], 'L', {150, 170}, {309, 170}, packed));

	// Both ends left of the view, (0, 20) and (-120, 20): four empty boxes,
	// no line.
	pen.Events.clear();
	TechnoClass::DrawActionLine(CoordStruct{0, 0, 0}, CoordStruct{-512, 512, 0}, colour, true, true);
	bool empty = pen.Events.size() == 4;
	for (std::size_t i = 0; empty && i < 4; ++i) {
		empty = pen.Events[i].Kind == 'F' && Same(pen.Events[i].Rect, RectangleStruct{0, 0, 0, 0});
	}
	Check("action: out of view, only empty boxes", empty);

	ShapeButtonClass::PalettePal = savedPal;
	DSurface::Composite = savedComposite;
	DSurface::ViewBounds = savedBounds;
}

// --- 0x70F1D0 --------------------------------------------------------------

// A techno whose look the test sets.
class Looked : public FakeTechno
{
public:
	Looked() : FakeTechno(AbstractType::Unit) {}
	int VisualCharacter(short specificOwner, HouseClass * whoIsAsking) const override
	{
		++Asked;
		AskedOwner = specificOwner;
		AskedBy = whoIsAsking;
		return Look;
	}
	int Look = 0;
	mutable int Asked = 0;
	mutable short AskedOwner = -1;
	mutable HouseClass * AskedBy = nullptr;
};

// Takes the animations made since it was built out again and frees them.
struct Cleanup
{
	int Anims = AnimClass::Array.Count;
	~Cleanup()
	{
		while (AnimClass::Array.Count > Anims) {
			AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
			--AnimClass::Array.Count;
			delete anim;
		}
	}
};

void TestBehindAnim(World & world)
{
	static AnimTypeClass type;
	type.End = 10;
	type.LoopEnd = 8;
	type.Rate = 3;
	world.Rules.Behind = &type;
	Point2D const where{100, 50};
	RectangleStruct const bounds{0, 0, 640, 400};

	// The technos outlive the animations.
	Looked techno;
	techno.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	Looked shown;
	shown.Location = techno.Location;
	Cleanup cleanup;

	// Seen otherwise: nothing.
	techno.Look = 2;
	techno.DrawBehindMark(&where, &bounds);
	Check("behind: asked (0, null)", techno.Asked == 1 && techno.AskedOwner == 0 && techno.AskedBy == nullptr);
	Check("behind: not plain, nothing", techno.BehindAnim == nullptr && AnimClass::Array.Count == cleanup.Anims);

	// Plain: the Behind animation on the techno, one loop, flags 0x600,
	// hidden unless hidden things are shown. In a game, so the animation
	// is put on the map at the techno's position (its offset then 0).
	Game::IsActive = true;
	Unsorted::ScenarioInit = 1;
	techno.Look = 0;
	GameOptionsClass::Instance.ShowHidden = false;
	techno.DrawBehindMark(&where, &bounds);
	AnimClass * const anim = techno.BehindAnim;
	Check("behind: an animation, listed", anim != nullptr && AnimClass::Array.Count == cleanup.Anims + 1
		&& AnimClass::Array.Items[cleanup.Anims] == anim);
	if (anim != nullptr) {
		Check("behind: the type and flags", anim->Type == &type && anim->AnimFlags == 0x600u);
		Check("behind: on the techno, at no offset", anim->OwnerObject == &techno && anim->Location.X == 0
			&& anim->Location.Y == 0 && anim->Location.Z == 0 && techno.HasParachute);
		Check("behind: hidden", anim->Invisible);
	}

	// Marked already: nothing more.
	techno.DrawBehindMark(&where, &bounds);
	Check("behind: marked, nothing more", techno.BehindAnim == anim && AnimClass::Array.Count == cleanup.Anims + 1);

	// Hidden things shown: visible.
	GameOptionsClass::Instance.ShowHidden = true;
	shown.DrawBehindMark(&where, &bounds);
	Check("behind: shown, not hidden", shown.BehindAnim != nullptr && !shown.BehindAnim->Invisible);
	GameOptionsClass::Instance.ShowHidden = false;
	world.Rules.Behind = nullptr;
	Game::IsActive = false;
	Unsorted::ScenarioInit = 0;
	// The cleanup frees the animations; the technos' destructors must not
	// reach them (they would UnInit their BehindAnim).
	techno.BehindAnim = nullptr;
	shown.BehindAnim = nullptr;
}

void TestBehindLines(Palette & palette, HouseClass * player)
{
	Surface * const savedTemp = DSurface::Temp;
	ConvertClass * const savedPal = ShapeButtonClass::PalettePal;
	ShapeButtonClass::PalettePal = &palette.Convert;
	HouseClass::CurrentPlayer = player;
	Pen pen;
	DSurface::Temp = &pen;
	Point2D const where{100, 50};
	RectangleStruct const bounds{0, 0, 640, 400};
	Looked techno;

	// Frame bit 8: corners 12 out, 4 long; the cross 4 each way. Palette
	// entry 12, then a pixel right and down in the player's colour,
	// (200, 200, 200): (25, 50, 25).
	Unsorted::CurrentFrame = 0x108;
	techno.DrawBehindMark(&where, &bounds);
	Event const corner[10] = {
		{'L', {88, 38}, {92, 38}},   {'L', {108, 38}, {112, 38}}, {'L', {112, 38}, {112, 42}},
		{'L', {112, 58}, {112, 62}}, {'L', {112, 62}, {108, 62}}, {'L', {92, 62}, {88, 62}},
		{'L', {88, 62}, {88, 58}},   {'L', {88, 42}, {88, 38}},   {'L', {96, 50}, {104, 50}},
		{'L', {100, 46}, {100, 54}},
	};
	unsigned const house = (25u << 11) | (50u << 5) | 25u;
	bool ok = pen.Events.size() == 20 && techno.BehindAnim == nullptr;
	for (int i = 0; ok && i < 10; ++i) {
		Event const & first = pen.Events[static_cast<std::size_t>(i)];
		Event const & second = pen.Events[static_cast<std::size_t>(10 + i)];
		ok = IsLine(first, 'L', corner[i].A, corner[i].B, 0x1234)
			&& IsLine(second, 'L', Point2D{corner[i].A.X + 1, corner[i].A.Y + 1},
				Point2D{corner[i].B.X + 1, corner[i].B.Y + 1}, house);
	}
	Check("behind lines: twenty, the second ten a pixel on in the house colour", ok);

	// Bit 8 clear, a byte palette: 10 out, 4 long (inner 6).
	pen.Events.clear();
	Unsorted::CurrentFrame = 0x107;
	palette.UseBytes();
	techno.DrawBehindMark(&where, &bounds);
	palette.UseWords();
	Check("behind lines: the small mark", pen.Events.size() == 20
		&& IsLine(pen.Events[0], 'L', {90, 40}, {94, 40}, 0x56) && IsLine(pen.Events[3], 'L', {110, 56}, {110, 60}, 0x56)
		&& IsLine(pen.Events[8], 'L', {96, 50}, {104, 50}, 0x56)
		&& IsLine(pen.Events[11], 'L', {107, 41}, {111, 41}, house));

	HouseClass::CurrentPlayer = nullptr;
	ShapeButtonClass::PalettePal = savedPal;
	DSurface::Temp = savedTemp;
}

} // namespace

int main()
{
	World world;
	Shifts565();
	ColorScheme * const scheme = new ColorScheme; // never deleted
	scheme->BaseColor = ColorStruct{0, 0, 200};     // hue, saturation, value
	HouseClass * const player = new HouseClass();  // never destroyed
	player->ColorSchemeIndex = ColorScheme::Array.FindItemIndex(scheme);
	Palette palette;

	TestFlickerPixels(world);
	TestFlickerLines(world);
	TestActionLine(palette);
	TestBehindAnim(world);
	TestBehindLines(palette, player);
	Randomizer::Global = Randomizer(1u);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w17a_technolines: all passed\n");
	return 0;
}
