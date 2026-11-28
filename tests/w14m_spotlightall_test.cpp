// VERIFIES 0x5FFFA0 (SpotlightClass::DrawAll)
//
// Wave 14b, middle range: every spotlight drawn, the last first. Two
// spotlights over the same screen pixel, one darkening (DisableFlags 1)
// and one brightening, show the order: 0x7BEF under strength 0x80 is
// 0x5AEB brightened then darkened, 0x52CA the other way round (a small
// Python model of Draw's plain loops on a 565 screen, the loops verified
// in w14d_spotlight_test). The scene is that test's.
#include "drawing/drawing.h"
#include "game/fpscounter.h"
#include "graphics/surface.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "spotlight/spotlightclass.h"
#include "tactical/tacticalclass.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

struct Scene
{
	TacticalClass Tactical{};
	ScenarioClass Scenario;
	BSurface Temp{300, 200};
	BSurface Picture{256, 128, 1, nullptr};

	Scene()
	{
		Tactical.TacticalPos = Point2D{-128, -64}; // the spot (0, 0, 0) lands on (128, 64)
		TacticalClass::view_bound = RectangleStruct{0, 0, 640, 400};
		TacticalClass::Instance = &Tactical;
		ScenarioClass::Instance = &Scenario;
		DSurface::ViewBounds = RectangleStruct{0, 0, 300, 200};
		DSurface::Temp = &Temp;
		std::memset(Picture.Buffer.Block, 0, 256 * 128);
		// A 565 screen.
		Drawing::RedShiftLeft = 11;
		Drawing::RedShiftRight = 3;
		Drawing::GreenShiftLeft = 5;
		Drawing::GreenShiftRight = 2;
		Drawing::BlueShiftLeft = 0;
		Drawing::BlueShiftRight = 3;
		for (int i = 0; i < 300 * 200; ++i) {
			static_cast<unsigned short *>(Temp.Buffer.Block)[i] = 0x7BEF;
		}
		// Over the screen's (0, 0).
		static_cast<unsigned char *>(Picture.Buffer.Block)[0] = 0x80;
		SpotlightClass::SurfaceCache[5] = &Picture;
	}

	~Scene()
	{
		TacticalClass::Instance = nullptr;
		ScenarioClass::Instance = nullptr;
		DSurface::Temp = nullptr;
		DSurface::ViewBounds = RectangleStruct{};
		TacticalClass::view_bound = RectangleStruct{};
		Drawing::RedShiftLeft = Drawing::RedShiftRight = 0;
		Drawing::GreenShiftLeft = Drawing::GreenShiftRight = 0;
		Drawing::BlueShiftLeft = Drawing::BlueShiftRight = 0;
		for (Surface *& surface : SpotlightClass::SurfaceCache) {
			surface = nullptr;
		}
		FPSCounter::CurrentFrameRate = 0;
		FPSCounter::ReducedEffects = false;
	}

	unsigned short & Pixel(int x, int y) { return static_cast<unsigned short *>(Temp.Buffer.Block)[y * 300 + x]; }
};

void TestDrawAll()
{
	Scene scene;

	// None: nothing.
	SpotlightClass::DrawAll();
	Check("draw all: no spotlights, nothing", scene.Pixel(0, 0) == 0x7BEF);

	// Radius 0, size 64: picture 5 (as in w14d_spotlight_test).
	SpotlightClass darkening(CoordStruct{0, 0, 0}, 64);
	darkening.DisableFlags = 1;
	SpotlightClass brightening(CoordStruct{0, 0, 0}, 64);
	Check("draw all: both listed", SpotlightClass::Array.Count == 2);
	SpotlightClass::DrawAll();
	Check("draw all: the last first (brightened, then darkened)", scene.Pixel(0, 0) == 0x5AEB);

	// A null entry: the executable calls Draw on it; with the fix it is
	// passed over, the others drawn.
	if constexpr (Fixes::Enabled) {
		scene.Pixel(0, 0) = 0x7BEF;
		SpotlightClass::Array.AddItem(nullptr);
		SpotlightClass::DrawAll();
		Check("draw all: a null entry passed over (fix)", scene.Pixel(0, 0) == 0x5AEB);
		SpotlightClass::Array.RemoveItem(SpotlightClass::Array.Count - 1);
	}
}

} // namespace

int main()
{
	TestDrawAll();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
