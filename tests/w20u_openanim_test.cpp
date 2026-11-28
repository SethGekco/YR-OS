// The owner-drawn dialogs' opening animation (wave 20b, upper range):
// OwnerDraw::RunOpenAnimationIfNeeded (0x608260), on the wave 17a dialog
// world (tests/w17s_dialogworld.h).
//
// Dialog 0 (band 1, HasOpenAnimation) with two children: 1, the
// typewriter control 0x694 (skips its drawing while told), and 2, a plain
// 0x123. Nothing (false) while the in-game frame is up, for a window not
// in Dialogs (neither asked whether visible), or in band 2, without the
// animation or hidden (only asked whether visible). Otherwise: visible?,
// enabled?, disabled, the children told 1 (the typewriter skips), the
// transition (DrawCampaignMenuTransition: no screen surfaces here, so
// nothing drawn; empty piece rectangles, no button rows; its sleeps
// answered at once, the mouse's count already 0; its two counting passes
// over the children logged, not run), the children told 0, the
// dialog enabled as it was (an answer of 0: 0; any other: 1), repainted
// whole without erasing; true; the children draw again.
// SetWindowSkipDraw (0x606740) and WindowSkipDraw (0x6067A0): the
// element's SkipDraw by handle, false and nothing for a window not in
// Dialogs. RunPendingFadeOut (0x607FD0): nothing without HasFadeAnimation or
// for a window not in Dialogs; otherwise control 0x71A asked for, sent
// 0x4E2 (0, 0) when there is one, the slide-out run (its two counting
// passes over the children; the dialog told 0x4ED at its end) and the flag
// cleared.
// Expected values by hand from the disassembly.
// VERIFIES 0x608260
// VERIFIES 0x606740
// VERIFIES 0x6067A0
// VERIFIES 0x607FD0
#include "w17s_dialogworld.h"

#include "graphics/surface.h"
#include "platform/sleep.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"
#include "ui/dialogshims.h"
#include "ui/wwmouseclass.h"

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

std::vector<std::string> calls;
bool visibleAnswer = true;
int enabledAnswer = 1;
bool skipSeen = false;

std::string Name(void * window)
{
	for (int i = 0; i < W17s::WindowCount; ++i) {
		if (W17s::Handle(i) == window) {
			return std::to_string(i);
		}
	}
	return "?";
}

OwnerDrawDialogElement * Element(int index)
{
	return OwnerDraw::Dialogs.Find(W17s::Handle(index));
}

void Setup(int band = 1, bool open = true)
{
	W17s::Reset();
	OwnerDrawDialogElement & dialog = W17s::Enter(0);
	dialog.DialogID = 0x94;
	dialog.SetLayoutBand(band);
	dialog.SetHasOpenAnimation(open);
	W17s::Windows[1] = W17s::Window{W17s::Handle(0), {}, {}, 0x694, 0};
	W17s::Windows[2] = W17s::Window{W17s::Handle(0), {}, {}, 0x123, 0};
	W17s::Enter(1);
	W17s::Enter(2);
	calls.clear();
	visibleAnswer = true;
	enabledAnswer = 1;
	skipSeen = false;
	Platform::WindowVisibleHandler = [](void * window) {
		calls.push_back("visible " + Name(window));
		return visibleAnswer ? 1 : 0;
	};
	Platform::WindowEnabledHandler = [](void * window) {
		calls.push_back("enabled? " + Name(window));
		return enabledAnswer;
	};
	Platform::EnableWindowHandler = [](void * window, int enable) {
		calls.push_back("enable " + Name(window) + " " + std::to_string(enable));
		return 0;
	};
	Platform::EnumChildWindowsHandler = [](void * parent, Platform::EnumChildProc proc, std::intptr_t param) {
		if (proc != &OwnerDraw::SkipAnimatedControlDrawProc) {
			// The transition's counting passes (CountLayoutButtonA and B), not run.
			calls.push_back("other " + Name(parent));
			return 1;
		}
		calls.push_back("children " + Name(parent) + " " + std::to_string(param));
		for (int child : {1, 2}) {
			proc(W17s::Handle(child), param);
		}
		if (param == 1) {
			skipSeen = Element(1)->SkipDraw() && !Element(2)->SkipDraw();
		}
		return 1;
	};
	Platform::InvalidateRectHandler = [](void * window, void const * rect, int erase) {
		calls.push_back("invalidate " + Name(window) + (rect == nullptr ? " all " : " part ") + std::to_string(erase));
		return 1;
	};
}

void Teardown()
{
	Platform::WindowVisibleHandler = nullptr;
	Platform::WindowEnabledHandler = nullptr;
	Platform::EnableWindowHandler = nullptr;
	Platform::EnumChildWindowsHandler = nullptr;
	W17s::Uninstall();
}

std::vector<std::string> Ran(int enable)
{
	return {"visible 0", "enabled? 0", "enable 0 0", "children 0 1", "other 0", "other 0", "children 0 0",
		"enable 0 " + std::to_string(enable), "invalidate 0 all 0"};
}

void TestOpen()
{
	SessionClass & session = SessionClass::Instance;
	Setup();
	session.InGameFrameActive = true;
	Check("in game: nothing", !OwnerDraw::RunOpenAnimationIfNeeded(W17s::Handle(0)) && calls.empty());
	session.InGameFrameActive = false;
	Setup();
	Check("not in Dialogs: nothing", !OwnerDraw::RunOpenAnimationIfNeeded(W17s::Handle(3)) && calls.empty());
	std::vector<std::string> const asked{"visible 0"};
	Setup(2, true);
	Check("band 2: only asked whether visible", !OwnerDraw::RunOpenAnimationIfNeeded(W17s::Handle(0)) && calls == asked);
	Setup(1, false);
	Check("no open animation: only asked", !OwnerDraw::RunOpenAnimationIfNeeded(W17s::Handle(0)) && calls == asked);
	Setup();
	visibleAnswer = false;
	Check("hidden: only asked", !OwnerDraw::RunOpenAnimationIfNeeded(W17s::Handle(0)) && calls == asked);

	Setup();
	Check("runs: true", OwnerDraw::RunOpenAnimationIfNeeded(W17s::Handle(0)));
	Check("runs: the calls", calls == Ran(1));
	Check("runs: the typewriter skipped meanwhile, the other not", skipSeen);
	Check("runs: the children draw again", !Element(1)->SkipDraw() && !Element(2)->SkipDraw());
	Setup();
	enabledAnswer = 0;
	Check("disabled before: disabled after", OwnerDraw::RunOpenAnimationIfNeeded(W17s::Handle(0)) && calls == Ran(0));
	Setup();
	enabledAnswer = 7;
	Check("any nonzero: enabled as 1", OwnerDraw::RunOpenAnimationIfNeeded(W17s::Handle(0)) && calls == Ran(1));
	Teardown();
}

// The skip flag by handle (0x606740, 0x6067A0) and the pending slide-out
// (0x607FD0) on the same world.
void TestSkipAndFade()
{
	Setup();
	OwnerDraw::SetWindowSkipDraw(W17s::Handle(1), true);
	Check("skip: set", Element(1)->SkipDraw() && OwnerDraw::WindowSkipDraw(W17s::Handle(1))
		&& !OwnerDraw::WindowSkipDraw(W17s::Handle(2)));
	OwnerDraw::SetWindowSkipDraw(W17s::Handle(1), false);
	Check("skip: cleared", !Element(1)->SkipDraw() && !OwnerDraw::WindowSkipDraw(W17s::Handle(1)));
	OwnerDraw::SetWindowSkipDraw(W17s::Handle(3), true);
	Check("skip: a window not in Dialogs, false", !OwnerDraw::WindowSkipDraw(W17s::Handle(3)));

	static void * movie = nullptr;
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		calls.push_back("item " + Name(dialog) + " " + std::to_string(id));
		return id == 0x71A ? movie : nullptr;
	};
	movie = W17s::Handle(4);
	Setup();
	OwnerDraw::RunPendingFadeOut(W17s::Handle(0));
	Check("fade: no flag, nothing", calls.empty() && W17s::Messages.empty());
	OwnerDraw::RunPendingFadeOut(W17s::Handle(3));
	Check("fade: not in Dialogs, nothing", calls.empty() && W17s::Messages.empty());
	Element(0)->SetHasFadeAnimation(true);
	OwnerDraw::RunPendingFadeOut(W17s::Handle(0));
	std::vector<std::string> const slid{"item 0 1818", "other 0", "other 0"};
	Check("fade: the movie told, the slide-out, the flag cleared", calls == slid && W17s::Messages.size() == 2
		&& W17s::Messages[0].Target == movie && W17s::Messages[0].Message == 0x4E2 && W17s::Messages[0].WParam == 0
		&& W17s::Messages[0].LParam == 0 && W17s::Messages[1].Target == W17s::Handle(0)
		&& W17s::Messages[1].Message == 0x4ED && !Element(0)->HasFadeAnimation());
	movie = nullptr;
	Setup();
	Element(0)->SetHasFadeAnimation(true);
	OwnerDraw::RunPendingFadeOut(W17s::Handle(0));
	Check("fade: without the movie, only the slide-out's 0x4ED", calls == slid && W17s::Messages.size() == 1
		&& W17s::Messages[0].Message == 0x4ED && !Element(0)->HasFadeAnimation());
	Platform::DialogItemHandler = nullptr;
	Teardown();
}

// The mouse the transition shows again (its count already 0).
struct Mouse : WWMouseClass
{
	int GetRefCount() const override { return 0; }
	void ShowCursor() override {}
	void HideCursor() override {}
};

} // namespace

int main()
{
	// The screens the slide (DrawCampaignMenuTransition) draws on and copies
	// between: the executable reads them unchecked (FIX TransitionNoScreens).
	static BSurface primaryScreen(640, 480);
	static BSurface alternateScreen(640, 480);
	DSurface::Primary = &primaryScreen;
	DSurface::Alternate = &alternateScreen;
	static RulesClass rules; // GUIMoveInSound read; no voices: nothing heard
	RulesClass::Instance = &rules;
	// The transition's pieces: empty rectangles, no button rows (as the
	// wave 19a window procedure test has them).
	static RectangleStruct none{0, 0, 0, 0};
	OwnerDraw::SmallButtonAnimRect = &none;
	OwnerDraw::MapButtonRect = &none;
	OwnerDraw::WarningTemplateRect = &none;
	OwnerDraw::MainScreenRect = &none;
	OwnerDraw::SideTopRect = &none;
	OwnerDraw::ButtonBackgroundRect = &none;
	OwnerDraw::SideBottomRect = &none;
	OwnerDraw::LowerScreenRect = &none;
	OwnerDraw::InGameButtonSlotRect = &none;
	OwnerDraw::InGameSideBottomRect = &none;
	OwnerDraw::InGameSideBaseRect = &none;
	OwnerDraw::SideBackgroundRect = &none;
	OwnerDraw::CreditsRect = &none;
	OwnerDraw::SideTopPieceRect = &none;
	OwnerDraw::RadarRect = &none;
	OwnerDraw::TopAndRadarRect = &none;
	OwnerDraw::Side1Rect = &none;
	OwnerDraw::SideColumnRect = &none;
	OwnerDraw::LeftSpacerRect = &none;
	OwnerDraw::ButtonBackgroundCount = 0;
	Platform::SleepHandler = [](unsigned) {};
	static Mouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	TestOpen();
	TestSkipAndFade();
	Platform::SleepHandler = nullptr;
	WWMouseClass::Instance = savedMouse;
	RulesClass::Instance = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
