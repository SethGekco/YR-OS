// The chat's speaker filter and the talk slots of the chat sink (wave 20b,
// upper range): WOL::Shows_Talk_From (0x77D4C0) and CChatEventSink's
// OnPrivateAction (0x7AAFB0), OnPublicAction (0x7AB170),
// OnPublicUnicodeMessage (0x7A8ED0), OnPrivateUnicodeMessage (0x7A9110),
// OnPrivateUnicodeAction (0x7AB0A0) and OnPublicUnicodeAction
// (0x7AB260), on the stand-in chat output (tests/w20w_chatlist.h).
//
// Filter: without DisplayBuddies and DisplayClan, or without the dialog of
// value 0x113, or with the player's nickname ("me") in no user's name
// (_stricmp), everything shows. The player's own entry ("ME", squad
// "CLAN"): with DisplayClan alone a user of squad "clan" shows, "B" and a
// null user not; with DisplayBuddies alone a user named "Pal" (a buddy)
// shows, "pal" (case kept) not; with both either shows, neither not.
// Slots (the session's Handle "self"; DisplayLatin 1, DisplayAsian 0):
// "bob" waving privately: "bob waves", colour 0xFF00FF; publicly 0x3050FF.
// Nothing when muted, on failure, without a user, from "SELF" (the player,
// _stricmp), or with DisplayLatin 0 unless the user is flagged (bit 0) or
// the dialog of value 0xC2 or 0xC9 is up; nothing when the filter says no.
// Wide: "[bob] : hi" 0xF0F0 public, "bob : hi" 0xFF8080 private, a flagged
// user's 0xFFFF00; an action "bob hi" 0xFF00FF private, 0x3050FF public.
// Text that cannot be narrowed (U+4F60) shows by DisplayAsian.
// OnChannelLeave (0x7A70E0) and OnLogout (0x7A5220): the user has left
// (User_Left 0x785740, converted in wave 21w: a user of no channel, not in
// the list, ends in the lists' refresh 0x783C80, converted in wave 22w and
// counted by the emptyings, LB_RESETCONTENT, of the user list 0x53E of the
// dialog 0x113, a stand-in box) unless the result is negative.
// Expected values by hand from the disassembly.
// VERIFIES 0x77D4C0
// VERIFIES 0x7AAFB0
// VERIFIES 0x7AB170
// VERIFIES 0x7A8ED0
// VERIFIES 0x7A9110
// VERIFIES 0x7AB0A0
// VERIFIES 0x7AB260
// VERIFIES 0x7A70E0
// VERIFIES 0x7A5220
#include "game/initialvalues.h"
#include "platform/window.h"
#include "session/sessionclass.h"
#include "ui/ui.h"
#include "w20w_chatlist.h"
#include "w20w_sinks.h"
#include "wol/channelusers.h"
#include "wol/chatfilter.h"
#include "wol/eventsinks.h"
#include "wol/lists.h"
#include "wol/lobbylist.h"
#include "runtime/dictionary.h"
#include "ui/netshare.h"
#include "w24m_g1_standins.h" // a mouse and a glyphless game font (FIX MessageBoxMouseNull, ChatTextFontNull)

#include <algorithm>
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

char Dialog = 0;
char Other = 0;
W20wChat::Box Output;
W20wChat::Box UserList; // the user list (0x53E) of the dialog 0x113 Up puts up

void * Item(void * dialog, int id)
{
	if (dialog == &Other && id == 0x53E) {
		return &UserList;
	}
	return dialog == &Dialog && id == 0x53F ? &Output : nullptr;
}

WOL::TUser Named(char const * name, char const * squad = "", unsigned flags = 0)
{
	WOL::TUser user;
	std::strcpy(user.name, name);
	std::strcpy(user.squadname, squad);
	user.flags = flags;
	return user;
}

void Up(std::vector<int> const & values)
{
	UI::DialogCount = 0;
	for (int value : values) {
		UI::DialogStack[UI::DialogCount] = UI::DialogStackEntry{&Other, value};
		++UI::DialogCount;
	}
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

void TestFilter()
{
	WOL::TUser const clan = Named("x", "clan");
	WOL::TUser const stranger = Named("y", "B");
	WOL::TUser const pal = Named("Pal", "B");
	WOL::TUser const lower = Named("pal", "B");
	WOL::DisplayBuddies = false;
	WOL::DisplayClan = false;
	Up({0x113});
	Check("no option: shown", WOL::Shows_Talk_From(&stranger) && WOL::Shows_Talk_From(nullptr));
	WOL::DisplayClan = true;
	Up({});
	Check("no chat dialog: shown", WOL::Shows_Talk_From(&stranger));
	Up({0x113});
	InitialValues::g_b73e40 = "nobody";
	Check("the player not listed: shown", WOL::Shows_Talk_From(&stranger));
	InitialValues::g_b73e40 = "me";
	Check("clan: the same squad", WOL::Shows_Talk_From(&clan));
	Check("clan: another squad, no user", !WOL::Shows_Talk_From(&stranger) && !WOL::Shows_Talk_From(nullptr));
	Check("clan: a buddy is not enough", !WOL::Shows_Talk_From(&pal));
	WOL::DisplayClan = false;
	WOL::DisplayBuddies = true;
	Check("buddies: a buddy", WOL::Shows_Talk_From(&pal));
	Check("buddies: case kept, the squad not enough", !WOL::Shows_Talk_From(&lower) && !WOL::Shows_Talk_From(&clan));
	Check("buddies: no user", !WOL::Shows_Talk_From(nullptr));
	WOL::DisplayClan = true;
	Check("both: squad or buddy", WOL::Shows_Talk_From(&clan) && WOL::Shows_Talk_From(&pal));
	Check("both: neither, no user", !WOL::Shows_Talk_From(&stranger) && !WOL::Shows_Talk_From(nullptr));
	WOL::DisplayBuddies = false;
	WOL::DisplayClan = false;
}

void TestSlots()
{
	auto * const chat = new W20wSinks::ChatSink;
	chat->AddRef();
	WOL::TUser bob = Named("bob");
	WOL::TUser flagged = Named("bob", "", 1);
	WOL::TUser self = Named("SELF");
	char waves[] = "waves";
	WideChar hi[] = u"hi";
	WideChar asian[] = {0x4F60, 0};
	WOL::DisplayLatin = 1;
	WOL::DisplayAsian = 0;
	Up({});
	Lines();

	Check("action: 0", chat->OnPrivateAction(0, &bob, waves) == 0);
	chat->OnPublicAction(0, nullptr, &bob, waves);
	Check("actions: private and public", Lines() == std::vector<Line>{{u"bob waves", 0xFF00FF}, {u"bob waves", 0x3050FF}});
	WOL::ChatMuted = true;
	chat->OnPrivateAction(0, &bob, waves);
	WOL::ChatMuted = false;
	chat->OnPrivateAction(-1, &bob, waves);
	chat->OnPrivateAction(0, nullptr, waves);
	chat->OnPrivateAction(0, &self, waves);
	Check("action: muted, failed, no user, the player: nothing", Lines().empty());
	WOL::DisplayLatin = 0;
	chat->OnPrivateAction(0, &bob, waves);
	Check("action: DisplayLatin 0: nothing", Lines().empty());
	chat->OnPrivateAction(0, &flagged, waves);
	Up({0xC9});
	chat->OnPrivateAction(0, &bob, waves);
	Up({0xC2});
	chat->OnPublicAction(0, nullptr, &bob, waves);
	Check("action: flagged, dialog 0xC9, dialog 0xC2", Lines() == std::vector<Line>{{u"bob waves", 0xFF00FF},
		{u"bob waves", 0xFF00FF}, {u"bob waves", 0x3050FF}});
	WOL::DisplayLatin = 1;
	Up({0x113});
	WOL::DisplayBuddies = true;
	chat->OnPrivateAction(0, &bob, waves);
	Check("action: the filter says no", Lines().empty());
	WOL::DisplayBuddies = false;
	Up({});

	Check("message: 0", chat->OnPublicUnicodeMessage(0, nullptr, &bob, hi) == 0);
	chat->OnPrivateUnicodeMessage(0, &bob, hi);
	chat->OnPublicUnicodeMessage(0, nullptr, &flagged, hi);
	chat->OnPrivateUnicodeMessage(0, &flagged, hi);
	Check("messages: public, private, flagged", Lines() == std::vector<Line>{{u"[bob] : hi", 0xF0F0},
		{u"bob : hi", 0xFF8080}, {u"[bob] : hi", 0xFFFF00}, {u"bob : hi", 0xFFFF00}});
	chat->OnPublicUnicodeMessage(0, nullptr, &bob, asian);
	chat->OnPrivateUnicodeMessage(0, &self, hi);
	chat->OnPrivateUnicodeMessage(-2, &bob, hi);
	chat->OnPrivateUnicodeMessage(0, nullptr, hi);
	Check("message: not narrowable without DisplayAsian, the player, failed, no user: nothing", Lines().empty());
	WOL::DisplayAsian = 1;
	chat->OnPublicUnicodeMessage(0, nullptr, &bob, asian);
	Check("message: DisplayAsian", Lines() == std::vector<Line>{{std::u16string(u"[bob] : ") + u'\u4F60', 0xF0F0}});
	WOL::DisplayAsian = 0;

	Check("wide action: 0", chat->OnPrivateUnicodeAction(0, &bob, hi) == 0);
	chat->OnPublicUnicodeAction(0, nullptr, &bob, hi);
	chat->OnPublicUnicodeAction(0, nullptr, &bob, asian);
	chat->OnPublicUnicodeAction(0, nullptr, &flagged, asian);
	Check("wide actions: private, public; Asian only flagged", Lines() == std::vector<Line>{{u"bob hi", 0xFF00FF},
		{u"bob hi", 0x3050FF}, {std::u16string(u"bob ") + u'\u4F60', 0x3050FF}});
	WOL::ChatMuted = true;
	chat->OnPublicUnicodeAction(0, nullptr, &bob, hi);
	chat->OnPublicUnicodeMessage(0, nullptr, &bob, hi);
	WOL::ChatMuted = false;
	Check("wide: muted", Lines().empty());

	int const users = WOL::Users.Count;
	Up({0x113});
	UserList.Messages.clear();
	Check("leave: 0", chat->OnChannelLeave(0, nullptr, &bob) == 0);
	chat->OnChannelLeave(-1, nullptr, &self);
	Check("logout: 0", chat->OnLogout(0, &flagged) == 0);
	chat->OnLogout(-1, &self);
	int const refreshes = static_cast<int>(std::count(UserList.Messages.begin(), UserList.Messages.end(), 0x184u));
	Up({});
	Check("leave and logout: the user left unless failed (one refresh each)",
		refreshes == 2 && WOL::Users.Count == users);
	Check("no slot that is not converted", W20wSinks::Unconverted() == 0);
	chat->Release();
}

} // namespace

int main()
{
	auto * const savedItems = Platform::DialogItemHandler;
	Platform::DialogItemHandler = &Item;
	void * const savedTop = UI::TopDialog;
	UI::TopDialog = &Dialog;
	std::strcpy(SessionClass::Instance.Handle, "self");
	Wstring const savedNick = InitialValues::g_b73e40;
	WOL::Users.Insert(Named("other", "A"), 0);
	WOL::Users.Insert(Named("ME", "CLAN"), 1);
	WOL::Buddies.Insert(Wstring("Pal"), 0);
	// The ladder table the online code always has (Find_Ladder reads it
	// unchecked when the lobby lists are refreshed, FIX WOLLobbyNoLadders),
	// lent in both builds: an empty one, no rank found.
	Dictionary<Wstring, WOL::TLadder> ladders(8, &NetShare::HashName);
	Dictionary<Wstring, WOL::TLadder> * const savedLadders = WOL::ActiveLadders;
	WOL::ActiveLadders = &ladders;
	{
		W20wChat::Scope boxes;
		W20wChat::Boxes() = {&Output, &UserList};
		TestFilter();
		TestSlots();
	}
	WOL::ActiveLadders = savedLadders;
	WOL::Users.Clear();
	WOL::Buddies.Clear();
	InitialValues::g_b73e40 = savedNick;
	UI::DialogCount = 0;
	UI::TopDialog = savedTop;
	Platform::DialogItemHandler = savedItems;
	SessionClass::Instance.Handle[0] = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
