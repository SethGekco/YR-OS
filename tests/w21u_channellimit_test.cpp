// VERIFIES 0x785360
// VERIFIES 0x78F000
// WOL::Refresh_Lobby_Lists_Plain and WOL::Update_Channel_Limit (wave 21b
// upper pass). Expected values by hand from the disassembly: the rows are
// counted with the map's MaxPlayers (8 for scenario index -1, 9 in
// observer mode); open and open-observer rows below it, players and
// computers; beyond it open-observer rows and players only. The limit is
// open + 1 + players, the count adds the computers. The chat fake records
// the raw message, the ExInfo and the count (+0xFC). Refresh_Lobby_Lists
// (0x783C80, real since wave 22w) is seen by what it does: with the lobby
// (0x113) up its user list (0x53E, a stand-in with one item selected)
// emptied once and its selection put back (LB_SETCURSEL: `keep` 0); with
// a setup dialog (0xBC) up that dialog's rows refreshed without `full`
// (RefreshRows keeps OptionsText in OldOptionsText first).
#include "w19n_fakechat.h"

#include "game/globals.h"
#include "platform/window.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "wol/channelusers.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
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

struct LimitChat : W19nFakeChat
{
	std::vector<std::string> Raw;
	std::vector<std::string> ExInfos;
	std::vector<std::pair<int, int>> Counts;
	long OPENYR_SYSTEM_CALL RequestRawMessage(char * message) override
	{
		Raw.emplace_back(message);
		return 0;
	}
	long OPENYR_SYSTEM_CALL SetChannelExInfo(char * info) override
	{
		ExInfos.emplace_back(info);
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestChannelPlayerCount(int flag, int count) override
	{
		Counts.emplace_back(flag, count);
		return 0;
	}
};

NodeNameType Nodes[4];

// The lobby (0x113) and its user list (0x53E) for the plain refresh: the
// list says it has one item, the first selected, its narrow text "al"
// (0x4CF says no wide text) found again at 0 (0x4CA); its messages kept.
char Lobby = 0;
char Setup = 0;
char UserList = 0;
std::vector<unsigned> ListMessages;

void * Lobby_Item(void * dialog, int id)
{
	return dialog == &Lobby && id == 0x53E ? &UserList : nullptr;
}

std::intptr_t List_Send(void * window, unsigned message, std::uintptr_t, std::intptr_t lParam)
{
	if (window != &UserList) {
		return 0;
	}
	ListMessages.push_back(message);
	switch (message) {
	case 0x18B: // LB_GETCOUNT
		return 1;
	case 0x4B7:
		std::strcpy(reinterpret_cast<char *>(lParam), "al");
		return 2;
	default: // LB_GETCURSEL 0, 0x4CF 0, 0x4CA 0
		return 0;
	}
}

int Sent(unsigned message)
{
	return static_cast<int>(std::count(ListMessages.begin(), ListMessages.end(), message));
}

void Rows(std::initializer_list<NodeNameType *> rows)
{
	int i = 0;
	for (NodeNameType * row : rows) {
		SessionClass::Instance.PlayerRowNodes[i++] = row;
	}
	for (; i < 8; ++i) {
		SessionClass::Instance.PlayerRowNodes[i] = nullptr;
	}
}

} // namespace

int main()
{
	// The plain refresh: (0, false).
	{
		auto * const items = Platform::DialogItemHandler;
		auto * const send = Platform::SendMessageHandler;
		Platform::DialogItemHandler = &Lobby_Item;
		Platform::SendMessageHandler = &List_Send;
		UI::DialogStack[0] = UI::DialogStackEntry{&Lobby, 0x113};
		UI::DialogCount = 1;
		WOL::Refresh_Lobby_Lists_Plain();
		Check("plain: the lobby's user list emptied once, redrawn", Sent(0x184) == 1 && Sent(0x49D) == 2);
		Check("plain: keep 0, the selection put back", Sent(0x186) == 1);
		ListMessages.clear();
		UI::DialogStack[0] = UI::DialogStackEntry{&Setup, 0xBC};
		std::strcpy(NetShare::OptionsText, "seen");
		NetShare::OldOptionsText[0] = 0;
		// The rows closed (the executable reads an empty row's null node
		// when it refreshes the rows).
		NodeNameType shut{};
		NetShare::ClosedSlot = &shut;
		for (NodeNameType *& row : SessionClass::Instance.PlayerRowNodes) {
			row = &shut;
		}
		WOL::Refresh_Lobby_Lists_Plain();
		Check("plain: a setup dialog's rows refreshed without full", std::strcmp(NetShare::OldOptionsText, "seen") == 0
			&& ListMessages.empty());
		for (NodeNameType *& row : SessionClass::Instance.PlayerRowNodes) {
			row = nullptr;
		}
		NetShare::ClosedSlot = nullptr;
		UI::DialogStack[0] = UI::DialogStackEntry{};
		UI::DialogCount = 0;
		Platform::DialogItemHandler = items;
		Platform::SendMessageHandler = send;
	}

	NodeNameType open;
	NodeNameType closed;
	NodeNameType observer;
	NodeNameType easy;
	NodeNameType hard;
	NodeNameType waiting;
	NetShare::OpenSlot = &open;
	NetShare::ClosedSlot = &closed;
	NodeNameType::OpenObserverSlot = &observer;
	NetShare::EasyAISlot = &easy;
	NetShare::HardAISlot = &hard;
	NetShare::WaitingSlot = &waiting;
	SessionClass::Instance.Config.ScenarioIndex = -1; // MaxPlayers 8
	SessionClass::Instance.MPGameMode = nullptr;
	Game::ObserverMode = 0;
	std::strcpy(WOL::Channel.name, "game1");

	// No chat server: nothing sent (and nothing to crash on).
	WOL::Chat = nullptr;
	Rows({&Nodes[0], &open, &Nodes[1]});
	WOL::Update_Channel_Limit();

	LimitChat chat;
	WOL::Chat = &chat;
	// Row 0 (the host) not counted; rows 1..7: open, a player, an easy
	// computer, closed, an open observer, waiting, a hard computer.
	// Open 2, players 1, computers 2: limit 4, count 6.
	Rows({&Nodes[0], &open, &Nodes[1], &easy, &closed, &observer, &waiting, &hard});
	WOL::Update_Channel_Limit();
	Check("limit: the raw message", chat.Raw.size() == 1 && chat.Raw[0] == "mode #game1 +l 4\r\n");
	Check("limit: the count", chat.Counts.size() == 1 && chat.Counts[0].first == 1 && chat.Counts[0].second == 6);
	char info[0x50] = {};
	WOL::Build_ExInfo(info);
	info[0x28] = 0;
	Check("limit: the ExInfo, cut to 40", chat.ExInfos.size() == 1 && chat.ExInfos[0] == info && chat.ExInfos[0].size() <= 40);

	// Observer mode: MaxPlayers 9, rows 1..7 below it (row 8 holds no
	// node here) and none beyond.
	Game::ObserverMode = 1;
	WOL::Update_Channel_Limit();
	Check("observer: the same counts", chat.Raw.size() == 2 && chat.Raw[1] == "mode #game1 +l 4\r\n"
		&& chat.Counts[1].second == 6);
	Game::ObserverMode = 0;

	// A scenario index the map list does not have: MaxPlayers 0, so
	// every row from 1 is "beyond the map": only the open-observer row and
	// the players count (not the open row, the computers or the closed
	// row). Open 1, players 2: limit 4, count 4.
	SessionClass::Instance.MultiMission.Count = 0;
	SessionClass::Instance.Config.ScenarioIndex = 5;
	Rows({&Nodes[0], &easy, &open, &Nodes[1], &observer, &hard, &Nodes[2], &closed});
	WOL::Update_Channel_Limit();
	Check("beyond the map: limit 4", chat.Raw.size() == 3 && chat.Raw[2] == "mode #game1 +l 4\r\n"
		&& chat.Counts[2].second == 4);
	// The same rows with MaxPlayers 8: open 2, players 2, computers 2.
	SessionClass::Instance.Config.ScenarioIndex = -1;
	WOL::Update_Channel_Limit();
	Check("eight rows: limit 5, count 7", chat.Raw.size() == 4 && chat.Raw[3] == "mode #game1 +l 5\r\n"
		&& chat.Counts[3].second == 7);

	WOL::Chat = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
