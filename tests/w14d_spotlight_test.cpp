// The spotlight's drawing and its eight brightening blitters (wave 14a,
// dialog pass).
// VERIFIES 0x5FF850 (SpotlightClass::Draw)
// VERIFIES 0x7DF191 (SpotlightBlend::Brighten555)
// VERIFIES 0x7DF0B4 (SpotlightBlend::Brighten556)
// VERIFIES 0x7DEEFA (SpotlightBlend::Brighten565)
// VERIFIES 0x7DEFD7 (SpotlightBlend::Brighten655)
// VERIFIES 0x7DF3C2 (SpotlightBlend::BrightenTable555)
// VERIFIES 0x7DF500 (SpotlightBlend::BrightenTable556)
// VERIFIES 0x7DF280 (SpotlightBlend::BrightenTable565)
// VERIFIES 0x7DF640 (SpotlightBlend::BrightenTable655)
//
// Expected pixels from a small Python model of the disassembly (the
// channel extraction, the carry-held add or the pmullw / paddusb steps,
// the packing with each routine's shifts and masks; for Draw the Drawing
// shifts of a 565 screen); one pixel of each is worked out by hand below.
#include "drawing/drawing.h"
#include "game/fpscounter.h"
#include "graphics/surface.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "spotlight/spotlightblend.h"
#include "spotlight/spotlightclass.h"
#include "tactical/tacticalclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

// Two rows of three pixels, four words apart (8 bytes), and their
// strengths four bytes apart; the fourth column is never touched.
struct Block
{
	unsigned short Pixels[8] = {0x1234, 0x8A51, 0xFFFF, 0xEEEE, 0x7BEF, 0x0421, 0x5555, 0xEEEE};
	unsigned char Strengths[8] = {0x00, 0x80, 0xFF, 0x77, 0x40, 0x01, 0x00, 0x77};
};

bool Same(Block const & block, std::vector<unsigned> const & expected)
{
	unsigned short const want[8] = {
		static_cast<unsigned short>(expected[0]), static_cast<unsigned short>(expected[1]),
		static_cast<unsigned short>(expected[2]), 0xEEEE, static_cast<unsigned short>(expected[3]),
		static_cast<unsigned short>(expected[4]), static_cast<unsigned short>(expected[5]), 0xEEEE};
	return std::memcmp(block.Pixels, want, sizeof(want)) == 0;
}

using Plain = void (*)(unsigned char const *, unsigned short *, int, int, int, int);
using Table = void (*)(unsigned char const *, unsigned short *, int, int, int, int, unsigned char const *);

bool RunPlain(Plain blit, std::vector<unsigned> const & expected)
{
	Block block;
	blit(block.Strengths, block.Pixels, 4, 8, 3, 2);
	return Same(block, expected);
}

bool RunTable(Table blit, unsigned char const * table, std::vector<unsigned> const & expected)
{
	Block block;
	blit(block.Strengths, block.Pixels, 4, 8, 3, 2, table);
	return Same(block, expected);
}

void TestBlitters()
{
	// 565, the pixel 0x8A51 under 0x80: red 0x88, green 0x48, blue 0x88
	// become 0xCC, 0x6C, 0xCC; packed 0x19 << 11 | 0x1B << 5 | 0x19.
	Check("565", RunPlain(SpotlightBlend::Brighten565, {0x1234, 0xCB79, 0xFFFF, 0x94D2, 0x0421, 0x5555}));
	Check("555", RunPlain(SpotlightBlend::Brighten555, {0x1234, 0x0F79, 0x7FFF, 0x7FF2, 0x0421, 0x5555}));
	Check("556", RunPlain(SpotlightBlend::Brighten556, {0x1234, 0xCB59, 0xFFFF, 0x94BA, 0x0421, 0x5555}));
	Check("655", RunPlain(SpotlightBlend::Brighten655, {0x1234, 0xCF79, 0xFFFF, 0x97F2, 0x0421, 0x5555}));

	// The table: entry p is p's low byte, its high byte, p * 7, 0xAA.
	std::vector<unsigned char> table(0x10000 * 4);
	for (unsigned p = 0; p < 0x10000; ++p) {
		table[p * 4 + 0] = static_cast<unsigned char>(p);
		table[p * 4 + 1] = static_cast<unsigned char>(p >> 8);
		table[p * 4 + 2] = static_cast<unsigned char>(p * 7);
		table[p * 4 + 3] = 0xAA;
	}
	// 565, 0x0421 under 1: bytes 0x21, 0x04, 0xE7 stay (x * 1 >> 8 is 0),
	// then >> 2: 8, 1, 0x39; 8 >> 1 | 1 << 5 | (0x39 << 10 & 0xF800).
	Check("table 565", RunTable(SpotlightBlend::BrightenTable565, table.data(),
		{0x1234, 0x566F, 0xFFFF, 0xACDF, 0xE024, 0x5555}));
	Check("table 555", RunTable(SpotlightBlend::BrightenTable555, table.data(),
		{0x1234, 0x2B2F, 0x7FFF, 0x567F, 0x7004, 0x5555}));
	Check("table 556 (six bits of byte 1)", RunTable(SpotlightBlend::BrightenTable556, table.data(),
		{0x1234, 0x5CDE, 0xFFFF, 0xA9BF, 0xE048, 0x5555}));
	// 655, 0xFFFF under 0xFF: bytes 0xFF, 0xFF, 0xF9 -> 0xFF, 0xFF, 0xFF,
	// >> 2: 0x3F each; 0x1F | (0x3F0 & 0x0A60) | 0xFC00 = 0xFE7F.
	Check("table 655 (the odd mask)", RunTable(SpotlightBlend::BrightenTable655, table.data(),
		{0x1234, 0x522F, 0xFE7F, 0xAA7F, 0xE404, 0x5555}));

	// FIX SpotlightBlendEmpty: no rows or no columns draw nothing (the
	// executable's do-while wraps and walks 2^32 past the blocks).
	if constexpr (Fixes::Enabled) {
		Block block;
		SpotlightBlend::Brighten565(block.Strengths, block.Pixels, 4, 8, 0, 2);
		SpotlightBlend::BrightenTable565(block.Strengths, block.Pixels, 4, 8, 3, 0, table.data());
		Check("empty blocks (FIX)", Same(block, {0x1234, 0x8A51, 0xFFFF, 0x7BEF, 0x0421, 0x5555}));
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
		Reset();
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
		SpotlightClass::PixelLayout = -1;
		SpotlightClass::DrawBuffer = nullptr;
		FPSCounter::CurrentFrameRate = 0;
		FPSCounter::ReducedEffects = false;
		Detail::MinFrameRate = 0;
	}

	unsigned short & Pixel(int x, int y) { return static_cast<unsigned short *>(Temp.Buffer.Block)[y * 300 + x]; }
	unsigned char & Strength(int x, int y) { return static_cast<unsigned char *>(Picture.Buffer.Block)[y * 256 + x]; }

	// Every screen pixel 0x7BEF, the four test pixels set apart.
	void Reset()
	{
		for (int i = 0; i < 300 * 200; ++i) {
			static_cast<unsigned short *>(Temp.Buffer.Block)[i] = 0x7BEF;
		}
		Pixel(128, 64) = 0x1234;
		Pixel(129, 64) = 0x8A51;
	}
};

void TestDraw()
{
	Scene scene;
	scene.Strength(0, 0) = 0x80;     // over (0, 0) of the screen
	scene.Strength(1, 0) = 0xFF;
	scene.Strength(254, 126) = 0x40; // the last pixel drawn
	scene.Strength(255, 0) = 0x80;   // outside the 255 x 127 drawn
	scene.Strength(0, 127) = 0x80;
	scene.Strength(128, 64) = 0x80;  // over the two test pixels
	scene.Strength(129, 64) = 0xFF;
	SpotlightClass::SurfaceCache[5] = &scene.Picture;

	SpotlightClass light(CoordStruct{0, 0, 0}, 64); // radius 0: RadiusScale 5 * 64 / 64 = picture 5
	auto drawn = [&scene](unsigned a, unsigned b, unsigned c, unsigned d) {
		return scene.Pixel(0, 0) == a && scene.Pixel(1, 0) == b && scene.Pixel(254, 126) == c && scene.Pixel(128, 64) == d
			&& scene.Pixel(255, 0) == 0x7BEF && scene.Pixel(0, 127) == 0x7BEF && scene.Pixel(2, 0) == 0x7BEF
			&& !scene.Temp.IsLocked() && !scene.Picture.IsLocked();
	};

	// The plain loops (PixelLayout -1): 0x7BEF under 0x80 is 0xB5D6
	// (red 0x78, green 0x7C, blue 0x78 times 384 >> 8: 0xB4, 0xBA, 0xB4;
	// 0x16 << 11 | 0x2E << 5 | 0x16).
	light.Draw();
	Check("plain loops", drawn(0xB5D6, 0xEFBD, 0x94D2, 0x1B3E) && scene.Pixel(129, 64) == 0xFC7F);

	scene.Reset();
	light.DisableFlags = 1;
	light.Draw();
	Check("flag 1 darkens", drawn(0x39E7, 0x0000, 0x5AEB, 0x090A) && scene.Pixel(129, 64) == 0x0000);

	scene.Reset();
	light.DisableFlags = 2;
	light.Draw();
	Check("flag 2 keeps red", drawn(0x7DD6, 0x7FBD, 0x7CD2, 0x133E) && scene.Pixel(129, 64) == 0x8C7F);

	scene.Reset();
	light.DisableFlags = 4;
	light.Draw();
	Check("flag 4 keeps green", drawn(0xB3F6, 0xEBFD, 0x93F2, 0x1A3E) && scene.Pixel(129, 64) == 0xFA5F);

	scene.Reset();
	light.DisableFlags = 8;
	light.Draw();
	Check("flag 8 keeps blue", drawn(0xB5CF, 0xEFAF, 0x94CF, 0x1B34) && scene.Pixel(129, 64) == 0xFC71);

	// Layout 2 without the table: Brighten565, the same pixels as the
	// plain loops on this screen.
	scene.Reset();
	light.DisableFlags = 0;
	SpotlightClass::PixelLayout = 2;
	light.Draw();
	Check("layout 2: Brighten565", drawn(0xB5D6, 0xEFBD, 0x94D2, 0x1B3E));

	// Layout 2 with the table (every entry 0x10, 0x20, 0x30): 0x10, 0x20,
	// 0x30 under 0x80 are 0x18, 0x30, 0x48; >> 2: 6, 0xC, 0x12;
	// 3 | 0xC << 5 | 0x12 << 10 & 0xF800 = 0x4983.
	std::vector<unsigned char> table(0x10000 * 4);
	for (unsigned p = 0; p < 0x10000; ++p) {
		table[p * 4 + 0] = 0x10;
		table[p * 4 + 1] = 0x20;
		table[p * 4 + 2] = 0x30;
	}
	SpotlightClass::DrawBuffer = table.data();
	scene.Reset();
	light.Draw();
	Check("layout 2 with the table: BrightenTable565", scene.Pixel(0, 0) == 0x4983 && scene.Pixel(2, 0) == 0x7BEF);
	SpotlightClass::DrawBuffer = nullptr;
	SpotlightClass::PixelLayout = -1;

	// Clipped: the spot at (100, 60) puts the circle's corner at (-28, -4);
	// the screen's (0, 0) takes the picture's (28, 4).
	scene.Reset();
	scene.Strength(28, 4) = 0xFF;
	scene.Pixel(0, 0) = 0x8A51;
	scene.Tactical.TacticalPos = Point2D{-100, -60};
	light.Draw();
	Check("clipped at the corner", scene.Pixel(0, 0) == 0xFC7F && scene.Pixel(1, 0) == 0x7BEF
		&& scene.Pixel(226, 122) == 0x94D2 && !scene.Temp.IsLocked());
	scene.Strength(28, 4) = 0;
	scene.Tactical.TacticalPos = Point2D{-128, -64};

	// Off the view: nothing (CoordsToClient false).
	scene.Reset();
	scene.Tactical.TacticalPos = Point2D{2000, 0};
	light.Draw();
	Check("off the view", scene.Pixel(0, 0) == 0x7BEF);
	scene.Tactical.TacticalPos = Point2D{-128, -64};

	// Fog of war: IsLocationFogged answers false, so it is drawn.
	scene.Reset();
	scene.Scenario.SpecialFlags = static_cast<unsigned>(ScenarioFlag::FogOfWar);
	light.Draw();
	Check("fog of war, not fogged", scene.Pixel(0, 0) == 0xB5D6);
	scene.Scenario.SpecialFlags = 0;

	// The frame-rate gate: below the minimum nothing is drawn without
	// the flags 2, 4, 8 (and ReducedEffects is set on the way); with flag
	// 2 the gate is not asked.
	scene.Reset();
	Detail::MinFrameRate = 10;
	FPSCounter::CurrentFrameRate = 5;
	light.Draw();
	Check("below the frame rate", scene.Pixel(0, 0) == 0x7BEF && FPSCounter::ReducedEffects);
	light.DisableFlags = 1;
	light.Draw();
	Check("flag 1 alone is still gated", scene.Pixel(0, 0) == 0x7BEF);
	light.DisableFlags = 2;
	light.Draw();
	Check("flag 2 skips the gate", scene.Pixel(0, 0) == 0x7DD6);
	light.DisableFlags = 0;
	Detail::MinFrameRate = 0;
	FPSCounter::CurrentFrameRate = 0;
	FPSCounter::ReducedEffects = false;

	// The picture index: radius 14 is RadiusScale 63, Size 64 -> 63; Size
	// 13 at radius 0 -> 65 / 64 = 1; Size 100 at radius 14 -> 98, past
	// the 74 (with the fix nothing); no picture there: with the fix
	// nothing.
	BSurface other{256, 128, 1, nullptr};
	std::memset(other.Buffer.Block, 0x80, 256 * 128);
	SpotlightClass::SurfaceCache[63] = &other;
	SpotlightClass::SurfaceCache[1] = &other;
	scene.Reset();
	light.MovementRadius = 14;
	light.Draw();
	Check("radius 14: picture 63", scene.Pixel(2, 0) == 0xB5D6);
	scene.Reset();
	light.MovementRadius = 0;
	light.Size = 13;
	light.Draw();
	Check("size 13: picture 1", scene.Pixel(2, 0) == 0xB5D6);
	if constexpr (Fixes::Enabled) {
		// (The executable calls through what it finds there.)
		scene.Reset();
		light.MovementRadius = 14;
		light.Size = 100;
		light.Draw();
		Check("picture 98: nothing (fix)", scene.Pixel(2, 0) == 0x7BEF);
		scene.Reset();
		light.Size = 60; // 63 * 60 / 64 = 59: not made
		light.Draw();
		Check("no picture: nothing (fix)", scene.Pixel(2, 0) == 0x7BEF);
	}
}

} // namespace

int main()
{
	TestBlitters();
	TestDraw();
	if (failures != 0) {
		std::printf("w14d_spotlight_test: %d failure(s)\n", failures);
		return 1;
	}
	std::printf("w14d_spotlight_test: all passed\n");
	return 0;
}
