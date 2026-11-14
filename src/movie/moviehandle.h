#pragma once

// The base of the two movie players (RTTI MovieHandle, vtable 0x7EE124,
// 11 slots, every one _purecall 0x4C9150; YRpp WWMovieHandle): the VQA
// player VQMovieHandle (vtable 0x7EE0F4, movie/vqmoviehandle.h) and the
// Bink player BinkMovieHandle (0x7EE154, movie/binkmoviehandle.h) fill
// them. Slot names from YRpp's WWMovieHandleVTable; the comments say what
// the slot is asked for. OwnerDraw::InitMovieHandle makes the players.

#include "core/basicstructures.h"

class Surface;

class MovieHandle
{
public:
	// Slot 0: the deleting destructor (the derived classes' 0x5C09B0 and
	// 0x5C0A30; MovieHandle's own slot is _purecall, its destructor
	// 0x5C0630 only puts its vtable back).
	virtual ~MovieHandle() = default;
	// Slot 1 (+0x04): the next frame is drawn (true when one was).
	virtual bool AdvanceFrame() = 0;
	// Slot 2 (+0x08): asked each game frame (Game::CallBack, the answer
	// dropped); Bink answers whether it is too early for the next frame.
	virtual bool Waiting() = 0;
	// Slot 3 (+0x0C): the movie pauses (true) or goes on.
	virtual void Pause(int pause) = 0;
	// Slot 4 (+0x10): the movie plays through (CurrentMovie meanwhile).
	virtual void Stop() = 0;
	// Slot 5 (+0x14): whether the movie has played out.
	virtual bool FramesLeft() = 0;
	// Slot 6 (+0x18): the movie's place on its surface.
	virtual void SetPosition(int x, int y) = 0;
	// Slot 7 (+0x1C): the movie goes to `frame`.
	virtual void SeekToFrame(int frame) = 0;
	// Slot 8 (+0x20): the subtitles' line callback is set (0x5BF390 gives
	// 0x5BF360, which shows a line in the message list).
	// MERGE: _purecall in the executable; tests/fakes.h's FakeMovieHandle
	// (the lower range's file) still overrides the no-argument spelling
	// below, so this slot answers that one meanwhile. Once the fake takes
	// the callback, this becomes `= 0` and InitSubtitles() goes.
	virtual void InitSubtitles(void * callback)
	{
		(void)callback;
		InitSubtitles();
	}
	// Slot 9 (+0x24): the movie's frame time.
	virtual int Timing() = 0;
	// Slot 10 (+0x28): the current frame onto the screen (Game::BlitMovie).
	virtual void Blit() = 0;
	// Not a slot of the executable (see slot 8): nothing by default.
	virtual void InitSubtitles() {}

	bool State = false; // +0x04  YRpp; (?) the game pauses while it plays (0x5BF390)
	int Width = 0;      // +0x08  YRpp
	int Height = 0;     // +0x0C  YRpp
	void * Player = nullptr; // +0x10  YRpp; the Bink or VQA player's own object
};

namespace OwnerDraw {

// (?) A movie player for the movie `name` on `surface` (YRpp's
// DSurface *; a __fastcall: the name in ECX, the surface in EDX): null
// without a surface or when Game::FindMovieFile finds no file. A ".BIK"
// file gets a BinkMovieHandle over a BinkPlayer on the surface (`rect` is
// not used; Width and Height are the movie's), anything else a
// VQMovieHandle over VQAPlayer::Create(file, surface, the whole picture,
// `rect` (null: the surface's rectangle, slot 30), volume 0xFF, no flip):
// null when that fails.
MovieHandle * InitMovieHandle(char const * name, Surface * surface, RectangleStruct * rect);

} // namespace OwnerDraw
