#pragma once

// The game's movies: the list of movie names the rules name, the campaign
// movies the options screen can replay, and the functions that look a movie
// file up and play it (Game::PlayMovie and its wrappers). The players
// themselves are movie/binkplayer.h and movie/vqaplayer.h; the handles
// OwnerDraw::InitMovieHandle makes, movie/moviehandle.h.

#include "game/globals.h" // Unsorted::TacticalActive
#include "runtime/vectorclass.h"

class MovieHandle;
class SubTitle;

// The movie names (YRpp MovieInfo::Array; the executable's vector is a
// DynamicVectorClass<char const *>, vtable 0x7EE0B4, filled from the rules'
// [Movies] list with _strdup copies). Its initializer is 0x5BF7D0 (wave
// 22b); its atexit destructor (0x5BF810) is its exit routine.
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
// the name in ECX, the theme in EDX, four flags on the stack). Nothing
// unless FindMovieFile finds it and a campaign is on (SessionClass
// GameMode 0). The input manager's queue is cleared (DoSomething). A
// ".BIK" file plays through a BinkPlayer (skippable unless `setState1`
// is 1), anything else through VQAPlayer::Create on the alternate surface
// (the voice volume times 255; a movie smaller than 320 x 200 both ways is
// dropped unplayed), stretched to the window's width (the height kept in
// proportion, centered) when `stretchMovie` and the options' StretchMovies
// are 1, the display can stretch (CanStretchBlit) and the movie is
// smaller than the window both ways; it plays with the mouse hidden and
// `queueTheme` queued (VQAPlayer::Play). Around the play: the mouse
// hidden, the hidden surface cleared and shown first (`useHiddenSurface2`)
// and after (`useHiddenSurface1` 1), the music and announcer held
// (HoldAudioForMovie, its body in line), the sound effects paused and the
// primary sound buffer set to 44,100 Hz 16-bit stereo for the movie;
// afterwards all of that undone, the sidebar redrawn
// (MapClass::RedrawSidebar(2)) and the input queue cleared again (the VQA
// path). The log lines are dropped.
void PlayMovie(char const * name, int queueTheme, char useHiddenSurface1, char stretchMovie, char useHiddenSurface2,
	char setState1);
// (?) PlayMovie with setState1 1 (0x5BED20; the name in ECX, the theme in
// EDX passed on as they came). No caller in the executable.
void PlayMovie(char const * name, int queueTheme, char useHiddenSurface1, char stretchMovie, char useHiddenSurface2);
// (?) The movie `name` played on the hidden surface (0x5BF180, a
// __fastcall: the name in ECX; no caller in the executable): a movie
// player made (OwnerDraw::InitMovieHandle on DSurface::Hidden, no
// rectangle); when there is one, the hidden surface cleared and shown, the
// input queue cleared, the audio held for the movie (HoldAudioForMovie in
// line), the movie played through (slot 4), the audio let go
// (ResumeAudioAfterMovie in line), the input queue cleared again and the
// player deleted (slot 0).
void PlayMovieInHidden(char const * name);
// (?) The movie `name` starts in the sidebar's radar (0x5BF2B0, a
// __fastcall: the name in ECX, the flag in DL; no caller in the
// executable): PlayMovieInSidebar's body after the index (which has it
// in line).
void PlayMovieInSidebar(char const * name, bool pauseGame);
// (?) A 256 x 256 byte table made symmetric (0x5BECC0, a __fastcall: the
// table in ECX; no caller in the executable): for each row 0 .. 254, the
// cells right of the diagonal take the cells below it (table[row][col] =
// table[col][row]). Named by behavior.
void Mirror_Table(unsigned char * table);

// (?) The movie at `index` of MovieInfo::Array starts in the sidebar's
// radar (a __fastcall: the index in ECX, the flag in DL): nothing for an
// index outside the list or outside a campaign (SessionClass GameMode
// not 0). OwnerDraw::InitMovieHandle makes its player on the sidebar
// surface, which is placed at the radar's corner less (3, 1), given
// ShowSubtitleLine as its subtitles' callback and `pauseGame` as its
// State, and added to InGameMovies (nothing when the list is full and
// cannot grow; the player is not freed then). Named by behavior (the
// trigger actions PlayMovieInSidebar and PlayMovieInSidebarPauseGame
// call it).
void PlayMovieInSidebar(int index, bool pauseGame);

// (?) 0x5BF360: the subtitles' line callback the
// sidebar's movies get. A line (null: nothing) is added to the message
// list (MessageListClass::AddMessage: no name, id 0, the line's text at
// +0x14, colour scheme 0, style 0x4046, its duration at +0x04 as the
// timeout, not silent). A __fastcall (the line in ECX).
void ShowSubtitleLine(SubTitle const * line);

// (?) Whether the display can stretch a picture as it copies it
// (DSurface::Create_Primary, 0x4BA770, the lower range's, sets it from bit
// 0x40 of the display's capabilities, 0x4A4620); PlayMovie stretches only
// then. MERGE: belongs with DSurface's display set-up once that is
// converted.
extern bool CanStretchBlit; // 0x8A0DEE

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

// (?) The VQA player that plays now (a VQAPlayer, movie/vqaplayer.h;
// typeless here because earlier tests point it at other objects): set by
// VQAPlayer::Play and AdvanceFrame, read by the movie's callbacks and
// VQMovieHandle::Blit. Null when no VQA plays. Named by behavior.
extern void * CurrentVQA; // 0xABF3F4
// (?) The movie player that plays now (VQMovieHandle or BinkMovieHandle;
// their Stop slots clear it). Named by behavior.
extern MovieHandle * CurrentMovie; // 0xABF3F8

// Whether a movie plays: CurrentVQA or CurrentMovie is set.
bool IsMoviePlaying();

// (?) Whether a VQA plays: CurrentVQA is set (0x5C00B0; no caller
// reaches it, wave 25b). Named by behavior.
bool IsVQAPlaying();

// (?) The movies that play in the radar (the trigger action's player,
// 0x5BF390, adds one; Game::CallBack asks the first (slot 2)): the vector at
// 0xB45B58, InitialValues::g_b45b58. Named by behavior.
extern DynamicVectorClass<MovieHandle *> & InGameMovies;

// (?) Whether InGameMovies holds a movie: its count above 0 (0x5BF520;
// no caller reaches it, wave 25b). Named by behavior.
bool HasInGameMovies();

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
