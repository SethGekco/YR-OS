#pragma once

// The player's game options (YRpp GameOptionsClass.h; the instance at
// 0xA8EB60). Only the leading fields are declared; the rest (screen sizes,
// volumes, keys) comes with the functions that read them. Converted from
// gamemd 0x5FB2E0.
class GameOptionsClass
{
public:
	// How many frames one step of an animation of `rate` lasts at the
	// current game speed: 0 for rate 0, the table at 0x832D0C for rates 1
	// to 4, and rate * 8 / (GameSpeed + 1) above.
	int GetAnimSpeed(int rate) const;

	// (?) The campaign movie `name` (a file name without extension) counts
	// as seen: its place in MovieUnlockableInfo::Soviet (case does not
	// matter, -1 when absent) raises LastUnlockedSovMovie to it, its place
	// in MovieUnlockableInfo::Allied raises LastUnlockedAllMovie. Named by
	// behavior (the movie file look-up calls it before every movie).
	void UnlockMovie(char const * name);

	static GameOptionsClass Instance; // 0xA8EB60

	int GameSpeed = 0;       // +0x00
	int Difficulty = 0;      // +0x04
	int CampDifficulty = 0;  // +0x08
	int ScrollMethod = 0;    // +0x0C
	int ScrollRate = 0;      // +0x10
	bool AutoScroll = false; // +0x14
	int DetailLevel = 0;     // +0x18
	bool SidebarMode = false;       // +0x1C  true: on the right
	bool SidebarCameoText = false;  // +0x1D
	bool UnitActionLines = false;   // +0x1E
	bool ShowHidden = false;        // +0x1F
	bool Tooltips = false;          // +0x20
	int ScreenWidth = 0;            // +0x24
	int ScreenHeight = 0;           // +0x28
	int ShellWidth = 0;             // +0x2C
	int ShellHeight = 0;            // +0x30
	bool StretchMovies = false;     // +0x34
	bool AllowHiResModes = false;   // +0x35
	bool AllowVRAMSidebar = false;  // +0x36
	float SoundVolume = 0.0f;       // +0x38
	float VoiceVolume = 0.0f;       // +0x3C
	float MovieVolume = 0.0f;       // +0x40
	bool IsScoreRepeat = false;     // +0x44
	bool InGameMusic = false;       // +0x45
	bool IsScoreShuffle = false;    // +0x46
	short SoundLatency = 0;         // +0x48
	short Socket = 0;               // +0x4A
	int LastUnlockedSovMovie = 0;   // +0x4C  the highest Soviet movie seen, -1 for none (?)
	int LastUnlockedAllMovie = 0;   // +0x50  the highest Allied movie seen
};
