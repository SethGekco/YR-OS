// The online code's main loop (WOL::Main, wave 24w) on the stage of
// tests/w23u_wolscreens_test.cpp (whose stage, frame and waits this
// copies): the start (the mouse shown while its count is below 0, the
// theme player's shuffle set for the loop and restored at the end, the
// nick kept), then by the screen asked for (the session's unknown_0C).
// The information screen (6, no log-in needed): the server list's abort
// -2 and event 8 -1, each ending the online code (GameMode, unknown_0C
// and unknown_10 0, Shut_Down, every dialog closed) and leaving
// LoginKind as it was (the way out comes before the log-out). The online
// menu (0) with LoginKind 1: none chosen ends with 0, logged out
// (LoginKind 0, AwaitingConnection set). A quick match (1) needing the
// log-in while not logged in, the online code not started and no API
// objects: Log_In's -2 (Initialize's box) ends the same way. Expected
// values by hand from the disassembly (/tmp/w24w_P_77b2a0.s).
// VERIFIES 0x77B2A0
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
#include "wol/login.h"
#include "wol/wolmain.h"
#include "wol/wolscreens.h"
#include "theme/themeclass.h"
#include "ui/wwmouseclass.h"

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

// The dialogs are made as CreateDialogIndirectParam makes them: the
// procedure gets WM_INITDIALOG with the init data at once.
int NextKind = 0;
void * (*StageCreate)(void *, void const *, void *, Platform::DialogProc, std::intptr_t) = nullptr;

void * Create_And_Init(void * instance, void const * dialogTemplate, void * parent, Platform::DialogProc proc,
	std::intptr_t param)
{
	void * const window = StageCreate(instance, dialogTemplate, parent, proc, param);
	proc(window, 0x110, 0, param);
	return window;
}

// The online menus' procedures (converted in wave 24w) are pressed
// instead: the button of the screen NextKind, once. The information
// screen's (converted in wave 24w too): back (0x686, the menu) for
// NextKind 0, else the buddy list (0x687: unknown_0C 5, unknown_10 6).
int Menu_Button(int kind)
{
	static int const buttons[] = {0x686, 0x6E0, 0x771, 0x6E3, 0x6E1, 0x6E2, 0x6E4};
	return buttons[kind];
}
bool MenuPressed = false;

void Install_Stage()
{
	MenuPressed = false;
	W23dStage::Install([](int) {
		if (MenuPressed || W23dStage::Opened.empty()) {
			return;
		}
		unsigned const top = W23dStage::Opened.back().Template;
		if (top == 0x10E || top == 0x11C) {
			MenuPressed = true;
			W23dStage::Press(Menu_Button(NextKind));
		} else if (top == 0x114) {
			MenuPressed = true;
			W23dStage::Press(NextKind == 0 ? 0x686 : 0x687);
		}
	});
	StageCreate = Platform::CreateDialogIndirectHandler;
	Platform::CreateDialogIndirectHandler = &Create_And_Init;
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
std::deque<unsigned> Waits;
unsigned On_Wait(void * const *, unsigned count, unsigned)
{
	if (Waits.empty() || count != 18) {
		return 0; // the abort ends a runaway case
	}
	unsigned const result = Waits.front();
	Waits.pop_front();
	return result;
}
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

// The mouse: its count below 0 until shown twice.
struct Mouse : WWMouseClass
{
	int Count = -2;
	int Shows = 0;
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void ShowCursor() override
	{
		++Shows;
		++Count;
	}
	int GetRefCount() const override { return Count; }
};

// The online code's state before a run of Main.
void Prepare(int screen, int loginKind, std::vector<unsigned> waits)
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 4;
	session.unknown_0C = screen;
	session.unknown_10 = 3;
	WOL::LoginKind = loginKind;
	ThemeClass::Instance.IsScoreShuffle = false;
	Install_Stage();
	W23dStage::Answer = &Answer_Stage;
	Waits.assign(waits.begin(), waits.end());
	WaitTexts.clear();
}

bool Ended(int answer, int expected)
{
	SessionClass const & session = SessionClass::Instance;
	return answer == expected && session.GameMode == 0 && session.unknown_0C == 0 && session.unknown_10 == 0
		&& !ThemeClass::Instance.IsScoreShuffle && !WOL::InternetStarted && UI::GetTopDialog() == nullptr;
}

void TestInformation()
{
	Mouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;

	// The information screen: started already, with the chat object the
	// start always makes (Create_Objects 0x785370 fails without one; the
	// server list's request reads it unchecked, FIX WOLServerListNullChat),
	// which Shut_Down drops on the way out; the abort.
	W19nFakeChat chat;
	Prepare(6, 0, {0});
	WOL::InternetStarted = true;
	WOL::Chat = &chat;
	int answer = WOL::Main(false);
	Check("information abort: -2, the online code ended", Ended(answer, -2));
	Check("information abort: the mouse shown twice", mouse.Shows == 2 && mouse.Count == 0);
	Check("information abort: the waiting text", WaitTexts == std::vector<std::u16string>{u"fetching"});
	Check("information abort: not logged in", WOL::LoginKind == 0);
	Check("information abort: the nick kept", InitialValues::g_b73e40 == Wstring("neo"));
	W23dStage::Remove();

	// Event 8, logged in: -1, LoginKind left (the way out is before the
	// log-out).
	Prepare(6, 1, {8});
	WOL::InternetStarted = true;
	WOL::Chat = &chat;
	answer = WOL::Main(true);
	Check("information 8: -1, the online code ended", Ended(answer, -1));
	Check("information 8: LoginKind left 1", WOL::LoginKind == 1);
	Check("information 8: the mouse not shown again", mouse.Shows == 2);
	W23dStage::Remove();
	WOL::Chat = nullptr;

	WWMouseClass::Instance = savedMouse;
}

void TestMenu()
{
	Mouse mouse;
	mouse.Count = 0;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	W21w::NetUtil netUtil;
	std::strcpy(WOL::LadderHost, "ladder");
	WOL::LadderPort = 4005;

	// The online menu, logged in for the chat: none chosen (NextKind 0)
	// ends with 0; the log-out (no chat object: AwaitingConnection set,
	// nothing asked), LoginKind 0.
	Prepare(0, 1, {});
	NextKind = 0;
	WOL::InternetStarted = false;
	WOL::AwaitingConnection = false;
	int const answer = WOL::Main(true);
	Check("menu: 0, the online code ended", Ended(answer, 0));
	Check("menu: the dialog 0x10E, back pressed", Templates() == std::vector<unsigned>{0x10E}
		&& W23dStage::Opened[0].Proc == &WOL::Selection_Proc);
	Check("menu: logged out", WOL::LoginKind == 0 && WOL::AwaitingConnection);
	Check("menu: the mouse not shown", mouse.Shows == 0);
	W23dStage::Remove();

	WOL::LadderHost[0] = 0;
	WOL::AwaitingConnection = false;
	WWMouseClass::Instance = savedMouse;
}

void TestLogInFails()
{
	Mouse mouse;
	mouse.Count = 0;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	CCINIClass rules;
	CCINIClass * const savedRules = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	Platform_ClearComClasses();

	// A quick match (1) needs the log-in; not started, no API objects:
	// Initialize's box and -2, which ends Main.
	Prepare(1, 0, {});
	WOL::InternetStarted = false;
	int answer = 0;
	{
		W22wBox::Scope box;
		answer = WOL::Main(false);
		Check("log-in: the box", box.Texts() == std::vector<std::u16string>{u"api missing"});
	}
	Check("log-in: -2, the online code ended", Ended(answer, -2));
	Check("log-in: not logged in", WOL::LoginKind == 0);
	W23dStage::Remove();

	CCINIClass::INI_Rules = savedRules;
	WWMouseClass::Instance = savedMouse;
}

} // namespace

int main()
{
	W20wStrings::Scope strings({{"TXT_FETCHING_SERVLIST", u"fetching"}, {"TXT_APIMISSING", u"api missing"}});
	Frame_Setup();
	SessionClass::Instance.InLobby = true;
	CallBackProbe::Probe callback([] {});
	for (int i = 0; i < 18; ++i) {
		WOL::Events[i] = &EventMarks[i];
	}
	WOL::WaitEventsHandler = &On_Wait;
	WOL::ResetEventHandler = &On_Reset;
	InitialValues::g_b73e40 = Wstring("neo");

	TestInformation();
	TestMenu();
	TestLogInFails();

	WOL::WaitEventsHandler = nullptr;
	WOL::ResetEventHandler = nullptr;
	for (void *& event : WOL::Events) {
		event = nullptr;
	}
	InitialValues::g_b73e40 = Wstring("");
	SessionClass::Instance.InLobby = false;
	DSurface::Hidden = nullptr;
	if (failures == 0) {
		std::printf("w24w_wolmain: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
