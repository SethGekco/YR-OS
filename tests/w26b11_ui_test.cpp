// Wave 26 batch w26b11: the dialog stack's two lookups and its result
// (ui/ui.cpp), the measuring dialog, its procedure and the record list's
// exit routine (ui/ownerdrawcontrols.cpp), and the browser's start, its
// topic and HTML path lookups and its dialog procedure (wol/
// webbrowser.cpp). The browser component is a recorder (as
// w23w_browser_test has it). Expected values by hand from the disassembly.
// VERIFIES 0x775910
// VERIFIES 0x775970
// VERIFIES 0x775B30
// VERIFIES 0x775B40
// VERIFIES 0x775B50
// VERIFIES 0x775D90
// VERIFIES 0x773590
// VERIFIES 0x7738A0
// VERIFIES 0x773970
// VERIFIES 0x773E30
#include "core/basicstructures.h"
#include "game/globals.h"
#include "platform/com.h"
#include "platform/registry.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "ui/dialogshims.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "ui/webbrowser.h"
#include "w24u_b_standins.h" // an input manager (FIX UIFocusNoInputManager)

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <type_traits>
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

long Hr(unsigned value)
{
	return static_cast<long>(value);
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

void TestDialogStack()
{
	UI::DialogStackEntry const saved[3] = {UI::DialogStack[0], UI::DialogStack[1], UI::DialogStack[2]};
	int const savedCount = UI::DialogCount;
	int const savedResult = UI::DialogResult;
	char a = 0;
	char b = 0;
	char c = 0;
	char d = 0;
	UI::DialogStack[0] = {&a, 1};
	UI::DialogStack[1] = {&b, 2};
	UI::DialogStack[2] = {&c, 3};
	UI::DialogCount = 3;
	Check("is dialog: each entry", UI::IsDialog(&a) && UI::IsDialog(&b) && UI::IsDialog(&c));
	Check("is dialog: not on the stack", !UI::IsDialog(&d) && !UI::IsDialog(nullptr));
	Check("above: the next entry up", UI::GetDialogAbove(&a) == &b && UI::GetDialogAbove(&b) == &c);
	Check("above: none above the top, none for a stranger", UI::GetDialogAbove(&c) == nullptr
		&& UI::GetDialogAbove(&d) == nullptr);
	UI::DialogCount = 2;
	Check("count 2: the third entry not looked at", !UI::IsDialog(&c) && UI::GetDialogAbove(&b) == nullptr);
	UI::DialogCount = 0;
	Check("empty stack", !UI::IsDialog(&a) && UI::GetDialogAbove(&a) == nullptr);
	UI::DialogResult = 0x1234;
	Check("result", UI::GetDialogResult() == 0x1234);
	UI::DialogStack[0] = saved[0];
	UI::DialogStack[1] = saved[1];
	UI::DialogStack[2] = saved[2];
	UI::DialogCount = savedCount;
	UI::DialogResult = savedResult;
}

char measureDialog = 0;
char const * askedTemplate = nullptr;
void * askedParent = &measureDialog;
Platform::DialogProc askedProc = nullptr;
std::vector<void *> destroyed;

void TestMeasure()
{
	Check("null procedure: 0", OwnerDraw::NullDialogProc(&measureDialog, 0x110, 1, 2) == 0
		&& OwnerDraw::NullDialogProc(nullptr, 0x14, 0, 0) == 0);
	Platform::CreateDialogParamHandler = [](void *, char const * name, void * parent, Platform::DialogProc proc,
											 std::intptr_t) -> void * {
		askedTemplate = name;
		askedParent = parent;
		askedProc = proc;
		return &measureDialog;
	};
	Platform::ClientRectHandler = [](void * window, LTRBStruct * rect) -> int {
		*rect = window == &measureDialog ? LTRBStruct{3, 4, 640, 400} : LTRBStruct{0, 0, 0, 0};
		return 1;
	};
	Platform::DestroyWindowHandler = [](void * window) -> int {
		destroyed.push_back(window);
		return 1;
	};
	OwnerDrawLayoutSize size;
	int const answer = OwnerDraw::MeasureDialog(0x100C6, &OwnerDraw::NullDialogProc, 99, &size);
	Check("measure: 1, the right and bottom", answer == 1 && size.Width == 640 && size.Height == 400);
	Check("measure: the low 16 bits of the id, no owner, the procedure",
		reinterpret_cast<std::uintptr_t>(askedTemplate) == 0xC6 && askedParent == nullptr
			&& askedProc == &OwnerDraw::NullDialogProc);
	Check("measure: the dialog destroyed", destroyed == std::vector<void *>{&measureDialog});
	Platform::CreateDialogParamHandler = nullptr;
	Platform::ClientRectHandler = nullptr;
	Platform::DestroyWindowHandler = nullptr;

	// The exit routine is the static's destructor: the count cleared, the
	// block freed.
	static_assert(!std::is_trivially_destructible_v<OwnerDraw::RecordList>);
	{
		OwnerDraw::RecordList list;
		list.Count = 2;
		list.Capacity = 10;
		list.Items = ::operator new(10 * 0x90);
	}
}

void TestBrowser()
{
	Platform::Registry_Clear();
	char path[0x110];
	Check("html path: no key", !WebBrowser::Read_Html_Path(path, 0x104));
	Set_String(GameKey, "HTMLPath", "C:\\Game\\html");
	std::memset(path, 0, sizeof path);
	Check("html path: a backslash added", WebBrowser::Read_Html_Path(path, 0x104)
		&& std::strcmp(path, "C:\\Game\\html\\") == 0);
	Set_String(GameKey, "HTMLPath", "C:\\Game\\");
	std::memset(path, 0, sizeof path);
	Check("html path: one at the end kept", WebBrowser::Read_Html_Path(path, 0x104)
		&& std::strcmp(path, "C:\\Game\\") == 0);
	Set_String(GameKey, "HTMLPath", "nopath");
	std::memset(path, 0, sizeof path);
	Check("html path: none in it, one added", WebBrowser::Read_Html_Path(path, 0x104)
		&& std::strcmp(path, "nopath\\") == 0);

	WebBrowser browser;
	char value[0x40];
	std::memset(value, 0, sizeof value);
	Check("topic: no key", !browser.Topic_Url("Help", value, sizeof value));
	Set_String(UrlKey, "HelpX", "http://x/");
	Set_String(UrlKey, "Help", "http://c/");
	Check("topic: no component, the X name", browser.Topic_Url("Help", value, sizeof value)
		&& std::strcmp(value, "http://x/") == 0);
	Check("topic: a value not there", !browser.Topic_Url("Other", value, sizeof value));

	// No class registered: nothing made, still true.
	char window = 0;
	LTRBStruct const rect{1, 2, 3, 4};
	Check("startup: no component, true", browser.Startup(&window, &rect) && browser.Window == &window
		&& browser.Browser == nullptr);
	FakeBrowser fake;
	made = &fake;
	Platform_RegisterComClass(WebBrowserIds::Class, &Create_Browser);
	char other = 0;
	Check("startup: made, true", browser.Startup(&other, &rect) && browser.Window == &other
		&& browser.Browser == static_cast<IWOLBrowser *>(&fake));
	Check("startup: sink, start, option", fake.Sink == static_cast<IWOLBrowserEvent *>(&browser)
		&& fake.StartWindow == &other && fake.StartRect.Left == 1 && fake.StartRect.Bottom == 4);
	Check("topic: a component, the plain name", browser.Topic_Url("Help", value, sizeof value)
		&& std::strcmp(value, "http://c/") == 0);
	browser.Browser = nullptr; // the recorder is the test's
	made = nullptr;
	Platform_ClearComClasses();
	Platform::Registry_Clear();

	// The dialog procedure: WM_ERASEBKGND answered by the standard
	// procedure; anything it leaves (a command) 0.
	Check("procedure: erase", WebBrowser::Dialog_Proc(&window, 0x14, 0, 0) == 1);
	Check("procedure: other", WebBrowser::Dialog_Proc(&window, 0x111, 1, 0) == 0);
}

} // namespace

int main()
{
	TestDialogStack();
	TestMeasure();
	TestBrowser();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
