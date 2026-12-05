#include "cddrive/cd.h"
#include "platform/window.h"

#include "audio/audiocontroller.h"
#include "cddrive/cddrivemanagerclass.h"
#include "file/ccfileclass.h"
#include "file/cdfileclass.h"
#include "game/globals.h"
#include "mix/mixfileclass.h"
#include "pending/seams_media.h"
#include "platform/cd.h"
#include "platform/disk.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "text/stringtable.h"
#include "text/stricmp.h"
#include "theme/themeclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/ui.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <cstring>
#include <new>

int CD::CurrentDisc = -1; // 0x81FFB0

// gamemd 0x479710 CDDriveList::CDDriveList() (?)
CDDriveList::CDDriveList()
{
	for (int & drive : Drives) { // rep stosd, 0x1A words
		drive = 0;
	}
}

// gamemd 0x479730 CDDriveList::~CDDriveList() (?)
CDDriveList::~CDDriveList()
{
}

// gamemd 0x4796E0 CDDriveList::Instance initializer (?)
// gamemd 0x479700 CDDriveList::Instance exit routine (?)
CDDriveList CDDriveList::Instance; // the exit routine 0x479700 (registered with atexit by the initializer) is the empty destructor in line

namespace {

// The theme to resume once the disc is in: the one noted already, else
// the last theme played, else the queued one (inlined in slots 1 and 2).
void Note_Theme(CD & cd)
{
	if (cd.ResumeTheme == -1) { // +0x04
		int theme = ThemeClass::Instance.LastTheme; // 0xA83D14
		if (theme == -1) {
			theme = ThemeClass::Instance.QueuedTheme; // 0xA83D18
		}
		cd.ResumeTheme = theme;
	}
}

// An archive closed: "     Releasing %s" (its name, +0x0C; dropped), then
// deleted through slot 0 and cleared (inlined seven times).
void Release(MixFileClass *& mix)
{
	if (mix != nullptr) {
		delete mix;
		mix = nullptr;
	}
}

// An archive opened with the public key ("     Initializing %s" first;
// dropped); null when it cannot be allocated.
MixFileClass * Open_Mix(char const * name)
{
	return new (std::nothrow) MixFileClass(name, &MixFileClass::ArchiveKey); // 0x7C8E17 0x28 bytes; 0x5B3C20; 0x886980
}

// CCFileClass(name).Exists(false), the object destroyed at once.
bool File_Exists(char const * name)
{
	CCFileClass file(name); // 0x4739F0
	return file.Exists(false); // slot 5
}

} // namespace

// gamemd 0x4790E0 CD::ForceAvailable(int)
bool CD::ForceAvailable(int cd)
{
	if (cd == -2) {
		return true;
	}
	if (Seam::Media_NoCD) { // 0x89E3A0, compared with 1
		return true;
	}
	ResumeTheme = -1; // +0x04
	return IsAvailable(cd); // 0x4A8270
}

// gamemd 0x479110 CD::InsertCDDialog(int)
bool CD::InsertCDDialog(int)
{
	Note_Theme(*this);
	ThemeClass::Instance.Stop(false); // 0x720EA0
	WWMouseClass * const mouse = WWMouseClass::Instance; // 0x887640, unchecked
	bool wasHidden = false;
	bool useMouse = true;
	if constexpr (Fixes::Enabled) {
		// FIX CDDialogNoMouse: the executable calls the mouse's slots
		// through a null WWMouseClass::Instance; this skips the cursor
		// without a mouse.
		useMouse = mouse != nullptr;
	}
	if (useMouse) {
		wasHidden = mouse->GetRefCount() < 0; // slot 10
		while (mouse->GetRefCount() < 0) {
			mouse->ShowCursor(); // slot 4
		}
	}
	bool pump = true;
	if constexpr (Fixes::Enabled) {
		// FIX CDDialogNoInputManager: the executable pumps the input
		// through a null InputManagerClass::Instance (0x87F770); this
		// skips the pump without an input manager.
		pump = InputManagerClass::Instance != nullptr;
	}
	if (pump) {
		InputManagerClass::Instance->DoSomething(); // 0x87F770, unchecked; 0x54F720
	}
	WideChar const * const text = StringTable::LoadString("TXT_INSERT_CD_DIALOG", nullptr, "D:\\ra2mdpost\\CD.CPP", 0xA4); // 0x81C1D4; 0x81C1EC; 0x734E60
	bool const ok = UI::InsertCDDialog(text); // 0x623CD0
	if (pump) {
		InputManagerClass::Instance->DoSomething();
	}
	if (wasHidden) {
		mouse->HideCursor(); // slot 3, once
	}
	if (!ok && ResumeTheme != -1) {
		ThemeClass::Instance.Queue(ResumeTheme); // 0x720B20
		ResumeTheme = -1;
	}
	return ok;
}

// gamemd 0x4791F0 CD::SwapToDisk(int)
bool CD::SwapToDisk(int disk)
{
	// "***** Swapping to disk %d *****" (0x81C334; dropped).
	Note_Theme(*this);
	ThemeClass::Instance.Stop(false); // 0x720EA0
	Release(MixFileClass::MOVIES02D);  // 0x884E2C
	Release(Audio::ThemeMix);          // 0x87E738
	Release(MixFileClass::MULTI);      // 0x884DDC
	Release(MixFileClass::MULTIMD);    // 0x884DD8
	Release(MixFileClass::MAPS02D);    // 0x884E64
	Release(MixFileClass::MAPSMD02D);  // 0x884E60
	Release(MixFileClass::MAIN);       // 0x884E34
	if (!VolumeCheck()) { // 0x751C30
		// Quirk kept: not the game's disc answers true, the archives closed.
		return true;
	}
	MixFileClass::MAIN = Open_Mix("MAIN.MIX"); // 0x81C314
	// " Initialized %s" reads the new archive's name (+0x0C) unchecked;
	// dropped with the print.

	// The argument's stack slot is overwritten with the next number, which
	// every "%02d" below prints.
	int const number = disk + 1;
	char name[0x40];
	std::snprintf(name, sizeof name, "MAPSMD%02d.MIX", number); // 0x81C2EC, sprintf 0x7C8EF4
	MixFileClass::MAPSMD02D = Open_Mix(name); // not checked
	std::snprintf(name, sizeof name, "MAPS%02d.MIX", number); // 0x81C2C4
	MixFileClass::MAPS02D = Open_Mix(name);
	if (MixFileClass::MAPS02D == nullptr) {
		return false; // "     FAILED!"
	}
	// "     Initializing New Multi.Mix" (dropped).
	MixFileClass::MULTIMD = Open_Mix("MULTIMD.MIX"); // 0x81C284; not checked
	// "     Initializing Multi.Mix" (dropped).
	MixFileClass::MULTI = Open_Mix("MULTI.MIX"); // 0x81C258
	if (MixFileClass::MULTI == nullptr) {
		return false;
	}
	bool const themeMD = File_Exists("THEMEMD.MIX"); // 0x81C24C
	// " Initializing Themes.MIX" (dropped). No check.
	Audio::ThemeMix = Open_Mix(themeMD ? "THEMEMD.MIX" : "THEME.MIX"); // 0x81C220
	ThemeClass::Instance.Scan(); // 0x7207F0
	std::snprintf(name, sizeof name, "MOVMD%02d.MIX", number); // 0x81C210
	if (!File_Exists(name)) {
		std::snprintf(name, sizeof name, "MOVIES%02d.MIX", number); // 0x81C200
	}
	MixFileClass::MOVIES02D = Open_Mix(name);
	if (MixFileClass::MOVIES02D == nullptr) {
		return false;
	}
	return VolumeCheck();
}

// gamemd 0x4A8270 CD::IsAvailable(int) (?)
bool CD::IsAvailable(int cd)
{
	if (cd == -2) {
		return true;
	}
	if (cd >= 0) {
		cd = 2; // Yuri's Revenge's disc, whatever the number
	}
	int found = 0;
	bool settled = false;
	int const current = CDFileClass::CurrentDrive; // 0x89E414
	int number = CDDriveManagerClass::GetCDNumber(current, 0x3C); // 0x4A80D0
	if (number > -1 && (cd == number || cd == -1)) {
		found = current;
		// Drive 0 (A:) does not serve.
		settled = current != 0;
	}
	if (!settled) {
		int const last = CDFileClass::LastDrive; // 0x89E418
		if (last != 0 && last != CDFileClass::CurrentDrive) {
			number = CDDriveManagerClass::GetCDNumber(last, 0x258);
			if (number > -1) {
				if (cd == number) {
					// Quirk kept: the drive is not made the one in use.
					settled = true;
				} else if (cd == -1) {
					return true;
				}
			}
		}
	}
	if (!settled) {
		CDDriveManagerClass & drives = CDDriveManagerClass::Instance; // 0xA8E8E8
		int timeout = 0x78;
		for (;;) {
			// `found` is not reset between rounds (quirk kept; it can only
			// be 0 here).
			for (int i = 0; i < drives.Count; ++i) { // +0x68, read each step
				int drive = -1;
				if (drives.Count != 0) {
					if (drives.unknown_6C == drives.Count) { // +0x6C
						drives.unknown_6C = 0;
					}
					drive = drives.Drives[drives.unknown_6C];
					++drives.unknown_6C;
				}
				number = CDDriveManagerClass::GetCDNumber(drive, timeout);
				if (number > -1 && (cd == number || cd == -1 || cd == -2)) {
					found = drive;
					break;
				}
			}
			if (found > 0) {
				break;
			}
			if (!InsertCDDialog(cd)) { // slot 1
				return false;
			}
			timeout = 0x12C;
		}
		CDFileClass::SetDrive(found); // 0x47ADA0, the drive in ECX
		CDFileClass::RefreshSearchPaths(); // 0x47AAC0
	}
	if (cd > -1 && cd != CurrentDisc) { // 0x81FFB0
		CurrentDisc = cd;
		return SwapToDisk(cd); // slot 2
	}
	return true;
}

// gamemd 0x751C30 CD::VolumeCheck() (?)
bool CD::VolumeCheck()
{
	char roots[0x104];
	if (Platform::Logical_Drive_Strings(0x104, roots) == 0) { // GetLogicalDriveStringsA, 0x7E1154
		return false;
	}
	for (char const * root = roots; std::strlen(root) != 0; root += std::strlen(root) + 1) {
		if (Platform::Get_Drive_Type(root) != 5) { // GetDriveTypeA, DRIVE_CDROM
			continue;
		}
		// A 0x90-byte block is cleared and its first word given the drive
		// type, asked again; only its label (+0x04) is read.
		(void)Platform::Get_Drive_Type(root);
		unsigned sectorsPerCluster = 0;
		unsigned bytesPerSector = 0;
		unsigned freeClusters = 0;
		unsigned totalClusters = 0;
		if (!Platform::Disk_Free_Space(root, &sectorsPerCluster, &bytesPerSector, &freeClusters, &totalClusters)) { // 0x7E1254
			// "GetDiskFreeSpace() failed: %s" (dropped).
			continue;
		}
		// The free and total bytes are worked out and stored, not read.
		if (freeClusters != 0) {
			// A writable disc is not the game's ("VolumeCheck() - GetVolInfo
			// failed"; dropped).
			continue;
		}
		char label[0x40] = {};
		unsigned lastError = 0;
		if (!Platform::Volume_Label(root, label, 0x40, &lastError)) { // GetVolumeInformationA, 0x7E121C
			// "GetVolumeInformation() - failed: %s" and the line above
			// (dropped).
			continue;
		}
		for (int i = 1; i <= 8; ++i) {
			char expected[0x10];
			std::snprintf(expected, sizeof expected, "RA%d", i); // 0x846598
			if (Game_stricmp(expected, label) == 0) { // 0x7C8D20
				return true;
			}
		}
	}
	CD check; // on the stack, its vtable alone written
	return check.ForceAvailable(Game::RequiredCD); // 0x81C1D0; slot 0 called directly
}

// gamemd 0x4A83D0 Insert_Disk_Box(int) (?)
bool Insert_Disk_Box(int disk)
{
	char text[256];
	std::snprintf(text, sizeof(text), "Please insert disk %d", disk); // 0x81FFCC; sprintf 0x7C8EF4
	return Platform::Message_Box(nullptr, text, "Hey!", 1) == 1; // 0x81FFC4; 0x7E1460
}
