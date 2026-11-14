#pragma once

// The base of the two movie players (RTTI MovieHandle, vtable 0x7EE124,
// 11 slots, every one _purecall 0x4C9150; YRpp WWMovieHandle). The VQA
// player VQMovieHandle (vtable 0x7EE0F4) and the Bink player
// BinkMovieHandle (0x7EE154) fill them; neither is converted, so every
// slot is pure here (tests/fakes.h has FakeMovieHandle). Slot names from
// YRpp's WWMovieHandleVTable; the comments say what the slot is asked for.
class MovieHandle
{
public:
	// Slot 0: the deleting destructor (the derived classes' 0x5C09B0 and
	// 0x5C0A30; MovieHandle's own slot is _purecall).
	virtual ~MovieHandle() = default;
	// Slot 1 (+0x04).
	virtual bool AdvanceFrame() = 0;
	// Slot 2 (+0x08).
	virtual bool Waiting() = 0;
	// Slot 3 (+0x0C).
	virtual void Pause(int pause) = 0;
	// Slot 4 (+0x10).
	virtual void Stop() = 0;
	// Slot 5 (+0x14).
	virtual bool FramesLeft() = 0;
	// Slot 6 (+0x18).
	virtual void SetPosition(int x, int y) = 0;
	// Slot 7 (+0x1C).
	virtual void SeekToFrame(int frame) = 0;
	// Slot 8 (+0x20).
	virtual void InitSubtitles() = 0;
	// Slot 9 (+0x24).
	virtual int Timing() = 0;
	// Slot 10 (+0x28): the current frame onto the screen (Game::BlitMovie).
	virtual void Blit() = 0;

	bool State = false; // +0x04  YRpp
	int Width = 0;      // +0x08  YRpp
	int Height = 0;     // +0x0C  YRpp
	void * Player = nullptr; // +0x10  YRpp; the Bink or VQA player's own handle
};
