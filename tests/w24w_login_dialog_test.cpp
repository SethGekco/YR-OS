// The log-in dialog's procedure (wave 24w, fork L1): the executable's
// 0x799EA0, outside the ledger (no VERIFIES line), expected values by hand
// from the disassembly. WM_INITDIALOG keeps the control, WM_ERASEBKGND and
// WM_PAINT answer 1. 0x497: the stored nicks of slots 1 to 31 listed (slot
// 32 not, though its nick is found), the nick's stored password taken and
// both shown, the save box checked when it was stored, log in enabled for
// an eight-letter password. The nick's typed change (CBN_EDITCHANGE in
// 0x10F; EN_CHANGE only in 0x11D) and chosen row (CBN_SELCHANGE), the
// password's EN_CHANGE, the save box, forget, log in and cancel, the new
// nick button (New_Nick, its update check aborted), return (BM_CLICK
// posted), tab (the dialog's child passes the focus on), 0x4ED (hidden),
// and in 0x11D the
// server, locale (state 3), side (-2 for none) and colour going to
// HeldProfile. The 0x497 set-up with bit 1 of the online options set (the
// side, colour, locale and server combo boxes) is not exercised.
#include "w24u_b_standins.h"
#include "drawing/drawing.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "platform/postmessage.h"
#include "platform/registry.h"
#include "platform/windowtree.h"
#include "runtime/refcountptr.h"
#include "runtime/wstring.h"
#include "session/playerprofile.h"
#include "session/wol.h"
#include "ui/dialogshims.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"
#include "ui/simpledialogcontrol.h"
#include "ui/ui.h"
#include "w21w_fakes.h"
#include "w23d_stage.h"
#include "wol/channellist.h"
#include "wol/flowlogin.h"
#include "wol/login.h"
#include "wol/matchrequest.h"

#include <cstdio>
#include <cstring>
#include <map>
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

char Alpha[] = "Alpha";
char AlphaPassword[] = "pw111111";
char Bravo[] = "Bravo";
char BravoPassword[] = "pw22222";
char Zed[] = "Zed";
char ZedPassword[] = "zz";

struct Chat : W21w::Chat
{
	std::vector<std::string> SetNicks;
	int ServerLists = 0;
	long OPENYR_SYSTEM_CALL RequestServerList(unsigned long, unsigned long, char *, char *, int) override
	{
		++ServerLists;
		return 0;
	}
	long OPENYR_SYSTEM_CALL GetNick(int slot, char ** nick, char ** password) override
	{
		switch (slot) {
		case 2: *nick = Alpha; *password = AlphaPassword; return 0;
		case 5: *nick = Bravo; *password = BravoPassword; return 0;
		case 32: *nick = Zed; *password = ZedPassword; return 0;
		default: return 1;
		}
	}
	long OPENYR_SYSTEM_CALL SetNick(int slot, char * nick, char * password, int mangle) override
	{
		SetNicks.push_back(std::to_string(slot) + "/" + nick + "/" + password + "/" + std::to_string(mangle));
		return 0;
	}
};

// The controls' texts (WM_GETTEXTLENGTH and 0x4B5), the combo box's rows
// (CB_GETLBTEXTLEN and 0x4BD), its chosen row and the item data.
std::map<int, std::string> Texts;
std::vector<std::string> Rows;
std::intptr_t Chosen = -1;
std::intptr_t Found = -1;
std::intptr_t Checked = 0;
std::vector<std::string> Shown; // 0x4B4 and 0x4BC texts, "id:text"

int Id(void * window)
{
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(window) - 0x10000);
}

std::intptr_t Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	int const id = Id(window);
	switch (message) {
	case 0x0E:
		return static_cast<std::intptr_t>(Texts[id].size());
	case 0x4B5:
		std::strcpy(reinterpret_cast<char *>(lParam), Texts[id].c_str());
		return 1;
	case 0x149:
		return wParam < Rows.size() ? static_cast<std::intptr_t>(Rows[wParam].size()) : 0;
	case 0x4BD:
		std::strcpy(reinterpret_cast<char *>(lParam), wParam < Rows.size() ? Rows[wParam].c_str() : "");
		return 1;
	case 0x147: // CB_GETCURSEL
		return Chosen;
	case 0x150: // CB_GETITEMDATA
		return id == 0x628 ? 5 : 40 + static_cast<std::intptr_t>(wParam);
	case 0x4B9:
		return Found;
	case 0xF0: // BM_GETCHECK
		return Checked;
	case 0x4B4:
	case 0x4BC:
		Shown.push_back(std::to_string(id) + ":" + reinterpret_cast<char const *>(lParam));
		return message == 0x4BC ? 10 + static_cast<std::intptr_t>(Shown.size()) : 0;
	default:
		return 0;
	}
}

std::string Hex(unsigned value)
{
	char line[16];
	std::snprintf(line, sizeof(line), "%X", value);
	return line;
}

// The calls logged, as "S:id:message:wParam:lParam" (lParam left out for
// the text messages), "E:id:enable", "W:id:command", "I:id". wParam is
// signed as the host's word (-1, not 4294967295, in a 32-bit build).
std::vector<std::string> Logged()
{
	std::vector<std::string> out;
	for (W23dStage::Call const & call : W23dStage::Log) {
		std::string const id = Hex(static_cast<unsigned>(Id(call.Window)));
		switch (call.Kind) {
		case 'S': {
			if (call.Message == 0x4A9) {
				break; // UI::StandardWndProc's own
			}
			bool const text = call.Message == 0x4B4 || call.Message == 0x4BC || call.Message == 0x4B9
				|| call.Message == 0x4B5 || call.Message == 0x4BD;
			out.push_back("S:" + id + ":" + Hex(call.Message) + ":" + std::to_string(static_cast<long long>(static_cast<std::intptr_t>(call.WParam)))
				+ (text ? std::string() : ":" + std::to_string(static_cast<long long>(call.LParam))));
			break;
		}
		case 'E': out.push_back("E:" + id + ":" + std::to_string(call.WParam)); break;
		case 'W': out.push_back("W:" + id + ":" + std::to_string(call.WParam)); break;
		case 'I': out.push_back("I:" + id); break;
		default: break;
		}
	}
	return out;
}

int Validations = 0;
void * const Dialog = &W23dStage::Windows[3];

std::intptr_t Send(unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	W23dStage::Log.clear();
	Shown.clear();
	return WOL::Login_Proc(Dialog, message, wParam, lParam);
}

std::intptr_t Command(int id, unsigned code = 0)
{
	return Send(0x111, static_cast<std::uintptr_t>(id) | (static_cast<std::uintptr_t>(code) << 16),
		reinterpret_cast<std::intptr_t>(W23dStage::Item(id)));
}

void Test_Basics(OwnerDraw::SimpleDialogControl & control)
{
	unsigned char block[16] = {};
	OwnerDraw::DialogControl * const pointer = &control;
	std::memcpy(block + 4, &pointer, sizeof(pointer));
	Check("init: 0", WOL::Login_Proc(Dialog, 0x110, 0, reinterpret_cast<std::intptr_t>(block)) == 0);
	Check("init: the control kept", W23dStage::Values[3] == reinterpret_cast<std::intptr_t>(pointer));
	Check("erase: 1", Send(0x14) == 1);
	Platform::ValidateRectHandler = [](void *, void const * rect) {
		Validations += rect == nullptr ? 1 : 100;
		return 1;
	};
	Check("paint: 1, validated", Send(0xF) == 1 && Validations == 2);
	Platform::ValidateRectHandler = nullptr;
	Check("other: 0", Send(0x200) == 0);
	Check("log in: 0", Command(0x539) == 0 && control.Done && control.ResultValue == 0x539);
	control.Done = false;
	Command(0x686);
	Check("cancel: 2", control.Done && control.ResultValue == 2);
	control.Done = false;
}

void Test_Set_Up()
{
	InitialValues::g_b73e40 = "bravo";
	InitialValues::g_b7778c = "old";
	WOL::MangleNick = 1;
	Check("set-up: 0", Send(0x497) == 0);
	Check("set-up: the calls", Logged() == std::vector<std::string>{"S:628:4D1:1:0", "S:72C:4D1:1:0", "S:628:C5:9:0",
		"S:72C:C5:8:0", "S:628:146:0:0", "S:628:141:9:0", "S:628:4BC:0", "S:628:151:11:2", "S:628:4BC:0",
		"S:628:151:12:5", "S:628:4B4:0", "S:72C:4B4:0", "S:72D:49D:0:1", "S:72D:F1:1:0", "E:72D:0", "I:72D",
		"S:72D:49D:0:0", "E:6EB:1", "E:539:0"});
	Check("set-up: the texts", Shown == std::vector<std::string>{"1576:Alpha", "1576:Bravo", "1576:Bravo", "1836:pw22222"});
	Check("set-up: the stored nick taken", InitialValues::g_b73e40 == "Bravo" && InitialValues::g_b7778c == "pw22222"
		&& WOL::MangleNick == 0 && !WOL::LoginFieldsBusy);

	// Slot 32 is not listed but its nick is found.
	InitialValues::g_b73e40 = "ZED";
	Send(0x497);
	Check("set-up: slot 32 found", InitialValues::g_b73e40 == "Zed" && InitialValues::g_b7778c == "zz"
		&& Shown.size() == 4 && Shown[2] == "1576:Zed");

	// Not stored: the nick kept, no password, the save box clear.
	InitialValues::g_b73e40 = "Nobody";
	WOL::MangleNick = 1;
	Send(0x497);
	std::vector<std::string> const calls = Logged();
	Check("set-up: not stored", InitialValues::g_b73e40 == "Nobody" && InitialValues::g_b7778c.Length() == 0
		&& WOL::MangleNick == 0 && calls.size() == 19 && calls[13] == "S:72D:F1:0:0");
}

void Test_Nick()
{
	// A typed nick in 0x10F (CBN_EDITCHANGE): the stored one.
	Texts[0x628] = "alpha";
	WOL::SaveNick = false;
	Command(0x628, 5);
	Check("typed: the stored nick", InitialValues::g_b73e40 == "Alpha" && InitialValues::g_b7778c == "pw111111");
	Check("typed: the calls", Logged() == std::vector<std::string>{"S:628:E:0:0", "S:628:4B5:6", "S:72C:4B4:0", "I:72C",
		"W:72D:0", "S:72D:49D:0:1", "S:72D:F1:1:0", "E:72D:0", "S:72D:49D:0:0", "W:72D:5", "I:72D", "E:6EB:1",
		"E:539:1"});
	// EN_CHANGE only in 0x11D; nothing while the fields are written.
	Texts[0x628] = "Other";
	Command(0x628, 0x300);
	Check("typed: EN_CHANGE in 0x10F nothing", W23dStage::Log.empty() && InitialValues::g_b73e40 == "Alpha");
	WOL::LoginFieldsBusy = true;
	Command(0x628, 5);
	Check("typed: busy nothing", W23dStage::Log.empty());
	WOL::LoginFieldsBusy = false;
	// Not stored: the text, the save box as SaveNick.
	WOL::SaveNick = true;
	Command(0x628, 5);
	std::vector<std::string> calls = Logged();
	Check("typed: not stored", InitialValues::g_b73e40 == "Other" && InitialValues::g_b7778c.Length() == 0
		&& calls.size() == 13 && calls[6] == "S:72D:F1:1:0" && calls[12] == "E:539:0");

	// A chosen row (CBN_SELCHANGE): its slot's password.
	Rows = {"Alpha", "Bravo"};
	Chosen = 1;
	WOL::SaveNick = false;
	WOL::MangleNick = 1;
	Command(0x628, 1);
	Check("chosen: the row's nick and slot's password", InitialValues::g_b73e40 == "Bravo"
		&& InitialValues::g_b7778c == "pw22222" && WOL::MangleNick == 0);
	Check("chosen: the calls", Logged() == std::vector<std::string>{"S:72C:4B4:0", "S:628:147:0:0", "S:628:150:1:0",
		"S:628:149:1:0", "S:628:4BD:1", "S:72C:4B4:0", "S:72D:F1:1:0", "E:72D:0", "I:72D", "E:6EB:1", "E:539:0"});
	Chosen = -1;
	Command(0x628, 1);
	calls = Logged();
	Check("chosen: none", InitialValues::g_b73e40.Length() == 0 && WOL::MangleNick == 1 && calls.size() == 7
		&& calls[2] == "S:72D:F1:0:0" && calls[5] == "E:6EB:0");
}

void Test_Password_And_Box()
{
	Texts[0x72C] = "12345678";
	Texts[0x628] = "Alpha";
	WOL::MangleNick = 0;
	Command(0x72C, 0x300);
	Check("password: taken, mangled", InitialValues::g_b7778c == "12345678" && WOL::MangleNick == 1);
	Check("password: the calls", Logged() == std::vector<std::string>{"S:72C:E:0:0", "S:72C:4B5:9", "S:628:E:0:0",
		"S:628:4B5:6", "S:72D:49D:0:1", "E:72D:1", "I:72D", "S:72D:49D:0:0", "E:6EB:0", "E:539:1"});
	Command(0x72C, 1);
	Check("password: other notifications nothing", W23dStage::Log.empty());
	Checked = 1;
	Command(0x72D);
	Check("save box: checked", WOL::SaveNick);
	Checked = 0;
	Command(0x72D);
	Check("save box: clear", !WOL::SaveNick);
}

void Test_Forget(Chat & chat)
{
	std::FILE * const file = std::fopen("wolinfoMD.ini", "w");
	std::fputs("[DefaultPersona]\nAutoLogin=bravo\nLastValid=Other\n", file);
	std::fclose(file);
	InitialValues::g_b73e40 = "Bravo";
	InitialValues::g_b7778c = "pw22222";
	Rows = {"Alpha", "Bravo"};
	Found = 1;
	Command(0x6EB);
	Check("forget: the slot emptied", chat.SetNicks == std::vector<std::string>{"5/" "/" "/1"});
	Check("forget: the calls", Logged() == std::vector<std::string>{"S:628:4B9:-1", "S:628:149:1:0",
		"S:628:4BD:1", "S:628:150:1:0", "S:628:144:1:0", "S:628:4B4:0", "I:628", "S:72C:4B4:0", "E:72D:0", "I:72D",
		"E:6EB:0", "E:539:0"});
	Check("forget: the fields emptied", InitialValues::g_b73e40.Length() == 0 && InitialValues::g_b7778c.Length() == 0
		&& WOL::MangleNick == 1 && !WOL::LoginFieldsBusy);
	Check("forget: the auto log-in persona cleared, the last valid kept", WOL::Auto_Login_Persona().Length() == 0
		&& WOL::Last_Valid_Persona() == "Other");
	// Not in the list: only the fields emptied.
	Found = -1;
	chat.SetNicks.clear();
	Command(0x6EB);
	Check("forget: not listed", chat.SetNicks.empty() && Logged().size() == 8);
	std::remove("wolinfoMD.ini");
}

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

// A window's client rectangle as GetClientRect writes it (zero here): the
// paint (OwnerDraw::Paint) reads it, its stack's contents in the default
// build without one (FIX PaintRectsUnset).
int Zero_Client(void *, LTRBStruct * rect)
{
	*rect = LTRBStruct{};
	return 0;
}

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
	Platform::ClientRectHandler = &Zero_Client;
	DSurface::Hidden = &hidden;
}

std::vector<std::string> Posted;
void * Focused = nullptr;

void Test_Messages(Chat & chat)
{
	// The new nick (New_Nick, tests/w24w_newnick_test.cpp) with its update
	// check aborted (event 0): asked once, the dialog shown again.
	{
		Frame hidden;
		Frame_Setup(hidden);
		WOL::WaitEventsHandler = [](void * const *, unsigned, unsigned) -> unsigned { return 0; };
		chat.ServerLists = 0;
		Command(0x6EA);
		bool shown = false;
		for (W23dStage::Call const & call : W23dStage::Calls('W')) {
			shown = shown || (call.Window == Dialog && call.WParam == 5);
		}
		Check("new nick: New_Nick on the dialog", chat.ServerLists == 1 && shown && UI::FindDialog(0xC4) == nullptr);
		WOL::WaitEventsHandler = nullptr;
		Platform::ClientRectHandler = &Zero_Client;
		DSurface::Hidden = nullptr;
	}

	Platform::PostMessageHandler = [](void * window, unsigned message, std::uintptr_t, std::intptr_t) {
		Posted.push_back(Hex(static_cast<unsigned>(Id(window))) + ":" + Hex(message));
		return 1;
	};
	Texts[0x72C] = "12345678";
	Texts[0x628] = "Alpha";
	Send(0x4DA);
	Check("return: log in clicked", Posted == std::vector<std::string>{"539:F5"} && InitialValues::g_b7778c == "12345678");
	Texts[0x72C] = "1234567";
	Send(0x4DA);
	Check("return: a short password nothing", Posted.size() == 1);
	Platform::PostMessageHandler = nullptr;

	// Tab: from a grandchild the dialog's child passes the focus on.
	Platform::ParentHandler = [](void * window) -> void * {
		if (window == W23dStage::Item(0x700)) {
			return W23dStage::Item(0x628);
		}
		return window == W23dStage::Item(0x628) ? Dialog : nullptr;
	};
	Platform::NextDialogTabItemHandler = [](void * dialog, void * control, int previous) -> void * {
		return dialog == Dialog && control == W23dStage::Item(0x628) && previous == 1 ? W23dStage::Item(0x72C) : control;
	};
	Platform::FocusHandler = [](void * window) -> void * {
		Focused = window;
		return nullptr;
	};
	Send(0x4DB, 1, reinterpret_cast<std::intptr_t>(W23dStage::Item(0x700)));
	Check("tab: the focus passed back", Focused == W23dStage::Item(0x72C));
	Platform::ParentHandler = nullptr;
	Platform::NextDialogTabItemHandler = nullptr;
	Platform::FocusHandler = [](void *) -> void * { return nullptr; };

	Send(0x4ED);
	Check("0x4ED: hidden", Logged() == std::vector<std::string>{"W:" + Hex(static_cast<unsigned>(Id(Dialog))) + ":0"});
}

void Test_Profile_Fields()
{
	auto * const held = new PlayerProfile();
	WOL::HeldProfile.Assign(held);
	// Without dialog 0x11D open: nothing.
	Chosen = 2;
	Command(0x62A);
	Check("fields: without 0x11D nothing", held->Locale == 0 && W23dStage::Log.empty());
	char full = 0;
	UI::DialogStack[0] = UI::DialogStackEntry{&full, 0x11D};
	UI::DialogCount = 1;
	UI::TopDialog = &full;
	UI::TopDialogValue = 0x11D;
	Command(0x62A);
	Check("fields: the locale (state 3)", held->Locale == 42 && held->State == 3);
	Chosen = -1;
	Command(0x6A1);
	Check("fields: no side is random", held->Country == -2);
	Chosen = 4;
	Command(0x6A2);
	Check("fields: the colour", held->Color == 44);
	Texts[0x629] = "east.example";
	Command(0x629);
	Check("fields: the server", held->Server == "east.example");
	// The nick: EN_CHANGE acted on, CBN_EDITCHANGE and CBN_SELCHANGE not.
	Texts[0x628] = "Bravo";
	InitialValues::g_b73e40 = "";
	Command(0x628, 5);
	Check("fields: CBN_EDITCHANGE nothing", W23dStage::Log.empty());
	Command(0x628, 1);
	Check("fields: CBN_SELCHANGE nothing", W23dStage::Log.empty());
	Command(0x628, 0x300);
	Check("fields: EN_CHANGE takes the nick", InitialValues::g_b73e40 == "Bravo" && InitialValues::g_b7778c == "pw22222");
	W23dStage::Clear_Stack();
	WOL::HeldProfile.Assign(nullptr);
}

} // namespace

int main()
{
	mkdir("w24w_login_dialog_test.d", 0755);
	if (chdir("w24w_login_dialog_test.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}
	std::remove("wolinfoMD.ini");
	unsigned const options = 1; // bit 1 clear: no profile fields at the set-up
	Platform::Registry_Clear();
	Platform::Registry_Set_Value(Platform::RegistryLocalMachine, "SOFTWARE\\Westwood\\WOLAPI", "Options",
		Platform::RegistryDword, &options, 4);
	W23dStage::Install();
	W23dStage::Answer = &Answer;
	// What the paint (WM_PAINT: OwnerDraw::Paint) reads unchecked and the
	// game always has, lent in both builds: the client rectangle (FIX
	// PaintRectsUnset), the background picture "dbak6440.pcx" (FIX
	// PaintNoPicture) and the screens (FIX PaintNoScreen; the slide,
	// DrawCampaignMenuTransition, FIX TransitionNoScreens).
	Platform::ClientRectHandler = &Zero_Client;
	static BSurface lentScreen(640, 480);
	static BSurface lentPrimary(640, 480);
	static BSurface lentPicture(640, 480);
	Surface * const savedScreen = DSurface::Alternate;
	Surface * const savedPrimary = DSurface::Primary;
	DSurface::Alternate = &lentScreen;
	DSurface::Primary = &lentPrimary;
	PCX::Entry lentEntry;
	lentEntry.Surface = &lentPicture;
	PCX::Instance.Pictures.Insert(Wstring("dbak6440.pcx"), lentEntry);
	{
		Chat chat;
		OwnerDraw::SimpleDialogControl control;
		Test_Basics(control);
		Test_Set_Up();
		Test_Nick();
		Test_Password_And_Box();
		Test_Forget(chat);
		Test_Messages(chat);
		Test_Profile_Fields();
	}
	PCX::Entry lentOut;
	PCX::Instance.Pictures.Remove(Wstring("dbak6440.pcx"), &lentOut);
	DSurface::Alternate = savedScreen;
	DSurface::Primary = savedPrimary;
	Platform::ClientRectHandler = nullptr;
	W23dStage::Remove();
	Platform::Registry_Clear();
	if (chdir("..") != 0) {
		return 1;
	}
	if (failures == 0) {
		std::printf("w24w_login_dialog_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
