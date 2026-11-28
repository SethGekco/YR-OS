// The quick match screen's ways out before its dialog (wave 24w), on the
// stage of tests/w23u_wolscreens_test.cpp (copied as in
// tests/w24w_buddylistscreen_test.cpp). The channel list refused: the
// away state cleared, the match state 2 for 30 seconds, 0. Listed with
// no quick lobby: WOL:NoMatchingAgentFound in the box, the away state
// cleared, 0. Listed with no lobby of the game kind's prefix ("Lob_40_"
// for kind 1): WOL:MatchingServerUnavailable in the box, 0, the away
// state kept (the quirk). Observer mode cleared at the start, the quick
// lobbies forgotten before the list is asked. Expected values by hand
// from the disassembly (/tmp/w24w_P_79fc40.s).
// VERIFIES 0x79FC40
#include "w24u_b_standins.h"
#include "w19l_callbackprobe.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w22w_box.h"
#include "w23d_stage.h"

#include "drawing/drawing.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "platform/com.h"
#include "platform/registry.h"
#include "platform/window.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "runtime/wstring.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/dialogcontrolclass.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "wol/channellist.h"
#include "wol/eventsinks.h"
#include "wol/flowinit.h"
#include "wol/ladders.h"
#include "wol/wolscreens.h"
#include "session/wolaway.h"
#include "wol/quickmatchscreen.h"
#include "wol/channelusers.h"
#include "wol/dictionaries.h"
#include "wol/lists.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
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

// The hidden surface the dialog frame is drawn on, counting the frames.
struct Frame : BSurface
{
	Frame()
		: BSurface(64, 48)
	{
	}
	bool Fill(unsigned) override
	{
		++Fills;
		return true;
	}
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
	int Fills = 0;
};
Frame * Hidden = nullptr;

void Frame_Setup()
{
	RulesClass::Instance = new RulesClass;
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	static RectangleStruct none{0, 0, 0, 0};
	OwnerDraw::MainScreenRect = &none;
	OwnerDraw::SideTopRect = &none;
	OwnerDraw::ButtonBackgroundRect = &none;
	OwnerDraw::SmallButtonAnimRect = &none;
	OwnerDraw::SideBottomRect = &none;
	OwnerDraw::LowerScreenRect = &none;
	OwnerDraw::ButtonBackgroundCount = 0;
	OwnerDraw::FrameLoaded = true;
	Platform::ClientRectHandler = [](void *, LTRBStruct *) { return 0; };
	Hidden = new Frame;
	DSurface::Hidden = Hidden;
}

// The screens' dialog procedures (pending seams): each WM_INITDIALOG
// keeps the control; the next message pump round ends it, the screen's
// choice (unknown_0C) set first.
struct Seen
{
	unsigned Address;
	unsigned Message;
};
std::vector<Seen> SeamCalls;
OwnerDraw::DialogControl * SeamControl = nullptr;
void * (*StageCreate)(void *, void const *, void *, Platform::DialogProc, std::intptr_t) = nullptr;

void * Create_And_Init(void * instance, void const * dialogTemplate, void * parent, Platform::DialogProc proc,
	std::intptr_t param)
{
	void * const window = StageCreate(instance, dialogTemplate, parent, proc, param);
	proc(window, 0x110, 0, param);
	return window;
}

std::intptr_t Seam(unsigned address, unsigned message, std::intptr_t lParam)
{
	SeamCalls.push_back(Seen{address, message});
	if (message == 0x110 && lParam != 0) {
		std::memcpy(&SeamControl, reinterpret_cast<char const *>(lParam) + 4, sizeof(SeamControl));
	}
	return 0;
}


std::vector<unsigned> Templates()
{
	std::vector<unsigned> templates;
	for (W23dStage::Made const & made : W23dStage::Opened) {
		templates.push_back(made.Template);
	}
	return templates;
}


char EventMarks[18];
bool On_Reset(void *)
{
	return true;
}

std::vector<std::u16string> WaitTexts;
std::intptr_t Answer_Stage(void * window, unsigned message, std::uintptr_t, std::intptr_t lParam)
{
	if (window == W23dStage::Item(0x5B2) && message == 0x4B2) {
		WaitTexts.emplace_back(reinterpret_cast<char16_t const *>(lParam));
	}
	return 0;
}

std::deque<unsigned> Waits;
std::vector<std::string> Lobbies; // put in LobbyChannels as the list comes

unsigned On_Match_Wait(void * const *, unsigned count, unsigned)
{
	if (Waits.empty() || count != 18) {
		return 0; // the abort ends a runaway case
	}
	unsigned const answer = Waits.front();
	Waits.pop_front();
	if (answer == WOL::EventChannelList) {
		for (std::string const & name : Lobbies) {
			WOL::TChannel lobby;
			std::strcpy(lobby.name, name.c_str());
			WOL::LobbyChannels.Insert(lobby, WOL::LobbyChannels.Count);
		}
	}
	return answer;
}

int Run(std::vector<unsigned> waits, std::vector<std::string> lobbies)
{
	W23dStage::Install();
	StageCreate = Platform::CreateDialogIndirectHandler;
	Platform::CreateDialogIndirectHandler = &Create_And_Init;
	W23dStage::Answer = &Answer_Stage;
	Waits.assign(waits.begin(), waits.end());
	Lobbies = std::move(lobbies);
	WOL::ChannelListRequests.Count = 0;
	WOL::IsAway = false;
	WOL::MatchState = 0;
	return WOL::Quick_Match_Screen();
}

bool Away_Cleared()
{
	return !WOL::IsAway && WOL::AwayMessage.Length() == 0;
}

void TestScreen()
{
	SessionClass & session = SessionClass::Instance;
	W21w::Chat chat;
	session.unknown_0C = 1;

	chat.ListResult = 1;
	WOL::LobbyChannels.Insert(WOL::TChannel{}, 0);
	WOL::ChatMuted = true;
	Check("refused: 0", Run({}, {}) == 0);
	Check("refused: the away state cleared", Away_Cleared());
	Check("refused: the match state 2 for 30 seconds", WOL::MatchState == 2 && WOL::MatchTimeout == 30
		&& WOL::MatchResult == 0);
	Check("refused: the lobbies forgotten, ChatMuted cleared", WOL::LobbyChannels.Count == 0 && !WOL::ChatMuted);
	Check("refused: no dialog", Templates().empty());
	W23dStage::Remove();

	chat.ListResult = 0;
	{
		int answer = -1;
		W23dStage::Install();
		{
			W22wBox::Scope box;
			StageCreate = Platform::CreateDialogIndirectHandler;
			Platform::CreateDialogIndirectHandler = &Create_And_Init;
			Waits.assign({WOL::EventChannelList});
			Lobbies.clear();
			WOL::ChannelListRequests.Count = 0;
			answer = WOL::Quick_Match_Screen();
			Check("no lobby: the box", box.Texts() == std::vector<std::u16string>{u"no agent"});
		}
		Check("no lobby: 0, the away state cleared", answer == 0 && Away_Cleared());
		W23dStage::Remove();
	}

	{
		int answer = -1;
		W23dStage::Install();
		{
			W22wBox::Scope box;
			StageCreate = Platform::CreateDialogIndirectHandler;
			Platform::CreateDialogIndirectHandler = &Create_And_Init;
			Waits.assign({WOL::EventChannelList});
			Lobbies = {"Lob_39_1", "Lob_41_2"};
			WOL::ChannelListRequests.Count = 0;
			answer = WOL::Quick_Match_Screen();
			Check("no kind 1 lobby: the box", box.Texts() == std::vector<std::u16string>{u"no server"});
		}
		Check("no kind 1 lobby: 0, the away state kept", answer == 0 && WOL::IsAway);
		Check("no kind 1 lobby: no match dialog", UI::FindDialog(0x117) == nullptr);
		W23dStage::Remove();
	}

	WOL::IsAway = false;
	WOL::AwayMessage.Set(u"");
	WOL::LobbyChannels.Count = 0;
	WOL::MatchState = 0;
	WOL::MatchTimeout = 0;
	session.unknown_0C = 0;
}

} // namespace

int main()
{
	W20wStrings::Scope strings({{"TXT_REQ_CHANLIST", u"listing"}, {"TXT_AWAY_QUICKMATCH", u"matching"},
		{"WOL:NoMatchingAgentFound", u"no agent"}, {"WOL:MatchingServerUnavailable", u"no server"}});
	Frame_Setup();
	SessionClass::Instance.InLobby = true;
	CallBackProbe::Probe callback([] {});
	for (int i = 0; i < 18; ++i) {
		WOL::Events[i] = &EventMarks[i];
	}
	WOL::WaitEventsHandler = &On_Match_Wait;
	WOL::ResetEventHandler = &On_Reset;

	TestScreen();

	WOL::WaitEventsHandler = nullptr;
	WOL::ResetEventHandler = nullptr;
	for (void *& event : WOL::Events) {
		event = nullptr;
	}
	SessionClass::Instance.InLobby = false;
	DSurface::Hidden = nullptr;
	if (failures == 0) {
		std::printf("w24w_quickmatchscreen: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
