#pragma once

// The CD check (YRpp CD.h, 8 bytes; vtable 0x7E4C30, three slots). The
// game never keeps one: each caller makes one on the stack, writes only
// its vtable, and calls slot 0 with the disc it needs (Game::RequiredCD).
// The tree's callers do the same with a local `CD`.
//
// The discs are numbered as Game::RequiredCD is: -2 for none needed (the
// game runs without CDs), -1 for any disc of the game, and any disc number
// for Yuri's Revenge's disc, 2 (CDDriveManagerClass::GetCDNumber).
class CD
{
public:
	// (?) The disc the game has switched its archives to: SwapToDisk runs
	// only when the disc asked for is another. -1 at start-up. Named by
	// behavior.
	static int CurrentDisc; // 0x81FFB0

	// Slot 0 (+0x00): whether disc `cd` is at hand, asking for it until it
	// is or the player gives up. True at once for -2 or when the game runs
	// without CDs (Seam::Media_NoCD); otherwise ResumeTheme is cleared
	// (-1) and IsAvailable answers.
	virtual bool ForceAvailable(int cd);

	// Slot 1 (+0x04): asks the player to insert the disc (the argument is
	// not read). The music is stopped (ThemeClass::Stop(false)) after its
	// theme is noted in ResumeTheme (when that is -1: the last theme, or
	// the queued one when there is none); the mouse cursor is shown while
	// the dialog is up (ShowCursor until the count is not negative; one
	// HideCursor afterwards when it was hidden); the input is pumped
	// (InputManagerClass::DoSomething) before and after the dialog with
	// TXT_INSERT_CD_DIALOG (UI::InsertCDDialog, 0x623CD0), whose
	// answer this is (OK pressed). When the player cancels, the noted
	// theme is queued again and ResumeTheme cleared. The mouse and the
	// input manager are called through unchecked (FIX CDDialogNoMouse and
	// CDDialogNoInputManager in the body skip them when null).
	virtual bool InsertCDDialog(int cd);

	// Slot 2 (+0x08): the game's disc-bound
	// archives closed and opened again from disc `disk`. The theme is
	// noted and the music stopped as in InsertCDDialog; then MOVIES<nn>,
	// the themes (Audio::ThemeMix), MULTI, MULTIMD, MAPS<nn>, MAPSMD<nn>
	// and MAIN are deleted (slot 0) and cleared, in that order. Then, only
	// when VolumeCheck finds the game's disc (quirk kept: else true at
	// once, with the archives closed): MAIN.MIX, MAPSMD<nn>.MIX,
	// MAPS<nn>.MIX, MULTIMD.MIX, MULTI.MIX, THEMEMD.MIX (THEME.MIX when
	// that file does not exist; ThemeClass::Scan follows) and
	// MOVMD<nn>.MIX (MOVIES<nn>.MIX when that does not exist) are opened
	// with MixFileClass::ArchiveKey, <nn> being `disk` + 1 in two digits.
	// False when MAPS, MULTI or the movies cannot be allocated (the rest
	// are not checked); otherwise VolumeCheck's second answer.
	virtual bool SwapToDisk(int disk);

	// (?) The search behind ForceAvailable (0x4A8270): -2 answers true;
	// any disc number is taken for 2. The drive in use
	// (CDFileClass::CurrentDrive) is asked first (GetCDNumber, 60 steps):
	// it serves when it holds the disc (any disc for -1), unless it is A:
	// (drive 0). Then the last drive used (CDFileClass::LastDrive, when
	// set and not the drive in use; 600 steps): holding the disc it
	// serves without becoming the drive in use (quirk kept), and for -1 the
	// answer is true at once. Then the CD drives are asked in turn
	// (CDDriveManagerClass::Instance, from the rotating index unknown_6C;
	// 120 steps, 300 after the first dialog) until one holds the disc; a
	// drive found other than A: becomes the drive in use (CDFileClass::
	// SetDrive, then RefreshSearchPaths). While none is found the player is
	// asked (slot 1): giving up answers false, OK asks the drives again.
	// When the disc was found and is a disc number other than CurrentDisc,
	// that becomes CurrentDisc and slot 2 (SwapToDisk) answers; otherwise
	// true. A __thiscall. Named by behavior.
	bool IsAvailable(int cd);

	// (?) Whether a CD-ROM drive holds a full volume (no free clusters)
	// labelled RA1 to RA8 (any case): each root of GetLogicalDriveStringsA
	// whose drive type is 5 is asked GetDiskFreeSpaceA and, with no free
	// clusters, GetVolumeInformationA (a 0x40-byte label). None (or no
	// drive list: false at once) and the answer is a stack CD's
	// ForceAvailable(Game::RequiredCD). The failures are logged (dropped).
	// A free function in the executable (named by the log text "VolumeCheck()
	// - GetVolInfo failed").
	static bool VolumeCheck();

	// (?) +0x04 (YRpp unknown_04): the theme to play again once the disc
	// is in. The original's stack objects leave it unset; ForceAvailable
	// sets -1 before anything reads it. Named by behavior.
	int ResumeTheme = -1;
};

// (?) 26 words at 0x89E3A8, one per drive letter as
// CDDriveManagerClass::Drives: the constructor (0x479710, not a ledger
// function, in line in the initializer 0x4796E0) zeroes them, the exit
// routine (0x479700, not a ledger function) does nothing, and no other
// code of the executable names them. Named by behavior.
struct CDDriveList
{
	CDDriveList();
	// Empty (0x479700 is a bare return).
	~CDDriveList();

	static CDDriveList Instance; // 0x89E3A8

	int Drives[26]; // +0x00
};
