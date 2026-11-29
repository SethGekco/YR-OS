// The chronosphere effect's twist of the screen (wave 12b, middle range).
// VERIFIES 0x53BBA0 (ChronoScreenEffect::DrawTwist (?))
// VERIFIES 0x53C0A0 (ChronoScreenEffect::DrawTwist565 (?))
//
// Expected values by hand from the disassembly. Math's float-table sine
// and cosine (0x4CB150, 0x4CB1A0, converted in wave 13a and separately
// verified) are the real ones: the twist from angle 0 is the identity
// (cos 1, sin 0, both exact in the table); the pixels of one step of the
// twist come from a small Python model of the table lookups (no source
// point within 0.0005 of a pixel edge except the exact ones). The
// snapshot is 4 x 35 (the 32-pixel strip left out: 4 x 3 pixels, half
// sizes 2 and 1, the corner's squared distance 5) with rows of 6 pixels;
// the composite surface has rows of 5 pixels (one skipped).
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "runtime/fixes.h"
#include "runtime/math.h"
#include "super/chronoscreeneffect.h"

#include <cmath>
#include <cstdio>
#include <string>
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

// A 16-bit memory surface whose rows are `pitch` pixels long.
struct Pixels : Surface
{
	Pixels(int width, int height, int pitch) : Surface(width, height), Pitch(pitch), Data(pitch * height, 0) {}
	void * Lock(int x, int y) override
	{
		LockedAt = x + y;
		return Fails ? nullptr : Data.data();
	}
	bool Unlock() override
	{
		++Unlocks;
		return true;
	}
	int GetBytesPerPixel() const override { return 2; }
	int GetPitch() const override { return Pitch * 2; }
	unsigned short & At(int column, int row) { return Data[row * Pitch + column]; }
	int Pitch;
	std::vector<unsigned short> Data;
	bool Fails = false;
	int LockedAt = -1;
	int Unlocks = 0;
};

// The float nearest `value` toward zero (positive values).
float Chopped(double value)
{
	float result = static_cast<float>(value);
	if (static_cast<double>(result) > value) {
		result = std::nextafter(result, 0.0f);
	}
	return result;
}

struct Screen
{
	Screen() : Snapshot(4, 35, 6), Composite(5, 3, 5)
	{
		ChronoScreenEffect::Snapshot = &Snapshot;
		DSurface::Composite = &Composite;
		for (unsigned short & pixel : Composite.Data) {
			pixel = 0xBEEF;
		}
	}
	~Screen()
	{
		ChronoScreenEffect::Snapshot = nullptr;
		DSurface::Composite = nullptr;
		Drawing::ColorMode = -1;
	}
	// Every pixel of the snapshot its own colour: row r, column c holds
	// 0x100 * r + c + 1.
	void Numbered()
	{
		for (int r = 0; r < 35; ++r) {
			for (int c = 0; c < 6; ++c) {
				Snapshot.At(c, r) = static_cast<unsigned short>(0x100 * r + c + 1);
			}
		}
	}
	void Fill(unsigned short colour)
	{
		for (unsigned short & pixel : Snapshot.Data) {
			pixel = colour;
		}
	}
	bool AllTargets(unsigned short colour)
	{
		bool ok = true;
		for (int r = 0; r < 3; ++r) {
			for (int c = 0; c < 4; ++c) {
				ok = ok && Composite.At(c, r) == colour;
			}
			ok = ok && Composite.At(4, r) == 0xBEEF; // the skipped pixel
		}
		return ok;
	}
	Pixels Snapshot;
	Pixels Composite;
};

// --- 0x53BBA0 ---------------------------------------------------------------

void TestIdentity()
{
	Screen screen;
	screen.Numbered();
	// Forward with Duration = FullDuration: no step, no fade.
	ChronoScreenEffect::FullDuration = 4;
	ChronoScreenEffect::Duration = 4;
	ChronoScreenEffect::TwistAngle = 9.0f;
	ChronoScreenEffect::TwistSpeed = 9.0f;
	Drawing::ColorMode = 0;
	ChronoScreenEffect::DrawTwist(false);
	Check("identity: the twist from 0", ChronoScreenEffect::TwistAngle == 0.0f && ChronoScreenEffect::TwistSpeed == 0.0f);
	bool ok = true;
	for (int r = 0; r < 3; ++r) {
		for (int c = 0; c < 4; ++c) {
			ok = ok && screen.Composite.At(c, r) == 0x100 * r + c + 1;
		}
		ok = ok && screen.Composite.At(4, r) == 0xBEEF;
	}
	Check("identity: each pixel its own, the row ends skipped", ok);
	Check("identity: the table's cosine and sine of 0", Math::cosf(0.0f) == 1.0f && Math::sinf(0.0f) == 0.0f);
	Check("identity: both locked at (0, 0), both unlocked", screen.Snapshot.LockedAt == 0 && screen.Composite.LockedAt == 0
		&& screen.Snapshot.Unlocks == 1 && screen.Composite.Unlocks == 1);
}

void TestOneStep()
{
	Screen screen;
	screen.Numbered();
	// One step: speed and angle 0.002 (stored toward zero), no fade yet
	// (1 * 255 / 300 = 0).
	ChronoScreenEffect::FullDuration = 300;
	ChronoScreenEffect::Duration = 299;
	Drawing::ColorMode = 0;
	ChronoScreenEffect::DrawTwist(false);
	float const step = Chopped(0.002);
	Check("one step: the speed and the angle", ChronoScreenEffect::TwistSpeed == step && ChronoScreenEffect::TwistAngle == step);
	// (x, y) = (column - 2, row - 1); the angle is (5 (1 - (x x + y y) / 5))^2
	// times the step: 0 at the corners (-2, -1) and (-2, 1), 25 steps at
	// the centre. The small turns move the source point across a pixel
	// edge where it sat on one: the pixel (column 1, row 0) reads
	// x = 0.9825 (column 0), the pixel (3, 0) y = -0.0175 (row 0, toward
	// zero), the pixel (3, 1) x = 2.9995 and y = 0.9678.
	unsigned short const expected[3][4] = {
		{0x001, 0x001, 0x002, 0x003},
		{0x101, 0x102, 0x103, 0x003},
		{0x201, 0x202, 0x103, 0x104},
	};
	bool ok = true;
	for (int r = 0; r < 3; ++r) {
		for (int c = 0; c < 4; ++c) {
			ok = ok && screen.Composite.At(c, r) == expected[r][c];
		}
	}
	Check("one step: the pixels turned, clamped to the rectangle", ok);
}

void TestFades()
{
	Screen screen;
	// Forward, 2 of 4 frames: alpha 2 * 255 / 4 = 127.
	ChronoScreenEffect::FullDuration = 4;
	ChronoScreenEffect::Duration = 2;
	// 5-5-5: black becomes 31 * 127 >> 8 = 15 in each channel.
	screen.Fill(0x0000);
	Drawing::ColorMode = 0;
	ChronoScreenEffect::DrawTwist(false);
	Check("fade 5-5-5: black", screen.AllTargets(0x3DEF));
	// Red 31, green 0, blue 10: 31, 15, 10 + (21 * 127 >> 8) = 20.
	screen.Fill(0x7C0A);
	ChronoScreenEffect::DrawTwist(false);
	Check("fade 5-5-5: a colour", screen.AllTargets(0x7DF4));
	// Mode 1 reads 5-5-6: 15 << 11 | 15 << 6 | (63 * 127 >> 8 = 31).
	screen.Fill(0x0000);
	Drawing::ColorMode = 1;
	ChronoScreenEffect::DrawTwist(false);
	Check("fade mode 1: black as 5-5-6", screen.AllTargets(0x7BDF));
	// Mode 2, 5-6-5: 15 << 11 | 31 << 5 | 15.
	Drawing::ColorMode = 2;
	ChronoScreenEffect::DrawTwist(false);
	Check("fade mode 2: black as 5-6-5", screen.AllTargets(0x7BEF));
	// White stays white.
	screen.Fill(0xFFFF);
	ChronoScreenEffect::DrawTwist(false);
	Check("fade mode 2: white", screen.AllTargets(0xFFFF));
	// Back, 3 frames left of 4: 3 steps, alpha 765 / 4 = 191; black in
	// 5-5-5 becomes 31 * 191 >> 8 = 23.
	screen.Fill(0x0000);
	Drawing::ColorMode = 0;
	ChronoScreenEffect::Duration = 3;
	ChronoScreenEffect::DrawTwist(true);
	Check("fade back: black", screen.AllTargets(0x5EF7));
	Check("fade back: three steps", ChronoScreenEffect::TwistSpeed > 0.0059f && ChronoScreenEffect::TwistSpeed < 0.0061f);
}

void TestNothingDrawn()
{
	Screen screen;
	ChronoScreenEffect::FullDuration = 4;
	ChronoScreenEffect::Duration = 2;
	ChronoScreenEffect::TwistAngle = 9.0f;
	Drawing::ColorMode = 0;
	// The composite surface does not lock: nothing worked out, both
	// unlocked all the same.
	screen.Composite.Fails = true;
	ChronoScreenEffect::DrawTwist(false);
	Check("no lock: nothing drawn", screen.AllTargets(0xBEEF)
		&& ChronoScreenEffect::TwistAngle == 9.0f && screen.Snapshot.Unlocks == 1 && screen.Composite.Unlocks == 1);
	screen.Composite.Fails = false;
	screen.Snapshot.Fails = true;
	ChronoScreenEffect::DrawTwist(true);
	Check("no snapshot lock: nothing drawn", screen.AllTargets(0xBEEF)
		&& screen.Snapshot.Unlocks == 2 && screen.Composite.Unlocks == 2);
	// No snapshot at all: the executable reads it unchecked (a fault);
	// only the fix does nothing (FIX ChronoTwistNoSnapshot).
	if constexpr (Fixes::Enabled) {
		ChronoScreenEffect::Snapshot = nullptr;
		ChronoScreenEffect::DrawTwist(false);
		Check("no snapshot: nothing", screen.Composite.Unlocks == 2);
	}
}

// --- 0x53C0A0 ---------------------------------------------------------------

void TestTwist565()
{
	ChronoScreenEffect::TwistAngle = 0.0f;
	// Two rows of three, the source rows 4 long, the target rows 5 long
	// (2 skipped).
	unsigned short source[2 * 4];
	for (int i = 0; i < 8; ++i) {
		source[i] = static_cast<unsigned short>(0x800 * i); // red i
	}
	unsigned short target[2 * 5];
	for (unsigned short & pixel : target) {
		pixel = 0xBEEF;
	}
	// Alpha 0x10000 + 0 is 0 in its low 16 bits: no fade; the identity.
	ChronoScreenEffect::DrawTwist565(target, source, 0x10000u, 3, 2, 2, 4);
	Check("565: the identity, the rows skipped", target[0] == source[0] && target[1] == source[1] && target[2] == source[2]
		&& target[3] == 0xBEEF && target[4] == 0xBEEF && target[5] == source[4] && target[6] == source[5]
		&& target[7] == source[6] && target[8] == 0xBEEF);
	// Alpha 128: red 1 becomes 1 + (30 * 128 >> 8) = 16, green 0 becomes
	// 63 * 128 >> 8 = 31, blue 15.
	ChronoScreenEffect::DrawTwist565(target, source, 128, 3, 2, 2, 4);
	Check("565: the fade", target[1] == ((16 << 11) | (31 << 5) | 15));
	// Nothing for no rows or no columns.
	unsigned short const before = target[1];
	target[1] = 0xBEEF;
	ChronoScreenEffect::DrawTwist565(target, source, 128, 0, 2, 2, 4);
	ChronoScreenEffect::DrawTwist565(target, source, 128, 3, 0, 2, 4);
	Check("565: nothing for an empty rectangle", target[1] == 0xBEEF);
	target[1] = before;
}

} // namespace

int main()
{
	TestIdentity();
	TestOneStep();
	TestFades();
	TestNothingDrawn();
	TestTwist565();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
