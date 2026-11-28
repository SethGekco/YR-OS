// The quick match server's messages and the chat sink's narrow messages
// (wave 21w, WOL pass). The server: its private failures (each its text in
// 0x40FFFF and EventMatchFail; not as public messages), "Exit" (the text,
// the channel left, the message box with the pump as its service,
// EventAbort), "Working" (state 4 to 5: result 0, 180 seconds, the time
// now; the progress text either way), "Info " (the rest is the format),
// "Pool " (through its text), private "Start " (kept, EventMatchStart),
// "ack"/"nack" whole and "need " silent, anything else private the
// unknown-command text, public nothing; commands compared without case.
// Slots 16 and 17: muted or failed nothing; in a quick match mode a
// flagged user's message is the server's (private for slot 17), another's
// nothing; otherwise "[%hs] : %s" public (0xF0F0) or "%hs : %s" private
// (0xFF8080), a flagged user's 0xFFFF00, not the player's own, not without
// a user, by DisplayLatin unless a setup dialog is up. Slot 29: unless
// muted, a 0 result shows TXT_BANNEDTILL with the time as ctime writes it
// (the expected text from the host's ctime, the model) in the message
// box, the pump its service. Slot 9: a failure told (not hosting, the
// name emptied); a chat channel told by name; a game channel's seats
// cleared and the first this player's; the channel kept, hosting, the
// join count one more, the extra information sent for a game channel; the
// awaited bit 4 cleared (the 0xC4 dialog closed with none left) and the
// focus to the input. The message box is
// the lobby pass's real one (0x5E2CD0, watched through w22w_box.h: kind 0
// is its dialog 0xD0 with the OK button; the pump its service, run once);
// the output the stand-in list box of
// w20w_chatlist.h, the strings a table of w20w_strings.h. Expected values
// by hand from the disassembly.
// VERIFIES 0x7A16B0
// VERIFIES 0x7A8DA0
// VERIFIES 0x7A8FC0
// VERIFIES 0x7AB350
// VERIFIES 0x7A5690
#include "w24u_b_standins.h" // the input manager and dialog scale the game always has (FIX UIFocusNoInputManager, ScaleControlZeroBase)
#include "game/initialvalues.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/ui.h"
#include "w20w_chatlist.h"
#include "w20w_sinks.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w22w_box.h"
#include "wol/channelusers.h"
#include "wol/chatfilter.h"
#include "wol/eventsinks.h"
#include "wol/gamestart.h"
#include "wol/quickmatch.h"
#include "w24m_g1_standins.h" // a mouse and a glyphless game font (FIX MessageBoxMouseNull, ChatTextFontNull)

#include <cstdio>
#include <cstring>
#include <ctime>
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

char Dialog = 0;
char Other = 0;
char Input = 0;
W20wChat::Box Output;

void * Item(void * dialog, int id)
{
	if (dialog == &Dialog && id == 0x540) {
		return &Input;
	}
	return dialog == &Dialog && id == 0x53F ? &Output : nullptr;
}

std::vector<void *> Focused;

void * Focus(void * window)
{
	Focused.push_back(window);
	return nullptr;
}

struct Line
{
	std::u16string Text;
	int Color;
	bool operator==(Line const & other) const { return Text == other.Text && Color == other.Color; }
};

std::vector<Line> Lines()
{
	std::vector<Line> lines;
	for (auto const & item : Output.Items) {
		lines.push_back(Line{item.Text, item.Color});
	}
	Output.Items.clear();
	W20wChat::Log().clear();
	return lines;
}

// The events as the marks they stand for (index into Marks).
char Marks[18] = {};
std::vector<int> Signalled;

bool Signal(void * event)
{
	Signalled.push_back(static_cast<int>(static_cast<char *>(event) - Marks));
	return true;
}

std::vector<int> Taken()
{
	std::vector<int> taken = Signalled;
	Signalled.clear();
	return taken;
}

WOL::TUser Named(char const * name, unsigned flags = 0)
{
	WOL::TUser user;
	std::strcpy(user.name, name);
	user.flags = flags;
	return user;
}

void Server(char const * text, bool fromPrivate)
{
	std::vector<char> copy(text, text + std::strlen(text) + 1);
	WOL::Match_Server_Message(copy.data(), fromPrivate);
}

void TestServer()
{
	W21w::Chat chat;
	W22wBox::Scope box(1, 1); // the real box; its service run once
	std::vector<W22wBox::Shown> const & boxes = box.Boxes;
	// The dialog with the output on the stack, so it is the top one again
	// once the box is closed.
	UI::DialogStack[0] = UI::DialogStackEntry{&Dialog, 0};
	UI::DialogCount = 1;

	Server("Fail now", true);
	Server("pingFAIL", true);
	Server("RankFail", true);
	Server("WDTSideFail 3", true);
	Check("fail: four texts", Lines() == std::vector<Line>{{u"match failed", 0x40FFFF}, {u"ping failed", 0x40FFFF},
		{u"rank failed", 0x40FFFF}, {u"side failed", 0x40FFFF}});
	Check("fail: EventMatchFail each", Taken() == std::vector<int>{17, 17, 17, 17});
	Server("Fail now", false);
	Check("fail: not as a public message", Lines().empty() && Taken().empty());

	Server("exit", false);
	Check("exit: the text", Lines() == std::vector<Line>{{u"you were dropped", 0x40FFFF}});
	Check("exit: left, the box with the pump, EventAbort", chat.Leaves == 1 && boxes.size() == 1
		&& boxes[0].Text == u"you were dropped" && boxes[0].Dialog == 0xD0 && boxes[0].Buttons == std::vector<int>{1}
		&& boxes[0].Pumped && Taken() == std::vector<int>{0});

	WOL::MatchState = 4;
	WOL::MatchResult = 3;
	WOL::MatchTimeout = 7;
	WOL::MatchStateTime = 0;
	int const before = static_cast<int>(std::time(nullptr));
	Server("Working", false);
	int const after = static_cast<int>(std::time(nullptr));
	Check("working: state 4 waits", WOL::MatchState == 5 && WOL::MatchResult == 0 && WOL::MatchTimeout == 0xB4
		&& WOL::MatchStateTime >= before && WOL::MatchStateTime <= after);
	WOL::MatchState = 2;
	Server("WORKING hard", true);
	Check("working: another state kept", WOL::MatchState == 2 && WOL::MatchTimeout == 0xB4);
	Check("working: the progress text twice", Lines() == std::vector<Line>{{u"matching", -1}, {u"matching", -1}});
	WOL::MatchState = 0;
	WOL::MatchResult = 0;
	WOL::MatchTimeout = 0;
	WOL::MatchStateTime = 0;

	Server("Info 50%% there", false);
	Server("pool 12", true);
	Check("info and pool", Lines() == std::vector<Line>{{u"50% there", 0xFF8080}, {u"players 12", 0xFF8080}});

	Server("Start game 7", false);
	Check("start: not public", Taken().empty() && WOL::MatchStartText[0] == 0);
	Server("start game 7", true);
	Check("start: kept, EventMatchStart", std::strcmp(WOL::MatchStartText, "game 7") == 0
		&& Taken() == std::vector<int>{16});
	std::memset(WOL::MatchStartText, 0, sizeof(WOL::MatchStartText));

	Server("ACK", true);
	Server("nack", true);
	Server("need 2", true);
	Check("ack, nack, need: silent", Lines().empty());
	Server("acks", true);
	Server("bogus", true);
	Server("bogus", false);
	Check("unknown: private only", Lines() == std::vector<Line>{{u"unknown command", 0x40FFFF},
		{u"unknown command", 0x40FFFF}});
	Check("nothing else signalled", Taken().empty() && chat.Leaves == 1 && boxes.size() == 1);
	UI::DialogCount = 0;
	UI::DialogStack[0] = UI::DialogStackEntry{};
	UI::TopDialog = &Dialog;
}

void TestSlots()
{
	auto * const sink = new W20wSinks::ChatSink;
	sink->AddRef();
	SessionClass & session = SessionClass::Instance;
	WOL::TUser bob = Named("bob");
	WOL::TUser bot = Named("matchbot", 1);
	WOL::TUser self = Named("SELF");
	char hi[] = "hi";
	char fail[] = "Fail";
	char pool[] = "Pool 3";

	session.unknown_0C = 2;
	Check("match: public 0", sink->OnPublicMessage(0, nullptr, &bot, pool) == 0);
	sink->OnPublicMessage(0, nullptr, &bob, pool);
	Check("match: the server's public message", Lines() == std::vector<Line>{{u"players 3", 0xFF8080}});
	Check("match: private 0", sink->OnPrivateMessage(0, &bot, fail) == 0);
	sink->OnPrivateMessage(0, &bob, fail);
	Check("match: the server's private failure only", Lines() == std::vector<Line>{{u"match failed", 0x40FFFF}}
		&& Taken() == std::vector<int>{17});
	session.unknown_0C = 3;
	sink->OnPublicMessage(-1, nullptr, &bot, pool);
	WOL::ChatMuted = true;
	sink->OnPrivateMessage(0, &bot, fail);
	WOL::ChatMuted = false;
	Check("match: muted or failed nothing", Lines().empty() && Taken().empty());

	session.unknown_0C = 4;
	WOL::DisplayLatin = 1;
	sink->OnPublicMessage(0, nullptr, &bob, hi);
	sink->OnPrivateMessage(0, &bob, hi);
	sink->OnPublicMessage(0, nullptr, &bot, hi);
	sink->OnPrivateMessage(0, &bot, hi);
	sink->OnPublicMessage(0, nullptr, &self, hi);
	sink->OnPublicMessage(0, nullptr, nullptr, hi);
	Check("talk: public, private, flagged; not own, not without a user", Lines() == std::vector<Line>{
		{u"[bob] : hi", 0xF0F0}, {u"bob : hi", 0xFF8080}, {u"[matchbot] : hi", 0xFFFF00}, {u"matchbot : hi", 0xFFFF00}});
	WOL::DisplayLatin = 0;
	sink->OnPublicMessage(0, nullptr, &bob, hi);
	Check("talk: DisplayLatin off", Lines().empty());
	UI::DialogStack[0] = UI::DialogStackEntry{&Other, 0xC9};
	UI::DialogCount = 1;
	sink->OnPrivateMessage(0, &bob, hi);
	Check("talk: a setup dialog up", Lines() == std::vector<Line>{{u"bob : hi", 0xFF8080}});
	UI::DialogCount = 0;
	WOL::DisplayLatin = 1;
	session.unknown_0C = 0;
	Check("no slot that is not converted", W20wSinks::Unconverted() == 0);
	sink->Release();
}

void TestBanned()
{
	auto * const sink = new W20wSinks::ChatSink;
	sink->AddRef();
	W22wBox::Scope box(1, 1); // the real box; its service run once
	UI::DialogStack[0] = UI::DialogStackEntry{&Dialog, 0}; // the top one again after the box
	UI::DialogCount = 1;
	int const until = 1000000000;
	Check("banned: 0", sink->OnServerBannedYou(0, until) == 0);
	sink->OnServerBannedYou(1, until);
	WOL::ChatMuted = true;
	sink->OnServerBannedYou(0, until);
	WOL::ChatMuted = false;
	std::time_t const model = until;
	std::string const when = std::string("banned till ") + std::ctime(&model);
	Check("banned: once, the time as ctime writes it", box.Texts() == std::vector<std::u16string>{
		std::u16string(when.begin(), when.end())} && box.Boxes[0].Dialog == 0xD0 && box.Boxes[0].Pumped);
	UI::DialogCount = 0;
	UI::DialogStack[0] = UI::DialogStackEntry{};
	UI::TopDialog = &Dialog;
	sink->Release();
}

void TestChannelCreate()
{
	auto * const sink = new W20wSinks::ChatSink;
	sink->AddRef();
	W21w::Chat chat;
	SessionClass & session = SessionClass::Instance;
	InitialValues::g_b73e40 = "Me";
	session.idxSide = 3;
	session.PlayerColor = 5;
	WOL::TChannel channel{};
	std::strcpy(channel.name, "#chat");
	channel.maxUsers = 8;

	// The failure: told, not hosting, the name emptied; the last awaited
	// answer closes the 0xC4 dialog (the focus to the dialog below, then
	// to its input).
	UI::DialogStack[0] = UI::DialogStackEntry{&Dialog, 0x6B};
	UI::DialogStack[1] = UI::DialogStackEntry{&Other, 0xC4};
	UI::DialogCount = 2;
	WOL::HostingGame = 1;
	std::strcpy(WOL::Channel.name, "old");
	WOL::AwaitedAnswers = 0x4;
	Focused.clear();
	Check("create: 0", sink->OnChannelCreate(-1, &channel) == 0);
	Check("create failed: told", Lines() == std::vector<Line>{{u"create failed", -1}});
	Check("create failed: not hosting, no name", WOL::HostingGame == 0 && WOL::Channel.name[0] == 0);
	Check("create failed: dialog closed, focus", WOL::AwaitedAnswers == 0 && UI::DialogCount == 1
		&& Focused == std::vector<void *>{&Dialog, &Input});

	// A chat channel: told by name, kept, hosting, the join counted; the
	// dialog not up: the bit kept.
	WOL::AwaitedAnswers = 0x4;
	WOL::ChannelJoinPending = 2;
	std::strcpy(WOL::GameSeats[2].Name, "old");
	Focused.clear();
	sink->OnChannelCreate(0, &channel);
	Check("chat channel: told", Lines() == std::vector<Line>{{u"created #chat", -1}});
	Check("chat channel: kept, hosting, counted", std::strcmp(WOL::Channel.name, "#chat") == 0
		&& WOL::Channel.maxUsers == 8 && WOL::HostingGame == 1 && WOL::ChannelJoinPending == 3
		&& WOL::AwaitedAnswers == 0x4 && Focused == std::vector<void *>{&Input});
	Check("chat channel: seats kept, no extra information", std::strcmp(WOL::GameSeats[2].Name, "old") == 0
		&& chat.ExInfos.empty());

	// A game channel: the seats, the extra information (at most 40).
	channel.type = 0x29;
	UI::DialogStack[1] = UI::DialogStackEntry{&Other, 0xC4};
	UI::DialogCount = 2;
	WOL::AwaitedAnswers = 0x5;
	sink->OnChannelCreate(0, &channel);
	Check("game channel: nothing told", Lines().empty());
	Check("game channel: the first seat this player's, the rest cleared",
		std::strcmp(WOL::GameSeats[0].Name, "Me") == 0 && WOL::GameSeats[0].Side == 3
		&& WOL::GameSeats[0].Color == 5 && WOL::GameSeats[0].Accepted == 1 && WOL::GameSeats[0].unknown_1C == 0
		&& WOL::GameSeats[2].Name[0] == 0);
	Check("game channel: the extra information sent", chat.ExInfos.size() == 1 && chat.ExInfos[0].size() <= 40
		&& WOL::Channel.type == 0x29 && WOL::ChannelJoinPending == 4);
	Check("game channel: one answer still awaited", WOL::AwaitedAnswers == 0x1 && UI::DialogCount == 2);

	UI::DialogCount = 0;
	WOL::AwaitedAnswers = 0;
	WOL::HostingGame = 0;
	WOL::ChannelJoinPending = 0;
	std::memset(static_cast<void *>(&WOL::Channel), 0, sizeof(WOL::Channel));
	std::memset(static_cast<void *>(WOL::GameSeats), 0, sizeof(WOL::GameSeats));
	session.idxSide = 0;
	session.PlayerColor = 0;
	Check("no slot that is not converted", W20wSinks::Unconverted() == 0);
	sink->Release();
}

} // namespace

int main()
{
	Platform::DialogItemHandler = &Item;
	UI::TopDialog = &Dialog;
	Platform::SetEventHandler = &Signal;
	Platform::FocusHandler = &Focus;
	for (int i = 0; i < 18; ++i) {
		WOL::Events[i] = &Marks[i];
	}
	std::strcpy(SessionClass::Instance.Handle, "self");
	W20wStrings::Scope strings({
		{"WOL:MatchFail", u"match failed"},
		{"WOL:MatchFailPing", u"ping failed"},
		{"WOL:MatchFailRank", u"rank failed"},
		{"WOL:MatchFailWDTSide", u"side failed"},
		{"WOL:MatchFailExit", u"you were dropped"},
		{"GUI:MatchingProgress2", u"matching"},
		{"WOL:MatchingPlayerPool", u"players %hs"},
		{"WOL:MatchUnknownServerCommand", u"unknown command"},
		{"TXT_BANNEDTILL", u"banned till %hs"},
		{"TXT_CHANCREATE_FAILED", u"create failed"},
		{"TXT_CREATED_CHAN", u"created %s"},
	});
	{
		W20wChat::Scope boxes;
		W20wChat::Boxes() = {&Output};
		TestServer();
		TestSlots();
		TestBanned();
		TestChannelCreate();
	}
	for (void *& event : WOL::Events) {
		event = nullptr;
	}
	UI::TopDialog = nullptr;

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
