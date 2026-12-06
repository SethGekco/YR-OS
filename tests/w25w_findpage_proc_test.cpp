// The find page's procedure (WOL::Find_Page_Proc, the executable's
// 0x78D120, a dialog procedure in the ledger since wave 25b; wave 25a)
// on the stage of tests/w23d_stage.h (GetDlgItem 0x10000 + id): the name
// box (0x5C1) and the message box (0x540) answer their texts
// (WM_GETTEXTLENGTH, 0x4B5 narrow, 0x4B3 wide), the chat output (0x5B5)
// is a list box of tests/w20w_chatlist.h with the one-column font of
// tests/w15a_textspy.h, the chat object records each find and page with
// its record's bytes. Expected values by hand from the disassembly.
// VERIFIES 0x78D120
#include "w24u_b_standins.h"
#include "runtime/fixes.h"
#include "w15a_textspy.h"
#include "w20w_chatlist.h"
#include "w20w_strings.h"
#include "w21w_fakes.h"
#include "w23d_stage.h"

#include "game/initialvalues.h"
#include "platform/com.h"
#include "platform/time.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/timer.h"
#include "runtime/wstring.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/dialogshims.h"
#include "ui/ui.h"
#include "wol/setupprocs.h"
#include "wol/sinkusers.h"

#include <algorithm>
#include <cstddef>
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

void * Item(int id)
{
	return W23dStage::Item(id);
}

// The boxes' texts.
std::string NameText;
std::u16string MessageText;

std::intptr_t Box_Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (window == Item(0x5C1)) {
		if (message == 0x0E) { // WM_GETTEXTLENGTH
			return static_cast<std::intptr_t>(NameText.size());
		}
		if (message == 0x4B5 && wParam > 0) { // at most wParam - 1 bytes and the NUL
			std::size_t const n = std::min(NameText.size(), static_cast<std::size_t>(wParam) - 1);
			char * const out = reinterpret_cast<char *>(lParam);
			std::memcpy(out, NameText.data(), n);
			out[n] = 0;
			return static_cast<std::intptr_t>(n);
		}
	}
	if (window == Item(0x540)) {
		if (message == 0x0E) {
			return static_cast<std::intptr_t>(MessageText.size());
		}
		if (message == 0x4B3 && wParam > 0) {
			std::size_t const n = std::min(MessageText.size(), static_cast<std::size_t>(wParam) - 1);
			auto * const out = reinterpret_cast<char16_t *>(lParam);
			std::copy(MessageText.begin(), MessageText.begin() + static_cast<std::ptrdiff_t>(n), out);
			out[n] = 0;
			return static_cast<std::intptr_t>(n);
		}
	}
	return 0;
}

// A find or a page: the record's bytes and the message.
struct Asked
{
	std::vector<unsigned char> Bytes;
	std::string Name;
	std::u16string Message;
	bool Page;
};

bool Zeroed_But_Name(Asked const & asked)
{
	for (std::size_t i = 0; i < asked.Bytes.size(); ++i) {
		bool const inName = i >= offsetof(WOL::TUser, name) && i < offsetof(WOL::TUser, name) + sizeof(WOL::TUser::name);
		if (!inName && asked.Bytes[i] != 0) {
			return false;
		}
	}
	return true;
}

struct Chat : W21w::Chat
{
	std::vector<Asked> Requests;

	static Asked Of(WOL::TUser * user)
	{
		Asked asked;
		asked.Bytes.resize(sizeof(WOL::TUser));
		std::memcpy(asked.Bytes.data(), user, sizeof(WOL::TUser));
		asked.Name = std::string(reinterpret_cast<char const *>(asked.Bytes.data()) + offsetof(WOL::TUser, name));
		asked.Page = false;
		return asked;
	}
	long OPENYR_SYSTEM_CALL RequestFind(WOL::TUser * user) override
	{
		Requests.push_back(Of(user));
		return 0;
	}
	long OPENYR_SYSTEM_CALL RequestUnicodePage(WOL::TUser * user, WideChar * message) override
	{
		Asked asked = Of(user);
		asked.Message = reinterpret_cast<char16_t const *>(message);
		asked.Page = true;
		Requests.push_back(asked);
		return 0;
	}
};

W20wChat::Box Output; // the chat output 0x5B5

std::vector<std::u16string> Printed()
{
	std::vector<std::u16string> texts;
	for (auto const & item : Output.Items) {
		texts.push_back(item.Text);
	}
	return texts;
}

std::vector<int> Colors()
{
	std::vector<int> colors;
	for (auto const & item : Output.Items) {
		colors.push_back(item.Color);
	}
	return colors;
}

// The messages `message` sent to `window`, their lParam read as wide text
// (0x4B2) when `wide`, else narrow (0x4B4).
std::vector<std::string> Texts_Sent(void * window, unsigned message)
{
	std::vector<std::string> texts;
	for (W23dStage::Call const & call : W23dStage::Calls('S')) {
		if (call.Window == window && call.Message == message) {
			std::string text;
			if (message == 0x4B2) {
				for (auto const * c = reinterpret_cast<char16_t const *>(call.LParam); c != nullptr && *c != 0; ++c) {
					text.push_back(static_cast<char>(*c));
				}
			} else {
				text = call.LParam != 0 ? reinterpret_cast<char const *>(call.LParam) : "(null)";
			}
			texts.push_back(text);
		}
	}
	return texts;
}

int Sent(void * window, unsigned message)
{
	int count = 0;
	for (W23dStage::Call const & call : W23dStage::Calls('S')) {
		if (call.Window == window && call.Message == message) {
			++count;
		}
	}
	return count;
}

std::vector<std::uintptr_t> Enables(void * window)
{
	std::vector<std::uintptr_t> states;
	for (W23dStage::Call const & call : W23dStage::Calls('E')) {
		if (call.Window == window) {
			states.push_back(call.WParam);
		}
	}
	return states;
}

std::vector<void *> Focused;
std::vector<void *> Validated;
unsigned Now = 0;

void * Dialog()
{
	return W23dStage::Top();
}

std::intptr_t Proc(unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return WOL::Find_Page_Proc(Dialog(), message, wParam, lParam);
}

std::intptr_t Command(int id, int code = 0)
{
	return Proc(0x111, static_cast<std::uintptr_t>(id) | static_cast<std::uintptr_t>(code) << 16,
		reinterpret_cast<std::intptr_t>(Item(id)));
}

void Reset_Round()
{
	W23dStage::Log.clear();
	Output.Items.clear();
	W20wChat::Log().clear();
	Focused.clear();
	Platform_PostedMessages().clear();
}

void TestSetUp()
{
	// No page answered lately (the timer never started, no time left):
	// the name box limited to 9 and emptied, nothing more.
	Reset_Round();
	WOL::PagedTimer = CDTimerClass{-1, 0, 0};
	std::strcpy(WOL::LastPagerName, "pager");
	Check("0x497: answer 0", Proc(0x497, 0, 0) == 0);
	Check("0x497: limited to 9", Sent(Item(0x5C1), 0xC5) == 1 && W23dStage::Calls('S').size() >= 3);
	{
		std::vector<W23dStage::Call> const sends = W23dStage::Calls('S');
		bool limited = false;
		bool shown = false;
		for (W23dStage::Call const & call : sends) {
			limited = limited || (call.Window == Item(0x5C1) && call.Message == 0xC5 && call.WParam == 9);
			shown = shown || (call.Window == Item(0x5C1) && call.Message == 0x4D1 && call.WParam == 1);
		}
		Check("0x497: EM_LIMITTEXT 9, 0x4D1 1", limited && shown);
	}
	Check("0x497: emptied only", Texts_Sent(Item(0x5C1), 0x4B4) == std::vector<std::string>{""});
	Check("0x497: no focus", Focused.empty());

	// A stopped timer with time left (never started: TimeLeft as it is).
	Reset_Round();
	WOL::PagedTimer = CDTimerClass{-1, 7, 5};
	Now = 1000 << 4;
	Proc(0x497, 0, 0);
	Check("0x497 stopped with time: the pager's name", Texts_Sent(Item(0x5C1), 0x4B4) == std::vector<std::string>({"", "pager"}));
	Check("0x497 stopped with time: the message box focused", Focused == std::vector<void *>{Item(0x540)});
	Check("0x497: the timer restarted spent", WOL::PagedTimer.StartTime == 1000 && WOL::PagedTimer.TimeLeft == 0
		&& WOL::PagedTimer.Clock == 7);

	// Running: 300 ticks from 1,000; at 1,299 one tick left, at 1,300 none.
	Reset_Round();
	WOL::PagedTimer = CDTimerClass{1000, 0, 300};
	Now = 1299 << 4;
	Proc(0x497, 0, 0);
	Check("0x497 one tick left: the name", Texts_Sent(Item(0x5C1), 0x4B4) == std::vector<std::string>({"", "pager"})
		&& WOL::PagedTimer.StartTime == 1299 && WOL::PagedTimer.TimeLeft == 0);
	Reset_Round();
	WOL::PagedTimer = CDTimerClass{1000, 0, 300};
	Now = 1300 << 4;
	Proc(0x497, 0, 0);
	Check("0x497 spent: no name", Texts_Sent(Item(0x5C1), 0x4B4) == std::vector<std::string>{""}
		&& WOL::PagedTimer.StartTime == 1000 && WOL::PagedTimer.TimeLeft == 300);
	// Negative time left of a stopped timer: nothing.
	Reset_Round();
	WOL::PagedTimer = CDTimerClass{-1, 0, -4};
	Proc(0x497, 0, 0);
	Check("0x497 negative: no name", Texts_Sent(Item(0x5C1), 0x4B4) == std::vector<std::string>{""});
}

void TestSimple(Chat & chat)
{
	// WM_PAINT: 0, the window validated (StandardWndProc answers 0 for a
	// dialog without an owner-draw element).
	Reset_Round();
	Validated.clear();
	Check("paint: 0", Proc(0xF, 0, 0) == 0);
	Check("paint: validated", Validated == std::vector<void *>{Dialog()});
	// WM_ERASEBKGND answers 0 here (StandardWndProc answers 1 first).
	Check("erase: StandardWndProc's 1", Proc(0x14, 0, 0) == 1);
	// 0x4DA: BM_CLICK posted to the page button.
	Reset_Round();
	Check("0x4DA: 0", Proc(0x4DA, 0, 0) == 0);
	Check("0x4DA: BM_CLICK posted", Platform_PostedMessages().size() == 1
		&& Platform_PostedMessages()[0].Window == Item(0x5C2) && Platform_PostedMessages()[0].Id == 0xF5);
	// Other messages and commands: 0, nothing asked.
	Reset_Round();
	Check("other message: 0", Proc(0x4DC, 1, 2) == 0);
	Check("other command: 0", Command(0x5C4) == 0 && Command(0x606) == 0 && Command(0x541) == 0);
	Check("other: nothing", chat.Requests.empty() && W23dStage::Log.empty());
	// Cancel: the dialog closed with 2 (the stage's dialog destroyed).
	Reset_Round();
	void * const dialog = Dialog();
	Check("cancel: 0", Command(2) == 0);
	Check("cancel: closed", !W23dStage::Destroyed.empty() && W23dStage::Destroyed.back() == dialog);
}

void TestNameBox(Chat & chat)
{
	// The name box changed: the page button enabled while both boxes hold
	// text; the field is the name box, the find line emptied.
	Reset_Round();
	NameText = "bob";
	MessageText = u"hi";
	WOL::FindPageField = 0;
	Check("name box: 0", Command(0x5C1, 0x300) == 0);
	Check("name box: page enabled", Enables(Item(0x5C2)) == std::vector<std::uintptr_t>{1});
	Check("name box: field", WOL::FindPageField == 0x5C1);
	Check("name box: find line emptied", Texts_Sent(Item(0x5C8), 0x4B2) == std::vector<std::string>{""});
	Check("name box: nothing asked", chat.Requests.empty());
	Reset_Round();
	MessageText = u"";
	Command(0x5C1);
	Check("name box, no message: disabled", Enables(Item(0x5C2)) == std::vector<std::uintptr_t>{0});
	Reset_Round();
	NameText = "";
	MessageText = u"hi";
	Command(0x5C1);
	Check("name box, no name: disabled", Enables(Item(0x5C2)) == std::vector<std::uintptr_t>{0});
}

void TestMessageBox(Chat & chat)
{
	// The message box changed after the name box: the name found (a
	// zeroed record), the find line emptied, the field the message box.
	Reset_Round();
	chat.Requests.clear();
	NameText = "carol";
	MessageText = u"hey";
	WOL::FindPageField = 0x5C1;
	Check("message box: 0", Command(0x540, 0x400) == 0);
	Check("message box: page enabled", Enables(Item(0x5C2)) == std::vector<std::uintptr_t>{1});
	Check("message box: the name found", chat.Requests.size() == 1 && !chat.Requests[0].Page
		&& chat.Requests[0].Name == "carol" && Zeroed_But_Name(chat.Requests[0]));
	Check("message box: find line emptied", Texts_Sent(Item(0x5C8), 0x4B2) == std::vector<std::string>{""});
	Check("message box: field", WOL::FindPageField == 0x540);
	// Again (the field is the message box now): nothing found.
	Reset_Round();
	chat.Requests.clear();
	Command(0x540);
	Check("message box again: nothing found", chat.Requests.empty() && Sent(Item(0x5C8), 0x4B2) == 0
		&& WOL::FindPageField == 0x540);
	// An empty message: disabled.
	Reset_Round();
	MessageText = u"";
	Command(0x540);
	Check("message box, empty: disabled", Enables(Item(0x5C2)) == std::vector<std::uintptr_t>{0});
	// A name of 9 characters is whole; under the fixes a longer one is cut
	// to 9 (FIX WOLFindPageNameBound), in the executable it runs on past
	// the name (into the record's squad name; a name shorter than the
	// record is shown here).
	Reset_Round();
	chat.Requests.clear();
	NameText = "abcdefghijkl";
	MessageText = u"x";
	WOL::FindPageField = 0x5C1;
	Command(0x540);
	if constexpr (Fixes::Enabled) {
		Check("message box, long name: cut to 9", chat.Requests.size() == 1 && chat.Requests[0].Name == "abcdefghi"
			&& Zeroed_But_Name(chat.Requests[0]));
	} else {
		Check("message box, long name: whole", chat.Requests.size() == 1 && chat.Requests[0].Name == "abcdefghijkl");
	}
}

void TestPageButton(Chat & chat)
{
	SessionClass & session = SessionClass::Instance;
	// After the name box: the name found first (0x4B5 with 10: 9 kept),
	// then the line paged to the name (9 characters, Resize) and shown.
	Reset_Round();
	chat.Requests.clear();
	NameText = "dave";
	MessageText = u"hello";
	WOL::FindPageField = 0x5C1;
	session.MultiplayerObserver = 0;
	Check("page: 0", Command(0x5C2) == 0);
	Check("page: found then paged", chat.Requests.size() == 2 && !chat.Requests[0].Page
		&& chat.Requests[0].Name == "dave" && Zeroed_But_Name(chat.Requests[0]) && chat.Requests[1].Page
		&& chat.Requests[1].Name == "dave" && chat.Requests[1].Message == u"hello");
	if constexpr (Fixes::Enabled) {
		Check("page: the page's record zeroed (FIX WOLFindPageRecordUnset)", Zeroed_But_Name(chat.Requests[1]));
	}
	Check("page: field", WOL::FindPageField == 0x5C2);
	Check("page: message box emptied, page disabled, focused",
		Texts_Sent(Item(0x540), 0x4B2) == std::vector<std::string>{""}
			&& Enables(Item(0x5C2)) == std::vector<std::uintptr_t>{0} && Focused == std::vector<void *>{Item(0x540)});
	Check("page: find line emptied", Texts_Sent(Item(0x5C8), 0x4B2) == std::vector<std::string>{""});
	Check("page: shown", Printed() == std::vector<std::u16string>{u"[me] hello"}
		&& Colors() == std::vector<int>{0x40FFFF});

	// From the message box (field 0x540): only the page; a long name is cut
	// to 9.
	Reset_Round();
	chat.Requests.clear();
	NameText = "abcdefghijkl";
	MessageText = u"yo";
	WOL::FindPageField = 0x540;
	Command(0x5C2);
	Check("page, long name: 9 kept", chat.Requests.size() == 1 && chat.Requests[0].Page
		&& chat.Requests[0].Name == "abcdefghi" && chat.Requests[0].Message == u"yo");
	Check("page from the message box: find line kept", Sent(Item(0x5C8), 0x4B2) == 0);

	// No name: TXT_NAME_ERROR; no message: TXT_ENTER_MESSAGE; nothing paged.
	Reset_Round();
	chat.Requests.clear();
	NameText = "";
	MessageText = u"yo";
	Command(0x5C2);
	Check("page, no name: refused", chat.Requests.empty()
		&& Printed() == std::vector<std::u16string>{u"MISSING:'TXT_NAME_ERROR'"} && Colors() == std::vector<int>{-1});
	Reset_Round();
	NameText = "eve";
	MessageText = u"";
	Command(0x5C2);
	Check("page, no message: refused", chat.Requests.empty()
		&& Printed() == std::vector<std::u16string>{u"MISSING:'TXT_ENTER_MESSAGE'"});
	Reset_Round();
	NameText = "";
	Command(0x5C2);
	Check("page, neither: the name first", Printed() == std::vector<std::u16string>{u"MISSING:'TXT_NAME_ERROR'"});

	// An observer pages no player of the game (the name, case ignored, of
	// a node); another name goes.
	NodeNameType first{};
	NodeNameType second{};
	std::u16string const firstName = u"Frank";
	std::u16string const secondName = u"Grace";
	std::copy(firstName.begin(), firstName.end(), reinterpret_cast<char16_t *>(first.Name));
	std::copy(secondName.begin(), secondName.end(), reinterpret_cast<char16_t *>(second.Name));
	NodeNameType::Array.AddItem(&first);
	NodeNameType::Array.AddItem(&second);
	session.MultiplayerObserver = 1;
	Reset_Round();
	chat.Requests.clear();
	NameText = "grace";
	MessageText = u"psst";
	Command(0x5C2);
	Check("page, observer to a player: refused", chat.Requests.empty()
		&& Printed() == std::vector<std::u16string>{u"MISSING:'TXT_OBSERVER_CANT_PAGE'"});
	Reset_Round();
	NameText = "heidi";
	Command(0x5C2);
	Check("page, observer to another: paged", chat.Requests.size() == 1 && chat.Requests[0].Name == "heidi");
	session.MultiplayerObserver = 0;
	Reset_Round();
	chat.Requests.clear();
	NameText = "grace";
	Command(0x5C2);
	Check("page, not an observer: paged", chat.Requests.size() == 1 && chat.Requests[0].Name == "grace");
	NodeNameType::Array.Clear();
}

void TestFindButton(Chat & chat)
{
	// The name box's name (0x4B5 with 0x3C, the tenth byte cleared) found.
	Reset_Round();
	chat.Requests.clear();
	NameText = "ivan";
	Check("find: 0", Command(0x5C3) == 0);
	Check("find: found", chat.Requests.size() == 1 && !chat.Requests[0].Page && chat.Requests[0].Name == "ivan");
	if constexpr (Fixes::Enabled) {
		Check("find: record zeroed (FIX WOLFindPageRecordUnset)", Zeroed_But_Name(chat.Requests[0]));
	}
	bool asked = false;
	for (W23dStage::Call const & call : W23dStage::Calls('S')) {
		asked = asked || (call.Window == Item(0x5C1) && call.Message == 0x4B5 && call.WParam == 0x3C);
	}
	Check("find: asked with 0x3C", asked);
	Reset_Round();
	chat.Requests.clear();
	NameText = "abcdefghijklmno";
	Command(0x5C3);
	Check("find, long: 9 kept", chat.Requests.size() == 1 && chat.Requests[0].Name == "abcdefghi");
	Reset_Round();
	chat.Requests.clear();
	NameText = "";
	Command(0x5C3);
	Check("find, none: TXT_NAME_ERROR", chat.Requests.empty()
		&& Printed() == std::vector<std::u16string>{u"MISSING:'TXT_NAME_ERROR'"});
}

void TestSquadPage(Chat & chat)
{
	// No squad: TXT_NOSQUAD, the message box untouched.
	Reset_Round();
	chat.Requests.clear();
	WOL::PlayerSquadID = 0;
	MessageText = u"all";
	Check("squad: 0", Command(0x607) == 0);
	Check("squad, none: refused", chat.Requests.empty() && Printed() == std::vector<std::u16string>{u"MISSING:'TXT_NOSQUAD'"}
		&& Sent(Item(0x540), 0x4B2) == 0);
	// A squad: the line paged to "0", the box emptied and focused.
	Reset_Round();
	WOL::PlayerSquadID = 12;
	Command(0x607);
	Check("squad: paged to 0", chat.Requests.size() == 1 && chat.Requests[0].Page && chat.Requests[0].Name == "0"
		&& chat.Requests[0].Message == u"all");
	if constexpr (Fixes::Enabled) {
		Check("squad: record zeroed (FIX WOLFindPageRecordUnset)", Zeroed_But_Name(chat.Requests[0]));
	}
	Check("squad: box emptied, focused", Texts_Sent(Item(0x540), 0x4B2) == std::vector<std::string>{""}
		&& Focused == std::vector<void *>{Item(0x540)} && Printed().empty());
	// No message: TXT_ENTER_MESSAGE.
	Reset_Round();
	chat.Requests.clear();
	MessageText = u"";
	Command(0x607);
	Check("squad, no message: refused", chat.Requests.empty()
		&& Printed() == std::vector<std::u16string>{u"MISSING:'TXT_ENTER_MESSAGE'"});
	WOL::PlayerSquadID = 0;
}

void TestFocusMove(Chat & chat)
{
	// The focus moved on from the name box: the name found, the find line
	// emptied, the field the message box.
	Reset_Round();
	chat.Requests.clear();
	NameText = "judy";
	WOL::FindPageField = 0x5C1;
	Check("0x4DB: 0", Proc(0x4DB, 1, reinterpret_cast<std::intptr_t>(Item(0x5C1))) == 0);
	Check("0x4DB: the focus moved back", Focused == std::vector<void *>{Item(0x5C3)});
	Check("0x4DB: found", chat.Requests.size() == 1 && chat.Requests[0].Name == "judy" && Zeroed_But_Name(chat.Requests[0]));
	Check("0x4DB: find line emptied, field", Texts_Sent(Item(0x5C8), 0x4B2) == std::vector<std::string>{""}
		&& WOL::FindPageField == 0x540);
	// From another control: nothing.
	Reset_Round();
	chat.Requests.clear();
	WOL::FindPageField = 0x5C2;
	Proc(0x4DB, 0, reinterpret_cast<std::intptr_t>(Item(0x540)));
	Check("0x4DB elsewhere: the focus moved on, nothing more", Focused == std::vector<void *>{Item(0x5C2)}
		&& chat.Requests.empty() && WOL::FindPageField == 0x5C2 && Sent(Item(0x5C8), 0x4B2) == 0);
	// The only control in the tab order (the next is itself): no focus set.
	Reset_Round();
	Proc(0x4DB, 0, reinterpret_cast<std::intptr_t>(Item(0x5C3)));
	Check("0x4DB alone: no focus", Focused.empty() && chat.Requests.empty());
}

void TestNoChat()
{
	// Without a chat object: no finds, pages or refusals; the boxes still
	// handled.
	Reset_Round();
	NameText = "kim";
	MessageText = u"m";
	WOL::FindPageField = 0x5C1;
	Command(0x540);
	Check("no chat, message box: line emptied, field", Texts_Sent(Item(0x5C8), 0x4B2) == std::vector<std::string>{""}
		&& WOL::FindPageField == 0x540);
	Reset_Round();
	WOL::FindPageField = 0x5C1;
	Command(0x5C2);
	Check("no chat, page: the box emptied, nothing shown", Texts_Sent(Item(0x540), 0x4B2) == std::vector<std::string>{""}
		&& Texts_Sent(Item(0x5C8), 0x4B2) == std::vector<std::string>{""} && Printed().empty()
		&& WOL::FindPageField == 0x5C2);
	Reset_Round();
	Command(0x5C3);
	Command(0x607);
	Check("no chat, find and squad: nothing", W23dStage::Log.empty() && Printed().empty());
	Reset_Round();
	WOL::FindPageField = 0x5C1;
	Proc(0x4DB, 0, reinterpret_cast<std::intptr_t>(Item(0x5C1)));
	Check("no chat, 0x4DB: line emptied, field", Texts_Sent(Item(0x5C8), 0x4B2) == std::vector<std::string>{""}
		&& WOL::FindPageField == 0x540);
}

} // namespace

int main()
{
	W20wStrings::Scope strings({{"TXT_UNUSED", u"-"}});
	W15aText::Font font;
	W23dStage::Install();
	{
		W20wChat::Scope boxes;
		W20wChat::Boxes() = {&Output};
		Output.Rect = LTRBStruct{0, 0, 400, 100};
		W23dStage::Answer = &Box_Answer;
		Platform::DialogItemHandler = [](void *, int id) -> void * {
			return id == 0x5B5 ? static_cast<void *>(&Output) : W23dStage::Item(id);
		};
		Platform::FocusHandler = [](void * window) -> void * {
			Focused.push_back(window);
			return nullptr;
		};
		Platform::ValidateRectHandler = [](void * window, void const *) {
			Validated.push_back(window);
			return 1;
		};
		// The tab order: back from the name box to the find button, on from
		// the message box to the page button; the find button alone.
		Platform::NextDialogTabItemHandler = [](void *, void * control, int previous) -> void * {
			if (control == W23dStage::Item(0x5C3)) {
				return control;
			}
			return previous != 0 ? W23dStage::Item(0x5C3) : W23dStage::Item(0x5C2);
		};
		Platform::ClientRectHandler = [](void *, LTRBStruct * rect) {
			*rect = LTRBStruct{0, 0, 0, 0};
			return 1;
		};
		TimeGetTimeHandler = [] { return Now; };
		InitialValues::g_b73e40 = Wstring("me");
		UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xCF)), &WOL::Find_Page_Proc, 0);
		TestSetUp();
		{
			Chat chat;
			TestSimple(chat);
			UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xCF)), &WOL::Find_Page_Proc, 0);
			TestNameBox(chat);
			TestMessageBox(chat);
			TestPageButton(chat);
			TestFindButton(chat);
			TestSquadPage(chat);
			TestFocusMove(chat);
		}
		TestNoChat();
		TimeGetTimeHandler = nullptr;
		Platform::ClientRectHandler = nullptr;
		Platform::ValidateRectHandler = nullptr;
		Platform::NextDialogTabItemHandler = nullptr;
		InitialValues::g_b73e40 = Wstring();
		WOL::FindPageField = 0;
		WOL::PagedTimer = CDTimerClass{};
	}
	W23dStage::Remove();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w25w_findpage_proc_test: all passed\n");
	return 0;
}
