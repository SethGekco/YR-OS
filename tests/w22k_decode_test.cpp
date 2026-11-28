// Wave 22a (lobby pass): the lobby's decoder of the option lines the other
// players send (NetShare::Decode_Game_Options, 0x5E3D10): each kind of
// line ('Z' NAT, 'W' waypoints, 'O' observer row, 'A' accept, 'C'
// campaign, 'G', 'K' map status, 'P' pings, the drop while muted) and the
// full options line (same scenario, a new one answered K2, K1 and K0, a
// line cut short).
//
// Expected values by hand from the disassembly. The WOL list's accept
// (0x77E900) and the description's unpacking (0x7B83E0, the map
// description "New" packed by Wstring::PackedFromWide in the lines) are
// the WOL pass's real ones since wave 22w. The dialog's controls are
// stand-ins (GetDlgItem answers 0x10000 + the id; the dialog itself is
// "dialog"); the messages the decoder sends are followed through an event
// list. The answers K0/K1/K2 go out through a LAN channel stand-in.
// VERIFIES 0x5E3D10
#include "w24m_g1_standins.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "lobby/lobby.h"
#include "lobby/lobbydecode.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/wstring.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/netshare.h"
#include "ui/ui.h"
#include "wol/channelusers.h"
#include "wol/eventsinks.h"
#include "wol/gamestart.h"
#include "wol/lists.h"
#include "wol/options.h"

#include "w19n_fakechat.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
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

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

std::vector<std::string> Events;

bool Has(std::string const & event)
{
	for (std::string const & line : Events) {
		if (line == event) {
			return true;
		}
	}
	return false;
}

bool Has_Prefix(std::string const & prefix)
{
	for (std::string const & line : Events) {
		if (line.compare(0, prefix.size(), prefix) == 0) {
			return true;
		}
	}
	return false;
}

// --- the dialog's controls ----------------------------------------------------

char dialogWindow = 0;
void * const Dialog = &dialogWindow;

void * WindowOf(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

std::string Name_Of(void * window)
{
	if (window == Dialog) {
		return "dialog";
	}
	return std::to_string(static_cast<int>(reinterpret_cast<std::uintptr_t>(window)) - 0x10000);
}

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; text != nullptr && *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

std::string Narrow(unsigned short const * text)
{
	return Narrow(reinterpret_cast<WideChar const *>(text));
}

std::map<std::string, std::vector<std::intptr_t>> Combos;
std::map<std::string, std::intptr_t> CurSel;

void Install()
{
	Platform::DialogItemHandler = [](void *, int id) { return WindowOf(id); };
	Platform::ShowWindowHandler = [](void * window, int command) {
		Events.push_back("show " + Name_Of(window) + " " + std::to_string(command));
		return 1;
	};
	Platform::EnableWindowHandler = [](void * window, int enable) {
		Events.push_back("enable " + Name_Of(window) + " " + std::to_string(enable));
		return 0;
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		std::string const id = Name_Of(window);
		std::vector<std::intptr_t> & items = Combos[id];
		switch (message) {
		case 0x14B: // CB_RESETCONTENT
			items.clear();
			CurSel[id] = -1;
			return 0;
		case 0x4C2:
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
		case 0x147: // CB_GETCURSEL
		case 0x188: // LB_GETCURSEL
			return CurSel.count(id) != 0 ? CurSel[id] : -1;
		case 0x4B2:
			Events.push_back("text " + id + " " + Narrow(reinterpret_cast<WideChar const *>(lParam)));
			return 0;
		case 0x1A1: // LB_GETITEMHEIGHT: an item taller than the box (w24m_g1_standins.h)
			return 1000;
		case 0x49D:
		case 0x4F1:
			Events.push_back("msg " + id + " " + std::to_string(message) + " " + std::to_string(wParam) + " "
				+ std::to_string(lParam));
			return 0;
		default:
			return 0;
		}
	};
	// The chat output's rectangle (List_Add_Text fits the line into it; the
	// default build reads it unchecked).
	Platform::WindowRectHandler = [](void * window, LTRBStruct * rect) {
		if (window != WindowOf(0x53F)) {
			return 0;
		}
		*rect = LTRBStruct{0, 0, 400, 100};
		return 1;
	};
	Platform::InvalidateRectHandler = [](void * window, void const *, int) {
		Events.push_back("redraw " + Name_Of(window));
		return 1;
	};
}

// The dialog pushed with `value` alone on the dialog stack (0: none).
void Push(int value)
{
	UI::DialogCount = value != 0 ? 1 : 0;
	UI::DialogStack[0] = UI::DialogStackEntry{value != 0 ? Dialog : nullptr, value};
	UI::TopDialog = value != 0 ? Dialog : nullptr;
	UI::TopDialogValue = value;
}

// --- the game mode ----------------------------------------------------------

struct Mode : MPGameModeClass
{
	std::vector<std::string> Calls;

	// Slots 22, 23 and 29 take their pointers (wave 22b): the tokens, the
	// two score lines and the rest of the line are recorded.
	bool vt_entry_58(int index, DynamicVectorClass<int> list, char * player2, char * player1) override
	{
		std::string call = "maps " + std::to_string(index);
		for (int i = 0; i < list.Count; ++i) {
			call += " " + std::to_string(list.Items[i]);
		}
		call += std::string(" ") + player2 + " " + player1;
		Calls.push_back(call);
		return true;
	}
	bool vt_entry_5C(int first, int second, CampaignScoreType * scores) override
	{
		std::string call = "scores " + std::to_string(first) + " " + std::to_string(second);
		for (int line = 0; line < 2; ++line) {
			call += " [" + std::to_string(scores[line].Kills[0]) + " " + std::to_string(scores[line].Built[0]) + " "
				+ std::to_string(scores[line].Lost[0]) + " " + std::to_string(scores[line].Score[0]) + "]";
		}
		Calls.push_back(call);
		return true;
	}
	void vt_entry_74(int digit, char * text) override { Calls.push_back("text " + std::to_string(digit) + " " + text); }
	void vt_entry_20() override { Calls.push_back("chosen"); }
	void vt_entry_24() override { Calls.push_back("new map"); }
	void vt_entry_9C() override { Calls.push_back("left"); }
	bool UnfixAlliances() override
	{
		Calls.push_back("unfix");
		return true;
	}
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

void Drop(MPGameModeClass * mode)
{
	DynamicVectorClass<MPGameModeClass *> & list = *MPGameModeClass::ModeList();
	list.RemoveItem(list.FindItemIndex(mode));
}

// --- the LAN channel ------------------------------------------------------------

struct Channel : IPXGlobalConnClass
{
	Channel() : IPXGlobalConnClass(4, 4, 0x200, 0xAA04, 0x2222) {}

	int Send_Packet(void const * buf, int buflen, IPXAddressClass const *, int, unsigned short, int) override
	{
		char const * const bytes = static_cast<char const *>(buf);
		int command = 0;
		std::memcpy(&command, bytes, sizeof command);
		if (command == 0x17 && buflen == 0x1C7) {
			Texts.push_back(bytes + 0x2F);
		}
		return 1;
	}

	std::vector<std::string> Texts;
};

// --- the rows -----------------------------------------------------------------

NodeNameType me{};
NodeNameType amy{};
NodeNameType bob{};
NodeNameType zed{}; // an observer (SpectatorFlag -1)
NodeNameType placeholders[7]{};

void Name(NodeNameType & node, char const * name)
{
	node = NodeNameType{};
	for (int i = 0; name[i] != 0; ++i) {
		node.Name[i] = static_cast<WideChar>(name[i]);
	}
	node.InitialCountry = -1;
}

void Standard()
{
	SessionClass & session = SessionClass::Instance;
	NetShare::OpenSlot = &placeholders[0];
	NetShare::ClosedSlot = &placeholders[1];
	NetShare::EasyAISlot = &placeholders[2];
	NetShare::NormalAISlot = &placeholders[3];
	NetShare::HardAISlot = &placeholders[4];
	NetShare::WaitingSlot = &placeholders[5];
	NodeNameType::OpenObserverSlot = &placeholders[6];
	Name(me, "me");
	Name(amy, "amy");
	Name(bob, "bob");
	Name(zed, "zed");
	zed.SpectatorFlag = 0xFFFFFFFFu;
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&me);
	NodeNameType::Array.AddItem(&bob);
	NodeNameType::Array.AddItem(&amy);
	NodeNameType::Array.AddItem(&zed);
	// The empty rows hold the closed placeholder, as in the game (the
	// rows are read through, RowIsSettled from ShowAcceptMarks among the
	// readers).
	for (NodeNameType *& node : session.PlayerRowNodes) {
		node = NetShare::ClosedSlot;
	}
	session.PlayerRowNodes[0] = &me;
	session.PlayerRowNodes[1] = &amy;
	session.PlayerRowNodes[2] = &bob;
	session.OwnRow = 0;
	session.GameMode = 0;
	std::strcpy(session.Handle, "me");
	WOL::Chat = nullptr;
	WOL::ChatMuted = false;
	WOL::GamePhase = 0;
	NetShare::ObserverRow = -1;
	Combos.clear();
	CurSel.clear();
	Events.clear();
	Push(0);
}

bool Decode(char const * text, char const * sender = "bob")
{
	Events.clear();
	return NetShare::Decode_Game_Options(text, sender);
}

// --- the kinds of line -----------------------------------------------------------

void Test_NAT()
{
	Standard();
	SessionClass & session = SessionClass::Instance;
	// The WOL helpers read every row (open rows hold OpenSlot in a game).
	for (int row = 3; row < 8; ++row) {
		session.PlayerRowNodes[row] = NetShare::OpenSlot;
	}
	// "Z2": the port bob asks for, its low word (70000 = 0x11170 -> 0x1170).
	WOL::Set_Row_Send_Port(2, 0);
	Check("Z2 answer", !Decode("Z270000"));
	CheckIs("Z2 port of bob's row", WOL::Row_Send_Port(2), 0x1170);
	// "Z1<state><to>": the pair (bob's row 2, amy's row 1) gets state 3 on
	// bob's side (the pair's first).
	session.unknown_2E14 = 1;
	session.unknown_2A14[0] = 2;
	session.unknown_2A14[1] = 1;
	session.unknown_2C14[0] = -1;
	session.unknown_2C14[1] = -1;
	Check("Z1 answer", !Decode("Z13amy"));
	CheckIs("Z1 bob's side", session.unknown_2C14[0], 3);
	CheckIs("Z1 amy's side", session.unknown_2C14[1], -1);
	session.unknown_2E14 = 0;
	// "Z3": not the channel's host (no users): the label shown with the
	// text, the preview hidden; nothing without the Internet lobby.
	Push(0xC9);
	Check("Z3 answer", !Decode("Z3"));
	Check("Z3 label shown", Has("show 1823 1"));
	Check("Z3 preview hidden", Has("show 1128 0"));
	Check("Z3 label text", Has_Prefix("text 1823 "));
	// 'Z' lines pass while muted.
	session.GameMode = 4;
	WOL::ChatMuted = true;
	WOL::Set_Row_Send_Port(2, 0);
	Decode("Z2123");
	CheckIs("Z2 while muted", WOL::Row_Send_Port(2), 123);
}

std::string Waypoints(int numbers)
{
	std::string line = "W100,80,10,12,4";
	int values[32];
	for (int i = 0; i < 8; ++i) {
		values[i * 4] = 1000 + i;
		values[i * 4 + 1] = 2000 + i;
		values[i * 4 + 2] = 30 + i;
		values[i * 4 + 3] = 40 + i;
	}
	for (int i = 0; i < numbers; ++i) {
		line += "," + std::to_string(values[i]);
	}
	return line;
}

void Test_Waypoints_And_Mute(ScenarioClass & scenario)
{
	Standard();
	SessionClass & session = SessionClass::Instance;
	Push(0xBD);
	scenario.Width = 0;
	// Dropped in an Internet game while muted or in a game phase.
	session.GameMode = 4;
	WOL::ChatMuted = true;
	Decode(Waypoints(32).c_str());
	CheckIs("W while muted", scenario.Width, 0);
	WOL::ChatMuted = false;
	WOL::GamePhase = 1;
	Decode(Waypoints(32).c_str());
	CheckIs("W in a game phase", scenario.Width, 0);
	// Muted but not an Internet game: taken.
	session.GameMode = 0;
	WOL::ChatMuted = true;
	WOL::GamePhase = 0;
	// One number short: nothing stored, no repaint.
	Check("W short answer", !Decode(Waypoints(31).c_str()));
	CheckIs("W short width", scenario.Width, 0);
	Check("W short no repaint", Events.empty());
	Check("W answer", !Decode(Waypoints(32).c_str()));
	CheckIs("W width", scenario.Width, 100);
	CheckIs("W height", scenario.Height, 80);
	CheckIs("W start x", scenario.StartX, 10);
	CheckIs("W start y", scenario.StartY, 12);
	CheckIs("W points", scenario.NumberStartingPoints, 4);
	CheckIs("W point 0 x", scenario.StartingPoints[0].X, 1000);
	CheckIs("W point 7 y", scenario.StartingPoints[7].Y, 2007);
	CheckIs("W cell 3 x", scenario.HouseHomeCells[3].X, 33);
	CheckIs("W cell 7 y", scenario.HouseHomeCells[7].Y, 47);
	Check("W repaint", Events == std::vector<std::string>{"redraw dialog"});
}

void Test_Accept_Status_Guest()
{
	Standard();
	SessionClass & session = SessionClass::Instance;
	// 'A' on the LAN: bob's accept mark.
	bob.unknown_int_77 = 0;
	Check("A answer", !Decode("A1"));
	CheckIs("A bob's mark", bob.unknown_int_77, 1);
	// 'A' online: the WOL list's (WOL::Set_User_Accepted 0x77E900, real
	// since wave 22w) with the sender's name: the user of the name without
	// case (WOL::Users, _strcmpi) gets his seat's mark, the node whose
	// name lowered is the name lowered its +0x77 (no lobby up: the lists'
	// refresh finds nothing; not hosting: no game start).
	W19nFakeChat chat;
	WOL::Chat = &chat;
	WOL::TUser user{};
	std::strcpy(user.name, "bob");
	WOL::Users.Insert(user, 0);
	WOL::GameSeats[0].Accepted = 7;
	amy.unknown_int_77 = 5;
	Decode("A0", "BOB");
	CheckIs("A online: the user's seat", WOL::GameSeats[0].Accepted, 0);
	CheckIs("A online: bob's mark", bob.unknown_int_77, 0);
	CheckIs("A online: amy's mark kept", amy.unknown_int_77, 5);
	Check("A online: no game start", !WOL::GameStartSent);
	WOL::Users.Clear();
	WOL::GameSeats[0].Accepted = 0;
	WOL::Chat = nullptr;
	// 'K': bob's map status, with the LAN host's dialog.
	Push(0xC2);
	bob.unknown_int_7F = 7;
	Decode("K1");
	CheckIs("K1 bob's status", bob.unknown_int_7F, 1);
	Push(0xC9);
	Decode("K0");
	CheckIs("K without 0xC2 or 0xBC", bob.unknown_int_7F, 1);
	// 'G': only with the Internet lobby.
	Push(0xBC);
	session.unknown_2878 = false;
	Decode("G");
	Check("G without 0xC9", !session.unknown_2878);
	Push(0xC9);
	Decode("G");
	Check("G with 0xC9", session.unknown_2878);
	session.unknown_2878 = false;
}

void Test_Pings()
{
	Standard();
	SessionClass & session = SessionClass::Instance;
	for (int & ping : WOL::RowPings) {
		ping = -1;
	}
	Decode("P00bob,120,amy,350,");
	CheckIs("P outside an Internet game", WOL::RowPings[2], -1);
	session.GameMode = 4;
	Check("P answer", !Decode("P00bob,120,amy,350,"));
	CheckIs("P bob", WOL::RowPings[2], 120);
	CheckIs("P amy", WOL::RowPings[1], 350);
	CheckIs("P me", WOL::RowPings[0], -1);
	Decode("P00amy,77");
	CheckIs("P last entry without a comma", WOL::RowPings[1], 77);
}

void Test_Campaign()
{
	Standard();
	Mode mode;
	mode.MPModeIndex = 1;
	MPGameModeClass::ModeList()->AddItem(&mode);
	// Modes 0 (none) and 1 asked; up to ten map numbers, ended by -1.
	Check("C0 answer", !Decode("C05,6,7,1,2,3,4,5,6,7,8,9,10,-1,abc,def"));
	// The eight numbers fill the second line first (Kills, Built, Lost,
	// Score), then the first.
	Check("C0 calls", mode.Calls == std::vector<std::string>{"maps 5 9 10 abc def", "scores 6 7 [5 6 7 8] [1 2 3 4]"});
	mode.Calls.clear();
	Decode("C05,6,7,1,2,3,4,5,6,7,8,9,10,-1,abc");
	Check("C0 without the last word", mode.Calls.empty());
	Decode("C3xyz");
	Check("C3", mode.Calls == std::vector<std::string>{"text 3 xyz"});
	mode.Calls.clear();
	Decode("C");
	Check("C alone", mode.Calls.empty());
	Drop(&mode);
}

void Test_Observer_Row()
{
	Standard();
	SessionClass & session = SessionClass::Instance;
	Push(0xBD);
	// Row 3 becomes the observer row with zed (an observer).
	Check("O answer", !Decode("O3zed"));
	CheckIs("O row", NetShare::ObserverRow, 3);
	Check("O node", session.PlayerRowNodes[3] == &zed);
	Check("O name combo marked", Has("msg 1044 1265 0 1"));
	// The same row again: nothing new but the row disabled again.
	Decode("O3zed");
	Check("O same row: no mark", !Has_Prefix("msg 1044"));
	// No observer row.
	Check("O8 answer", !Decode("O8"));
	CheckIs("O8 row", NetShare::ObserverRow, -1);
	Check("O8 node kept", session.PlayerRowNodes[3] == &zed);
	// A player (not an observer) put in row 4.
	Decode("O4amy");
	CheckIs("O4 row", NetShare::ObserverRow, 4);
	Check("O4 node", session.PlayerRowNodes[4] == &amy);
	Check("O4 name combo a player's", Has("msg 1045 1265 0 0"));
	// An unknown name: the row moves, nothing stored.
	Decode("O5nobody");
	CheckIs("O5 row", NetShare::ObserverRow, 5);
	Check("O5 nothing stored", session.PlayerRowNodes[5] == NetShare::ClosedSlot);
	// Without the lobby: nothing at all.
	Push(0xBC);
	Decode("O6zed");
	CheckIs("O without 0xC9 or 0xBD", NetShare::ObserverRow, 5);
	NetShare::ObserverRow = -1;
}

// --- the full options line ---------------------------------------------------------

// The map description "New" packed as the host packs it (Wstring::
// PackedFromWide, 0x7B82E0): every byte has its top bit set but the last
// (0), so no separator is among them.
std::string Packed_New()
{
	Wstring const packed = Wstring::PackedFromWide(WideWstring(reinterpret_cast<WideChar const *>(u"New")));
	return packed.PeekBuffer();
}

std::string Options(char const * fixed, char const * size, char const * file, char const * digest)
{
	std::string line = "99,4,5,10000,10,1,0,1,1,0,1,2," + Packed_New() + ",4,";
	line += std::string(fixed) + "," + size + "," + file + "," + digest;
	line += ":me,0,3,0,-1,0,0,0,bob,1,2,1,-1,0,0,0,@,1,2,5,0,-1,0,-1,0,0,0";
	return line;
}

void Test_Options(ScenarioClass & scenario)
{
	Standard();
	SessionClass & session = SessionClass::Instance;
	GameOptionsType & config = session.Config;
	Mode mode;
	mode.MPModeIndex = 1;
	MPGameModeClass::ModeList()->AddItem(&mode);
	session.MPGameMode = &mode;
	Push(0xBC);
	session.ScenarioMaxPlayers = 4;
	session.unknown_8D0 = false;
	session.unknown_8CC = 0;
	std::strcpy(session.ScenarioFilename, "w22k_d.map");
	std::strcpy(session.unknown_8AA, "dig");
	config.MapDescription[0] = 'O';
	config.MapDescription[1] = 'l';
	config.MapDescription[2] = 'd';
	config.MapDescription[3] = 0;
	session.Color = 0;
	NetShare::QuietColorInUse = 0;
	Channel channel;
	channel.Init();
	IPXManagerClass & manager = IPXManagerClass::Instance;
	manager.GlobalChannel = &channel;
	manager.IPXStatus = 1;
	manager.Listening = 1;

	// The same scenario: the options taken, the last copies different at
	// start (-1), so the accept withdrawn.
	session.unknown_2878 = true;
	Check("same answer", !Decode(Options("0", "0", "w22k_d.map", "dig").c_str()));
	CheckIs("seed", Unsorted::Seed, 99);
	CheckIs("options speed", GameOptionsClass::Instance.GameSpeed, 4);
	CheckIs("session speed", config.GameSpeed, 5);
	CheckIs("money", config.Money, 10000);
	CheckIs("units", config.UnitCount, 10);
	Check("switches", config.ShortGame && !config.SWAllowed && config.BuildOffAlly && config.MCVRedeploy && !config.Crates);
	CheckIs("mode index", config.MPModeIndex, 1);
	CheckIs("difficulty", GameOptionsClass::Instance.CampDifficulty, 2);
	Check("description kept", Narrow(config.MapDescription) == "Old");
	CheckIs("own colour", session.Color, 3);
	CheckIs("quiet flag (set again by bob's entry)", NetShare::QuietColorInUse, 1);
	CheckIs("AI players", config.AIPlayers, 1);
	CheckIs("AI slot 0 country", config.AISlots.Countries[0], 2);
	CheckIs("AI slot 0 colour", config.AISlots.Colors[0], 5);
	CheckIs("AI slot 1 country", config.AISlots.Countries[1], -1);
	Check("accept withdrawn", !session.unknown_2878);
	CheckIs("last speed", NetShare::LastGameSpeed, 5);
	CheckIs("last money", NetShare::LastMoney, 10000);
	CheckIs("last difficulty", NetShare::LastCampDifficulty, 2);
	Check("last switches", NetShare::LastShortGame && NetShare::LastMCVRedeploy && !NetShare::LastCrates);
	Check("no answer sent", channel.Texts.empty());
	Check("no list held on the guest's dialog", !Has_Prefix("msg 1342 1181"));
	Check("same: mode not told", mode.Calls.empty());
	CheckIs("tech level", scenario.TechLevel, -1);
	CheckIs("protocol", session.CommProtocol, 2);
	Check("scenario file", std::strcmp(scenario.FileName, "w22k_d.map") == 0);

	// Again, nothing changed: the accept stands.
	session.unknown_2878 = true;
	Check("again answer", !Decode(Options("0", "0", "w22k_d.map", "dig").c_str()));
	Check("again accept stands", session.unknown_2878);

	// A map not here that can be sent: K2, the unpacked description.
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&me);
	NodeNameType::Array.AddItem(&bob);
	NetShare::HaveScenario = false;
	Check("new map answer", Decode(Options("0", "0", "w22k_new.map", "dig").c_str()));
	Check("new map K2", channel.Texts == std::vector<std::string>{"K2"});
	Check("new map description", Narrow(config.MapDescription) == "New");
	Check("new map have", NetShare::HaveScenario);
	Check("new map accept enabled", Has("enable 1439 1"));
	Check("new map mode told", mode.Calls == std::vector<std::string>{"new map", "unfix"});
	Check("new map accept withdrawn", !session.unknown_2878);
	Check("new map scenario file", std::strcmp(scenario.FileName, "w22k_new.map") == 0);

	// The random map, not sendable: K1.
	channel.Texts.clear();
	mode.Calls.clear();
	Check("random answer", Decode(Options("1", "0", "RandMap.Sed", "dig").c_str()));
	Check("random K1", channel.Texts == std::vector<std::string>{"K1"});

	// A map not here that cannot be sent: K0, the accept button disabled.
	channel.Texts.clear();
	Check("missing answer", Decode(Options("1", "0", "w22k_gone.map", "dig").c_str()));
	Check("missing K0", channel.Texts == std::vector<std::string>{"K0"});
	Check("missing have", !NetShare::HaveScenario);
	Check("missing accept disabled", Has("enable 1439 0"));

	// Only the size differs: not the same scenario either.
	channel.Texts.clear();
	Check("size answer", Decode(Options("1", "77", "w22k_gone.map", "dig").c_str()));
	CheckIs("size kept", session.unknown_8CC, 77);
	Check("size K0", channel.Texts == std::vector<std::string>{"K0"});

	// Cut before the campaign difficulty: the options up to there taken,
	// false, nothing else (the last copies stay).
	NetShare::LastMoney = 5;
	Check("cut answer", !Decode("7,4,5,300,10,1,0,1,1,0,1"));
	CheckIs("cut seed", Unsorted::Seed, 7);
	CheckIs("cut money", config.Money, 300);
	CheckIs("cut last money", NetShare::LastMoney, 5);

	manager.GlobalChannel = nullptr;
	manager.IPXStatus = 0;
	manager.Listening = 0;
	session.MPGameMode = nullptr;
	Drop(&mode);
}

} // namespace

int main()
{
	IPXAddressClass::SetProtocol(2);
	Install();
	auto scenario = std::make_unique<ScenarioClass>();
	ScenarioClass::Instance = scenario.get();
	Test_NAT();
	Test_Waypoints_And_Mute(*scenario);
	Test_Accept_Status_Guest();
	Test_Pings();
	Test_Campaign();
	Test_Observer_Row();
	Test_Options(*scenario);
	ScenarioClass::Instance = nullptr;
	NodeNameType::Array.Clear();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w22k_decode: all passed\n");
	return 0;
}
