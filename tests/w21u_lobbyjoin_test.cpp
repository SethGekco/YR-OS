// A channel joined and the best quick lobby joined (wave 21b, upper
// range). Join_Channel: nothing (0) for the channel the player is in or
// last asked to join (by name); while a join is awaited the channel left
// first (WOL:LeavingChannel shown with bit 0x40, waiting), then up to 150
// sleeps of 100 ms and pumps until the answer, bit 0x40 cleared with the
// waiting dialog up, the focus to the top dialog's input, 1 when it is
// still awaited; then the key copied in, the channel kept as the one
// being joined, the text shown (bit 2, not waiting) and the chat object
// asked: its answer. Join_Best_Lobby(false): the lobby chosen (0x788180, false)
// joined with "zotclot9" and TXT_JOINLOB; on success the focus to the
// lobby's input and the place; else -1; the channel list refreshed each
// time (counted by its emptyings). The waiting dialog's texts (0x792BE0
// and the lobby choice 0x788180, converted in wave 22w) are seen as the
// 0x4B2 messages to its control 0x5B2 (a null control when the dialog
// could not be made: there are no dialog resources here) and the lobby
// picked by its name; an awaited answer comes in the modal wait's Sleep(0)
// (the sink's Answer_Arrived). The chat object is a fake. Expected values
// by hand from the disassembly.
// VERIFIES 0x788800
// VERIFIES 0x788A30
// VERIFIES 0x77B940
#include "w24u_b_standins.h"
#include "w19n_fakechat.h"
#include "w20w_strings.h"

#include "platform/sleep.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/pending.h"
#include "session/wol.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "wol/channelusers.h"
#include "wol/eventsinks.h"
#include "wol/lists.h"
#include "wol/waitdialog.h"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <tuple>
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

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; text != nullptr && *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

struct FakeChat : W19nFakeChat
{
	std::vector<std::string> Joins; // name/key
	WOL::TChannel const * Asked = nullptr;
	long Answer = 0;
	int Leaves = 0;

	long OPENYR_SYSTEM_CALL RequestChannelJoin(WOL::TChannel * channel) override
	{
		Joins.push_back(std::string(channel->name) + "/" + channel->key);
		Asked = channel;
		return Answer;
	}
	long OPENYR_SYSTEM_CALL RequestChannelLeave() override
	{
		++Leaves;
		return 0;
	}
};

FakeChat chat;
using Shown = std::pair<void *, std::string>; // the text's control, the text
std::vector<Shown> waits;
int sleeps = 0;
int modalSleeps = 0;
bool answerInModal = false; // the awaited answers come in the modal wait
int answerAfter = 0; // sleeps until the join's answer; 0: never
std::vector<void *> focused;
int emptied = 0;

char lobbyWindow = 0;
char listWindow = 0;
char inputWindow = 0;
char waitWindow = 0;
char waitInput = 0;
char waitText = 0;
void * Item(void * dialog, int id)
{
	if (dialog == &lobbyWindow) {
		return id == 0x6EE ? &listWindow : id == 0x540 ? &inputWindow : nullptr;
	}
	if (dialog == &waitWindow) {
		return id == 0x540 ? &waitInput : id == 0x5B2 ? &waitText : nullptr;
	}
	return nullptr;
}

std::intptr_t Send(void * window, unsigned message, std::uintptr_t, std::intptr_t lParam)
{
	if (message == 0x4B2) {
		waits.emplace_back(window, Narrow(reinterpret_cast<WideChar const *>(lParam)));
	}
	if (window == &listWindow && message == 0x184) {
		++emptied;
	}
	return message == 0x188 || message == 0x18E || message == 0x4C5 ? -1 : 0;
}

void Stack(std::vector<std::pair<void *, int>> const & dialogs)
{
	UI::DialogCount = 0;
	for (auto const & dialog : dialogs) {
		UI::DialogStack[UI::DialogCount++] = UI::DialogStackEntry{dialog.first, dialog.second};
	}
	UI::TopDialog = dialogs.empty() ? nullptr : dialogs.back().first;
	UI::TopDialogValue = dialogs.empty() ? 0 : dialogs.back().second;
}

void Fresh()
{
	chat.Joins.clear();
	chat.Asked = nullptr;
	chat.Answer = 0;
	chat.Leaves = 0;
	waits.clear();
	sleeps = 0;
	modalSleeps = 0;
	answerInModal = false;
	answerAfter = 0;
	focused.clear();
	emptied = 0;
	std::memset(static_cast<void *>(&WOL::Channel), 0, sizeof WOL::Channel);
	std::memset(static_cast<void *>(&WOL::JoiningChannel), 0, sizeof WOL::JoiningChannel);
	std::strcpy(WOL::Channel.name, "#Lobby");
	WOL::ChannelJoinPending = 0;
	WOL::AwaitedAnswers = 0;
}

WOL::TChannel Named(char const * name)
{
	WOL::TChannel channel;
	std::strcpy(channel.name, name);
	channel.maxUsers = 8;
	return channel;
}

void TestJoinChannel()
{
	Stack({});
	Wstring const key("zotclot9");

	Fresh();
	WOL::TChannel same = Named("#Lobby");
	Check("the channel the player is in: 0", WOL::Join_Channel(&same, key, WideWstring(u"t")) == 0);
	std::strcpy(WOL::JoiningChannel.name, "game7");
	WOL::TChannel asked = Named("game7");
	Check("the channel asked before: 0", WOL::Join_Channel(&asked, key, WideWstring(u"t")) == 0);
	Check("those: nothing done", chat.Joins.empty() && waits.empty() && asked.key[0] == 0);

	// A plain join: the key in, the channel kept, the text shown, the
	// chat's answer.
	Fresh();
	WOL::TChannel game = Named("game8");
	chat.Answer = 0x55;
	Check("plain: the chat's answer", WOL::Join_Channel(&game, key, WideWstring(u"joining")) == 0x55);
	Check("plain: asked with the key", chat.Joins == std::vector<std::string>{"game8/zotclot9"} && chat.Asked == &game);
	Check("plain: kept as the one joined", std::strcmp(WOL::JoiningChannel.name, "game8") == 0
		&& std::strcmp(WOL::JoiningChannel.key, "zotclot9") == 0 && WOL::JoiningChannel.maxUsers == 8);
	// No waiting dialog: one is asked for (none made here), the text sent
	// to its (null) control, bit 2 the only one awaited.
	Check("plain: the text shown", waits == std::vector<Shown>{Shown{nullptr, "joining"}} && WOL::AwaitedAnswers == 2);
	Check("plain: no leave, no sleep", chat.Leaves == 0 && sleeps == 0 && focused.empty());

	// A join awaited with the waiting dialog up: the channel left, the
	// text to the dialog's control, then the modal wait until both awaited
	// answers (0x41) come in its first Sleep(0) and close the dialog
	// (Answer_Arrived: the close gives the lobby the focus, then its
	// input). No 100 ms sleeps follow; the input the focus again; the new
	// text asks for a new waiting dialog (none made), the focus to the
	// input once more.
	Fresh();
	Stack({{&lobbyWindow, 0x113}, {&waitWindow, 0xC4}});
	WOL::ChannelJoinPending = 1;
	WOL::AwaitedAnswers = 0x41;
	answerInModal = true;
	WOL::TChannel next = Named("game9");
	Check("awaited: then joined", WOL::Join_Channel(&next, key, WideWstring(u"joining")) == 0);
	Check("awaited: left first, one modal round", chat.Leaves == 1 && sleeps == 0 && modalSleeps == 1);
	Check("awaited: both texts", waits == std::vector<Shown>{Shown{&waitText, "leaving"}, Shown{nullptr, "joining"}});
	Check("awaited: the dialog closed, bit 2 awaited", WOL::AwaitedAnswers == 2 && UI::DialogCount == 1);
	Check("awaited: the focus", focused == std::vector<void *>{&lobbyWindow, &inputWindow, &inputWindow, &inputWindow});
	Check("awaited: joined", chat.Joins == std::vector<std::string>{"game9/zotclot9"});

	// Never answered: 150 sleeps, 1, nothing asked; no waiting dialog: the
	// bits kept.
	Fresh();
	Stack({{&lobbyWindow, 0x113}});
	WOL::ChannelJoinPending = 1;
	WOL::AwaitedAnswers = 0x40;
	WOL::TChannel late = Named("game10");
	Check("never answered: 1", WOL::Join_Channel(&late, key, WideWstring(u"joining")) == 1);
	Check("never answered: 150 sleeps, no join", sleeps == 150 && chat.Joins.empty() && late.key[0] == 0
		&& WOL::JoiningChannel.name[0] == 0);
	// The waiting dialog asked for (none made: the modal wait on the null
	// window ends at once), the lobby's input the focus after it and after
	// the sleeps.
	Check("never answered: the bits kept, the lobby's input", WOL::AwaitedAnswers == 0x40
		&& focused == std::vector<void *>{&inputWindow, &inputWindow}
		&& waits == std::vector<Shown>{Shown{nullptr, "leaving"}});
	WOL::ChannelJoinPending = 0;
}

void TestJoinBestLobby()
{
	WOL::TChannel lobbies[2] = {Named("Lob_41_0"), Named("Lob_41_1")};
	WOL::LobbyChannels.Items = lobbies;
	WOL::LobbyChannels.Count = 2;
	WOL::LobbyChannels.Capacity = 2;

	// No quick lobby listed: none chosen, -1, the list refreshed.
	Fresh();
	Stack({{&lobbyWindow, 0x113}});
	WOL::LobbyChannels.Count = 0;
	Check("none: -1", WOL::Join_Best_Lobby(false) == -1);
	Check("none: refreshed, nothing joined", emptied == 1 && chat.Joins.empty());
	WOL::LobbyChannels.Count = 2;

	// The lobby tried last is Lob_41_1 (LobbyNumber 1): chosen though it
	// is crowded (the join asks without `full`), joined, its place.
	Fresh();
	WOL::LobbyNumber = 1;
	lobbies[1].currentUsers = 30;
	Check("joined: the place", WOL::Join_Best_Lobby(false) == 1);
	Check("joined: with the key", chat.Joins == std::vector<std::string>{"Lob_41_1/zotclot9"});
	Check("joined: TXT_JOINLOB shown", waits == std::vector<Shown>{Shown{nullptr, "join lobby"}});
	// The focus three times: the new waiting dialog's (the lobby's input,
	// as it was on top), the join's, then the channel list's.
	Check("joined: focus, refreshed", focused == std::vector<void *>{&inputWindow, &inputWindow, &inputWindow}
		&& emptied == 1);
	Check("joined: the list's copy kept", lobbies[1].key[0] == 0);

	// The chat refuses: -1, refreshed, no focus but the list's.
	Fresh();
	chat.Answer = 7;
	Stack({{&lobbyWindow, 0x113}, {&waitWindow, 0xC4}});
	Check("refused: -1", WOL::Join_Best_Lobby(false) == -1);
	Check("refused: refreshed, no focus", emptied == 1 && focused.empty());
	Check("refused: the text to the waiting dialog", waits == std::vector<Shown>{Shown{&waitText, "join lobby"}}
		&& WOL::AwaitedAnswers == 2);
	WOL::LobbyNumber = 0;
	WOL::LobbyChannels.Items = nullptr;
	WOL::LobbyChannels.Count = 0;
	WOL::LobbyChannels.Capacity = 0;
}

} // namespace

int main()
{
	W20wStrings::Scope strings({
		{"WOL:LeavingChannel", u"leaving"},
		{"TXT_JOINLOB", u"join lobby"},
	});
	WOL::IChat * const earlier = WOL::Chat;
	WOL::Chat = &chat;
	Platform::DialogItemHandler = &Item;
	Platform::SendMessageHandler = &Send;
	Platform::FocusHandler = [](void * window) -> void * {
		focused.push_back(window);
		return nullptr;
	};
	Platform::SleepHandler = [](unsigned milliseconds) {
		if (milliseconds == 100) {
			++sleeps;
		}
		if (milliseconds == 0) {
			++modalSleeps;
			if (answerInModal) {
				WOL::ChannelJoinPending = 0;
				WOL::Answer_Arrived(WOL::AwaitedAnswers);
			}
		}
		if (answerAfter != 0 && sleeps >= answerAfter) {
			WOL::ChannelJoinPending = 0;
		}
	};
	// The waiting dialog's art counts as loaded (no files read here).
	OwnerDraw::WaitCycloLoaded = true;
	TestJoinChannel();
	TestJoinBestLobby();

	Stack({});
	WOL::Chat = earlier;
	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	Platform::FocusHandler = nullptr;
	Platform::SleepHandler = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
