#pragma once

// The VQA movie player handle (RTTI-less, vtable 0x7EE0F4, 0x18 bytes;
// YRpp has no declaration, the name by behavior): a VQAPlayer
// (movie/vqaplayer.h) in MovieHandle::Player, played a frame at a time
// (the sidebar's in-game movies) or through (Stop).

#include "movie/moviehandle.h"

class VQAPlayer;

class VQMovieHandle : public MovieHandle
{
public:
	// Not a ledger function (0x5C0240; OwnerDraw::InitMovieHandle carries
	// it inline): Done cleared, the player kept, Width and Height the
	// movie's.
	explicit VQMovieHandle(VQAPlayer * player);

	// (?) The player's movie and subtitles are freed (VQAPlayer::Free in
	// line). Quirk: the player object itself is not freed.
	~VQMovieHandle() override;

	VQMovieHandle(VQMovieHandle const &) = delete;
	VQMovieHandle & operator=(VQMovieHandle const &) = delete;

	// (?) The movie's next frame (VQAPlayer::AdvanceFrame in line, Done
	// set at the end): false while the movie is paused, the player not
	// opened, or another VQA plays.
	bool AdvanceFrame() override;
	// (?) A bare ret in the executable: the answer is whatever EAX held
	// (its one caller drops it); false here.
	bool Waiting() override;
	// (?) The movie, when there is one, is paused or unpaused
	// (VQAClass::Pause / Unpause).
	void Pause(int pause) override;
	// (?) The movie plays through (VQAPlayer::Play with the mouse hidden,
	// no theme, skippable), this handle CurrentMovie meanwhile.
	void Stop() override;
	// (?) Done.
	bool FramesLeft() override;
	// (?) The player's Source moves to (x, y) and Area becomes Source.
	void SetPosition(int x, int y) override;
	// (?) The movie is reset and goes to `frame`.
	void SeekToFrame(int frame) override;
	// (?) The player's subtitles get `callback` (unchecked: a player
	// without subtitles passes null on).
	void InitSubtitles(void * callback) override;
	// (?) 0x21.
	int Timing() override;
	// (?) While a VQA plays: the alternate surface is cleared and shown
	// (GScreenClass::UpdatePrimarySurface without the mouse), then, unless
	// option 15 is set, CurrentVQA's Source of its target is copied to its
	// Area on the screen (at the window's corner).
	void Blit() override;

	bool Done = false; // +0x14  (?) set by VQAClass::AdvanceFrame at the movie's end
};
