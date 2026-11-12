// Particle drawing: the shape frame, the eight-way screen direction it
// uses, and DrawIt's two paths (one blended pixel for sparks and railgun
// particles, a shape through CC_Draw_Shape for the others).
// VERIFIES 0x75F230
// VERIFIES 0x62D830
// VERIFIES 0x62CEC0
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

struct ShapeCall
{
	int Calls = 0;
	Surface * Target = nullptr;
	ConvertClass * Convert = nullptr;
	SHPStruct * Shape = nullptr;
	int Frame = 0;
	Point2D const * Where = nullptr;
	RectangleStruct const * Bounds = nullptr;
	unsigned Flags = 0;
	int Remap = -1;
	int ZAdjust = 0;
	int ZGradient = 0;
	int Brightness = 0;
	int Tint = -1;
	SHPStruct * ZShape = nullptr;
	int Rest = -1;
};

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

	// The shape path: frame vt_entry_1E8, the depth from GetZ.
	ShapeCall call;
	Pending::Handler handler(0x4AED70,
		[&call](Surface * surface, ConvertClass * convert, SHPStruct * shape, int frame, Point2D const * where,
			RectangleStruct const * clip, unsigned flags, int remap, int zAdjust, int zGradient, int brightness,
			int tint, SHPStruct * zShape, int zFrame, int xOffset, int yOffset) {
			++call.Calls;
			call.Target = surface;
			call.Convert = convert;
			call.Shape = shape;
			call.Frame = frame;
			call.Where = where;
			call.Bounds = clip;
			call.Flags = flags;
			call.Remap = remap;
			call.ZAdjust = zAdjust;
			call.ZGradient = zGradient;
			call.Brightness = brightness;
			call.Tint = tint;
			call.ZShape = zShape;
			call.Rest = zFrame | xOffset | yOffset;
		});
	static char shapeBytes[16];
	static char paletteBytes[16];
	ConvertClass * const savedPalette = ParticleClass::AnimPalette;
	ParticleClass::AnimPalette = reinterpret_cast<ConvertClass *>(paletteBytes);
	type.BehavesLike = 0;
	particle.StartStateAI = 3;
	particle.Location = CoordStruct{64, 0, 800}; // AdjustForZ(800) is 1 with the factor 0
	Point2D const where{40, 50};
	particle.DrawIt(&where, &bounds);
	CheckIs("shape: no image, no draw", call.Calls, 0);
	type.Image = reinterpret_cast<SHPStruct *>(shapeBytes);
	particle.DrawIt(&where, &bounds);
	CheckIs("shape: drawn once", call.Calls, 1);
	Check("shape: onto DSurface::Temp through ANIM_PAL", call.Target == &screen
		&& call.Convert == reinterpret_cast<ConvertClass *>(paletteBytes));
	Check("shape: the type's image, frame vt_entry_1E8, at `location` within `bounds`",
		call.Shape == reinterpret_cast<SHPStruct *>(shapeBytes) && call.Frame == 3 && call.Where == &where
		&& call.Bounds == &bounds);
	CheckIs("shape: the flags", call.Flags, 0x2E00);
	CheckIs("shape: the depth -15 - AdjustForZ(GetZ())", call.ZAdjust, -16);
	Check("shape: the fixed arguments", call.Remap == 0 && call.ZGradient == 2 && call.Brightness == 1000
		&& call.Tint == 0 && call.ZShape == nullptr && call.Rest == 0);

	GameOptionsClass::Instance.DetailLevel = 2;
	struct Level {
		unsigned char translucency;
		unsigned flags;
	};
	Level const levels[] = {{0, 0x2E00}, {0x19, 0x2E02}, {0x32, 0x2E04}, {0x4B, 0x2E06}, {0x7F, 0x2E06},
		{0x20, 0x2E00}, {0x80, 0x2E00}};
	for (Level const & level : levels) {
		particle.Translucency = level.translucency;
		particle.DrawIt(&where, &bounds);
		char what[64];
		std::snprintf(what, sizeof what, "shape: detail 2, Translucency %d", level.translucency);
		CheckIs(what, call.Flags, level.flags);
	}
	GameOptionsClass::Instance.DetailLevel = 1;
	particle.Translucency = 0x4B;
	particle.DrawIt(&where, &bounds);
	CheckIs("shape: below detail 2 the translucency is not used", call.Flags, 0x2E00);
	int const shapes = call.Calls;
	GameOptionsClass::Instance.DetailLevel = 0;
	type.BehavesLike = 1;
	particle.DrawIt(&where, &bounds);
	CheckIs("detail 0: no smoke", call.Calls, shapes);
	type.BehavesLike = 2;
	particle.DrawIt(&where, &bounds);
	CheckIs("detail 0: fire is drawn", call.Calls, shapes + 1);

	ParticleClass::AnimPalette = savedPalette;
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
