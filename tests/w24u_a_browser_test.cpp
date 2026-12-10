// The embedded web browser's members the executable never calls (wave
// 24b, upper range, fork A; ui/webbrowser.h): the constructor, the plain
// destructor, Create (the steps Open_Browser_Dialog holds in line), Show
// and Hide. The component is a stand-in registered as the browser class
// (Platform_RegisterComClass) that logs what it is asked. Expected values
// by hand from the disassembly of 0x773450 .. 0x773880.
#include "core/basicstructures.h"
#include "platform/com.h"
#include "runtime/fixes.h"
#include "runtime/structures.h"
#include "ui/webbrowser.h"

#include <cstdio>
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

long Hr(unsigned value)
{
	return static_cast<long>(value);
}

struct FakeBrowser final : IWOLBrowser
{
	std::vector<std::string> Log;
	void * Sink = nullptr;
	void * Removed = nullptr;
	void * StartWindow = nullptr;
	LTRBStruct StartRect{0, 0, 0, 0};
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
		return Hr(0x80004005u); // a failure: dropped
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
		return Hr(0x80004005u);
	}
	long OPENYR_SYSTEM_CALL Remove_Event_Sink(void * sink) override
	{
		Log.push_back("unsink");
		Removed = sink;
		return 0;
	}
	long OPENYR_SYSTEM_CALL Show() override
	{
		Log.push_back("show");
		return Hr(0x80004005u);
	}
	long OPENYR_SYSTEM_CALL Hide() override
	{
		Log.push_back("hide");
		return Hr(0x80004005u);
	}
	long OPENYR_SYSTEM_CALL Set_Option(int value) override
	{
		Log.push_back("option " + std::to_string(value));
		return 0;
	}
	long OPENYR_SYSTEM_CALL Navigate(WideChar const *, int, WideChar const *) override
	{
		Log.push_back("navigate");
		return 0;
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

// VERIFIES 0x773500
// VERIFIES 0x773540
void TestConstructAndDestroy()
{
	auto * const browser = new WebBrowser;
	Check("constructed: one reference, nothing else", browser->RefCount == 1 && browser->Browser == nullptr
		&& !browser->IsShown && browser->Window == nullptr);
	if constexpr (Fixes::Enabled) {
		Check("constructed: the URL empty (FIX WebBrowserUrlUnset)", browser->Url[0] == 0 && browser->Url[0x1FF] == 0);
	}
	// No component: nothing called.
	delete browser;

	// With a component: the sink dropped, shut down, released.
	FakeBrowser component;
	{
		WebBrowser held;
		held.Browser = static_cast<IWOLBrowser *>(&component);
	}
	Check("destroyed: the component let go", component.Log == std::vector<std::string>{"unsink", "shutdown", "release"}
		&& component.Refs == 0);
}

// VERIFIES 0x773450
void TestCreate()
{
	Platform_ClearComClasses();
	Platform_RegisterComClass(WebBrowserIds::Class, &Create_Browser);
	FakeBrowser component;
	made = &component;
	char window = 0;
	LTRBStruct const rect{1, 2, 801, 602};
	WebBrowser * const browser = WebBrowser::Create(&window, &rect);
	Check("create: the object", browser != nullptr && browser->RefCount == 1 && browser->Window == &window
		&& browser->Browser == static_cast<IWOLBrowser *>(&component) && !browser->IsShown && creations == 1);
	Check("create: the component started (failures dropped)",
		component.Log == std::vector<std::string>{"sink", "startup", "option 1"}
			&& component.Sink == static_cast<IWOLBrowserEvent *>(browser) && component.StartWindow == &window
			&& component.StartRect.Left == 1 && component.StartRect.Bottom == 602);
	// The last reference: the object deleted, the component let go.
	component.Log.clear();
	Check("create: released", browser->Release() == 0
		&& component.Log == std::vector<std::string>{"unsink", "shutdown", "release"});

	// No component made: the object still answered.
	made = nullptr;
	WebBrowser * const bare = WebBrowser::Create(&window, &rect);
	Check("create, no component: the object", bare != nullptr && bare->Browser == nullptr && bare->Window == &window
		&& creations == 2);
	delete bare;

	// No class registered: the same.
	Platform_ClearComClasses();
	WebBrowser * const unregistered = WebBrowser::Create(nullptr, &rect);
	Check("create, no class: the object", unregistered != nullptr && unregistered->Browser == nullptr
		&& creations == 2);
	delete unregistered;
}

// VERIFIES 0x773860
// VERIFIES 0x773880
void TestShowHide()
{
	WebBrowser browser;
	browser.Show();
	Check("show, no component: nothing", !browser.IsShown);
	browser.IsShown = true;
	browser.Hide();
	Check("hide, no component: nothing", browser.IsShown);
	FakeBrowser component;
	browser.Browser = static_cast<IWOLBrowser *>(&component);
	browser.IsShown = false;
	browser.Show();
	Check("show: shown (a failure dropped)", browser.IsShown && component.Log == std::vector<std::string>{"show"});
	browser.Hide();
	Check("hide: hidden", !browser.IsShown && component.Log == std::vector<std::string>{"show", "hide"});
	browser.Browser = nullptr;
}

} // namespace

int main()
{
	TestConstructAndDestroy();
	TestCreate();
	TestShowHide();
	Platform_ClearComClasses();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w24u_a_browser_test: all passed\n");
	return 0;
}
