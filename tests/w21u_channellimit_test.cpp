// VERIFIES 0x785360
// VERIFIES 0x78F000
// WOL::Refresh_Lobby_Lists_Plain and WOL::Update_Channel_Limit (wave 21b
// upper pass). Expected values by hand from the disassembly: the rows are
// counted with the map's MaxPlayers (8 for scenario index -1, 9 in
// observer mode); open and open-observer rows below it, players and
// computers; beyond it open-observer rows and players only. The limit is
// open + 1 + players, the count adds the computers. The chat fake records
// the raw message, the ExInfo and the count (+0xFC). Refresh_Lobby_Lists
// (0x783C80, pending) is a handler.
#include "w19n_fakechat.h"

#include "game/globals.h"
#include "runtime/pending.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "wol/channelusers.h"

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
	long RequestRawMessage(char * message) override
	{
		Raw.emplace_back(message);
		return 0;
	}
	long SetChannelExInfo(char * info) override
	{
		ExInfos.emplace_back(info);
		return 0;
	}
	long RequestChannelPlayerCount(int flag, int count) override
	{
		Counts.emplace_back(flag, count);
		return 0;
	}
};

NodeNameType Nodes[4];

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
		std::vector<std::pair<int, bool>> asked;
		Pending::Handler refresh(0x783C80, [&asked](int keep, bool flag) { asked.emplace_back(keep, flag); });
		WOL::Refresh_Lobby_Lists_Plain();
		Check("plain: once with 0, false", asked.size() == 1 && asked[0].first == 0 && !asked[0].second);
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
