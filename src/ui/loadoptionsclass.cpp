#include "platform/systemcall.h"
#include "ui/loadoptionsclass.h"

#include "campaign/campaignclass.h"
#include "cddrive/cd.h"
#include "cddrive/cddrivemanagerclass.h"
#include "file/ccfileclass.h"
#include "file/rawfileclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "library/gamma10.h"
#include "library/library.h"
#include "platform/datetime.h"
#include "platform/findfile.h"
#include "platform/ime.h"
#include "platform/wprintf.h"
#include "runtime/crtrand.h"
#include "runtime/fixes.h"
#include "runtime/qsort.h"
#include "text/convert.h"
#include "text/strtrim.h"
#include "ui/netshare.h"
#include "ui/titlepicture.h"
#include "ui/wwmessagebox.h"
#include "platform/file.h"
#include "platform/stricmp.h"
#include "scenario/savegameinformation.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/ui.h"
#include "ui/ownerdraw.h"
#include "shell/gamewindow.h"
#include "platform/windowops.h"
#include "platform/window.h"
#include "ui/wwmouseclass.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace {

// wcscpy (0x7CA489).
void WideCopy(WideChar * dest, WideChar const * source)
{
	int i = 0;
	for (; source[i] != 0; ++i) {
		dest[i] = source[i];
	}
	dest[i] = 0;
}

// The cursor's hide count put back to `count` (GetRefCount, slot 10): shown
// while it is below, hidden while it is above.
void RestoreCursorCount(int count)
{
	while (WWMouseClass::Instance->GetRefCount() < count) {
		WWMouseClass::Instance->ShowCursor(); // slot 4
	}
	while (WWMouseClass::Instance->GetRefCount() > count) {
		WWMouseClass::Instance->HideCursor(); // slot 3
	}
}

} // namespace

// gamemd 0x558740 LoadOptionsClass::LoadOptionsClass()
LoadOptionsClass::LoadOptionsClass()
{
	Mode = 0;                  // +0x04
	Description = nullptr;     // +0x0C
	Callback = nullptr;        // +0x14
	Extension = "SAV";         // 0x829EA0
	SpaceRequirement = 0x800;
	FileEntries.Clear();       // slot 3 of 0x7ED30C
}

// The executable holds the body twice: the destructor proper (0x558790,
// which MapSeedClass's runs) and the deleting one of the vtable (0x55A0D0).
// gamemd 0x558790 LoadOptionsClass::~LoadOptionsClass()
// gamemd 0x55A0D0 LoadOptionsClass::~LoadOptionsClass() (deleting)
LoadOptionsClass::~LoadOptionsClass()
{
	ClearEntries(); // the same steps inline; the vector's own destructor follows in line
}

// gamemd 0x559670 LoadOptionsClass::ClearEntries() (?)
void LoadOptionsClass::ClearEntries()
{
	for (int index = 0; index < FileEntries.Count; ++index) { // +0x30
		delete FileEntries.Items[index]; // +0x24; 0x7C8B3D
	}
	FileEntries.Clear(); // slot 3 (+0x0C) of the vector at +0x20
}

// gamemd 0x559D60 LoadOptionsClass::LoadMission(char const *)
bool LoadOptionsClass::LoadMission(char const * name)
{
	int const count = WWMouseClass::Instance->GetRefCount(); // 0x887640; slot 10
	WideChar const * const text = StringTable::LoadString("TXT_LOADING", nullptr, "D:\\ra2mdpost\\LoadDlg.CPP", 0x41C);
	void * const dialog = UI::BeginStatusDialog(text, nullptr, nullptr); // 0x623230
	WWMouseClass::Instance->HideCursor(); // slot 3
	if (dialog != nullptr) {
		UI::FocusOnWindow(dialog); // 0x622800
	}
	Game::ScenarioStarted = false;      // 0xA8ED5C
	Unsorted::TacticalActive = false;   // 0xA8E378
	SessionClass::Instance.Pause();     // 0x69BB40
	bool const loaded = ScenarioClass::LoadGame(name); // 0x67E440
	RestoreCursorCount(count);
	if (dialog != nullptr) {
		UI::EndDialog(dialog); // 0x622720
	}
	return loaded;
}

// The ledger lists 0x559E7B, the call of SaveGame after the dialog, as an
// entry of its own; it is this body's tail.
// gamemd 0x559E40 LoadOptionsClass::SaveMission(char const *, WideChar const *)
// gamemd 0x559E7B LoadOptionsClass::SaveMission(char const *, WideChar const *)
bool LoadOptionsClass::SaveMission(char const * name, WideChar const * description)
{
	WideChar const * const text = StringTable::LoadString("TXT_SAVING_GAME", nullptr, "D:\\ra2mdpost\\LoadDlg.CPP", 0x453);
	void * const dialog = UI::BeginStatusDialog(text, nullptr, nullptr); // 0x623230
	WWMouseClass::Instance->HideCursor(); // slot 3
	if (dialog != nullptr) {
		UI::FocusOnWindow(dialog); // 0x622800
	}
	bool const saved = ScenarioClass::SaveGame(name, description, false); // 0x67CEF0
	// Shown once again; the hide count is not compared, as LoadMission does.
	WWMouseClass::Instance->ShowCursor(); // slot 4
	if (dialog != nullptr) {
		UI::EndDialog(dialog); // 0x622720
	}
	return saved;
}

// gamemd 0x559EB0 LoadOptionsClass::DeleteMission(char const *)
bool LoadOptionsClass::DeleteMission(char const * name)
{
	return Platform::File_Delete(name); // DeleteFileA(name) == 1
}

// gamemd 0x559ED0 LoadOptionsClass::GetFileEntry(FileEntryClass &, void const *)
bool LoadOptionsClass::GetFileEntry(FileEntryClass & entry, void const * findData)
{
	// The executable gives up only when both pointers are null (the entry
	// is a reference here) and reads the found file whenever the entry is
	// not, a null `findData` included.
	if constexpr (Fixes::Enabled) {
		// FIX LoadEntryNoFindData: the executable reads the found file's
		// name through a null `findData` (a fault); this answers false.
		if (findData == nullptr) {
			return false;
		}
	}
	FindFileData const & found = *static_cast<FindFileData const *>(findData);
	// The network game's save is not listed.
	if (Platform_Stricmp(found.FileName, "SAVEGAME.NET") == 0) { // +0x2C; 0x7C8D20, 0x820DAC
		return false;
	}
	SavegameInformation info;
	bool const read = SavegameInformation::ReadFromFile(found.FileName, &info); // 0x67FD20
	if (!read) {
		return false;
	}
	WideCopy(entry.Name, info.GetScenarioDescription()); // +0x000
	// LIBRARY Gamma10 (Ares 1.0): another mod's or version's save hidden.
	entry.IsWrongVersion = static_cast<unsigned>(info.GetInternalVersion())
		!= (Library::Points ? Library::Gamma10::Save_Magic(Game::Savegame_Magic) : Game::Savegame_Magic); // +0x1B5; 0x83D560
	entry.IsValid = read;                                  // +0x1B4
	entry.TechLevel = info.GetScenarioNumber();            // +0x120
	entry.CampaignIndex = info.GetCampaign();              // +0x1A8
	entry.GameMode = info.GetGameType();                   // +0x1B8
	// The executable copies the whole name (strcpy) into the 0x20 bytes
	// of Filename at +0x100: a longer one runs over TechLevel and
	// HouseIndex into HouseName (written again below), from 168 characters
	// over CampaignIndex, and from 188 out of the entry's 0x1BC bytes.
	if constexpr (Fixes::Enabled) {
		// FIX LoadEntryFilenameBound: the executable strcpy's a found
		// file's name of any length (up to 259 characters) into the entry's
		// 32 bytes for it, over the fields behind and past the entry; this
		// cuts it at 31 characters.
		std::strncpy(entry.Filename, found.FileName, sizeof(entry.Filename) - 1); // +0x100
		entry.Filename[sizeof(entry.Filename) - 1] = 0;
	} else {
		std::strcpy(reinterpret_cast<char *>(&entry) + 0x100, found.FileName); // +0x100
	}
	WideCopy(entry.HouseName, info.GetPlayerHouse());      // +0x128
	if (entry.Filename[0] == 0) {
		std::strcpy(entry.Filename, found.AlternateFileName); // +0x130, at most 14 bytes
	}
	entry.LastWriteTime[0] = found.LastWriteTime[0];       // +0x1AC from +0x14
	entry.LastWriteTime[1] = found.LastWriteTime[1];
	return true;
}

// The four are StringTable::LoadString with the label in ECX, no
// extra-data pointer (EDX 0), the file "D:\ra2mdpost\LoadDlg.CPP"
// (0x829F5C) and the line on the stack.

// gamemd 0x55A050 LoadOptionsClass::GetUIString_Load()
WideChar const * LoadOptionsClass::GetUIString_Load()
{
	return StringTable::LoadString("GUI:LoadMissionMenu", nullptr, "D:\\ra2mdpost\\LoadDlg.CPP", 0x4C0);
}

// gamemd 0x55A070 LoadOptionsClass::GetUIString_Save()
WideChar const * LoadOptionsClass::GetUIString_Save()
{
	return StringTable::LoadString("GUI:SaveMissionMenu", nullptr, "D:\\ra2mdpost\\LoadDlg.CPP", 0x4C6);
}

// gamemd 0x55A090 LoadOptionsClass::GetUIString_Delete()
WideChar const * LoadOptionsClass::GetUIString_Delete()
{
	return StringTable::LoadString("GUI:DeleteMissionMenu", nullptr, "D:\\ra2mdpost\\LoadDlg.CPP", 0x4CC);
}

// gamemd 0x55A0B0 LoadOptionsClass::GetUIString_GameSaved()
WideChar const * LoadOptionsClass::GetUIString_GameSaved()
{
	return StringTable::LoadString("TXT_GAME_WAS_SAVED", nullptr, "D:\\ra2mdpost\\LoadDlg.CPP", 0x4D2);
}

// gamemd 0x5587F0 LoadOptionsClass::LoadDialog()
bool LoadOptionsClass::LoadDialog()
{
	Mode = 1;               // +0x04  load
	Description = nullptr;  // +0x0C
	return Process();       // a jump to 0x558DD0
}

// gamemd 0x558810 LoadOptionsClass::SaveDialog(WideChar const *) (?)
bool LoadOptionsClass::SaveDialog(WideChar const * description)
{
	Mode = 2; // +0x04  save
	Description = description != nullptr ? description : ScenarioClass::Instance->Name; // +0x0C; 0xA8B230, +0x1360
	return Process(); // 0x558DD0
}

// gamemd 0x558840 LoadOptionsClass::DeleteDialog() (?)
bool LoadOptionsClass::DeleteDialog()
{
	Mode = 3;              // +0x04  delete
	Description = nullptr; // +0x0C
	return Process();      // a jump to 0x558DD0
}

namespace {

// The dialog's LoadOptionsClass (its value, index 8: DWL_USER).
LoadOptionsClass * OptionsOf(void * dialog)
{
	return reinterpret_cast<LoadOptionsClass *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474
}

// The three columns of a dialog's file list (message 0x497).
void SetListColumns(void * dialog, int list)
{
	Platform::Send_Dialog_Item_Message(dialog, list, 0x4A6, 0xF9, 2); // 0x7E14E4
	Platform::Send_Dialog_Item_Message(dialog, list, 0x4A6, 0x38, 0xFF);
	Platform::Send_Dialog_Item_Message(dialog, list, 0x4A6, 0, 0x13B);
}

// What the three procedures share before their own messages: the standard
// procedure's answer, WM_MOVING and WM_PAINT. True when it answered.
bool CommonMessage(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam,
	std::intptr_t & answer)
{
	answer = UI::StandardWndProc(dialog, message, wParam, lParam); // 0x622B50
	if (answer != 0) {
		return true;
	}
	if (message == 0x216) { // WM_MOVING
		answer = Game::OnWindowMoving(reinterpret_cast<LTRBStruct *>(lParam)) ? 1 : 0; // 0x776D80; & 0xFF
		return true;
	}
	if (message == 0xF) { // WM_PAINT
		OwnerDraw::RunPendingFadeOut(dialog); // 0x607FD0
		answer = 1;
		return true;
	}
	return false;
}

} // namespace

// gamemd 0x558A30 LoadOptionsClass::LoadDialogProc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK LoadOptionsClass::LoadDialogProc(void * dialog, unsigned message, std::uintptr_t wParam,
	std::intptr_t lParam)
{
	std::intptr_t answer = 0;
	if (CommonMessage(dialog, message, wParam, lParam, answer)) {
		return answer;
	}
	if (message == 0x111) { // WM_COMMAND
		unsigned const id = static_cast<unsigned>(wParam) & 0xFFFF;
		unsigned const notification = static_cast<unsigned>(wParam) >> 16;
		LoadOptionsClass * const self = OptionsOf(dialog);
		if constexpr (Fixes::Enabled) {
			// FIX LoadDialogNullOptions: the executable stores through the
			// window's value unchecked (null before the dialog's value is
			// set); this stores nothing then.
			if (self == nullptr) {
				return 0;
			}
		}
		if (id == 0x40F) {
			if (notification == 0) {
				self->Result = 0x40F; // +0x18
			}
		} else if (id == 0x525) {
			if (notification == 2 // LBN_DBLCLK
				&& Platform::Send_Message(reinterpret_cast<void *>(lParam), 0x18B, 0, 0) > 0) { // LB_GETCOUNT
				self->Result = 0x40F;
			}
		} else if (id == 0x686) {
			self->Result = 2; // any notification
		}
		return 0;
	}
	if (message == 0x497) {
		SetListColumns(dialog, 0x525);
	}
	return 0;
}

// gamemd 0x5588E0 LoadOptionsClass::SaveDialogCommand(HWND, int, HWND, unsigned) (?)
void LoadOptionsClass::SaveDialogCommand(void * dialog, int id, void * control, unsigned notification)
{
	LoadOptionsClass * const self = OptionsOf(dialog);
	if constexpr (Fixes::Enabled) {
		// FIX SaveDialogNullOptions: the executable reads and stores
		// through the window's value unchecked; this does nothing without
		// one (also for the save dialog's 0x4DA).
		if (self == nullptr) {
			return;
		}
	}
	if (id == 0x527) {
		if (notification != 1) { // LBN_SELCHANGE
			return;
		}
		if (Platform::Send_Message(control, 0x18B, 0, 0) <= 0) { // LB_GETCOUNT
			return;
		}
		std::intptr_t const selected = Platform::Send_Message(control, 0x188, 0, 0); // LB_GETCURSEL
		if (selected == -1) {
			return;
		}
		auto const * const entry = reinterpret_cast<FileEntryClass const *>(
			Platform::Send_Message(control, 0x199, static_cast<std::uintptr_t>(selected), 0)); // LB_GETITEMDATA
		std::intptr_t text = 0;
		bool valid;
		if constexpr (Fixes::Enabled) {
			// FIX SaveDialogNullEntry: the executable reads an item without
			// an entry through null; this counts it as not valid.
			valid = entry != nullptr && entry->IsValid && !entry->IsWrongVersion;
		} else {
			valid = entry->IsValid && !entry->IsWrongVersion; // +0x1B4, +0x1B5
		}
		if (valid) {
			text = reinterpret_cast<std::intptr_t>(entry->Name); // +0x000
		} else {
			text = reinterpret_cast<std::intptr_t>(self->Description); // +0x0C
		}
		if (text != 0) {
			Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x526), 0x4B2, 0, text); // 0x7E14A8, 0x7E14A4
		}
		Platform::Set_Focus(Platform::Get_Dialog_Item(dialog, 0x526)); // 0x7E13CC
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x526), 0xB1, 0, -1); // EM_SETSEL
	} else if (id == 0x686) {
		if (notification == 0) {
			self->Result = 2;
		}
	} else if (id == 0x6C7) {
		if (notification == 0) {
			self->Result = 1;
		}
	}
}

// gamemd 0x558B90 LoadOptionsClass::SaveDialogProc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK LoadOptionsClass::SaveDialogProc(void * dialog, unsigned message, std::uintptr_t wParam,
	std::intptr_t lParam)
{
	std::intptr_t answer = 0;
	if (CommonMessage(dialog, message, wParam, lParam, answer)) {
		return answer;
	}
	if (message == 0x111) { // WM_COMMAND
		SaveDialogCommand(dialog, static_cast<int>(wParam & 0xFFFF), reinterpret_cast<void *>(lParam),
			static_cast<unsigned>(wParam >> 16)); // 0x5588E0
		return 0;
	}
	if (message == 0x497) {
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x526), 0xC5, 0x4F, 0); // EM_LIMITTEXT
		SetListColumns(dialog, 0x527);
	} else if (message == 0x4DA) {
		LoadOptionsClass * const self = OptionsOf(dialog);
		if (!Fixes::Enabled || self != nullptr) { // FIX SaveDialogNullOptions
			self->Result = 1;
		}
	}
	return 0;
}

// gamemd 0x558CB0 LoadOptionsClass::DeleteDialogProc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK LoadOptionsClass::DeleteDialogProc(void * dialog, unsigned message, std::uintptr_t wParam,
	std::intptr_t lParam)
{
	std::intptr_t answer = 0;
	if (CommonMessage(dialog, message, wParam, lParam, answer)) {
		return answer;
	}
	if (message == 0x111) { // WM_COMMAND
		unsigned const id = static_cast<unsigned>(wParam) & 0xFFFF;
		unsigned const notification = static_cast<unsigned>(wParam) >> 16;
		LoadOptionsClass * const self = OptionsOf(dialog);
		if constexpr (Fixes::Enabled) {
			// FIX DeleteDialogNullOptions: the executable stores through
			// the window's value unchecked; this stores nothing without one.
			if (self == nullptr) {
				return 0;
			}
		}
		if (notification == 0) {
			if (id == 0x686) {
				self->Result = 2;
			} else if (id == 0x6C8) {
				self->Result = 1;
			}
		}
		return 0;
	}
	if (message == 0x497) {
		SetListColumns(dialog, 0x528);
	}
	return 0;
}

namespace {

char const * const LoadDlgFile = "D:\\ra2mdpost\\LoadDlg.CPP"; // 0x829F5C

// StringTable::LoadString of `label` with this file and `line` (the label
// in ECX, no extra data).
WideChar const * Text(char const * label, int line)
{
	return StringTable::LoadString(label, nullptr, LoadDlgFile, line); // 0x734E60
}

// A message box with the caption " " (0x82083C) on the stack, as each
// caller makes it (0x5D3490).
int Ask(WideChar const * message, WideChar const * button1, WideChar const * button2 = nullptr)
{
	WWMessageBox box(u" ");
	return box.Process(message, button1, button2, nullptr, false);
}

// A box of one button: the button's text looked up first, then the
// message's, as the original pushes them (both with `line`).
int Tell(char const * message, char const * button, int line)
{
	WideChar const * const one = Text(button, line);
	return Ask(Text(message, line), one);
}

// A box of TXT_YES and TXT_NO: TXT_NO looked up first, then TXT_YES (the
// message, when it is a label, last).
int Confirm(WideChar const * message, int line)
{
	WideChar const * const no = Text("TXT_NO", line);   // 0x829F1C
	WideChar const * const yes = Text("TXT_YES", line); // 0x829F14
	return Ask(message, yes, no);
}

// swprintf (0x7CA564) into a buffer of `capacity` characters.
void WideFormat(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
}

// wcslen (0x7CA405).
int WideLength(WideChar const * text)
{
	int length = 0;
	while (text[length] != 0) {
		++length;
	}
	return length;
}

// A new entry as operator new (0x7C8E17) and the constructor in line make
// it (0x1BC bytes): FileEntryClass's own initial values.
FileEntryClass * NewEntry()
{
	return new FileEntryClass;
}

} // namespace

// The list's sort: the entries' last write times compared
// (CompareFileTime, 0x7E1100) and the answer negated, so the newest come
// first.
// gamemd 0x559D30 LoadOptionsClass::NewestFirst(void const *, void const *) (?)
int LoadOptionsClass::NewestFirst(void const * left, void const * right)
{
	FileEntryClass const * const a = *static_cast<FileEntryClass * const *>(left);
	FileEntryClass const * const b = *static_cast<FileEntryClass * const *>(right);
	return -Platform::Compare_File_Time(a->LastWriteTime, b->LastWriteTime); // +0x1AC
}

namespace {

// The column texts of the list's rows: kind 1 and `text` in the cell's
// label (WideWstring::Set 0x7B7600), sent as message 0x4A8 for `column`
// of row `row` (wParam row << 16 | column).
void SetCell(void * list, NetShare::ListCell & cell, int row, int column, WideChar const * text)
{
	cell.Kind = 1;
	cell.Label.Set(text);
	Platform::Send_Message(list, 0x4A8, (static_cast<std::uintptr_t>(row) & 0xFFFF) << 16 | static_cast<unsigned>(column),
		reinterpret_cast<std::intptr_t>(&cell));
}

// A date or time text (narrow, at most 0x80 bytes) widened
// (MultiByteToWideChar 0x7E11C4, CP_ACP, -1) into `wide`, the character
// after the count and the buffer's last one cleared as the original does.
void Widen(char const * narrow, WideChar (&wide)[0x80])
{
	int const count = Platform::Multi_Byte_To_Wide(narrow, -1, wide, 0x80);
	wide[0x7F] = 0;
	if (count < 0x80) {
		wide[count] = 0;
	}
}

} // namespace

// gamemd 0x559C20 LoadOptionsClass::HasLoadableFile() (?)
bool LoadOptionsClass::HasLoadableFile()
{
	FileEntryClass entry;
	entry.LastWriteTime[0] = 0; // the stack entry's two words cleared
	entry.LastWriteTime[1] = 0;
	bool found = false;
	char pattern[0x40];
	std::snprintf(pattern, sizeof pattern, "*.%3s", Extension); // 0x829F7C; 0x7C8EF4; +0x08
	Platform::FindData data;
	void * const search = Platform::Find_First(pattern, &data); // 0x7E1208
	if (search != Platform::Find_Invalid()) {
		do {
			if ((data.Attributes & 0x116) != 0) {
				continue;
			}
			if (Platform_Stricmp(data.FileName, "SAVEGAME.NET") == 0) { // 0x7C8D20, 0x820DAC
				continue;
			}
			// The found data in the layout GetFileEntry reads (the
			// executable hands it the WIN32_FIND_DATAA itself).
			FindFileData copy;
			copy.FileAttributes = data.Attributes;
			std::memcpy(copy.CreationTime, data.CreationTime, sizeof copy.CreationTime);
			std::memcpy(copy.LastAccessTime, data.LastAccessTime, sizeof copy.LastAccessTime);
			std::memcpy(copy.LastWriteTime, data.LastWriteTime, sizeof copy.LastWriteTime);
			copy.FileSizeHigh = data.FileSizeHigh;
			copy.FileSizeLow = data.FileSizeLow;
			std::memcpy(copy.FileName, data.FileName, sizeof copy.FileName);
			std::memcpy(copy.AlternateFileName, data.AlternateFileName, sizeof copy.AlternateFileName);
			if (GetFileEntry(entry, &copy) && !entry.IsWrongVersion) { // slot 4 (+0x10); +0x1B5
				found = true;
				break;
			}
		} while (Platform::Find_Next(search, &data) != 0); // 0x7E120C
	}
	Platform::Find_Close(search); // 0x7E1300, also for INVALID_HANDLE_VALUE
	return found;
}

// gamemd 0x5596A0 LoadOptionsClass::FillList(HWND) (?)
void LoadOptionsClass::FillList(void * list)
{
	alignas(NetShare::ListCell) unsigned char storage[sizeof(NetShare::ListCell)];
	NetShare::ListCell & cell = *OwnerDraw::Construct_List_Cell(storage); // 0x600630
	ClearEntries(); // inline

	if (Mode == 2) {
		// The new save's entry first.
		FileEntryClass * const entry = NewEntry();
		WideFormat(entry->Name, 0x80, Text("TXT_EMPTY_SLOT", 0x306)); // the text is the format (quirk kept)
		if (HouseClass::CurrentPlayer != nullptr) { // 0xA83D4C
			entry->TechLevel = ScenarioClass::Instance->TechLevel;                      // +0x1254
			entry->HouseIndex = ScenarioClass::Instance->HumanPlayerHouseTypeIndex;     // +0x1C74
			entry->CampaignIndex = ScenarioClass::Instance->CampaignIndex;              // +0x34CC
			WideCopy(entry->HouseName, HouseClass::CurrentPlayer->Type->UIName);        // +0x34, +0x60; 0x7CA489
		} else {
			entry->TechLevel = 0;
			entry->HouseIndex = SessionClass::Instance.idxSide; // 0xA8B3AC
			entry->CampaignIndex = -1;
			WideFormat(entry->HouseName, 0x40, u"%s", CharToWideRing(SessionClass::Instance.Handle)); // 0x8240B4; 0xA8B380, 0x735120
		}
		Platform::SystemTime now;
		Platform::Get_System_Time(&now);                                  // 0x7E10D4
		Platform::System_Time_To_File_Time(&now, entry->LastWriteTime);   // 0x7E10FC
		entry->IsValid = false;
		entry->GameMode = SessionClass::Instance.GameMode; // 0xA8B238
		// Not taken (a full vector that cannot grow): left allocated.
		FileEntries.AddItem(entry);
	}

	// The files *.Extension.
	char pattern[0x80];
	std::snprintf(pattern, sizeof pattern, "*.%3s", Extension); // 0x829F7C; 0x7C8EF4
	Platform::FindData found;
	void * const search = Platform::Find_First(pattern, &found); // 0x7E1208
	if (search != Platform::Find_Invalid()) {
		FileEntryClass * entry = nullptr;
		do {
			// Not hidden, system, a directory or temporary.
			if ((found.Attributes & 0x116) == 0) {
				if (entry == nullptr) {
					entry = NewEntry();
				}
				// The found data in the layout GetFileEntry reads (the
				// executable hands it the WIN32_FIND_DATAA itself).
				FindFileData data;
				data.FileAttributes = found.Attributes;
				data.CreationTime[0] = found.CreationTime[0];
				data.CreationTime[1] = found.CreationTime[1];
				data.LastAccessTime[0] = found.LastAccessTime[0];
				data.LastAccessTime[1] = found.LastAccessTime[1];
				data.LastWriteTime[0] = found.LastWriteTime[0];
				data.LastWriteTime[1] = found.LastWriteTime[1];
				data.FileSizeHigh = found.FileSizeHigh;
				data.FileSizeLow = found.FileSizeLow;
				std::memcpy(data.FileName, found.FileName, sizeof data.FileName);
				std::memcpy(data.AlternateFileName, found.AlternateFileName, sizeof data.AlternateFileName);
				if (GetFileEntry(*entry, &data)) { // slot 4
					FileEntries.AddItem(entry); // not taken: left allocated
					entry = nullptr;
				}
			}
		} while (Platform::Find_Next(search, &found) != 0); // 0x7E120C
		delete entry; // the last one unused
		Platform::Find_Close(search); // 0x7E1300
	}

	if (FileEntries.Count > 0) {
		CRT_qsort(FileEntries.Items, static_cast<std::size_t>(FileEntries.Count), sizeof(FileEntryClass *),
			&LoadOptionsClass::NewestFirst); // 0x7C8B48; 0x559D30; 4 bytes a pointer in the executable
		Platform::Send_Message(list, 0x184, 0, 0); // LB_RESETCONTENT
		for (int index = 0; index < FileEntries.Count; ++index) {
			FileEntryClass * const entry = FileEntries.Items[index];
			if (entry->IsWrongVersion) { // +0x1B5
				continue;
			}
			int const row = static_cast<int>(
				Platform::Send_Message(list, 0x4CD, 0, reinterpret_cast<std::intptr_t>(entry))); // add a row
			if (entry->GameMode != 0) { // +0x1B8
				SetCell(list, cell, row, 0xC8, u"*"); // 0x829F78
			}
			if (entry->LastWriteTime[1] != 0xFFFFFFFFu && entry->LastWriteTime[0] != 0xFFFFFFFFu) { // +0x1B0, +0x1AC
				unsigned local[2];
				Platform::File_Time_To_Local_File_Time(entry->LastWriteTime, local); // 0x7E10F8
				Platform::SystemTime time;
				Platform::File_Time_To_System_Time(local, &time); // 0x7E10F4
				char narrow[0x80];
				WideChar wide[0x80];
				Platform::Get_Date_Format(0x400, 1, &time, narrow, 0x80); // 0x7E10F0, DATE_SHORTDATE
				Widen(narrow, wide);
				SetCell(list, cell, row, 0xFF, wide);
				Platform::Get_Time_Format(0x400, 0, &time, narrow, 0x80); // 0x7E10EC
				Widen(narrow, wide);
				SetCell(list, cell, row, 0x13B, wide);
			}
			Platform::Send_Message(list, 0x19A, static_cast<std::uintptr_t>(row), reinterpret_cast<std::intptr_t>(entry)); // LB_SETITEMDATA
		}
		if (Mode == 1) {
			// The first valid entry of this version, by its index among all
			// the entries (rows skip the other versions: quirk kept).
			for (int index = 0; index < FileEntries.Count; ++index) {
				FileEntryClass const * const entry = FileEntries.Items[index];
				if (entry->IsValid && !entry->IsWrongVersion) { // +0x1B4, +0x1B5
					Platform::Send_Message(list, 0x186, static_cast<std::uintptr_t>(index), 0); // LB_SETCURSEL
					Platform::Send_Message(list, 0x197, static_cast<std::uintptr_t>(index), 0); // LB_SETTOPINDEX
					break;
				}
			}
		} else if (Mode > 1 && Mode < 4) {
			Platform::Send_Message(list, 0x186, 0, 0);
			Platform::Send_Message(list, 0x197, 0, 0);
		}
	}
	cell.Text.~WideWstring();  // 0x7B6760
	cell.Label.~WideWstring();
}

// gamemd 0x558DD0 LoadOptionsClass::Process() (?)
bool LoadOptionsClass::Process()
{
	void * dialog = nullptr;
	void * list = nullptr;
	void * action = nullptr;
	bool showVersion = true;
	if (Mode == 1) {
		dialog = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xB7)), &LoadDialogProc, 0); // 0x622650
		list = Platform::Get_Dialog_Item(dialog, 0x525);   // 0x7E14A8
		action = Platform::Get_Dialog_Item(dialog, 0x40F);
		void * const title = Platform::Get_Dialog_Item(dialog, 0x694);
		Platform::Send_Message(title, 0x4B2, 0, reinterpret_cast<std::intptr_t>(GetUIString_Load())); // slot 5; 0x7E14A4
		showVersion = SessionClass::Instance.IsInGameFrameActive(); // 0x69BBE0
	} else if (Mode == 2) {
		if (Game::Free_Disk_Space() < SpaceRequirement) { // 0x48DD50; +0x10
			Tell("TXT_DISKFULL", "TXT_OK", 0x1B0); // 0x829F4C, 0x825FB0
			return false;
		}
		dialog = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0x2B4)), &SaveDialogProc, 0);
		list = Platform::Get_Dialog_Item(dialog, 0x527);
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x526), 0x4B2, 0, reinterpret_cast<std::intptr_t>(Description)); // +0x0C
		action = Platform::Get_Dialog_Item(dialog, 0x6C7);
		void * const title = Platform::Get_Dialog_Item(dialog, 0x694);
		Platform::Send_Message(title, 0x4B2, 0, reinterpret_cast<std::intptr_t>(GetUIString_Save())); // slot 6
		showVersion = SessionClass::Instance.IsInGameFrameActive();
	} else if (Mode == 3) {
		dialog = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0x2B5)), &DeleteDialogProc, 0);
		list = Platform::Get_Dialog_Item(dialog, 0x528);
		action = Platform::Get_Dialog_Item(dialog, 0x6C8);
		void * const title = Platform::Get_Dialog_Item(dialog, 0x694);
		Platform::Send_Message(title, 0x4B2, 0, reinterpret_cast<std::intptr_t>(GetUIString_Delete())); // slot 7
		showVersion = SessionClass::Instance.IsInGameFrameActive();
	}
	if (!showVersion) {
		Platform::Show_Window(Platform::Get_Dialog_Item(dialog, 0x40C), 0); // 0x7E1498, SW_HIDE
	}
	Result = -1; // +0x18
	if (dialog == nullptr) {
		return Result == 0x40F;
	}
	Platform::Set_Window_Long(dialog, 8, reinterpret_cast<std::intptr_t>(this)); // 0x7E1470, DWL_USER
	if (list != nullptr) {
		FillList(list);
		Platform::Enable_Window(action, Platform::Send_Message(list, 0x18B, 0, 0) > 0 ? 1 : 0); // LB_GETCOUNT; 0x7E14A0
	}
	UI::FocusOnWindow(dialog); // 0x622800

	do {
		while (Result == -1) {
			if (UI::Updated()) { // 0x623120
				Result = 2;
			}
			if (Callback != nullptr) { // +0x14
				Callback();
			}
			if (!Game::IsActive) { // 0xA8E9A0
				Refresh_Dialog_Frame(false); // 0x532100
			}
		}
		if (Result != 1 && Result != 0x40F && Result != 0x6C7 && Result != 0x6C8) {
			break;
		}
		std::intptr_t const selected = Platform::Send_Message(list, 0x188, 0, 0); // LB_GETCURSEL
		if (selected == -1) {
			Result = -1;
			continue;
		}
		FileEntryClass * const entry = reinterpret_cast<FileEntryClass *>(
			Platform::Send_Message(list, 0x199, static_cast<std::uintptr_t>(selected), 0)); // LB_GETITEMDATA
		if (Mode == 1) {
			// Load. An entry of another version ends the dialog as it is
			// (quirk kept: such entries have no row).
			if (entry->IsWrongVersion) { // +0x1B5
				continue;
			}
			int const disc = CDDriveManagerClass::GetCurrentCDNumber(0x3C); // 0x4790A0
			int const wanted = entry->CampaignIndex == -1 ? -1 : CampaignClass::ArrayItems[entry->CampaignIndex]->idxCD; // +0x1A8; 0xA83CFC, +0x98
			CDDriveManagerClass::SetRequiredCD(wanted); // 0x4790B0
			CD cd; // a stack object of vtable 0x7E4C30
			if (!cd.ForceAvailable(Game::RequiredCD)) { // 0x81C1D0; slot 0
				CDDriveManagerClass::SetRequiredCD(disc);
				Result = -1;
				continue;
			}
			Platform::Show_Window(dialog, 0);
			bool const mouse = !Fixes::Enabled || WWMouseClass::Instance != nullptr;
			if (mouse) {
				// FIX LoadProcessMouseNull: the executable hides and shows
				// the cursor through WWMouseClass::Instance unchecked; this
				// leaves the cursor alone without a mouse.
				WWMouseClass::Instance->HideCursor(); // 0x887640; slot 3
			}
			if (LoadMission(entry->Filename)) { // slot 1; +0x100
				continue;
			}
			if (mouse) {
				WWMouseClass::Instance->ShowCursor(); // slot 4
			}
			Platform::Show_Window(dialog, 5); // SW_SHOW
			Tell("TXT_ERROR_LOADING_GAME", "TXT_OK", 0x226); // 0x829EA4
			Platform::Show_Window(dialog, 0);
			Result = -1;
		} else if (Mode == 2) {
			// Save.
			void * hidden = nullptr;
			void * const files = Platform::Get_Dialog_Item(dialog, 0x527);
			if (files != nullptr) {
				hidden = reinterpret_cast<void *>(Platform::Send_Message(files, 0x4EF, 0, 0));
				if (hidden != nullptr) {
					OwnerDraw::SetWindowSkipDraw(hidden, true); // 0x606740
				}
			}
			WideChar description[0x100];
			Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x526), 0x4B3, 0x50,
				reinterpret_cast<std::intptr_t>(description)); // its text, 0x50 characters
			wcstrim(description); // 0x727D60
			if (WideLength(description) == 0) {
				// Quirk kept: the list is left skipping its drawing.
				Tell("TXT_MUSTENTER_DESCRIPTION", "TXT_OK", 0x23E); // 0x829EF8
				Platform::Set_Focus(Platform::Get_Dialog_Item(dialog, 0x526)); // 0x7E13CC
				Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x526), 0xB1,
					static_cast<std::uintptr_t>(-1), -1); // EM_SETSEL
				Result = -1;
				continue;
			}
			char made[0x100];
			char const * name = nullptr;
			if (entry != nullptr && entry->IsValid) { // +0x1B4
				name = entry->Filename;
			} else {
				// A new name SAVEnnnn.Extension (the CRT's rand) no file has.
				CCFileClass file; // 0x473A80
				do {
					char const * const extension = Extension;
					int const draw = CRT_rand(); // 0x7CB4AA
					std::snprintf(made, sizeof made, "SAVE%04lX.%3s", static_cast<unsigned long>(draw), extension); // 0x829EE8
					file.SetFileName(made); // 0x473FC0
				} while (file.Exists(false)); // 0x473C50
				name = made;
			}
			bool exists = false;
			{
				RawFileClass raw(name); // 0x65CA80
				exists = raw.Exists(false); // slot 5
			}
			bool refused = false;
			if (exists) {
				WideChar const * const no = Text("TXT_NO", 0x252);
				WideChar const * const yes = Text("TXT_YES", 0x252);
				refused = Ask(Text("TXT_CONFIRM_SAVE", 0x252), yes, no) != 0; // 0x829ED4
			}
			if (refused) {
				Result = -1;
			} else {
				Platform::Show_Window(dialog, 0);
				bool const saved = SaveMission(name, description); // slot 2
				Platform::Show_Window(dialog, 5);
				if (!saved) {
					Tell("TXT_ERROR_SAVING_GAME", "TXT_OK", 0x261); // 0x829EBC
					Result = -1;
				} else {
					OwnerDraw::DisableOpenAnimation(dialog); // 0x6083E0
					WideChar const * const saved = GetUIString_GameSaved(); // slot 8, asked before TXT_OK
					Ask(saved, Text("TXT_OK", 0x269));
					OwnerDraw::EnableOpenAnimation(dialog); // 0x608380
					Platform::Show_Window(dialog, 0);
					if (Description != nullptr) {
						WideCopy(description, Description); // 0x7CA489, into the local buffer (unused after)
					}
				}
			}
			if (hidden != nullptr) {
				OwnerDraw::SetWindowSkipDraw(hidden, false);
			}
		} else if (Mode == 3) {
			// Delete: asked with the entry's name (its Name at +0).
			WideChar question[0x100];
			WideFormat(question, 0x100, u"%s\n\n%s", Text("TXT_DELETE_FILE_QUERY", 0x27B), entry->Name); // 0x829F24
			void * hidden = nullptr;
			void * const files = Platform::Get_Dialog_Item(dialog, 0x528);
			if (files != nullptr) {
				hidden = reinterpret_cast<void *>(Platform::Send_Message(files, 0x4EF, 0, 0));
				if (hidden != nullptr) {
					OwnerDraw::SetWindowSkipDraw(hidden, true);
				}
			}
			if (Confirm(question, 0x286) == 0) {
				DeleteMission(entry->Filename); // slot 3
				Platform::Send_Message(list, 0x182, static_cast<std::uintptr_t>(selected), 0); // LB_DELETESTRING
				Platform::Send_Message(list, 0x186, 0, 0);                                  // LB_SETCURSEL
				if (Platform::Send_Message(list, 0x18B, 0, 0) > 0) { // rows left: the dialog stays
					Result = -1;
				}
			} else {
				Result = -1;
			}
			if (hidden != nullptr) {
				OwnerDraw::SetWindowSkipDraw(hidden, false);
			}
		}
	} while (Result == -1);

	ClearEntries(); // inline
	UI::EndDialog(dialog); // 0x622720
	return Result == 0x40F;
}

// gamemd 0x558860 LoadOptionsClass::LoadDialogCommand(HWND, int, HWND, unsigned) (?)
void LoadOptionsClass::LoadDialogCommand(void * dialog, int id, void * control, unsigned notification)
{
	LoadOptionsClass * const self = OptionsOf(dialog); // GetWindowLongA 0x7E1474
	if constexpr (Fixes::Enabled) {
		// FIX LoadCommandNullOptions: the executable stores through the
		// window's value unchecked; this stores nothing without one.
		if (self == nullptr) {
			return;
		}
	}
	if (id == 0x40F) {
		if (notification == 0) {
			self->Result = 0x40F; // +0x18
		}
	} else if (id == 0x525) {
		if (notification == 2 && Platform::Send_Message(control, 0x18B, 0, 0) > 0) { // LBN_DBLCLK; LB_GETCOUNT
			self->Result = 0x40F;
		}
	} else if (id == 0x686) {
		self->Result = 2; // any notification
	}
}

// gamemd 0x5589F0 LoadOptionsClass::DeleteDialogCommand(HWND, int, HWND, unsigned) (?)
void LoadOptionsClass::DeleteDialogCommand(void * dialog, int id, void * control, unsigned notification)
{
	(void)control;
	LoadOptionsClass * const self = OptionsOf(dialog);
	if constexpr (Fixes::Enabled) {
		// FIX DeleteCommandNullOptions: the executable stores through the
		// window's value unchecked; this stores nothing without one.
		if (self == nullptr) {
			return;
		}
	}
	if (id == 0x686) {
		if (notification == 0) {
			self->Result = 2;
		}
	} else if (id == 0x6C8 && notification == 0) {
		self->Result = 1;
	}
}

// gamemd 0x5595F0 LoadOptionsClass::MakeNewName(char *) (?)
void LoadOptionsClass::MakeNewName(char * name)
{
	CCFileClass file; // 0x473A80
	do {
		char const * const extension = Extension; // +0x08
		int const draw = CRT_rand();                // 0x7CB4AA
		std::sprintf(name, "SAVE%04lX.%3s", static_cast<unsigned long>(draw), extension); // 0x829EE8; 0x7C8EF4, unbounded
		file.CCFileClass::SetFileName(name); // 0x473FC0, a direct call
	} while (file.CCFileClass::Exists(false)); // 0x473C50
	// The file's destructors (0x43AE50 on its buffer, 0x431B80) run here.
}
