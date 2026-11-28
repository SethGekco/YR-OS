// The chat sink's slot 24, a user kicked (wave 21w, WOL pass): muted or
// failed nothing; the kicked channel's name made first (a channel's own
// name; a quick lobby's shown name through the narrow "%s", so its first
// character, with the lobby's number after it from the second lobby of a
// name on; nothing for a negative number; the prefix compared without
// case). Another user: TXT_USER_KICKED with the kicked user's, the
// channel's and the kicker's names to the chat output unless the rows are
// full; the user removed (User_Left). The player: in a chat channel
// TXT_YOURE_KICKED with the channel's and the kicker's names in the
// message box (the pump its service) and the lobby number one more; in a
// game channel that text, or TXT_CHANNEL_FULL when the channel is full,
// added to the lobby's chat output; then the player's leaving
// (TXT_YOULEFT). The lobby's lists (0, false) and the channel list
// refreshed after every kick. A kick asked for by name (narrowed): the
// first user of the name without case, nothing for no name or no match.
// The lobby's lists' refresh is the real one (0x783C80, converted in wave
// 22w), counted by the emptyings (LB_RESETCONTENT) of the lobby's user
// list (0x53E, a stand-in box; no lobby, nothing emptied); the message
// box is the lobby pass's
// real one (0x5E2CD0, watched through w22w_box.h: its dialog 0xD0 with the
// OK button, the text, the pump its service run once); the channel list's
// refresh (0x781480, converted in wave 21b) is counted by the emptyings
// (LB_RESETCONTENT) of the lobby's channel list (0x6EE, another stand-in
// box; no lobby, no refresh); the output the stand-in list box of
// w20w_chatlist.h, the
// strings a table of w20w_strings.h. Expected values by hand from the
// disassembly.
// VERIFIES 0x7AB670
// VERIFIES 0x7A28B0
#include "w24m_g1_standins.h"
#include "runtime/fixes.h"
#include "w24u_b_standins.h" // the dialog scale's measure (FIX ScaleControlZeroBase), an input manager
#include "game/initialvalues.h"
#include "platform/window.h"
#include "rules/rulesclass.h"
#include "runtime/dictionary.h"
#include "runtime/wstring.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/netshare.h"
#include "ui/ui.h"
#include "w20w_chatlist.h"
#include "w20w_sinks.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w22w_box.h"
#include "wol/channelusers.h"
#include "wol/eventsinks.h"
#include "wol/gamestart.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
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

char Lobby = 0;
char Input = 0;
W20wChat::Box Output;
W20wChat::Box ChannelBox; // the lobby's channel list (0x6EE)
W20wChat::Box UserBox;    // the lobby's user list (0x53E)
NodeNameType OpenNode{};

void * Item(void * dialog, int id)
{
	if (dialog == &Lobby && id == 0x53F) {
		return &Output;
	}
	if (dialog == &Lobby && id == 0x6EE) {
		return &ChannelBox;
	}
	if (dialog == &Lobby && id == 0x53E) {
		return &UserBox;
	}
	return dialog == &Lobby && id == 0x540 ? &Input : nullptr;
}

void * Focus(void *)
{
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

// The seams' handlers for a test's life.
struct Seams
{
	W22wBox::Scope Box{1, 1}; // the real box; its service run once
	Seams()
	{
		ChannelBox.Messages.clear();
		UserBox.Messages.clear();
	}
	// The lobby's lists' refreshes: the user list's emptyings.
	int UserLists() const
	{
		return static_cast<int>(std::count(UserBox.Messages.begin(), UserBox.Messages.end(), 0x184u));
	}
	// The channel list's refreshes: its emptyings.
	int ChannelLists() const
	{
		return static_cast<int>(std::count(ChannelBox.Messages.begin(), ChannelBox.Messages.end(), 0x184u));
	}
};

// The lobby alone on the dialog stack, its input and output there.
void Lobby_Up()
{
	UI::DialogStack[0] = UI::DialogStackEntry{&Lobby, 0x113};
	UI::DialogCount = 1;
	UI::TopDialog = &Lobby;
	UI::TopDialogValue = 0x113;
}

void Reset_Online()
{
	std::memset(static_cast<void *>(&WOL::Channel), 0, sizeof(WOL::Channel));
	std::memset(static_cast<void *>(WOL::GameSeats), 0, sizeof(WOL::GameSeats));
	WOL::Users.Clear();
	WOL::HostingGame = 0;
	WOL::GamePhase = 0;
	WOL::ChatMuted = false;
	WOL::LobbyNumber = 4;
	SessionClass & session = SessionClass::Instance;
	session.unknown_0C = 0;
	session.Suspended = 0;
	// Two rows, the first open: not full.
	session.ScenarioMaxPlayers = 2;
	session.MPlayerMax = 2;
	for (NodeNameType *& node : session.PlayerRowNodes) {
		node = nullptr;
	}
	session.PlayerRowNodes[0] = &OpenNode;
	Lobby_Up();
	Output.Items.clear();
	W20wChat::Log().clear();
}

WOL::TChannel Channel_Named(char const * name)
{
	WOL::TChannel channel{};
	std::strcpy(channel.name, name);
	return channel;
}

void Add_Users(std::vector<char const *> const & names)
{
	for (char const * name : names) {
		WOL::Users.Insert(W21w::User(name), WOL::Users.Count);
	}
}

// ---- tests -----------------------------------------------------------------

void TestSilent()
{
	auto * const sink = new W20wSinks::ChatSink;
	sink->AddRef();
	Seams seams;
	Reset_Online();
	Add_Users({"Al", "Bob"});
	WOL::TChannel channel = Channel_Named("#Lobby");
	WOL::TUser bob = W21w::User("Bob");
	WOL::TUser op = W21w::User("Op");
	std::strcpy(WOL::KickedChannelName, "x");

	WOL::ChatMuted = true;
	Check("muted: 0", sink->OnUserKick(0, &channel, &bob, &op) == 0);
	WOL::ChatMuted = false;
	Check("failed: 0", sink->OnUserKick(-1, &channel, &bob, &op) == 0);
	Check("muted, failed: nothing", std::strcmp(WOL::KickedChannelName, "x") == 0 && WOL::Users.Count == 2
		&& seams.UserLists() == 0 && seams.ChannelLists() == 0 && Lines().empty());
	WOL::Users.Clear();
	sink->Release();
}

void TestOtherKicked()
{
	auto * const sink = new W20wSinks::ChatSink;
	sink->AddRef();
	Seams seams;
	Reset_Online();
	Add_Users({"Al", "Bob"});
	WOL::TChannel channel = Channel_Named("#Lobby");
	std::strcpy(WOL::Channel.name, "#Lobby");
	WOL::TUser bob = W21w::User("Bob");
	WOL::TUser op = W21w::User("Op");

	// Rows open: told; Bob gone (User_Left refreshes once, the kick once
	// more), the channel list refreshed.
	Check("other: 0", sink->OnUserKick(0, &channel, &bob, &op) == 0);
	Check("other: told", Lines() == std::vector<Line>{{u"Bob kicked from #Lobby by Op", -1}});
	Check("other: the channel's name", std::strcmp(WOL::KickedChannelName, "#Lobby") == 0);
	Check("other: removed, refreshed", WOL::Users.Count == 1 && std::strcmp(WOL::Users.Items[0].name, "Al") == 0
		&& seams.UserLists() == 2 && seams.ChannelLists() == 1);
	Check("other: no box, the lobby number kept", seams.Box.Boxes.empty() && WOL::LobbyNumber == 4);

	// The rows full (the open row taken): not told, the rest the same.
	SessionClass::Instance.PlayerRowNodes[0] = nullptr;
	WOL::TUser al = W21w::User("Al");
	sink->OnUserKick(0, &channel, &al, &op);
	Check("rows full: not told", Lines().empty());
	Check("rows full: removed, refreshed", WOL::Users.Count == 0 && seams.UserLists() == 4
		&& seams.ChannelLists() == 2);
	WOL::Users.Clear();
	sink->Release();
}

void TestLobbyNames()
{
	auto * const sink = new W20wSinks::ChatSink;
	sink->AddRef();
	Seams seams;
	Reset_Online();
	WideChar const * const delta = reinterpret_cast<WideChar const *>(u"Delta");
	WOL::LobbyNames[3] = delta;
	WOL::TUser bob = W21w::User("Bob");
	WOL::TUser op = W21w::User("Op");
	struct Case
	{
		char const * Channel;
		char const * Name;
	};
	// 3: lobby 0, index 3; 11: lobby 1 ("2"), index 3; -3: a negative
	// index (nothing); 5: no name kept ("(null)").
	for (Case const & item : {Case{"Lob_41_3", "D"}, Case{"lob_41_11", "D 2"}, Case{"Lob_41_-3", ""},
			Case{"Lob_41_5", "(null)"}, Case{"Lob_4", "Lob_4"}}) {
		if (!Fixes::Enabled && std::strcmp(item.Channel, "Lob_41_-3") == 0) {
			continue; // the executable reads before LobbyNames (FIX WOLKickedLobbyNegative)
		}
		WOL::TChannel channel = Channel_Named(item.Channel);
		std::strcpy(WOL::KickedChannelName, "stale");
		sink->OnUserKick(0, &channel, &bob, &op);
		std::string const what = std::string("lobby name: ") + item.Channel;
		Check(what.c_str(), std::strcmp(WOL::KickedChannelName, item.Name) == 0);
	}
	Lines();
	WOL::LobbyNames[3] = nullptr;
	sink->Release();
}

void TestPlayerKicked()
{
	auto * const sink = new W20wSinks::ChatSink;
	sink->AddRef();
	SessionClass & session = SessionClass::Instance;
	WOL::TUser me = W21w::User("Me", 0x8000);
	WOL::TUser op = W21w::User("Op");

	// A chat channel: the message box, the lobby number one more; the
	// leaving told; the channel list refreshed by the leaving and the kick.
	{
		Seams seams;
		Reset_Online();
		Add_Users({"Me", "Op"});
		WOL::TChannel channel = Channel_Named("#Lobby");
		std::strcpy(WOL::Channel.name, "#Lobby");
		Check("chat: 0", sink->OnUserKick(0, &channel, &me, &op) == 0);
		Check("chat: the box", seams.Box.Texts() == std::vector<std::u16string>{u"kicked from #Lobby by Op"}
			&& seams.Box.Boxes[0].Dialog == 0xD0 && seams.Box.Boxes[0].Buttons == std::vector<int>{1}
			&& seams.Box.Boxes[0].Pumped);
		Check("chat: the lobby number", WOL::LobbyNumber == 5);
		Check("chat: left", Lines() == std::vector<Line>{{u"you left #Lobby", -1}});
		Check("chat: the channel and the users cleared", WOL::Users.Count == 0 && WOL::Channel.name[0] == 0);
		Check("chat: refreshed", seams.UserLists() == 1 && seams.ChannelLists() == 2);
	}

	// A game channel with room: the text added to the lobby's output
	// before the leaving's; no box, the lobby number kept.
	{
		Seams seams;
		Reset_Online();
		WOL::TChannel channel = Channel_Named("game1");
		WOL::Channel.type = 0x29;
		std::strcpy(WOL::Channel.name, "game1");
		sink->OnUserKick(0, &channel, &me, &op);
		Check("game: added, then left", Lines() == std::vector<Line>{{u"kicked from game1 by Op", -1},
			{u"you left game1", -1}});
		Check("game: no box", seams.Box.Boxes.empty() && WOL::LobbyNumber == 4);
		Check("game: refreshed", seams.UserLists() == 1 && seams.ChannelLists() == 2);
	}

	// A full game channel (three players for two rows): TXT_CHANNEL_FULL.
	{
		Seams seams;
		Reset_Online();
		NodeNameType nodes[3]{};
		for (NodeNameType & node : nodes) {
			NodeNameType::Array.AddItem(&node);
		}
		WOL::TChannel channel = Channel_Named("game2");
		WOL::Channel.type = 0x29;
		std::strcpy(WOL::Channel.name, "game2");
		sink->OnUserKick(0, &channel, &me, &op);
		Check("full: added, then left", Lines() == std::vector<Line>{{u"channel full", -1}, {u"you left game2", -1}});
		Check("full: no box", seams.Box.Boxes.empty() && WOL::LobbyNumber == 4);
		NodeNameType::Array.Clear();
	}

	// A game channel without the lobby up: nothing added (the leaving's
	// text has no output either).
	{
		Seams seams;
		Reset_Online();
		UI::DialogCount = 0;
		UI::TopDialog = nullptr;
		UI::TopDialogValue = 0;
		WOL::TChannel channel = Channel_Named("game3");
		WOL::Channel.type = 0x29;
		std::strcpy(WOL::Channel.name, "game3");
		sink->OnUserKick(0, &channel, &me, &op);
		Check("no lobby: nothing added", Lines().empty() && seams.Box.Boxes.empty());
		// Neither refresh finds the lobby: nothing emptied.
		Check("no lobby: no list emptied", seams.UserLists() == 0 && seams.ChannelLists() == 0);
	}
	session.unknown_0C = 0;
	sink->Release();
}

void TestKickByName()
{
	W21w::Chat chat;
	Reset_Online();
	Add_Users({"Al", "Bob", "bob"});
	WOL::Kick_User(reinterpret_cast<WideChar const *>(u"BOB"));
	WOL::Kick_User(reinterpret_cast<WideChar const *>(u"Cy"));
	WOL::Kick_User(nullptr);
	Check("kick by name: the first of the name, without case", chat.Kicks == std::vector<std::string>{"Bob"});
	Check("kick by name: the list kept", WOL::Users.Count == 3);
	WOL::Users.Clear();
}

} // namespace

int main()
{
	// The active ladder table the lists read unchecked (FIX
	// WOLLobbyNoLadders), lent in both builds: an empty one, nobody ranked.
	static Dictionary<Wstring, WOL::TLadder> noLadders(8, &NetShare::HashName);
	WOL::ActiveLadders = &noLadders;
	RulesClass::Instance = new RulesClass;
	NetShare::OpenSlot = &OpenNode;
	Platform::DialogItemHandler = &Item;
	Platform::FocusHandler = &Focus;
	InitialValues::g_b73e40 = "Me";
	W20wStrings::Scope strings({
		{"TXT_USER_KICKED", u"%s kicked from %s by %s"},
		{"TXT_YOURE_KICKED", u"kicked from %s by %s"},
		{"TXT_CHANNEL_FULL", u"channel full"},
		{"TXT_YOULEFT", u"you left %s"},
	});
	{
		W20wChat::Scope boxes;
		W20wChat::Boxes() = {&Output, &ChannelBox, &UserBox};
		TestSilent();
		TestOtherKicked();
		TestLobbyNames();
		TestPlayerKicked();
		TestKickByName();
	}
	UI::DialogCount = 0;
	UI::TopDialog = nullptr;
	WOL::Users.Clear();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
