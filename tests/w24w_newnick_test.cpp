// VERIFIES 0x788B00
//
// The new nick (wave 24w, fork L1), expected values by hand from the
// disassembly. The forms' procedures (0x78E230 and 0x78E950, outside the
// ledger) run here at their OK and Cancel. The update check
// (RequestServerList with 0x2900, 0x10001, "TibSun", "TibPass99", 0x23)
// waited for 100 ms at a time; answer 0: only the log-in dialog shown
// again. The form cancelled: its first fields (January, blank day and
// year and e-mail, the newsletter checked), the log-in dialog hidden and
// shown again (1, then 5). The form's errors: a month matching no name
// keeps the month (here -1: invalid), a blank day, December called
// invalid (with a short e-mail), a blank year, a day past 31, a short
// e-mail; the form shown again with the last try's fields. The age
// checked (month from 1, day, year, e-mail), then the registration form
// by the years (0xF4 from 18, 0xF3 13 to 17, 0xE6 under 13 or none): a
// repeat unlike the password, a password not of 8 characters, then the
// new nick asked (with the parent's e-mail only in 0xF3, the share check
// only in 0xF4): a result not negative ends it, a negative one brings the
// registration form again. Under 13 without consent the consent question
// (no: the form again). No years with 0x80040100: TXT_REQUIRED_FIELD;
// the age check refused: TXT_CANT_CONNECT and the registration form
// 0xE6; the new nick refused: TXT_CANT_CONNECT and the end.
#include "w24u_b_standins.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "platform/sleep.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/wstring.h"
#include "session/wol.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w22w_box.h"
#include "w23d_stage.h"
#include "wol/channellist.h"
#include "wol/eventsinks.h"
#include "wol/newnick.h"

#include <cstdio>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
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

struct Chat : W21w::Chat
{
	std::vector<std::string> ServerLists;
	long OPENYR_SYSTEM_CALL RequestServerList(unsigned long sku, unsigned long version, char * login, char * password, int timeout)
		override
	{
		ServerLists.push_back(std::to_string(sku) + "/" + std::to_string(version) + "/" + login + "/" + password + "/"
			+ std::to_string(timeout));
		return 0;
	}
};

struct NetUtil : W21w::NetUtil
{
	std::vector<std::string> AgeChecks;
	std::vector<std::string> NewNicks;
	long AgeAnswer = 0;
	long NickAnswer = 0;
	long OPENYR_SYSTEM_CALL RequestAgeCheck(int month, int day, int year, char * email) override
	{
		AgeChecks.push_back(std::to_string(month) + "/" + std::to_string(day) + "/" + std::to_string(year) + "/" + email);
		return AgeAnswer;
	}
	long OPENYR_SYSTEM_CALL RequestNewNick(char * nick, char * password, char * email, char * parentEmail, int newsletter, int share)
		override
	{
		NewNicks.push_back(std::string(nick) + "/" + password + "/" + email + "/" + parentEmail + "/"
			+ std::to_string(newsletter) + "/" + std::to_string(share));
		return NickAnswer;
	}
};

// The hidden surface the dialog frame is drawn on (as
// tests/w24w_login_flow_test.cpp's).
struct Frame : BSurface
{
	Frame()
		: BSurface(64, 48)
	{
	}
	bool Fill(unsigned) override { return true; }
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
};

void Frame_Setup(Frame & hidden)
{
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	static RectangleStruct none{0, 0, 0, 0};
	OwnerDraw::MainScreenRect = &none;
	OwnerDraw::SideTopRect = &none;
	OwnerDraw::ButtonBackgroundRect = &none;
	OwnerDraw::SmallButtonAnimRect = &none;
	OwnerDraw::SideBottomRect = &none;
	OwnerDraw::LowerScreenRect = &none;
	OwnerDraw::MapButtonRect = &none; // the slide (DrawCampaignMenuTransition) reads these two
	OwnerDraw::WarningTemplateRect = &none;
	OwnerDraw::ButtonBackgroundCount = 0;
	OwnerDraw::FrameLoaded = true;
	Platform::ClientRectHandler = [](void *, LTRBStruct *) { return 0; };
	DSurface::Hidden = &hidden;
}

char EventMarks[18];
std::deque<unsigned> Waits;
std::vector<unsigned> WaitTimes;

unsigned On_Wait(void * const *, unsigned count, unsigned milliseconds)
{
	if (Waits.empty() || count != 18) {
		return 0; // the abort ends any runaway case
	}
	unsigned const result = Waits.front();
	Waits.pop_front();
	WaitTimes.push_back(milliseconds);
	return result;
}

bool On_Reset(void *)
{
	return true;
}

int Id(void * window)
{
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(window) - 0x10000);
}

bool Is_Item(void * window)
{
	std::uintptr_t const value = reinterpret_cast<std::uintptr_t>(window);
	return value >= 0x10000 && value < 0x20000;
}

std::string Hex(int value)
{
	char line[16];
	std::snprintf(line, sizeof(line), "%X", static_cast<unsigned>(value));
	return line;
}

// The controls' texts and checks as the player left them, and what the
// forms were given ("id:text", "id:sel:n", "id:check:n").
std::map<int, std::string> Texts;
std::map<int, std::intptr_t> Checks;
std::vector<std::string> Shown;

std::intptr_t Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (!Is_Item(window)) {
		return 0;
	}
	int const id = Id(window);
	switch (message) {
	case 0x0E: // WM_GETTEXTLENGTH
		return static_cast<std::intptr_t>(Texts[id].size());
	case 0x4B5:
		std::strcpy(reinterpret_cast<char *>(lParam), Texts[id].c_str());
		return 1;
	case 0xF0: // BM_GETCHECK
		return Checks[id];
	case 0x4B4:
		Shown.push_back(Hex(id) + ":" + reinterpret_cast<char const *>(lParam));
		return 0;
	case 0x14E: // CB_SETCURSEL
		Shown.push_back(Hex(id) + ":sel:" + std::to_string(static_cast<int>(wParam)));
		return 0;
	case 0xF1: // BM_SETCHECK
		Shown.push_back(Hex(id) + ":check:" + std::to_string(static_cast<int>(wParam)));
		return 0;
	default:
		return 0;
	}
}

// What the player does with a form when it is up: its fields and the
// button pressed (1 OK, 2 Cancel).
struct Step
{
	unsigned Form;
	std::map<int, std::string> Texts;
	std::map<int, std::intptr_t> Checks;
	int Button;
};

std::deque<Step> Steps;
std::deque<std::function<void()>> SinkAnswers; // what a sink does while the waiting dialog waits
std::vector<std::size_t> ShownAt;              // Shown's size at each press

void On_Pump(int)
{
	void * const waiting = UI::FindDialog(0xC4);
	if (waiting != nullptr && (WOL::AwaitedAnswers & 0x100) != 0) {
		if (!SinkAnswers.empty()) {
			SinkAnswers.front()();
			SinkAnswers.pop_front();
		}
		WOL::AwaitedAnswers = 0;
		UI::CloseDialog(waiting, 0);
		return;
	}
	if (Steps.empty() || W23dStage::Opened.empty()) {
		return;
	}
	Step const step = Steps.front();
	if (UI::FindDialog(static_cast<int>(step.Form)) == nullptr || W23dStage::Opened.back().Template != step.Form) {
		return;
	}
	Steps.pop_front();
	Texts = step.Texts;
	Checks = step.Checks;
	ShownAt.push_back(Shown.size());
	W23dStage::Press(step.Button);
}

char Login = 0; // the log-in dialog (not on the stack)

void Stage()
{
	W23dStage::Install(&On_Pump);
	W23dStage::Answer = &Answer;
	Texts.clear();
	Checks.clear();
	Shown.clear();
	ShownAt.clear();
	WaitTimes.clear();
	WOL::AwaitedAnswers = 0;
}

std::vector<unsigned> Templates()
{
	std::vector<unsigned> found;
	for (W23dStage::Made const & made : W23dStage::Opened) {
		found.push_back(made.Template);
	}
	return found;
}

std::vector<int> Login_Shows()
{
	std::vector<int> found;
	for (W23dStage::Call const & call : W23dStage::Calls('W')) {
		if (call.Window == &Login) {
			found.push_back(static_cast<int>(call.WParam));
		}
	}
	return found;
}

// Shown from the `index`th press's mark (the fields given to the form up
// after it) to the next mark.
std::vector<std::string> Shown_After(std::size_t index)
{
	std::size_t const from = index < ShownAt.size() ? ShownAt[index] : Shown.size();
	std::size_t const to = index + 1 < ShownAt.size() ? ShownAt[index + 1] : Shown.size();
	return std::vector<std::string>(Shown.begin() + static_cast<std::ptrdiff_t>(from),
		Shown.begin() + static_cast<std::ptrdiff_t>(to));
}

void Reset_Globals()
{
	WOL::NewNickMonth = 0;
	WOL::NewNickDay = 0;
	WOL::NewNickYear = 0;
	WOL::NewNickNewsletter = 0;
	WOL::NewNickShareInfo = 0;
	WOL::NewNickResult = 0;
	WOL::AgeCheckYears = 0;
	WOL::AgeCheckConsent = 0;
	WOL::AgeCheckResult = 0;
	InitialValues::g_b76e34 = "";
	InitialValues::g_b77794 = "";
	InitialValues::g_b765ec = "";
	InitialValues::g_b778f4 = "";
	InitialValues::g_b778fc = "";
}

Step Form(std::string const & month, std::string const & day, std::string const & year, std::string const & email,
	std::intptr_t newsletter = 0)
{
	return Step{0xE7, {{0x62E, month}, {0x62F, day}, {0x630, year}, {0x626, email}}, {{0x631, newsletter}}, 1};
}

Step Registration(unsigned form, std::string const & nick, std::string const & password, std::string const & repeat,
	std::string const & parent = "", std::intptr_t share = 0)
{
	return Step{form, {{0x628, nick}, {0x72C, password}, {0x627, repeat}, {0x5E5, parent}}, {{0x66B, share}}, 1};
}

Step Cancel(unsigned form)
{
	return Step{form, {}, {}, 2};
}

void Test_Update_Aborted(Chat & chat)
{
	Reset_Globals();
	Stage();
	Waits.assign({0x102, 0});
	{
		W22wBox::Scope box;
		WOL::New_Nick(&Login);
		Check("aborted: no message", box.Texts().empty());
	}
	Check("aborted: the update check asked", chat.ServerLists == std::vector<std::string>{"10496/65537/TibSun/TibPass99/35"});
	Check("aborted: waited twice, 100 ms", WaitTimes == std::vector<unsigned>{100, 100} && W23dStage::Rounds >= 1);
	Check("aborted: only the waiting dialog", Templates() == std::vector<unsigned>{0xC4});
	bool destroyed = false;
	for (void * const window : W23dStage::Destroyed) {
		destroyed = destroyed || window == &W23dStage::Windows[0];
	}
	Check("aborted: the waiting dialog closed", destroyed && UI::DialogCount == 0);
	Check("aborted: the log-in dialog shown", Login_Shows() == std::vector<int>{5});
	W23dStage::Remove();
	chat.ServerLists.clear();
}

void Test_Cancelled()
{
	Reset_Globals();
	Stage();
	Waits.assign({1});
	Steps.assign({Cancel(0xE7)});
	{
		W22wBox::Scope box;
		WOL::New_Nick(&Login);
		Check("cancelled: no message", box.Texts().empty());
	}
	Check("cancelled: the form with New_Nick_Proc", Templates() == std::vector<unsigned>{0xC4, 0xE7}
		&& W23dStage::Opened[1].Proc == &WOL::New_Nick_Proc);
	Check("cancelled: the first fields", Shown == std::vector<std::string>{"62E:sel:0", "62F:", "630:", "626:", "631:check:1"});
	Check("cancelled: the log-in dialog hidden, then shown", Login_Shows() == std::vector<int>{0, 1, 5});
	Check("cancelled: every dialog closed", UI::DialogCount == 0 && Steps.empty());
	W23dStage::Remove();
}

void Test_Form_Errors(NetUtil & net)
{
	Reset_Globals();
	WOL::NewNickMonth = -2;
	Stage();
	Waits.assign({1});
	Steps.assign({Form("Smarch", "5", "1990", "a@b.cd"), Form("march", "", "1990", "a@b.cd"),
		Form("DECEMBER", "5", "1990", "abc"), Form("May", "5", "", "abcdef"), Form("May", "40", "1990", "abc"),
		Form("May", "5", "1990", "abc", 1), Cancel(0xE7)});
	std::vector<std::u16string> texts;
	{
		W22wBox::Scope box;
		WOL::New_Nick(&Login);
		texts = box.Texts();
	}
	Check("errors: the messages", texts == std::vector<std::u16string>{u"invalid month", u"invalid day",
		u"invalid month", u"invalid year", u"invalid day", u"invalid email"});
	Check("errors: no age check", net.AgeChecks.empty());
	Check("errors: the form again with the last try", Shown_After(1)
		== std::vector<std::string>{"62E:sel:2", "62F:", "630:1990", "626:a@b.cd", "631:check:0"});
	Check("errors: December's place", Shown_After(2)
		== std::vector<std::string>{"62E:sel:11", "62F:5", "630:1990", "626:abc", "631:check:0"});
	Check("errors: the newsletter check kept", Shown_After(5)
		== std::vector<std::string>{"62E:sel:4", "62F:5", "630:1990", "626:abc", "631:check:1"});
	Check("errors: the e-mail read", InitialValues::g_b76e34 == "abc" && WOL::NewNickDay == 5 && WOL::NewNickYear == 1990
		&& WOL::NewNickMonth == 4 && WOL::NewNickNewsletter == 1);
	Check("errors: every form closed", Steps.empty() && UI::DialogCount == 0);
	W23dStage::Remove();
}

void Test_Adult(NetUtil & net)
{
	Reset_Globals();
	Stage();
	Waits.assign({1});
	Steps.assign({Form("May", "20", "1980", "me@site.com", 1), Registration(0xF4, "Nick", "pw123456", "pw123457"),
		Registration(0xF4, "Nick", "pw12345", "pw12345"), Registration(0xF4, "Nick", "pw123456", "pw123456", "", 1)});
	SinkAnswers.assign({[] { WOL::AgeCheckYears = 40; }, [] { WOL::NewNickResult = 0; }});
	std::vector<std::u16string> texts;
	{
		W22wBox::Scope box;
		WOL::New_Nick(&Login);
		texts = box.Texts();
	}
	Check("adult: the age checked", net.AgeChecks == std::vector<std::string>{"5/20/1980/me@site.com"});
	Check("adult: the password errors", texts == std::vector<std::u16string>{u"verify", u"too short"});
	Check("adult: the nick asked with the share check", net.NewNicks == std::vector<std::string>{
		"Nick/pw123456/me@site.com//1/1"});
	Check("adult: the forms", Templates() == std::vector<unsigned>{0xC4, 0xE7, 0xC4, 0xF4, 0xF4, 0xF4, 0xC4}
		&& W23dStage::Opened[3].Proc == &WOL::Registration_Proc);
	Check("adult: the registration form's first fields", Shown_After(0)
		== std::vector<std::string>{"628:", "5E5:", "72C:", "627:"});
	Check("adult: the registration form again with the last try", Shown_After(1)
		== std::vector<std::string>{"628:Nick", "5E5:", "72C:pw123456", "627:pw123457"});
	Check("adult: the log-in dialog hidden, then shown", Login_Shows() == std::vector<int>{0, 5});
	Check("adult: every dialog closed", UI::DialogCount == 0 && Steps.empty() && SinkAnswers.empty());
	W23dStage::Remove();
	net.AgeChecks.clear();
	net.NewNicks.clear();
}

void Test_Teen(NetUtil & net)
{
	Reset_Globals();
	Stage();
	Waits.assign({1});
	Steps.assign({Form("June", "1", "2010", "kid@site.com"), Registration(0xF3, "Kid", "pw000000", "pw000000",
		"mom@site.com", 1), Cancel(0xF3), Cancel(0xE7)});
	SinkAnswers.assign({[] { WOL::AgeCheckYears = 15; }, [] { WOL::NewNickResult = -1; }});
	WOL::NewNickShareInfo = 7;
	{
		W22wBox::Scope box;
		WOL::New_Nick(&Login);
		Check("teen: no message", box.Texts().empty());
	}
	Check("teen: the nick asked with the parent's e-mail, no share", net.NewNicks == std::vector<std::string>{
		"Kid/pw000000/kid@site.com/mom@site.com/0/0"});
	Check("teen: the forms", Templates() == std::vector<unsigned>{0xC4, 0xE7, 0xC4, 0xF3, 0xC4, 0xF3, 0xE7});
	Check("teen: the parent's e-mail read", InitialValues::g_b765ec == "mom@site.com" && WOL::NewNickShareInfo == 7);
	Check("teen: the log-in dialog hidden, then shown", Login_Shows() == std::vector<int>{0, 0, 1, 5});
	Check("teen: every dialog closed", UI::DialogCount == 0 && Steps.empty() && SinkAnswers.empty());
	W23dStage::Remove();
	net.AgeChecks.clear();
	net.NewNicks.clear();
}

void Test_Consent(NetUtil & net)
{
	Reset_Globals();
	Stage();
	Waits.assign({1});
	Steps.assign({Form("July", "1", "2016", "kid@site.com"), Cancel(0xE7)});
	SinkAnswers.assign({[] { WOL::AgeCheckYears = 10; }});
	std::vector<std::u16string> texts;
	{
		W22wBox::Scope box(7); // no
		WOL::New_Nick(&Login);
		texts = box.Texts();
	}
	Check("consent: asked", texts == std::vector<std::u16string>{u"consent"});
	Check("consent: no registration form", Templates() == std::vector<unsigned>{0xC4, 0xE7, 0xC4, 0xE7});
	Check("consent: no nick asked", net.AgeChecks.size() == 1 && net.NewNicks.empty());
	W23dStage::Remove();
	net.AgeChecks.clear();
}

void Test_Failures(NetUtil & net)
{
	Reset_Globals();
	Stage();
	Waits.assign({1});
	Steps.assign({Form("May", "20", "1980", "me@site.com"), Form("May", "20", "1980", "me@site.com"),
		Registration(0xE6, "Nick", "pw123456", "pw123456")});
	// The first age check answered without years (0x80040100); the next
	// request refused, as is the new nick.
	SinkAnswers.assign({[&net] {
		WOL::AgeCheckResult = static_cast<int>(0x80040100u);
		net.AgeAnswer = 1;
	}});
	net.NickAnswer = 1;
	std::vector<std::u16string> texts;
	{
		W22wBox::Scope box;
		WOL::New_Nick(&Login);
		texts = box.Texts();
	}
	Check("failures: the messages", texts == std::vector<std::u16string>{u"required", u"no connect", u"no connect"});
	Check("failures: two age checks, one nick", net.AgeChecks.size() == 2 && net.NewNicks.size() == 1);
	Check("failures: the forms", Templates() == std::vector<unsigned>{0xC4, 0xE7, 0xC4, 0xE7, 0xE6});
	Check("failures: the log-in dialog hidden, then shown", Login_Shows() == std::vector<int>{0, 0, 5});
	Check("failures: every dialog closed", UI::DialogCount == 0 && Steps.empty() && SinkAnswers.empty());
	W23dStage::Remove();
	net.AgeAnswer = 0;
	net.NickAnswer = 0;
}

} // namespace

int main()
{
	// The screens the slide (DrawCampaignMenuTransition) draws on and copies
	// between: the executable reads them unchecked (FIX TransitionNoScreens).
	static BSurface primaryScreen(640, 480);
	static BSurface alternateScreen(640, 480);
	DSurface::Primary = &primaryScreen;
	DSurface::Alternate = &alternateScreen;
	W20wStrings::Scope strings({{"WOL:NewAccountFetch", u"fetching"}, {"WOL:RequestingNickname", u"requesting"},
		{"TXT_REQ_NICK", u"nick wait"}, {"TXT_INVALID_MONTH", u"invalid month"}, {"TXT_INVALID_DAY", u"invalid day"},
		{"TXT_INVALID_YEAR", u"invalid year"}, {"TXT_INVALID_EMAIL", u"invalid email"},
		{"TXT_REQUIRED_FIELD", u"required"}, {"TXT_CANT_CONNECT", u"no connect"}, {"TXT_CONSENT_REQUIRED", u"consent"},
		{"TXT_PASSWORD_VERIFY", u"verify"}, {"TXT_PASSWORD_TOO_SHORT", u"too short"}, {"TXT_JANUARY", u"January"},
		{"TXT_FEBRUARY", u"February"}, {"TXT_MARCH", u"March"}, {"TXT_APRIL", u"April"}, {"TXT_MAY", u"May"},
		{"TXT_JUNE", u"June"}, {"TXT_JULY", u"July"}, {"TXT_AUGUST", u"August"}, {"TXT_SEPTEMBER", u"September"},
		{"TXT_OCTOBER", u"October"}, {"TXT_NOVEMBER", u"November"}, {"TXT_DECEMBER", u"December"}});
	Frame hidden;
	Frame_Setup(hidden);
	Platform::SleepHandler = [](unsigned) {}; // the slide's ticks
	for (int i = 0; i < 18; ++i) {
		WOL::Events[i] = &EventMarks[i];
	}
	WOL::WaitEventsHandler = &On_Wait;
	WOL::ResetEventHandler = &On_Reset;
	{
		Chat chat;
		NetUtil net;
		Test_Update_Aborted(chat);
		Test_Cancelled();
		Test_Form_Errors(net);
		Test_Adult(net);
		Test_Teen(net);
		Test_Consent(net);
		Test_Failures(net);
	}
	WOL::WaitEventsHandler = nullptr;
	WOL::ResetEventHandler = nullptr;
	for (void *& event : WOL::Events) {
		event = nullptr;
	}
	Platform::ClientRectHandler = nullptr;
	Platform::SleepHandler = nullptr;
	DSurface::Hidden = nullptr;
	if (failures == 0) {
		std::printf("w24w_newnick_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
