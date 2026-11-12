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
	int NetCard = 0;                // +0x54
	char NetID[32] = {};            // +0x58
	int unknown_78[8] = {};         // +0x78
	// The modifier keys, two virtual-key codes each (YRpp's names; YRpp
	// notes the defaults Alt, Ctrl and Shift). Zero (uninitialized
	// storage) until the options are read. GadgetClass::Input (0x4E1640)
	// turns ForceSelect, ForceFire and ForceMove into its modifier bits
	// 1, 2 and 4.
	int KeyForceMove1 = 0;          // +0x98  0xA8EBF8
	int KeyForceMove2 = 0;          // +0x9C  0xA8EBFC
	int KeyForceFire1 = 0;          // +0xA0  0xA8EC00
	int KeyForceFire2 = 0;          // +0xA4  0xA8EC04
	int KeyForceSelect1 = 0;        // +0xA8  0xA8EC08
	int KeyForceSelect2 = 0;        // +0xAC  0xA8EC0C
};
