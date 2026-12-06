// The internet lobby's player rows as the game options decoder and the
// accept button change them (wave 22w, WOL pass): WOL::Set_User_Accepted
// and WOL::Apply_Player_Options. Expected values by hand from the
// disassembly.
//
// Accepted: an empty name is this player's (InitialValues::g_b73e40);
// this player's withdrawal (the name equal to his, case kept, and 0)
// enables his row in the guest's dialog (0xC9) first. The first user of
// the name without case gets his seat's mark and a refresh of the lobby's
// lists; the first node whose name lower-cased is the name lower-cased
// its +0x77 mark, the start of the game asked once when hosting a quick
// match (the session's unknown_0C 1, 2 or 3) of two users whose second
// node it is (the users, the last first; MatchState 9, MatchTimeout 90,
// MatchResult 0, the time now), and a refresh. The lists' refreshes are
// the real ones (0x783C80), counted by the emptyings of the lobby's user
// list (w22w_userlist.h).
//
// Options: the row whose node's name lower-cased is the name lower-cased
// (an empty row matches nothing: a deliberate guard); its start, team and
// country set when they differ (answering true), the colour too
// (answering nothing), this player's colour in the session when the row
// is his; a new country switches the row's combos of the setup dialog
// (0xC2, else 0xC9) between an observer's (0x4F1 with 1 to the row's name
// combo) and a player's (0x4F1 with 0) when the side combo showed the
// other kind, and marks an observer's node (+0x6B -1). The lists'
// refresh then finds that setup dialog: its rows refreshed without `full`
// (OldOptionsText keeps the OptionsText put there). The dialogs' controls
// are stand-ins (GetDlgItem answers 0x10000 + the id); the side combos
// answer the item data set per id.
// VERIFIES 0x77E900
// VERIFIES 0x77ED00
#include "game/initialvalues.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/dictionary.h"
#include "runtime/wstring.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ui.h"
#include "w21w_fakes.h"
#include "w22w_userlist.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"
#include "wol/playerrows.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <map>
#include <string>
#include <utility>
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

// ---- windows ---------------------------------------------------------------

char hostWindow = 0;
char guestWindow = 0;
void * const Host = &hostWindow;   // the host's setup dialog (0xC2)
void * const Guest = &guestWindow; // the guest's setup dialog (0xC9)

void * WindowOf(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

int IdOf(void * window)
{
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(window)) - 0x10000;
}

std::map<int, std::intptr_t> SideData;     // CB_GETITEMDATA per combo id (-1 when not set)
std::vector<std::string> Observers;        // "row lParam" of each 0x4F1 to a name combo
std::vector<void *> ItemDialogs;           // the dialogs GetDlgItem was asked about
std::vector<std::pair<int, int>> Enabled;  // EnableWindow's (id, enable)

void Install()
{
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		ItemDialogs.push_back(dialog);
		return WindowOf(id);
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t, std::intptr_t lParam)
		-> std::intptr_t {
		int const id = IdOf(window);
		if (message == 0x147) { // CB_GETCURSEL
			return 0;
		}
		if (message == 0x150) { // CB_GETITEMDATA
			return SideData.count(id) != 0 ? SideData[id] : -1;
		}
		if (message == 0x4F1 && id >= 0x411 && id <= 0x418) { // the name combos
			Observers.push_back(std::to_string(id - 0x411) + " " + std::to_string(lParam));
		}
		return 0;
	};
	Platform::EnableWindowHandler = [](void * window, int enable) {
		Enabled.emplace_back(IdOf(window), enable);
		return 1;
	};
	Platform::InvalidateRectHandler = [](void *, void const *, int) { return 1; };
	Platform::ShowWindowHandler = [](void *, int) { return 1; };
}

void Clear_Records()
{
	Observers.clear();
	ItemDialogs.clear();
	Enabled.clear();
}

// The dialogs given (bottom first).
void Stack(std::vector<std::pair<void *, int>> const & dialogs)
{
	UI::DialogCount = 0;
	for (auto const & dialog : dialogs) {
		UI::DialogStack[UI::DialogCount++] = UI::DialogStackEntry{dialog.first, dialog.second};
	}
	UI::TopDialog = dialogs.empty() ? nullptr : dialogs.back().first;
	UI::TopDialogValue = dialogs.empty() ? 0 : dialogs.back().second;
}

// The setup dialog's rows' refresh: once exactly when OldOptionsText
// keeps the text put in OptionsText.
void Arm_Rows()
{
	std::strcpy(NetShare::OptionsText, "seen");
	NetShare::OldOptionsText[0] = 0;
}

bool Rows_Refreshed()
{
	return std::strcmp(NetShare::OldOptionsText, "seen") == 0;
}

// ---- nodes and users -------------------------------------------------------

NodeNameType me{};
NodeNameType ann{};
NodeNameType bob{};
// The closed placeholder, in the rows without a player (the executable
// reads an empty row's null node when it refreshes the rows).
NodeNameType shut{};

void Set_Player(NodeNameType & node, char16_t const * name, int country, int color, int start, int team)
{
	node = NodeNameType{};
	int i = 0;
	for (; name[i] != 0; ++i) {
		node.Name[i] = name[i];
	}
	node.Name[i] = 0;
	node.Country = country;
	node.Color = color;
	node.StartPoint = start;
	node.Team = team;
}

void Standard()
{
	Set_Player(me, u"Me", 1, 1, 2, 0);
	Set_Player(ann, u"Ann", 2, 3, 4, 1);
	Set_Player(bob, u"Bob", 3, 4, 5, 2);
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&me);
	NodeNameType::Array.AddItem(&ann);
	NodeNameType::Array.AddItem(&bob);
	Set_Player(shut, u"Closed", 0, 0, 0, 0);
	NetShare::ClosedSlot = &shut;
	SessionClass & session = SessionClass::Instance;
	for (NodeNameType *& node : session.PlayerRowNodes) {
		node = &shut;
	}
	session.PlayerRowNodes[0] = &ann;
	session.PlayerRowNodes[2] = &me;
	session.PlayerRowNodes[3] = &bob;
	session.PlayerColor = 1;
	session.MPGameMode = nullptr;
	session.unknown_0C = 0;
	NetShare::ObserverRow = -1;
	WOL::HostingGame = 0;
	WOL::GameStartSent = false;
	std::memset(static_cast<void *>(WOL::GameSeats), 0, sizeof(WOL::GameSeats));
	WOL::Users.Clear();
	SideData.clear();
	Clear_Records();
}

void Set_Users(std::vector<char const *> const & names)
{
	WOL::Users.Clear();
	for (char const * name : names) {
		WOL::Users.Insert(W21w::User(name), WOL::Users.Count);
	}
}

struct Chat : W21w::Chat
{
	std::vector<std::vector<std::string>> Starts;
	long OPENYR_SYSTEM_CALL RequestGameStart(WOL::TUser * users) override
	{
		Starts.push_back(W21w::Names(users));
		return 0;
	}
};

// ---- tests -----------------------------------------------------------------

void TestAccepted()
{
	Standard();
	Chat chat;
	Set_Users({"Me", "Ann"});
	WOL::GameSeats[0].Accepted = 1;
	me.unknown_int_77 = 1;

	// This player's withdrawal (an empty name): his row in the guest's
	// dialog enabled (row 2: his node's), his seat and node marked; the
	// lists refreshed twice (the user's, the node's; the guest's dialog up,
	// its rows each time: the second refresh writes the countries over the
	// text the first kept).
	{
		Stack({{Guest, 0xC9}});
		Wstring const empty;
		WOL::Set_User_Accepted(&empty, 0);
		Check("own withdrawal: the row enabled in the guest's dialog", Enabled == std::vector<std::pair<int, int>>{
			{GDlgSupp::ControlAId(2), 1}, {GDlgSupp::ControlBId(2), 1}, {GDlgSupp::ControlCId(2), 1},
			{GDlgSupp::ControlDId(2), 1}} && !ItemDialogs.empty() && ItemDialogs[0] == Guest);
		Check("own withdrawal: seat and node", WOL::GameSeats[0].Accepted == 0 && me.unknown_int_77 == 0);
	}
	// The name lower-cased: no enabling (compared with the case), the rest
	// the same.
	{
		Clear_Records();
		WOL::GameSeats[0].Accepted = 1;
		me.unknown_int_77 = 1;
		Wstring const lower("me");
		WOL::Set_User_Accepted(&lower, 0);
		Check("lower-case name: not enabled, seat and node", Enabled.empty() && WOL::GameSeats[0].Accepted == 0
			&& me.unknown_int_77 == 0);
		Wstring const own("Me");
		WOL::Set_User_Accepted(&own, 1);
		Check("own acceptance: not enabled, marked", Enabled.empty() && WOL::GameSeats[0].Accepted == 1
			&& me.unknown_int_77 == 1);
	}

	// The lobby up: the refreshes counted.
	{
		W22wUsers::Scope list;
		Stack({{&W22wUsers::Dialog, 0x113}});
		Wstring const name("ANN");
		WOL::Set_User_Accepted(&name, 3);
		Check("other: seat, node, two refreshes", WOL::GameSeats[1].Accepted == 3 && ann.unknown_int_77 == 3
			&& list.Resets == 2 && chat.Starts.empty());
		// A user without a node: one refresh; a node without a user: one.
		Set_Users({"Me", "Ann", "Cy"});
		Wstring const cy("cy");
		WOL::Set_User_Accepted(&cy, 1);
		Check("a user only: the seat, one refresh", WOL::GameSeats[2].Accepted == 1 && list.Resets == 3);
		Set_Users({"Me", "Ann"});
		Wstring const bobName("BOB");
		WOL::Set_User_Accepted(&bobName, 1);
		Check("a node only: the mark, one refresh", bob.unknown_int_77 == 1 && list.Resets == 4);
		Wstring const zed("Zed");
		WOL::Set_User_Accepted(&zed, 1);
		Check("nobody: nothing", list.Resets == 4);
	}
	UI::DialogCount = 0;
}

void TestGameStart()
{
	Standard();
	Chat chat;
	SessionClass & session = SessionClass::Instance;
	Set_Users({"Me", "Ann"});
	WOL::HostingGame = 1;
	session.unknown_0C = 2;
	WOL::MatchResult = 5;
	WOL::MatchState = 0;
	WOL::MatchTimeout = 0;
	W22wUsers::Scope list;
	Stack({{&W22wUsers::Dialog, 0x113}});

	// Ann (the second node) accepts: the start asked, the users the last
	// first.
	int const before = static_cast<int>(std::time(nullptr));
	Wstring const name("Ann");
	WOL::Set_User_Accepted(&name, 1);
	int const after = static_cast<int>(std::time(nullptr));
	Check("start: asked once, the last user first", chat.Starts == std::vector<std::vector<std::string>>{{"Ann", "Me"}});
	Check("start: the match state", WOL::MatchState == 9 && WOL::MatchTimeout == 90 && WOL::MatchResult == 0
		&& WOL::MatchStateTime >= before && WOL::MatchStateTime <= after && WOL::GameStartSent);
	Check("start: marked, refreshed twice", ann.unknown_int_77 == 1 && list.Resets == 2);
	// Asked already: not again.
	WOL::Set_User_Accepted(&name, 1);
	Check("start: once", chat.Starts.size() == 1);

	struct Case
	{
		char const * What;
		int Hosting;
		int Mode;
		char const * Name;
		int Users;
		bool Starts;
	};
	for (Case const & item : {Case{"mode 1", 1, 1, "Ann", 2, true}, Case{"mode 3", 1, 3, "Ann", 2, true},
			Case{"mode 4", 1, 4, "Ann", 2, false}, Case{"mode 0", 1, 0, "Ann", 2, false},
			Case{"not hosting", 0, 2, "Ann", 2, false}, Case{"hosting 2", 2, 2, "Ann", 2, false},
			Case{"the first node", 1, 2, "Me", 2, false}, Case{"three users", 1, 2, "Ann", 3, false}}) {
		chat.Starts.clear();
		WOL::GameStartSent = false;
		WOL::HostingGame = item.Hosting;
		session.unknown_0C = item.Mode;
		Set_Users(item.Users == 2 ? std::vector<char const *>{"Me", "Ann"} : std::vector<char const *>{"Me", "Ann", "Cy"});
		Wstring const who(item.Name);
		WOL::Set_User_Accepted(&who, 1);
		std::string const what = std::string("start: ") + item.What;
		Check(what.c_str(), chat.Starts.size() == (item.Starts ? 1u : 0u) && WOL::GameStartSent == item.Starts);
	}
	WOL::HostingGame = 0;
	WOL::GameStartSent = false;
	session.unknown_0C = 0;
	WOL::Users.Clear();
	UI::DialogCount = 0;
}

void TestOptions()
{
	Standard();
	SessionClass & session = SessionClass::Instance;
	Stack({{Host, 0xC2}});

	Arm_Rows();
	Wstring const zed("Zed");
	Check("options: nobody of that name", !WOL::Apply_Player_Options(&zed, 0, 0, 0, 0) && !Rows_Refreshed()
		&& ItemDialogs.empty());
	Wstring const empty;
	Check("options: an empty name, no empty row taken", !WOL::Apply_Player_Options(&empty, 0, 0, 0, 0));

	// Ann (row 0): the start and team change (true), the colour too (not
	// counted); not this player's row. The host's rows refreshed once.
	SideData[GDlgSupp::ControlAId(0)] = 2;
	Arm_Rows();
	Wstring const loud("ANN");
	bool changed = WOL::Apply_Player_Options(&loud, 2, 6, 7, 3);
	Check("options: Ann changed", changed && ann.Country == 2 && ann.StartPoint == 7 && ann.Team == 3
		&& ann.Color == 6 && session.PlayerColor == 1 && Observers.empty() && Rows_Refreshed());
	Wstring const annName("Ann");
	changed = WOL::Apply_Player_Options(&annName, 2, 5, 7, 3);
	Check("options: only the colour, false", !changed && ann.Color == 5);
	changed = WOL::Apply_Player_Options(&annName, 2, 5, 8, 3);
	Check("options: only the start, true", changed && ann.StartPoint == 8);
	changed = WOL::Apply_Player_Options(&annName, 2, 5, 8, 4);
	Check("options: only the team, true", changed && ann.Team == 4);

	// This player's row (row 2): PlayerColor follows.
	Wstring const meName("me");
	changed = WOL::Apply_Player_Options(&meName, 1, 7, 2, 0);
	Check("options: own row", !changed && me.Color == 7 && session.PlayerColor == 7);

	// Ann becomes an observer: her row's combos turn into an observer's,
	// her node marked.
	changed = WOL::Apply_Player_Options(&annName, -3, 5, 8, 4);
	Check("options: observer", changed && ann.Country == -3 && ann.SpectatorFlag == 0xFFFFFFFFu
		&& Observers == std::vector<std::string>{"0 1"});
	// The combo already an observer's: the node changed, the combos not.
	Observers.clear();
	ann.Country = 2;
	ann.SpectatorFlag = 0;
	SideData[GDlgSupp::ControlAId(0)] = -3;
	changed = WOL::Apply_Player_Options(&annName, -3, 5, 8, 4);
	Check("options: the combo an observer's already", changed && Observers.empty() && ann.SpectatorFlag == 0xFFFFFFFFu);
	// Back to a player: the player's combos; the node's mark stays.
	changed = WOL::Apply_Player_Options(&annName, 4, 5, 8, 4);
	Check("options: a player again", changed && ann.Country == 4 && Observers == std::vector<std::string>{"0 0"}
		&& ann.SpectatorFlag == 0xFFFFFFFFu);
	// A player to another side, the combo a player's: no combos.
	Observers.clear();
	SideData[GDlgSupp::ControlAId(0)] = 4;
	changed = WOL::Apply_Player_Options(&annName, 5, 5, 8, 4);
	Check("options: another side", changed && ann.Country == 5 && Observers.empty());

	// No host's dialog: the guest's.
	Stack({{Guest, 0xC9}});
	ItemDialogs.clear();
	SideData[GDlgSupp::ControlAId(0)] = 2;
	Arm_Rows();
	WOL::Apply_Player_Options(&annName, -3, 5, 8, 4);
	Check("options: the guest's dialog", !ItemDialogs.empty() && ItemDialogs[0] == Guest && Rows_Refreshed());
	UI::DialogCount = 0;
	UI::TopDialog = nullptr;
	UI::TopDialogValue = 0;
}

} // namespace

int main()
{
	Install();
	InitialValues::g_b73e40 = "Me";
	// The active ladder table the lobby list reads unchecked (FIX
	// WOLLobbyNoLadders), lent in both builds: an empty one, no rank found.
	Dictionary<Wstring, WOL::TLadder> ladders(8, &NetShare::HashName);
	WOL::ActiveLadders = &ladders;
	TestAccepted();
	TestGameStart();
	TestOptions();
	NodeNameType::Array.Clear();
	for (NodeNameType *& node : SessionClass::Instance.PlayerRowNodes) {
		node = nullptr;
	}
	NetShare::ClosedSlot = nullptr;
	WOL::ActiveLadders = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w22w_playerrows: all passed\n");
	return 0;
}
