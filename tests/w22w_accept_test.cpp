// VERIFIES 0x77EBA0
// VERIFIES 0x7A2750
// VERIFIES 0x7A27D0
// VERIFIES 0x77CF40
// VERIFIES 0x791AA0
// VERIFIES 0x799CD0
// VERIFIES 0x799D10
//
// The internet lobby's accept marks (wave 22w): WOL::Node_Mark (the game's
// own name gives 1, else the last node of the name without case gives its
// +0x77 mark, -1 for none; an empty name is this player's nickname),
// WOL::Ask_Guest_To_Accept (nothing for the host; else the accept button
// 0x59F sent 0x4DC with 0, 1 and GUI:HostGameStartJoiner printed) and
// WOL::Clear_Accept_Button (0x4DC with 0, 0). Expected values by hand from
// the disassembly. The wide lower-casing (0x7B7740) is a seam: its handler
// lowers A to Z as the pseudocode does. Also WOL::Is_Quick_Match (kinds
// 1 to 3) and WOL::Leave_Full_Channel (TXT_CHANNEL_FULL or
// TXT_OBSERVER_FULL in NetShare's message box, the lobby pass's real box
// watched through w22w_box.h; the channel left; the dialog closed with 2
// when that fails),
// by hand from the disassembly; WOL::Reset_Channel_State (the channels
// zeroed, the list counts 0, 0x84A210 1) and WOL::Close_All_Dialogs (the
// top dialog closed until none is left), by hand.

#include "game/globals.h"
#include "game/initialvalues.h"
#include "platform/window.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/ownerdraw.h"
#include "runtime/wstring.h"
#include "session/nodenametype.h"
#include "ui/ui.h"
#include "w20w_chatlist.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w22w_box.h"
#include "wol/accept.h"
#include "wol/channelusers.h"
#include "wol/gamestart.h"
#include "wol/lists.h"

#include <cstdint>
#include <cstdio>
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

char Top = 0;
char Button = 0;
W20wChat::Box Output;

void * Item(void * dialog, int id)
{
	if (dialog == &Top && id == 0x53F) {
		return &Output;
	}
	if (dialog == &Top && id == 0x59F) {
		return &Button;
	}
	return nullptr;
}

struct Sent
{
	void * Window;
	unsigned Message;
	std::uintptr_t WParam;
	std::intptr_t LParam;
	bool operator==(Sent const & other) const
	{
		return Window == other.Window && Message == other.Message && WParam == other.WParam && LParam == other.LParam;
	}
};
std::vector<Sent> Messages;

std::intptr_t Send(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (W20wChat::Find(window) != nullptr) {
		return W20wChat::Send(window, message, wParam, lParam);
	}
	Messages.push_back(Sent{window, message, wParam, lParam});
	return 0;
}

std::vector<std::u16string> Texts()
{
	std::vector<std::u16string> texts;
	for (auto const & item : Output.Items) {
		texts.push_back(item.Text);
	}
	return texts;
}

NodeNameType Nodes[3] = {};

void Name(WideChar * to, char16_t const * text)
{
	for (int i = 0;; ++i) {
		to[i] = text[i];
		if (text[i] == 0) {
			break;
		}
	}
}

void SetNetworkText(char16_t const * text)
{
	Name(Game::NetworkText, text);
}

// A chat whose channel leave answers `Answer`.
struct LeaveChat : W21w::Chat
{
	long Answer = 0;
	long RequestChannelLeave() override
	{
		++Leaves;
		return Answer;
	}
};

void TestChannelReset()
{
	WOL::Channel.official = 5;
	WOL::JoiningChannel.official = 6;
	WOL::unknown_84A210 = 0;
	WOL::LobbyChannels.Count = 3;
	WOL::Channels.Count = 2;
	WOL::Users.Count = 1;
	WOL::ChannelJoinPending = 1;
	WOL::Reset_Channel_State();
	Check("reset: channels zeroed, counts 0, the flag 1", WOL::Channel.official == 0 && WOL::JoiningChannel.official == 0
		&& WOL::unknown_84A210 == 1 && WOL::LobbyChannels.Count == 0 && WOL::Channels.Count == 0
		&& WOL::Users.Count == 0 && WOL::ChannelJoinPending == 0);
}

void TestCloseAll()
{
	static char first = 0;
	static char second = 0;
	void * const savedTop = UI::TopDialog;
	UI::DialogStack[0] = UI::DialogStackEntry{&first, 0x10};
	UI::DialogStack[1] = UI::DialogStackEntry{&second, 0x20};
	UI::DialogCount = 2;
	UI::TopDialog = &second;
	UI::DialogResult = 7;
	WOL::Close_All_Dialogs();
	Check("close all: none left", UI::DialogCount == 0 && UI::TopDialog == nullptr && UI::DialogResult == 0);
	WOL::Close_All_Dialogs();
	Check("close all: nothing to close", UI::DialogCount == 0);
	UI::TopDialog = savedTop;
}

void TestQuickMatch()
{
	SessionClass & session = SessionClass::Instance;
	int const saved = session.unknown_0C;
	bool ok = true;
	for (int kind = -1; kind < 6; ++kind) {
		session.unknown_0C = kind;
		ok = ok && WOL::Is_Quick_Match() == (kind >= 1 && kind <= 3);
	}
	Check("quick match: kinds 1, 2 and 3", ok);
	session.unknown_0C = saved;
}

void TestChannelFull()
{
	LeaveChat chat;
	static char lobby = 0;
	{
		W22wBox::Scope box(1, 1);
		WOL::Leave_Full_Channel(nullptr);
		Check("full: no dialog, nothing", box.Boxes.empty() && chat.Leaves == 0);
		UI::DialogStack[0] = UI::DialogStackEntry{&lobby, 0xC9};
		UI::DialogCount = 1;
		Game::ObserverMode = 0;
		WOL::Leave_Full_Channel(&lobby);
		// The box: kind 0 (dialog 0xD0, its OK button 1), the pump its
		// service (run once here).
		Check("full: channel full in the box, the pump its service", box.Boxes.size() == 1
			&& box.Boxes[0].Text == u"channel full" && box.Boxes[0].Dialog == 0xD0
			&& box.Boxes[0].Buttons == std::vector<int>{1} && box.Boxes[0].Pumped);
		Check("full: left, the dialog kept", chat.Leaves == 1 && UI::DialogCount == 1
			&& UI::DialogStack[0].Window == &lobby);
	}
	W22wBox::Scope box;
	Game::ObserverMode = 1;
	chat.Answer = -5;
	WOL::Leave_Full_Channel(&lobby);
	Check("full: observers full, the leave failed: closed with 2",
		box.Texts() == std::vector<std::u16string>{u"observers full"} && box.Boxes[0].Dialog == 0xD0
		&& chat.Leaves == 2 && UI::DialogCount == 0 && UI::DialogResult == 2);
	Game::ObserverMode = 0;
	UI::DialogCount = 0;
}

} // namespace

int main()
{
	W20wStrings::Scope strings({{"GUI:HostGameStartJoiner", u"please accept"}, {"TXT_CHANNEL_FULL", u"channel full"},
		{"TXT_OBSERVER_FULL", u"observers full"}});
	W20wChat::Scope boxes;
	W20wChat::Boxes() = {&Output};
	Platform::DialogItemHandler = &Item;
	Platform::SendMessageHandler = &Send;
	UI::TopDialog = &Top;
	int lowered = 0;
	Pending::Handler lower(0x7B7740, [&](WideWstring const * text) -> WideWstring {
		++lowered;
		WideWstring copy(*text);
		std::u16string lower(copy.PeekBuffer());
		for (char16_t & c : lower) {
			if (c > 0x40 && c < 0x5B) {
				c = static_cast<char16_t>(c + 0x20);
			}
		}
		return WideWstring(lower.c_str());
	});

	char16_t const * const names[3] = {u"Me", u"Ann", u"ann"};
	unsigned const marks[3] = {5, 7, 9};
	NodeNameType::Array.Clear();
	for (int i = 0; i < 3; ++i) {
		Name(Nodes[i].Name, names[i]);
		Nodes[i].unknown_int_77 = marks[i];
		NodeNameType::Array.AddItem(&Nodes[i]);
	}
	InitialValues::g_b73e40 = "ME";
	SetNetworkText(u"Host");

	Check("mark: the game's name, without case", WOL::Node_Mark(Wstring("HOST")) == 1 && lowered == 1);
	Check("mark: the last node of the name", WOL::Node_Mark(Wstring("ANN")) == 9);
	Check("mark: a node's mark", WOL::Node_Mark(Wstring("me")) == 5);
	Check("mark: none", WOL::Node_Mark(Wstring("bob")) == -1);
	Check("mark: empty: the nickname", WOL::Node_Mark(Wstring("")) == 5 && WOL::Node_Mark(Wstring()) == 5);

	// A guest who has not accepted (its mark 5).
	WOL::Ask_Guest_To_Accept();
	Check("ask: the button, the text", Messages == std::vector<Sent>{{&Button, 0x4DC, 0, 1}}
		&& Texts() == std::vector<std::u16string>{u"please accept"});
	// The host (the game is named after this player).
	Messages.clear();
	Output.Items.clear();
	SetNetworkText(u"me");
	WOL::Ask_Guest_To_Accept();
	Check("ask: the host: nothing", Messages.empty() && Output.Items.empty());

	WOL::Clear_Accept_Button();
	Check("clear: the button", Messages == std::vector<Sent>{{&Button, 0x4DC, 0, 0}});

	TestQuickMatch();
	TestChannelFull();
	TestChannelReset();
	TestCloseAll();

	SetNetworkText(u"");
	NodeNameType::Array.Clear();
	InitialValues::g_b73e40 = Wstring();
	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	UI::TopDialog = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
