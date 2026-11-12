// The tool tip manager's constructor, switch and window messages (wave 12b,
// upper range).
// VERIFIES 0x724000
// VERIFIES 0x7241A0
// VERIFIES 0x724200
//
// Expected values by hand from the disassembly. The window timer and the
// cursor are platform/wintimer.h's shim: the test reads what was asked of
// the timer and sets where the cursor is.
#include "platform/wintimer.h"
#include "ui/tooltipmanager.h"

#include <cstdio>
#include <initializer_list>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

// A manager whose tips all have a text, counting MarkToRedraw.
class Tips : public ToolTipManager
{
public:
	explicit Tips(void * window) : ToolTipManager(window) {}
	void MarkToRedraw(ToolTipManagerData & from) override
	{
		++Redraws;
		ToolTipManager::MarkToRedraw(from);
	}
	WideChar const * GetToolTipText(unsigned id) override
	{
		(void)id;
		return Text;
	}
	int Redraws = 0;
	WideChar const * Text = u"Tip";
};

void * const window = reinterpret_cast<void *>(0x1234);

ToolTipManager::WindowMessage Message(unsigned message, unsigned wParam = 0)
{
	ToolTipManager::WindowMessage msg{};
	msg.Window = window;
	msg.Message = message;
	msg.WParam = wParam;
	return msg;
}

void ResetTimer()
{
	Platform::Timer_Running = false;
	Platform::Timer_Window = nullptr;
	Platform::Timer_ID = 0;
	Platform::Timer_Delay = 0;
	Platform::Timer_Sets = 0;
	Platform::Timer_Kills = 0;
}

void TestConstructor()
{
	ToolTipManager tips(window);
	Check("made: the window, no tip, inactive", tips.hWnd == window && tips.CurrentToolTip == nullptr && !tips.IsActive);
	Check("made: delay 1000, life time 10000", tips.ToolTipDelay == 1000 && tips.ToolTipLifeTime == 10000);
	Check("made: no tips, no index", tips.ToolTips.Count == 0 && tips.ToolTips.Items == nullptr
		&& tips.ToolTips.CapacityIncrement == 10 && tips.ToolTipIndex.IndexTable == nullptr
		&& tips.ToolTipIndex.IndexCount == 0 && tips.ToolTipIndex.IndexSize == 0 && !tips.ToolTipIndex.IsSorted
		&& tips.ToolTipIndex.Archive == nullptr);
}

void TestSetState()
{
	ResetTimer();
	Tips tips(window);
	ToolTip tip;
	tips.SetState(false);
	Check("off already: nothing", Platform::Timer_Kills == 0 && !tips.IsActive);
	tips.SetState(true);
	Check("on: active, the timer left alone", tips.IsActive && Platform::Timer_Kills == 0);
	tips.SetState(true);
	Check("on again: nothing", Platform::Timer_Kills == 0);
	Platform::Timer_Set(window, ToolTipManager::TimerID, 1000);
	tips.CurrentToolTip = &tip;
	tips.SetState(false);
	Check("off: the timer stopped, the tip taken away", !tips.IsActive && !Platform::Timer_Running
		&& Platform::Timer_Kills == 1 && tips.Redraws == 1 && tips.CurrentToolTip == nullptr);
	tips.SetState(true);
	tips.SetState(false);
	Check("off without a tip: the timer only", Platform::Timer_Kills == 2 && tips.Redraws == 1);
}

void TestMessages()
{
	ResetTimer();
	Tips tips(window);
	ToolTip tip;
	tip.GadgetID = 5;
	tip.Bounds = RectangleStruct{10, 20, 30, 40};
	tips.ToolTips.AddItem(&tip);

	// Inactive: nothing.
	ToolTipManager::WindowMessage move = Message(0x200);
	tips.ProcessMessage(&move);
	Check("inactive: nothing", Platform::Timer_Sets == 0 && Platform::Timer_Kills == 0);
	tips.SetState(true);

	// A move starts the delay; a tip on screen goes.
	tips.ProcessMessage(&move);
	Check("move: the delay timer", Platform::Timer_Running && Platform::Timer_ID == ToolTipManager::TimerID
		&& Platform::Timer_Window == window && Platform::Timer_Delay == 1000 && Platform::Timer_Kills == 1);
	tips.CurrentToolTip = &tip;
	tips.ProcessMessage(&move);
	Check("move: a shown tip goes", tips.CurrentToolTip == nullptr && tips.Redraws == 1);

	// Another timer's message: nothing.
	ToolTipManager::WindowMessage other = Message(0x113, 7);
	int const kills = Platform::Timer_Kills;
	tips.ProcessMessage(&other);
	Check("another timer: nothing", Platform::Timer_Kills == kills && Platform::Timer_Running);

	// The delay is over with the cursor over the tip: shown for its life time.
	Platform::Cursor_ScreenPosition = Point2D{40, 60}; // both far edges count
	ToolTipManager::WindowMessage timer = Message(0x113, ToolTipManager::TimerID);
	tips.ProcessMessage(&timer);
	Check("delay over: the tip under the cursor", tips.CurrentToolTip == &tip && tips.CurrentMousePosition.X == 40
		&& tips.CurrentMousePosition.Y == 60);
	Check("delay over: shown where the mouse is", tips.CurrentToolTipData.Dimension.X == 40
		&& tips.CurrentToolTipData.Dimension.Y == 60 && tips.CurrentToolTipData.HelpText[0] == u'T');
	Check("delay over: the life time runs", Platform::Timer_Running && Platform::Timer_Delay == 10000);

	// The life time is over: the tip goes, no new timer.
	int const sets = Platform::Timer_Sets;
	tips.ProcessMessage(&timer);
	Check("life time over: the tip goes", tips.CurrentToolTip == nullptr && tips.Redraws == 2
		&& !Platform::Timer_Running && Platform::Timer_Sets == sets);

	// The delay over the empty desk: no tip, no timer.
	Platform::Cursor_ScreenPosition = Point2D{41, 60};
	tips.ProcessMessage(&timer);
	Check("delay over, nothing there: no tip, no timer", tips.CurrentToolTip == nullptr
		&& Platform::Timer_Sets == sets && tips.CurrentMousePosition.X == 41);

	// A tip without text is not shown.
	Platform::Cursor_ScreenPosition = Point2D{10, 20};
	tips.Text = nullptr;
	tips.ProcessMessage(&timer);
	Check("no text: no tip, no timer", tips.CurrentToolTip == nullptr && Platform::Timer_Sets == sets);
	tips.Text = u"Tip";

	// No delay, or the debug switch: a move looks at once.
	tips.ToolTipDelay = 0;
	tips.ProcessMessage(&move);
	Check("no delay: shown on the move", tips.CurrentToolTip == &tip && Platform::Timer_Delay == 10000
		&& Platform::Timer_Sets == sets + 1);
	tips.ToolTipDelay = 1000;
	ToolTipManager::DebugCellTips = true;
	Platform::Cursor_ScreenPosition = Point2D{9, 20};
	tips.ProcessMessage(&move);
	Check("debug switch: looked at once, nothing there", tips.CurrentToolTip == nullptr
		&& Platform::Timer_Sets == sets + 1 && tips.Redraws == 2);
	ToolTipManager::DebugCellTips = false;

	// The buttons stop the timer and take the tip away; other messages do
	// nothing.
	for (unsigned button : {0x201u, 0x202u, 0x204u, 0x205u, 0x207u, 0x208u}) {
		Platform::Timer_Set(window, ToolTipManager::TimerID, 1000);
		tips.CurrentToolTip = &tip;
		int const redraws = tips.Redraws;
		ToolTipManager::WindowMessage press = Message(button);
		tips.ProcessMessage(&press);
		Check("a button: the timer stops, the tip goes", !Platform::Timer_Running && tips.CurrentToolTip == nullptr
			&& tips.Redraws == redraws + 1);
	}
	for (unsigned ignored : {0x203u, 0x206u, 0x100u, 0x112u, 0x209u}) {
		Platform::Timer_Set(window, ToolTipManager::TimerID, 1000);
		tips.CurrentToolTip = &tip;
		ToolTipManager::WindowMessage msg = Message(ignored);
		tips.ProcessMessage(&msg);
		Check("other messages: nothing", Platform::Timer_Running && tips.CurrentToolTip == &tip);
	}
	tips.CurrentToolTip = nullptr;
	tips.ToolTips.Clear();
}

} // namespace

int main()
{
	TestConstructor();
	TestSetState();
	TestMessages();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
