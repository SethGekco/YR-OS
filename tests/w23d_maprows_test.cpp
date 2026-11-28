// The lobby's rows fitted to the chosen map (wave 23a, dialog pass): the
// observers' rows settled (Settle_Observer_Rows), the rows fitted after a
// map change (Fit_Rows_To_Map) and the map list's choice taken
// (Accept_Map_Choice), on the stage of tests/w23d_stage.h with a model of
// the combo and list boxes. The maps are files of the test's own directory
// (four and six players); the LAN packets go to the global channel's real
// queue. The online rows check is WOL::Rows_In_Use (0x7A2800, converted in
// wave 23b), called directly. Expected values by hand from the disassembly.
// VERIFIES 0x5EC030
// VERIFIES 0x5EC3A0
// VERIFIES 0x5E7160
#include "w24m_g1_standins.h"
#include "w24u_b_standins.h"
#include "w23d_stage.h"

#include "drawing/drawing.h"
#include "file/rawfileclass.h"
#include "graphics/surface.h"
#include "ipx/commbufferclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "lobby/lobby.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "session/multimission.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/stringtable.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"

#include <sys/stat.h>
#include <unistd.h>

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
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int Id_Of(void * window)
{
	std::uintptr_t const value = reinterpret_cast<std::uintptr_t>(window);
	return value >= 0x10000 && value < 0x20000 ? static_cast<int>(value - 0x10000) : -0x10000;
}

// A combo or list box: its items' data and the selection.
struct Combo
{
	std::vector<std::intptr_t> Data;
	std::intptr_t Selected = -1;
};

std::map<int, Combo> Combos;

std::intptr_t Combo_Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	Combo & combo = Combos[Id_Of(window)];
	std::intptr_t const index = static_cast<std::intptr_t>(wParam);
	switch (message) {
	case 0x14B: // CB_RESETCONTENT
		combo.Data.clear();
		combo.Selected = -1;
		return 0;
	case 0x143:
	case 0x4C2:
		combo.Data.push_back(0);
		return static_cast<std::intptr_t>(combo.Data.size()) - 1;
	case 0x151:
		if (index >= 0 && index < static_cast<std::intptr_t>(combo.Data.size())) {
			combo.Data[static_cast<std::size_t>(index)] = lParam;
		}
		return 0;
	case 0x146:
		return static_cast<std::intptr_t>(combo.Data.size());
	case 0x150: // CB_GETITEMDATA
	case 0x199: // LB_GETITEMDATA
		return index >= 0 && index < static_cast<std::intptr_t>(combo.Data.size())
			? combo.Data[static_cast<std::size_t>(index)] : -1;
	case 0x147: // CB_GETCURSEL
	case 0x188: // LB_GETCURSEL
		return combo.Selected;
	case 0x14E:
		combo.Selected = index;
		return index;
	default:
		return 0;
	}
}

void Install()
{
	W23dStage::Install();
	W23dStage::Answer = Combo_Answer;
	Combos.clear();
}

void Choose(int id, std::intptr_t data)
{
	Combos[id] = Combo{{data}, 0};
}

std::intptr_t Data(void const * pointer)
{
	return reinterpret_cast<std::intptr_t>(pointer);
}

NodeNameType openSlot{}, closedSlot{}, easySlot{}, normalSlot{}, hardSlot{}, waitingSlot{}, observerSlot{};
NodeNameType me{}, player{}, watcher{};

void Placeholders()
{
	NetShare::OpenSlot = &openSlot;
	NetShare::ClosedSlot = &closedSlot;
	NetShare::EasyAISlot = &easySlot;
	NetShare::NormalAISlot = &normalSlot;
	NetShare::HardAISlot = &hardSlot;
	NetShare::WaitingSlot = &waitingSlot;
	NodeNameType::OpenObserverSlot = &observerSlot;
	watcher.SpectatorFlag = 0xFFFFFFFFu;
}

void Rows(std::vector<NodeNameType *> const & nodes)
{
	for (int row = 0; row < 8; ++row) {
		SessionClass::Instance.PlayerRowNodes[row] = row < static_cast<int>(nodes.size()) ? nodes[static_cast<std::size_t>(row)] : &closedSlot;
	}
}

// The game modes of the test: slots 16, 38 and 47 as set, the others
// counted in the order called.
struct Mode : MPGameModeClass
{
	bool Computers = true;
	int Most = -1;
	bool Observers = false;
	std::vector<std::string> * Calls = nullptr;

	void Note(char const * what)
	{
		if (Calls != nullptr) {
			Calls->push_back(what);
		}
	}
	bool vt_entry_40() override { return Computers; }
	int vt_entry_98() override { return Most; }
	bool vt_entry_BC() override { return Observers; }
	void vt_entry_9C() override { Note("old 9C"); }
	void vt_entry_20() override { Note("20"); }
	void vt_entry_24() override { Note("24"); }
	bool vt_entry_18() override { Note("18"); return true; }
	bool UnfixAlliances() override { Note("7C"); return true; }
	bool vt_entry_60() override { Note("60"); return true; }
};

std::vector<std::string> ModeCalls;
Mode Lan;
Mode Other;

::MultiMission FourMap;
::MultiMission SixMap;

void WriteText(char const * name, char const * text)
{
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(text, static_cast<int>(std::strlen(text)));
	file.Close();
}

void Maps()
{
	SessionClass & session = SessionClass::Instance;
	session.MultiMission.Clear();
	std::strcpy(FourMap.FileName, "w23d_four.map");
	std::memcpy(FourMap.Description, u"Four", sizeof(u"Four"));
	std::strcpy(SixMap.FileName, "w23d_six.map");
	std::memcpy(SixMap.Description, u"Six", sizeof(u"Six"));
	session.MultiMission.AddItem(&FourMap);
	session.MultiMission.AddItem(&SixMap);
}

// The ShowWindow commands sent to control `id`.
std::vector<int> Shows(int id)
{
	std::vector<int> values;
	for (W23dStage::Call const & call : W23dStage::Calls('W')) {
		if (Id_Of(call.Window) == id) {
			values.push_back(static_cast<int>(call.WParam));
		}
	}
	return values;
}

void * Dialog()
{
	return &W23dStage::Windows[0];
}

void TestSettle()
{
	SessionClass & session = SessionClass::Instance;
	Placeholders();
	Maps();
	session.MPGameMode = nullptr;
	int const savedObserver = NetShare::ObserverRow;

	// ObserverRow 0 on a LAN: observers in rows 1 to 7 opened (8 rows).
	Install();
	session.GameMode = 3;
	NetShare::ObserverRow = 0;
	// An empty row (null) only with FIX LobbySettleEmptyObserver (the
	// executable reads its SpectatorFlag through null); a closed one else.
	NodeNameType * const empty = Fixes::Enabled ? nullptr : &closedSlot;
	Rows({&me, &observerSlot, &watcher, &player, empty, &openSlot, &closedSlot, &easySlot});
	NetShare::Settle_Observer_Rows(Dialog());
	Check("settle 0: the observers opened", session.PlayerRowNodes[1] == &openSlot && session.PlayerRowNodes[2] == &openSlot);
	Check("settle 0: the others left (an empty row too with the fix)", session.PlayerRowNodes[3] == &player
		&& session.PlayerRowNodes[4] == empty && session.PlayerRowNodes[5] == &openSlot
		&& session.PlayerRowNodes[6] == &closedSlot && session.PlayerRowNodes[7] == &easySlot);
	W23dStage::Remove();

	// No observer row online, a tournament that does not lock teams: two
	// rows, so an observer in row 3 is closed and one in row 1 opened.
	Install();
	session.GameMode = 4;
	WOL::GameTournament = 1;
	WOL::GameFlags = 0;
	NetShare::ObserverRow = -1;
	Rows({&me, &observerSlot, &player, &watcher});
	NetShare::Settle_Observer_Rows(Dialog());
	Check("settle -1 online: row 1 opened, row 3 closed", session.PlayerRowNodes[1] == &openSlot
		&& session.PlayerRowNodes[3] == &closedSlot && session.PlayerRowNodes[2] == &player);
	WOL::GameTournament = 0;
	W23dStage::Remove();

	// Observer row 5 past a four-player map: a player there is closed, the
	// open observer kept; on the six-player map the player stays.
	Install();
	session.GameMode = 3;
	NetShare::ObserverRow = 5;
	session.Config.ScenarioIndex = 0;
	Rows({&me, &openSlot, &openSlot, &openSlot, &openSlot, &player});
	NetShare::Settle_Observer_Rows(Dialog());
	Check("settle 5 past 4: the player closed", session.PlayerRowNodes[5] == &closedSlot);
	Check("settle 5 past 4: the observer row shown", !Shows(0x416).empty() && Shows(0x416).back() == 5);
	Rows({&me, &openSlot, &openSlot, &openSlot, &openSlot, &observerSlot});
	NetShare::Settle_Observer_Rows(Dialog());
	Check("settle 5 past 4: the open observer kept", session.PlayerRowNodes[5] == &observerSlot);
	Rows({&me, &openSlot, &openSlot, &openSlot, &openSlot, &easySlot});
	NetShare::Settle_Observer_Rows(Dialog());
	Check("settle 5 past 4: a computer closed", session.PlayerRowNodes[5] == &closedSlot);
	session.Config.ScenarioIndex = 1;
	Rows({&me, &openSlot, &openSlot, &openSlot, &openSlot, &player});
	NetShare::Settle_Observer_Rows(Dialog());
	Check("settle 5 within 6: the player kept", session.PlayerRowNodes[5] == &player);
	W23dStage::Remove();

	NetShare::ObserverRow = savedObserver;
	session.GameMode = 0;
}

unsigned char const Net[4] = {1, 2, 3, 4};
unsigned char const NodeA[6] = {10, 11, 12, 13, 14, 15};
unsigned char const NodeB[6] = {20, 21, 22, 23, 24, 25};

void TestFit()
{
	SessionClass & session = SessionClass::Instance;
	Placeholders();
	Maps();
	int const savedObserver = NetShare::ObserverRow;
	session.GameMode = 3;
	Lan.Computers = true;
	Lan.Observers = false;
	Lan.Most = -1;
	Lan.Calls = nullptr;
	session.MPGameMode = &Lan;
	session.Config.ScenarioIndex = 1; // the six-player map is the session's

	// Set up on the four-player map: rows 4 to 7 opened and hidden.
	Install();
	NetShare::ObserverRow = -1;
	NetShare::ShownRows = 3;
	NetShare::ShownExtraRow = 1;
	Rows({&me, &player});
	NetShare::Fit_Rows_To_Map(Dialog(), -1, 0);
	Check("fit -1 to 4: rows 4 to 7 open", session.PlayerRowNodes[4] == &openSlot && session.PlayerRowNodes[7] == &openSlot
		&& session.PlayerRowNodes[3] == &closedSlot && session.PlayerRowNodes[1] == &player);
	Check("fit -1 to 4: row 4 hidden", !Shows(0x415).empty() && Shows(0x415).back() == 0);
	Check("fit -1 to 4: kept", NetShare::ShownRows == 4 && NetShare::ShownExtraRow == 0);

	// Four to six: rows 4 and 5 opened again.
	Combos.clear();
	Choose(0x415, Data(&closedSlot));
	Choose(0x416, Data(&closedSlot));
	session.PlayerRowNodes[4] = &closedSlot;
	session.PlayerRowNodes[5] = &closedSlot;
	W23dStage::Log.clear();
	NetShare::Fit_Rows_To_Map(Dialog(), 0, 1);
	Check("fit 4 to 6: rows 4 and 5 opened", session.PlayerRowNodes[4] == &openSlot && session.PlayerRowNodes[5] == &openSlot);
	Check("fit 4 to 6: rows 4 and 5 shown", !Shows(0x415).empty() && Shows(0x415).back() == 5
		&& !Shows(0x416).empty() && Shows(0x416).back() == 5);
	Check("fit 4 to 6: kept", NetShare::ShownRows == 6 && NetShare::ShownExtraRow == 0);

	// The mode at most five: six to five, row 5 hidden (and open).
	Lan.Most = 5;
	session.PlayerRowNodes[5] = &closedSlot;
	W23dStage::Log.clear();
	NetShare::Fit_Rows_To_Map(Dialog(), 1, 1);
	Check("fit 6 to 5 (the mode's most): row 5 open and hidden", session.PlayerRowNodes[5] == &openSlot
		&& !Shows(0x416).empty() && Shows(0x416).back() == 0);
	Check("fit 6 to 5: kept", NetShare::ShownRows == 5);
	Lan.Most = -1;

	// Observer row 0 with computers offered: the extra row opened past six.
	NetShare::ObserverRow = 0;
	NetShare::ShownRows = 6;
	NetShare::ShownExtraRow = 0;
	Combos.clear();
	Choose(0x417, Data(&closedSlot));
	session.PlayerRowNodes[6] = &closedSlot;
	NetShare::Fit_Rows_To_Map(Dialog(), 1, 1);
	Check("fit 6, observer row 0: row 6 opened", session.PlayerRowNodes[6] == &openSlot);
	Check("fit 6, observer row 0: the extra row kept", NetShare::ShownRows == 6 && NetShare::ShownExtraRow == 1);

	// Set up again with observer row 0: row 0 made the observer's.
	W23dStage::Log.clear();
	NetShare::Fit_Rows_To_Map(Dialog(), -1, 1);
	bool told = false;
	for (W23dStage::Call const & call : W23dStage::Calls('S')) {
		told = told || (Id_Of(call.Window) == 0x411 && call.Message == 0x4F1 && call.WParam == 0 && call.LParam == 1);
	}
	Check("fit set up, observer row 0: row 0's name combo told 0x4F1", told);
	W23dStage::Remove();

	// No observer row and a mode that offers one: row 7 made the
	// observers'; past the session's six rows its open placeholder is
	// closed, and announced ("O7" and the closed placeholder's code).
	{
		IPXGlobalConnClass global{8, 4, 0x300, 0x1234, 0x5555};
		global.Init();
		IPXManagerClass & manager = IPXManagerClass::Instance;
		manager.GlobalChannel = &global;
		manager.IPXStatus = 1;
		manager.Listening = 1;
		IPXAddressClass const a(Net, NodeA, 0);
		IPXAddressClass const b(Net, NodeB, 0);
		std::memcpy(me.Address, &a, 12);
		std::memcpy(player.Address, &b, 12);
		NodeNameType::Array.Clear();
		NodeNameType::Array.AddItem(&me);
		NodeNameType::Array.AddItem(&player);
		std::strcpy(session.Handle, "Host");
		Install();
		NetShare::ObserverRow = -1;
		Lan.Observers = true;
		Rows({&me, &player, &openSlot, &openSlot, &openSlot, &openSlot, &openSlot, &openSlot});
		NetShare::Fit_Rows_To_Map(Dialog(), 1, 1);
		Check("fit, observers offered: observer row 7", NetShare::ObserverRow == 7);
		bool announced = false;
		for (int i = 0; i < global.Queue->SendQueued; ++i) {
			CommBufferClass::SendEntry const * const entry = global.Queue->Get_Send(i);
			char const * const data = entry->Buffer + entry->BufLen - 0x1C7;
			int command;
			std::memcpy(&command, data, sizeof command);
			announced = announced || (command == 0x17 && std::strcmp(data + 0x2F, "O7@Closed@") == 0);
		}
		Check("fit, observers offered: row 7 closed", session.PlayerRowNodes[7] == &closedSlot);
		Check("fit, observers offered: O7@Closed@ sent", announced);
		W23dStage::Remove();
		NodeNameType::Array.Clear();
		manager.GlobalChannel = nullptr;
		manager.IPXStatus = 0;
		manager.Listening = 0;
		manager.SendOverflows = 0;
		Lan.Observers = false;
	}

	NetShare::ObserverRow = savedObserver;
	session.MPGameMode = nullptr;
	session.GameMode = 0;
}

// The hidden surface of the message box's frame.
struct Target : BSurface
{
	Target() : BSurface(32, 20) {}
	bool Fill(unsigned) override { return true; }
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
};

void Frame()
{
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	static RectangleStruct none{0, 0, 0, 0};
	OwnerDraw::MainScreenRect = &none;
	OwnerDraw::SideTopRect = &none;
	OwnerDraw::ButtonBackgroundRect = &none;
	OwnerDraw::SmallButtonAnimRect = &none;
	OwnerDraw::SideBottomRect = &none;
	OwnerDraw::LowerScreenRect = &none;
	OwnerDraw::ButtonBackgroundCount = 0;
	OwnerDraw::FrameLoaded = true;
	static Target hidden;
	DSurface::Hidden = &hidden;
	Game::IsActive = true;
}

// The text sent with 0x4B2 to control `id` (the last).
std::u16string Text_Of(int id)
{
	std::u16string text;
	for (W23dStage::Call const & call : W23dStage::Calls('S')) {
		if (Id_Of(call.Window) == id && call.Message == 0x4B2) {
			text = reinterpret_cast<char16_t const *>(call.LParam);
		}
	}
	return text;
}

int BoxButton = 0;

// The host's lobby (0xBC) and the map list (0x6B) over it; the map and the
// mode chosen in the lists (0x553, 0x6EB); a player in row 5.
void Map_Stage(::MultiMission * map, Mode * mode)
{
	Install();
	UI::OpenDialog(nullptr, 0xBC, Game::hWnd, nullptr, false);
	NetShare::MapDialog = UI::OpenDialog(nullptr, 0x6B, Game::hWnd, nullptr, false);
	Choose(0x553, Data(map));
	Choose(0x6EB, Data(mode));
	Choose(0x416, Data(&player));
	W23dStage::OnPump = [](int) {
		if (!W23dStage::Opened.empty() && W23dStage::Opened.back().Template == 0x120) {
			W23dStage::Press(BoxButton);
		}
	};
}

void TestAccept()
{
	SessionClass & session = SessionClass::Instance;
	Placeholders();
	Maps();
	Frame();
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	int const savedObserver = NetShare::ObserverRow;
	NetShare::ObserverRow = -1;
	session.GameMode = 3;
	session.InLobby = true; // the message box's pump runs the idle work, not the game
	Lan.Calls = &ModeCalls;
	Other.Calls = &ModeCalls;
	Lan.MPModeIndex = 1;
	Other.MPModeIndex = 2;
	Other.UIName = u"Other mode";
	Other.Computers = false;
	session.MPGameMode = &Lan;
	session.Config.ScenarioIndex = 1;
	session.Config.MPModeIndex = 1;

	// Nothing chosen, a map that is none of the session's, no mode.
	Map_Stage(&SixMap, &Other);
	Combos[0x553].Selected = -1;
	Check("accept: no map chosen, false", !NetShare::Accept_Map_Choice(NetShare::MapDialog));
	::MultiMission stray;
	Choose(0x553, Data(&stray));
	Check("accept: not a session map, false", !NetShare::Accept_Map_Choice(NetShare::MapDialog));
	if constexpr (Fixes::Enabled) {
		// FIX LobbyMapNoMode (the executable calls through the null mode).
		Choose(0x553, Data(&FourMap));
		Combos[0x6EB].Selected = -1;
		Check("accept: no mode, false (fix)", !NetShare::Accept_Map_Choice(NetShare::MapDialog));
	}
	Check("accept: nothing changed", session.MPGameMode == &Lan && session.Config.ScenarioIndex == 1);
	W23dStage::Remove();

	// The four-player map with a player in row 5: asked, cancelled.
	Map_Stage(&FourMap, &Other);
	BoxButton = 2;
	ModeCalls.clear();
	Check("accept: row 5 taken, cancelled: false", !NetShare::Accept_Map_Choice(NetShare::MapDialog));
	Check("accept: cancelled, the box with two buttons", W23dStage::Opened.size() == 3
		&& W23dStage::Opened[2].Template == 0x120);
	Check("accept: cancelled, the eject question", Text_Of(0x5B0) == u"MISSING:'GUI:EjectPlayers'"
		&& Text_Of(0x5AE) == u"MISSING:'GUI:Ok'" && Text_Of(2) == u"MISSING:'GUI:Cancel'");
	Check("accept: cancelled, nothing changed", session.MPGameMode == &Lan && session.Config.ScenarioIndex == 1
		&& ModeCalls.empty());
	W23dStage::Remove();

	// The same, OK: the other mode and the four-player map taken.
	Map_Stage(&FourMap, &Other);
	BoxButton = 0x5AE;
	ModeCalls.clear();
	void * const lobby = &W23dStage::Windows[0];
	Check("accept: OK, true", NetShare::Accept_Map_Choice(NetShare::MapDialog));
	Check("accept: OK, the mode and map", session.MPGameMode == &Other && session.Config.ScenarioIndex == 0
		&& session.Config.MPModeIndex == 2);
	Check("accept: OK, the slots in order", ModeCalls == std::vector<std::string>({"old 9C", "20", "24", "18", "7C", "60"}));
	Check("accept: OK, the map list closed", UI::GetTopDialog() == lobby && UI::DialogCount == 1);
	Check("accept: OK, the lobby shows the mode and the map", Text_Of(0x6EC) == u"Other mode" && Text_Of(0x5A8) == u"Four");
	W23dStage::Remove();

	// Online: the WOL check (WOL::Rows_In_Use 0x7A2800, converted in wave
	// 23b) looks at the internet lobby's dialog (0xC2); there is none on
	// this stage, so nobody is put out; the same mode again only runs its
	// slots 9, 6, 31 and 24.
	session.GameMode = 4;
	WOL::GameTournament = 0;
	WOL::GameFlags = 0;
	{
		Check("accept online: no internet lobby dialog", UI::FindDialog(0xC2) == nullptr);
		Map_Stage(&SixMap, &Other);
		ModeCalls.clear();
		Check("accept online: true", NetShare::Accept_Map_Choice(NetShare::MapDialog));
		Check("accept online: no box", W23dStage::Opened.size() == 2);
		Check("accept online: the map; the same mode's slots", session.Config.ScenarioIndex == 1
			&& ModeCalls == std::vector<std::string>({"24", "18", "7C", "60"}));
		W23dStage::Remove();
	}

	NetShare::MapDialog = nullptr;
	Lan.Calls = nullptr;
	Other.Calls = nullptr;
	session.MPGameMode = nullptr;
	session.GameMode = 0;
	session.InLobby = false;
	NetShare::ObserverRow = savedObserver;
	ScenarioClass::Instance = savedScenario;
}

} // namespace

int main()
{
	StringTable::Labels = new CSFLabel[1]; // a loaded table without labels, kept to the end
	StringTable::LabelCount = 0;
	StringTable::ValueCount = 0;
	StringTable::IsLoaded = true;
	mkdir("w23d_maprows.d", 0755);
	if (chdir("w23d_maprows.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	WriteText("w23d_four.map", "[Waypoints]\n0=100\n1=200\n2=300\n3=400\n");
	WriteText("w23d_six.map", "[Waypoints]\n0=100\n1=200\n2=300\n3=400\n4=500\n5=600\n");
	TestSettle();
	TestFit();
	TestAccept();
	SessionClass::Instance.MultiMission.Clear();
	RawFileClass("w23d_four.map").DeleteFile();
	RawFileClass("w23d_six.map").DeleteFile();
	if (chdir("..") != 0) {
		std::printf("FAIL chdir back\n");
		++failures;
	}
	rmdir("w23d_maprows.d");
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w23d_maprows: all passed\n");
	return 0;
}
