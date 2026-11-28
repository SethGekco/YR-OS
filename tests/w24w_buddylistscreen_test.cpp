// The buddy list screen (wave 24w) on the stage of
// tests/w23u_wolscreens_test.cpp (whose stage and frame this copies; the
// dialog's procedure 0x79E520 is a pending seam answered here, the
// control ended from the wait). The channel list refused: EventAbort set,
// unknown_10 0, 0, no dialog. The list's wait aborted: the waiting dialog
// opened, 0. The list had: BuddyChannels cleared, the dialog 0x116; back
// (0x686) at unknown_10 4: the low byte of unknown_84A210 cleared, 0.
// Joining without a selected buddy: the dialog again, then cancel
// (0x5C0) 0. Joining a buddy in a quick lobby (state 4): unknown_10 4,
// LobbyNumber the lobby's number, the low byte cleared, 0. The abort
// while the dialog is up: TXT_YOURE_DISCON in the box, unknown_10 0, 0.
// Expected values by hand from the disassembly (/tmp/w24w_P_79f140a.s).
// VERIFIES 0x79F140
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
#include "wol/buddylistscreen.h"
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

// The wait's script: an answer, or End (the control ended with the
// result, the buddy's records put in first; the wait timed out).
struct Step
{
	unsigned Answer;
	int Result = 0;
	int BuddyState = 0;
};
std::deque<Step> Steps;
std::vector<int> Sets;

unsigned On_Buddy_Wait(void * const *, unsigned count, unsigned)
{
	if (Steps.empty() || count != 18) {
		return 0; // the abort ends a runaway case
	}
	Step const step = Steps.front();
	Steps.pop_front();
	if (step.Answer != 0x102) {
		return step.Answer;
	}
	if (step.BuddyState != 0) {
		WOL::TChannel lobby;
		std::strcpy(lobby.name, "Lob_41_7");
		WOL::BuddyChannels.Insert(Wstring("pal"), lobby);
		WOL::BuddyStates.Insert(Wstring("pal"), step.BuddyState);
	}
	if (SeamControl != nullptr) {
		SeamControl->End(W23dStage::Top(), step.Result);
		SeamControl = nullptr;
	}
	return 0x102;
}

Step End(int result, int buddyState = 0)
{
	return Step{0x102, result, buddyState};
}

int Run(std::deque<Step> steps, int back = 3)
{
	W23dStage::Install();
	StageCreate = Platform::CreateDialogIndirectHandler;
	Platform::CreateDialogIndirectHandler = &Create_And_Init;
	W23dStage::Answer = &Answer_Stage;
	Steps = std::move(steps);
	Sets.clear();
	SeamCalls.clear();
	WOL::ChannelListRequests.Count = 0;
	SessionClass::Instance.unknown_10 = back;
	return WOL::Buddy_List_Screen();
}

void TestScreen()
{
	SessionClass & session = SessionClass::Instance;
	Pending::Handler proc(0x79E520, [](void *, unsigned message, std::uintptr_t, std::intptr_t lParam) -> std::intptr_t {
		return Seam(0x79E520, message, lParam);
	});
	W21w::Chat chat;
	Platform::SetEventHandler = [](void * event) {
		Sets.push_back(static_cast<int>(static_cast<char *>(event) - EventMarks));
		return true;
	};

	chat.ListResult = 1;
	Check("refused: 0", Run({}) == 0);
	Check("refused: type 0 asked, EventAbort set, unknown_10 0", chat.ListAsks.size() == 1
		&& chat.ListAsks[0] == std::make_pair(0, 0) && Sets == std::vector<int>{WOL::EventAbort}
		&& session.unknown_10 == 0);
	Check("refused: no dialog", Templates().empty());
	W23dStage::Remove();

	chat.ListResult = 0;
	Check("list aborted: 0", Run({Step{WOL::EventAbort}}) == 0);
	Check("list aborted: the waiting dialog only, unknown_10 0", Templates() == std::vector<unsigned>{0xC4}
		&& session.unknown_10 == 0);
	W23dStage::Remove();

	WOL::BuddyChannels.Insert(Wstring("old"), WOL::TChannel{});
	WOL::unknown_84A210 = 0x101;
	Check("back: 0", Run({Step{WOL::EventChannelList}, End(0x686)}, 4) == 0);
	Check("back: the dialog 0x116 through its seam", Templates() == std::vector<unsigned>({0xC4, 0x116})
		&& !SeamCalls.empty() && SeamCalls[0].Address == 0x79E520 && SeamCalls[0].Message == 0x110);
	Check("back: BuddyChannels cleared", WOL::BuddyChannels.Count == 0);
	Check("back: the low byte of 0x84A210 cleared", WOL::unknown_84A210 == 0x100);
	Check("back: the dialog ended", UI::FindDialog(0x116) == nullptr);
	W23dStage::Remove();

	InitialValues::g_b76e24 = Wstring("");
	Check("no buddy: 0", Run({Step{WOL::EventChannelList}, End(0x62D), End(0x5C0)}) == 0);
	Check("no buddy: the dialog again", Templates() == std::vector<unsigned>({0xC4, 0x116, 0x116}));
	W23dStage::Remove();

	InitialValues::g_b76e24 = Wstring("pal");
	WOL::TChannel lobby;
	std::strcpy(lobby.name, "Lob_41_7");
	WOL::LobbyChannels.Insert(WOL::TChannel{}, 0);
	WOL::LobbyChannels.Insert(lobby, 1);
	WOL::LobbyNumber = 0;
	WOL::unknown_84A210 = 0x201;
	Check("quick lobby: 0", Run({Step{WOL::EventChannelList}, End(0x62D, 4)}) == 0);
	Check("quick lobby: unknown_10 4, the lobby's number", session.unknown_10 == 4 && WOL::LobbyNumber == 7);
	Check("quick lobby: the low byte cleared", WOL::unknown_84A210 == 0x200);
	Check("quick lobby: one dialog", Templates() == std::vector<unsigned>({0xC4, 0x116}));
	W23dStage::Remove();
	{
		int state = 0;
		WOL::TChannel channel;
		WOL::BuddyStates.Remove(Wstring("pal"), &state); // Remove writes the value it drops
		WOL::BuddyChannels.Remove(Wstring("pal"), &channel);
	}

	{
		W23dStage::Install();
		W22wBox::Scope box;
		StageCreate = Platform::CreateDialogIndirectHandler;
		Platform::CreateDialogIndirectHandler = &Create_And_Init;
		W23dStage::Answer = &Answer_Stage;
		Steps.assign({Step{WOL::EventChannelList}, Step{WOL::EventAbort}});
		WOL::ChannelListRequests.Count = 0;
		session.unknown_10 = 3;
		Check("abort: 0", WOL::Buddy_List_Screen() == 0);
		Check("abort: the box", box.Texts() == std::vector<std::u16string>{u"discon"});
		Check("abort: unknown_10 0, the dialog ended", session.unknown_10 == 0 && UI::FindDialog(0x116) == nullptr);
	}
	W23dStage::Remove();

	InitialValues::g_b76e24 = Wstring("");
	WOL::LobbyChannels.Count = 0;
	WOL::unknown_84A210 = 1;
	Platform::SetEventHandler = nullptr;
	session.unknown_10 = 0;
}

} // namespace

int main()
{
	W20wStrings::Scope strings({{"TXT_REQ_CHANLIST", u"listing"}, {"TXT_YOURE_DISCON", u"discon"}});
	Frame_Setup();
	SessionClass::Instance.InLobby = true;
	CallBackProbe::Probe callback([] {});
	for (int i = 0; i < 18; ++i) {
		WOL::Events[i] = &EventMarks[i];
	}
	WOL::WaitEventsHandler = &On_Buddy_Wait;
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
		std::printf("w24w_buddylistscreen: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
