// The screens of the online main loop of wave 23b (upper range, fork W1;
// wol/wolscreens.h) the forks left unpinned: the online menu and the
// player's information screen. Expected values by hand from
// src/wol/wolscreens.cpp and the pseudocode (re/decomp/functions). The
// dialogs run on the stage of tests/w23d_stage.h; its dialog maker sends
// WM_INITDIALOG as CreateDialogIndirectParam does, so the procedures'
// seams see the control; the dialog loops idle through
// CallBackProbe::Probe in the lobby. The dialog frame is drawn on a
// counting surface (as tests/w23w_buddy_test.cpp's).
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
int NextKind = 0;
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

void Install_Stage()
{
	W23dStage::Install([](int) {
		if (SeamControl != nullptr && !SeamControl->IsDone()) {
			SessionClass::Instance.unknown_0C = NextKind;
			SeamControl->End(W23dStage::Top(), 1);
			SeamControl = nullptr;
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

void Set_Options(unsigned options)
{
	Platform::Registry_Set_Value(Platform::RegistryLocalMachine, "SOFTWARE\\Westwood\\WOLAPI", "Options",
		Platform::RegistryDword, &options, 4);
}

// VERIFIES 0x798DE0
void TestOnlineMenu()
{
	SessionClass & session = SessionClass::Instance;
	Pending::Handler menu(0x7988C0, [](void *, unsigned message, std::uintptr_t, std::intptr_t lParam) -> std::intptr_t {
		return Seam(0x7988C0, message, lParam);
	});
	Pending::Handler alternative(0x7983E0, [](void *, unsigned message, std::uintptr_t, std::intptr_t lParam)
		-> std::intptr_t { return Seam(0x7983E0, message, lParam); });
	W21w::NetUtil netUtil;
	std::strcpy(WOL::LadderHost, "ladder");
	WOL::LadderPort = 4005;
	WOL::ProductSKU = 0x2912;
	InitialValues::g_b73e40 = Wstring("neo");

	// No options in the registry (bit 1 clear): the menu 0x10E.
	Install_Stage();
	session.unknown_0C = 0;
	NextKind = 4;
	int const fills = Hidden->Fills;
	Check("menu: another screen chosen: true", WOL::Run_Online_Menu());
	Check("menu: the frame drawn", Hidden->Fills == fills + 1);
	Check("menu: the dialog 0x10E", Templates() == std::vector<unsigned>{0x10E}
		&& W23dStage::Opened[0].Proc == &WOL::Selection_Proc && W23dStage::Destroyed.size() == 1);
	Check("menu: through its seam with the control", !SeamCalls.empty() && SeamCalls[0].Address == 0x7988C0
		&& SeamCalls[0].Message == 0x110);
	Check("menu: the player's ladder asked", netUtil.LadderLists == std::vector<std::string>{"ladder:4005 neo 10496 -1 0 0"}
		&& netUtil.Highscores == std::vector<std::string>{"ladder:4005 neo 10496"});
	W23dStage::Remove();

	// Bit 1 set: the menu 0x11C; none chosen: false.
	Set_Options(2);
	Install_Stage();
	SeamCalls.clear();
	NextKind = 0;
	Check("menu: none chosen: false", !WOL::Run_Online_Menu());
	Check("menu: bit 1: the dialog 0x11C", Templates() == std::vector<unsigned>{0x11C}
		&& W23dStage::Opened[0].Proc == &WOL::Selection_Proc_Alt && !SeamCalls.empty()
		&& SeamCalls[0].Address == 0x7983E0 && netUtil.LadderLists.size() == 2);
	W23dStage::Remove();

	// Other bits do not count; no nick: no ladder asked.
	Set_Options(5);
	InitialValues::g_b73e40 = Wstring("");
	Install_Stage();
	NextKind = 1;
	bool const chosen = WOL::Run_Online_Menu();
	Check("menu: bits 0 and 2: the dialog 0x10E", chosen && Templates() == std::vector<unsigned>{0x10E});
	Check("menu: no nick: no ladder asked", netUtil.LadderLists.size() == 2 && netUtil.Highscores.size() == 2);
	W23dStage::Remove();
	InitialValues::g_b73e40 = Wstring("neo");
	WOL::LadderHost[0] = 0;
	Install_Stage();
	WOL::Run_Online_Menu();
	Check("menu: no ladder server: no ladder asked", netUtil.LadderLists.size() == 2 && netUtil.Highscores.size() == 2);
	W23dStage::Remove();

	Platform::Registry_Clear();
	InitialValues::g_b73e40 = Wstring("");
	session.unknown_0C = 0;
	SeamCalls.clear();
}

// The chat object asked for the server list.
struct ListChat : W21w::Chat
{
	std::vector<unsigned long> ListSKUs;
	long RequestServerList(unsigned long sku, unsigned long, char *, char *, int) override
	{
		ListSKUs.push_back(sku);
		return 0;
	}
};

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

std::intptr_t Quiet_Proc(void *, unsigned, std::uintptr_t, std::intptr_t)
{
	return 0;
}

std::vector<std::u16string> WaitTexts;
std::intptr_t Answer_Stage(void * window, unsigned message, std::uintptr_t, std::intptr_t lParam)
{
	if (window == W23dStage::Item(0x5B2) && message == 0x4B2) {
		WaitTexts.emplace_back(reinterpret_cast<char16_t const *>(lParam));
	}
	return 0;
}

int Run(std::vector<unsigned> waits)
{
	Install_Stage();
	W23dStage::Answer = &Answer_Stage;
	// The waiting dialog up: Show_Wait_Message only tells it.
	UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xC4)), &Quiet_Proc, 0);
	Waits.assign(waits.begin(), waits.end());
	WaitTexts.clear();
	SeamCalls.clear();
	return WOL::Run_Information();
}

// VERIFIES 0x799D30
void TestInformation()
{
	SessionClass & session = SessionClass::Instance;
	Pending::Handler information(0x799080, [](void *, unsigned message, std::uintptr_t, std::intptr_t lParam)
		-> std::intptr_t { return Seam(0x799080, message, lParam); });
	ListChat chat;
	W21w::NetUtil netUtil;
	std::strcpy(WOL::LadderHost, "ladder");
	WOL::LadderPort = 4005;
	WOL::ProductSKU = 0x2912;
	WOL::SKUByte = 0x12;
	InitialValues::g_b73e40 = Wstring("neo");
	for (int i = 0; i < 18; ++i) {
		WOL::Events[i] = &EventMarks[i];
	}
	WOL::WaitEventsHandler = &On_Wait;
	WOL::ResetEventHandler = &On_Reset;
	WOL::InternetStarted = true;
	WOL::ConnectError = 0x4012F; // the message of the day

	session.unknown_0C = 6;
	Check("information: the server list's event 8: -1", Run({8}) == -1);
	Check("information: the list asked, 0x2900", chat.ListSKUs == std::vector<unsigned long>{0x2912});
	Check("information: the waiting text", WaitTexts == std::vector<std::u16string>{u"fetching"});
	Check("information: -1: no screen, no ladder asked", Templates() == std::vector<unsigned>{0xC4}
		&& netUtil.LadderLists.empty() && UI::FindDialog(0xC4) == nullptr);
	W23dStage::Remove();
	Check("information: the abort: -2", Run({0}) == -2 && netUtil.LadderLists.empty());
	W23dStage::Remove();

	NextKind = 6;
	Check("information: the list and the message: the screen, 1", Run({1, 9}) == 1);
	Check("information: the dialog 0x114 through its seam", Templates() == std::vector<unsigned>({0xC4, 0x114})
		&& W23dStage::Opened[1].Proc == &WOL::Information_Proc && !SeamCalls.empty()
		&& SeamCalls[0].Address == 0x799080 && SeamCalls[0].Message == 0x110);
	Check("information: the player's ladder asked", netUtil.LadderLists == std::vector<std::string>{"ladder:4005 neo 10496 -1 0 0"}
		&& netUtil.Highscores == std::vector<std::string>{"ladder:4005 neo 10496"});
	W23dStage::Remove();
	NextKind = 0;
	Check("information: back to the menu: 0", Run({9, 1}) == 0);
	W23dStage::Remove();

	session.unknown_0C = 3; // a quick match tournament
	chat.ListSKUs.clear();
	Check("information: a quick match tournament: 0x2300", Run({8}) == -1
		&& chat.ListSKUs == std::vector<unsigned long>{0x2312});
	W23dStage::Remove();

	// Not started: Initialize's answer when not 1 (no chat object made: a
	// message box and -2), no list asked.
	CCINIClass rules;
	CCINIClass * const savedRules = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	Platform_ClearComClasses();
	WOL::InternetStarted = false;
	chat.ListSKUs.clear();
	Install_Stage(); // first: the box's scope passes the other dialogs on to it
	{
		W22wBox::Scope box;
		Check("information: not started, no objects: -2", WOL::Run_Information() == -2 && WOL::InternetStarted
			&& box.Texts() == std::vector<std::u16string>{u"api missing"} && chat.ListSKUs.empty()
			&& W23dStage::Opened.empty());
	}
	W23dStage::Remove();
	CCINIClass::INI_Rules = savedRules;

	WOL::InternetStarted = false;
	WOL::WaitEventsHandler = nullptr;
	WOL::ResetEventHandler = nullptr;
	for (void *& event : WOL::Events) {
		event = nullptr;
	}
	WOL::AwaitingConnection = false;
	WOL::ConnectError = 0;
	InitialValues::g_b73e40 = Wstring("");
	session.unknown_0C = 0;
}

} // namespace

int main()
{
	W20wStrings::Scope strings({{"TXT_FETCHING_SERVLIST", u"fetching"}, {"TXT_APIMISSING", u"api missing"}});
	Frame_Setup();
	SessionClass::Instance.InLobby = true;
	int idles = 0;
	CallBackProbe::Probe callback([&idles] { ++idles; });
	TestOnlineMenu();
	TestInformation();
	Check("the dialog loops idled", idles >= 1);
	SessionClass::Instance.InLobby = false;
	DSurface::Hidden = nullptr;
	if (failures == 0) {
		std::printf("w23u_wolscreens_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
