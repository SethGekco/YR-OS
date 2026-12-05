#pragma once

// The player's game options (YRpp GameOptionsClass.h; the instance at
// 0xA8EB60). Only the leading fields are declared; the rest (screen sizes,
// volumes, keys) comes with the functions that read them. Converted from
// gamemd 0x5FB2E0.
#include <cstdint>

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
	// to 4 (unchecked: a negative rate or a game speed outside 0 to 7 reads
	// the data around it; see FIX anim-speed-index), and rate * 8 /
	// (GameSpeed + 1) above.
	int GetAnimSpeed(int rate) const;

	// (?) `value` times SoundVolume, truncated (_ftol; 0x5FB310, no caller
	// reaches it). Named by behavior.
	int Scale_By_Sound_Volume(int value) const;

	// (?) The hot key control's word (HKM_GETHOTKEY: the key in the low
	// byte, HOTKEYF_ALT 4, HOTKEYF_CONTROL 2 and HOTKEYF_SHIFT 1 in the
	// next; a __fastcall with the word in CX) as the game's key: the key
	// with 0x400, 0x200 and 0x100; none (0) with HOTKEYF_EXT (8). 0x5FA2E0;
	// the keyboard dialog's procedure calls it. Named by behavior.
	static unsigned short Game_Key(unsigned short hotkey);

	// (?) The game's key as the hot key control's word (ECX): the key's low
	// byte, and 4, 2, 1 and 8 for 0x400, 0x200, 0x100 and 0x1000 in the
	// next. 0x5FA310; the keyboard dialog's procedure calls it. Named by
	// behavior.
	static unsigned short Hotkey_Word(int key);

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

	// (?) Nothing: an empty function the game's start-up (0x531680) calls
	// on Instance between the mouse's set-up and the session's. Named by
	// behavior.
	void One_Time();

	// (?) The options read from the settings INI (CCINIClass::INI_RA2MD),
	// each with its current value as the default, in this order: [Options]
	// GameSpeed; Difficulty (above 3 becomes 4, below 1 becomes 0);
	// CampDifficulty and DetailLevel (above 1 become 2, below 1 become 0);
	// ScrollMethod, ScrollRate, AutoScroll; SidebarMode set (the sidebar
	// always on the right); SidebarCameoText, UnitActionLines, ShowHidden,
	// ToolTips; [Video] ScreenWidth, ScreenHeight, StretchMovies (kept only
	// while the screen can stretch, Game::CanStretchBlit), AllowHiResModes,
	// AllowModeToggle (Game::AllowModeToggle), AllowVRAMSidebar; [Audio]
	// SoundVolume, VoiceVolume, ScoreVolume (MovieVolume), each read as a
	// double, capped at 1.0 (a NaN is kept), stored as a float and passed
	// on as Set does (the level sets, the announcer, the music player; the
	// products of the double read, except the speech level and the music
	// player's, which use the stored float); IsScoreRepeat and
	// IsScoreShuffle (the music player's flags too), InGameMusic. Then the
	// movies seen: both -1, and the [Network] NetID text (200 characters)
	// with every character complemented (one that becomes 0 is 0xFFFF): its
	// first two space-separated numbers (wcstol, base 10) less one go to
	// LastUnlockedSovMovie and LastUnlockedAllMovie; each outside -1 .. 7
	// becomes -1. [Audio] SoundLatency, [Network] Socket (both 16 bits,
	// their defaults unsigned), NetCard and DestNet (into NetID, 64 bytes:
	// NetID and the 32 bytes after it). Last the sidebar's cameo texts
	// (MouseClass::SetCameoTextShown), the units' action lines (TechnoClass::
	// Set_843108) and the network settings (Set_Network). The values go to
	// the compiled-out debug print as they are read. Named by behavior.
	void Load_Settings();

	// (?) IsScoreShuffle (+0x46) and the music player's (ThemeClass::
	// IsScoreShuffle) set to `shuffle`, reported ON or OFF to the
	// compiled-out debug print. Named by behavior (the sound controls'
	// procedure calls it).
	void SetScoreShuffle(bool shuffle);

	// (?) IsScoreRepeat (+0x44) and the music player's set to `repeat`, as
	// SetScoreShuffle. Named by behavior.
	void SetScoreRepeat(bool repeat);

	// (?) The keyboard dialog (0xA3; Game::ShowSpecialDialog's dialog 4 and
	// the shell options' 0x5CE) run: BeginDialog with
	// Keyboard_Dialog_Procedure, and with a dialog the answer (-1 to start)
	// is its value, the dialog focused, and while the answer is negative the
	// wait round runs (2 when the game is over) and, outside a game
	// (Game::IsActive clear), the dialog frame is refreshed
	// (Refresh_Dialog_Frame(false)); the dialog ended. Always true. The
	// options are not read (a __thiscall that ignores ECX). Named by
	// behavior.
	bool Run_Keyboard_Dialog();

	// (?) The keyboard dialog's procedure (0x5FB320, a __stdcall DLGPROC the
	// ledger does not list; converted in wave 24d without a marker).
	// StandardWndProc first, its answer when not 0; the answer word
	// Run_Keyboard_Dialog waits on is the dialog's DWL_USER. 0x497 fills
	// the categories (0x467: the combo 0x4C7 refilled from
	// CommandClass::Array's UICategory, the first chosen,
	// LastKeyboardCategory -1, then 0x464). 0x464: unless the category is
	// LastKeyboardCategory, the commands of it (UICategory equal without
	// case) listed in 0x4C8 with their UIName and the command as item
	// data, the texts 0x4CB, 0x63C and 0x63B emptied (LB_SETCURSEL sent to
	// 0x63B, quirk kept) and 0x465. 0x465: the selected command's
	// UIDescription (0x4CB) and the name of its key in Hotkeys (0x63C,
	// GetKeyboardKeyString of the hot key word), the hot key control
	// cleared. 0x466: the hot key control's key (HOTKEYF_EXT: none) given
	// to the selected command unless KeyMapChecks refuses it
	// (Error:CannotMap, Error:CannotRemap in 0x63D): its old key and the
	// key's old command let go, the pair added (a key of 0 only unbinds).
	// WM_COMMAND: cancel (2) reads the saved keys and answers 2; 0x4C7 and
	// 0x4C8 the selections; 0x4CD's change shows the key's command
	// (0x63B); 0x4CF assigns; 0x4D0 deletes KEYBOARDMD.INI and reads the
	// keys; 0x686 writes every pair to KeyboardMD.ini ([Hotkey] name=key)
	// and answers 1. Commands answer 1, other messages 0. Named by
	// behavior.
	static std::intptr_t Keyboard_Dialog_Procedure(void * dialog, unsigned message, std::uintptr_t wParam,
		std::intptr_t lParam);

	// (?) The category the keyboard dialog lists (its combo's selection
	// when it last listed one; -1 to list again). Named by behavior.
	static int LastKeyboardCategory; // 0x832D8C

	// (?) The campaign movies the player may watch again added to the list
	// box `listBox` (the shell's movie dialog): the intro
	// (MovieUnlockableInfo::Common) when its file and description are set,
	// then the Soviet movies up to LastUnlockedSovMovie and the Allied ones
	// up to LastUnlockedAllMovie (none while that is negative), each list
	// stopping at the end mark (a null file name) and skipping an entry
	// without file or description. Each added one is its description from
	// the string table sent as message 0x4CD (the owner-drawn list's wide
	// add); unless that answers -1 (LB_ERR) the entry's address becomes the
	// new item's data (LB_SETITEMDATA, 0x19A). Named by behavior.
	void Fill_Movie_List(void * listBox) const;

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

namespace Game {

// (?) The settings INI's [Video] AllowModeToggle (the byte at 0xA8ED63),
// which Load_Settings reads with it as the default. MERGE: a game global
// declared here until the game globals declare it. Named after its key.
extern bool AllowModeToggle; // 0xA8ED63

} // namespace Game

// (?) The code a command-line password is checked by (a __fastcall with the
// text in ECX; Init.cpp's command-line parse compares it with one value):
// 0 for a null text. The text (at most 127 characters) is upper-cased
// (_strupr); a character that is not printable (isgraph) becomes
// 'A' + (its index % 26); a text shorter than 16 or of a length not a
// multiple of 4 is padded to the larger of 16 and its length rounded up to
// four, character i being 'A' + (((signed) character i - length) ^ 0x3F)
// + i) % 26. Then the CRC of the reversed text (CRCEngine, a fresh one;
// the CRC of the text itself is computed first and dropped) seeds a pass
// that xors each byte with the low byte of a running value (the value
// xored with the byte, then turned right by eight bits with the top byte
// the old low byte ored over the sign bits, the executable's sar); each
// byte i is ored with the mask 0x832C14[i & 7] and cleared of
// 0x832C0C[i & 7]; each group of four bytes a, b, c, d is mixed (byte
// arithmetic: c2 = 2c, x = (c2 ^ a*a) * a, d2 = d*d, y = ((d2 ^ 2b) + x)
// * c, z = x + y; then a*a ^ y, c2 ^ y, 2b ^ z, d2 ^ z); the CRC of the
// result is the code. Kept: isgraph of the sign-extended byte (FIX
// CmdLineCodeGraphBound: for a byte at 0x80 or above the executable reads
// the runtime's data before its table); and for a text of 125 or more
// characters the pad end mark is written one byte past the 128, over the
// executable's return address (FIX CmdLineCodePadBound: a larger buffer).
// Named by behavior.
int Command_Line_Code(char const * text);
