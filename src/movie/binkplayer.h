#pragma once

// The Bink movie player (wave 15b, middle range): a 0x34-byte object over
// one Bink movie (platform/bink.h), its subtitles and the surface it draws
// on. Game::PlayMovie plays a .BIK movie full screen with one on the
// stack; BinkMovieHandle (movie/moviehandle.h) holds one for the movies in
// the radar and the shell. It has no vtable. Named by behavior (the
// executable keeps no name for it).

#include "core/basicstructures.h"

class MovieSubtitles;
class Surface;

// What the movie players read of the subtitles object (MovieSubtitles,
// 0x34 bytes, the upper range's code at 0x6C9900 .. 0x6CABA0, not
// declared yet): a view laid over the pointer MovieSubtitles_Load
// answers. MERGE: goes when the class is declared with these fields.
struct MovieSubtitlesFields
{
	void * Lines;               // +0x00  the subtitles' lines (null: none to show)
	int NextLine;               // +0x04
	void * CurrentLine;         // +0x08
	void * Callback;            // +0x0C  called instead of drawing the picture
	Surface * Picture;          // +0x10  the current line drawn
	RectangleStruct Drawn;      // +0x14  the part of Picture that holds the line
	RectangleStruct Previous;   // +0x24  the part the line before held (to erase)
};

// What the sidebar movies' line callback (Game::ShowSubtitleLine) reads of
// a subtitles line, the same kind of view. MERGE: goes with the class.
struct MovieSubtitleLineFields
{
	int Unknown00;          // +0x00
	int Duration;           // +0x04  how long the line shows (the message's timeout)
	int Unknown08;          // +0x08
	int Unknown0C;          // +0x0C
	int Unknown10;          // +0x10
	WideChar const * Text;  // +0x14
};

namespace Platform {
struct BinkMovie;
}

class BinkPlayer
{
public:
	// Opens `name` (Open) to be drawn centred on the screen: on Hidden when
	// it has subtitles, otherwise straight onto the primary surface.
	explicit BinkPlayer(char const * name);
	// Opens `name` to be drawn at the corner of `surface`.
	BinkPlayer(char const * name, Surface * surface);
	// Close's body (the same code at another address).
	~BinkPlayer();

	BinkPlayer(BinkPlayer const &) = delete;
	BinkPlayer & operator=(BinkPlayer const &) = delete;

	// The subtitles freed, the movie closed and the file it was read from
	// closed.
	void Close();

	// Closes what is open, then opens `name`: with the sound system
	// running, Bink's sound goes through DirectSound; a loose file is
	// opened by name, one in a mix file through a file handle placed at
	// its offset. Without a movie: false (the error is logged, dropped).
	// Otherwise the volume follows the voice volume, FrameTime is set,
	// the subtitles are read, the surface chosen (when none was given)
	// with the movie centred on it, the drawing area clipped to the
	// surface, and the primary surface's pixel format asked of Bink.
	bool Open(char const * name);

	// The drawing area anew: the movie's size at (x, y), clipped to the
	// surface (empty when nothing of it is left).
	void SetPosition(int x, int y);

	// (?) The movie jumps to `frame`; the last frame shown is forgotten.
	void GoToFrame(unsigned frame);

	// (?) How long a frame stays, in milliseconds (1000 over the frames a
	// second, both divisions whole).
	unsigned FrameMilliseconds() const;

	// (?) The subtitles call `callback` instead of drawing (nothing
	// without subtitles).
	void SetSubtitleCallback(void * callback);

	// (?) Bink pauses (`pause` set) or resumes the movie.
	void Pause(bool pause);

	// (?) Whether the movie is over: its frame number reached the frame
	// count, or went back below the last frame shown.
	bool IsDone() const;

	// Plays the whole movie, full screen: the window's messages are
	// pumped while they come; between them the next frame is drawn (onto
	// the primary surface at the window's place, or onto the surface and
	// then copied to the screen), waiting a frame's time when the game
	// lost the focus. Escape ends it unless CannotSkip; so does WM_QUIT or
	// the end of the movie. The keys are cleared before and after.
	void Play();

	// (?) One step of the movie onto `surface` at (x, y): the volume is
	// set anew when the voice volume changed; losing the focus pauses
	// the movie, getting it back resumes it and draws the current frame
	// again. Then, when the next frame is due (or FrameDue was set), the
	// frames due are decoded and copied (the subtitles redrawn), and true
	// is answered; false while it is too early.
	bool DrawFrame(Surface * surface, int x, int y);

	// (?) FrameDue is set when Bink says the next frame is due (BinkWait
	// answers 0); BinkWait's answer is answered (BinkMovieHandle's slot 2
	// passes it on).
	int CheckFrameDue();

	// (?) DrawFrame onto Target at the drawing area's corner.
	bool Update();

	// (?) The current frame copied whole onto Target again (at the
	// window's place for the primary surface), the subtitles redrawn.
	void Redraw();

	// (?) The current frame copied onto `surface` at (x, y), whole and
	// with the old subtitles erased when `whole`, the subtitles drawn.
	void DrawCurrent(Surface * surface, int x, int y, bool whole);

	// (?) The subtitles' picture of the current line onto `surface`,
	// centred across the drawing area, at its bottom.
	void DrawSubtitles(Surface * surface);

	// (?) The place of the last line shown filled with 0 on `surface`.
	void EraseSubtitles(Surface * surface);

	bool CannotSkip = false;                 // +0x00  (?) Escape does not end Play
	Platform::BinkMovie * Movie = nullptr;   // +0x04
	int SurfaceType = 0;                     // +0x08  the primary surface's format for BinkCopyToBuffer
	Surface * Target = nullptr;              // +0x0C
	RectangleStruct Area{0, 0, 0, 0};        // +0x10  where on Target the frames go
	MovieSubtitles * Subtitles = nullptr;    // +0x20
	unsigned FrameTime = 0;                  // +0x24  60 / frames a second (subtitle time per frame)
	int File = -1;                           // +0x28  the mix file's handle the movie is read from
	bool Playing = true;                     // +0x2C  (?) not paused for the lost focus
	bool FrameDue = false;                   // +0x2D  (?) draw the next frame without waiting
	unsigned LastFrame = 0;                  // +0x30  the frame number last shown

	// (?) The voice volume the movie's volume was last set for (a float
	// at 0x89C490 the players share). Named by behavior.
	static float LastVolume; // 0x89C490
};
