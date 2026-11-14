#pragma once

// The game's movies: the list of movie names the rules name, the campaign
// movies the options screen can replay, and the functions that look a movie
// file up and play it (Game::PlayMovie and its wrappers). The players
// themselves (the Bink and VQA handles OwnerDraw::InitMovieHandle makes,
// vtables 0x7EE0F4 and 0x7EE154) are not declared yet.

#include "game/globals.h" // Unsorted::TacticalActive
#include "runtime/vectorclass.h"

class MovieHandle;

// The movie names (YRpp MovieInfo::Array; the executable's vector is a
// DynamicVectorClass<char const *>, vtable 0x7EE0B4, filled from the rules'
// [Movies] list with _strdup copies). Its initializer (0x5BF7D0) and atexit
// destructor (0x5BF810) are not ledger functions.
class MovieInfo
{
public:
	static DynamicVectorClass<char const *> Array; // 0xABF390
};

// A campaign movie the options screen offers once it was seen (YRpp
// MovieUnlockableInfo): its file name without extension, the string table
// label of its description, the disc it needs. The two campaign tables end
// with an entry whose Filename is null.
struct MovieUnlockableInfo
{
	char const * Filename;    // +0x00
	char const * Description; // +0x04
	int DiskRequired;         // +0x08

	static MovieUnlockableInfo Common[1]; // 0x832C20  the intro
	static MovieUnlockableInfo Allied[9]; // 0x832C30  eight and the end mark
	static MovieUnlockableInfo Soviet[9]; // 0x832CA0  eight and the end mark
};

namespace Game {

// Plays the movie `name` full screen (YRpp Game::PlayMovie, a __fastcall:
// the name in ECX, the theme in EDX, four flags on the stack). Not
// converted: it runs the Bink and VQA players (0x5BFAA0, 0x5BFF00,
// 0x5BFF60, 0x5C01F0, the lower range's 0x432690 .. 0x432C70 and
// GScreenClass::UpdatePrimarySurface, the upper range's Bink queries); a
// pending seam (runtime/pending.h) whose test handler has the signature
// void(char const *, int, char, char, char, char).
void PlayMovie(char const * name, int queueTheme, char useHiddenSurface1, char stretchMovie, char useHiddenSurface2,
	char setState1);

// (?) The movie at `index` of MovieInfo::Array is played (PlayMovie with
// no theme, the three flags and 0) while the battlefield is stopped
// (TacticalActive cleared, then given its old value back). An index
// outside the list does nothing. `queueTheme` (EDX) is not read: -1 is
// passed. A __fastcall (the index in ECX). Named by behavior (the trigger
// action PlayMovie calls it).
void PlayMovieByIndex(int index, int queueTheme, char useHiddenSurface1, char stretchMovie, char useHiddenSurface2);

// (?) Looks for the movie file of `name`: the name up to its first '.'
// (the whole name without one) is first marked seen
// (GameOptionsClass::UnlockMovie), then "<name>.BIK" and else
// "<name>.VQA" is asked for (CCFileClass::Exists). False when neither
// exists; otherwise the file name found is copied to `found` (when not
// null) and the answer is true. A __fastcall (the name in ECX, `found` in
// EDX) with one stack argument that is not read. Named by behavior.
bool FindMovieFile(char const * name, char * found, int unused);

// (?) The VQA player's open handle (its structure is not declared; the
// VQA functions 0x5BFF60, 0x5C0080 and the VQMovieHandle slots read it).
// Null when no VQA plays. Named by behavior.
extern void * CurrentVQA; // 0xABF3F4
// (?) The movie player that plays now (VQMovieHandle or BinkMovieHandle;
// their Stop slots clear it). Named by behavior.
extern MovieHandle * CurrentMovie; // 0xABF3F8

// Whether a movie plays: CurrentVQA or CurrentMovie is set.
bool IsMoviePlaying();

// (?) The movies that play in the radar (the trigger action's player,
// 0x5BF390, adds one; Game::CallBack asks the first (slot 2)): the vector at
// 0xB45B58, InitialValues::g_b45b58. Named by behavior.
extern DynamicVectorClass<MovieHandle *> & InGameMovies;

// (?) Whether the music and the announcer are held for a movie (the byte
// at 0xABF35C): HoldAudioForMovie sets it, ResumeAudioAfterMovie clears
// it. Named by behavior.
extern bool AudioHeldForMovie;

// (?) Every movie of InGameMovies is deleted (slot 0, the deleting
// destructor; null entries passed over), the list emptied and its block
// freed when it owns one (DynamicVectorClass::Clear in line); then the
// audio held for a movie is let go as ResumeAudioAfterMovie does (its body
// in line). Called by SidebarClass::Activate when the sidebar is hidden.
// Named by behavior.
void StopInGameMovies();

// (?) The first movie of InGameMovies, if there is one, is paused or
// resumed (slot 3 with `pause`). A __fastcall (`pause` in ECX). Named by
// behavior.
void PauseInGameMovie(int pause);

// (?) When the audio is held for a movie: the streams are let go
// (AudioStream::UnholdAll), resumed and faded in, the two level sets at
// 0x87E758 (SessionClass::PausedLevels) and 0x87E750
// (Audio::SpeechLevels2) fade back to full (0x4000), the announcer
// resumes (VoxClass::Resume), and the flag is cleared. Named by behavior.
void ResumeAudioAfterMovie();

// (?) Unless the audio is held already: the announcer pauses
// (VoxClass::Pause), the streams are held and paused, the two level sets
// fade to half (0x2000), and the flag is set. Named by behavior.
void HoldAudioForMovie();

// CurrentMovie's frame onto the screen (slot 10, a tail jump); nothing
// without a movie.
void BlitMovie();

} // namespace Game
