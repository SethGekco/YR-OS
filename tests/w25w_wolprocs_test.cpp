// Three of the online dialog procedures that came into the ledger in wave
// 25b and had no test: the download dialog's WOL::Download_Proc
// (0x78DA30), the game password dialog's WOL::Password_Dialog_Proc
// (0x78E030) and the locale question's WOL::Locale_Query_Proc (0x796B90),
// on the stage of tests/w23d_stage.h with W21w's chat and download
// objects. Expected values by hand from the disassembly (0x78DA30 to
// 0x78DB61, 0x78E030 to 0x78E226, 0x796B90 to 0x796DD3): the download
// dialog's WM_ERASEBKGND and WM_INITDIALOG 1, WM_PAINT 0, cancel (the
// download aborted, ended with 2), 0x5F4 (ended with 1), another command
// 0; the password dialog's start (the field's 0x4D1, its text emptied,
// limited to 8, focused), 0x4DA (OK clicked by a posted BM_CLICK), the
// field's change (OK off for a text with ' ', ',' or ';'), OK (the text
// kept, ended with 1), cancel (2); the locale question's start (the list
// emptied and filled from the last locale down, 0x4CC below 2 else 0x4CD,
// each row's data its locale, no selection), the list's selection (OK on
// with a row), OK (the row's locale, 0 for none), cancel (0), WM_PAINT 0
// and WM_ERASEBKGND 1.
// VERIFIES 0x78DA30
// VERIFIES 0x78E030
// VERIFIES 0x796B90
#include "w24u_b_standins.h"
#include "w24u_paint_standins.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w23d_stage.h"
#include "w24m_g1_standins.h" // a mouse and a glyphless game font

#include "platform/com.h"
#include "platform/postmessage.h"
#include "platform/window.h"
#include "runtime/wstring.h"
#include "session/wol.h"
#include "ui/ui.h"
#include "wol/buddygames.h"
#include "wol/dialogcontrols.h"
#include "wol/login.h"
#include "wol/sinkservers.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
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
	int LocaleCount = 0;
	long OPENYR_SYSTEM_CALL GetLocaleCount(int * count) override
	{
		*count = LocaleCount;
		return 0;
	}
};

struct Download : W21w::Download
{
	int Aborts = 0;
	long OPENYR_SYSTEM_CALL Abort() override
	{
		++Aborts;
		return 0;
	}
};

bool Logged(char kind, void * window, unsigned message, std::uintptr_t wParam)
{
	for (W23dStage::Call const & call : W23dStage::Log) {
		if (call.Kind == kind && call.Window == window && call.Message == message && call.WParam == wParam) {
			return true;
		}
	}
	return false;
}

bool Sent(W23dStage::Call const & call, void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return call.Kind == 'S' && call.Window == window && call.Message == message && call.WParam == wParam
		&& call.LParam == lParam;
}

void * const Dialog = &W23dStage::Windows[2];

std::intptr_t Command(Platform::DialogProc proc, int id, unsigned code = 0, void * control = nullptr)
{
	return proc(Dialog, 0x111, static_cast<std::uintptr_t>(id) | (static_cast<std::uintptr_t>(code) << 16),
		reinterpret_cast<std::intptr_t>(control));
}

// The control kept from WM_INITDIALOG (the init data's +4).
void Init(Platform::DialogProc proc, OwnerDraw::DialogControl * control)
{
	unsigned char data[16] = {};
	std::intptr_t const word = reinterpret_cast<std::intptr_t>(control);
	std::memcpy(data + 4, &word, sizeof word);
	proc(Dialog, 0x110, 0, reinterpret_cast<std::intptr_t>(data));
}

// The texts the stage's fields answer (narrow 0x4B5 / length 0x0E).
std::string FieldText;
std::intptr_t Selected = -1;
std::vector<std::pair<unsigned, std::u16string>> Rows; // the list's adds: message, text
std::vector<std::pair<std::uintptr_t, std::intptr_t>> RowData; // LB_SETITEMDATA

std::intptr_t Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (window == W23dStage::Item(0x72C)) {
		if (message == 0x0E) {
			return static_cast<std::intptr_t>(FieldText.size());
		}
		if (message == 0x4B5) {
			std::size_t const size = FieldText.size() < wParam ? FieldText.size() : wParam - 1;
			std::memcpy(reinterpret_cast<char *>(lParam), FieldText.data(), size);
			reinterpret_cast<char *>(lParam)[size] = 0;
			return static_cast<std::intptr_t>(size);
		}
	}
	if (window == W23dStage::Item(0x3F0)) {
		switch (message) {
		case 0x4CC:
		case 0x4CD: {
			std::u16string text;
			for (auto const * at = reinterpret_cast<char16_t const *>(lParam); at != nullptr && *at != 0; ++at) {
				text.push_back(*at);
			}
			Rows.emplace_back(message, text);
			return static_cast<std::intptr_t>(Rows.size() - 1);
		}
		case 0x19A:
			RowData.emplace_back(wParam, lParam);
			return 0;
		case 0x188:
			return Selected;
		case 0x199:
			for (auto const & entry : RowData) {
				if (static_cast<std::intptr_t>(entry.first) == static_cast<std::intptr_t>(wParam)) {
					return entry.second;
				}
			}
			return -1;
		default:
			return 0;
		}
	}
	return 0;
}

std::vector<std::pair<void *, unsigned>> Posts;
int Post(void * window, unsigned message, std::uintptr_t, std::intptr_t)
{
	Posts.emplace_back(window, message);
	return 1;
}

void TestDownload()
{
	Download download;
	SimpleWonlineDialogControl control;
	Init(&WOL::Download_Proc, &control);
	Check("download: WM_INITDIALOG keeps the control", Platform::Get_Window_Long(Dialog, 8) == reinterpret_cast<std::intptr_t>(&control));
	Check("download: WM_ERASEBKGND 1", WOL::Download_Proc(Dialog, 0x14, 0, 0) == 1);
	Check("download: WM_INITDIALOG 1", WOL::Download_Proc(Dialog, 0x110, 0, 0) == 1);
	Check("download: WM_PAINT 0", WOL::Download_Proc(Dialog, 0xF, 0, 0) == 0);
	Check("download: another message 0", WOL::Download_Proc(Dialog, 0x1234, 0, 0) == 0);
	Check("download: another command 0", Command(&WOL::Download_Proc, 1) == 0 && download.Aborts == 0);
	UI::DialogCount = 1;
	UI::DialogStack[0] = UI::DialogStackEntry{Dialog, 0x10B};
	UI::DialogResult = 0;
	Check("download: cancel 1", Command(&WOL::Download_Proc, 2) == 1);
	Check("download: cancel aborts, ends with 2", download.Aborts == 1 && UI::DialogResult == 2);
	UI::DialogCount = 1;
	UI::DialogStack[0] = UI::DialogStackEntry{Dialog, 0x10B};
	UI::DialogResult = 0;
	Check("download: 0x5F4 1, ended with 1", WOL::Download_Proc(Dialog, 0x5F4, 0, 0) == 1 && UI::DialogResult == 1
		&& download.Aborts == 1);
	UI::DialogCount = 0;
	UI::TopDialog = nullptr;
}

void TestPassword()
{
	WonlineStringDialogControl control;
	Init(&WOL::Password_Dialog_Proc, &control);
	W23dStage::Log.clear();
	Check("password: start 0", WOL::Password_Dialog_Proc(Dialog, 0x497, 0, 0) == 0);
	void * const field = W23dStage::Item(0x72C);
	Check("password: start, 0x4D1 (1), emptied, limited to 8", Logged('S', field, 0x4D1, 1) && Logged('S', field, 0x4B4, 0)
		&& Logged('S', field, 0xC5, 8));
	// 0x4DA posts through PostMessageA (the thread's queue, platform/com.h).
	Platform_PostedMessages().clear();
	Check("password: 0x4DA 0", WOL::Password_Dialog_Proc(Dialog, 0x4DA, 0, 0) == 0);
	Check("password: 0x4DA posts a click on OK", Platform_PostedMessages().size() == 1
		&& Platform_PostedMessages()[0].Window == W23dStage::Item(1) && Platform_PostedMessages()[0].Id == 0xF5);
	Platform_PostedMessages().clear();
	W23dStage::Log.clear();
	FieldText = "secret";
	Command(&WOL::Password_Dialog_Proc, 0x72C, 0, field);
	Check("password: a plain text, OK on", Logged('E', W23dStage::Item(1), 0, 1));
	for (char const * bad : {"a b", "a,b", "a;b"}) {
		W23dStage::Log.clear();
		FieldText = bad;
		Command(&WOL::Password_Dialog_Proc, 0x72C, 0, field);
		Check("password: ' ', ',' or ';', OK off", Logged('E', W23dStage::Item(1), 0, 0));
	}
	W23dStage::Log.clear();
	Command(&WOL::Password_Dialog_Proc, 0x72C, 0, nullptr);
	Check("password: no field handle, nothing", W23dStage::Calls('E').empty());
	FieldText = "pw";
	Check("password: OK 0", Command(&WOL::Password_Dialog_Proc, 1) == 0);
	Check("password: OK keeps the text, ends with 1", std::string(control.Text.PeekBuffer()) == "pw" && control.IsDone()
		&& control.GetResult() == 1);
	WonlineStringDialogControl other;
	Init(&WOL::Password_Dialog_Proc, &other);
	Command(&WOL::Password_Dialog_Proc, 2);
	Check("password: cancel ends with 2", other.IsDone() && other.GetResult() == 2 && other.Text.Length() == 0);
	Check("password: WM_PAINT 0", WOL::Password_Dialog_Proc(Dialog, 0xF, 0, 0) == 0);
	// UI::StandardWndProc (0x622B50, asked first) answers WM_ERASEBKGND.
	Check("password: WM_ERASEBKGND 1", WOL::Password_Dialog_Proc(Dialog, 0x14, 0, 0) == 1);
	Check("password: another message 0", WOL::Password_Dialog_Proc(Dialog, 0x1234, 0, 0) == 0);
}

void TestLocaleQuery(Chat & chat)
{
	W20wStrings::Scope strings({{"WOL:Locale00", u"None"}, {"WOL:Locale01", u"USA"}, {"WOL:Locale02", u"Norway"}});
	SimpleWonlineDialogControl control;
	Init(&WOL::Locale_Query_Proc, &control);
	Check("locale: WM_ERASEBKGND 1", WOL::Locale_Query_Proc(Dialog, 0x14, 0, 0) == 1);
	Check("locale: WM_PAINT 0", WOL::Locale_Query_Proc(Dialog, 0xF, 0, 0) == 0);
	chat.LocaleCount = 3;
	Rows.clear();
	RowData.clear();
	W23dStage::Log.clear();
	Check("locale: start 0", WOL::Locale_Query_Proc(Dialog, 0x497, 0, 0) == 0);
	void * const list = W23dStage::Item(0x3F0);
	// UI::StandardWndProc (asked first) sends 0x4A9 (the dialog, 1) to the
	// dialog; then the list is emptied.
	Check("locale: 0x4A9 first, then the list emptied", W23dStage::Log.size() >= 2
		&& Sent(W23dStage::Log[0], Dialog, 0x4A9, reinterpret_cast<std::uintptr_t>(Dialog), 1)
		&& W23dStage::Log[1].Window == list && W23dStage::Log[1].Message == 0x184);
	Check("locale: from the last down, 0x4CD from 2", Rows == std::vector<std::pair<unsigned, std::u16string>>(
		{{0x4CD, u"Norway"}, {0x4CC, u"USA"}, {0x4CC, u"None"}}));
	Check("locale: each row's data its locale", RowData
		== std::vector<std::pair<std::uintptr_t, std::intptr_t>>({{0, 2}, {1, 1}, {2, 0}}));
	Check("locale: no selection", Logged('S', list, 0x186, static_cast<std::uintptr_t>(-1)));
	chat.LocaleCount = 0;
	Rows.clear();
	WOL::Locale_Query_Proc(Dialog, 0x497, 0, 0);
	Check("locale: no locales, nothing added", Rows.empty());
	// The selection: OK (the control 1, as the code) on with a row.
	W23dStage::Log.clear();
	Selected = 1;
	Command(&WOL::Locale_Query_Proc, 0x3F0, 1, list);
	Check("locale: a row chosen, OK on", Logged('E', W23dStage::Item(1), 0, 1));
	W23dStage::Log.clear();
	Selected = -1;
	Command(&WOL::Locale_Query_Proc, 0x3F0, 1, list);
	Check("locale: none chosen, OK off", Logged('E', W23dStage::Item(1), 0, 0));
	W23dStage::Log.clear();
	Command(&WOL::Locale_Query_Proc, 0x3F0, 2, list);
	Check("locale: another notification, nothing", W23dStage::Calls('E').empty());
	// OK: the chosen row's locale (row 0 holds locale 2).
	Selected = 0;
	Check("locale: OK 0", Command(&WOL::Locale_Query_Proc, 1) == 0);
	Check("locale: OK ends with the row's locale", control.IsDone() && control.GetResult() == 2);
	SimpleWonlineDialogControl none;
	Init(&WOL::Locale_Query_Proc, &none);
	Selected = -1;
	Command(&WOL::Locale_Query_Proc, 1);
	Check("locale: OK without a row, 0", none.IsDone() && none.GetResult() == 0);
	SimpleWonlineDialogControl cancel;
	Init(&WOL::Locale_Query_Proc, &cancel);
	Command(&WOL::Locale_Query_Proc, 2);
	Check("locale: cancel, 0", cancel.IsDone() && cancel.GetResult() == 0);
	RowData.clear();
}

} // namespace

int main()
{
	// The paint's screen and picture, which the game always has (FIX
	// PaintNoScreen, FIX PaintNoPicture).
	W24uPaint::StandIns paint;
	W23dStage::Install();
	W23dStage::Answer = &Answer;
	Platform::PostMessageHandler = &Post;
	Chat chat;
	WOL::IChat * const saved = WOL::Chat;
	WOL::Chat = &chat;
	TestDownload();
	TestPassword();
	TestLocaleQuery(chat);
	WOL::Chat = saved;
	Platform::PostMessageHandler = nullptr;
	W23dStage::Remove();
	if (failures == 0) {
		std::printf("w25w_wolprocs: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
