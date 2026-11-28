// The lobby leftovers of wave 23a (dialog pass): the session options
// collected from the host's rows (Collect_Session_Options), the rows opened
// again (Open_Rows) and the host's request for acceptance
// (Ask_For_Accept), on the stage of tests/w23d_stage.h with a model of the
// combo boxes. The LAN packets go to the global channel's real queue
// (nothing leaves it), as in tests/w17n_session_test.cpp; the online
// request is WOL::Request_Accept (0x7A2730, converted in wave 23b), called
// directly. Expected values by hand from the disassembly.
// VERIFIES 0x5ED400
// VERIFIES 0x5EBEC0
// VERIFIES 0x5E3630
#include "w23d_stage.h"
#include "w21w_fakes.h"

#include "ipx/commbufferclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "lobby/lobby.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "runtime/pending.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/gdlgsupp.h"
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
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void * Dialog()
{
	return &W23dStage::Windows[0];
}

int Id_Of(void * window)
{
	std::uintptr_t const value = reinterpret_cast<std::uintptr_t>(window);
	return value >= 0x10000 && value < 0x20000 ? static_cast<int>(value - 0x10000) : -0x10000;
}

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
	case 0x150:
		return index >= 0 && index < static_cast<std::intptr_t>(combo.Data.size())
			? combo.Data[static_cast<std::size_t>(index)] : -1;
	case 0x147:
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

// One chosen item: `data` alone in combo `id`, selected.
void Choose(int id, std::intptr_t data)
{
	Combos[id] = Combo{{data}, 0};
}

std::intptr_t Node(NodeNameType * node)
{
	return reinterpret_cast<std::intptr_t>(node);
}

NodeNameType openSlot{}, closedSlot{}, easySlot{}, normalSlot{}, hardSlot{}, waitingSlot{}, observerSlot{};
NodeNameType me{}, player{};

void Standard()
{
	NetShare::OpenSlot = &openSlot;
	NetShare::ClosedSlot = &closedSlot;
	NetShare::EasyAISlot = &easySlot;
	NetShare::NormalAISlot = &normalSlot;
	NetShare::HardAISlot = &hardSlot;
	NetShare::WaitingSlot = &waitingSlot;
	NodeNameType::OpenObserverSlot = &observerSlot;
}

void TestCollect()
{
	SessionClass & session = SessionClass::Instance;
	Standard();
	Install();
	GameOptionsType & config = session.Config;
	config.MPModeIndex = 3;
	config.ScenarioIndex = 4;
	config.GameSpeed = 5;
	config.Money = 6000;
	config.UnitCount = 9;
	config.ShortGame = true;
	config.SWAllowed = false;
	config.BuildOffAlly = true;
	config.MCVRedeploy = false;
	config.Crates = true;
	std::intptr_t const nodes[8] = {0, Node(&openSlot), Node(&closedSlot), Node(&easySlot), Node(&normalSlot),
		Node(&hardSlot), Node(&observerSlot), Node(&player)};
	for (int row = 1; row < 8; ++row) {
		Choose(NetShare::RowControlId(row), nodes[row]);
		Choose(GDlgSupp::ControlAId(row), row % 3);
		Choose(GDlgSupp::ControlBId(row), 10 + row);
	}
	Combos[NetShare::RowControlId(2)].Selected = -1; // no choice: CB_ERR, none, so open
	SessionOptionsClass options;
	options.SlotData[0][0] = 99;
	NetShare::Collect_Session_Options(Dialog(), &options);
	Check("collect: mode and map", options.MPGameMode == 3 && options.ScenIndex == 4);
	int const kinds[8] = {99, 2, 2, 4, 5, 6, 7, 2};
	bool ok = true;
	for (int row = 0; row < 8; ++row) {
		ok = ok && options.SlotData[row][0] == kinds[row];
	}
	Check("collect: the kinds (row 0 left, none and a player open)", ok);
	ok = true;
	for (int row = 1; row < 8; ++row) {
		ok = ok && options.SlotData[row][1] == row % 3 && options.SlotData[row][2] == 10 + row;
	}
	Check("collect: the sides and colours chosen", ok);
	Check("collect: the numbers", options.GameSpeed == 5 && options.Credits == 6000 && options.UnitCount == 9);
	Check("collect: the switches", options.ShortGame && !options.SuperWeaponsAllowed && options.BuildOffAlly
		&& !options.MCVRepacks && options.CratesAppear);
	W23dStage::Remove();
}

// The game over IPX: the global channel's real queue, this computer's
// node and another player's.
unsigned char const Net[4] = {1, 2, 3, 4};
unsigned char const NodeA[6] = {10, 11, 12, 13, 14, 15};
unsigned char const NodeB[6] = {20, 21, 22, 23, 24, 25};

struct Lan
{
	IPXGlobalConnClass Global{8, 4, 0x300, 0x1234, 0x5555};

	Lan()
	{
		Global.Init();
		IPXManagerClass & manager = IPXManagerClass::Instance;
		manager.GlobalChannel = &Global;
		manager.IPXStatus = 1;
		manager.Listening = 1;
		IPXAddressClass const a(Net, NodeA, 0);
		IPXAddressClass const b(Net, NodeB, 0);
		std::memcpy(me.Address, &a, 12);
		std::memcpy(player.Address, &b, 12);
		NodeNameType::Array.Clear();
		NodeNameType::Array.AddItem(&me);
		NodeNameType::Array.AddItem(&player);
	}
	~Lan()
	{
		IPXManagerClass & manager = IPXManagerClass::Instance;
		manager.GlobalChannel = nullptr;
		manager.IPXStatus = 0;
		manager.Listening = 0;
		manager.SendOverflows = 0;
		NodeNameType::Array.Clear();
	}
};

int Read_Int(char const * data)
{
	int value;
	std::memcpy(&value, data, sizeof value);
	return value;
}

void TestOpenRows()
{
	SessionClass & session = SessionClass::Instance;
	Standard();
	Lan lan;
	Install();
	session.GameMode = 3;
	// The computer put back in row 4 asks the session's mode for its team
	// (slot 12, called unchecked: FIX LobbyRowNoMode guards it).
	struct OpenMode : MPGameModeClass
	{
	} mode;
	session.MPGameMode = &mode;
	int const savedObserver = NetShare::ObserverRow;
	NetShare::ObserverRow = 5;
	for (NodeNameType *& node : session.PlayerRowNodes) {
		node = &openSlot;
	}
	session.PlayerRowNodes[0] = &me;
	Choose(0x412, Node(&player));      // row 1: a player, kept
	Choose(0x413, Node(&closedSlot));  // row 2: closed, opened
	Choose(0x414, Node(&waitingSlot)); // row 3: waiting, opened
	Choose(0x415, Node(&easySlot));    // row 4: a computer, kept
	Choose(0x416, Node(&closedSlot));  // row 5: the observer row, left
	Choose(0x417, -1);                 // row 6: none, opened
	session.PlayerRowNodes[2] = &closedSlot;
	session.PlayerRowNodes[3] = &waitingSlot;
	session.PlayerRowNodes[5] = &closedSlot;
	session.PlayerRowNodes[6] = &closedSlot;
	NetShare::Open_Rows(Dialog(), 1, 6);
	Check("open: the player kept", session.PlayerRowNodes[1] == &player);
	Check("open: closed and waiting rows opened", session.PlayerRowNodes[2] == &openSlot
		&& session.PlayerRowNodes[3] == &openSlot);
	Check("open: the computer kept", session.PlayerRowNodes[4] == &easySlot);
	Check("open: the observer row left", session.PlayerRowNodes[5] == &closedSlot);
	Check("open: no choice, opened", session.PlayerRowNodes[6] == &openSlot);
	Check("open: row 7 untouched", session.PlayerRowNodes[7] == &openSlot);
	NetShare::ObserverRow = savedObserver;
	session.MPGameMode = nullptr;
	W23dStage::Remove();
}

void TestAskForAccept()
{
	SessionClass & session = SessionClass::Instance;
	std::strcpy(session.Handle, "Host");
	{
		Lan lan;
		session.GameMode = 3;
		NetShare::Ask_For_Accept();
		CommBufferClass::SendEntry const * const sent = lan.Global.Queue->Get_Send(0);
		Check("accept: one packet, to the other node", lan.Global.Queue->SendQueued == 1 && sent != nullptr
			&& sent->BufLen == 0x10 + 0x1C7);
		if (sent != nullptr) {
			char const * const data = sent->Buffer + 0x10;
			Check("accept: command 0x28 and the name", Read_Int(data) == 0x28 && std::strcmp(data + 4, "Host") == 0);
		}
	}
	{
		// Online: WOL::Request_Accept (0x7A2730, converted in wave 23b)
		// asks the chat object for the public game options "G".
		W21w::Chat chat;
		session.GameMode = 4;
		NetShare::Ask_For_Accept();
		Check("accept: online, the WOL request", chat.PublicOptions == std::vector<std::string>({"G"}));
		session.GameMode = 5;
		NetShare::Ask_For_Accept();
		Check("accept: skirmish, nothing", chat.PublicOptions.size() == 1);
	}
	{
		// Without a chat object nothing is asked (and nothing breaks).
		session.GameMode = 4;
		NetShare::Ask_For_Accept();
	}
	session.GameMode = 0;
}

} // namespace

int main()
{
	StringTable::Labels = new CSFLabel[1]; // a loaded table without labels, kept to the end
	StringTable::LabelCount = 0;
	StringTable::ValueCount = 0;
	StringTable::IsLoaded = true;
	TestCollect();
	TestOpenRows();
	TestAskForAccept();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w23d_lobby: all passed\n");
	return 0;
}
