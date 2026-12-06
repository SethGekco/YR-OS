// The information screen's procedure (WOL::Information_Proc, 0x799080;
// outside the ledger, so no VERIFIES; wave 24w, fork F), called on a
// w23d stage dialog, in a directory of its own with a wolinfoMD.ini
// (personas trin, a profile trin). WM_INITDIALOG keeps the control,
// WM_ERASEBKGND 1. The start (0x497): the nick combo limited to 9, the
// default row first (data -1, selected), the chat object's nicks 2 and 5
// after with their slots; nothing selected with a slot: 0x6EB, 0x687 and
// 0x6FF disabled; the auto-login box checked (the persona is the nick).
// The nick chosen (0x628, CBN_SELCHANGE): the nick of the slot taken, the
// box hidden and shown again, enabled and checked, 0x6EB and 0x687
// enabled; another notification nothing; no selection: the nick emptied,
// all three disabled. Back (0x686) and the buddy list (0x687, 5 and back
// to 6) end the control with their ids. The side, colour, locale, server
// and match-by-resolution choices saved in the nick's profile. The
// auto-login box: checked, the nick the persona; unchecked, the persona
// emptied when it is the nick lower-cased. The nick deleted (0x6EB): the
// slot emptied (SetNick "", "", 1), the row deleted, nothing selected,
// both personas emptied; then 0x6EB disabled, the first row selected and
// the box disabled and unchecked. 0x4ED: the dialog hidden. Expected
// values by hand from the disassembly (/tmp/w24w_F_799080.s).
#include "w24u_b_standins.h"
#include "w19n_fakechat.h"
#include "w20w_strings.h"
#include "w23d_stage.h"

#include "file/rawfileclass.h"
#include "game/initialvalues.h"
#include "runtime/refcountptr.h"
#include "runtime/wstring.h"
#include "session/playerprofile.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/ui.h"
#include "wol/dialogcontrols.h"
#include "wol/flowlogin.h"
#include "wol/wolscreens.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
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

void Write_Profiles()
{
	char const text[] = "[DefaultPersona]\r\nAutoLogin=trin\r\nLastValid=trin\r\n\r\n"
						"[trin]\r\nServer=old\r\nLocale=2\r\nCountry=1\r\nColor=3\r\nMatchByRes=yes\r\n";
	RawFileClass file("wolinfoMD.ini");
	file.Open(FileAccessMode::Write);
	file.WriteBytes(text, static_cast<int>(sizeof(text) - 1));
	file.Close();
}

struct NickChat : W19nFakeChat
{
	struct Set
	{
		int Slot;
		std::string Nick;
		std::string Password;
		int Mangle;
	};
	std::vector<Set> Sets;
	std::vector<int> Asked;
	char Neo[4] = "neo";
	char Trin[5] = "trin";
	char Empty[1] = "";
	long OPENYR_SYSTEM_CALL GetNick(int num, char ** nick, char ** pass) override
	{
		Asked.push_back(num);
		if (num == 2) {
			*nick = Neo;
			*pass = Empty;
			return 0;
		}
		if (num == 5) {
			*nick = Trin;
			*pass = Empty;
			return 0;
		}
		if (num == 7) {
			*nick = Empty; // an empty slot
			return 0;
		}
		return NotImplemented;
	}
	long OPENYR_SYSTEM_CALL SetNick(int num, char * nick, char * pass, int mangle) override
	{
		Sets.push_back(Set{num, nick, pass, mangle});
		return 0;
	}
	long OPENYR_SYSTEM_CALL GetLocaleCount(int * count) override
	{
		*count = 0;
		return 0;
	}
};

std::intptr_t Quiet_Proc(void *, unsigned, std::uintptr_t, std::intptr_t)
{
	return 0;
}

void Init(void * dialog, OwnerDraw::DialogControl & control)
{
	unsigned char block[4 + sizeof(void *)] = {};
	OwnerDraw::DialogControl * const pointer = &control;
	std::memcpy(block + 4, &pointer, sizeof pointer);
	WOL::Information_Proc(dialog, 0x110, 0, reinterpret_cast<std::intptr_t>(block));
}

void * Dialog = nullptr;

std::intptr_t Command(int id, int code = 0)
{
	return WOL::Information_Proc(Dialog, 0x111,
		static_cast<std::uintptr_t>(id) | (static_cast<std::uintptr_t>(code) << 16),
		reinterpret_cast<std::intptr_t>(W23dStage::Item(id)));
}

// The stage's answers: the combo rows added, the selection and the item
// data asked, a check box's state, a combo row's or a window's text.
std::vector<std::u16string> Rows;
std::intptr_t Selected = 0;
std::intptr_t SelectedData = -1;
std::intptr_t Checked = 0;
std::u16string RowText;
std::string WindowText;

std::intptr_t On_Send(void * window, unsigned message, std::uintptr_t, std::intptr_t lParam)
{
	if (window == W23dStage::Item(0x628) && message == 0x4C2) {
		Rows.emplace_back(reinterpret_cast<char16_t const *>(lParam));
		return static_cast<std::intptr_t>(Rows.size() - 1);
	}
	switch (message) {
	case 0x147: // CB_GETCURSEL
		return Selected;
	case 0x150: // CB_GETITEMDATA
		return SelectedData;
	case 0xF0: // BM_GETCHECK
		return Checked;
	case 0x149: // CB_GETLBTEXTLEN
		return static_cast<std::intptr_t>(RowText.size());
	case 0x4C3: // the wide row text
		std::memcpy(reinterpret_cast<char16_t *>(lParam), RowText.c_str(), (RowText.size() + 1) * sizeof(char16_t));
		return static_cast<std::intptr_t>(RowText.size());
	case 0x0E: // WM_GETTEXTLENGTH
		return static_cast<std::intptr_t>(WindowText.size());
	case 0x4B5: // the narrow text
		std::memcpy(reinterpret_cast<char *>(lParam), WindowText.c_str(), WindowText.size() + 1);
		return static_cast<std::intptr_t>(WindowText.size());
	default:
		return 0;
	}
}

// The calls of `kind` on control `id` (or the dialog, for 0).
std::vector<W23dStage::Call> On(char kind, int id)
{
	void * const window = id == 0 ? Dialog : W23dStage::Item(id);
	std::vector<W23dStage::Call> found;
	for (W23dStage::Call const & call : W23dStage::Log) {
		if (call.Kind == kind && call.Window == window) {
			found.push_back(call);
		}
	}
	return found;
}

std::vector<std::uintptr_t> Enables(int id)
{
	std::vector<std::uintptr_t> values;
	for (W23dStage::Call const & call : On('E', id)) {
		values.push_back(call.WParam);
	}
	return values;
}

bool Sent(int id, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	for (W23dStage::Call const & call : On('S', id)) {
		if (call.Message == message && call.WParam == wParam && call.LParam == lParam) {
			return true;
		}
	}
	return false;
}

std::vector<std::uintptr_t> Checks(int id)
{
	std::vector<std::uintptr_t> values;
	for (W23dStage::Call const & call : On('S', id)) {
		if (call.Message == 0xF1) { // BM_SETCHECK
			values.push_back(call.WParam);
		}
	}
	return values;
}

struct Saved
{
	std::string Server;
	int Locale;
	int Country;
	int Color;
	bool MatchByRes;
};

// The profile `name` as wolinfoMD.ini has it now.
Saved Profile(char const * name)
{
	RefCountPtr holder;
	PlayerProfile::Load(holder, Wstring(name));
	auto const & loaded = *static_cast<PlayerProfile *>(holder.Pointer);
	char const * const server = const_cast<PlayerProfile &>(loaded).Server.PeekBuffer();
	return Saved{server != nullptr ? server : "", loaded.Locale, loaded.Country, loaded.Color, loaded.MatchByRes};
}

void TestStart(NickChat & chat)
{
	W23dStage::Log.clear();
	Rows.clear();
	Selected = 0;
	SelectedData = -1;
	InitialValues::g_b73e40 = Wstring("trin");
	Check("start: 0", WOL::Information_Proc(Dialog, 0x497, 0, 0) == 0);
	Check("start: limited to 9", Sent(0x628, 0x141, 9, 0));
	Check("start: the default row, then the nicks of slots 2 and 5",
		Rows == std::vector<std::u16string>({u"<new>", u"neo", u"trin"}));
	Check("start: slots 1 to 32 asked", chat.Asked.size() == 32 && chat.Asked.front() == 1 && chat.Asked.back() == 32);
	Check("start: the rows' data", Sent(0x628, 0x151, 0, -1) && Sent(0x628, 0x151, 1, 2) && Sent(0x628, 0x151, 2, 5));
	Check("start: the default row selected", Sent(0x628, 0x14E, 0, 0));
	Check("start: no slot: the buttons disabled", Enables(0x6EB) == std::vector<std::uintptr_t>{0}
		&& Enables(0x687) == std::vector<std::uintptr_t>{0} && Enables(0x6FF) == std::vector<std::uintptr_t>{0});
	Check("start: the auto-login box checked", Checks(0x6FF) == std::vector<std::uintptr_t>{1});
	chat.Asked.clear();
}

void TestNickChosen(NickChat & chat)
{
	W23dStage::Log.clear();
	InitialValues::g_b73e40 = Wstring("neo");
	Selected = 2;
	SelectedData = 5;
	Check("chosen: 0", Command(0x628, 1) == 0);
	Check("chosen: slot 5 asked", chat.Asked == std::vector<int>{5});
	Check("chosen: the nick", InitialValues::g_b73e40 == Wstring("trin"));
	std::vector<W23dStage::Call> const shows = On('W', 0x6FF);
	Check("chosen: the box hidden, then shown", shows.size() == 2 && shows[0].WParam == 0 && shows[1].WParam == 5);
	Check("chosen: the box redrawn", Sent(0x6FF, 0x49D, 0, 1) && Sent(0x6FF, 0x49D, 0, 0) && On('I', 0x6FF).size() == 1);
	Check("chosen: the box enabled and checked", Enables(0x6FF) == std::vector<std::uintptr_t>{1}
		&& Checks(0x6FF) == std::vector<std::uintptr_t>{1});
	Check("chosen: delete and buddies enabled", Enables(0x6EB) == std::vector<std::uintptr_t>{1}
		&& Enables(0x687) == std::vector<std::uintptr_t>{1});

	W23dStage::Log.clear();
	chat.Asked.clear();
	Check("chosen: another notification 0", Command(0x628, 0) == 0);
	Check("chosen: another notification: nothing", chat.Asked.empty() && On('S', 0x628).empty()
		&& InitialValues::g_b73e40 == Wstring("trin"));

	Selected = -1;
	Check("chosen: none 0", Command(0x628, 1) == 0);
	Check("chosen: none: no slot asked, the nick emptied", chat.Asked.empty()
		&& InitialValues::g_b73e40.Length() == 0);
	Check("chosen: none: all disabled, not checked", Enables(0x6FF) == std::vector<std::uintptr_t>{0}
		&& Enables(0x6EB) == std::vector<std::uintptr_t>{0} && Enables(0x687) == std::vector<std::uintptr_t>{0}
		&& Checks(0x6FF) == std::vector<std::uintptr_t>{0});

	// Slot 7's nick is empty: kept, but delete and buddies disabled.
	W23dStage::Log.clear();
	Selected = 3;
	SelectedData = 7;
	Command(0x628, 1);
	Check("chosen: an empty nick: the box enabled, the buttons not", Enables(0x6FF) == std::vector<std::uintptr_t>{1}
		&& Enables(0x6EB) == std::vector<std::uintptr_t>{0} && InitialValues::g_b73e40 == Wstring(""));
	chat.Asked.clear();
}

void TestScreens()
{
	SessionClass & session = SessionClass::Instance;
	{
		SimpleWonlineDialogControl control;
		Init(Dialog, control);
		session.unknown_0C = 6;
		Check("back: 0", Command(0x686) == 0);
		Check("back: the menu, ended with 0x686", session.unknown_0C == 0 && control.IsDone()
			&& control.GetResult() == 0x686);
	}
	{
		SimpleWonlineDialogControl control;
		Init(Dialog, control);
		session.unknown_10 = 0;
		Check("buddies: 0", Command(0x687, 3) == 0);
		Check("buddies: the buddy list, back to 6, ended with 0x687", session.unknown_0C == 5
			&& session.unknown_10 == 6 && control.IsDone() && control.GetResult() == 0x687);
	}
	session.unknown_0C = 0;
	session.unknown_10 = 0;
}

void TestChoices()
{
	InitialValues::g_b73e40 = Wstring("trin");
	Selected = 1;
	SelectedData = 4;
	Command(0x6A1, 0);
	Check("side: another notification, not saved", Profile("trin").Country == 1);
	Command(0x6A1, 1);
	Check("side: saved", Profile("trin").Country == 4);
	SelectedData = 6;
	Command(0x6A2, 1);
	Check("colour: saved", Profile("trin").Color == 6);
	SelectedData = 7;
	Command(0x62A, 1);
	Check("locale: saved", Profile("trin").Locale == 7);
	Selected = -1;
	Command(0x6A1, 1);
	Command(0x6A2, 1);
	Command(0x62A, 1);
	Saved const none = Profile("trin");
	Check("no selection: side and colour -2, locale 0 not taken", none.Country == -2 && none.Color == -2
		&& none.Locale == 7);
	WindowText = "east";
	Command(0x629, 1);
	Check("server: saved", Profile("trin").Server == "east");
	Checked = 0;
	Command(0x773, 0);
	Check("match by resolution: saved off", !Profile("trin").MatchByRes);
	Checked = 1;
	Command(0x773, 0);
	Check("match by resolution: saved on", Profile("trin").MatchByRes);
}

void TestAutoLogin()
{
	InitialValues::g_b73e40 = Wstring("neo");
	Checked = 1;
	Check("auto-login checked: 0", Command(0x6FF) == 0);
	Check("auto-login checked: the nick", WOL::Auto_Login_Persona() == Wstring("neo"));
	Checked = 0;
	InitialValues::g_b73e40 = Wstring("trin");
	Command(0x6FF);
	Check("auto-login unchecked, another nick: kept", WOL::Auto_Login_Persona() == Wstring("neo"));
	InitialValues::g_b73e40 = Wstring("NEO");
	Command(0x6FF);
	Check("auto-login unchecked, the nick: emptied", WOL::Auto_Login_Persona().Length() == 0);
	InitialValues::g_b73e40 = Wstring("trin");
	Checked = 1;
	Command(0x6FF);
	Check("auto-login: trin again", WOL::Auto_Login_Persona() == Wstring("trin"));
}

void TestDelete(NickChat & chat)
{
	W23dStage::Log.clear();
	Selected = 2;
	SelectedData = 5;
	RowText = u"TRIN";
	Check("delete: 0", Command(0x6EB) == 0);
	Check("delete: slot 5 emptied", chat.Sets.size() == 1 && chat.Sets[0].Slot == 5 && chat.Sets[0].Nick.empty()
		&& chat.Sets[0].Password.empty() && chat.Sets[0].Mangle == 1);
	Check("delete: the row deleted, nothing selected, then the first", Sent(0x628, 0x144, 2, 0)
		&& Sent(0x628, 0x14E, static_cast<std::uintptr_t>(-1), 0) && Sent(0x628, 0x14E, 0, 0));
	Check("delete: the personas emptied", WOL::Auto_Login_Persona().Length() == 0
		&& WOL::Last_Valid_Persona().Length() == 0);
	Check("delete: the button disabled", Enables(0x6EB) == std::vector<std::uintptr_t>{0});
	Check("delete: the box disabled and unchecked", Enables(0x6FF) == std::vector<std::uintptr_t>{0}
		&& Checks(0x6FF) == std::vector<std::uintptr_t>{0} && On('I', 0x6FF).size() == 1);

	W23dStage::Log.clear();
	SelectedData = -1;
	Command(0x6EB);
	Check("delete: no slot: none emptied, no row deleted", chat.Sets.size() == 1 && !Sent(0x628, 0x144, 2, 0)
		&& Sent(0x628, 0x14E, static_cast<std::uintptr_t>(-1), 0));
	W23dStage::Log.clear();
	Selected = -1;
	Command(0x6EB);
	Check("delete: nothing selected: only the clean-up", chat.Sets.size() == 1
		&& !Sent(0x628, 0x14E, static_cast<std::uintptr_t>(-1), 0) && Sent(0x628, 0x14E, 0, 0)
		&& Enables(0x6EB) == std::vector<std::uintptr_t>{0});
}

} // namespace

int main()
{
	mkdir("w24w_informationproc.d", 0755);
	if (chdir("w24w_informationproc.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}
	Write_Profiles();
	W20wStrings::Scope strings({{"GUI:Default", u"<new>"}});
	W23dStage::Install();
	W23dStage::Answer = &On_Send;
	NickChat chat;
	WOL::IChat * const savedChat = WOL::Chat;
	WOL::Chat = &chat;

	Dialog = UI::BeginDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0x114)), &Quiet_Proc, 0);
	SimpleWonlineDialogControl control;
	Init(Dialog, control);
	Check("init: the control kept", Platform::Get_Window_Long(Dialog, 8) == reinterpret_cast<std::intptr_t>(&control));
	Check("WM_ERASEBKGND 1", WOL::Information_Proc(Dialog, 0x14, 0, 0) == 1);
	Check("another message 0", WOL::Information_Proc(Dialog, 0x200, 0, 0) == 0);

	TestStart(chat);
	TestNickChosen(chat);
	TestScreens();
	TestChoices();
	TestAutoLogin();
	TestDelete(chat);

	W23dStage::Log.clear();
	Check("0x4ED 0", WOL::Information_Proc(Dialog, 0x4ED, 0, 0) == 0);
	Check("0x4ED: the dialog hidden", On('W', 0).size() == 1 && On('W', 0)[0].WParam == 0);

	Platform::Set_Window_Long(Dialog, 8, 0);
	UI::CloseDialog(Dialog, 0);
	WOL::Chat = savedChat;
	InitialValues::g_b73e40 = Wstring("");
	W23dStage::Remove();
	if (chdir("..") != 0) {
		std::printf("FAIL leaving the directory\n");
		++failures;
	}
	if (failures == 0) {
		std::printf("w24w_informationproc: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
