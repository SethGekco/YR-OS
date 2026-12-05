// Wave 26 (w26a13, middle range): the lobby's small helpers no caller
// reaches. The most rows with and without the observer row
// (NetShare::Most_Rows, Most_Rows_With_Observer), a name compared with
// Game::NetworkText (IsNetworkName), the placeholders' difficulty, kind
// and node (AIDifficulty, SlotKind, SlotNode), a combo's item chosen by its
// data (Select_Item_Data), a map's description shown by index
// (Show_Mission_Description), the message box's procedure
// (Message_Box_Proc, marked in this wave), the narrow name CRC
// (Game::Name_CRC) and the modes' combo (MPGameModeClass::FillModeCombo).
// Expected values by hand from the disassembly; the CRCs from Add_CRC's
// formula by hand. The dialog's controls are stand-ins: GetDlgItem answers
// 0x10000 + the id.
// VERIFIES 0x5E6440
// VERIFIES 0x5E6470
// VERIFIES 0x5E8720
// VERIFIES 0x5E94A0
// VERIFIES 0x5E97A0
// VERIFIES 0x5E9800
// VERIFIES 0x5E9AA0
// VERIFIES 0x5E2F20
// VERIFIES 0x5E2E40
// VERIFIES 0x5DAB80
// VERIFIES 0x5D6000
#include "game/game.h"
#include "game/globals.h"
#include "lobby/lobby.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "session/framecrc.h"
#include "session/multimission.h"
#include "session/netsharelobby.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/netshare.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

char dialogWindow = 0;
void * const Dialog = &dialogWindow;

void * WindowOf(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

int IdOf(void * window)
{
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(window)) - 0x10000;
}

std::map<int, std::vector<std::intptr_t>> Combos; // each item's data
std::map<int, std::intptr_t> CurSel;
std::vector<std::string> Events;
std::map<int, WideChar const *> Texts;
std::vector<std::u16string> Added;

void Install()
{
	Platform::DialogItemHandler = [](void *, int id) { return WindowOf(id); };
	Platform::ShowWindowHandler = [](void * window, int command) {
		Events.push_back("show " + std::to_string(IdOf(window)) + " " + std::to_string(command));
		return 1;
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		int const id = window == Dialog ? 0 : IdOf(window);
		std::vector<std::intptr_t> & items = Combos[id];
		switch (message) {
		case 0x14B: // CB_RESETCONTENT
			items.clear();
			CurSel[id] = -1;
			return 0;
		case 0x144: // CB_DELETESTRING
			if (wParam < items.size()) {
				items.erase(items.begin() + static_cast<std::ptrdiff_t>(wParam));
			}
			return 0;
		case 0x143: // CB_ADDSTRING
			Events.push_back("add " + std::to_string(wParam));
			Added.push_back(reinterpret_cast<WideChar const *>(lParam));
			items.push_back(0);
			return static_cast<std::intptr_t>(items.size()) - 1;
		case 0x151: // CB_SETITEMDATA
			if (wParam < items.size()) {
				items[wParam] = lParam;
			}
			return 0;
		case 0x146: // CB_GETCOUNT
			return static_cast<std::intptr_t>(items.size());
		case 0x150: // CB_GETITEMDATA
			return wParam < items.size() ? items[wParam] : -1;
		case 0x14E: // CB_SETCURSEL
			CurSel[id] = static_cast<std::intptr_t>(wParam);
			return 0;
		case 0x4B2:
			Texts[id] = reinterpret_cast<WideChar const *>(lParam);
			return 0;
		default:
			return 0;
		}
	};
}

void Test_Rows()
{
	SessionClass & session = SessionClass::Instance;
	int const savedMode = session.GameMode;
	struct Case
	{
		int GameMode;
		int Tournament;
		unsigned Flags;
		int Most;
		int WithObserver;
	};
	Case const cases[] = {
		{3, 1, 0x100, 8, 8},
		{4, 0, 0, 6, 6},
		{4, 1, 0, 2, 3},
		{4, 1, 0x100, 6, 6},
		{4, 0, 0x100, 6, 6},
	};
	for (Case const & c : cases) {
		session.GameMode = c.GameMode;
		WOL::GameTournament = c.Tournament;
		WOL::GameFlags = c.Flags;
		std::string const what = "rows: mode " + std::to_string(c.GameMode) + " tournament "
			+ std::to_string(c.Tournament) + " flags " + std::to_string(c.Flags);
		Check(what.c_str(), NetShare::Most_Rows() == c.Most && NetShare::Most_Rows_With_Observer() == c.WithObserver);
	}
	WOL::GameTournament = 0;
	WOL::GameFlags = 0;
	session.GameMode = savedMode;
}

void Test_Names()
{
	std::u16string const name = u"Player";
	std::memcpy(Game::NetworkText, name.c_str(), (name.size() + 1) * sizeof(WideChar));
	Check("network name: same", NetShare::IsNetworkName(u"Player"));
	Check("network name: case counts", !NetShare::IsNetworkName(u"PLAYER"));
	Check("network name: longer", !NetShare::IsNetworkName(u"Players"));
	Game::NetworkText[0] = 0;

	// Add_CRC: crc * 2 + its top bit + the value. "ab" upper cased: 65,
	// then 65 * 2 + 66.
	Check("crc: upper cased", Game::Name_CRC("ab") == 196u && Game::Name_CRC("AB") == 196u);
	Check("crc: as the wide one", Game::Name_CRC("Name1") == Game::Name_CRC(u"Name1"));
	Check("crc: empty", Game::Name_CRC("") == 0u);
	// A byte above 0x7F is sign-extended (movsx): 0xE9 is -23.
	Check("crc: signed byte", Game::Name_CRC("\xE9") == 0xFFFFFFE9u);
	// 0x7B ('{') is not a letter: kept.
	Check("crc: not a letter", Game::Name_CRC("{") == 0x7Bu);
}

void Test_Slots()
{
	NodeNameType nodes[7] = {};
	NodeNameType other = {};
	NetShare::OpenSlot = &nodes[0];
	NetShare::ClosedSlot = &nodes[1];
	NetShare::EasyAISlot = &nodes[2];
	NetShare::NormalAISlot = &nodes[3];
	NetShare::HardAISlot = &nodes[4];
	NetShare::WaitingSlot = &nodes[5];
	NodeNameType * const savedObserver = NodeNameType::OpenObserverSlot;
	NodeNameType::OpenObserverSlot = &nodes[6];
	struct Case
	{
		NodeNameType * Node;
		int Difficulty;
		int Kind;
	};
	Case const cases[] = {
		{&nodes[0], -1, 2}, {&nodes[1], -1, 3}, {&nodes[2], 2, 4}, {&nodes[3], 1, 5}, {&nodes[4], 0, 6},
		{&nodes[5], -1, 2}, {&nodes[6], -1, 7}, {&other, -1, 2}, {nullptr, -1, 2},
	};
	int i = 0;
	for (Case const & c : cases) {
		std::string const what = "slot case " + std::to_string(i++);
		Check(what.c_str(), NetShare::AIDifficulty(c.Node) == c.Difficulty && NetShare::SlotKind(c.Node) == c.Kind);
	}
	NodeNameType * const kinds[] = {nullptr, nullptr, &nodes[0], &nodes[1], &nodes[2], &nodes[3], &nodes[4], &nodes[6],
		nullptr};
	for (int kind = 0; kind < 9; ++kind) {
		Check(("slot node " + std::to_string(kind)).c_str(), NetShare::SlotNode(kind) == kinds[kind]);
	}
	Check("slot node -1", NetShare::SlotNode(-1) == nullptr);
	NetShare::OpenSlot = NetShare::ClosedSlot = NetShare::EasyAISlot = nullptr;
	NetShare::NormalAISlot = NetShare::HardAISlot = NetShare::WaitingSlot = nullptr;
	NodeNameType::OpenObserverSlot = savedObserver;
}

void Test_Select()
{
	Combos[0x411] = {5, 7, 9, 7};
	CurSel[0x411] = -1;
	Events.clear();
	NetShare::Select_Item_Data(Dialog, 0x411, 7);
	Check("select: the first with the data", CurSel[0x411] == 1);
	Check("select: hidden, then shown", Events.size() == 2 && Events[0] == "show 1041 0" && Events[1] == "show 1041 5");
	CurSel[0x411] = -1;
	NetShare::Select_Item_Data(Dialog, 0x411, 8);
	Check("select: none, nothing", CurSel[0x411] == -1);
	Combos[0x411].clear();
}

void Test_Description()
{
	SessionClass & session = SessionClass::Instance;
	int const count = session.MultiMission.Count;
	::MultiMission * const mission = new ::MultiMission();
	mission->Description[0] = u'M';
	mission->Description[1] = 0;
	session.MultiMission.AddItem(mission);
	session.MultiMission.AddItem(nullptr);
	Texts.clear();
	NetShare::Show_Mission_Description(Dialog, count);
	Check("description: shown", Texts.count(0x5A8) == 1 && Texts[0x5A8] == mission->Description);
	Texts.clear();
	NetShare::Show_Mission_Description(Dialog, count + 1);
	NetShare::Show_Mission_Description(Dialog, count + 2);
	NetShare::Show_Mission_Description(Dialog, -1);
	Check("description: null, past and negative show nothing", Texts.empty());
	session.MultiMission.Count = count;
	delete mission;
}

void Test_Message_Box_Proc()
{
	Check("box proc: erase", NetShare::Message_Box_Proc(Dialog, 0x14, 0, 0) == 1);
	Check("box proc: button 3", NetShare::Message_Box_Proc(Dialog, 0x111, 3, 0) == 0);
	Check("box proc: button 0", NetShare::Message_Box_Proc(Dialog, 0x111, 0, 0) == 0);
	Check("box proc: button 8", NetShare::Message_Box_Proc(Dialog, 0x111, 8, 0) == 0);
	Check("box proc: other", NetShare::Message_Box_Proc(Dialog, 0x200, 0, 0) == 0);
}

struct Mode : MPGameModeClass
{
	bool Slot16 = true;
	bool vt_entry_40() override { return Slot16; }
	int Most = -1;
	int Slot11 = -2;
	int Slot12 = -2;
	int Calls11 = 0;

	int vt_entry_98() override { return Most; }
	int vt_entry_2C() override
	{
		++Calls11;
		return Slot11;
	}
	int vt_entry_30() override { return Slot12; }
	int FirstValidMapIndex() override { return 0; }
	void PopulateTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void DrawTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void PopulateTeamDropdownForPlayer(void *, int) override {}
	int RandomHumanCountryIndex() override { return 0; }
	bool StartingPositionsToHouseBaseCells(char) override { return false; }
	bool StartingPositionsToHouseBaseCells2(bool) override { return false; }
	bool AllyTeams() override { return false; }
	void CreateMPTeams(DynamicVectorClass<MPTeam *> *) override {}
	bool SpawnBaseUnits(HouseClass *, unsigned) override { return false; }
	bool GenerateStartingUnits(HouseClass *, int &) override { return false; }
};

void Test_Mode_Combo()
{
	SessionClass & session = SessionClass::Instance;
	int const savedMode = session.GameMode;
	DynamicVectorClass<MPGameModeClass *> & list = *MPGameModeClass::ModeList();
	int const count = list.Count;
	Mode * const first = new Mode;
	Mode * const second = new Mode;
	Mode * const third = new Mode;
	first->MPModeIndex = 1;
	second->MPModeIndex = 2;
	third->MPModeIndex = 3;
	second->Slot16 = false;
	list.AddItem(first);
	list.AddItem(second);
	list.AddItem(third);
	void * const combo = WindowOf(0x6EB);
	Combos[0x6EB] = {1, 2};
	session.GameMode = 3;
	Events.clear();
	Added.clear();
	MPGameModeClass::FillModeCombo(combo, 2);
	std::vector<std::intptr_t> & items = Combos[0x6EB];
	Check("modes: all added after the old ones", static_cast<int>(items.size()) == count + 3
		&& items[count] == reinterpret_cast<std::intptr_t>(first)
		&& items[count + 2] == reinterpret_cast<std::intptr_t>(third));
	Check("modes: the second selected", CurSel[0x6EB] == count + 1);
	bool zero = true;
	for (std::string const & event : Events) {
		zero = zero && (event.rfind("add ", 0) != 0 || event == "add 0");
	}
	Check("modes: added with wParam 0", zero);
	session.GameMode = 5;
	CurSel[0x6EB] = -1;
	MPGameModeClass::FillModeCombo(combo, 2);
	Check("modes: mode 5, the second left out", static_cast<int>(items.size()) == count + 2
		&& items[count + 1] == reinterpret_cast<std::intptr_t>(third) && CurSel[0x6EB] == -1);
	list.Count = count;
	session.GameMode = savedMode;
	Combos[0x6EB].clear();
}

} // namespace

int main()
{
	Install();
	Test_Rows();
	Test_Names();
	Test_Slots();
	Test_Select();
	Test_Description();
	Test_Message_Box_Proc();
	Test_Mode_Combo();
	Platform::DialogItemHandler = nullptr;
	Platform::ShowWindowHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	if (failures == 0) {
		std::printf("w26a13_netrows: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
