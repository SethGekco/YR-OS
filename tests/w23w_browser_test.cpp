// The online lobby's embedded web browser (wave 23w, WOL pass): the
// WebBrowser object's 18 slots (the interfaces it answers, its references,
// the quit flag, the frame's page, the empty events, the failed
// certification's bad page, the error message, the registered login and
// the destructor), the page shown (registry values, the frame page loaded,
// the component shown; the external viewer without a component) and
// WOL::Open_Browser_Dialog (the dialog 0x131, its quit flag, the
// component made, started over the dialog's middle and given the sink,
// the wait ended by the component's quit, everything released). The
// component is a stand-in registered for its class; the windows and the
// registry are the Platform stand-ins; the external viewer (0x551630,
// converted in wave 23b) runs for real over the Platform and shell
// stand-ins (ExternalViewer below). The dialog procedure (0x773E30, not in the ledger: no VERIFIES
// line) is seen on two messages. Expected values by hand from the
// disassembly.
// VERIFIES 0x773E90
// VERIFIES 0x773600
// VERIFIES 0x773A40
// VERIFIES 0x773AA0
// VERIFIES 0x773AB0
// VERIFIES 0x773AD0
// VERIFIES 0x773B00
// VERIFIES 0x773B10
// VERIFIES 0x773B40
// VERIFIES 0x773B50
// VERIFIES 0x773B60
// VERIFIES 0x773B70
// VERIFIES 0x773B80
// VERIFIES 0x773B90
// VERIFIES 0x773BA0
// VERIFIES 0x773BB0
// VERIFIES 0x773BC0
// VERIFIES 0x773D20
// VERIFIES 0x773D40
// VERIFIES 0x7740A0
#include "core/basicstructures.h"
#include "game/initialvalues.h"
#include "platform/com.h"
#include "platform/process.h"
#include "platform/registry.h"
#include "platform/tempfile.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "runtime/structures.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/ui.h"
#include "ui/webbrowser.h"
#include "wol/shell.h"
#include "wol/waitdialog.h"
#include "w19l_callbackprobe.h"
#include "w19n_fakechat.h"
#include "w24u_b_standins.h" // an input manager (FIX UIFocusNoInputManager)

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

std::string Narrow(WideChar const * text)
{
	if (text == nullptr) {
		return "(null)";
	}
	std::string out;
	for (; *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

long Hr(unsigned value)
{
	return static_cast<long>(value);
}

char const UrlKey[] = "Software\\Westwood\\Yuri's Revenge\\URL";
char const GameKey[] = "Software\\Westwood\\Yuri's Revenge";

void Set_String(char const * path, char const * name, char const * text)
{
	Platform::Registry_Set_Value(Platform::RegistryLocalMachine, path, name, 1, text,
		static_cast<unsigned>(std::strlen(text) + 1)); // REG_SZ, the terminator kept
}

// The browser component as the game sees it: every call the game makes
// recorded in order.
struct FakeBrowser final : IWOLBrowser
{
	std::vector<std::string> Log;
	void * Sink = nullptr;
	void * Removed = nullptr;
	void * StartWindow = nullptr;
	LTRBStruct StartRect{0, 0, 0, 0};
	long NavigateAnswer = 0;
	bool QuitOnShow = false;
	int Refs = 1;

	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const &, void ** out) override
	{
		*out = nullptr;
		return Hr(0x80004002u);
	}
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return static_cast<unsigned long>(++Refs); }
	unsigned long OPENYR_SYSTEM_CALL Release() override
	{
		Log.push_back("release");
		return static_cast<unsigned long>(--Refs);
	}
	long OPENYR_SYSTEM_CALL Startup(void * window, LTRBStruct const * rect) override
	{
		Log.push_back("startup");
		StartWindow = window;
		StartRect = *rect;
		return 0;
	}
	long OPENYR_SYSTEM_CALL Shutdown() override
	{
		Log.push_back("shutdown");
		return 0;
	}
	long OPENYR_SYSTEM_CALL Set_Event_Sink(void * sink) override
	{
		Log.push_back("sink");
		Sink = sink;
		return 0;
	}
	long OPENYR_SYSTEM_CALL Remove_Event_Sink(void * sink) override
	{
		Log.push_back("unsink");
		Removed = sink;
		return 0;
	}
	long OPENYR_SYSTEM_CALL Hide() override
	{
		Log.push_back("hide");
		return 0;
	}
	long OPENYR_SYSTEM_CALL Show() override
	{
		Log.push_back("show");
		if (QuitOnShow && Sink != nullptr) {
			static_cast<IWOLBrowserEvent *>(Sink)->On_Quit(); // slot 3, as the component's close would
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL Set_Option(int value) override
	{
		Log.push_back("option " + std::to_string(value));
		return 0;
	}
	long OPENYR_SYSTEM_CALL Navigate(WideChar const * url, int unused, WideChar const * target) override
	{
		Log.push_back("navigate " + Narrow(url) + " " + std::to_string(unused) + " " + Narrow(target));
		return NavigateAnswer;
	}
};

FakeBrowser * made = nullptr; // what the registered class hands out
int creations = 0;

long Create_Browser(ClassID const & interfaceId, void ** out)
{
	++creations;
	if (made == nullptr || !Platform_SameId(interfaceId, WebBrowserIds::Interface)) {
		return Hr(0x80004002u);
	}
	*out = static_cast<IWOLBrowser *>(made);
	return 0;
}

// The stand-in windows: one value per (window, index).
std::map<std::pair<void *, int>, std::intptr_t> windowLongs;
std::vector<void *> destroyed;
std::vector<std::uintptr_t> templatesAsked;
char dialogTemplate = 0;
char browserDialog = 0;
LTRBStruct clientRect{0, 0, 1024, 768};

void Install()
{
	windowLongs.clear();
	destroyed.clear();
	templatesAsked.clear();
	Platform::SetWindowLongHandler = [](void * window, int index, std::intptr_t value) -> std::intptr_t {
		std::intptr_t & slot = windowLongs[{window, index}];
		std::intptr_t const old = slot;
		slot = value;
		return old;
	};
	Platform::WindowLongHandler = [](void * window, int index) -> std::intptr_t {
		auto const found = windowLongs.find({window, index});
		return found == windowLongs.end() ? 0 : found->second;
	};
	Platform::ClientRectHandler = [](void *, LTRBStruct * rect) -> int {
		*rect = clientRect;
		return 1;
	};
	Platform::DestroyWindowHandler = [](void * window) -> int {
		destroyed.push_back(window);
		return 1;
	};
	Platform::FindResourceHandler = [](void *, char const * name, char const *) -> void * {
		templatesAsked.push_back(reinterpret_cast<std::uintptr_t>(name));
		return &dialogTemplate;
	};
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
	Platform::CreateDialogIndirectHandler = [](void *, void const *, void *, Platform::DialogProc proc,
												std::intptr_t) -> void * {
		return proc == &WebBrowser::Dialog_Proc ? &browserDialog : nullptr;
	};
	Platform_RegisterComClass(WebBrowserIds::Class, &Create_Browser);
}

void Uninstall()
{
	Platform::SetWindowLongHandler = nullptr;
	Platform::WindowLongHandler = nullptr;
	Platform::ClientRectHandler = nullptr;
	Platform::DestroyWindowHandler = nullptr;
	Platform::FindResourceHandler = nullptr;
	Platform::LoadResourceHandler = nullptr;
	Platform::LockResourceHandler = nullptr;
	Platform::CreateDialogIndirectHandler = nullptr;
	Platform_ClearComClasses();
	Platform::Registry_Clear();
}

void TestInterfaces()
{
	WebBrowser browser;
	void * out = &browser;
	ClassID const other = WebBrowserIds::Interface;
	Check("query: another interface refused", browser.QueryInterface(other, &out) == Hr(0x80004002u)
		&& out == nullptr && browser.RefCount == 1);
	Check("query: IUnknown", browser.QueryInterface(WebBrowserIds::Unknown, &out) == 0
		&& out == static_cast<IWOLBrowserEvent *>(&browser) && browser.RefCount == 2);
	out = nullptr;
	Check("query: the events", browser.QueryInterface(WebBrowserIds::Events, &out) == 0
		&& out == static_cast<IWOLBrowserEvent *>(&browser) && browser.RefCount == 3);
	Check("addref: the new count", browser.AddRef() == 4 && browser.RefCount == 4);
	Check("release: the new count", browser.Release() == 3 && browser.RefCount == 3);

	// The last release destroys (and deletes) the object: the component
	// told to drop the sink, shut down and released, in that order.
	FakeBrowser component;
	WebBrowser * const owned = new WebBrowser;
	owned->Browser = static_cast<IWOLBrowser *>(&component);
	owned->AddRef();
	Check("release: one left", owned->Release() == 1 && component.Log.empty());
	Check("release: the last", owned->Release() == 0);
	Check("release: the component let go", component.Log == std::vector<std::string>{"unsink", "shutdown", "release"}
		&& component.Removed == static_cast<IWOLBrowserEvent *>(owned) && component.Refs == 0);

	// Destroy without deleting answers the object; no component, no calls.
	WebBrowser plain;
	Check("destroy: no component", plain.Destroy(0) == &plain);
	FakeBrowser second;
	plain.Browser = static_cast<IWOLBrowser *>(&second);
	Check("destroy: kept", plain.Destroy(0) == &plain && plain.RefCount == 1
		&& second.Log == std::vector<std::string>{"unsink", "shutdown", "release"});
	plain.Browser = nullptr;
}

void TestEvents()
{
	WebBrowser browser;
	Check("events: 4", browser.On_Event_4(1, 2) == 0);
	Check("events: 6", browser.On_Event_6() == 0);
	Check("events: 7", browser.On_Event_7(1, 2) == 0);
	Check("events: 8", browser.On_Event_8() == 0);
	Check("events: 9", browser.On_Event_9(3) == 0);
	Check("events: 10", browser.On_Event_10(3) == 0);
	Check("events: 11", browser.On_Event_11(3) == 0);
	Check("events: 12 fails", browser.On_Event_12() == Hr(0x80004005u));
	Check("events: 13", browser.On_Event_13(1, 2, 3, 4) == 0);
	Check("events: the error message", browser.On_Error_Message(u"lost") == 0);

	// The quit flag: DWL_USER (8) of the window points at it.
	Install();
	Check("quit: no window", browser.On_Quit() == 0);
	int quit = 0;
	browser.Window = &browserDialog;
	Platform::Set_Window_Long(&browserDialog, 8, reinterpret_cast<std::intptr_t>(&quit));
	Check("quit: the flag set", browser.On_Quit() == 0 && quit == 1);

	// The frame ready: the URL into L"Main" only when `ready` is set; the
	// navigation's answer dropped.
	FakeBrowser component;
	component.NavigateAnswer = Hr(0x80004005u);
	browser.Browser = static_cast<IWOLBrowser *>(&component);
	std::memcpy(browser.Url, u"http://page", sizeof(u"http://page"));
	Check("frame: not ready", browser.On_Frame_Ready(1, 0) == 0 && component.Log.empty());
	Check("frame: ready", browser.On_Frame_Ready(0, 1) == 0
		&& component.Log == std::vector<std::string>{"navigate http://page 0 Main"});

	// The failed certification: no HTMLPath, nothing.
	component.Log.clear();
	Check("certification: no path", browser.On_Page_Failed_Certification() == 0 && component.Log.empty()
		&& Narrow(browser.Url) == "http://page");
	Set_String(GameKey, "HTMLPath", "C:\\Game\\Html");
	component.NavigateAnswer = 0x1234;
	Check("certification: the frame's answer", browser.On_Page_Failed_Certification() == 0x1234);
	Check("certification: the bad page", Narrow(browser.Url) == "C:\\Game\\Html\\BadPage.htm"
		&& component.Log == std::vector<std::string>{"navigate C:\\Game\\Html\\frame.htm 0 (null)"});
	browser.Browser = nullptr;
	browser.Window = nullptr;
	Uninstall();
}

// The external viewer (View_Html_External 0x551630, converted in wave 23b)
// over the stand-ins: its temporary page made (and deleted) in the test's
// own directory, the program "found" and its start recorded. `viewed`
// gets the URL from each "[open] <url>" command line; `answer` says
// whether the start succeeds (the viewer's answer).
struct ExternalViewer
{
	static inline std::vector<std::string> * Viewed = nullptr;
	static inline bool const * Answer = nullptr;

	ExternalViewer(std::vector<std::string> & viewed, bool const & answer)
	{
		Viewed = &viewed;
		Answer = &answer;
		::mkdir("w23w_browser_test.d", 0755);
		Platform::WindowsDirectoryHandler = [](char * buffer, unsigned size) -> unsigned {
			std::snprintf(buffer, size, "w23w_browser_test.d");
			return 1;
		};
		Platform::TempFileNameHandler = [](char const * directory, char const *, unsigned, char * buffer) -> unsigned {
			std::snprintf(buffer, 260, "%s/WWS1.tmp", directory);
			return 1;
		};
		WOL::ShellFindExecutableHandler = [](char const *, char const *, char * program) {
			std::strcpy(program, "browser.exe");
			return 42;
		};
		// No flags, a zeroed start-up information, no thread handle asked.
		Platform::CreateProcessHandler = [](char const * application, char const * command, unsigned flags,
											 bool ownStartupInfo, void ** thread) -> void * {
			std::string const text(command);
			bool const open = std::string(application) == "browser.exe" && text.rfind("[open] ", 0) == 0
				&& flags == 0 && !ownStartupInfo && thread == nullptr;
			Viewed->push_back(open ? text.substr(7) : "?" + text);
			return *Answer ? static_cast<void *>(Viewed) : nullptr;
		};
	}

	~ExternalViewer()
	{
		Platform::WindowsDirectoryHandler = nullptr;
		Platform::TempFileNameHandler = nullptr;
		WOL::ShellFindExecutableHandler = nullptr;
		Platform::CreateProcessHandler = nullptr;
		::rmdir("w23w_browser_test.d");
	}
};

void TestShowTopic()
{
	Install();
	FakeBrowser component;
	WebBrowser browser;
	browser.Browser = static_cast<IWOLBrowser *>(&component);

	Check("topic: no key", !browser.Show_Topic("NetStatus") && component.Log.empty());
	Set_String(UrlKey, "Other", "http://other");
	Check("topic: no value", !browser.Show_Topic("NetStatus") && component.Log.empty());
	Set_String(UrlKey, "NetStatus", "http://status/page");
	Check("topic: no HTMLPath", !browser.Show_Topic("NetStatus") && component.Log.empty()
		&& Narrow(browser.Url) == "http://status/page" && !browser.IsShown);

	// A path ending in a backslash keeps it; one without gets one.
	Set_String(GameKey, "HTMLPath", "C:\\Game\\Html\\");
	Check("topic: shown", browser.Show_Topic("NetStatus") && browser.IsShown
		&& component.Log == std::vector<std::string>{"navigate C:\\Game\\Html\\frame.htm 0 (null)", "show"});
	component.Log.clear();
	browser.IsShown = false;
	Set_String(GameKey, "HTMLPath", "Html");
	Check("topic: a backslash added", browser.Show_Topic("NetStatus")
		&& component.Log == std::vector<std::string>{"navigate Html\\frame.htm 0 (null)", "show"});

	// The navigation failing: not shown.
	component.Log.clear();
	browser.IsShown = false;
	component.NavigateAnswer = Hr(0x80004005u);
	Check("topic: navigation failed", !browser.Show_Topic("NetStatus") && !browser.IsShown
		&& component.Log == std::vector<std::string>{"navigate Html\\frame.htm 0 (null)"});
	component.NavigateAnswer = 0;

	// FIX WebBrowserTopicBound: the value's name is the topic's first 63
	// characters (the executable's strcpy overruns its 64 bytes). Without
	// the fixes the URL is set here directly so the cases below see it.
	component.Log.clear();
	if constexpr (Fixes::Enabled) {
		std::string const longTopic(70, 'T');
		Set_String(UrlKey, std::string(63, 'T').c_str(), "http://long");
		Check("topic: cut at 63", browser.Show_Topic(longTopic.c_str()) && Narrow(browser.Url) == "http://long");
	} else {
		Set_String(UrlKey, "Long", "http://long");
		Check("topic: a long URL", browser.Show_Topic("Long") && Narrow(browser.Url) == "http://long");
	}

	// No component: the value "<topic>X" to the external viewer, its answer
	// the answer; the URL untouched.
	browser.Browser = nullptr;
	std::vector<std::string> viewed;
	bool viewerAnswer = true;
	{
		ExternalViewer viewer(viewed, viewerAnswer);
		Check("external: no X value", !browser.Show_Topic("NetStatus") && viewed.empty());
		Set_String(UrlKey, "NetStatusX", "http://outside");
		Check("external: shown", browser.Show_Topic("NetStatus")
			&& viewed == std::vector<std::string>{"http://outside"} && Narrow(browser.Url) == "http://long");
		viewerAnswer = false;
		Check("external: its answer", !browser.Show_Topic("NetStatus") && viewed.size() == 2);
	}
	Uninstall();
}

// The login the page registered (wolinfoMD.ini and RA2MD.INI in the
// test's own directory).
struct NickChat : W19nFakeChat
{
	std::vector<std::string> Nicks;
	std::vector<std::pair<int, int>> Locales;
	WOL::IChat * Earlier = nullptr;

	NickChat() : Earlier(WOL::Chat) { WOL::Chat = this; }
	~NickChat() { WOL::Chat = Earlier; }
	NickChat(NickChat const &) = delete;
	NickChat & operator=(NickChat const &) = delete;

	long OPENYR_SYSTEM_CALL GetNick(int, char **, char **) override { return 1; } // every slot free
	long OPENYR_SYSTEM_CALL SetNick(int slot, char * nick, char * password, int mangle) override
	{
		Nicks.push_back(std::to_string(slot) + " " + nick + " " + password + " " + std::to_string(mangle));
		return 0;
	}
	long OPENYR_SYSTEM_CALL SetNickLocale(int slot, int locale) override
	{
		Locales.emplace_back(slot, locale);
		return 0;
	}
};

bool Exists(char const * name)
{
	struct stat info;
	return ::stat(name, &info) == 0;
}

void TestLogin()
{
	::mkdir("w23w_browser_test.d", 0755);
	Check("login: the directory", ::chdir("w23w_browser_test.d") == 0);
	if (std::FILE * const file = std::fopen("wolinfoMD.ini", "wb")) {
		std::fputs("[pilot]\nLocale=7\n", file);
		std::fclose(file);
	}
	std::remove("RA2MD.INI");
	Platform::Registry_Clear();
	{
		NickChat chat;
		WebBrowser browser;
		Check("login: answered", browser.On_Login(u"Pilot", u"secret") == 0);
		// The options (none in the registry: 0) have bit 1 clear.
		Check("login: the nick kept", chat.Nicks == std::vector<std::string>{"1 Pilot secret 1"}
			&& chat.Locales == std::vector<std::pair<int, int>>{{1, 7}});
		Check("login: the settings written", Exists("RA2MD.INI"));
		Check("login: the player's nick and password", InitialValues::g_b73e40 == "Pilot"
			&& InitialValues::g_b7778c == "secret");

		// Bit 1 set: only the globals.
		std::remove("RA2MD.INI");
		unsigned const options = 2;
		Platform::Registry_Set_Value(Platform::RegistryLocalMachine, "SOFTWARE\\Westwood\\WOLAPI", "Options",
			Platform::RegistryDword, &options, 4);
		chat.Nicks.clear();
		chat.Locales.clear();
		// A unit above 0xFF ends the narrowed text there (left
		// unterminated by the executable, FIX WebBrowserLoginNameBound: a
		// plain name in the default build).
		char16_t const * const ace = Fixes::Enabled ? u"Ace\u0100x" : u"Ace";
		Check("login: bit 1 set", browser.On_Login(ace, u"pw") == 0 && chat.Nicks.empty()
			&& chat.Locales.empty() && !Exists("RA2MD.INI"));
		Check("login: narrowed", InitialValues::g_b73e40 == "Ace" && InitialValues::g_b7778c == "pw");
	}
	Platform::Registry_Clear();
	std::remove("RA2MD.INI");
	std::remove("wolinfoMD.ini");
	if (::chdir("..") == 0) {
		::rmdir("w23w_browser_test.d");
	}
}

void TestDialog()
{
	int const stacked = UI::DialogCount;
	Install();
	FakeBrowser component;
	component.QuitOnShow = true;
	made = &component;
	creations = 0;

	// No topic: nothing asked.
	WOL::Open_Browser_Dialog(nullptr);
	WOL::Open_Browser_Dialog("");
	Check("dialog: no topic", templatesAsked.empty() && creations == 0);

	Set_String(UrlKey, "NetStatus", "http://status/page");
	Set_String(GameKey, "HTMLPath", "C:\\Game\\Html");
	WOL::Open_Browser_Dialog("NetStatus");
	Check("dialog: the template 0x131", templatesAsked == std::vector<std::uintptr_t>{0x131});
	Check("dialog: the component made", creations == 1);
	Check("dialog: the calls in order", component.Log == std::vector<std::string>{"sink", "startup", "option 1",
		"navigate C:\\Game\\Html\\frame.htm 0 (null)", "show", "unsink", "shutdown", "release"});
	Check("dialog: the sink", component.Sink != nullptr && component.Removed == component.Sink);
	// The 800 x 600 middle of the 1,024 x 768 client area.
	Check("dialog: started over the middle", component.StartWindow == &browserDialog
		&& component.StartRect.Left == 112 && component.StartRect.Top == 84 && component.StartRect.Right == 912
		&& component.StartRect.Bottom == 684);
	Check("dialog: the quit flag's pointer", windowLongs.count({&browserDialog, 8}) == 1
		&& windowLongs[{&browserDialog, 8}] != 0);
	Check("dialog: closed", WebBrowser::Instance == nullptr && destroyed == std::vector<void *>{&browserDialog}
		&& UI::DialogCount == stacked);

	// The halves rounded toward zero.
	component.Log.clear();
	// A client area smaller than the browser: (799 - 800) / 2 is 0 and
	// (597 - 600) / 2 is -1.
	clientRect = LTRBStruct{10, 20, 10 + 799, 20 + 597};
	WOL::Open_Browser_Dialog("NetStatus");
	Check("dialog: odd area", component.StartRect.Left == 10 && component.StartRect.Top == 19
		&& component.StartRect.Right == 810 && component.StartRect.Bottom == 619);
	clientRect = LTRBStruct{0, 0, 1024, 768};

	// No component class: the external viewer; its false answer ends the
	// dialog at once.
	Platform_ClearComClasses();
	component.Log.clear();
	destroyed.clear();
	std::vector<std::string> viewed;
	bool viewerAnswer = false;
	ExternalViewer viewer(viewed, viewerAnswer);
	Set_String(UrlKey, "NetStatusX", "http://outside");
	WOL::Open_Browser_Dialog("NetStatus");
	Check("dialog: the external viewer", viewed == std::vector<std::string>{"http://outside"}
		&& component.Log.empty() && destroyed == std::vector<void *>{&browserDialog}
		&& WebBrowser::Instance == nullptr && UI::DialogCount == stacked);

	// Quirk kept: shown externally, the dialog waits (UI::Updated, the
	// game's idle work) until something sets the quit flag; here the idle
	// work does on its third round.
	viewerAnswer = true;
	destroyed.clear();
	int rounds = 0;
	{
		CallBackProbe::Probe probe([&rounds]() {
			if (++rounds == 3) {
				*reinterpret_cast<int *>(windowLongs[{&browserDialog, 8}]) = 1;
			}
		});
		WOL::Open_Browser_Dialog("NetStatus");
	}
	Check("dialog: waited for the flag", rounds == 3 && viewed.size() == 2
		&& destroyed == std::vector<void *>{&browserDialog} && WebBrowser::Instance == nullptr);
	made = nullptr;
	Uninstall();
}

void TestProcedure()
{
	// WM_ERASEBKGND answered by the standard procedure; anything it leaves
	// (a command) 0.
	char window = 0;
	Check("procedure: erase", WebBrowser::Dialog_Proc(&window, 0x14, 0, 0) == 1);
	Check("procedure: other", WebBrowser::Dialog_Proc(&window, 0x111, 1, 0) == 0);
}

} // namespace

int main()
{
	TestInterfaces();
	TestEvents();
	TestShowTopic();
	TestLogin();
	TestDialog();
	TestProcedure();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
