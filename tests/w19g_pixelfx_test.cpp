// The glints of water and ore (wave 19g): PixelFXClass and Render's pass
// that draws them, TacticalClass::DrawPixelEffects, on the wave 10a world.
//
// Expected values by hand from the disassembly. rand (0x7CB4AA, a pending
// seam) answers the values a test queues (0 once they run out) and counts
// its calls. The kinds' table (0x8367C8): kind 0 peaks {158, 158, 224},
// base {40, 40, 80}, 5 bits of jitter, wait mask 4095, rate 3 .. 12; kind 1
// peaks {255, 255, 240}, base {176, 144, 0}, no jitter, rate 15 .. 30.
// The colour is (peak * share + base * (4096 - share)) >> 12, the share
// the phase's low 12 bits (counted down from 4096 in its second half).
// For the pass: the view is {0, 20, 640, 400} at TacticalPos {-320, 0};
// cell (4, 5)'s tile rectangle is {260, 170, 60, 30} (its middle (290,
// 185)); the pixel is packed 5-6-5 (red << 11, green << 5, blue).
// VERIFIES 0x631D40
// VERIFIES 0x631E10
// VERIFIES 0x631E30
// VERIFIES 0x631E50
// VERIFIES 0x631EE0
// VERIFIES 0x6D7840
#include "w10a_world.h"

#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "game/fpscounter.h"
#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "platform/time.h"
#include "runtime/pending.h"
#include "tactical/pixelfxclass.h"
#include "tactical/tacticalclass.h"

#include <cstdio>
#include <deque>

using namespace W10a;

namespace {

std::deque<int> queued;
int rands = 0;

void Queue(std::initializer_list<int> values)
{
	queued.assign(values.begin(), values.end());
	rands = 0;
}

bool Colour(PixelFXClass const & fx, int red, int green, int blue)
{
	return fx.Color[0] == red && fx.Color[1] == green && fx.Color[2] == blue;
}

void TestGlint()
{
	// Kind 0 from rands 0xABC (offset 60 - 31, 21 - 15), 0x1234 (the peaks
	// less 20, 0x91 & 31 = 17 and 4), 25 (rate 25 % 10 + 3) and 0x1005
	// (wait 5).
	Queue({0xABC, 0x1234, 25, 0x1005});
	PixelFXClass fx(0);
	Check("reset: four rands", rands == 4);
	Check("reset: the offset", fx.OffsetX == 29 && fx.OffsetY == 6);
	Check("reset: the peaks less the jitter", fx.Peak[0] == 138 && fx.Peak[1] == 141 && fx.Peak[2] == 220);
	Check("reset: base and colour the kind's base", fx.Base[0] == 40 && fx.Base[1] == 40 && fx.Base[2] == 80
		&& Colour(fx, 40, 40, 80) && fx.Phase == 0);
	Check("reset: rate and wait", fx.Rate == 8 && fx.Delay == 5);

	// The wait: 5 - 3 is still 2; 2 more reach 0; below 0 is held at 0.
	Check("wait: not yet", !fx.Wait(3) && fx.Delay == 2);
	Check("wait: over", fx.Wait(2) && fx.Delay == 0);
	fx.Delay = 4;
	Check("wait: over, held at 0", fx.Wait(10) && fx.Delay == 0);

	// Phase 800: share 800 of 4096: (138 * 800 + 40 * 3296) >> 12 = 59,
	// 59, (220 * 800 + 80 * 3296) >> 12 = 107.
	fx.Update(100);
	Check("update: rising", fx.Phase == 800 && Colour(fx, 59, 59, 107));
	// Phase 4000: 135, 138, 216.
	fx.Update(400);
	Check("update: near the peak", fx.Phase == 4000 && Colour(fx, 135, 138, 216));
	// Phase 4800: the second half, share 4096 - 704 = 3392: 121, 123, 195.
	fx.Update(100);
	Check("update: falling", fx.Phase == 4800 && Colour(fx, 121, 123, 195));
	// Held at 0x2000: share 0, the base.
	fx.Update(1000);
	Check("update: at the end the base", fx.Phase == 0x2000 && Colour(fx, 40, 40, 80));

	// Kind 1: no jitter, three rands: offset from 0x3F (32, -14), rate 37
	// % 16 + 15 = 20, wait 0x2FFF & 4095.
	Queue({0x3F, 37, 0x2FFF});
	fx.Reset(1);
	Check("reset kind 1: three rands", rands == 3);
	Check("reset kind 1", fx.OffsetX == 32 && fx.OffsetY == -14 && fx.Peak[0] == 255 && fx.Peak[1] == 255
		&& fx.Peak[2] == 240 && Colour(fx, 176, 144, 0) && fx.Rate == 20 && fx.Delay == 0xFFF && fx.Phase == 0);

	// The default constructor is kind 0.
	Queue({});
	PixelFXClass plain;
	Check("default: kind 0", rands == 4 && plain.Peak[0] == 158 && plain.Peak[2] == 224 && plain.Rate == 3
		&& plain.OffsetX == -31 && plain.OffsetY == -15 && plain.Delay == 0);
}

World * world = nullptr;

// The pixel of the 16-bit surface at (x, y).
unsigned short Pixel(BSurface & surface, int x, int y)
{
	unsigned short const * const bits = static_cast<unsigned short const *>(surface.Lock(0, 0));
	unsigned short const value = bits[y * 640 + x];
	surface.Unlock();
	return value;
}

void Step()
{
	// 5 s since the last step: the step is held at 1,000 ms.
	TacticalClass::PixelFXClock = Platform_TimeGetTime() - 5000u;
}

void TestPass()
{
	TacticalClass & tactical = world->Tactical;
	BSurface surface(640, 420);
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &surface;
	CellClass & cell = world->At(4, 5);
	cell.Land = LandType::Water;
	cell.AltFlags = static_cast<unsigned>(AltCellFlag::Mapped) | static_cast<unsigned>(AltCellFlag::NoFog);
	RectangleStruct const area{282, 160, 28, 20};

	// A glint made for the cell (kind 0, every rand 0: offset (-31, -15),
	// the peaks, rate 3, no wait); 1,000 ms: phase 3000, share 3000:
	// (158 * 3000 + 40 * 1096) >> 12 = 126, 126, (224 * 3000 + 80 * 1096)
	// >> 12 = 185, packed (126 >> 3) << 11 | (126 >> 2) << 5 | 185 >> 3 =
	// 0x7BF7 at (290 - 31, 185 - 15).
	Queue({});
	Step();
	tactical.DrawPixelEffects(&area, &DSurface::ViewBounds);
	PixelFXClass * const glint = cell.PixelFX;
	Check("pass: a glint made", glint != nullptr && rands == 4);
	Check("pass: stepped and drawn", glint != nullptr && glint->Phase == 3000 && Pixel(surface, 259, 170) == 0x7BF7);
	Check("pass: only there", Pixel(surface, 258, 170) == 0 && Pixel(surface, 260, 170) == 0);

	// Again: phase 6000, share 4096 - 1904 = 2192: 103, 103, 157: 0x6333.
	Step();
	tactical.DrawPixelEffects(&area, &DSurface::ViewBounds);
	Check("pass: the same glint, falling", cell.PixelFX == glint && glint->Phase == 6000 && rands == 4
		&& Pixel(surface, 259, 170) == 0x6333);
	// Held at 0x2000: the base 40, 40, 80: 0x294A.
	Step();
	tactical.DrawPixelEffects(&area, &DSurface::ViewBounds);
	Check("pass: at the end the base", glint->Phase == 0x2000 && Pixel(surface, 259, 170) == 0x294A);
	// Then it starts again (Reset: four rands) and steps at once.
	Step();
	tactical.DrawPixelEffects(&area, &DSurface::ViewBounds);
	Check("pass: reset and stepped", cell.PixelFX == glint && rands == 8 && glint->Phase == 3000
		&& Pixel(surface, 259, 170) == 0x7BF7);

	// Outside the clip: stepped by its wait only, not drawn.
	RectangleStruct const left{0, 20, 259, 400};
	surface.Fill(0);
	glint->Delay = 0;
	Step();
	tactical.DrawPixelEffects(&area, &left);
	Check("pass: outside the clip", glint->Phase == 3000 && glint->Delay == 0 && Pixel(surface, 259, 170) == 0);

	// Waiting: the wait counts down (1,000 of 1,500), nothing drawn.
	glint->Delay = 1500;
	Step();
	tactical.DrawPixelEffects(&area, &DSurface::ViewBounds);
	Check("pass: waiting", glint->Delay == 500 && glint->Phase == 3000 && Pixel(surface, 259, 170) == 0);
	glint->Delay = 0;

	// Not for a cell with an object, one under the fog, a shrouded one, one
	// with bit 12 of Flags, one of plain ground.
	auto const untouched = [&](char const * what) {
		Step();
		tactical.DrawPixelEffects(&area, &DSurface::ViewBounds);
		Check(what, glint->Phase == 3000 && Pixel(surface, 259, 170) == 0);
	};
	ObjectClass * const object = reinterpret_cast<ObjectClass *>(&cell);
	cell.FirstObject = object;
	untouched("pass: not under an object");
	cell.FirstObject = nullptr;
	cell.AltFlags = static_cast<unsigned>(AltCellFlag::Mapped);
	untouched("pass: not in the fog");
	cell.AltFlags = static_cast<unsigned>(AltCellFlag::NoFog);
	untouched("pass: not shrouded");
	cell.AltFlags = static_cast<unsigned>(AltCellFlag::Mapped) | static_cast<unsigned>(AltCellFlag::NoFog);
	cell.Flags = 0x1000;
	untouched("pass: not with bit 12");
	cell.Flags = 0;
	cell.Land = LandType::Clear;
	untouched("pass: not on plain ground");
	cell.Land = LandType::Water;

	// Nothing at all at detail level 0, on an 8-bit surface, below the
	// lowest frame rate, or when the surface does not lock (the clock is
	// left alone each time).
	GameOptionsClass::Instance.DetailLevel = 0;
	unsigned const clock = Platform_TimeGetTime() - 5000u;
	TacticalClass::PixelFXClock = clock;
	tactical.DrawPixelEffects(&area, &DSurface::ViewBounds);
	Check("pass: detail level 0", glint->Phase == 3000 && TacticalClass::PixelFXClock == clock);
	GameOptionsClass::Instance.DetailLevel = 2;
	BSurface bytes(640, 420, 1, nullptr);
	DSurface::Temp = &bytes;
	tactical.DrawPixelEffects(&area, &DSurface::ViewBounds);
	Check("pass: 8-bit", glint->Phase == 3000 && TacticalClass::PixelFXClock == clock);
	DSurface::Temp = &surface;
	unsigned const savedMin = Detail::MinFrameRate;
	Detail::MinFrameRate = 30;
	FPSCounter::CurrentFrameRate = 29;
	tactical.DrawPixelEffects(&area, &DSurface::ViewBounds);
	Check("pass: below the frame rate", glint->Phase == 3000 && TacticalClass::PixelFXClock == clock);
	Detail::MinFrameRate = savedMin;
	FPSCounter::CurrentFrameRate = 0;
	FPSCounter::ReducedEffects = false;

	delete cell.PixelFX;
	cell.PixelFX = nullptr;
	cell.AltFlags = 0;
	cell.Land = LandType::Clear;
	DSurface::Temp = savedTemp;
}

} // namespace

int main()
{
	Pending::Handler rand(0x7CB4AA, []() {
		++rands;
		if (queued.empty()) {
			return 0;
		}
		int const value = queued.front();
		queued.pop_front();
		return value;
	});
	TestGlint();

	static World theWorld;
	world = &theWorld;
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{0, 20, 640, 400};
	theWorld.Tactical.TacticalPos = Point2D{-320, 0};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	GameOptionsClass::Instance.DetailLevel = 2;
	TestPass();

	DSurface::ViewBounds = savedView;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
