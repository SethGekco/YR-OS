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

// The block INT 21h function 440Dh minor 48h (lock or unlock removable
// media) takes through DS:EDX: the operation (0 lock, 1 unlock, 2 the
// lock status) and the number of locks the drive holds (the status call's
// answer).
struct MediaLockParameters
{
	unsigned char Operation = 0; // +0x00
	unsigned char NumLocks = 0;  // +0x01
};

// (?) 26 words at 0x89E3A8, one per drive letter as
// CDDriveManagerClass::Drives, and the CD tray code around them (0x479700
// to 0x47A91F; the executable's debug strings name the class
// CDControlClass, after its Lock_CD_Drive_95 and Unlock_CD_Drive_95). The
// constructor (0x479710, in line in the initializer 0x4796E0) zeroes the
// words; the exit routine (0x479700) and the destructor (0x479730) do
// nothing, and no code of the executable names the words. Nothing outside
// the tray code calls into it: the whole of it is dead code. Its debug
// prints go to the compiled-out log (0x4068E0, dropped here with the
// GetLastError calls that feed them). Named by behavior but for the two
// debug-string names.
struct CDDriveList
{
	CDDriveList();
	// Empty (0x479730 is a bare return).
	~CDDriveList();

	static CDDriveList Instance; // 0x89E3A8

	// (?) The tray opened: on Windows 9x (OSVersionClass IsWin9x) the
	// VWIN32 way (Eject_CD_95, this passed on); else the drive's volume
	// opened, locked (20 tries, 500 ms apart: on failure it is closed),
	// dismounted, its media let go (Prevent_Removal_Of_Volume false) and
	// ejected, the steps stopping at the first that fails; the volume
	// closed. `drive` counts from 0 for A:. Nothing when the drive is
	// neither removable nor a CD-ROM or does not open.
	void Force_CD_Eject(char drive);

	// (?) The volume of `drive` (0 for A:) opened ("\\.\X:", sharing
	// read and write, OPEN_EXISTING): read and write for a removable
	// drive (GetDriveTypeA 2), read for a CD-ROM (5); INVALID_HANDLE_VALUE
	// for any other drive or when it does not open.
	static void * Open_Volume(char drive);

	// (?) CloseHandle's answer (true here: the host's stand-in answers
	// nothing).
	static bool Close_Volume(void * volume);

	// (?) FSCTL_LOCK_VOLUME (0x90018) until it works, at most 20 tries,
	// 500 ms after each failure; false after the 20th.
	static bool Lock_Volume(void * volume);

	// (?) FSCTL_UNLOCK_VOLUME (0x9001C), tried as Lock_Volume.
	static bool Unlock_Volume(void * volume);

	// (?) FSCTL_DISMOUNT_VOLUME (0x90020), once.
	static bool Dismount_Volume(void * volume);

	// (?) IOCTL_STORAGE_MEDIA_REMOVAL (0x2D4804) with the one byte
	// `prevent`: the media locked in (true) or let go.
	static bool Prevent_Removal_Of_Volume(void * volume, bool prevent);

	// (?) IOCTL_STORAGE_EJECT_MEDIA (0x2D4808), once.
	static bool Auto_Eject_Volume(void * volume);

	// (?) Force_CD_Eject's Windows NT steps as one answer: true when the
	// volume opened, locked, dismounted, let its media go and ejected.
	static bool Eject_Volume(char drive);

	// (?) The tray locked on Windows NT: the volume opened (false when it
	// cannot be), locked (20 tries) and, once locked, its media locked in
	// (Prevent_Removal_Of_Volume true); then unlocked (20 tries, whether
	// or not it locked) and closed: true. Named after Lock_CD_Drive_95.
	static bool Lock_CD_Drive_NT(char drive);

	// (?) Lock_CD_Drive_NT with the media let go (false).
	static bool Unlock_CD_Drive_NT(char drive);

	// (?) The tray opened through VWIN32 (Windows 9x): the device opened
	// (unchecked), the logical volume `drive` + 1 (1 for A:) locked (level
	// 0, no permissions: on failure the handle is left open), its media
	// unlocked (Unlock_Media: on failure the volume is unlocked and the
	// handle left open), INT 21h 440Dh minor 49h (eject media, category 8)
	// sent; the volume unlocked and the device closed.
	void Eject_CD_95(char drive);

	// The tray locked through VWIN32: the device opened (unchecked), the
	// logical volume `drive` + 1 locked (false at once on failure, the
	// handle left open), its media locked (Lock_Media), the volume
	// unlocked and the device closed: Lock_Media's answer.
	bool Lock_CD_Drive_95(char drive);

	// Lock_CD_Drive_95 with Unlock_Media.
	bool Unlock_CD_Drive_95(char drive);

	// (?) Every lock of the media in logical drive `drive` (1 for A:)
	// undone: the lock status asked (440Dh minor 48h, operation 2; false
	// when the call fails, or fails with an error other than 0xB0 "not
	// locked" or 1 "not supported"), then as many unlocks (operation 1) as
	// the status counted (at least one, the count read again each round);
	// false at the first that fails. `vwin32` is the VWIN32 device.
	bool Unlock_Media(void * vwin32, char drive);

	// (?) The media in logical drive `drive` locked: Unlock_Media first
	// (its answer unused), then one lock (operation 0): true when it
	// worked.
	bool Lock_Media(void * vwin32, char drive);

	// (?) INT 21h 440Dh minor 49h (eject media, category 8) for logical
	// drive `drive`: true when the call worked without the carry flag.
	bool Eject_Media(void * vwin32, char drive);

	int Drives[26]; // +0x00
};

// (?) A box with no owner (MessageBoxA) saying "Please insert disk %d"
// with `disk`, captioned "Hey!", with OK and Cancel (1); true when OK.
// No caller in the executable (laid out after CD::IsAvailable). Named by
// behavior.
bool Insert_Disk_Box(int disk);
