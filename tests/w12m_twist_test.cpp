// The chronosphere effect's twist of the screen (wave 12b, middle range).
// VERIFIES 0x53BBA0 (ChronoScreenEffect::DrawTwist (?))
// VERIFIES 0x53C0A0 (ChronoScreenEffect::DrawTwist565 (?))
//
// Expected values by hand from the disassembly. Math's float-table sine
// and cosine (0x4CB150, 0x4CB1A0, the lower range's) are forwarding seams:
// their handlers record the angles they are given and answer fixed values,
// so the twist is the identity (cos 1, sin 0) or a quarter turn (cos 0,
// sin 1). The snapshot is 4 x 35 (the 32-pixel strip left out: 4 x 3
// pixels, half sizes 2 and 1, the corner's squared distance 5) with rows
// of 6 pixels; the composite surface has rows of 5 pixels (one skipped).
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "runtime/pending.h"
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

// The answers of the two table functions, and what they were asked.
struct Table
{
	Table()
		: Cosine(0x4CB1A0, [this](float a) {
			  Order += 'c';
			  Angles.push_back(a);
			  return Cos;
		  }),
		  Sine(0x4CB150, [this](float a) {
			  Order += 's';
			  SineAngles.push_back(a);
			  return Sin;
		  })
	{
	}
	float Cos = 1.0f;
	float Sin = 0.0f;
	std::string Order;
	std::vector<float> Angles;
	std::vector<float> SineAngles;
	Pending::Handler Cosine;
	Pending::Handler Sine;
};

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
	Table table;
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
	Check("identity: the cosine, then the sine, for every pixel, angle 0", table.Order == "cscscscscscscscscscscscs"
		&& table.Angles.size() == 12 && table.Angles[0] == 0.0f && table.Angles[6] == 0.0f && table.SineAngles[11] == 0.0f);
	Check("identity: both locked at (0, 0), both unlocked", screen.Snapshot.LockedAt == 0 && screen.Composite.LockedAt == 0
		&& screen.Snapshot.Unlocks == 1 && screen.Composite.Unlocks == 1);
}

void TestQuarterTurn()
{
	Screen screen;
	Table table;
	table.Cos = 0.0f;
	table.Sin = 1.0f;
	screen.Numbered();
	// One step: speed and angle 0.002 (stored toward zero), no fade yet
	// (1 * 255 / 300 = 0).
	ChronoScreenEffect::FullDuration = 300;
	ChronoScreenEffect::Duration = 299;
	Drawing::ColorMode = 0;
	ChronoScreenEffect::DrawTwist(false);
	float const step = Chopped(0.002);
	Check("quarter: one step", ChronoScreenEffect::TwistSpeed == step && ChronoScreenEffect::TwistAngle == step);
	// (x, y) = (column - 2, row - 1) reads (y + 2, 1 - x): row r, column c
	// reads row min(3 - c, 2), column r + 1.
	unsigned short const expected[3][4] = {
		{0x201 + 1, 0x201 + 1, 0x101 + 1, 0x001 + 1},
		{0x201 + 2, 0x201 + 2, 0x101 + 2, 0x001 + 2},
		{0x201 + 3, 0x201 + 3, 0x101 + 3, 0x001 + 3},
	};
	bool ok = true;
	for (int r = 0; r < 3; ++r) {
		for (int c = 0; c < 4; ++c) {
			ok = ok && screen.Composite.At(c, r) == expected[r][c];
		}
	}
	Check("quarter: the pixels turned, clamped to the rectangle", ok);
	// The corner (-2, -1) is at the full distance: t = 0, angle 0; the
	// centre (0, 0) has t = 5: angle 25 * 0.002, stored toward zero.
	Check("quarter: the corner's angle 0", table.Angles[0] == 0.0f);
	Check("quarter: the centre's angle 25 times the twist", table.Angles[6] == Chopped(25.0 * static_cast<double>(step))
		&& table.SineAngles[6] == table.Angles[6]);
}

void TestFades()
{
	Screen screen;
	Table table;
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
	Check("fades: the table asked for every pixel", table.Angles.size() == 6 * 12);
}

void TestNothingDrawn()
{
	Screen screen;
	Table table;
	ChronoScreenEffect::FullDuration = 4;
	ChronoScreenEffect::Duration = 2;
	ChronoScreenEffect::TwistAngle = 9.0f;
	Drawing::ColorMode = 0;
	// The composite surface does not lock: nothing worked out, both
	// unlocked all the same.
	screen.Composite.Fails = true;
	ChronoScreenEffect::DrawTwist(false);
	Check("no lock: nothing drawn", screen.AllTargets(0xBEEF) && table.Angles.empty()
		&& ChronoScreenEffect::TwistAngle == 9.0f && screen.Snapshot.Unlocks == 1 && screen.Composite.Unlocks == 1);
	screen.Composite.Fails = false;
	screen.Snapshot.Fails = true;
	ChronoScreenEffect::DrawTwist(true);
	Check("no snapshot lock: nothing drawn", screen.AllTargets(0xBEEF) && table.Angles.empty()
		&& screen.Snapshot.Unlocks == 2 && screen.Composite.Unlocks == 2);
	// No snapshot at all: nothing (the original reads it unchecked).
	ChronoScreenEffect::Snapshot = nullptr;
	ChronoScreenEffect::DrawTwist(false);
	Check("no snapshot: nothing", screen.Composite.Unlocks == 2);
}

// --- 0x53C0A0 ---------------------------------------------------------------

void TestTwist565()
{
	Table table;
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
		&& target[7] == source[6] && target[8] == 0xBEEF && table.Angles.size() == 6);
	// Alpha 128: red 1 becomes 1 + (30 * 128 >> 8) = 16, green 0 becomes
	// 63 * 128 >> 8 = 31, blue 15.
	ChronoScreenEffect::DrawTwist565(target, source, 128, 3, 2, 2, 4);
	Check("565: the fade", target[1] == ((16 << 11) | (31 << 5) | 15));
	// Nothing for no rows or no columns.
	table.Angles.clear();
	ChronoScreenEffect::DrawTwist565(target, source, 128, 0, 2, 2, 4);
	ChronoScreenEffect::DrawTwist565(target, source, 128, 3, 0, 2, 4);
	Check("565: nothing for an empty rectangle", table.Angles.empty());
}

} // namespace

int main()
{
	TestIdentity();
	TestQuarterTurn();
	TestFades();
	TestNothingDrawn();
	TestTwist565();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
