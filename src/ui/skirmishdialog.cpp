// The skirmish set-up dialog (wave 22u, upper range, and wave 23a, dialog
// pass; skirmishdialog.h).

#include "platform/systemcall.h"
#include "library/gamma12.h"
#include "ui/skirmishdialog.h"
#include "library/alpha5.h"
#include "library/alpha7.h"
#include "library/gamma1.h"
#include "library/performance.h"
#include "library/library.h"

#include "platform/wprintf.h"
#include "ipx/ipxaddressclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "ui/wwmessagebox.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "ipx/modemlobby.h"
#include "lobby/lobby.h"
#include "mapseed/rmgcells.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/dialogcontrol.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "runtime/wstring.h"
#include "scenario/previewclass.h"
#include "scenario/scenarioclass.h"
#include "session/multimission.h"
#include "session/netsharelobby.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/convert.h"
#include "text/stringtable.h"
#include "ui/dialogshims.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"

#include <cstdarg>
#include <cstdint>
#include <cstring>
#include <new>

// gamemd 0x6ADC20 SkirmishDialog::Computer_Choice_Changed(HWND, int) (?)
void SkirmishDialog::Computer_Choice_Changed(void * dialog, int id)
{
	int place;
	switch (id) {
	case 0x50B: place = 0; break;
	case 0x50E: place = 1; break;
	case 0x516: place = 2; break;
	case 0x51A: place = 3; break;
	case 0x51B: place = 4; break;
	case 0x51C: place = 5; break;
	case 0x51D: place = 6; break;
	default: place = -1; break;
	}
	int const row = place + 1;
	int const colorId = GDlgSupp::ControlBId(row); // 0x4E41D0
	int const sideId = GDlgSupp::ControlAId(row);  // 0x4E37D0
	int const startId = GDlgSupp::ControlCId(row); // 0x4E4E60
	int const teamId = GDlgSupp::ControlDId(row);  // 0x4E5940
	if (dialog != nullptr && SessionClass::Instance.MPGameMode != nullptr) { // 0xA8B23C
		int first = 1;
		int end = 8;
		if (row > 0 && row < 8) {
			first = row;
			end = row + 1;
		}
		for (int r = first; r < end; ++r) {
			int const team = GDlgSupp::ControlDId(r);
			MPGameModeClass const * const mode = SessionClass::Instance.MPGameMode; // read again
			GDlgSupp::SelectTeam(dialog, team, mode != nullptr && mode->AlliesAllowed ? 3 : -2); // +0x3C; 0x4E5ED0
		}
	}
	std::intptr_t const selected = Platform::Send_Dialog_Item_Message(dialog, id, 0x147, 0, 0); // CB_GETCURSEL; 0x7E1490
	std::intptr_t const data = Platform::Send_Dialog_Item_Message(dialog, id, 0x150,
		static_cast<std::uintptr_t>(selected), 0); // CB_GETITEMDATA
	bool enable = true;
	if (data != 0 && data != 1 && data != 2) {
		enable = false;
		GDlgSupp::SelectColor(dialog, colorId, -2); // 0x4E49A0
		GDlgSupp::SelectSide(dialog, sideId, -2);   // 0x4E3F70
		GDlgSupp::SelectStart(dialog, startId, -2); // 0x4E5480
	}
	void * const color = Platform::Get_Dialog_Item(dialog, colorId); // GetDlgItem 0x7E14A8
	void * const side = Platform::Get_Dialog_Item(dialog, sideId);
	void * const start = Platform::Get_Dialog_Item(dialog, startId);
	void * const team = Platform::Get_Dialog_Item(dialog, teamId);
	Platform::Enable_Window(color, enable ? 1 : 0); // EnableWindow 0x7E14A0
	Platform::Enable_Window(side, enable ? 1 : 0);
	Platform::Enable_Window(start, enable ? 1 : 0);
	Platform::Enable_Window(team, enable ? 1 : 0);
}

void * SkirmishDialog::Window = nullptr; // 0xB0B59C

namespace {

// The player combo of computer place `place` (0 to 6 are rows 1 to 7):
// inline in the executable, -1 for any other place (the sbb/and/add that
// turns 6 into 0x51D and anything else into -1).
int Player_Combo_Id(int place)
{
	switch (place) {
	case 0: return 0x50B;
	case 1: return 0x50E;
	case 2: return 0x516;
	case 3: return 0x51A;
	case 4: return 0x51B;
	case 5: return 0x51C;
	case 6: return 0x51D;
	default: return -1;
	}
}

// The item data of the choice in combo `id` (CB_GETCURSEL, then
// CB_GETITEMDATA; SendDlgItemMessageA 0x7E1490).
std::intptr_t Chosen_Data(void * dialog, int id)
{
	std::intptr_t const selected = Platform::Send_Dialog_Item_Message(dialog, id, 0x147, 0, 0);
	return Platform::Send_Dialog_Item_Message(dialog, id, 0x150, static_cast<std::uintptr_t>(selected), 0);
}

} // namespace

// gamemd 0x6ACD60 SkirmishDialog::Update_Team_Controls(HWND) (?)
void SkirmishDialog::Update_Team_Controls(void * dialog)
{
	if (dialog == nullptr) {
		dialog = UI::FindDialog(0x102); // 0x775940
	}
	bool allies = false;
	if (MPGameModeClass const * const mode = SessionClass::Instance.MPGameMode) { // 0xA8B23C
		allies = mode->AlliesAllowed; // +0x3C
	}
	void * const first = Platform::Get_Dialog_Item(dialog, 0x76D); // GetDlgItem 0x7E14A8
	if (first == nullptr) {
		return;
	}
	Platform::Enable_Window(first, allies ? 1 : 0); // EnableWindow 0x7E14A0
	for (int place = 0; place < 7; ++place) {
		std::intptr_t const data = Chosen_Data(dialog, Player_Combo_Id(place));
		int const id = GDlgSupp::ControlDId(place + 1); // 0x4E5940
		if (id < 0) {
			continue;
		}
		if (void * const team = Platform::Get_Dialog_Item(dialog, id)) {
			Platform::Enable_Window(team, data != -1 && allies ? 1 : 0);
		}
	}
}

// gamemd 0x6ACCA0 SkirmishDialog::Any_Computer_From(int) (?)
bool SkirmishDialog::Any_Computer_From(int row)
{
	void * const dialog = Window; // 0xB0B59C, read once
	if (row >= 8) {
		return false;
	}
	for (int place = row - 1; place < 7; ++place) {
		std::intptr_t const data = Chosen_Data(dialog, Player_Combo_Id(place));
		if (data == 0 || data == 1 || data == 2) {
			return true;
		}
	}
	return false;
}

namespace {

// The executable's source file name, the string table's debug argument
// (0x83FC4C).
char const SkirmishFile[] = "D:\\ra2mdpost\\Skirmish.cpp";

// A resource id in BeginDialog's name argument.
char const * Resource(unsigned id)
{
	return reinterpret_cast<char const *>(static_cast<std::uintptr_t>(id));
}

// Whether `id` is one of the seven player combos (compared in line).
bool Is_Player_Combo(int id)
{
	return id == 0x50B || id == 0x50E || id == 0x516 || id == 0x51A || id == 0x51B || id == 0x51C || id == 0x51D;
}

// The team every team combo of rows `first` to `end` less one selects: 3
// when the mode (read again for each row) allows allies, else -2.
void Select_Teams(void * dialog, int first, int end)
{
	for (int row = first; row < end; ++row) {
		int const id = GDlgSupp::ControlDId(row); // 0x4E5940
		MPGameModeClass const * const mode = SessionClass::Instance.MPGameMode; // 0xA8B23C
		GDlgSupp::SelectTeam(dialog, id, mode != nullptr && mode->AlliesAllowed ? 3 : -2); // +0x3C; 0x4E5ED0
	}
}

// One computer choice added to player combo `combo`: the label's text
// (owner-drawn add, 0x4C2; the string table at `line` of the source file)
// and `data` as the new item's data (CB_SETITEMDATA).
void Add_Choice(void * combo, char const * label, int line, std::intptr_t data)
{
	WideChar const * const text = StringTable::LoadString(label, nullptr, SkirmishFile, line); // 0x734E60
	std::intptr_t const index = Platform::Send_Message(combo, 0x4C2, 0, reinterpret_cast<std::intptr_t>(text)); // 0x7E14A4
	Platform::Send_Message(combo, 0x151, static_cast<std::uintptr_t>(index), data);
}

// The player combo data of a skirmish slot's kind (SessionOptionsClass
// SlotData[row][0]): 1 none, 4 hard, 5 normal, 6 easy; any other none.
int Slot_Choice(int kind)
{
	switch (kind) {
	case 1: return -1;
	case 4: return 0;
	case 5: return 1;
	case 6: return 2;
	default: return -1;
	}
}

// Check box `id` checked as `on` (BM_SETCHECK) when the dialog has it.
void Set_Check(void * dialog, int id, bool on)
{
	if (void * const box = Platform::Get_Dialog_Item(dialog, id)) { // 0x7E14A8
		Platform::Send_Message(box, 0xF1, on ? 1 : 0, 0);
	}
}

// A slider's range word: `low` and `high` as 16-bit halves.
std::intptr_t Range(int low, int high)
{
	return static_cast<std::intptr_t>((static_cast<std::uint32_t>(low) & 0xFFFF)
		| ((static_cast<std::uint32_t>(high) & 0xFFFF) << 16));
}

} // namespace

// gamemd 0x6ACE80 SkirmishDialog::Reset_Row_Teams(HWND, int) (?)
void SkirmishDialog::Reset_Row_Teams(void * dialog, int row)
{
	if (dialog == nullptr || SessionClass::Instance.MPGameMode == nullptr) { // 0xA8B23C
		return;
	}
	int first = 1;
	int end = 8;
	if (row > 0 && row < 8) {
		first = row;
		end = row + 1;
	}
	Select_Teams(dialog, first, end);
}

// gamemd 0x6ADDF0 SkirmishDialog::Players_Changed(HWND, int, int) (?)
void SkirmishDialog::Players_Changed(void * dialog, int oldIndex, int newIndex)
{
	SessionClass & session = SessionClass::Instance;
	int const oldCount = oldIndex == -1 ? 8 : NetShare::MapPlayerCount(oldIndex); // 0x5E6520
	int const newCount = NetShare::MapPlayerCount(newIndex);
	int const added = newCount - oldCount;
	if (oldIndex >= 0 && newIndex >= 0 && oldIndex < session.MultiMission.Count // 0xA8B8D8
		&& newIndex < session.MultiMission.Count) {
		bool const oldRandom = session.MultiMission.Items[oldIndex]->Is_Random_Map(); // 0x69ADF0
		bool const newRandom = session.MultiMission.Items[newIndex]->Is_Random_Map();
		if (oldRandom && newRandom) {
			Hide_Rows(dialog, 1);
			Show_Rows(dialog, 1, newCount - 1);
		}
	}
	if (added > 0) {
		Show_Rows(dialog, oldCount, added);
	} else if (added < 0) {
		Hide_Rows(dialog, newCount);
	}
	if (dialog != nullptr && session.MPGameMode != nullptr) {
		Select_Teams(dialog, 1, 8);
	}
}

// gamemd 0x6ADF00 SkirmishDialog::Show_Rows(HWND, int, int) (?)
void SkirmishDialog::Show_Rows(void * dialog, int first, int count)
{
	int const end = first + count;
	for (int row = first; row < end; ++row) {
		int const id = Player_Combo_Id(row - 1);
		int const e = GDlgSupp::ControlEId(row); // 0x4E3320
		int const b = GDlgSupp::ControlBId(row); // 0x4E41D0
		int const a = GDlgSupp::ControlAId(row); // 0x4E37D0
		int const c = GDlgSupp::ControlCId(row); // 0x4E4E60
		int const d = GDlgSupp::ControlDId(row); // 0x4E5940
		void * const shown[6] = {
			Platform::Get_Dialog_Item(dialog, id), Platform::Get_Dialog_Item(dialog, e), // 0x7E14A8
			Platform::Get_Dialog_Item(dialog, b), Platform::Get_Dialog_Item(dialog, a),
			Platform::Get_Dialog_Item(dialog, c), Platform::Get_Dialog_Item(dialog, d),
		};
		for (void * const window : shown) {
			Platform::Show_Window(window, 5); // SW_SHOW; 0x7E1428
		}
		Computer_Choice_Changed(dialog, id); // 0x6ADC20
	}
}

// gamemd 0x6AE080 SkirmishDialog::Hide_Rows(HWND, int) (?)
void SkirmishDialog::Hide_Rows(void * dialog, int first)
{
	if (first >= 8) {
		return;
	}
	for (int row = first; row < 8; ++row) {
		int const id = Player_Combo_Id(row - 1);
		std::intptr_t const count = Platform::Send_Dialog_Item_Message(dialog, id, 0x146, 0, 0); // CB_GETCOUNT; 0x7E1490
		for (std::intptr_t index = 0; index < count; ++index) {
			if (Platform::Send_Dialog_Item_Message(dialog, id, 0x150, static_cast<std::uintptr_t>(index), 0) == -1) {
				Platform::Send_Dialog_Item_Message(dialog, id, 0x14E, static_cast<std::uintptr_t>(index), 0); // CB_SETCURSEL
				break;
			}
		}
		Computer_Choice_Changed(dialog, id); // 0x6ADC20
	}
	for (int row = first; row < 8; ++row) {
		int const id = Player_Combo_Id(row - 1);
		int const e = GDlgSupp::ControlEId(row); // 0x4E3320
		int const a = GDlgSupp::ControlAId(row); // 0x4E37D0
		int const b = GDlgSupp::ControlBId(row); // 0x4E41D0
		int const c = GDlgSupp::ControlCId(row); // 0x4E4E60
		int const d = GDlgSupp::ControlDId(row); // 0x4E5940
		void * const hidden[6] = {
			Platform::Get_Dialog_Item(dialog, id), Platform::Get_Dialog_Item(dialog, e),
			Platform::Get_Dialog_Item(dialog, a), Platform::Get_Dialog_Item(dialog, b),
			Platform::Get_Dialog_Item(dialog, c), Platform::Get_Dialog_Item(dialog, d),
		};
		for (void * const window : hidden) {
			Platform::Show_Window(window, 0); // SW_HIDE
		}
	}
}

// gamemd 0x6AE2C0 SkirmishDialog::Run() (?)
bool SkirmishDialog::Run()
{
	int answer = -1;
	RulesClass::Instance->Read_Countries(CCINIClass::INI_Rules); // 0x8871E0, 0x887048; 0x6722F0
	RulesClass::Instance->Read_Sides(CCINIClass::INI_Rules);     // 0x672440
	// The count is read again each round (0xA83CA8).
	for (int i = 0; i < HouseTypeClass::Array.Count; ++i) {
		HouseTypeClass::Array.Items[i]->LoadFromINI(CCINIClass::INI_Rules); // slot 25
	}
	OwnerDraw::LoadCoopGameSetupArt(); // 0x72CF40
	void * const dialog = UI::BeginDialog(Resource(0x102), &Procedure, 0); // 0x622650
	if (dialog != nullptr) {
		Window = dialog; // 0xB0B59C
		Platform::Set_Window_Long(dialog, 8, reinterpret_cast<std::intptr_t>(&answer)); // 0x7E1470; DWL_USER
		UI::FocusOnWindow(dialog); // 0x622800
		while (answer != 0x617 && answer != 0x5C0 && !UI::Updated()) { // 0x623120
			Refresh_Dialog_Frame(false); // 0x532100
		}
		UI::EndDialog(dialog); // 0x622720
		Window = nullptr;
	}
	if (PreviewClass * const preview = ModemLobby::Preview) { // 0xAC1154
		delete preview; // 0x6406F0, operator delete 0x7C8B3D
		ModemLobby::Preview = nullptr;
	}
	OwnerDraw::UnloadCoopGameSetupArt();      // 0x72CF90
	SessionClass::Instance.Write_Settings(); // 0x6990A0
	if (answer == 0x5C0) {
		Draw_Dialog_Frame(nullptr, true); // 0x52FEC0
	}
	return answer == 0x617;
}

// gamemd 0x6AE3F0 SkirmishDialog::Procedure(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK SkirmishDialog::Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return handled;
	}
	switch (message) {
	case 0x497:
		return Prepare(dialog, wParam, lParam); // 0x6AE6E0

	case 0xF: // WM_PAINT
		if (ModemLobby::Preview != nullptr) { // 0xAC1154
			void * const picture = Platform::Get_Dialog_Item(dialog, 0x468); // 0x7E14A8
			if (!OwnerDraw::WindowSkipDraw(picture)) { // 0x6067A0
				ModemLobby::Preview->DrawStartPoints(dialog); // read again; 0x640710
			}
		}
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 0;

	case 0x111: { // WM_COMMAND
		unsigned const word = static_cast<unsigned>(wParam);
		Command(dialog, static_cast<int>(word & 0xFFFF), reinterpret_cast<void *>(lParam),
			static_cast<int>(word >> 16)); // 0x6ACEE0
		return 1;
	}

	case 0x4E9: { // a tooltip's text asked for (OwnerDraw::TooltipTextRequest)
		auto * const request = reinterpret_cast<OwnerDraw::TooltipTextRequest *>(lParam);
		request->Text = static_cast<WideChar const *>(nullptr); // 0x7B6880: emptied
		if (request->Control == nullptr || request->Value == -1) {
			return 1;
		}
		int const id = Platform::Get_Dialog_Control_Id(request->Control); // 0x7E13B4
		if (Is_Player_Combo(id)) {
			std::uintptr_t index = static_cast<std::uintptr_t>(request->Value);
			if (request->Value == -1) { // never here (tested above), kept
				index = static_cast<std::uintptr_t>(Platform::Send_Dialog_Item_Message(dialog, id, 0x147, 0, 0)); // 0x7E1490
			}
			std::intptr_t const data = Platform::Send_Dialog_Item_Message(dialog, id, 0x150, index, 0); // CB_GETITEMDATA
			char const * label = nullptr;
			int line = 0;
			switch (data) {
			case -1: label = "STT:PlayerNone"; line = 0x87; break;     // 0x83FC3C
			case 2: label = "STT:PlayerDumbAI"; line = 0x89; break;    // 0x831D0C
			case 1: label = "STT:PlayerSmartAI"; line = 0x8B; break;   // 0x831CF8
			case 0: label = "STT:PlayerGeniusAI"; line = 0x8D; break;  // 0x831CE4
			default: break;
			}
			if (label == nullptr) {
				request->Text = static_cast<WideChar const *>(nullptr); // emptied again
				return 1;
			}
			request->Text = StringTable::LoadString(label, nullptr, SkirmishFile, line); // 0x734E60
			return 1;
		}
		if (GDlgSupp::RowOfControlA(id) != -1) { // 0x4E3830: a side combo
			int const side = GDlgSupp::SelectedSide(dialog, id, request->Value); // 0x4E4170
			if (side != -1) {
				request->Text = GDlgSupp::SideName(side); // 0x4E38A0
			}
			return 1;
		}
		if (GDlgSupp::RowOfControlB(id) != -1) { // 0x4E4230: a colour combo
			int const color = GDlgSupp::SelectedColor(dialog, id, request->Value); // 0x4E4E20
			request->Text = GDlgSupp::ColorName(color); // 0x4E42A0
			return 1;
		}
		if (GDlgSupp::RowOfControlC(id) != -1) { // 0x4E4EC0: a start combo
			// The start chosen is handed over (ECX) and not used.
			(void)GDlgSupp::SelectedStart(dialog, id, request->Value); // 0x4E5900
			request->Text = GDlgSupp::HostStartText(); // 0x4E4F30
			return 1;
		}
		return 1;
	}

	default:
		return 0;
	}
}

// gamemd 0x6AE6E0 SkirmishDialog::Prepare(HWND, WPARAM, LPARAM) (?)
std::intptr_t SkirmishDialog::Prepare(void * dialog, std::uintptr_t wParam, std::intptr_t lParam)
{
	(void)wParam;
	(void)lParam;
	SessionClass & session = SessionClass::Instance;
	SessionOptionsClass & options = session.Skirmish; // 0xA8B3C4
	session.Config.Clear_AI_Players(); // 0xA8B250; 0x69B540
	if (void * const name = Platform::Get_Dialog_Item(dialog, 0x6A0)) { // 0x7E14A8
		Platform::Send_Message(name, 0xC5, 0x13, 0); // EM_LIMITTEXT; 0x7E14A4
		Platform::Send_Message(name, 0x4B2, 0, reinterpret_cast<std::intptr_t>(CharToWideRing(session.Handle))); // 0xA8B380; 0x735120
		Platform::Send_Message(name, 0x4D1, 1, 0);
	}
	for (int place = 0; place < 7; ++place) {
		void * const combo = Platform::Get_Dialog_Item(dialog, Player_Combo_Id(place));
		Platform::Send_Message(combo, 0x14B, 0, 0); // CB_RESETCONTENT
		Add_Choice(combo, "GUI:None", 0x9E, -1);    // 0x83FC88
		Add_Choice(combo, "GUI:AIEasy", 0xA1, 2);   // 0x831C68
		Add_Choice(combo, "GUI:AINormal", 0xA4, 1); // 0x831C58
		Add_Choice(combo, "GUI:AIHard", 0xA7, 0);   // 0x831C4C
		Platform::Send_Message(combo, 0x14E, 0, 0); // CB_SETCURSEL
	}
	GDlgSupp::FillSideCombos(dialog);       // 0x4E3B90
	GDlgSupp::InitColorChoices();           // 0x4E43C0
	GDlgSupp::FillColorCombos(dialog);      // 0x4E4820
	GDlgSupp::InitStartChoices();           // 0x4E4F50
	GDlgSupp::FillStartCombos(dialog);      // 0x4E5310
	GDlgSupp::InitTeamChoices();            // 0x4E5AC0
	GDlgSupp::FillTeamCombos(dialog);       // 0x4E5D60
	GDlgSupp::SelectPlayerSide(dialog, 0);  // 0x4E3CE0
	GDlgSupp::SelectPlayerColor(dialog, 0); // 0x4E48E0
	GDlgSupp::SelectPlayerStart(dialog, 0); // 0x4E53D0
	GDlgSupp::SelectPlayerTeam(dialog, 0);  // 0x4E5E20

	for (int place = 0; place < 7; ++place) {
		int const id = Player_Combo_Id(place);
		int const * const slot = options.SlotData[place + 1]; // 0xA8B3EC on, 12 bytes each
		int const choice = Slot_Choice(slot[0]);
		std::intptr_t const count = Platform::Send_Dialog_Item_Message(dialog, id, 0x146, 0, 0); // CB_GETCOUNT; 0x7E1490
		for (std::intptr_t index = 0; index < count; ++index) {
			// Every match selected (no break).
			if (Platform::Send_Dialog_Item_Message(dialog, id, 0x150, static_cast<std::uintptr_t>(index), 0) == choice) {
				Platform::Send_Dialog_Item_Message(dialog, id, 0x14E, static_cast<std::uintptr_t>(index), 0);
			}
		}
		int const row = place + 1;
		int const sideId = GDlgSupp::ControlAId(row);  // 0x4E37D0
		int const colorId = GDlgSupp::ControlBId(row); // 0x4E41D0
		int const startId = GDlgSupp::ControlCId(row); // 0x4E4E60
		int const teamId = GDlgSupp::ControlDId(row);  // 0x4E5940
		if (choice == -1) {
			GDlgSupp::SelectSide(dialog, sideId, -2);   // 0x4E3F70
			GDlgSupp::SelectColor(dialog, colorId, -2); // 0x4E49A0
			GDlgSupp::SelectStart(dialog, startId, -2); // 0x4E5480
			GDlgSupp::SelectTeam(dialog, teamId, -2);   // 0x4E5ED0
			void * const side = Platform::Get_Dialog_Item(dialog, sideId);
			void * const color = Platform::Get_Dialog_Item(dialog, colorId);
			void * const start = Platform::Get_Dialog_Item(dialog, startId);
			void * const team = Platform::Get_Dialog_Item(dialog, teamId);
			Platform::Enable_Window(side, 0); // 0x7E14A0
			Platform::Enable_Window(color, 0);
			Platform::Enable_Window(start, 0);
			Platform::Enable_Window(team, 0);
		} else {
			GDlgSupp::SelectSide(dialog, sideId, slot[1]);
			GDlgSupp::SelectColor(dialog, colorId, slot[2]);
		}
	}

	// The game mode: the skirmish options' unless it is not 1 to the mode
	// count, then the first mode's.
	if (options.MPGameMode <= 0 || options.MPGameMode > MPGameModeClass::ModeCount()) { // 0x5D5ED0
		MPGameModeClass const * const first = MPGameModeClass::FirstMode(); // 0x5D5E10
		// FIX SkirmishPrepareNoMode: the executable reads the first mode's
		// index (+0x28) and the chosen mode unchecked, through null without
		// modes, and the map table at the chosen index, past the empty list
		// without maps; this takes 0 for the first mode's index and
		// prepares nothing more without a chosen mode or a map.
		options.MPGameMode = !Fixes::Enabled || first != nullptr ? first->MPModeIndex : 0; // +0x28
	}
	session.Config.MPModeIndex = options.MPGameMode; // 0xA8B250
	MPGameModeClass * mode = NetShare::ChosenMode(); // 0x5E2F80
	if constexpr (Fixes::Enabled) {
		if (mode == nullptr || session.MultiMission.Count <= 0) {
			return 0; // (FIX SkirmishPrepareNoMode, as above)
		}
	}
	options.MPGameMode = mode->MPModeIndex;
	session.Config.MPModeIndex = mode->MPModeIndex;
	GDlgSupp::InitTeamChoices();           // 0x4E5AC0
	GDlgSupp::FillTeamCombos(dialog);      // 0x4E5D60
	GDlgSupp::SelectPlayerTeam(dialog, 0); // 0x4E5E20

	// The map: the skirmish options' (0 when outside the list), 0 when it
	// cannot be chosen; another (the mode's first valid map, or the first
	// mode's) when the mode does not take it.
	if (options.ScenIndex < 0 || options.ScenIndex >= session.MultiMission.Count) { // 0xA8B3C8, 0xA8B8D8
		options.ScenIndex = 0;
	}
	bool const chosen = NetShare::Choose_Scenario(options.ScenIndex); // 0x5E7BF0
	session.Config.ScenarioIndex = chosen ? options.ScenIndex : 0; // 0xA8B254, the index read again
	::MultiMission * mission = session.MultiMission.Items[session.Config.ScenarioIndex]; // 0xA8B8CC
	if (!mode->Is_Valid_Map(mission)) { // 0x5D63E0
		int index = mode->FirstValidMapIndex(); // slot 17 (+0x44)
		if (index == -1) {
			mode = MPGameModeClass::FirstMode(); // never null here: the chosen mode exists
			options.MPGameMode = mode->MPModeIndex;
			session.Config.MPModeIndex = mode->MPModeIndex;
			index = mode->FirstValidMapIndex();
		}
		options.ScenIndex = index;
		session.Config.ScenarioIndex = index;
		// FIX SkirmishPrepareMapIndex: the executable reads the map at the
		// mode's first valid index unchecked, past the list for -1 (no
		// valid map at all); this keeps the map and the file name then.
		if (!Fixes::Enabled || (index >= 0 && index < session.MultiMission.Count)) {
			mission = session.MultiMission.Items[index];
			std::strcpy(session.ScenarioFilename, mission->FileName); // 0xA8B8E0, +0x58
		}
	}
	session.MPGameMode = mode; // 0xA8B23C
	int const players = NetShare::MapPlayerCount(session.Config.ScenarioIndex); // 0x5E6520
	int open = players;
	if (session.MPGameMode->vt_entry_04()) { // slot 1, read again
		int const coop = ScenarioClass::Instance->NumCoopHumanStartSpots; // 0xA8B230, +0x11E4
		if (coop <= players) {
			open = coop;
		}
	}
	GDlgSupp::ResetStartChoices(open);   // 0x4E4FC0
	GDlgSupp::FillStartCombos(dialog);  // 0x4E5310
	GDlgSupp::FillTeamCombos(dialog);   // 0x4E5D60
	if (dialog != nullptr && session.MPGameMode != nullptr) {
		Select_Teams(dialog, 1, 8); // Reset_Row_Teams(dialog, -1) in line
	}
	Players_Changed(dialog, -1, session.Config.ScenarioIndex); // 0x6ADDF0
	session.MPGameMode = mode;
	mode->vt_entry_20(); // slot 8
	Update_Team_Controls(dialog);              // 0x6ACD60
	NetShare::Show_Mode_Name(dialog, mode);    // 0x5E2EF0
	NetShare::Show_Map_Description(dialog);    // 0x5E2F60
	NetShare::DeleteNodes(NodeNameType::Array); // 0xA8DA74; 0x5C6120

	// The sliders: the speed (0 to 6, the slider reversed), the money and
	// the units (the rules' ranges and step).
	session.Config.GameSpeed = options.GameSpeed; // 0xA8B268 from 0xA8B3CC
	session.Config.Money = options.Credits;       // 0xA8B25C from 0xA8B3D0
	session.Config.UnitCount = options.UnitCount; // 0xA8B270 from 0xA8B3D4
	RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
	if (void * const speed = Platform::Get_Dialog_Item(dialog, 0x529)) {
		// LIBRARY Performance (Udo's Revenge): its 21 speeds.
		bool const levels = Library::Points && Library::Performance::Chosen();
		Platform::Send_Message(speed, 0x406, 1, levels ? Range(1, 21) : Range(0, 6)); // TBM_SETRANGE
		Platform::Send_Message(speed, 0x405, 1, levels ? Library::Performance::Level() : 6 - session.Config.GameSpeed); // TBM_SETPOS
	}
	if (void * const money = Platform::Get_Dialog_Item(dialog, 0x511)) {
		Platform::Send_Message(money, 0x406, 1, Range(rules->MinMoney, rules->MaxMoney)); // +0x1480, +0x1488
		Platform::Send_Message(money, 0x405, 1, session.Config.Money);
		Platform::Send_Message(money, 0x4AB, 0, rules->MoneyIncrement); // +0x148C
	}
	if (void * const units = Platform::Get_Dialog_Item(dialog, 0x50C)) {
		Platform::Send_Message(units, 0x406, 1, Range(rules->MinUnitCount, rules->MaxUnitCount)); // +0x1490, +0x1498
		Platform::Send_Message(units, 0x405, 1, session.Config.UnitCount);
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha5 ShowTechLevelSlider (1.08): the tech level's.
		Library::Alpha5::Prepare_Tech_Slider(dialog);
		// Alpha7 ShowMultiEngineerBox (CE): the box as last kept.
		Library::Alpha7::Prepare_Engineer_Box(dialog);
	}

	// The check boxes.
	session.Config.ShortGame = options.ShortGame;              // 0xA8B262 from 0xA8B3D8
	session.Config.SWAllowed = options.SuperWeaponsAllowed;    // 0xA8B263 from 0xA8B3D9
	session.Config.BuildOffAlly = options.BuildOffAlly;        // 0xA8B264 from 0xA8B3DA
	session.Config.MCVRedeploy = options.MCVRepacks;           // 0xA8B320 from 0xA8B3DB
	session.Config.Crates = options.CratesAppear;              // 0xA8B261 from 0xA8B3DC
	Set_Check(dialog, 0x54E, session.Config.ShortGame);
	Set_Check(dialog, 0x69A, session.Config.SWAllowed);
	Set_Check(dialog, 0x69D, session.Config.BuildOffAlly);
	Set_Check(dialog, 0x693, session.Config.MCVRedeploy);
	Set_Check(dialog, 0x696, session.Config.Crates);

	// The preview: a random map's picture, else (or when it has none) the
	// map's.
	if (mission->Is_Random_Map()) { // 0x69ADF0
		RMG::StartsToScenario(); // 0x58BB30
		if (PreviewClass * const old = ModemLobby::Preview) { // 0xAC1154
			delete old; // 0x6406F0, operator delete 0x7C8B3D (the pointer not cleared first)
		}
		ModemLobby::Preview = new (std::nothrow) PreviewClass(); // operator new(4) 0x7C8E17; 0x6406E0
		// A failed allocation faults here in the executable.
		ModemLobby::Preview->ReadPCXPreview("RandMap.img"); // 0x829ABC; 0x641DB0
		if (ModemLobby::Preview->ImageSurface != nullptr) { // +0x00
			return 0;
		}
	}
	NetShare::Fetch_Preview(dialog); // 0x5E74E0
	return 0;
}

int SkirmishDialog::PlayerStartStandIn = -1;
int SkirmishDialog::PlayerTeamStandIn = -1;

namespace {

// The player's start and team (SessionClass +0x164, 0xA8B39C, and +0x16C,
// 0xA8B3A4) through the `requires` guard (a template, so the branch
// without the member is discarded); the stand-ins while SessionClass does
// not declare them (MERGE, NEEDS).
template<class S>
int & Player_Start(S & session)
{
	if constexpr (requires { session.PlayerStart; }) {
		return session.PlayerStart; // +0x164
	} else {
		(void)session;
		return SkirmishDialog::PlayerStartStandIn;
	}
}

template<class S>
int & Player_Team(S & session)
{
	if constexpr (requires { session.PlayerTeam; }) {
		return session.PlayerTeam; // +0x16C
	} else {
		(void)session;
		return SkirmishDialog::PlayerTeamStandIn;
	}
}

// swprintf (0x7CA564) into the 256-character stack buffer; bounded here.
void Format(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
}

// A refusal of the start: `label` (at `line`) formatted with `players`,
// shown with TXT_OK in a message box of caption " " (0x82083C), then the
// start button enabled again.
void Refuse(void * dialog, char const * label, int line, int players)
{
	WideChar text[256];
	Format(text, 256, StringTable::LoadString(label, nullptr, SkirmishFile, line), players); // 0x734E60
	WWMessageBox box(u" ");
	box.Process(text, StringTable::LoadString("TXT_OK", nullptr, SkirmishFile, line + 1), nullptr, nullptr, false); // 0x825FB0; 0x5D3490
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x617), 1); // 0x7E14A8, 0x7E14A0
}

// Whether item data `data` of a player combo is a computer (easy, normal
// or hard).
bool Is_Computer(std::intptr_t data)
{
	return data == 0 || data == 1 || data == 2;
}

// A random map's picture read again into a new preview (RandMap.img), the
// map's fetched when it has none.
void Random_Map_Preview(void * dialog)
{
	PreviewClass * const fresh = new (std::nothrow) PreviewClass(); // operator new(4) 0x7C8E17; 0x6406E0
	ModemLobby::Preview = fresh; // 0xAC1154
	// A failed allocation faults here in the executable.
	fresh->ReadPCXPreview("RandMap.img"); // 0x829ABC; 0x641DB0
	if (ModemLobby::Preview->ImageSurface == nullptr) { // read again, +0x00
		NetShare::Fetch_Preview(dialog); // 0x5E74E0
	}
}

// The start (0x617) or back (0x5C0) button: see Command.
void Start_Or_Back(void * dialog, int id, int * answer)
{
	SessionClass & session = SessionClass::Instance;
	GameOptionsType & config = session.Config;
	SessionOptionsClass & options = session.Skirmish;
	if (id == 0x617) {
		Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x617), 0);
	}
	int const players = NetShare::MapPlayerCount(config.ScenarioIndex); // 0xA8B254; 0x5E6520
	int computers = 0;
	for (int place = 0; place < 7; ++place) {
		if (Is_Computer(Chosen_Data(dialog, Player_Combo_Id(place)))) {
			++computers;
		}
	}
	config.AIPlayers = computers; // 0xA8B274
	if (id == 0x617) {
		if (players < computers + 1) {
			Refuse(dialog, "TXT_SCENARIO_TOO_SMALL", 0x437, players); // 0x82C9FC
			return;
		}
		bool lone = false;
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 lone skirmish (0.1): no computer player needed;
			// Gamma12 (Ares 3.0): nor any opponent (one team for all).
			lone = Library::Gamma1::Lone_Skirmish() && (computers == 0 || Library::Gamma12::Single_Team());
		}
		if (computers + 1 <= 1 && !lone) {
			Refuse(dialog, "TXT_NEED_AT_LEAST_TWO_PLAYERS", 0x43F, players); // 0x83FC68
			return;
		}
		// The player on a team with every computer on it too: refused.
		if (GDlgSupp::SelectedTeam(dialog, 0x76D, -1) >= 0 && !lone) { // 0x4E6030
			bool apart = false;
			for (int place = 0; place < 7 && !apart; ++place) {
				if (!Is_Computer(Chosen_Data(dialog, Player_Combo_Id(place)))) {
					continue;
				}
				int const team = GDlgSupp::SelectedTeam(dialog, GDlgSupp::ControlDId(place + 1), -1); // 0x4E5940
				apart = GDlgSupp::SelectedTeam(dialog, 0x76D, -1) != team; // asked again
			}
			if (!apart) {
				Refuse(dialog, "TXT_CANNOT_ALLY", 0x457, players); // 0x831450
				return;
			}
		}
	}

	// The game mode's own check (slot 5 with a message); a refusal stops
	// the start, the back button goes on (the first mode asked, unused).
	WideWstring message; // 0x7B66C0
	if (!session.MPGameMode->vt_entry_14(&message)) { // 0xA8B23C, slot 5 (+0x14)
		if (id == 0x617) {
			WWMessageBox box(u" ");
			WideChar const * const ok = StringTable::LoadString("TXT_OK", nullptr, SkirmishFile, 0x469);
			box.Process(message.PeekBuffer(), ok, nullptr, nullptr, false); // 0x7B7100; 0x5D3490
			Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x617), 1);
			return; // ~WideWstring 0x7B6760
		}
		(void)MPGameModeClass::FirstMode(); // 0x5D5E10, its answer dropped
	}

	// Kept: the mode and the map (0 outside the list), the name, the side.
	options.MPGameMode = config.MPModeIndex;  // 0xA8B3C4 from 0xA8B250
	options.ScenIndex = config.ScenarioIndex; // 0xA8B3C8 from 0xA8B254
	if (config.ScenarioIndex >= session.MultiMission.Count) { // 0xA8B8D8
		options.ScenIndex = 0;
	}
	// The name read into 20 units the stack held and narrowed into Handle
	// unbounded (see FIX SkirmishStartNameBound).
	WideChar name[20];
	if constexpr (Fixes::Enabled) {
		std::memset(name, 0, sizeof(name));
	}
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x6A0), 0x4B3, 0x14, reinterpret_cast<std::intptr_t>(name)); // 0x7E14A4
	WideToCharString(session.Handle, name, Fixes::Enabled ? 19 : -1); // 0xA8B380; 0x735090 with -1
	session.SetSide(GDlgSupp::SelectedSide(dialog, 0x6A1, -1), true); // 0x4E4170; 0x69B760

	// The computers into the game's slots.
	for (int row = 1; row < 8; ++row) {
		int const id = Player_Combo_Id(row - 1);
		int const sideId = GDlgSupp::ControlAId(row);  // 0x4E37D0
		int const colorId = GDlgSupp::ControlBId(row); // 0x4E41D0
		int const startId = GDlgSupp::ControlCId(row); // 0x4E4E60
		int const teamId = GDlgSupp::ControlDId(row);  // 0x4E5940
		if (!Is_Computer(Chosen_Data(dialog, id))) {
			continue;
		}
		AISlotsStruct & slots = config.AISlots; // 0xA8B27C
		slots.Difficulties[row] = static_cast<int>(Chosen_Data(dialog, id)); // asked again
		slots.Countries[row] = GDlgSupp::SelectedSide(dialog, sideId, -1);   // 0x4E4170
		slots.Colors[row] = GDlgSupp::SelectedColor(dialog, colorId, -1);    // 0x4E4E20
		slots.Starts[row] = GDlgSupp::SelectedStart(dialog, startId, -1);    // 0x4E5900
		slots.Allies[row] = GDlgSupp::SelectedTeam(dialog, teamId, -1);      // 0x4E6030
	}
	// Every row into the skirmish options: kind (none 1, hard 4, normal 5,
	// easy 6, other 0), side and colour.
	for (int row = 1; row < 8; ++row) {
		int const id = Player_Combo_Id(row - 1);
		int const sideId = GDlgSupp::ControlAId(row);
		int const colorId = GDlgSupp::ControlBId(row);
		std::intptr_t const data = Chosen_Data(dialog, id);
		int const side = GDlgSupp::SelectedSide(dialog, sideId, -1);
		int const color = GDlgSupp::SelectedColor(dialog, colorId, -1);
		int kind;
		switch (data) {
		case -1: kind = 1; break;
		case 0: kind = 4; break;
		case 1: kind = 5; break;
		case 2: kind = 6; break;
		default: kind = 0; break;
		}
		options.SlotData[row][0] = kind; // 0xA8B3EC on
		options.SlotData[row][1] = side;
		options.SlotData[row][2] = color;
	}

	// The player: colour, start and team, and the player's node.
	int const color = GDlgSupp::SelectedColor(dialog, 0x6A2, -1);
	int const start = GDlgSupp::SelectedStart(dialog, 0x6A3, -1);
	int const team = GDlgSupp::SelectedTeam(dialog, 0x76D, -1);
	session.SetColor(color, true); // 0x69B7E0
	Player_Start(session) = start; // +0x164, 0xA8B39C
	Player_Team(session) = team;   // +0x16C, 0xA8B3A4
	// The node's other bytes are what the allocator held (see FIX
	// SkirmishStartNodeCleared). Modelling: a failed new throws here (the
	// executable skips the node).
	NodeNameType * const node = Fixes::Enabled ? new NodeNameType() : new NodeNameType; // operator new(0x85) 0x7C8E17
	new (node->Address) IPXAddressClass(); // +0x28; 0x53ECB0
	WideChar const * const wide = CharToWideRing(session.Handle); // 0x735120
	std::size_t length = 0;
	for (; (!Fixes::Enabled || length + 1 < sizeof node->Name / sizeof node->Name[0]) && wide[length] != 0; ++length) {
		node->Name[length] = wide[length]; // wcscpy 0x7CA489 (see FIX SkirmishStartNameBound)
	}
	node->Name[length] = 0;
	node->Country = session.idxSide;              // +0x4B from 0xA8B3AC
	node->Color = session.PlayerColor;            // +0x53 from 0xA8B394
	node->StartPoint = Player_Start(session);     // +0x5B
	node->Team = Player_Team(session);            // +0x63
	node->Time = -1;                              // +0x73
	NodeNameType::Array.AddItem(node); // 0xA8DA74, AddItem in line (a node it cannot take is lost)
	session.Process_Random_Assignments(); // 0x69B8C0

	// The sliders and the check boxes into the game's options and the
	// skirmish options; the fixed switches.
	if (void * const speed = Platform::Get_Dialog_Item(dialog, 0x529)) {
		int const position = static_cast<int>(Platform::Send_Message(speed, 0x400, 0, 0)); // TBM_GETPOS
		// LIBRARY Performance (Udo's Revenge): the speed chosen, and the
		// original's setting nearest to it.
		int const value = Library::Points && Library::Performance::Chosen() ? Library::Performance::Select(position)
																			: 6 - position;
		config.GameSpeed = value;                     // 0xA8B268
		GameOptionsClass::Instance.GameSpeed = value; // 0xA8EB60
	}
	if (void * const money = Platform::Get_Dialog_Item(dialog, 0x511)) {
		config.Money = static_cast<int>(Platform::Send_Message(money, 0x400, 0, 0)); // 0xA8B25C
	}
	if (void * const units = Platform::Get_Dialog_Item(dialog, 0x50C)) {
		config.UnitCount = static_cast<int>(Platform::Send_Message(units, 0x400, 0, 0)); // 0xA8B270
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha5 ShowTechLevelSlider (1.08): the tech level's.
		Library::Alpha5::Apply_Tech_Slider(dialog);
	}
	options.GameSpeed = config.GameSpeed;
	options.Credits = config.Money;
	options.UnitCount = config.UnitCount;
	auto checked = [dialog](int box, bool & into) {
		if (void * const window = Platform::Get_Dialog_Item(dialog, box)) {
			into = Platform::Send_Message(window, 0xF0, 0, 0) == 1; // BM_GETCHECK
		}
	};
	checked(0x54E, config.ShortGame);    // 0xA8B262
	checked(0x69A, config.SWAllowed);    // 0xA8B263
	checked(0x69D, config.BuildOffAlly); // 0xA8B264
	checked(0x693, config.MCVRedeploy);  // 0xA8B320
	checked(0x696, config.Crates);       // 0xA8B261
	options.ShortGame = config.ShortGame;
	options.SuperWeaponsAllowed = config.SWAllowed;
	options.BuildOffAlly = config.BuildOffAlly;
	options.MCVRepacks = config.MCVRedeploy;
	options.CratesAppear = config.Crates;
	config.FogOfWar = false;          // 0xA8B31F
	config.BridgeDestruction = true;  // 0xA8B260
	config.HarvesterTruce = false;    // 0xA8B31D
	config.MultiEngineer = false;     // 0xA8B26C
	if constexpr (Library::Points) {
		// LIBRARY Alpha7 ShowMultiEngineerBox (CE): the box's choice.
		Library::Alpha7::Apply_Engineer_Box(dialog, config.MultiEngineer);
	}
	if (PreviewClass * const preview = ModemLobby::Preview) { // 0xAC1154
		delete preview; // 0x6406F0, operator delete 0x7C8B3D
		ModemLobby::Preview = nullptr;
	}
	// The answer stored unchecked (see FIX SkirmishCommandAnswerNull).
	if (!Fixes::Enabled || answer != nullptr) {
		*answer = id;
	}
}

// The map button (0x5AA): the map list dialog run with this dialog hidden;
// see Command.
void Choose_Map(void * dialog)
{
	SessionClass & session = SessionClass::Instance;
	GameOptionsType & config = session.Config;
	int const oldMode = config.MPModeIndex;    // 0xA8B250
	int const oldIndex = config.ScenarioIndex; // 0xA8B254
	// The executable copies the map's file name (0xA8B8E0) and then the map
	// description (0xA8B322, wcscpy) into one stack buffer it never reads.
	OwnerDraw::FadeDialog(dialog);    // 0x608070
	Platform::Show_Window(dialog, 0); // 0x7E1498
	if (NetShare::Map_Dialog(Game::hWnd) == 2) { // 0xB73550; 0x5E68A0: cancelled
		config.MPModeIndex = oldMode;
		config.ScenarioIndex = oldIndex;
		NetShare::Choose_Scenario(oldIndex); // 0x5E7BF0, its answer dropped
		NetShare::Fetch_Preview(dialog);     // 0x5E74E0
		Platform::Show_Window(dialog, 5);
		if (session.MultiMission.Items[config.ScenarioIndex]->Is_Random_Map()) { // 0xA8B8CC; 0x69ADF0
			if (PreviewClass * const old = ModemLobby::Preview) {
				delete old; // 0x6406F0, 0x7C8B3D (the pointer not cleared first)
			}
			Random_Map_Preview(dialog);
			Platform::Invalidate_Rect(dialog, nullptr, 0); // 0x7E149C
		} else {
			NetShare::Fetch_Preview(dialog);
		}
		Platform::Invalidate_Rect(dialog, nullptr, 0);
		return;
	}
	int const players = NetShare::MapPlayerCount(config.ScenarioIndex); // 0x5E6520
	int open = players;
	if (session.MPGameMode->vt_entry_04()) { // 0xA8B23C, slot 1
		int const coop = ScenarioClass::Instance->NumCoopHumanStartSpots; // 0xA8B230, +0x11E4
		if (coop <= players) {
			open = coop;
		}
	}
	GDlgSupp::ResetStartChoices(open);  // 0x4E4FC0
	GDlgSupp::FillStartCombos(dialog);  // 0x4E5310
	GDlgSupp::FillTeamCombos(dialog);   // 0x4E5D60
	SkirmishDialog::Players_Changed(dialog, oldIndex, config.ScenarioIndex); // 0x6ADDF0
	Platform::Show_Window(dialog, 5);
	if (!NetShare::Choose_Scenario(config.ScenarioIndex)) {
		config.ScenarioIndex = oldIndex;
		config.MPModeIndex = oldMode;
		return;
	}
	NetShare::Show_Mode_Name(dialog, MPGameModeClass::Get(config.MPModeIndex)); // 0x5D5F30; 0x5E2EF0
	NetShare::Show_Map_Description(dialog); // 0x5E2F60
	SkirmishDialog::Update_Team_Controls(nullptr); // 0x6ACD60
	if (!session.MultiMission.Items[config.ScenarioIndex]->Is_Random_Map()) {
		NetShare::Fetch_Preview(dialog);
		return;
	}
	if (PreviewClass * const old = ModemLobby::Preview) {
		delete old;
		Random_Map_Preview(dialog);
	} else if (!Fixes::Enabled) {
		// The picture read through the null preview (+0x00; see FIX
		// SkirmishMapNoPreview).
		if (ModemLobby::Preview->ImageSurface == nullptr) {
			NetShare::Fetch_Preview(dialog);
		}
	} else {
		NetShare::Fetch_Preview(dialog);
	}
	Platform::Invalidate_Rect(dialog, nullptr, 0);
}

} // namespace

// gamemd 0x6ACEE0 SkirmishDialog::Command(HWND, int, HWND, int) (?)
void SkirmishDialog::Command(void * dialog, int id, void * control, int code)
{
	(void)control;
	// The start, back and map buttons' work is in Start_Or_Back and
	// Choose_Map above (inline here in the executable).
	// FIX SkirmishStartNameBound: the executable reads the player's name
	// (message 0x4B3) into 20 units it does not clear (garbage C++ cannot
	// reproduce), narrows it into Handle unbounded (0x735090 with -1) and
	// copies Handle widened into the new node's Name unbounded (wcscpy);
	// this clears the units and bounds both copies by the fields.
	// FIX SkirmishStartNodeCleared: the executable leaves the bytes of the
	// new player's node it does not set as the allocator held them
	// (garbage C++ cannot reproduce); this makes them zero.
	// FIX SkirmishCommandAnswerNull: the executable stores the start or
	// back button through the dialog's value unchecked, through null for a
	// dialog without one; this stores nothing then.
	// FIX SkirmishMapNoPreview: after the map list, a random map without a
	// preview makes the executable read the preview's picture through null;
	// this fetches the map's preview then.
	int * const answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474; DWL_USER
	switch (id) {
	case 0x50B: case 0x50E: case 0x516: case 0x51A: case 0x51B: case 0x51C: case 0x51D: // the player combos
		Computer_Choice_Changed(dialog, id); // 0x6ADC20
		Update_Team_Controls(nullptr);       // 0x6ACD60
		return;
	case 0x510: case 0x513: case 0x514: case 0x51E: case 0x51F: case 0x520: case 0x521: case 0x6A1: // the side combos
		GDlgSupp::UpdateSideIcon(dialog, GDlgSupp::RowOfControlA(id)); // 0x4E3830; 0x4E3690
		return;
	case 0x522: case 0x523: case 0x524: case 0x525: case 0x526: case 0x527: case 0x528: case 0x6A2: // the colour combos
		if (code == 1) { // CBN_SELCHANGE
			GDlgSupp::TakeSelectedColor(dialog, id); // 0x4E4C20
		}
		return;
	case 0x6A3: case 0x6A4: case 0x6A5: case 0x6A6: case 0x6A7: case 0x6A8: case 0x6AA: case 0x6AB: // the start combos
		if (code == 1) {
			GDlgSupp::TakeSelectedStart(dialog, id); // 0x4E5700
		}
		return;
	case 0x5AA:
		Choose_Map(dialog);
		return;
	case 0x5C0:
	case 0x617:
		if (code == 0) { // BN_CLICKED
			Start_Or_Back(dialog, id, answer);
		}
		return;
	default:
		return;
	}
}

// gamemd 0x6ACB60 SkirmishDialog::Player_Combo_Of(int) (?)
int SkirmishDialog::Player_Combo_Of(int place)
{
	switch (place) {
	case 0: return 0x50B;
	case 1: return 0x50E;
	case 2: return 0x516;
	case 3: return 0x51A;
	case 4: return 0x51B;
	case 5: return 0x51C;
	case 6: return 0x51D;
	default: return -1; // the sbb/and/add that turns 6 into 0x51D
	}
}

// gamemd 0x6ACBC0 SkirmishDialog::Place_Of_Player_Combo(int) (?)
int SkirmishDialog::Place_Of_Player_Combo(int id)
{
	switch (id) {
	case 0x50B: return 0;
	case 0x50E: return 1;
	case 0x516: return 2;
	case 0x51A: return 3;
	case 0x51B: return 4;
	case 0x51C: return 5;
	case 0x51D: return 6;
	default: return -1;
	}
}

// gamemd 0x6ACC20 SkirmishDialog::Computer_Name(int) (?)
WideChar const * SkirmishDialog::Computer_Name(int data)
{
	switch (data) {
	case -1: return StringTable::LoadString("STT:PlayerNone", nullptr, SkirmishFile, 0x87);     // 0x83FC3C; 0x734E60
	case 2: return StringTable::LoadString("STT:PlayerDumbAI", nullptr, SkirmishFile, 0x89);    // 0x831D0C
	case 1: return StringTable::LoadString("STT:PlayerSmartAI", nullptr, SkirmishFile, 0x8B);   // 0x831CF8
	case 0: return StringTable::LoadString("STT:PlayerGeniusAI", nullptr, SkirmishFile, 0x8D);  // 0x831CE4
	default: return nullptr;
	}
}
