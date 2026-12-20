#include "platform/systemcall.h"
#include "game/init.h"

#include "audio/audiocontroller.h"
#include "bitfont/bitfont.h"
#include "cddrive/cddrivemanagerclass.h"
#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "drawing/textprint.h"
#include "drawing/videomodeset.h"
#include "file/ccfileclass.h"
#include "file/cdfileclass.h"
#include "file/rawfileclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "library/liverules.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "mix/mixfileclass.h"
#include "movie/vqaclass.h"
#include "pending/seams_media.h"
#include "platform/cpu.h"
#include "platform/crashprobe.h"
#include "platform/ddraw.h"
#include "platform/findfile.h"
#include "platform/sleep.h"
#include "platform/systeminfo.h"
#include "platform/time.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/vectorclass.h"
#include "session/sessionclass.h"
#include "shell/gamewindow.h"
#include "text/stricmp.h"
#include "text/stringtable.h"
#include "theme/themeclass.h"
#include "ui/ui.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace Game {

unsigned long long LegalScreenEnds = 0; // 0xA8F788
int MachineRating = -1; // 0x825C8C
char CPUText[0x80] = {};     // 0xA8F314
char ProfileText[0x8C] = {}; // 0xA8F394
char VRAMText[0x80] = {};    // 0xA8F420
char RAMText[0x80] = {};     // 0xA8F4A0
char BlitText[0x80] = {};    // 0xA8F520

} // namespace Game

namespace {

char const InitFile[] = "D:\\ra2mdpost\\Init.CPP"; // 0x825FB8

// A new rules INI read from `file` (no digest, no comments). The 0x58-byte
// object is made in line (INIClass's constructor, Digested cleared, the
// CCINIClass vtable 0x7E1AF4); the executable reads through it even when
// the allocation failed (FIX RulesINIAllocNull, named in
// Read_Rules_Files: then nothing is read and the list takes the null
// pointer).
CCINIClass * Read_Rules_INI(char const * name)
{
	CCFileClass file(name); // 0x4739F0
	CCINIClass * const ini = new (std::nothrow) CCINIClass(); // 0x7C8E17; 0x535AA0
	if constexpr (Fixes::Enabled) {
		// FIX RulesINIAllocNull (named in Read_Rules_Files): no read
		// through a null object.
		if (ini == nullptr) {
			return ini;
		}
	}
	ini->ReadCCFile(&file, false, false); // 0x4741F0
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 [#include] (0.1): the files the rules file lists,
		// merged in after it.
		Library::Gamma1::Read_Includes(ini);
		// LIBRARY LiveRules (YR OS's own): the file this object was read
		// from, read again on a change.
		Library::LiveRules::Note_Rules_File(ini, name);
	}
	return ini;
} // ~CCFileClass in line (0x43AE50, 0x431B80)

// The rules list's insertion at the front (inlined: the items moved up one,
// memmove 0x7CA090, growing by the increment when full; nothing when it
// may not grow).
void Put_First(DynamicVectorClass<CCINIClass *> & list, CCINIClass * ini)
{
	list.InsertAfter(ini, -1);
}

// Whether `name` (an existing CCFileClass) is there (slot 5, +0x14, with
// false); the file object is made and destroyed in line.
bool File_Exists(char const * name)
{
	CCFileClass file(name); // 0x4739F0
	return file.Exists(false);
}

// A new archive `name` with the public key; null when it cannot be
// allocated (0x28 bytes, 0x7C8E17).
MixFileClass * Open_Mix(char const * name)
{
	return new (std::nothrow) MixFileClass(name, &MixFileClass::ArchiveKey); // 0x5B3C20; 0x886980
}

// Each further match of the CD search (CDFileClass::FindNext into `name`)
// opened and appended to `list` (DynamicVectorClass::AddItem in line;
// nothing when the vector is full and may not grow: the archive stays
// open, in MIXes, and is lost to the list). A match that cannot be
// allocated is skipped. The search is closed at the end.
void Open_Further_Matches(char * name, DynamicVectorClass<MixFileClass *> & list)
{
	while (CDFileClass::FindNext(name)) { // 0x47B0C0
		Report_Video_Check(" %s", name); // 0x4A4AC0; 0x826688
		MixFileClass * const mix = Open_Mix(name);
		if (mix != nullptr) {
			list.AddItem(mix);
		}
	}
	CDFileClass::FindClose(); // 0x47B130
}

} // namespace

// gamemd 0x52CD70 Game::Read_Rules_Files() (?)
bool Game::Read_Rules_Files()
{
	// FIX RulesINIAllocNull: the executable reads each rules file through
	// its new INI object even when the allocation failed (a write through
	// null); this reads nothing then and lists the null pointer (in
	// Read_Rules_INI).
	// The list of rules files (0x538B30 with no storage, the
	// DynamicVectorClass vtable 0x7EB82C, growth 10).
	DynamicVectorClass<CCINIClass *> files(0, nullptr);
	bool haveRulesMD = false;

	Platform::FindData found;
	void * const search = Platform::Find_First("RULEMD*.INI", &found); // 0x7E1208; 0x82626C
	if (search != Platform::Find_Invalid()) {
		do {
			if ((found.Attributes & 0x116) == 0) {
				char const * const name = found.AlternateFileName[0] != '\0' ? found.AlternateFileName : found.FileName;
				CCINIClass * const ini = Read_Rules_INI(name);
				if (Game_stricmp(name, "RULESMD.INI") == 0) { // 0x7C8D20; 0x826260
					haveRulesMD = true;
					Put_First(files, ini);
				} else {
					files.AddItem(ini);
				}
			}
		} while (Platform::Find_Next(search, &found) != 0); // 0x7E120C
		Platform::Find_Close(search); // 0x7E1300
	}
	if (!haveRulesMD) {
		Put_First(files, Read_Rules_INI("RULESMD.INI"));
	}

	if (files.Count <= 0) {
		return false; // the list's VectorClass::Clear (0x538610)
	}

	CCFileClass artFile("ARTMD.INI"); // 0x826254
	if (CCINIClass::INI_Art.ReadCCFile(&artFile, false, false) == 0) { // 0x887180
		// The log "Failed to load ARTMD.INI!\n" (0x826238) is compiled out.
		return false;
	}

	CCINIClass * chosen;
	if (files.Count == 1) {
		chosen = files.Items[0];
	} else {
		std::intptr_t const pick = Platform::Dialog_Box(Game::hInstance, 0x93, Game::hWnd, RulesChooserProc,
			reinterpret_cast<std::intptr_t>(&files)); // 0x7E13D4; 0xB732F0, 0xB73550
		// Quirk kept: only -1 counts as no answer; the index is not checked
		// against the list (the list box has as many rows).
		chosen = files.Items[pick == -1 ? 0 : pick];
	}
	CCINIClass::INI_Rules = chosen; // 0x887048
	RulesClass * const rules = RulesClass::Instance; // 0x8871E0
	rules->Read_Colors(chosen);                         // 0x66D3A0
	rules->Read_ColorAdd(CCINIClass::INI_Rules);        // 0x66D480
	rules->Read_Movies(&CCINIClass::INI_Art);           // 0x674550
	rules->Read_AudioVisual(CCINIClass::INI_Rules);     // 0x6691E0
	rules->Read_MultiplayerDialogSettings(CCINIClass::INI_Rules); // 0x671EA0

	// The session's options from the dialog settings' defaults. The four
	// switches Unsorted names separately (Crates, SWAllowed, BuildOffAlly,
	// MCVRedeploy) are the same bytes of SessionClass::Instance.Config in
	// the executable; both are written here.
	GameOptionsType & config = SessionClass::Instance.Config; // 0xA8B250
	config.Money = rules->Money;                       // 0xA8B25C <- +0x1484
	config.UnitCount = rules->UnitCount;               // 0xA8B270 <- +0x1494
	Unsorted::TechLevel = rules->TechLevel;            // 0x822CF4 <- +0x149C
	config.GameSpeed = rules->GameSpeed;               // 0xA8B268 <- +0x14A0
	config.AIDifficulty = rules->AIDifficulty;         // 0xA8B278 <- +0x14A4
	config.AIPlayers = rules->AIPlayers;               // 0xA8B274 <- +0x14A8
	config.BridgeDestruction = rules->BridgeDestruction; // 0xA8B260 <- +0x14AC
	config.Bases = rules->Bases;                       // 0xA8B258 <- +0x14AF
	config.Crates = rules->Crates;                     // 0xA8B261 <- +0x14B1
	config.CaptureTheFlag = rules->CaptureTheFlag;     // 0xA8B31E <- +0x14B2
	config.HarvesterTruce = rules->HarvesterTruce;     // 0xA8B31D <- +0x14B3
	config.MultiEngineer = rules->MultiEngineer;       // 0xA8B26C <- +0x14B4
	config.AlliesAllowed = rules->AlliesAllowed;       // 0xA8B31C <- +0x14B5
	config.ShortGame = rules->ShortGame;               // 0xA8B262 <- +0x14B6
	config.SWAllowed = rules->SuperWeaponsAllowed;     // 0xA8B263 <- +0x14B9
	config.BuildOffAlly = rules->BuildOffAlly;         // 0xA8B264 <- +0x14BA
	config.FogOfWar = rules->FogOfWar;                 // 0xA8B31F <- +0x14B7
	config.MCVRedeploy = rules->MCVRedeploys;          // 0xA8B320 <- +0x14B8
	Unsorted::Crates = config.Crates;
	Unsorted::SWAllowed = config.SWAllowed;
	Unsorted::BuildOffAlly = config.BuildOffAlly;
	Unsorted::MCVRedeploy = config.MCVRedeploy;

	CCFileClass langFile("LANGRULE.INI"); // 0x826228
	if (langFile.Exists(false)) { // 0x473C50
		CCINIClass lang; // in line: 0x535AA0, Digested cleared, vtable 0x7E1AF4
		if (lang.ReadCCFile(&langFile, true, false) > 1) { // 0x4741F0
			return false; // ~INIClass 0x5256F0; the list's storage freed
		}
		rules->Read_File(&lang); // 0x668BF0
	} // ~INIClass 0x5256F0

	// The files not chosen are deleted (slot 0 with 1).
	for (int i = 0; i < files.Count; ++i) {
		CCINIClass * const ini = files.Items[i];
		if (ini != CCINIClass::INI_Rules && ini != nullptr) {
			delete ini;
		}
	}

	CCFileClass aiFile("AIMD.INI"); // 0x82621C
	CCINIClass::INI_AI.ReadCCFile(&aiFile, true, false); // 0x887128; the answer dropped
	return true;
}

// The rules chooser's procedure.
// gamemd 0x52D430 Game::RulesChooserProc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK Game::RulesChooserProc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	switch (message) {
	case 0x110: { // WM_INITDIALOG
		UI::CenterWindow(dialog); // 0x777060
		void * const list = Platform::Get_Dialog_Item(dialog, 0x4A3); // 0x7E14A8
		auto const * const files = reinterpret_cast<DynamicVectorClass<CCINIClass *> const *>(lParam);
		for (int i = 0; i < files->Count; ++i) {
			char name[0x80];
			files->Items[i]->ReadString("General", "Name", "", name, sizeof name); // 0x528A10; 0x826278, 0x817854, 0x889F64
			Platform::Send_Message(list, 0x180, 0, reinterpret_cast<std::intptr_t>(name)); // LB_ADDSTRING
		}
		Platform::Send_Message(list, 0x186, 0, 0); // LB_SETCURSEL
		return 0;
	}
	case 0x111: { // WM_COMMAND
		unsigned const id = static_cast<unsigned>(wParam & 0xFFFF);
		if ((id == 2 || id == 0x4A4) && (wParam >> 16 & 0xFFFF) == 0) { // IDCANCEL or OK, BN_CLICKED
			void * const list = Platform::Get_Dialog_Item(dialog, 0x4A3);
			Platform::End_Modal_Dialog(dialog, Platform::Send_Message(list, 0x188, 0, 0)); // 0x7E13C8; LB_GETCURSEL
			Platform::Destroy_Window(dialog); // 0x7E13F4
		}
		return 0;
	}
	case 0x53: // WM_HELP
		UI::Help_Popup(reinterpret_cast<void const *>(lParam)); // 0x776880
		return 0;
	case 0x7B: // WM_CONTEXTMENU
		UI::Help_Context_Menu(reinterpret_cast<void *>(wParam)); // 0x7768A0
		return 0;
	case 0x216: // WM_MOVING
		return Game::OnWindowMoving(reinterpret_cast<LTRBStruct *>(lParam)) ? 1 : 0; // 0x776D80; & 0xFF
	default:
		return 0;
	}
}

// gamemd 0x52D5B0 Game::Three_Button_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK Game::Three_Button_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	(void)lParam;
	if (message == 0x111) { // WM_COMMAND
		if (wParam == 2) { // IDCANCEL
			Platform::End_Modal_Dialog(dialog, 0); // 0x7E13C8
		} else if (wParam == 0x53A) {
			Platform::End_Modal_Dialog(dialog, 1);
		} else if (wParam == 0x53B) {
			Platform::End_Modal_Dialog(dialog, 2);
		}
	}
	return 0;
}

// gamemd 0x52F610 Game::Reset_Movie_Options() (?)
void Game::Reset_Movie_Options()
{
	VQAClass::ClearOptions(); // 0x75A790
	VQAClass::SetOption(0);   // 0x75A7D0, a tail jump with ECX 0
}

// gamemd 0x530460 Game::Init_Secondary_Mixfiles() (?)
bool Game::Init_Secondary_Mixfiles()
{
	// The " NAME.MIX" log lines go to Report_Video_Check (0x4A4AC0), whose
	// output is compiled out; they are kept as calls.
	if (File_Exists("CONQMD.MIX")) { // 0x826838
		MixFileClass::CONQMD = Open_Mix("CONQMD.MIX"); // 0x884E38
	}
	Report_Video_Check(" CONQMD.MIX"); // 0x82682C
	if (MixFileClass::CONQMD == nullptr) {
		return false;
	}

	delete MixFileClass::GENERMD; // 0x884E18; slot 0 with 1
	MixFileClass::GENERMD = Open_Mix("GENERMD.MIX"); // 0x826820
	MixFileClass::Stub_5B43F0(0); // 0x5B43F0 (the archive in ECX; not read)
	delete MixFileClass::GENERIC; // 0x884E14
	MixFileClass::GENERIC = Open_Mix("GENERIC.MIX"); // 0x826814
	MixFileClass::Stub_5B43F0(0);
	delete MixFileClass::ISOGENMD; // 0x884E28
	MixFileClass::ISOGENMD = Open_Mix("ISOGENMD.MIX"); // 0x826804
	delete MixFileClass::ISOGEN; // 0x884E24
	MixFileClass::ISOGEN = Open_Mix("ISOGEN.MIX"); // 0x8267F8

	if (File_Exists("CONQUER.MIX")) { // 0x8267EC
		MixFileClass::CONQUER = Open_Mix("CONQUER.MIX"); // 0x884E3C
	}
	Report_Video_Check(" CONQUER.MIX"); // 0x8267DC
	if (MixFileClass::CONQUER == nullptr) {
		return false;
	}
	if (File_Exists("CAMEOMD.MIX")) { // 0x8267D0
		MixFileClass::CAMEOMD = Open_Mix("CAMEOMD.MIX"); // 0x884E40
	}
	Report_Video_Check(" CAMEOMD.MIX"); // 0x8267C0
	if (MixFileClass::CAMEOMD == nullptr) {
		return false;
	}
	if (File_Exists("CAMEO.MIX")) { // 0x8267B4
		MixFileClass::CAMEO = Open_Mix("CAMEO.MIX"); // 0x884E44
	}
	Report_Video_Check(" CAMEO.MIX"); // 0x8267A8
	if (MixFileClass::CAMEO == nullptr) {
		return false;
	}

	int const disc = CDDriveManagerClass::GetCurrentCDNumber(0x3C) + 1; // 0x4790A0
	// The executable's name buffer is 260 bytes.
	char name[260];
	if (Seam::Media_NoCD) { // 0x89E3A0
		std::strcpy(name, "MAPSMD*.MIX"); // 0x82679C
		if (CDFileClass::FindFirst(name)) { // 0x47AF70
			Report_Video_Check(" %s", name); // 0x826688
			MixFileClass::MAPSMD02D = Open_Mix(name); // 0x884E60
			Open_Further_Matches(name, MixFileClass::Maps); // 0x884DA8
		} else {
			std::strcpy(name, "MAPS*.MIX"); // 0x826790
			if (CDFileClass::FindFirst(name)) {
				Report_Video_Check(" %s", name);
				MixFileClass::MAPS02D = Open_Mix(name); // 0x884E64
				Open_Further_Matches(name, MixFileClass::Maps);
			}
		}
	} else {
		std::snprintf(name, sizeof name, "MAPSMD%02d.MIX", disc); // sprintf 0x7C8EF4; 0x81C2EC
		if (File_Exists(name)) {
			MixFileClass::MAPSMD02D = Open_Mix(name);
		}
		Report_Video_Check(" %s", name);
		std::snprintf(name, sizeof name, "MAPS%02d.MIX", disc); // 0x81C2C4
		if (File_Exists(name)) {
			MixFileClass::MAPS02D = Open_Mix(name);
		}
		Report_Video_Check(" %s", name);
	}
	if (MixFileClass::MAPSMD02D == nullptr) {
		return false;
	}

	if (File_Exists("MULTIMD.MIX")) { // 0x81C284
		MixFileClass::MULTIMD = Open_Mix("MULTIMD.MIX"); // 0x884DD8
	}
	Report_Video_Check(" MULTIMD.MIX"); // 0x826780
	if (MixFileClass::MULTIMD == nullptr) {
		return false;
	}

	// The theme archive (its log lines "     Initializing ThemesMD.MIX\n"
	// and "     Initializing Themes.MIX\n" compiled out); nothing when
	// neither exists.
	if (File_Exists("THEMEMD.MIX")) { // 0x81C24C
		Audio::ThemeMix = Open_Mix("THEMEMD.MIX"); // 0x87E738
	} else if (File_Exists("THEME.MIX")) { // 0x81C220
		Audio::ThemeMix = Open_Mix("THEME.MIX");
	}
	Report_Video_Check(" THEME.MIX"); // 0x826754
	ThemeClass::ScoresPresent = true; // 0xA8EC74
	ThemeClass::Instance.Scan(); // 0x7207F0; 0xA83D10

	if (Seam::Media_NoCD) {
		// The last of the six files that exists (RawFileClass::Exists, a
		// plain file) decides the pattern.
		std::strcpy(name, "MOVMD*.MIX"); // 0x826748
		struct Choice
		{
			char const * File;
			char const * Pattern;
		};
		static Choice const choices[] = {
			{"MOVIES01.MIX", "MOVIES*.MIX"},                    // 0x826738, 0x82672C
			{"MIXFILES\\MOVIES01.MIX", "MIXFILES\\MOVIES*.MIX"}, // 0x826714, 0x8266FC
			{"MOVMD01.MIX", "MOVMD*.MIX"},                      // 0x8266F0, 0x826748
			{"MIXFILES\\MOVMD01.MIX", "MIXFILES\\MOVMD*.MIX"},   // 0x8266D8, 0x8266C4
			{"MOVMD03.MIX", "MOVMD*.MIX"},                      // 0x8266B8
			{"MIXFILES\\MOVMD03.MIX", "MIXFILES\\MOVMD*.MIX"},   // 0x8266A0
		};
		for (Choice const & choice : choices) {
			bool exists;
			{
				RawFileClass file(choice.File); // 0x65CA80
				exists = file.Exists(false); // slot 5 (+0x14)
			} // 0x65CA00
			if (exists) {
				std::strcpy(name, choice.Pattern);
			}
		}
		if (!CDFileClass::FindFirst(name)) {
			// Quirk kept: without a match the pattern MOVIES*.MIX itself is
			// opened as an archive (it never exists, so MOVIES02D keeps only
			// the name) and the search, of which there is none, is asked
			// for more.
			std::strcpy(name, "MOVIES*.MIX"); // 0x82672C
		}
		Report_Video_Check(" %s", name);
		MixFileClass::MOVIES02D = Open_Mix(name); // 0x884E2C
		Open_Further_Matches(name, MixFileClass::Movies); // 0x884DE0
	} else {
		std::snprintf(name, sizeof name, "MOVMD%02d.MIX", disc); // 0x81C210
		if (File_Exists(name)) {
			MixFileClass::MOVIES02D = Open_Mix(name);
		} else {
			std::snprintf(name, sizeof name, "MOVIES%02d.MIX", disc); // 0x81C200
			if (File_Exists(name)) {
				MixFileClass::MOVIES02D = Open_Mix(name);
			}
		}
		Report_Video_Check(" %s", name);
	}
	return MixFileClass::MOVIES02D != nullptr;
}

// gamemd 0x5312A0 Game::Show_Legal_Screen() (?)
void Game::Show_Legal_Screen()
{
	CCFileClass paletteFile("GLSMD.PAL"); // 0x8268B0
	unsigned char * palette = nullptr;
	ConvertClass * convert = nullptr;
	SHPStruct * shape = nullptr;
	if (paletteFile.Exists(false)) { // 0x473C50
		palette = static_cast<unsigned char *>(paletteFile.ReadWholeFile()); // 0x4A3890
		paletteFile.Close(); // 0x473CE0
		// The 768 bytes are shifted even when the read gave nothing.
		bool shift = true;
		if constexpr (Fixes::Enabled) {
			// FIX LegalPaletteNull: the executable shifts the bytes through
			// the null block when the read gave nothing (a write through
			// null); this shifts nothing then.
			shift = palette != nullptr;
		}
		if (shift) {
			for (int i = 0; i < 0x100; ++i) {
				unsigned char * const colour = palette + i * 3;
				colour[0] = static_cast<unsigned char>(colour[0] << 2);
				colour[1] = static_cast<unsigned char>(colour[1] << 2);
				colour[2] = static_cast<unsigned char>(colour[2] << 2);
			}
		}
		if (palette != nullptr) {
			// 0x188 bytes (0x7C8E17); none made without memory.
			convert = new (std::nothrow) ConvertClass(*reinterpret_cast<BytePalette const *>(palette), FileSystem::TEMPERAT_PAL,
				DSurface::Primary, 1, false); // 0x48E740; 0x885780, 0x887308
			if (convert != nullptr) {
				shape = static_cast<SHPStruct *>(MixFileClass::Retrieve(
					Drawing::RenderWidth == 640 ? "GLSSMD.SHP" : "GLSLMD.SHP", false)); // 0x5B40B0; 0x8A00A4, 0x8268A4, 0x826898
			}
		}
	}

	LTRBStruct client = {};
	Platform::Get_Client_Rect(Game::hWnd, &client); // 0x7E14C4; 0xB73550
	int const width = client.Right - client.Left;
	int const height = client.Bottom - client.Top;
	RectangleStruct const bounds(0, 0, width, height);
	Point2D where = {};
	if (shape != nullptr) {
		where.X = (width - shape->Width) / 2;
		where.Y = (height - shape->Height) / 2;
		CC_Draw_Shape(DSurface::Hidden, convert, shape, 0, &where, &bounds, 0, nullptr, 0, 0, 1000, 0, nullptr, 0, 0,
			0); // 0x4AED70; 0x88730C
	}

	// The five lines (StringTable::LoadString; each printed as a format,
	// Fancy_Text_Print_Wide with the packed colours 0xFFFF and 0, style
	// 0x16), `where` receiving each print's answer.
	BitFont * const font = Drawing::GetFont(); // 0x4A60D0
	// The last line's height is read from the font even without one.
	int lineHeight;
	if constexpr (Fixes::Enabled) {
		// FIX LegalLineHeightNull: the executable reads +0x1C of the null
		// font for the last trademark line; this takes 0 then.
		lineHeight = font != nullptr ? font->LineHeight : 0;
	}
	Point2D at = {0, height - 40};
	WideChar const * text = StringTable::LoadString("TXT_COPYRIGHT", nullptr, InitFile, 0x1342); // 0x734E60; 0x826888
	if (font != nullptr) {
		at.X = width - font->GetTextWidth(text, 0) - 10; // 0x433ED0
	}
	Fancy_Text_Print_Wide(&where, text, DSurface::Hidden, &bounds, &at, 0xFFFFu, 0u, 0x16u); // 0x4A60E0
	text = StringTable::LoadString("GUI:WWBrand", nullptr, InitFile, 0x134D); // 0x82687C
	if (font != nullptr) {
		at.X = width - font->GetTextWidth(text, 0) - 10;
		at.Y = at.Y + 3 + font->LineHeight;
	}
	Fancy_Text_Print_Wide(&where, text, DSurface::Hidden, &bounds, &at, 0xFFFFu, 0u, 0x16u);
	text = StringTable::LoadString("GUI:LoadingEx", nullptr, InitFile, 0x1357); // 0x82686C
	at.X = 10;
	at.Y = 10;
	Fancy_Text_Print_Wide(&where, text, DSurface::Hidden, &bounds, &at, 0xFFFFu, 0u, 0x16u);
	text = StringTable::LoadString("GUI:TradeMarkTop", nullptr, InitFile, 0x135E); // 0x826858
	at.X = 10;
	at.Y = height - 40;
	Fancy_Text_Print_Wide(&where, text, DSurface::Hidden, &bounds, &at, 0xFFFFu, 0u, 0x16u);
	text = StringTable::LoadString("GUI:TradeMarkBottom", nullptr, InitFile, 0x1365); // 0x826844
	at.X = 10;
	if constexpr (!Fixes::Enabled) {
		lineHeight = font->LineHeight; // +0x1C
	}
	at.Y = at.Y + 3 + lineHeight;
	Fancy_Text_Print_Wide(&where, text, DSurface::Hidden, &bounds, &at, 0xFFFFu, 0u, 0x16u);

	if constexpr (Library::Points) {
		// LIBRARY Gamma1 loading screen (0.1): a line under GUI:LoadingEx
		// that the library is active, a test version.
		if (char16_t const * const notice = Library::Gamma1::Start_Notice()) {
			at.X = 10;
			at.Y = 10 + 3 + lineHeight;
			Fancy_Text_Print_Wide(&where, notice, DSurface::Hidden, &bounds, &at, 0xFFFFu, 0u, 0x16u);
		}
	}
	DisplayClass::UpdatePrimarySurface(true, DSurface::Hidden, nullptr); // 0x4F4780
	LegalScreenEnds = AudioGetTime() + 5000; // 0x4093B0

	::operator delete(palette); // 0x7C8B3D
	if (shape != nullptr) {
		// Quirk kept: the shape stays in Retrieve's cache (a node whose data
		// is freed here); nothing in the executable asks for these two names
		// again.
		shape->~SHPStruct(); // 0x69E500
		::operator delete(shape);
	}
	delete convert; // slot 0 with 1
} // ~CCFileClass in line

// gamemd 0x5355C0 Game::Intro_Theme_Index() (?)
int Game::Intro_Theme_Index()
{
	return ThemeClass::Instance.FindIndex("INTRO"); // 0xA83D10; 0x721210; 0x8263A8
}

// gamemd 0x5355D0 Game::Machine_Rating() (?)
int Game::Machine_Rating()
{
	if (MachineRating != -1) { // 0x825C8C
		return MachineRating;
	}
	ProfileText[0] = '\0';
	CPUText[0] = '\0';
	RAMText[0] = '\0';
	VRAMText[0] = '\0';
	BlitText[0] = '\0';

	int const kind = Processor_Kind(); // 0x4E6190
	int const speed = CPU::Speed();    // 0x5CAFC0
	int cpuRating;
	switch (kind) { // the jump table at 0x535A3C, by kind + 1
	case -1:
		cpuRating = 5;
		break;
	case 3:
	case 5:
		cpuRating = speed / 100 + 1;
		break;
	case 4:
	case 7:
		cpuRating = speed / 100 + 2;
		break;
	case 6:
		cpuRating = speed / 100 + 3;
		break;
	default:
		cpuRating = 1;
		break;
	}
	// "Profile: CPU:%d (%dMhz %s)\n" (0x827F5C) is compiled out.
	std::snprintf(CPUText, sizeof CPUText, "CPU: %d Mhz %s", speed, Processor_Name()); // 0x7C8EF4; 0x827F4C, 0x4E62B0

	unsigned const ram = (Platform::Total_Physical_Memory() + 0xA0000) >> 20; // GlobalMemoryStatus 0x7E10D8
	int ramRating = 2;
	if (ram >= 0x40) {
		ramRating = 5;
	}
	if (ram >= 0x80) {
		ramRating += 2;
	}
	if (ram == 0x100) {
		ramRating += 2;
	} else if (ram > 0x100) {
		ramRating = 10;
	}
	// "Profile: RAM:%d (%dMb)\n" (0x827F34) is compiled out.
	std::snprintf(RAMText, sizeof RAMText, "RAM reported: %d Mb", static_cast<int>(ram)); // 0x827F20

	unsigned vram = 4;
	int vramRating = 5;
	if (Platform::DirectDraw != nullptr) { // 0x8A0094
		Platform::DDCaps caps;
		caps.Size = 0x13C;
		if (Platform::DirectDraw->GetCaps(&caps, nullptr) == 0) { // +0x2C
			unsigned const memory = caps.VidMemTotal > caps.VidMemFree ? caps.VidMemTotal : caps.VidMemFree;
			vram = (memory + 0xFFFFF) >> 20;
			if (vram >= 0x20) {
				vramRating = 10;
			} else if (vram >= 0x10) {
				vramRating = 9;
			} else if (vram >= 8) {
				vramRating = 7;
			} else if (vram >= 4) {
				vramRating = 5;
			} else if (vram <= 2) {
				vramRating = 3;
			}
		}
	}
	// "Profile: VRAM:%d (%dMb)\n" (0x827F04) is compiled out.
	std::snprintf(VRAMText, sizeof VRAMText, "VRAM reported: %d Mb", static_cast<int>(vram)); // 0x827EEC

	int blits = 0;
	int blitRating = 5;
	// The surfaces' IsInVideoRam (+0x19): only DSurfaces have it here (the
	// executable reads the byte of whatever surface it is).
	auto const * const sidebar = dynamic_cast<DSurface const *>(DSurface::Sidebar);     // 0x8872FC
	auto const * const alternate = dynamic_cast<DSurface const *>(DSurface::Alternate); // 0x887310
	if (sidebar != nullptr && sidebar->IsInVideoRam && alternate != nullptr && !alternate->IsInVideoRam) {
		// The words as the executable lays them out on its stack: the
		// processor's rating, then the first rectangle (its size cut).
		int words[5] = {};
		words[0] = cpuRating;                              // +0x18
		RectangleStruct got;
		DSurface::Sidebar->GetRect(&got);                  // slot 30 (+0x78)
		words[1] = got.X;
		words[2] = got.Y;
		words[3] = got.Width;
		words[4] = got.Height;
		RectangleStruct other;
		DSurface::Alternate->GetRect(&other);
		if (words[3] >= other.Width) {
			words[3] = other.Width;
		}
		if (words[4] >= other.Height) {
			words[4] = other.Height;
		}
		if (words[3] >= 0x1E0) {
			words[3] = 0x1E0;
		}
		if (words[4] >= 0x190) {
			words[4] = 0x190;
		}
		RectangleStruct const rect(words[1], words[2], words[3], words[4]);
		RectangleStruct const early(words[0], words[1], words[2], words[3]);
		auto blit_pair = [&] {
			DSurface::Sidebar->CopyFromPart(&rect, DSurface::Alternate, &rect, false, true); // slot 2 (+0x08)
			DSurface::Alternate->CopyFromPart(&rect, DSurface::Sidebar, &early, false, true);
		};
		for (int i = 0; i < 4; ++i) {
			blit_pair();
			Platform::Sleep_For(0); // 0x7E11F0
		}
		unsigned const start = Platform_TimeGetTime(); // 0x7E1530
		// The executable then compares the clock's high byte (start &
		// 0xFF000000) with 0xFF, which it can never equal: the measurement
		// always runs, so the test is left out.
		blit_pair();
		blits = 1;
		while (Platform_TimeGetTime() - start <= 1000 && blits <= 5000) {
			blit_pair();
			++blits;
		}
		blitRating = blits / 4 >= 1 ? blits / 4 : 1;
	}
	// "Profile: VRAM speed:%d (%d blits per second)\n" (0x827EBC) is
	// compiled out.
	std::snprintf(BlitText, sizeof BlitText, "%d blits per second\n", blits * 2); // 0x827EA4

	int rating = cpuRating;
	if (rating >= ramRating) {
		rating = ramRating;
	}
	if (rating >= vramRating) {
		rating = vramRating;
	}
	if (rating >= blitRating) {
		rating = blitRating;
	}
	MachineRating = rating;
	// "Overall performance profile = %d\n" (0x827E80) is compiled out.
	std::snprintf(ProfileText, sizeof ProfileText, "Profile: %d\n", MachineRating); // 0x827E70
	return MachineRating;
}
