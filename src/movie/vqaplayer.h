#pragma once

// The VQA movie player (0x4C bytes; YRpp has no declaration, the names are
// by behavior): a VQAClass (movie/vqaclass.h) drawn onto a surface, its
// picture's part (Source) and where it goes on the screen (Area). Game::
// PlayMovie plays one full screen; the VQA movie handle
// (movie/vqmoviehandle.h) plays one frame at a time in the sidebar. While
// one plays, Game::CurrentVQA points at it (the movie's callbacks below
// read it).

#include "platform/systemcall.h"
#include "core/basicstructures.h"

class MovieSubtitles;
class Surface;
class VQAClass;

class VQAPlayer
{
public:
	// gamemd 0x5C01A0 VQAPlayer::VQAPlayer() (?)
	// The constructor is the member initializers below: every field zero
	// but +0x04 (-1) and LoopCount (1). Create carries it in line.
	VQAPlayer() = default;

	// (?) The movie, if any, is closed and deleted (not nulled: the
	// object goes), then the subtitles are freed and deleted.
	~VQAPlayer();

	VQAPlayer(VQAPlayer const &) = delete;
	VQAPlayer & operator=(VQAPlayer const &) = delete;

	// (?) A player for the movie file `name` drawn on `surface` (a
	// __fastcall: the name in ECX, the surface in EDX, the rest on the
	// stack): null when the file does not exist (Quirk: the player made
	// first is not freed then), the movie cannot be made, or does not open
	// (the player is deleted then). Without a sound device the movie
	// options get 3; option 0 asks the movie to come from a MIX archive and
	// the int at 0xABF3FC being 1 adds flag 2. `flip` 1 gives the movie
	// FlipFrame as its frame callback. The volume is set, the movie
	// opened; `source` (all zero: the whole picture) is cut to the
	// picture and becomes Source, `area` (all zero: the picture centered
	// on the surface) cut to the surface becomes Area. A 16-bit movie gets
	// the display's pixel format (Drawing::GetColorMode). The surface's
	// pitch in pixels and height are the draw buffer's size, the
	// subtitles of `name` are loaded (and given to the movie), and the
	// player is marked opened.
	static VQAPlayer * Create(char const * name, Surface * surface, RectangleStruct source, RectangleStruct area,
		int volume, char flip);

	// (?) A player's movie is closed and deleted (and nulled), its
	// subtitles freed and deleted (and nulled), Opened cleared. Null does
	// nothing. A __fastcall (the player in ECX).
	static void Free(VQAPlayer * player);

	// (?) Plays the movie to its end (nothing while another plays):
	// Opened set, the player made CurrentVQA. With option 2 the start, end
	// and loop count are taken from the player and, with Mode 1, the
	// marker (UseRange 0) or the range is queued. The mouse is hidden
	// meanwhile (`hideMouse`); `theme` (not -1) is queued
	// (ThemeClass::Queue). Then the movie plays (VQAClass::Play, after a
	// seek to the start with Mode 2 or a start frame) and is reset, again
	// while loops are left (forever when negative); Escape (Play's 1)
	// ends it. CurrentVQA is cleared. A __fastcall (the player in ECX,
	// `hideMouse` in DL).
	void OPENYR_FASTCALL Play(bool hideMouse, int theme, bool cannotSkip);

	// (?) The player's movie, if it has one, goes on (VQAClass::Unpause);
	// nothing for no player (0x5C00D0, a __fastcall: the player in ECX).
	// No caller in the executable; its neighbour 0x5C00C0 is Pause.
	// Named by behavior.
	static void Unpause(VQAPlayer * player);
	// (?) The player's movie, if it has one, pauses (VQAClass::Pause, a
	// jump; 0x5C00C0, a __fastcall: the player in ECX). No caller in the
	// executable. Named by behavior.
	static void Pause(VQAPlayer * player);
	// (?) A frame callback no player is given (0x5BF8C0): unless option 15
	// is set, CurrentVQA's Source of its target copied to its Area on the
	// screen at the window's corner (FlipFrame without the hidden surface
	// and the subtitles). Named by behavior.
	static void BlitFrame();

	// (?) While a VQA plays (CurrentVQA): the alternate surface cleared
	// (slot 6) and shown (GScreenClass::UpdatePrimarySurface without the
	// mouse), then, unless option 15 is set, CurrentVQA's Source of its
	// target copied to its Area on the screen at the window's corner
	// (0x5C00E0). No caller in the executable; VQMovieHandle::Blit
	// (0x5C03D0) has it in line. Named by behavior.
	static void BlitCurrent();

	// (?) The movie's next frame (VQAClass::AdvanceFrame, `done` set at
	// the end) with the player made CurrentVQA meanwhile; false when
	// another plays. A __fastcall (the player in ECX, `done` in EDX).
	bool AdvanceFrame(char * done);

	// The movie's callbacks (they read CurrentVQA).
	// LockTarget (0x5BF850) locks the target surface and points the movie
	// at it (the pitch in pixels, the height, Source's corner) and answers
	// the pixels; UnlockTarget (0x5BF8B0) unlocks it; FlipFrame (0x5BF950),
	// unless option 15 is set, copies Source of the target to the hidden
	// surface, the subtitles' picture (when a line shows) centered at its
	// bottom, then Source of the hidden surface to Area on the screen (at
	// the window's corner).
	static void * LockTarget();
	static void UnlockTarget();
	static void FlipFrame();

	// (?) Read by Create (1 adds flag 2 to the movie's flags); nothing in
	// the executable writes it, so it stays 0.
	static int UnknownABF3FC; // 0xABF3FC

	VQAClass * Movie = nullptr;           // +0x00
	int Unknown04 = -1;                   // +0x04
	Surface * Target = nullptr;           // +0x08
	int Mode = 0;                         // +0x0C  (?) 1 queues a marker or range, 2 seeks first
	int StartFrame = 0;                   // +0x10
	int EndFrame = 0;                     // +0x14  negative: to the end
	int UseRange = 0;                     // +0x18  (?) 0: Marker plays
	int LoopCount = 1;                    // +0x1C
	int Marker = 0;                       // +0x20
	RectangleStruct Source{0, 0, 0, 0};   // +0x24  the part of the picture shown
	RectangleStruct Area{0, 0, 0, 0};     // +0x34  where on the screen
	bool Unknown44 = false;               // +0x44
	bool Opened = false;                  // +0x45
	MovieSubtitles * Subtitles = nullptr; // +0x48
};
