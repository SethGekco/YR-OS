// Particle drawing: the shape frame, the eight-way screen direction it
// uses, and DrawIt's two paths (one blended pixel for sparks and railgun
// particles, a shape through CC_Draw_Shape for the others).
// VERIFIES 0x75F230
// VERIFIES 0x62D830
// VERIFIES 0x62CEC0
// The shape path's CC_Draw_Shape (0x4AED70) is converted and read back
// through tests/w12u_shapespy.h; its depth through that file's model of
// BitBlitClip's formula.
// Expected values worked out by hand from the disassembly: screen points
// from TacticalClass::CoordsToScreen with HeightToPixelFactor 0 (one cell
// along X is 30 right and 15 down), slopes against tan(pi/8) = 0.41421 and
// its inverse 2.41421, and colour blends whose products are exact.
#include "drawing/drawing.h"
#include "game/fpscounter.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/abuffer.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "particle/particleclass.h"
#include "particle/particletypeclass.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "tactical/screendirection.h"
#include "tactical/tacticalclass.h"
#include "w12u_shapespy.h"

#include <cstdio>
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

// A surface over a block of 16-bit words (the alpha and depth buffers'
// surfaces) that also records SetPixel (DSurface::Temp).
struct WordSurface : Surface
{
	WordSurface() : Surface(16, 16), Words(16 * 16, 0) {}
	void * Lock(int x, int y) override { return &Words[static_cast<std::size_t>(y * 16 + x)]; }
	bool Unlock() override { return true; }
	bool SetPixel(Point2D const * point, unsigned color) override
	{
		++Pixels;
		LastPoint = *point;
		LastColor = color;
		return true;
	}
	unsigned short & At(int x, int y) { return Words[static_cast<std::size_t>(y * 16 + x)]; }
	std::vector<unsigned short> Words;
	int Pixels = 0;
	Point2D LastPoint{};
	unsigned LastColor = 0;
};

void TestDirection()
{
	Point2D const origin{0, 0};
	struct Case {
		char const * what;
		Point2D to;
		int expected;
	};
	Case const cases[] = {
		{"straight up", {0, -5}, 0},
		{"straight down", {0, 5}, 4},
		{"the same point", {0, 0}, 4},
		{"up-right, slope 1", {10, -10}, 1},
		{"down-left, slope 1", {-10, 10}, 5},
		{"right", {10, 0}, 2},
		{"left", {-10, 0}, 6},
		{"down-right, slope -1", {10, 10}, 3},
		{"up-left, slope -1", {-10, -10}, 7},
		{"steep up", {1, -10}, 0},
		{"steep down", {1, 10}, 4},
		{"steep up, leftward", {-1, -10}, 0},
		{"just under tan(pi/8)", {1000, -414}, 2},
		{"just over tan(pi/8)", {1000, -415}, 1},
		{"just under its inverse", {100, -241}, 1},
		{"just over its inverse", {100, -242}, 0},
		{"just under -tan(pi/8)", {1000, 415}, 3},
		{"just over -tan(pi/8)", {1000, 414}, 2},
		{"just under -inverse", {100, 242}, 4},
		{"just over -inverse", {100, 241}, 3},
	};
	for (Case const & c : cases) {
		CheckIs(c.what, ScreenDirection8(&origin, &c.to), c.expected);
	}
	Point2D const from{100, 50};
	Point2D const to{130, 35};
	CheckIs("from a point other than the origin", ScreenDirection8(&from, &to), 1);
}

void TestFrame(ParticleTypeClass & type, ParticleClass & particle)
{
	particle.StartStateAI = 0xFE; // -2 as a signed byte
	type.EndStateAI = 3;
	type.BehavesLike = 0;
	CheckIs("frame: gas is StartStateAI, signed", particle.vt_entry_1E8(), -2);
	type.BehavesLike = 1;
	CheckIs("frame: smoke likewise", particle.vt_entry_1E8(), -2);
	type.BehavesLike = 3;
	CheckIs("frame: spark is 0", particle.vt_entry_1E8(), 0);
	type.BehavesLike = 4;
	CheckIs("frame: railgun is 0", particle.vt_entry_1E8(), 0);
	type.BehavesLike = -1;
	CheckIs("frame: a negative kind is 0", particle.vt_entry_1E8(), 0);

	// Fire: by the screen direction from StartCoords to TargetCoords.
	type.BehavesLike = 2;
	particle.StartStateAI = 2;
	particle.StartCoords = CoordStruct{0, 0, 0};
	particle.TargetCoords = CoordStruct{256, 0, 0}; // (30, 15): down-right
	CheckIs("fire: down-right adds EndStateAI three times", particle.vt_entry_1E8(), 11);
	particle.TargetCoords = CoordStruct{256, -256, 0}; // (60, 0): right
	CheckIs("fire: sideways adds it twice", particle.vt_entry_1E8(), 8);
	particle.TargetCoords = CoordStruct{0, -256, 0}; // (30, -15): up-right
	CheckIs("fire: up-right adds it once", particle.vt_entry_1E8(), 5);
	particle.TargetCoords = CoordStruct{-256, -256, 0}; // (0, -30): up
	CheckIs("fire: up adds nothing", particle.vt_entry_1E8(), 2);
	particle.TargetCoords = CoordStruct{256, 256, 0}; // (0, 30): down
	CheckIs("fire: down adds nothing", particle.vt_entry_1E8(), 2);
	type.EndStateAI = 0xFF; // -1
	particle.TargetCoords = CoordStruct{256, 0, 0};
	CheckIs("fire: EndStateAI is signed", particle.vt_entry_1E8(), -1);
	particle.StartCoords = CoordStruct{256, 0, 0};
	particle.TargetCoords = CoordStruct{0, 0, 0}; // (-30, -15): up-left
	CheckIs("fire: up-left adds it three times", particle.vt_entry_1E8(), -1);
}

void TestDraw(ParticleTypeClass & type, ParticleClass & particle)
{
	static WordSurface alphaSurface;
	static WordSurface depthSurface;
	static WordSurface screen;
	static ABuffer alpha;
	static ZBuffer depth;
	alpha.Surface = &alphaSurface;
	alpha.BufferPosition = 0;
	alpha.BufferTail = alphaSurface.Words.data() + alphaSurface.Words.size();
	alpha.BufferSize = static_cast<int>(alphaSurface.Words.size() * 2);
	alpha.Bounds = RectangleStruct{0, 1, 16, 16};
	depth.Surface = &depthSurface;
	depth.BufferOffset = 0;
	depth.BufferTail = depthSurface.Words.data() + depthSurface.Words.size();
	depth.BufferSize = static_cast<int>(depthSurface.Words.size() * 2);
	depth.Bounds = RectangleStruct{0, 3, 16, 16};
	depth.Unknown24 = 100;
	ABuffer * const savedAlpha = ABuffer::Instance;
	ZBuffer * const savedDepth = ZBuffer::Instance;
	Surface * const savedTemp = DSurface::Temp;
	ABuffer::Instance = &alpha;
	ZBuffer::Instance = &depth;
	DSurface::Temp = &screen;
	int const savedViewY = DSurface::ViewBounds.Y;
	DSurface::ViewBounds.Y = 2;
	Drawing::RedShiftRight = 3;
	Drawing::RedShiftLeft = 11;
	Drawing::GreenShiftRight = 2;
	Drawing::GreenShiftLeft = 5;
	Drawing::BlueShiftRight = 3;
	Drawing::BlueShiftLeft = 0;
	GameOptionsClass::Instance.DetailLevel = 1;
	FPSCounter::CurrentFrameRate = 30;
	Detail::MinFrameRate = 10;
	Detail::BufferZoneWidth = 0;
	FPSCounter::ReducedEffects = false;

	// The spark: Location (64, 0, 0) is (7, 3) on the screen, (7, 5) with
	// ViewBounds.Y; the alpha word at (7, 4), the depth word at (7, 2).
	type.BehavesLike = 3;
	type.ColorList.AddItem(ColorStruct{10, 20, 30});
	type.ColorList.AddItem(ColorStruct{110, 120, 130});
	type.ColorList.AddItem(ColorStruct{200, 100, 0});
	particle.Location = CoordStruct{64, 0, 0};
	particle.Color = ColorStruct{50, 60, 70};
	particle.ColorIndex = 0;
	particle.ColorFactor = 0.25;
	alphaSurface.At(7, 4) = 200;
	depthSurface.At(7, 2) = 49; // the depth is 100 + 3 - 5 - 50 = 48
	RectangleStruct const bounds{0, 0, 16, 16};
	Point2D const unused{-999, -999};
	particle.DrawIt(&unused, &bounds);
	// 110 * 0.25 + 50 * 0.75 = 65, 120 * 0.25 + 60 * 0.75 = 75,
	// 130 * 0.25 + 70 * 0.75 = 85; (85 >> 3) | (75 >> 2) << 5 | (65 >> 3) << 11.
	CheckIs("spark: one pixel", screen.Pixels, 1);
	Check("spark: at its own position, moved down by ViewBounds.Y", screen.LastPoint.X == 7 && screen.LastPoint.Y == 5);
	CheckIs("spark: Color blended toward the list's next entry", screen.LastColor, 10 + (18 << 5) + (8 << 11));

	depthSurface.At(7, 2) = 48;
	particle.DrawIt(&unused, &bounds);
	CheckIs("spark: hidden at an equal depth", screen.Pixels, 1);
	depth.Unknown24 = 0; // (0 + 3 - 5) & 0xFFFF = 65534, less 50
	depthSurface.At(7, 2) = 65484;
	particle.DrawIt(&unused, &bounds);
	CheckIs("spark: the depth is a 16-bit difference, zero-extended (equal)", screen.Pixels, 1);
	depthSurface.At(7, 2) = 65485;
	particle.DrawIt(&unused, &bounds);
	CheckIs("spark: the depth is a 16-bit difference, zero-extended (below)", screen.Pixels, 2);
	depth.Unknown24 = 100;
	depthSurface.At(7, 2) = 49;

	// A list entry and a weak alpha: 200 * 0.5 + 110 * 0.5 = 155,
	// 100 * 0.5 + 120 * 0.5 = 110, 0 * 0.5 + 130 * 0.5 = 65, each times
	// 64 >> 7: 77, 55, 32.
	particle.ColorIndex = 1;
	particle.ColorFactor = 0.5;
	alphaSurface.At(7, 4) = 64;
	particle.DrawIt(&unused, &bounds);
	CheckIs("spark: a list entry, scaled by a weak alpha", screen.LastColor, (32 >> 3) + ((55 >> 2) << 5) + ((77 >> 3) << 11));
	alphaSurface.At(7, 4) = 0x7F; // not below 0x7F: unscaled
	particle.DrawIt(&unused, &bounds);
	CheckIs("spark: an alpha of 127 is not scaled", screen.LastColor, (65 >> 3) + ((110 >> 2) << 5) + ((155 >> 3) << 11));
	int drawn = screen.Pixels;
	alphaSurface.At(7, 4) = 0;
	particle.DrawIt(&unused, &bounds);
	CheckIs("spark: nothing where the alpha is 0", screen.Pixels, drawn);
	alphaSurface.At(7, 4) = 200;

	RectangleStruct const leftOf{8, 0, 8, 16};
	particle.DrawIt(&unused, &leftOf);
	RectangleStruct const above{0, 0, 16, 5};
	particle.DrawIt(&unused, &above);
	RectangleStruct const below{0, 6, 16, 10};
	particle.DrawIt(&unused, &below);
	CheckIs("spark: nothing outside the bounds", screen.Pixels, drawn);
	RectangleStruct const tight{7, 5, 1, 1};
	particle.DrawIt(&unused, &tight);
	CheckIs("spark: a one-pixel bounds holds it", screen.Pixels, drawn + 1);
	drawn = screen.Pixels;

	// Railgun particles draw the same way; detail level 0 drops sparks only.
	GameOptionsClass::Instance.DetailLevel = 0;
	particle.DrawIt(&unused, &bounds);
	CheckIs("detail 0: no spark", screen.Pixels, drawn);
	type.BehavesLike = 4;
	particle.DrawIt(&unused, &bounds);
	CheckIs("detail 0: the railgun particle is drawn", screen.Pixels, drawn + 1);
	drawn = screen.Pixels;
	GameOptionsClass::Instance.DetailLevel = 1;

	// The frame-rate gate: below the minimum only a type with Damage draws.
	FPSCounter::CurrentFrameRate = 5;
	type.Damage = 0;
	particle.DrawIt(&unused, &bounds);
	CheckIs("slow frames: a harmless type is dropped", screen.Pixels, drawn);
	type.Damage = 10;
	particle.DrawIt(&unused, &bounds);
	CheckIs("slow frames: a damaging type is drawn", screen.Pixels, drawn + 1);
	drawn = screen.Pixels;
	type.Damage = 0;
	FPSCounter::CurrentFrameRate = 30;
	FPSCounter::ReducedEffects = false;

	// The fog test runs with a window and SpecialFlags 0x1000; nothing is
	// fogged in this build, so the particle is drawn.
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	scenario.SpecialFlags = 0x1000;
	void * const savedWindow = Game::hWnd;
	static int window = 0;
	Game::hWnd = &window;
	particle.DrawIt(&unused, &bounds);
	CheckIs("fog: asked, and nothing is fogged", screen.Pixels, drawn + 1);
	Game::hWnd = savedWindow;
	ScenarioClass::Instance = savedScenario;

	// The shape path: frame vt_entry_1E8, the depth from GetZ. CC_Draw_Shape
	// (0x4AED70) is converted and draws for real: the spy's screen and
	// depth buffer stand in for the test's for this part (tests/w12u_shapespy.h),
	// the shape is a spy sprite (20 x 10, so a centred point lands 10 left
	// and 5 up), the palette a spy palette.
	{
		ShapeSpy::Spy spy;
		ShapeSpy::Palette palette;
		ShapeSpy::Sprite image(20, 10, 4);
		spy.Watch(image);
		ConvertClass * const savedPalette = ParticleClass::AnimPalette;
		ParticleClass::AnimPalette = palette.Get();
		type.BehavesLike = 0;
		particle.StartStateAI = 3;
		particle.Location = CoordStruct{64, 0, 800}; // AdjustForZ(800) is 1 with the factor 0
		Point2D const where{40, 50};
		RectangleStruct const view{0, 0, 640, 400};
		particle.DrawIt(&where, &view);
		CheckIs("shape: no image, no draw", static_cast<long long>(spy.Count()), 0);
		type.Image = image.Get();
		particle.DrawIt(&where, &view);
		std::vector<ShapeSpy::Drawn> draws = spy.Draws();
		CheckIs("shape: drawn once", static_cast<long long>(draws.size()), 1);
		if (draws.size() == 1) {
			ShapeSpy::Drawn const & d = draws[0];
			Check("shape: onto DSurface::Temp through ANIM_PAL", d.Target == &spy.Screen && d.Convert == palette.Get());
			Check("shape: the type's image, frame vt_entry_1E8, centred on `location`",
				d.Shape == image.Get() && d.Frame == 3 && d.Where.X == 40 && d.Where.Y == 50
				&& d.Pixel.X == 30 && d.Pixel.Y == 45);
			CheckIs("shape: the flags' blitter (0x2E00)", d.Entry, palette.EntryFor(0x2E00));
			CheckIs("shape: the depth -15 - AdjustForZ(GetZ()), gradient Deg90", d.Depth,
				ShapeSpy::Spy::DepthAt(45, -16, 2));
			Check("shape: the fixed arguments (no remap, light 1000, no tint, no depth shape)", d.Remap == nullptr
				&& d.Brightness == 1000 && d.Tint == 0 && d.Column == 0 && d.Length == 1);
		}
		// Cut to the bounds: a rectangle that misses the point draws nothing.
		spy.Clear();
		RectangleStruct const elsewhere{0, 0, 16, 16};
		particle.DrawIt(&where, &elsewhere);
		CheckIs("shape: within `bounds`", static_cast<long long>(spy.Count()), 0);

		GameOptionsClass::Instance.DetailLevel = 2;
		struct Level {
			unsigned char translucency;
			unsigned flags;
		};
		Level const levels[] = {{0, 0x2E00}, {0x19, 0x2E02}, {0x32, 0x2E04}, {0x4B, 0x2E06}, {0x7F, 0x2E06},
			{0x20, 0x2E00}, {0x80, 0x2E00}};
		Check("shape: the translucencies pick blitters of their own", palette.EntryFor(0x2E00) != palette.EntryFor(0x2E02)
			&& palette.EntryFor(0x2E02) != palette.EntryFor(0x2E04) && palette.EntryFor(0x2E04) != palette.EntryFor(0x2E06)
			&& palette.EntryFor(0x2E00) != palette.EntryFor(0x2E06));
		for (Level const & level : levels) {
			spy.Clear();
			particle.Translucency = level.translucency;
			particle.DrawIt(&where, &view);
			draws = spy.Draws();
			char what[64];
			std::snprintf(what, sizeof what, "shape: detail 2, Translucency %d", level.translucency);
			Check(what, draws.size() == 1 && draws[0].Entry == palette.EntryFor(level.flags));
		}
		GameOptionsClass::Instance.DetailLevel = 1;
		particle.Translucency = 0x4B;
		spy.Clear();
		particle.DrawIt(&where, &view);
		draws = spy.Draws();
		Check("shape: below detail 2 the translucency is not used", draws.size() == 1
			&& draws[0].Entry == palette.EntryFor(0x2E00));
		std::size_t const shapes = spy.Count();
		GameOptionsClass::Instance.DetailLevel = 0;
		type.BehavesLike = 1;
		particle.DrawIt(&where, &view);
		CheckIs("detail 0: no smoke", static_cast<long long>(spy.Count()), static_cast<long long>(shapes));
		type.BehavesLike = 2;
		particle.DrawIt(&where, &view);
		CheckIs("detail 0: fire is drawn", static_cast<long long>(spy.Count()), static_cast<long long>(shapes + 1));
		type.Image = nullptr;
		ParticleClass::AnimPalette = savedPalette;
	}

	GameOptionsClass::Instance.DetailLevel = 0;
	DSurface::ViewBounds.Y = savedViewY;
	ABuffer::Instance = savedAlpha;
	ZBuffer::Instance = savedDepth;
	DSurface::Temp = savedTemp;
}

} // namespace

int main()
{
	// Statics: zeroed before their constructors run.
	static TacticalClass tactical;
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass::Instance = &tactical;
	double const savedFactor = TacticalClass::HeightToPixelFactor;
	TacticalClass::HeightToPixelFactor = 0.0;

	// Never destroyed: the particle's destructor takes it off the map.
	ParticleTypeClass * const type = new ParticleTypeClass();
	ParticleClass * const particle = new ParticleClass();
	particle->Type = type;

	TestDirection();
	TestFrame(*type, *particle);
	TestDraw(*type, *particle);

	TacticalClass::HeightToPixelFactor = savedFactor;
	TacticalClass::Instance = savedTactical;
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
