// The CD check of wave 21b (lower range): CD::ForceAvailable, the drive
// search behind it (IsAvailable), the "insert the disc" dialog's wrapper
// (InsertCDDialog), the archive swap (SwapToDisk) and the volume check
// (VolumeCheck). The drives are the host's plain files and the platform
// handlers: a drive "holds the disc" when its label handler answers YR1 and
// the marker file "<letter>:\YR1.dsk" (a plain file name on the host) opens
// (CDDriveManagerClass::GetCDNumber, real since wave 14l). The test uses
// drives Q:, R: and A:; it works in its own directory (w21l_cd.d). The dialog
// (0x623CD0, real since wave 22a) runs through the platform handlers of
// tests/w22a_cddialog.h, which press OK or cancel as Dialog answers; the
// music is off (no scores), so
// ThemeClass's Stop and Queue do nothing but the theme noted on the CD
// shows. Expected values by hand from the disassembly of each function.
// VERIFIES 0x4790E0
// VERIFIES 0x4A8270
// VERIFIES 0x479110
// VERIFIES 0x4791F0
// VERIFIES 0x751C30
#include "w22a_cddialog.h"

#include "audio/audiocontroller.h"
#include "cddrive/cd.h"
#include "cddrive/cddrivemanagerclass.h"
#include "file/cdfileclass.h"
#include "game/globals.h"
#include "mix/mixfileclass.h"
#include "pending/seams_media.h"
#include "platform/cd.h"
#include "platform/disk.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "theme/themeclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <sys/stat.h>
#include <unistd.h>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// VolumeCheck's world: the drive roots, their kinds and free clusters.
std::string driveList;
std::string volumeLabel = "RA3";
unsigned freeOnQ = 0;
bool freeSpaceFails = false;
std::vector<std::string> kindsAsked;
std::vector<std::string> spaceAsked;

// The drives' labels: Q:, R: and A: are the game's disc (YR1), every other
// drive is missing (ERROR_PATH_NOT_FOUND, at once).
std::vector<std::string> asked;
char const * labelQ = "YR1";

bool Label(char const * root, char * label, unsigned size, unsigned * lastError)
{
	asked.push_back(root);
	std::string const name = root;
	if (name == "Q:\\" || name == "R:\\" || name == "A:\\") {
		std::snprintf(label, size, "%s", labelQ);
		return true;
	}
	if (name == "q:\\") { // VolumeCheck's lower-case roots
		std::snprintf(label, size, "%s", volumeLabel.c_str());
		return true;
	}
	*lastError = 3;
	return false;
}

void Marker(char letter, bool present)
{
	char name[16];
	std::snprintf(name, sizeof name, "%c:\\YR1.dsk", letter);
	if (present) {
		std::FILE * file = std::fopen(name, "wb");
		if (file != nullptr) {
			std::fclose(file);
		}
	} else {
		std::remove(name);
	}
}

int const Q = 'Q' - 'A';
int const R = 'R' - 'A';
int const F = 'F' - 'A'; // a drive with no disc

// The drive list and the drives in use, set for one case.
void Drives(int current, int last, std::vector<int> const & list, int next)
{
	CDFileClass::CurrentDrive = current;
	CDFileClass::LastDrive = last;
	CDDriveManagerClass & drives = CDDriveManagerClass::Instance;
	drives.Count = static_cast<int>(list.size());
	for (int i = 0; i < drives.Count; ++i) {
		drives.Drives[i] = list[i];
	}
	drives.unknown_6C = next;
	asked.clear();
}

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	int GetRefCount() const override { return Count; }
	void ShowCursor() override
	{
		++Count;
		++Shows;
	}
	void HideCursor() override
	{
		--Count;
		++Hides;
	}
	int Count = 0;
	int Shows = 0;
	int Hides = 0;
};

// The dialog: how often it was shown, with which text, and what the CD
// had noted then.
int dialogs = 0;
WideChar const * dialogText = nullptr;
std::vector<bool> answers; // one per dialog, false when none is left
CD * shown = nullptr;
int noted = 0;
int countDuring = 0;
Mouse * mouse = nullptr;
char markerAfterDialog = 0;

bool Dialog(WideChar const * text)
{
	++dialogs;
	dialogText = text;
	noted = shown != nullptr ? shown->ResumeTheme : -99;
	countDuring = mouse != nullptr ? mouse->Count : -99;
	if (markerAfterDialog != 0) {
		Marker(markerAfterDialog, true);
	}
	bool const answer = static_cast<std::size_t>(dialogs) <= answers.size() ? answers[dialogs - 1] : false;
	return answer;
}


unsigned List(unsigned size, char * buffer)
{
	if (driveList.empty()) {
		return 0;
	}
	std::memcpy(buffer, driveList.data(), driveList.size() < size ? driveList.size() : size);
	return static_cast<unsigned>(driveList.size() - 1);
}

unsigned Kind(char const * root)
{
	kindsAsked.push_back(root);
	return std::string(root) == "q:\\" || std::string(root) == "s:\\" ? 5u : 3u;
}

bool Space(char const * root, unsigned * sectors, unsigned * bytes, unsigned * free, unsigned * total)
{
	spaceAsked.push_back(root);
	if (freeSpaceFails) {
		return false;
	}
	*sectors = 1;
	*bytes = 2048;
	*free = std::string(root) == "q:\\" ? freeOnQ : 5;
	*total = 100;
	return true;
}

// Seven archives standing in for the open ones.
MixFileClass * Stand_In()
{
	return new MixFileClass("W21L_NONE.MIX", &MixFileClass::ArchiveKey);
}

MixFileClass ** const archives[] = {
	&MixFileClass::MOVIES02D, &Audio::ThemeMix, &MixFileClass::MULTI, &MixFileClass::MULTIMD,
	&MixFileClass::MAPS02D, &MixFileClass::MAPSMD02D, &MixFileClass::MAIN,
};

void Open_Stand_Ins()
{
	for (MixFileClass ** archive : archives) {
		*archive = Stand_In();
	}
}

void Close_All()
{
	for (MixFileClass ** archive : archives) {
		delete *archive;
		*archive = nullptr;
	}
}

bool All_Closed()
{
	for (MixFileClass ** archive : archives) {
		if (*archive != nullptr) {
			return false;
		}
	}
	return true;
}

bool Named(MixFileClass * archive, char const * name)
{
	return archive != nullptr && archive->FileName != nullptr && std::strcmp(archive->FileName, name) == 0;
}

void TestForceAvailable()
{
	CD cd;
	cd.ResumeTheme = 7;
	Drives(Q, 0, {}, 0);
	Check("-2: true", cd.ForceAvailable(-2));
	Check("-2: no drive asked, the theme kept", asked.empty() && cd.ResumeTheme == 7);
	Seam::Media_NoCD = true;
	Check("no CDs: true", cd.ForceAvailable(2));
	Check("no CDs: no drive asked, the theme kept", asked.empty() && cd.ResumeTheme == 7);
	Seam::Media_NoCD = false;

	// The drive in use holds the disc.
	Marker('Q', true);
	CD::CurrentDisc = 2;
	Check("Q: in use, disc 2: true", cd.ForceAvailable(2));
	Check("Q: asked once, the theme cleared", asked.size() == 1 && asked[0] == "Q:\\" && cd.ResumeTheme == -1);
	Check("disc 2 already current: no swap", CD::CurrentDisc == 2);
	Drives(Q, 0, {}, 0);
	Check("any disc (-1): true", cd.ForceAvailable(-1));
	Check("any disc: the current disc kept", CD::CurrentDisc == 2);
	// Disc 0 is taken for 2.
	Drives(Q, 0, {}, 0);
	Check("disc 0 as 2: true", cd.ForceAvailable(0) && CD::CurrentDisc == 2 && asked.size() == 1);

	// Another disc current: the swap runs (no drive list: VolumeCheck
	// false, the archives closed and true).
	Open_Stand_Ins();
	Drives(Q, 0, {}, 0);
	driveList.clear();
	CD::CurrentDisc = 0;
	Check("swap: true", cd.ForceAvailable(2));
	Check("swap: disc 2 current", CD::CurrentDisc == 2);
	Check("swap without the game's volume: every archive closed", All_Closed());
	Marker('Q', false);

	// The drive in use is A: (0): it does not serve; with nothing else,
	// the dialog.
	Marker('A', true);
	Drives(0, 0, {}, 0);
	dialogs = 0;
	answers = {false};
	Check("A: in use: false after the dialog", !cd.ForceAvailable(2));
	Check("A: in use: asked once, then the dialog", asked.size() == 1 && asked[0] == "A:\\" && dialogs == 1);
	Drives(0, 0, {}, 0);
	dialogs = 0;
	Check("A: in use, any disc: the dialog too", !cd.ForceAvailable(-1) && dialogs == 1);
	Marker('A', false);
}

void TestLastDrive()
{
	CD cd;
	Marker('R', true);
	CD::CurrentDisc = 2;
	// The drive in use is empty; the last one holds the disc.
	Drives(F, R, {}, 0);
	Check("last drive R: true", cd.ForceAvailable(2));
	Check("last drive: asked F: then R:", asked.size() == 2 && asked[0] == "F:\\" && asked[1] == "R:\\");
	Check("last drive: not made the drive in use (quirk)", CDFileClass::CurrentDrive == F && CDFileClass::LastDrive == R);
	Drives(F, R, {}, 0);
	Check("last drive, any disc: true", cd.ForceAvailable(-1) && asked.size() == 2);
	// The last drive equal to the one in use is not asked again.
	Drives(F, F, {}, 0);
	dialogs = 0;
	answers = {false};
	Check("last = current: false", !cd.ForceAvailable(2));
	Check("last = current: asked once", asked.size() == 1 && dialogs == 1);
	Marker('R', false);
}

void TestDriveList()
{
	CD cd;
	CD::CurrentDisc = 2;
	Marker('R', true);
	// The list from the rotating index: F: (empty) then R:.
	Drives(F, 0, {F, R}, 0);
	Check("list: true", cd.ForceAvailable(2));
	Check("list: asked F: (in use), F:, R:", asked.size() == 3 && asked[1] == "F:\\" && asked[2] == "R:\\");
	Check("list: R: becomes the drive in use, F: the last", CDFileClass::CurrentDrive == R && CDFileClass::LastDrive == F);
	Check("list: the index past R:", CDDriveManagerClass::Instance.unknown_6C == 2);
	// The index at the end starts again from the front.
	Drives(F, 0, {R, F}, 2);
	Check("index at the end: true", cd.ForceAvailable(2));
	Check("index at the end: R: first", asked.size() == 2 && asked[1] == "R:\\"
		&& CDDriveManagerClass::Instance.unknown_6C == 1);
	// From the middle: F: then (wrapping) R:.
	Drives(F, 0, {R, F}, 1);
	Check("index 1: true", cd.ForceAvailable(-1));
	Check("index 1: F: then R:", asked.size() == 3 && asked[1] == "F:\\" && asked[2] == "R:\\");
	Marker('R', false);

	// A: found in the list does not serve: the dialog.
	Marker('A', true);
	Drives(F, 0, {0}, 0);
	dialogs = 0;
	answers = {false};
	Check("A: in the list: false", !cd.ForceAvailable(2) && dialogs == 1);
	Check("A: in the list: not made the drive in use", CDFileClass::CurrentDrive == F);
	Marker('A', false);
}

void TestDialog()
{
	CD cd;
	shown = &cd;
	CD::CurrentDisc = 2;
	Mouse pointer;
	pointer.Count = -2;
	mouse = &pointer;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &pointer;
	InputManagerClass * const savedInput = InputManagerClass::Instance;
	// The executable pumps the input through the instance unchecked: one
	// is lent (its pump finds no message to take).
	static InputManagerClass input;
	InputManagerClass::Instance = &input;

	// Nothing found: the dialog; OK asks the drives again, cancel gives up.
	ThemeClass::Instance.LastTheme = 6;
	ThemeClass::Instance.QueuedTheme = 9;
	Drives(F, 0, {F}, 0);
	dialogs = 0;
	answers = {true, false};
	Check("OK then cancel: false", !cd.ForceAvailable(2));
	Check("OK then cancel: two dialogs", dialogs == 2);
	Check("the drives asked again after OK", asked.size() == 3);
	Check("the dialog's text", dialogText != nullptr);
	Check("the theme noted during the dialog: the last", noted == 6);
	Check("cancel: the theme queued and cleared", cd.ResumeTheme == -1);
	Check("the cursor shown during the dialog", countDuring == 0);
	// Shown until the count is 0 (twice, then once), hidden once after
	// each dialog: the count ends one higher (quirk kept).
	Check("the cursor hidden once after each dialog", pointer.Shows == 3 && pointer.Hides == 2 && pointer.Count == -1);

	// No last theme: the queued one is noted.
	ThemeClass::Instance.LastTheme = -1;
	Drives(F, 0, {F}, 0);
	dialogs = 0;
	answers = {false};
	cd.ForceAvailable(2);
	Check("no last theme: the queued one noted", noted == 9);

	// OK, and the disc is in R: now: R: is used, the theme kept.
	ThemeClass::Instance.LastTheme = 4;
	pointer.Count = 0;
	pointer.Shows = 0;
	pointer.Hides = 0;
	Drives(F, 0, {R}, 0);
	dialogs = 0;
	answers = {true};
	markerAfterDialog = 'R';
	Check("OK with the disc in: true", cd.ForceAvailable(2));
	Check("OK with the disc in: one dialog, R: in use", dialogs == 1 && CDFileClass::CurrentDrive == R);
	Check("OK: the theme stays noted", cd.ResumeTheme == 4);
	Check("a shown cursor is left alone", pointer.Shows == 0 && pointer.Hides == 0);
	markerAfterDialog = 0;
	Marker('R', false);

	// The dialog straight away (slot 1), the cursor shown.
	auto const straight = [&](char const * how) {
		cd.ResumeTheme = -1;
		ThemeClass::Instance.LastTheme = 3;
		dialogs = 0;
		answers = {true};
		Check((std::string("InsertCDDialog OK: true, ") + how).c_str(), cd.InsertCDDialog(123));
		Check((std::string("InsertCDDialog: the last theme noted, ") + how).c_str(), cd.ResumeTheme == 3 && dialogs == 1);
		answers = {false};
		dialogs = 0;
		Check((std::string("InsertCDDialog cancel: false, the theme cleared, ") + how).c_str(),
			!cd.InsertCDDialog(0) && cd.ResumeTheme == -1);
	};
	straight("a mouse");
	if constexpr (Fixes::Enabled) {
		// FIX CDDialogNoMouse and CDDialogNoInputManager: neither is
		// called through null.
		WWMouseClass::Instance = nullptr;
		mouse = nullptr;
		InputManagerClass::Instance = nullptr;
		straight("no mouse, no input manager");
	}

	WWMouseClass::Instance = savedMouse;
	InputManagerClass::Instance = savedInput;
	ThemeClass::Instance.LastTheme = -1;
	ThemeClass::Instance.QueuedTheme = -1;
	shown = nullptr;
}

void TestVolumeCheck()
{
	Platform::LogicalDriveStringsHandler = List;
	Platform::DriveTypeHandler = Kind;
	Platform::DiskFreeSpaceHandler = Space;

	driveList.clear();
	Check("no drive list: false", !CD::VolumeCheck());

	driveList = std::string("c:\\") + '\0' + "q:\\" + '\0' + '\0';
	volumeLabel = "ra3";
	freeOnQ = 0;
	kindsAsked.clear();
	spaceAsked.clear();
	Check("q: labelled ra3: true", CD::VolumeCheck());
	Check("each root's kind asked, q: twice", kindsAsked.size() == 3 && kindsAsked[0] == "c:\\" && kindsAsked[2] == "q:\\");
	Check("only q:'s space asked", spaceAsked.size() == 1 && spaceAsked[0] == "q:\\");
	volumeLabel = "RA8";
	Check("RA8: true", CD::VolumeCheck());

	// Not the game's volume: the answer is a CD's ForceAvailable for the
	// required disc.
	int const savedCD = Game::RequiredCD;
	volumeLabel = "RA9";
	Game::RequiredCD = -2;
	Check("RA9, no disc needed: true", CD::VolumeCheck());
	volumeLabel = "RA0";
	Game::RequiredCD = 2;
	Drives(F, 0, {}, 0);
	dialogs = 0;
	answers = {false};
	Check("RA0, disc 2 not found: false", !CD::VolumeCheck() && dialogs == 1);
	// A disc with free clusters is not looked at.
	volumeLabel = "RA1";
	freeOnQ = 1;
	Drives(F, 0, {}, 0);
	dialogs = 0;
	Check("free clusters: not the game's", !CD::VolumeCheck() && dialogs == 1);
	freeOnQ = 0;
	freeSpaceFails = true;
	Drives(F, 0, {}, 0);
	dialogs = 0;
	Check("no free space answer: not the game's", !CD::VolumeCheck() && dialogs == 1);
	freeSpaceFails = false;
	Game::RequiredCD = savedCD;
}

void TestSwap()
{
	CD cd;
	cd.ResumeTheme = -1;
	ThemeClass::Instance.LastTheme = 8;
	driveList = std::string("q:\\") + '\0' + '\0';
	volumeLabel = "RA1";
	freeOnQ = 0;

	// The game's volume: the archives of disc 1 ("02").
	Open_Stand_Ins();
	Check("swap to 1: true", cd.SwapToDisk(1));
	Check("the theme noted", cd.ResumeTheme == 8);
	Check("MAIN.MIX", Named(MixFileClass::MAIN, "MAIN.MIX"));
	Check("MAPSMD02.MIX", Named(MixFileClass::MAPSMD02D, "MAPSMD02.MIX"));
	Check("MAPS02.MIX", Named(MixFileClass::MAPS02D, "MAPS02.MIX"));
	Check("MULTIMD.MIX", Named(MixFileClass::MULTIMD, "MULTIMD.MIX"));
	Check("MULTI.MIX", Named(MixFileClass::MULTI, "MULTI.MIX"));
	Check("THEME.MIX without THEMEMD.MIX", Named(Audio::ThemeMix, "THEME.MIX"));
	Check("MOVIES02.MIX without MOVMD02.MIX", Named(MixFileClass::MOVIES02D, "MOVIES02.MIX"));

	// THEMEMD.MIX and MOVMD<nn>.MIX as plain files: they are taken.
	for (char const * name : {"THEMEMD.MIX", "MOVMD06.MIX"}) {
		std::FILE * file = std::fopen(name, "wb");
		if (file != nullptr) {
			std::fclose(file);
		}
	}
	Check("swap to 5: true", cd.SwapToDisk(5));
	Check("MAPS06.MIX", Named(MixFileClass::MAPS02D, "MAPS06.MIX"));
	Check("THEMEMD.MIX taken", Named(Audio::ThemeMix, "THEMEMD.MIX"));
	Check("MOVMD06.MIX taken", Named(MixFileClass::MOVIES02D, "MOVMD06.MIX"));
	Close_All();
	std::remove("THEMEMD.MIX");
	std::remove("MOVMD06.MIX");

	// Opened, then the second VolumeCheck's answer: the volume gone by
	// then is not checked again here; a disc with free clusters before
	// the swap leaves the archives closed and answers true (quirk).
	Open_Stand_Ins();
	freeOnQ = 1;
	int const savedCD = Game::RequiredCD;
	Game::RequiredCD = 2;
	Drives(F, 0, {}, 0);
	dialogs = 0;
	answers = {false};
	Check("not the game's volume: true", cd.SwapToDisk(1));
	Check("not the game's volume: every archive closed", All_Closed());
	Game::RequiredCD = savedCD;
	freeOnQ = 0;
	ThemeClass::Instance.LastTheme = -1;
}

} // namespace

int main()
{
	// The archives' constructors (the stand-ins, SwapToDisk's opens) ask
	// the CD check for Game::RequiredCD: no disc here.
	Game::RequiredCD = -2;
	// The marker and archive files have fixed names: the test works in a
	// directory of its own.
	mkdir("w21l_cd.d", 0755);
	if (chdir("w21l_cd.d") != 0) {
		std::printf("FAIL cannot enter w21l_cd.d\n");
		return 1;
	}
	bool const savedNoCD = Seam::Media_NoCD;
	int const savedCurrent = CDFileClass::CurrentDrive;
	int const savedLast = CDFileClass::LastDrive;
	Seam::Media_NoCD = false;
	Platform::VolumeLabelHandler = Label;
	W22aCD::Install([] { return Dialog(W22aCD::Text) ? 0x5C1 : 0x5C0; });
	// The CD dialog shows the cursor and pumps the input through the mouse
	// and the input manager unchecked (null ones fault in the executable):
	// both lent for the whole test.
	Mouse lentMouse;
	static InputManagerClass lentInput;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	InputManagerClass * const savedInput = InputManagerClass::Instance;
	WWMouseClass::Instance = &lentMouse;
	InputManagerClass::Instance = &lentInput;

#ifdef _WIN32
	// "Q:\YR1.dsk" and the others are drives on Windows: a disc in needs a
	// writable Q:, R: and A:, which the Wine prefix has not. The cases with
	// drives are skipped; the volume check needs none.
	std::FILE * const probe = std::fopen("Q:\\YR1.dsk", "wb");
	bool const drives = probe != nullptr;
	if (probe != nullptr) {
		std::fclose(probe);
		std::remove("Q:\\YR1.dsk");
	} else {
		std::printf("note: no drives Q:, R:, A: to put the disc markers on; the drive cases are skipped\n");
	}
#else
	bool const drives = true;
#endif
	if (drives) {
		TestForceAvailable();
		TestLastDrive();
		TestDriveList();
		TestDialog();
	}
	TestVolumeCheck();
	if (drives) {
		TestSwap();
	}

	W22aCD::Remove();
	WWMouseClass::Instance = savedMouse;
	InputManagerClass::Instance = savedInput;
	Platform::VolumeLabelHandler = nullptr;
	Platform::LogicalDriveStringsHandler = nullptr;
	Platform::DriveTypeHandler = nullptr;
	Platform::DiskFreeSpaceHandler = nullptr;
	Seam::Media_NoCD = savedNoCD;
	CDFileClass::CurrentDrive = savedCurrent;
	CDFileClass::LastDrive = savedLast;
	if (chdir("..") == 0) {
		rmdir("w21l_cd.d");
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
