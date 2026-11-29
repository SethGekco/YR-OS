#pragma once

// A snapshot stand-in for tests that run the chronosphere effect's twist
// (ChronoScreenEffect::Status 1 or 3, often only to keep Render short). In
// the game the effect runs only with the snapshot Start made, and the
// executable's DrawTwist reads it unchecked (a fault without one; FIX
// ChronoTwistNoSnapshot): such tests lend this one for their run. It is a
// 16-bit surface that never locks, so the twist draws nothing through it
// (only its unlock is made), as the earlier guard drew nothing. A test
// whose effect runs on to the end of phase 3 deletes the snapshot and must
// lend a heap one instead.

#include "graphics/surface.h"
#include "super/chronoscreeneffect.h"

struct W25fLockedSnapshot : Surface
{
	W25fLockedSnapshot() : Surface(4, 40) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
	int GetPitch() const override { return 8; }
};

// Lends a W25fLockedSnapshot as ChronoScreenEffect::Snapshot for its
// lifetime and puts back what was there.
struct W25fChronoSnapshot
{
	W25fChronoSnapshot() : Saved(ChronoScreenEffect::Snapshot) { ChronoScreenEffect::Snapshot = &Lent; }
	~W25fChronoSnapshot() { ChronoScreenEffect::Snapshot = Saved; }
	W25fChronoSnapshot(W25fChronoSnapshot const &) = delete;
	W25fChronoSnapshot & operator=(W25fChronoSnapshot const &) = delete;
	W25fLockedSnapshot Lent;
	Surface * Saved;
};
