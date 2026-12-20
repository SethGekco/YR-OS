// The Performance plugin's LaserGlow= with the game's own beam drawing:
// LaserDrawClass::DrawAll and Draw hand each beam's line (its screen ends,
// its inner colour, or the house-coloured beam's doubled colour, and its
// intensity) to the glow, on the surface the beams are drawn on; the copy
// of that surface to the stand-in's screen (its Blt, or the game's own
// copy by hand, Laser_Shown) carries the lines there. The
// game's own lines and its random draws are the same with the glow as
// without it.
#include "fakes.h"

#include "drawing/drawing.h"
#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "laserdraw/laserdrawclass.h"
#include "library/library.h"
#include "library/performancegpu.h"
#include "platform/ddraw.h"
#include "platform/ddrawmode.h"
#include "runtime/randomizer.h"
#include "tactical/tacticalclass.h"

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

namespace P = Library::Performance;

// One line the game asked of the surface.
struct Line
{
	int Slot;
	Point2D Start;
	Point2D End;
	unsigned Pixel;
	ColorStruct Color;
	float Intensity;
	bool operator==(Line const & other) const
	{
		return Slot == other.Slot && Start == other.Start && End == other.End && Pixel == other.Pixel
			&& Color.R == other.Color.R && Color.G == other.Color.G && Color.B == other.Color.B
			&& Intensity == other.Intensity;
	}
};

// A surface of the stand-in's (DSurface over its memory surface) that keeps
// the game's lines instead of drawing them.
struct View_Surface : DSurface
{
	explicit View_Surface(Platform::IDirectDrawSurface * surface) : DSurface(surface) {}
	bool DrawLineColor_AZ(RectangleStruct const *, Point2D const * start, Point2D const * end, unsigned color,
		unsigned, unsigned, bool) override
	{
		Lines.push_back(Line{13, *start, *end, color, {}, 0.0f});
		return true;
	}
	bool DrawSubtractiveLine_AZ(RectangleStruct const *, Point2D const * start, Point2D const * end,
		ColorStruct const * color, unsigned, unsigned, bool, bool, bool, bool, float intensity) override
	{
		Lines.push_back(Line{15, *start, *end, 0, *color, intensity});
		return true;
	}
	bool DrawRGBMultiplyingLine_AZ(RectangleStruct const *, Point2D const * start, Point2D const * end,
		ColorStruct const * color, float intensity, unsigned, unsigned) override
	{
		Lines.push_back(Line{16, *start, *end, 0, *color, intensity});
		return true;
	}
	std::vector<Line> Lines;
};

void Choose(char const * glow)
{
	Library::Clear();
	Library::Select(Library::Id::Performance);
	CCINIClass ini;
	ini.WriteString("Performance", "Renderer", "OpenGL");
	if (glow != nullptr) {
		ini.WriteString("Performance", "LaserGlow", glow);
	}
	P::Video_Settings(ini);
}

Point2D Screen(CoordStruct const & coords)
{
	Point2D point{};
	TacticalClass::Instance->CoordsToClient(&coords, &point);
	return point;
}

bool Near(float a, float b)
{
	return a > b - 0.001f && a < b + 0.001f;
}

struct Frame
{
	std::vector<Line> Lines;
	Randomizer After;
};

// The beams drawn once at `detail` on `view`, with the random numbers
// starting from `random`.
Frame Draw(View_Surface & view, int detail, Randomizer const & random)
{
	GameOptionsClass::Instance.DetailLevel = detail;
	Randomizer::Global = random;
	view.Lines.clear();
	LaserDrawClass::DrawAll();
	return Frame{view.Lines, Randomizer::Global};
}

bool Same(Frame const & a, Frame const & b)
{
	return a.Lines == b.Lines && std::memcmp(&a.After, &b.After, sizeof(Randomizer)) == 0;
}

void TestBeams()
{
	Choose("40");
	Check("glow on", P::Laser_Glow_On());
	Platform::IDirectDraw * object = nullptr;
	Platform::DirectDrawCreate(&object);
	Platform::SetDisplayMode(object, 800, 600, 16);
	Platform::DDSurfaceDesc wanted{};
	wanted.Size = 0x6C;
	wanted.Flags = Platform::DDSD_CAPS;
	wanted.Caps = Platform::DDSCAPS_PRIMARYSURFACE;
	Platform::IDirectDrawSurface * screen = nullptr;
	object->CreateSurface(&wanted, &screen, nullptr);
	wanted.Flags = Platform::DDSD_CAPS | Platform::DDSD_WIDTH | Platform::DDSD_HEIGHT;
	wanted.Width = 640;
	wanted.Height = 400;
	wanted.Caps = Platform::DDSCAPS_OFFSCREENPLAIN | Platform::DDSCAPS_SYSTEMMEMORY;
	Platform::IDirectDrawSurface * memory = nullptr;
	object->CreateSurface(&wanted, &memory, nullptr);
	View_Surface * const view = new View_Surface(memory);
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = view;

	// A plain beam with an outer colour (random spread), fading, and a
	// house-coloured one.
	CoordStruct const source{1000, 1000, 0};
	CoordStruct const target{3000, 1000, 0};
	CoordStruct const houseTarget{1000, 3000, 0};
	LaserDrawClass * const plain = new LaserDrawClass(source, target, 5, 0, ColorStruct{200, 100, 50},
		ColorStruct{40, 40, 40}, ColorStruct{10, 10, 10}, 8, false, true, 1.0f, 0.5f);
	plain->Progress.Value = 4; // half way: (1 - 0.5) * 4 / 8 + 0.5
	LaserDrawClass * const house = new LaserDrawClass(source, houseTarget, 5, 0, ColorStruct{60, 30, 15},
		ColorStruct{0, 0, 0}, ColorStruct{0, 0, 0}, 8, false, false, 1.0f, 1.0f);
	house->IsHouseColor = true;
	house->IsSupported = true;

	Randomizer const start = Randomizer::Global;
	for (int detail = 0; detail <= 2; ++detail) {
		Choose("0");
		Frame const without = Draw(*view, detail, start);
		Choose("40");
		Frame const with = Draw(*view, detail, start);
		char what[96];
		std::snprintf(what, sizeof(what), "detail %d: the game's lines and random draws the same with the glow", detail);
		Check(what, !without.Lines.empty() && Same(without, with));
	}

	// The frame's lines reach the screen with the copy (at 80, 100).
	Platform::DDRect at{80, 100, 720, 500};
	screen->Blt(&at, memory, nullptr, 0, nullptr);
	std::vector<P::Glow_Line> const shown = P::Shown_Glow();
	Check("two beams, two glow lines", shown.size() == 2);
	if (shown.size() == 2) {
		// DrawAll draws from the last: the house-coloured beam first.
		Point2D const from = Screen(source);
		Point2D const houseTo = Screen(houseTarget);
		Point2D const plainTo = Screen(target);
		P::Glow_Line const & first = shown[0];
		P::Glow_Line const & second = shown[1];
		Check("the house-coloured beam: its ends on the screen", Near(first.X0, from.X + 80.0f)
			&& Near(first.Y0, from.Y + 100.0f) && Near(first.X1, houseTo.X + 80.0f) && Near(first.Y1, houseTo.Y + 100.0f));
		Check("... its colour doubled (IsSupported), full strength", Near(first.R, 120 / 255.0f)
			&& Near(first.G, 60 / 255.0f) && Near(first.B, 30 / 255.0f) && Near(first.A, 1.0f));
		Check("the plain beam: its ends on the screen", Near(second.X0, from.X + 80.0f)
			&& Near(second.Y0, from.Y + 100.0f) && Near(second.X1, plainTo.X + 80.0f) && Near(second.Y1, plainTo.Y + 100.0f));
		Check("... its inner colour, faded half way", Near(second.R, 200 / 255.0f) && Near(second.G, 100 / 255.0f)
			&& Near(second.B, 50 / 255.0f) && Near(second.A, 0.75f));
	}

	// The game's own copy of the battlefield to the screen (by hand, not
	// through Blt; DisplayClass::UpdatePrimarySurface), here at (10, 20),
	// zoomed: the middle half shown twice as large.
	Draw(*view, 2, start);
	Check("not shown before the game's copy", P::Shown_Glow().size() == 2 && Near(P::Shown_Glow()[0].X0, Screen(source).X + 80.0f));
	P::Laser_Shown(view, RectangleStruct{160, 100, 320, 200}, RectangleStruct{10, 20, 640, 400});
	std::vector<P::Glow_Line> const zoomed = P::Shown_Glow();
	Point2D const corner = Screen(source);
	Check("the game's copy: shown, moved and scaled", zoomed.size() == 2
		&& Near(zoomed[0].X0, 10.0f + (corner.X - 160) * 2.0f) && Near(zoomed[0].Y0, 20.0f + (corner.Y - 100) * 2.0f));
	P::Laser_Shown(nullptr, RectangleStruct{0, 0, 100, 100}, RectangleStruct{0, 0, 100, 100});
	Check("another surface's small copy: the lines stay", P::Shown_Glow().size() == 2);
	P::Laser_Shown(nullptr, RectangleStruct{0, 0, 800, 600}, RectangleStruct{0, 0, 800, 600});
	Check("another surface's copy over the battlefield: the lines go", P::Shown_Glow().empty());

	// A blinking beam's dark frames: no glow.
	delete house;
	plain->BlinkState = true;
	Draw(*view, 2, start);
	screen->Blt(&at, memory, nullptr, 0, nullptr);
	Check("a beam blinked off: no glow", P::Shown_Glow().empty());

	delete plain;
	DSurface::Temp = savedTemp;
	delete view;
	screen->Release();
	Platform::ReleaseDirectDraw(object);
	Library::Clear();
}

} // namespace

int main()
{
	static TacticalClass tactical{};
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass::Instance = &tactical;
	tactical.TacticalPos = Point2D{-100, -100};
	double const savedFactor = TacticalClass::HeightToPixelFactor;
	TacticalClass::HeightToPixelFactor = 1.0;
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;

	TestBeams();

	DSurface::ViewBounds = savedView;
	TacticalClass::HeightToPixelFactor = savedFactor;
	TacticalClass::Instance = savedTactical;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
