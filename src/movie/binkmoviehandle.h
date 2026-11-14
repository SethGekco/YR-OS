#pragma once

// The Bink movie player handle (vtable 0x7EE154, 0x14 bytes; YRpp has no
// declaration, the name by behavior): a BinkPlayer (movie/binkplayer.h)
// in MovieHandle::Player; every slot passes on to it.

#include "movie/moviehandle.h"

class BinkPlayer;

class BinkMovieHandle : public MovieHandle
{
public:
	// Not a ledger function (0x5C0510; OwnerDraw::InitMovieHandle carries
	// it inline): the player kept; with one, Width and Height are its
	// movie's.
	explicit BinkMovieHandle(BinkPlayer * player);

	// (?) The player, if any, is destroyed and deleted.
	~BinkMovieHandle() override;

	BinkMovieHandle(BinkMovieHandle const &) = delete;
	BinkMovieHandle & operator=(BinkMovieHandle const &) = delete;

	// (?) BinkPlayer::Update.
	bool AdvanceFrame() override;
	// (?) BinkPlayer::CheckFrameDue's answer (BinkWait's) as a bool.
	bool Waiting() override;
	// (?) BinkPlayer::Pause.
	void Pause(int pause) override;
	// (?) BinkPlayer::Play with this handle CurrentMovie meanwhile.
	void Stop() override;
	// (?) BinkPlayer::IsDone.
	bool FramesLeft() override;
	// (?) BinkPlayer::SetPosition.
	void SetPosition(int x, int y) override;
	// (?) BinkPlayer::GoToFrame.
	void SeekToFrame(int frame) override;
	// (?) BinkPlayer::SetSubtitleCallback.
	void InitSubtitles(SubtitleCallback callback) override;
	// (?) BinkPlayer::FrameMilliseconds.
	int Timing() override;
	// (?) BinkPlayer::Redraw.
	void Blit() override;
};
