#pragma once

// The player's game options (YRpp GameOptionsClass.h; the instance at
// 0xA8EB60). Only the leading fields are declared; the rest (screen sizes,
// volumes, keys) comes with the functions that read them. Converted from
// gamemd 0x5FB2E0.
class CCINIClass;

class GameOptionsClass
{
public:
	// The defaults before the options are read (the static initializer
	// 0x4E7E20 builds Instance with it): normal speed (3), difficulty 1,
	// scroll rate 3 with auto-scroll, detail level 2, the sidebar on the
	// right with its cameo texts, action lines, tooltips and in-game music
	// on, no screen size yet (-1 x -1), the 800 x 600 shell, volumes 0.7,
	// 0.7 and 0.4, latency 9, socket -1, no campaign movie seen (-1), the
	// keys Alt / Ctrl / Shift for force move / fire / select and Q for the
	// queued move. CampDifficulty (+0x08), the NetID bytes after the first
	// and +0x78..+0x97 are left alone (zero here).
	GameOptionsClass();

	// (?) Everything the options stand for passed on: each volume capped
	// at 1.0 and given to its level set (as SetSoundVolume,
	// SetVoiceVolume and SetScoreVolume do, nothing played, the same
	// debug lines), the music player's repeat and shuffle flags taken
	// over (each reported ON or OFF), then the sidebar's cameo texts
	// (an empty function in the executable) and the units' action lines
	// (TechnoClass::Set_843108). Named by behavior;
	// ScenarioClass::StartScenario calls it.
	void Set();

	// (?) The network settings passed on: the IPX manager's socket
	// (Socket +0x4A: -1 gives 0x8813, one below 0x4000 is moved up by
	// 0x4000, a higher one changes nothing) and, when NetID holds at
	// least four "."-separated hex numbers ("%x", the low byte of each),
	// the session's destination network: the first four bytes with the
	// node FF FF FF FF FF FF and port 0 (IPXAddressClass), HasDestNet
	// set. Named by behavior.
	void Set_Network();

	// (?) The options written to the settings INI (CCINIClass::INI_RA2MD)
	// and that saved as RA2MD.INI (CCFileClass, WriteCCFile without a
	// digest, its answer dropped); then the network settings passed on
	// (Set_Network). Named by behavior.
	void Save_Settings();

	// (?) What Save_Settings writes, in its order: [Options] GameSpeed,
	// Difficulty, CampDifficulty, ScrollMethod, ScrollRate, AutoScroll,
	// DetailLevel, SidebarCameoText, UnitActionLines, ShowHidden,
	// ToolTips; [Video] ScreenWidth, ScreenHeight, StretchMovies; [Audio]
	// SoundVolume, VoiceVolume, ScoreVolume (MovieVolume, +0x40; doubles
	// of the floats), IsScoreRepeat, IsScoreShuffle, SoundLatency (its 16
	// bits unsigned), InGameMusic; [Network] Socket (unsigned 16 bits),
	// NetCard, DestNet (NetID's text) and NetID: the two movies unlocked
	// plus one each as "%d %d", every character complemented (one that
	// becomes 0 written as 0xFFFF). Integers in decimal (format 0).
	void Save_Settings_To(CCINIClass & ini) const;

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

	// (?) ScrollMethod (+0x0C). Named by behavior (ScrollClass::Update
	// asks it).
	int GetScrollMethod() const;

	// (?) The music volume (MovieVolume, which the executable's own debug
	// line calls "ScoreVolume"), `volume` capped at 1.0 (a NaN is kept):
	// the music's level set (Audio::MusicLevels) asks for volume x 16384
	// at once and the music player (ThemeClass::Instance) takes volume x
	// 255, both truncated. The second argument is not read. Named by
	// behavior.
	void SetScoreVolume(float volume, bool unused);

	// (?) The sound effects' volume (SoundVolume), capped as above: the
	// effects' level set (Audio::EffectLevels) asks for volume x 16384;
	// with `play` the rules' GenericBeep is played at full volume in the
	// middle (VocClass::PlayGlobal, panning 0x2000). Named by behavior.
	void SetSoundVolume(float volume, bool play);

	// (?) The announcer's volume (VoiceVolume), capped as above: the
	// announcer takes volume x 255 (VoxClass::SetVolumeLevel), the speech
	// level set (Audio::SpeechLevels) volume x 16384; with `play` the
	// GenericBeep is played at that volume. Named by behavior.
	void SetVoiceVolume(float volume, bool play);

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
	int KeyQueueMove1 = 0;          // +0xB0
	int KeyQueueMove2 = 0;          // +0xB4
};

// (?) The in-game options dialog's settings taken over from its controls
// (WM_USER position of a slider, BM_GETCHECK of a check box), each only
// when GetDlgItem finds the control: 0x52B the detail level (2 for a
// position not 0, else 0; a change resets the lighting, DisplayClass::
// ResetAllLighting), 0x50F Difficulty (+0x04), 0x601 UnitActionLines
// (checked: 1; TechnoClass::Set_843108 told), 0x604 ShowHidden, 0x602
// Tooltips, 0x52A the scroll rate (6 - position), and the three volume
// sliders 0x52F, 0x532 and 0x536 (position x 0.1 to SetScoreVolume,
// SetSoundVolume and SetVoiceVolume, nothing played); a music volume of
// exactly 0.0 then queues the music player's LastTheme (QueuedTheme when
// that is -1) and stops it at once. The dialog arrives in ECX. Named by
// behavior.
void Apply_Options_Dialog(void * dialog);
