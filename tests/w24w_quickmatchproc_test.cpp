// The quick match dialog's procedure (wave 24w; 0x7A2110, in the ledger
// since wave 26): opened on the w23d stage (dialog 0x117).
// WM_ERASEBKGND and WM_PAINT answer 1 and the paint validates the window;
// 0x497 sets timer 0 to 2,000 ms and WM_DESTROY kills it; WM_TIMER of
// timer 0 adds a dot to the chat output (the top dialog's 0x53F asked
// for its count), another timer nothing; the cancel button 0x5C0 sets
// EventAbort, or closes the dialog with 0 in match state 11; the hidden
// buttons 0x708 and 0x709 send their fixed start texts as public
// messages; another command answers 0. Expected values by hand from the
// disassembly (/tmp/w24w_P_7a2110.s).
// VERIFIES 0x7A2110
#include "platform/windowops.h"
#include "platform/window.h"
#include "platform/wintimer.h"
#include "session/wol.h"
#include "ui/dialogshims.h"
#include "ui/ui.h"
#include "w19n_fakechat.h"
#include "w23d_stage.h"
#include "wol/quickmatchscreen.h"
#include "w24m_g1_standins.h" // a mouse and a glyphless game font (FIX MessageBoxMouseNull, ChatTextFontNull)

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

char EventMarks[18];
std::vector<int> Sets;
int Validations = 0;

struct PublicChat : W19nFakeChat
{
	std::vector<std::string> Said;
	long OPENYR_SYSTEM_CALL RequestPublicMessage(char * text) override
	{
		Said.emplace_back(text);
		return 0;
	}
};

int Sends_To(void * window, unsigned message)
{
	int sends = 0;
	for (W23dStage::Call const & call : W23dStage::Calls('S')) {
		if (call.Window == window && call.Message == message) {
			++sends;
		}
	}
	return sends;
}

} // namespace

int main()
{
	for (int i = 0; i < 18; ++i) {
		WOL::Events[i] = &EventMarks[i];
	}
	Platform::SetEventHandler = [](void * event) {
		Sets.push_back(static_cast<int>(static_cast<char *>(event) - EventMarks));
		return true;
	};
	Platform::ValidateRectHandler = [](void *, void const *) {
		++Validations;
		return 1;
	};
	W23dStage::Install();
	// The chat output the dialog always has: a window rectangle, the game
	// window's client area and an item taller than the box (no whole row).
	// The executable reads these unchecked (garbage rectangles, a divide by
	// the item height; FIX ChatTextRectZeroed, ChatLineRectZeroed,
	// ChatLineHeightZero, UIDisplayRectOrigin).
	Platform::WindowRectHandler = [](void * window, LTRBStruct * rect) {
		if (window != W23dStage::Item(0x53F)) {
			return 0;
		}
		*rect = LTRBStruct{0, 0, 400, 100};
		return 1;
	};
	Platform::ClientRectHandler = [](void *, LTRBStruct * rect) {
		*rect = LTRBStruct{0, 0, 640, 480};
		return 1;
	};
	W23dStage::Answer = [](void * window, unsigned message, std::uintptr_t, std::intptr_t) -> std::intptr_t {
		return window == W23dStage::Item(0x53F) && message == 0x1A1 ? 1000 : 0; // LB_GETITEMHEIGHT
	};
	PublicChat chat;
	WOL::IChat * const savedChat = WOL::Chat;
	WOL::Chat = &chat;

	void * const dialog = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0x117)),
		&WOL::Quick_Match_Proc, 0);
	Check("opened", dialog != nullptr && UI::FindDialog(0x117) == dialog);

	Check("WM_ERASEBKGND 1", WOL::Quick_Match_Proc(dialog, 0x14, 0, 0) == 1);
	Check("WM_PAINT 1", WOL::Quick_Match_Proc(dialog, 0xF, 0, 0) == 1);
	Check("WM_PAINT: validated", Validations == 1);

	Check("0x497 0", WOL::Quick_Match_Proc(dialog, 0x497, 0, 0) == 0);
	Check("0x497: timer 0, 2,000 ms", Platform::Timer_Running && Platform::Timer_Window == dialog
		&& Platform::Timer_ID == 0 && Platform::Timer_Delay == 2000);

	void * const output = W23dStage::Item(0x53F);
	W23dStage::Log.clear();
	Check("WM_TIMER of timer 1 0", WOL::Quick_Match_Proc(dialog, 0x113, 1, 0) == 0);
	Check("WM_TIMER of timer 1: no dot", Sends_To(output, 0x18B) == 0);
	Check("WM_TIMER of timer 0 0", WOL::Quick_Match_Proc(dialog, 0x113, 0, 0) == 0);
	Check("WM_TIMER of timer 0: the chat output's count asked (a dot)", Sends_To(output, 0x18B) != 0);

	Check("0x708 0", WOL::Quick_Match_Proc(dialog, 0x111, 0x708, 0) == 0);
	Check("0x709 0", WOL::Quick_Match_Proc(dialog, 0x111, 0x709, 0) == 0);
	Check("the start texts", chat.Said == std::vector<std::string>{
		"start 4439,0,0,10000,10,1,1,1,3,Match,1,0,MP18S3.MAP,Match:mshag,4,1,xyzkerble,7,4",
		"start 4439,0,0,10000,10,1,1,1,3,Match,1,0,MP18S3.MAP,Match:xyzkerble,7,4,mshag,4,1,"});

	Check("another command 0", WOL::Quick_Match_Proc(dialog, 0x111, 0x5C1, 0) == 0 && Sets.empty());
	Check("another message 0", WOL::Quick_Match_Proc(dialog, 0x200, 0, 0) == 0);

	WOL::MatchState = 4;
	Check("cancel 0", WOL::Quick_Match_Proc(dialog, 0x111, 0x5C0, 0) == 0);
	Check("cancel: EventAbort set, the dialog up", Sets == std::vector<int>{WOL::EventAbort}
		&& UI::FindDialog(0x117) == dialog);
	WOL::MatchState = 11;
	Check("cancel in state 11 0", WOL::Quick_Match_Proc(dialog, 0x111, 0x5C0, 0) == 0);
	Check("cancel in state 11: closed with 0, nothing set", UI::FindDialog(0x117) == nullptr
		&& UI::DialogResult == 0 && Sets.size() == 1);

	Check("WM_DESTROY 0", WOL::Quick_Match_Proc(dialog, 0x2, 0, 0) == 0);
	Check("WM_DESTROY: the timer killed", !Platform::Timer_Running);

	WOL::MatchState = 0;
	WOL::Chat = savedChat;
	W23dStage::Remove();
	Platform::WindowRectHandler = nullptr;
	Platform::ClientRectHandler = nullptr;
	Platform::ValidateRectHandler = nullptr;
	Platform::SetEventHandler = nullptr;
	for (void *& event : WOL::Events) {
		event = nullptr;
	}
	if (failures == 0) {
		std::printf("w24w_quickmatchproc: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
