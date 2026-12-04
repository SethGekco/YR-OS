// The page reply dialog's procedure WOL::Page_Reply_Proc (0x79DB50, in
// the ledger since wave 25b) and the chosen buddy's page dialog
// WOL::Buddy_Page_Proc (0x79D720, wave 25b, no caller), on the stage of
// tests/w23d_stage.h with the chat output a W20wChat box. Expected values by
// hand from the disassembly (0x79DB50 to 0x79DFDA, 0x79D720 to 0x79DA8C).
// The start message limits and empties the line box, disables send, gives
// the reply line the pager's name and releases the mouse; the chat output's
// selection names the pager again; the line box's EN_CHANGE enables send
// only for a line, its 0x400 changes nothing, its 0x501 clicks send for a
// line left after the breaks are cut; send pages the line (cut) to the
// pager and shows "[me] line" in colour 0xF0F0 (nothing without a pager or
// a line), then disables the button and repaints the box; close ends the
// dialog with 0x5C2. The pager is the selected buddy here (the stand-in
// output answers no line text). The cut of a long pager name runs only
// under Fixes (PageReplyNameBound). The buddy page: its start message
// limits and empties the box, disables send and names the chosen buddy in
// 0x712 (the mouse kept); 0x501 clicks send with or without a line; send
// pages the line (cut) to the chosen buddy with a line, shows nothing,
// repaints the box and ends the dialog with 0x5C2 (the button left on);
// close ends it with 0x686 (FIX BuddyPageNameBound under Fixes).
// VERIFIES 0x79DB50
// VERIFIES 0x79D720
#include "w20w_chatlist.h"
#include "w21w_fakes.h"
#include "w23d_stage.h"
#include "w24m_g1_standins.h" // a mouse and a glyphless game font

#include "game/initialvalues.h"
#include "platform/window.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "session/wol.h"
#include "ui/ui.h"
#include "ui/wwmouseclass.h"
#include "wol/sinkpages.h"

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

std::u16string Wide(WideChar const * text)
{
	std::u16string out;
	while (text != nullptr && *text != 0) {
		out.push_back(static_cast<char16_t>(*text++));
	}
	return out;
}

char Dialog = 0;
W20wChat::Box Output;
std::u16string LineText; // the line box's (0x540) text

void * Item(void * dialog, int id)
{
	if (dialog == &Dialog && id == 0x53F) {
		return &Output;
	}
	return W23dStage::Item(id);
}

// The texts the reply line (0x718) was given (0x4B4), in order: kept as
// they come (the procedure's name is a temporary).
std::vector<std::string> Replies;
// The texts the buddy page's recipient line (0x712) was given (0x4B4).
std::vector<std::string> Recipients;

std::intptr_t Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (window == W23dStage::Item(0x718) && message == 0x4B4) {
		Replies.emplace_back(reinterpret_cast<char const *>(lParam));
		return 0;
	}
	if (window == W23dStage::Item(0x712) && message == 0x4B4) {
		Recipients.emplace_back(reinterpret_cast<char const *>(lParam));
		return 0;
	}
	if (window != W23dStage::Item(0x540)) {
		return 0;
	}
	if (message == 0x0E) { // WM_GETTEXTLENGTH
		return static_cast<std::intptr_t>(LineText.size());
	}
	if (message == 0x4B3) { // the wide text, at most wParam characters
		std::size_t const size = LineText.size() < wParam ? LineText.size() : wParam - 1;
		auto * const out = reinterpret_cast<char16_t *>(lParam);
		std::memcpy(out, LineText.data(), size * sizeof(char16_t));
		out[size] = 0;
		return static_cast<std::intptr_t>(size);
	}
	return 0;
}

struct ProbeMouse : WWMouseClass
{
	int Releases = 0;
	void ReleaseMouse() override { ++Releases; }
};

std::intptr_t Send(unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return WOL::Page_Reply_Proc(&Dialog, message, wParam, lParam);
}

std::intptr_t Command(int id, unsigned code, void * control)
{
	return Send(0x111, static_cast<std::uintptr_t>(id) | (static_cast<std::uintptr_t>(code) << 16),
		reinterpret_cast<std::intptr_t>(control));
}

bool Logged(char kind, void * window, unsigned message, std::uintptr_t wParam)
{
	for (W23dStage::Call const & call : W23dStage::Log) {
		if (call.Kind == kind && call.Window == window && call.Message == message && call.WParam == wParam) {
			return true;
		}
	}
	return false;
}

// The text the reply line (0x718) was given last (0x4B4) since the log was
// cleared.
std::string Reply()
{
	bool given = false;
	for (W23dStage::Call const & call : W23dStage::Log) {
		given = given || (call.Kind == 'S' && call.Window == W23dStage::Item(0x718) && call.Message == 0x4B4);
	}
	return given && !Replies.empty() ? Replies.back() : std::string("(none)");
}

std::vector<std::u16string> Lines()
{
	std::vector<std::u16string> lines;
	for (W20wChat::Box::Item const & item : Output.Items) {
		lines.push_back(item.Text);
	}
	return lines;
}

void Stack(std::vector<void *> const & dialogs)
{
	UI::DialogCount = static_cast<int>(dialogs.size());
	for (std::size_t i = 0; i < dialogs.size(); ++i) {
		UI::DialogStack[i] = UI::DialogStackEntry{dialogs[i], 0x11E};
	}
	UI::TopDialog = dialogs.empty() ? nullptr : dialogs.back();
}

void TestMessages()
{
	Check("an unknown message: 0", Send(0x1234) == 0);
	Check("WM_ERASEBKGND: 1", Send(0x14) == 1);
	Check("WM_PAINT: 1", Send(0xF) == 1);
	Check("WM_COMMAND, another id: 0", Command(0x3ED, 0, nullptr) == 0 && W23dStage::Log.empty());

	// The start message.
	ProbeMouse mouse;
	WWMouseClass * const lent = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	InitialValues::g_b76e24 = "bob";
	Check("start: 0", Send(0x497) == 0);
	Check("start: the box limited to 120 and emptied", Logged('S', W23dStage::Item(0x540), 0xC5, 0x78)
		&& Logged('S', W23dStage::Item(0x540), 0x4B2, 0));
	bool emptied = false;
	for (W23dStage::Call const & call : W23dStage::Log) {
		if (call.Window == W23dStage::Item(0x540) && call.Message == 0x4B2) {
			emptied = Wide(reinterpret_cast<WideChar const *>(call.LParam)).empty();
		}
	}
	Check("start: emptied with the empty text", emptied);
	Check("start: send disabled", Logged('E', W23dStage::Item(0x5C2), 0, 0));
	Check("start: the reply line names the pager", Reply() == "bob");
	Check("start: the mouse released", mouse.Releases == 1);
	WWMouseClass::Instance = nullptr;
	W23dStage::Log.clear();
	Check("start without a mouse: 0", Send(0x497) == 0 && Reply() == "bob");
	WWMouseClass::Instance = lent;

	// The chat output's selection.
	W23dStage::Log.clear();
	InitialValues::g_b76e24 = "cy";
	Check("selection: 0", Command(0x53F, 1, &Output) == 0);
	Check("selection: the pager named again", Reply() == "cy");
	W23dStage::Log.clear();
	Check("double click: nothing", Command(0x53F, 2, &Output) == 0 && Reply() == "(none)");

	// The line box.
	W23dStage::Log.clear();
	LineText = u"hi";
	Check("EN_CHANGE with a line: 0", Command(0x540, 0x300, W23dStage::Item(0x540)) == 0);
	Check("EN_CHANGE with a line: send enabled", Logged('E', W23dStage::Item(0x5C2), 0, 1));
	W23dStage::Log.clear();
	LineText = u"";
	Command(0x540, 0x300, W23dStage::Item(0x540));
	Check("EN_CHANGE without a line: send disabled", Logged('E', W23dStage::Item(0x5C2), 0, 0));
	W23dStage::Log.clear();
	LineText = u"hi\n";
	Check("0x400: 0", Command(0x540, 0x400, W23dStage::Item(0x540)) == 0);
	Check("0x400: only the text read", W23dStage::Calls('E').empty() && !Logged('S', W23dStage::Item(0x5C2), 0xF5, 0)
		&& Logged('S', W23dStage::Item(0x540), 0x0E, 0));
	W23dStage::Log.clear();
	Check("entered: 0", Command(0x540, 0x501, W23dStage::Item(0x540)) == 0);
	Check("entered with a line: send clicked", Logged('S', W23dStage::Item(0x5C2), 0xF5, 0));
	W23dStage::Log.clear();
	LineText = u"\r\n\n";
	Command(0x540, 0x501, W23dStage::Item(0x540));
	Check("entered, only breaks: not clicked", !Logged('S', W23dStage::Item(0x5C2), 0xF5, 0));
	W23dStage::Log.clear();
	Check("another notification: nothing", Command(0x540, 0x100, W23dStage::Item(0x540)) == 0 && W23dStage::Log.empty());
}

void TestSend(W21w::Chat & chat)
{
	Stack({&Dialog});
	Wstring const savedNick = InitialValues::g_b73e40;
	InitialValues::g_b73e40 = "me";

	W23dStage::Log.clear();
	Output.Items.clear();
	InitialValues::g_b76e24 = "bob";
	LineText = u"hello there\r\n";
	char button = 0;
	Check("send: 0", Command(0x5C2, 0, &button) == 0);
	Check("send: paged to the pager, the breaks cut", chat.Pages.size() == 1 && chat.Pages[0].first == "bob"
		&& chat.Pages[0].second == u"hello there");
	Check("send: shown as [me] line", Lines() == std::vector<std::u16string>{u"[me] hello there"});
	Check("send: in colour 0xF0F0", Output.Items.size() == 1 && Output.Items[0].Color == 0xF0F0);
	Check("send: the box emptied", Logged('S', W23dStage::Item(0x540), 0x4B2, 0));
	Check("send: the button disabled, the box repainted", Logged('E', &button, 0, 0)
		&& Logged('I', W23dStage::Item(0x540), 0, 0));

	W23dStage::Log.clear();
	Output.Items.clear();
	LineText = u"";
	Command(0x5C2, 0, &button);
	Check("send without a line: nothing paged or shown, the button disabled", chat.Pages.size() == 1
		&& Output.Items.empty() && Logged('E', &button, 0, 0) && Logged('I', W23dStage::Item(0x540), 0, 0));

	W23dStage::Log.clear();
	InitialValues::g_b76e24 = "";
	LineText = u"hello";
	Command(0x5C2, 0, &button);
	Check("send without a pager: nothing paged or shown", chat.Pages.size() == 1 && Output.Items.empty()
		&& Logged('E', &button, 0, 0));

	// A nick of no characters still shows its brackets.
	W23dStage::Log.clear();
	InitialValues::g_b73e40 = "";
	InitialValues::g_b76e24 = "bob";
	LineText = u"x";
	Command(0x5C2, 0, &button);
	Check("send with an empty nick", Lines() == std::vector<std::u16string>{u"[] x"} && chat.Pages.size() == 2);
	Output.Items.clear();
	// No nick at all: the buffer word null, which the C library shows.
	InitialValues::g_b73e40.ReleaseBuffer();
	Command(0x5C2, 0, &button);
	Check("send with no nick: (null)", Lines() == std::vector<std::u16string>{u"[(null)] x"} && chat.Pages.size() == 3);
	Output.Items.clear();

	if constexpr (Fixes::Enabled) {
		// The cut of a pager name longer than a user's name (FIX
		// PageReplyNameBound); the executable writes past it.
		InitialValues::g_b76e24 = "abcdefghijkl";
		LineText = u"y";
		Command(0x5C2, 0, &button);
		Check("fix: the long name cut to 9", chat.Pages.size() == 4 && chat.Pages[3].first == "abcdefghi");
		Output.Items.clear();
	}

	InitialValues::g_b73e40 = savedNick;
	Stack({});
}

void TestClose()
{
	Stack({&Dialog});
	UI::DialogResult = 0;
	Check("close: 0", Command(0x686, 0, W23dStage::Item(0x686)) == 0);
	Check("close: the dialog ended with 0x5C2", UI::DialogResult == 0x5C2);
	Stack({});
}

std::intptr_t Buddy(unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return WOL::Buddy_Page_Proc(&Dialog, message, wParam, lParam);
}

std::intptr_t Buddy_Command(int id, unsigned code, void * control)
{
	return Buddy(0x111, static_cast<std::uintptr_t>(id) | (static_cast<std::uintptr_t>(code) << 16),
		reinterpret_cast<std::intptr_t>(control));
}

void TestBuddyPage(W21w::Chat & chat)
{
	W23dStage::Log.clear();
	Check("buddy page: an unknown message 0", Buddy(0x1234) == 0);
	Check("buddy page: WM_ERASEBKGND 1", Buddy(0x14) == 1);
	Check("buddy page: WM_PAINT 1", Buddy(0xF) == 1);
	Check("buddy page: WM_DESTROY 0", Buddy(0x2) == 0);
	Check("buddy page: another command 0", Buddy_Command(0x53F, 1, &Output) == 0);

	// The start message: no mouse release.
	ProbeMouse mouse;
	WWMouseClass * const lent = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	InitialValues::g_b76e24 = "dee";
	W23dStage::Log.clear();
	Recipients.clear();
	Check("buddy page start: 0", Buddy(0x497) == 0);
	Check("buddy page start: the box limited to 120 and emptied", Logged('S', W23dStage::Item(0x540), 0xC5, 0x78)
		&& Logged('S', W23dStage::Item(0x540), 0x4B2, 0));
	Check("buddy page start: send disabled", Logged('E', W23dStage::Item(0x5C2), 0, 0));
	Check("buddy page start: the buddy named in 0x712", Recipients == std::vector<std::string>{"dee"});
	Check("buddy page start: no reply line, the mouse kept", Reply() == "(none)" && mouse.Releases == 0);
	WWMouseClass::Instance = lent;

	// The line box.
	W23dStage::Log.clear();
	LineText = u"hi";
	Check("buddy page EN_CHANGE: 0", Buddy_Command(0x540, 0x300, W23dStage::Item(0x540)) == 0);
	Check("buddy page EN_CHANGE with a line: send enabled", Logged('E', W23dStage::Item(0x5C2), 0, 1));
	W23dStage::Log.clear();
	LineText = u"";
	Buddy_Command(0x540, 0x300, W23dStage::Item(0x540));
	Check("buddy page EN_CHANGE without a line: send disabled", Logged('E', W23dStage::Item(0x5C2), 0, 0));
	W23dStage::Log.clear();
	LineText = u"hi\n";
	Check("buddy page 0x400: 0", Buddy_Command(0x540, 0x400, W23dStage::Item(0x540)) == 0);
	Check("buddy page 0x400: only the text read", W23dStage::Calls('E').empty()
		&& !Logged('S', W23dStage::Item(0x5C2), 0xF5, 0) && Logged('S', W23dStage::Item(0x540), 0x0E, 0));
	W23dStage::Log.clear();
	LineText = u"\r\n";
	Check("buddy page entered: 0", Buddy_Command(0x540, 0x501, W23dStage::Item(0x540)) == 0);
	Check("buddy page entered, only breaks: still clicked, the box not read", Logged('S', W23dStage::Item(0x5C2), 0xF5, 0)
		&& !Logged('S', W23dStage::Item(0x540), 0x0E, 0));
	W23dStage::Log.clear();
	Check("buddy page: another notification nothing", Buddy_Command(0x540, 0x100, W23dStage::Item(0x540)) == 0
		&& W23dStage::Log.empty());

	// Send: paged to the chosen buddy, nothing shown, the dialog ended.
	std::size_t const before = chat.Pages.size();
	Stack({&Dialog});
	UI::DialogResult = 0;
	W23dStage::Log.clear();
	Output.Items.clear();
	LineText = u"yo there\r\n";
	char button = 0;
	Check("buddy page send: 0", Buddy_Command(0x5C2, 0, &button) == 0);
	Check("buddy page send: paged to the buddy, the breaks cut", chat.Pages.size() == before + 1
		&& chat.Pages.back().first == "dee" && chat.Pages.back().second == u"yo there");
	Check("buddy page send: nothing shown", Output.Items.empty());
	Check("buddy page send: the box emptied and repainted", Logged('S', W23dStage::Item(0x540), 0x4B2, 0)
		&& Logged('I', W23dStage::Item(0x540), 0, 0));
	Check("buddy page send: the button left on", !Logged('E', &button, 0, 0));
	Check("buddy page send: the dialog ended with 0x5C2", UI::DialogResult == 0x5C2);

	Stack({&Dialog});
	UI::DialogResult = 0;
	W23dStage::Log.clear();
	LineText = u"";
	Buddy_Command(0x5C2, 0, &button);
	Check("buddy page send without a line: nothing paged, still ended", chat.Pages.size() == before + 1
		&& UI::DialogResult == 0x5C2 && Logged('I', W23dStage::Item(0x540), 0, 0));

	// No buddy chosen: an empty name paged (no check of the name).
	Stack({&Dialog});
	InitialValues::g_b76e24 = "";
	LineText = u"z";
	Buddy_Command(0x5C2, 0, &button);
	Check("buddy page send without a buddy: paged to no name", chat.Pages.size() == before + 2
		&& chat.Pages.back().first.empty() && chat.Pages.back().second == u"z");

	if constexpr (Fixes::Enabled) {
		Stack({&Dialog});
		InitialValues::g_b76e24 = "abcdefghijkl";
		LineText = u"w";
		Buddy_Command(0x5C2, 0, &button);
		Check("buddy page fix: the long name cut to 9", chat.Pages.size() == before + 3
			&& chat.Pages.back().first == "abcdefghi");
	}

	// Close: ended with 0x686.
	Stack({&Dialog});
	UI::DialogResult = 0;
	Check("buddy page close: 0", Buddy_Command(0x686, 0, W23dStage::Item(0x686)) == 0);
	Check("buddy page close: ended with 0x686", UI::DialogResult == 0x686);
	Stack({});
	Output.Items.clear();
}

} // namespace

int main()
{
	W23dStage::Install();
	W23dStage::Answer = &Answer;
	Platform::DialogItemHandler = &Item;
	W21w::Chat chat;
	{
		W20wChat::Scope boxes;
		W20wChat::Boxes() = {&Output};
		TestMessages();
		TestSend(chat);
		TestClose();
		TestBuddyPage(chat);
	}
	W23dStage::Remove();
	InitialValues::g_b76e24 = "";
	if (failures == 0) {
		std::printf("w25w_pagereply: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
