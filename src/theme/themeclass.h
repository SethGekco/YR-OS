#pragma once

#include "core/basicstructures.h"

class CCINIClass;
struct IStream;

// One theme (a [Themes] entry of thememd.ini), 0x290 bytes. Names from YRpp's
// ThemeClass.h (ThemeControl).
struct ThemeControl
{
	char ID[0x100];        // +0x000 the INI section name
	char Sound[0x100];     // +0x100 the file name
	WideChar UIName[0x40]; // +0x200
	int Scenario;          // +0x280 first campaign mission it plays in
	float Length;          // +0x284 seconds
	bool Normal;           // +0x288
	bool Repeat;           // +0x289
	bool Exists;           // +0x28A
	int Side;              // +0x28C

	// (?) Reads the theme's own section of `ini` (the section named by
	// ID): false when there is none. Sound (its leading '$' and '#'
	// characters dropped), Scenario, Normal, Repeat and Side (by side
	// name), each keeping its value as the default; a Normal theme also
	// gets its UIName from the string table through the key "Name". The
	// INI's section cache is reset first. Named by behavior.
	bool ReadINI(CCINIClass & ini);

	// (?) The constructor (0x720440) over this record: Scenario 0, Length
	// 0, Normal true, Repeat and Exists false, Side -1, and ID, Sound and
	// UIName empty (their first unit zeroed). Not a C++ constructor, so the
	// record stays an aggregate (the tests build it as {}); ThemeClass::Init
	// holds the same stores in line. Nothing calls it. Named by behavior.
	void Construct();
};
static_assert(sizeof(ThemeControl) == 0x290);

// The music player's list of themes (global instance at 0xA83D10). Only the
// two words of the embedded DynamicVectorClass<ThemeControl*> Themes (at
// +0x14) that the converted methods read are declared; names from YRpp's
// ThemeClass.h. Converted from gamemd 0x720940 / 0x7209B0 / 0x720E50 /
// 0x721210 / 0x721270 / 0x721140 / 0x7211E0.
class AudioStream;

class ThemeClass
{
public:
	// No theme playing, last or queued (-1 each), Volume 0xFF, the flags
	// clear, no stream, and an empty theme list (no storage, initialized,
	// a growth step of 10).
	ThemeClass();

	// The exit routine of Instance (0x4E7E50, not a ledger function): the
	// list's destructor in line, its storage freed when the list owns it
	// (Items cleared then), IsAllocated and Capacity cleared. The themes
	// themselves are not deleted.
	~ThemeClass();

	// Whether theme `index` may play now: it exists, is a Normal theme, is
	// not bound to another side than the player's, and (in the campaign)
	// has been introduced by the current scenario. The indices -2 and -3
	// always may; any other out-of-range index may not.
	bool IsAvailable(int index) const;

	// The Normal flag of theme `index`; false out of range and for -2, -3.
	bool IsNormal(int index) const;

	// The ID of theme `index`, "No theme" when the index is out of range
	// (compared unsigned, so a negative index is out of range).
	char const * GetName(unsigned index) const;

	// The ID of theme `index`, "none" when it is out of range.
	char const * GetID(int index) const;

	// The display name, or null when out of range.
	WideChar const * GetUIName(unsigned index) const;

	// The length in whole seconds (truncated), 0 when out of range.
	int GetLength(unsigned index) const;

	// The index of the theme whose ID matches `id` case-insensitively, or -1;
	// a null or empty id finds nothing.
	int FindIndex(char const * id) const;

	// A theme to play after `lastTheme`: with IsScoreShuffle a random
	// available one other than the last (up to 1,000 draws from
	// Randomizer::Global, then theme 0), otherwise the next available one
	// cyclically (0 when a whole round finds none). The last theme itself
	// when it is to Repeat or IsScoreRepeat is set (and it is a valid
	// index).
	int GetRandomIndex(int lastTheme);

	// The file name of theme `index`: its Sound with ".WAV" appended, in a
	// static buffer; "" past the end. (The original runs _makepath with no
	// drive and directory.)
	char const * GetFilename(unsigned index) const;

	// (?) The buffer GetFilename formats into, at 0xB0F1F8; its size is not
	// known from the pseudocode (a path's 260 is assumed).
	static char FilenameBuffer[260];

	// Asks for theme `index` to be played next (QueuedTheme). Nothing
	// happens without music files (ScoresPresent), without a sound device
	// (Audio::HasDevice) or with the music switched off (MusicOff). For an
	// index other than -1, -2 and the last theme, and with a stream: a
	// fade that had been asked for and has finished halts the stream;
	// then a stream that is (still) playing is told to fade out and
	// IsFading is set.
	void Queue(int index);

	// Looks every theme's file up: Exists says whether the file (Sound
	// plus ".WAV") is there, and for one that is, Length becomes its
	// playing time in whole seconds (the WAV header's data size through
	// AudioSampleData::TimeForBytes, in milliseconds, divided by 1000).
	// Nothing without music files, without a sound device or with the
	// music switched off. A file whose header cannot be read keeps its
	// Length.
	void Scan();

	// Stops the music: nothing without music files, a sound device, with
	// the music off, or when no theme plays (CurrentTheme -1). With
	// `fade` and a stream that is still playing the stream fades out
	// (after a finished earlier fade it is halted first) and IsFading is
	// set; otherwise the stream is halted. Current, last and queued theme
	// become -1.
	void Stop(bool fade);

	// Stops the music to pick it up again: under the same conditions the
	// stream is halted, the last theme becomes the queued one, and
	// current and last theme become -1.
	void Suspend();

	// (?) Whether the stream plays (AudioStream::IsPlaying): false without
	// one. A fade that had been asked for (IsFading) and has finished halts
	// the stream first. Named by behavior.
	bool IsPlaying();

	// (?) Lets the stream fade out when there is one; IsFading is set
	// either way. Named by behavior.
	void FadeOut();

	// (?) Volume becomes `volume`, held to at most 0xFF (no lower bound).
	// Named by behavior.
	void SetVolume(int volume);

	// Starts the next theme when the music is due one (YRpp): nothing
	// without a sound device, with the music switched off, without music
	// files or with no Volume. A stream that plays (after a finished fade
	// is halted, as IsPlaying does) is left alone. Otherwise a queued
	// theme other than -1 and -3 is played while no scenario is being set
	// up (Unsorted::ScenarioInit 0): -2 first becomes GetRandomIndex of
	// the last theme. The queue becomes -2 (any theme) after that.
	void AI();

	// Plays theme `index` (YRpp) and answers CurrentTheme. Nothing without
	// music files, a sound device or with the music off; nothing either
	// when the stream already plays that theme (LastTheme `index`; a
	// finished fade halts the stream first, as IsPlaying does). Otherwise
	// the music is stopped (Stop(false), inlined) and IsFading cleared;
	// -1 and -3 end there. A negative index (-2) or no Volume only queues
	// the index. Otherwise the index becomes LastTheme; with a stream and
	// the disc at hand (a CD number that is not negative: 0 when the game
	// runs without CDs, else Seam::Media_CurrentCDNumber(0)) the stream
	// plays the theme's file (its Sound with ".WAV", formatted into
	// FilenameBuffer; for an index past the list the empty name) and the
	// index becomes CurrentTheme. Without a stream, or without the disc,
	// CurrentTheme becomes -1, and without the disc but with a stream and
	// nothing queued the index is queued on Instance (Queue, inlined). A
	// theme that repeats (IsScoreRepeat or its Repeat) is queued again.
	//
	// Quirk kept: the theme's Repeat is read for an index past the list
	// (out of bounds; FIX ThemeRepeatPastList counts it as not
	// repeating).
	int Play(int index);

	// (?) Deletes every theme (the first one each time, the rest moved
	// down; the list's storage is kept) and, with a stream, fades it out,
	// waits for the fade (AudioStream::WaitForFade), halts it and destroys
	// it. Named by behavior.
	void Clear();

	// (?) Reads the [Themes] list of `ini`: each entry's value is a theme
	// ID (up to 31 characters); an ID already in the list (compared
	// without case) is that theme again, any other a new theme (Normal,
	// Side -1, the rest empty; added to the list, which grows by its
	// increment when full) with that ID. Each is then read from its own
	// section (ThemeControl::ReadINI). With a sound device the stream is
	// made on it (AudioStream::Create, 20,000 ticks), named "Music Stream"
	// and given the level sets at 0x87E744 and 0x87E754. Named by behavior.
	//
	// Quirk kept: a theme the full list cannot take is still read, then
	// leaked (FIX ThemeListFullLeak deletes it).
	void Init(CCINIClass & ini);

	// (?) Writes LastTheme, then (when that worked) QueuedTheme, 4 bytes
	// each: the last write's HRESULT. Named by behavior.
	long Save(IStream * stream);

	// (?) Reads the last and the queued theme (4 bytes each; the first
	// failing read's HRESULT ends it) and, with in-game music on
	// (GameOptionsClass::Instance.InGameMusic), has Instance play the last
	// one and queue the other (Queue, inlined). The last read's HRESULT.
	// Named by behavior.
	static long Load(IStream * stream);

	// The music player (YRpp: ThemeClass::Instance).
	static ThemeClass Instance; // 0xA83D10

	// Whether the music files were found (YRpp ScoresPresen[t], 0xA8EC74).
	static bool ScoresPresent;
	// (?) Set by the command-line parser (0x52F620): the theme player and
	// the announcer (0x752760) do nothing while it is set (0xA8ED64).
	// Named by behavior.
	static bool MusicOff;

	bool IsScoreRepeat;            // +0x10 the current theme repeats
	bool IsScoreShuffle;           // +0x12 themes play in random order
	ThemeControl ** Themes_Items;  // +0x18 DynamicVectorClass::Items
	int Themes_Count;              // +0x24 DynamicVectorClass::Count
	// (Declared after the older members so that the tests' aggregate
	// initializers keep their meaning; the offsets are the executable's.)
	int CurrentTheme = 0;          // +0x00 the theme playing, -1 for none
	int LastTheme = 0;             // +0x04 YRpp: the theme that cannot be selected randomly
	int QueuedTheme = 0;           // +0x08 the next theme to be played
	bool IsFading = false;         // +0x11 a fade-out of the stream has been asked for
	AudioStream * Stream = nullptr; // +0x2C
	int Volume = 0;                // +0x0C (YRpp)
	// (The rest of the embedded DynamicVectorClass<ThemeControl *> at
	// +0x14, which Init grows; the constructor 0x720960 sets the
	// increment to 10.)
	int Themes_Capacity = 0;            // +0x1C VectorClass::Capacity
	bool Themes_IsInitialized = true;   // +0x20 VectorClass::IsInitialized
	bool Themes_IsAllocated = false;    // +0x21 VectorClass::IsAllocated
	int Themes_CapacityIncrement = 10;  // +0x28 DynamicVectorClass::CapacityIncrement
};
