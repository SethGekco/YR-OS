// The online dialog procedures the ledger lists only since wave 25b and
// that the earlier waves' tests ran without a VERIFIES line (wave 25b): a
// few cases of each, expected values by hand from the disassembly. The
// windows are W23dStage's; the dialogs' values are set through
// SetWindowLongA index 8 as WM_INITDIALOG would.
//   Wait_Dialog_Proc (0x792CF0): WM_ERASEBKGND 1; WM_DESTROY the timer
//   0x45 killed; WM_TIMER 0x44 nothing, 0x45 shown (SW_SHOW) and the timer
//   killed; WM_COMMAND 0x58D EV_ABORT set and the dialog closed with 1.
//   Verify_Dialog_Proc (0x793280): WM_ERASEBKGND 1; the colour messages
//   the black brush; WM_COMMAND 0x769 the box checked when node 0 is
//   connected and the box reads 0, unchecked when it is not and the box
//   reads 1, nothing for any other reading; 0x763 nothing.
//   Selection_Proc (0x7988C0) and Selection_Proc_Alt (0x7983E0): 0x686 0,
//   0x6E0 1, 0x6E1 4, 0x6E2 5 (unknown_10 0), 0x771 2 into unknown_0C and
//   the control ended with the id; 0x6E4 6 for Selection_Proc only, 0x6E3
//   3 for Selection_Proc_Alt only (the other one nothing).
//   Information_Proc (0x799080): 0x686 back (unknown_0C 0), 0x687 the buddy
//   list (unknown_0C 5, unknown_10 6), each ending the control with its id;
//   0x4ED hidden and its control image wanted; other messages 0.
//   Login_Proc (0x799EA0): WM_ERASEBKGND 1; 0x4ED hidden and its control
//   image wanted; other messages 0.
//   New_Nick_Proc (0x78E230): no WM_ERASEBKGND case (0); Cancel closes
//   with 2.
//   Registration_Proc (0x78E950): 0x497 four 0x4D1 (1, 0) to 0x628, 0x72C,
//   0x627 and 0x5E5, EM_LIMITTEXT 9, 8, 8 to the first three; Cancel
//   closes with 2.
//   Guest_Setup_Proc (0x791B10): Cancel nothing while GamePhase is set,
//   the channel left and nothing more when the leave answers 0 or more,
//   the dialog closed with 2 when it answers less.
//   Ask_Locale (0x796B30): no template 0; the chosen row's locale, a
//   negative one 0.
//   Set_Away (0x78ABF0): the flag and the message kept.
// VERIFIES 0x792CF0
// VERIFIES 0x793280
// VERIFIES 0x7988C0
// VERIFIES 0x7983E0
// VERIFIES 0x798500
// VERIFIES 0x799080
// VERIFIES 0x799EA0
// VERIFIES 0x79A7E0
// VERIFIES 0x78E230
// VERIFIES 0x78E950
// VERIFIES 0x791B10
// VERIFIES 0x7920B5
// VERIFIES 0x792060
// VERIFIES 0x796B30
// VERIFIES 0x78ABF0
#include "w24u_b_standins.h"
#include "w24u_paint_standins.h"
#include "w21w_fakes.h"
#include "w23d_stage.h"

#include "game/globals.h"
#include "platform/window.h"
#include "platform/wintimer.h"
#include "runtime/wstring.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "session/wolaway.h"
#include "ui/dialogshims.h"
#include "ui/ownerdraw.h"
#include "ui/simpledialogcontrol.h"
#include "ui/ui.h"
#include "wol/gamestart.h"
#include "wol/login.h"
#include "wol/newnick.h"
#include "wol/setupprocs.h"
#include "wol/waitdialog.h"
#include "wol/wolscreens.h"

#include <cstdint>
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

// A stage dialog on the UI stack with template `id`.
void * Up(int id, Platform::DialogProc proc)
{
	void * const dialog = UI::OpenDialog(Game::hInstance, id, Game::hWnd, proc, false);
	UI::RegisterWindow(dialog, id);
	return dialog;
}

bool Sent(W23dStage::Call const & call, void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return call.Kind == 'S' && call.Window == window && call.Message == message && call.WParam == wParam
		&& call.LParam == lParam;
}

std::vector<void *> EventsSet;

void TestWaitDialog()
{
	W23dStage::Log.clear();
	void * const dialog = Up(0xC4, &WOL::Wait_Dialog_Proc);
	Check("wait: WM_ERASEBKGND 1", WOL::Wait_Dialog_Proc(dialog, 0x14, 0, 0) == 1);
	Platform::Timer_Set(dialog, 0x45, 1);
	int kills = Platform::Timer_Kills;
	Check("wait: WM_DESTROY 0", WOL::Wait_Dialog_Proc(dialog, 0x2, 0, 0) == 0);
	Check("wait: WM_DESTROY the timer killed", Platform::Timer_Kills == kills + 1 && !Platform::Timer_Running);
	Platform::Timer_Set(dialog, 0x45, 1);
	kills = Platform::Timer_Kills;
	Check("wait: timer 0x44 0", WOL::Wait_Dialog_Proc(dialog, 0x113, 0x44, 0) == 0);
	Check("wait: timer 0x44 nothing", W23dStage::Calls('W').empty() && Platform::Timer_Kills == kills);
	Check("wait: timer 0x45 0", WOL::Wait_Dialog_Proc(dialog, 0x113, 0x45, 0) == 0);
	auto const shown = W23dStage::Calls('W');
	Check("wait: timer 0x45 shown", shown.size() == 1 && shown[0].Window == dialog && shown[0].WParam == 5);
	Check("wait: timer 0x45 killed", Platform::Timer_Kills == kills + 1 && !Platform::Timer_Running);
	static char abortEvent;
	void * const earlier = WOL::Events[WOL::EventAbort];
	WOL::Events[WOL::EventAbort] = &abortEvent;
	EventsSet.clear();
	Platform::SetEventHandler = [](void * event) {
		EventsSet.push_back(event);
		return true;
	};
	Check("wait: cancel 0", WOL::Wait_Dialog_Proc(dialog, 0x111, 0x58D, 0) == 0);
	Check("wait: cancel EV_ABORT set", EventsSet == std::vector<void *>{&abortEvent});
	Check("wait: cancel closed with 1", UI::FindDialog(0xC4) == nullptr && UI::DialogResult == 1);
	Platform::SetEventHandler = nullptr;
	WOL::Events[WOL::EventAbort] = earlier;
}

std::intptr_t Checked = 0;

void TestVerifyDialog()
{
	void * const dialog = &W23dStage::Windows[5];
	W23dStage::Answer = [](void *, unsigned message, std::uintptr_t, std::intptr_t) -> std::intptr_t {
		return message == 0xF0 ? Checked : 0; // BM_GETCHECK
	};
	Check("verify: WM_ERASEBKGND 1", WOL::Verify_Dialog_Proc(dialog, 0x14, 0, 0) == 1);
	Check("verify: colours the black brush", WOL::Verify_Dialog_Proc(dialog, 0x132, 0, 0)
		== reinterpret_cast<std::intptr_t>(Platform::Get_Stock_Object(4)));
	void * const box = W23dStage::Item(0x769);
	std::memset(WOL::NodeConnected, 0, sizeof(WOL::NodeConnected));
	WOL::NodeConnected[0] = 1;
	Checked = 0;
	W23dStage::Log.clear();
	Check("verify: 0x769 0", WOL::Verify_Dialog_Proc(dialog, 0x111, 0x769, 0) == 0);
	Check("verify: connected, unchecked: checked", W23dStage::Log.size() == 2 && Sent(W23dStage::Log[0], box, 0xF0, 0, 0)
		&& Sent(W23dStage::Log[1], box, 0xF1, 1, 0));
	Checked = 2;
	W23dStage::Log.clear();
	WOL::Verify_Dialog_Proc(dialog, 0x111, 0x769, 0);
	Check("verify: connected, reading 2: nothing", W23dStage::Log.size() == 1);
	WOL::NodeConnected[0] = 0;
	Checked = 1;
	W23dStage::Log.clear();
	WOL::Verify_Dialog_Proc(dialog, 0x111, 0x769, 0);
	Check("verify: not connected, checked: unchecked", W23dStage::Log.size() == 2
		&& Sent(W23dStage::Log[1], box, 0xF1, 0, 0));
	Checked = 2;
	W23dStage::Log.clear();
	WOL::Verify_Dialog_Proc(dialog, 0x111, 0x769, 0);
	Check("verify: not connected, reading 2: nothing", W23dStage::Log.size() == 1);
	W23dStage::Log.clear();
	Check("verify: 0x763 0", WOL::Verify_Dialog_Proc(dialog, 0x111, 0x763, 0) == 0);
	Check("verify: 0x763 nothing", W23dStage::Log.empty());
	W23dStage::Answer = nullptr;
	Checked = 0;
}

struct MenuCase
{
	unsigned Id;
	int Screen; // -1: nothing done
	int Selection10;
};

void Run_Menu(char const * name, Platform::DialogProc proc, std::vector<MenuCase> const & cases)
{
	void * const dialog = &W23dStage::Windows[6];
	SessionClass & session = SessionClass::Instance;
	for (MenuCase const & c : cases) {
		OwnerDraw::SimpleDialogControl control;
		Platform::Set_Window_Long(dialog, 8, reinterpret_cast<std::intptr_t>(&control));
		session.unknown_0C = 77;
		session.unknown_10 = 77;
		std::intptr_t const answer = proc(dialog, 0x111, c.Id, 0);
		bool ok = answer == 0;
		if (c.Screen < 0) {
			ok = ok && !control.Done && session.unknown_0C == 77;
		} else {
			ok = ok && control.Done && control.ResultValue == static_cast<int>(c.Id) && session.unknown_0C == c.Screen
				&& session.unknown_10 == c.Selection10;
		}
		if (!ok) {
			std::printf("FAIL %s: 0x%X\n", name, c.Id);
			++failures;
		}
		Platform::Set_Window_Long(dialog, 8, 0);
	}
	Check(name, proc(dialog, 0x14, 0, 0) == 1);
	session.unknown_0C = 0;
	session.unknown_10 = 0;
}

void TestMenus()
{
	Run_Menu("selection", &WOL::Selection_Proc,
		{{0x686, 0, 77}, {0x6E0, 1, 77}, {0x6E1, 4, 77}, {0x6E2, 5, 0}, {0x771, 2, 77}, {0x6E4, 6, 77}, {0x6E3, -1, 0},
			{0x6E5, -1, 0}});
	Run_Menu("selection alt", &WOL::Selection_Proc_Alt,
		{{0x686, 0, 77}, {0x6E0, 1, 77}, {0x6E1, 4, 77}, {0x6E2, 5, 0}, {0x771, 2, 77}, {0x6E3, 3, 77}, {0x6E4, -1, 0},
			{0x6E5, -1, 0}});
	Run_Menu("information", &WOL::Information_Proc, {{0x686, 0, 77}, {0x687, 5, 6}, {0x6E5, -1, 0}});
}

// 0x4ED: SW_HIDE and the element's NeedsControlImage 1 (0x60F760).
void Check_Hidden(char const * name, Platform::DialogProc proc, void * dialog)
{
	W23dStage::Log.clear();
	bool ok = proc(dialog, 0x4ED, 0, 0) == 0;
	auto const shown = W23dStage::Calls('W');
	ok = ok && shown.size() == 1 && shown[0].Window == dialog && shown[0].WParam == 0;
	OwnerDrawDialogElement const * const element = OwnerDraw::Dialogs.Find(dialog);
	ok = ok && element != nullptr && element->NeedsControlImage == 1;
	Check(name, ok);
	Check(name, proc(dialog, 0x200, 0, 0) == 0);
}

void TestLogin()
{
	void * const dialog = &W23dStage::Windows[7];
	Check("login: WM_ERASEBKGND 1", WOL::Login_Proc(dialog, 0x14, 0, 0) == 1);
	Check_Hidden("login: 0x4ED", &WOL::Login_Proc, dialog);
	Check_Hidden("information: 0x4ED", &WOL::Information_Proc, &W23dStage::Windows[6]);
}

void TestForms()
{
	void * dialog = Up(0xF2, &WOL::New_Nick_Proc);
	Check("new nick: no WM_ERASEBKGND case", WOL::New_Nick_Proc(dialog, 0x14, 0, 0) == 0);
	Check("new nick: cancel 0", WOL::New_Nick_Proc(dialog, 0x111, 2, 0) == 0);
	Check("new nick: cancel closed with 2", UI::FindDialog(0xF2) == nullptr && UI::DialogResult == 2);

	dialog = Up(0xF3, &WOL::Registration_Proc);
	W23dStage::Log.clear();
	Check("registration: 0x497 0", WOL::Registration_Proc(dialog, 0x497, 0, 0) == 0);
	auto const sends = W23dStage::Calls('S');
	bool ok = sends.size() == 7;
	int const fields[] = {0x628, 0x72C, 0x627, 0x5E5};
	for (int i = 0; ok && i < 4; ++i) {
		ok = Sent(sends[i], W23dStage::Item(fields[i]), 0x4D1, 1, 0);
	}
	ok = ok && Sent(sends[4], W23dStage::Item(0x628), 0xC5, 9, 0) && Sent(sends[5], W23dStage::Item(0x72C), 0xC5, 8, 0)
		&& Sent(sends[6], W23dStage::Item(0x627), 0xC5, 8, 0);
	Check("registration: 0x497 the fields set up", ok);
	Check("registration: cancel 0", WOL::Registration_Proc(dialog, 0x111, 2, 0) == 0);
	Check("registration: cancel closed with 2", UI::FindDialog(0xF3) == nullptr && UI::DialogResult == 2);
}

struct LeaveChat : W21w::Chat
{
	long LeaveAnswer = 0;
	long OPENYR_SYSTEM_CALL RequestChannelLeave() override
	{
		++Leaves;
		return LeaveAnswer;
	}
};

void TestGuestSetup()
{
	LeaveChat chat;
	void * const dialog = Up(0x12F, &WOL::Guest_Setup_Proc);
	int const phase = WOL::GamePhase;
	WOL::GamePhase = 1;
	Check("guest: cancel while starting 0", WOL::Guest_Setup_Proc(dialog, 0x111, 2, 0) == 0);
	Check("guest: cancel while starting nothing", chat.Leaves == 0 && UI::FindDialog(0x12F) == dialog);
	WOL::GamePhase = 0;
	UI::DialogResult = 0;
	Check("guest: cancel, left 0", WOL::Guest_Setup_Proc(dialog, 0x111, 2, 0) == 0);
	Check("guest: cancel, left: open", chat.Leaves == 1 && UI::FindDialog(0x12F) == dialog);
	chat.LeaveAnswer = -1;
	Check("guest: cancel, leave failed 0", WOL::Guest_Setup_Proc(dialog, 0x111, 2, 0) == 0);
	Check("guest: cancel, leave failed: closed with 2", chat.Leaves == 2 && UI::FindDialog(0x12F) == nullptr
		&& UI::DialogResult == 2);
	WOL::GamePhase = phase;
}

std::intptr_t LocaleData = 0;
decltype(Platform::CreateDialogIndirectHandler) StageCreate = nullptr;

// The stage's dialog made, then WM_INITDIALOG with the init data, as
// Windows sends it.
void * Create_And_Init(void * instance, void const * dialogTemplate, void * parent, Platform::DialogProc proc,
	std::intptr_t param)
{
	void * const window = StageCreate(instance, dialogTemplate, parent, proc, param);
	proc(window, 0x110, 0, param);
	return window;
}

int Run_Locale(std::intptr_t data)
{
	LocaleData = data;
	W23dStage::Clear_Stack();
	W23dStage::Opened.clear();
	W23dStage::Rounds = 0;
	W23dStage::OnPump = [](int round) {
		if (round == 1) {
			W23dStage::Press(1);
		}
	};
	W23dStage::Answer = [](void *, unsigned message, std::uintptr_t, std::intptr_t) -> std::intptr_t {
		if (message == 0x188) { // LB_GETCURSEL
			return 0;
		}
		return message == 0x199 ? LocaleData : 0; // LB_GETITEMDATA
	};
	StageCreate = Platform::CreateDialogIndirectHandler;
	Platform::CreateDialogIndirectHandler = &Create_And_Init;
	int const answer = WOL::Ask_Locale();
	Platform::CreateDialogIndirectHandler = StageCreate;
	W23dStage::OnPump = nullptr;
	W23dStage::Answer = nullptr;
	return answer;
}

void TestAskLocale()
{
	W21w::Chat chat; // no locales
	W23dStage::Missing = {0xFE};
	W23dStage::Opened.clear();
	Check("locale: no template 0", WOL::Ask_Locale() == 0 && W23dStage::Opened.empty());
	W23dStage::Missing.clear();
	Check("locale: the chosen 41", Run_Locale(41) == 41);
	Check("locale: dialog 0xFE", !W23dStage::Opened.empty() && W23dStage::Opened[0].Template == 0xFE);
	Check("locale: a negative one 0", Run_Locale(-3) == 0);
}

void TestSetAway()
{
	WOL::Set_Away(true, u"Out");
	Check("away: set", WOL::IsAway && std::u16string(WOL::AwayMessage.PeekBuffer()) == u"Out");
	WOL::Set_Away(false, u"");
	Check("away: cleared", !WOL::IsAway && WOL::AwayMessage.PeekBuffer()[0] == 0);
}

} // namespace

int main()
{
	// The paint's screen and picture, which the game always has (FIX
	// PaintNoScreen, FIX PaintNoPicture).
	W24uPaint::StandIns paint;
	W23dStage::Install();
	TestWaitDialog();
	TestVerifyDialog();
	TestMenus();
	TestForms();
	TestGuestSetup();
	TestAskLocale();
	TestLogin();
	TestSetAway();
	W23dStage::Remove();
	if (failures == 0) {
		std::printf("w25w_procpins: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
