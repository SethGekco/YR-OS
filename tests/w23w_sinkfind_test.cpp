// The chat sink's find answer, slot 26 (wave 23w, WOL pass, fork A): the
// buddy search (the state by result code or channel, the channel record
// dropped or kept, the next buddy asked for and the clock kept), the find
// page's text control told the channel or the reason (only while the page
// is the top dialog), and the online command's found line to the chat
// output (FindName kept then) or nowhere outside a game frame (FindName
// emptied). The online objects are the recorders of w21w_fakes.h, the chat
// output a stand-in list box of w20w_chatlist.h, the strings a table of
// w20w_strings.h; the sink is W20wSinks's, its slot 26 called by its
// qualified name (the header still stubs it). Expected values by hand
// from the disassembly.
// VERIFIES 0x7A9970
#include "game/initialvalues.h"
#include "platform/window.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/ui.h"
#include "w20w_chatlist.h"
#include "w20w_sinks.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w24m_g1_standins.h" // a glyphless game font (FIX ChatTextFontNull)
#include "wol/channelusers.h"
#include "wol/dictionaries.h"
#include "wol/eventsinks.h"
#include "wol/lists.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

namespace WOL {
extern int LastFindTime; // 0xB779D0 (wol/flowcommon.h)
}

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
char Page = 0;
char Field = 0;
W20wChat::Box Output;
std::vector<std::u16string> FieldTexts;

void * Item(void * dialog, int id)
{
	if (dialog == &Dialog && id == 0x53F) {
		return &Output;
	}
	if (dialog == &Page && id == 0x5C8) {
		return &Field;
	}
	return nullptr;
}

std::intptr_t Send(void * window, unsigned message, std::uintptr_t, std::intptr_t lParam)
{
	if (window == &Field && message == 0x4B2) {
		FieldTexts.emplace_back(reinterpret_cast<char16_t const *>(lParam));
	}
	return 0;
}

Wstring & Asked()
{
	return InitialValues::g_b73acc;
}

std::string Text(Wstring const & text)
{
	return text.PeekBuffer();
}

int State(char const * name)
{
	int * state = nullptr;
	return WOL::BuddyStates.FindValue(Wstring(name), &state) && state != nullptr ? *state : -1;
}

bool Has_Channel(char const * name)
{
	WOL::TChannel * channel = nullptr;
	return WOL::BuddyChannels.FindValue(Wstring(name), &channel) && channel != nullptr;
}

WOL::TChannel Channel_Named(int type, char const * name, unsigned flags = 0)
{
	WOL::TChannel channel;
	channel.type = type;
	channel.reserved = flags;
	std::strcpy(channel.name, name);
	return channel;
}

std::vector<std::string> Finds_Left()
{
	std::vector<std::string> names;
	for (int i = 0; i < WOL::BuddyFinds.Count; ++i) {
		names.emplace_back(WOL::BuddyFinds.Items[i].PeekBuffer());
	}
	return names;
}

void TestBuddySearch(W20wSinks::ChatSink * sink)
{
	W21w::Chat chat;
	WOL::Clear_Table(WOL::BuddyStates);
	WOL::Clear_Table(WOL::BuddyChannels);
	WOL::BuddyChannels.Insert(Wstring("Bob"), Channel_Named(0, "Lob_41_0"));
	WOL::BuddyFinds.Clear();
	WOL::BuddyFinds.Insert(Wstring("Cid"), 0);
	WOL::BuddyFinds.Insert(Wstring("Dan"), 1);
	Asked() = Wstring("Bob");
	int const before = static_cast<int>(std::time(nullptr));
	WOL::LastFindTime = 0;
	sink->WOL::CChatEventSink::OnFind(0x40131, nullptr);
	Check("buddy, no channel: online (3), the channel record dropped", State("Bob") == 3 && !Has_Channel("Bob"));
	Check("buddy: the next one taken and asked for, the clock kept", Text(Asked()) == "Cid"
		&& Finds_Left() == std::vector<std::string>{"Dan"} && chat.Finds == std::vector<std::string>{"Cid"}
		&& WOL::LastFindTime >= before);

	// Offline and find disabled; another code keeps the known state.
	sink->WOL::CChatEventSink::OnFind(0x40130, nullptr);
	Check("buddy: offline (2)", State("Cid") == 2 && Text(Asked()) == "Dan");
	sink->WOL::CChatEventSink::OnFind(0x40132, nullptr);
	Check("buddy: find disabled (1), none left: nothing asked", State("Dan") == 1 && Text(Asked()).empty()
		&& chat.Finds.size() == 2);
	WOL::BuddyStates.Insert(Wstring("Eve"), 6);
	Asked() = Wstring("Eve");
	sink->WOL::CChatEventSink::OnFind(0x40199, nullptr);
	Check("buddy: another code keeps the state (the newer node first)", State("Eve") == 6);

	// Chat channels.
	struct Case
	{
		char const * Channel;
		int State;
	};
	for (Case const & each : {Case{"Lob_40_3", 7}, Case{"Lob_35_0", 8}, Case{"Lob_41_2", 4}}) {
		Asked() = Wstring("Fay");
		WOL::TChannel channel = Channel_Named(0, each.Channel);
		sink->WOL::CChatEventSink::OnFind(0, &channel);
		WOL::TChannel * kept = nullptr;
		bool const has = WOL::BuddyChannels.FindValue(Wstring("Fay"), &kept);
		Check(each.Channel, State("Fay") == each.State && has && std::strcmp(kept->name, each.Channel) == 0);
	}

	// Game channels: 5, in a tour by the listed game's flags.
	WOL::Channels.Clear();
	WOL::Channels.Insert(Channel_Named(0x29, "other"), 0);
	WOL::Channels.Insert(Channel_Named(0x29, "GAME7", 0x1000), 1);
	WOL::Channels.Insert(Channel_Named(0x29, "game8", 0x800), 2);
	SessionClass::Instance.GameMode = 0;
	Asked() = Wstring("Gus");
	WOL::TChannel game = Channel_Named(0x29, "game7", 0x1000);
	sink->WOL::CChatEventSink::OnFind(0, &game);
	Check("game channel: 5 outside a tour", State("Gus") == 5);
	SessionClass::Instance.GameMode = 4;
	Asked() = Wstring("Gus");
	sink->WOL::CChatEventSink::OnFind(0, &game);
	Check("game channel in a tour: flag 0x1000 of the listed game (any case): 8", State("Gus") == 8);
	Asked() = Wstring("Gus");
	game = Channel_Named(0x29, "game8");
	sink->WOL::CChatEventSink::OnFind(0, &game);
	Check("game channel in a tour: flag 0x800: 7", State("Gus") == 7);
	Asked() = Wstring("Gus");
	game = Channel_Named(0x29, "game9", 0x1000);
	sink->WOL::CChatEventSink::OnFind(0, &game);
	Check("game channel in a tour, not listed: 5", State("Gus") == 5);
	SessionClass::Instance.GameMode = 0;
	WOL::Channels.Clear();
	WOL::Clear_Table(WOL::BuddyStates);
	WOL::Clear_Table(WOL::BuddyChannels);
}

void TestFindPage(W20wSinks::ChatSink * sink)
{
	FieldTexts.clear();
	UI::DialogStack[0] = UI::DialogStackEntry{&Page, 0xCF};
	UI::DialogCount = 1;
	UI::TopDialog = &Page;
	sink->WOL::CChatEventSink::OnFind(0x40132, nullptr);
	sink->WOL::CChatEventSink::OnFind(0x40130, nullptr);
	sink->WOL::CChatEventSink::OnFind(0x40131, nullptr);
	sink->WOL::CChatEventSink::OnFind(0x12345, nullptr);
	WOL::TChannel channel = Channel_Named(0, "Lob_41_9");
	sink->WOL::CChatEventSink::OnFind(0, &channel);
	channel = Channel_Named(0, "Lob_41_3");
	sink->WOL::CChatEventSink::OnFind(0, &channel);
	channel = Channel_Named(0x29, "Lob_41_3");
	sink->WOL::CChatEventSink::OnFind(0, &channel);
	std::vector<std::u16string> expected{u"page hidden", u"page offline", u"page nowhere", u"page offline",
		u"East 2", u"North", u"Lob_41_3"};
	if constexpr (Fixes::Enabled) {
		// FIX WOLFindLobbyNegative: the executable reads the word before
		// LobbyNames for a negative number.
		channel = Channel_Named(0, "Lob_41_-1");
		sink->WOL::CChatEventSink::OnFind(0, &channel);
		expected.push_back(u"Lob_41_-1");
	}
	Check("find page: the reasons, the lobbies, the channel names", FieldTexts == expected);
	UI::TopDialog = &Dialog;
	sink->WOL::CChatEventSink::OnFind(0x40130, nullptr);
	Check("find page not on top: nothing", FieldTexts.size() == expected.size() && Output.Items.empty());
	UI::DialogCount = 0;
}

void TestFoundLine(W20wSinks::ChatSink * sink)
{
	Output.Items.clear();
	UI::TopDialog = &Dialog;
	std::strcpy(WOL::FindName, "zed");
	sink->WOL::CChatEventSink::OnFind(0x40130, nullptr);
	sink->WOL::CChatEventSink::OnFind(0x40131, nullptr);
	sink->WOL::CChatEventSink::OnFind(0x40132, nullptr);
	sink->WOL::CChatEventSink::OnFind(7, nullptr);
	WOL::TChannel channel = Channel_Named(0, "Lob_41_8");
	sink->WOL::CChatEventSink::OnFind(0, &channel);
	channel = Channel_Named(0x29, "game3");
	sink->WOL::CChatEventSink::OnFind(0, &channel);
	std::vector<std::u16string> lines;
	for (W20wChat::Box::Item const & item : Output.Items) {
		lines.push_back(item.Text);
	}
	Check("found lines to the chat output", lines == std::vector<std::u16string>{u"zed offline", u"zed nowhere",
		u"zed hidden", u"zed offline", u"zed in West 2", u"zed in game3"});
	Check("found lines: FindName kept", std::strcmp(WOL::FindName, "zed") == 0);
	UI::TopDialog = nullptr;
	sink->WOL::CChatEventSink::OnFind(0x40130, nullptr);
	Check("no top dialog, no game frame: nothing shown, FindName emptied", Output.Items.size() == 6
		&& WOL::FindName[0] == 0);
}

} // namespace

int main()
{
	Check("start: no buddy asked for", Asked().Length() == 0);
	W20wStrings::Scope strings({{"TXT_FINDPAGE_NOT_ONLINE", u"page offline"},
		{"TXT_FINDPAGE_NOT_IN_CHANNEL", u"page nowhere"}, {"TXT_FINDPAGE_FIND_DISABLED", u"page hidden"},
		{"TXT_USER_NOT_ONLINE", u"%s offline"}, {"TXT_USER_NOT_IN_CHANNEL", u"%s nowhere"},
		{"TXT_USER_FIND_DISABLED", u"%s hidden"}, {"TXT_USER_FOUND", u"%s in %s"}});
	WOL::LobbyNames[0] = reinterpret_cast<WideChar const *>(u"West");
	WOL::LobbyNames[1] = reinterpret_cast<WideChar const *>(u"East");
	WOL::LobbyNames[3] = reinterpret_cast<WideChar const *>(u"North");
	auto * const savedItems = Platform::DialogItemHandler;
	auto * const savedSend = Platform::SendMessageHandler;
	Platform::DialogItemHandler = &Item;
	Platform::SendMessageHandler = &Send;
	auto * const sink = new W20wSinks::ChatSink();
	{
		W20wChat::Scope boxes;
		W20wChat::Boxes() = {&Output};
		TestBuddySearch(sink);
		TestFindPage(sink);
		TestFoundLine(sink);
	}
	Platform::SendMessageHandler = savedSend;
	Platform::DialogItemHandler = savedItems;
	UI::TopDialog = nullptr;
	if (failures != 0) {
		std::printf("%d failed\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
