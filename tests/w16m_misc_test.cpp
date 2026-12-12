// Small conversions of wave 16b, middle range: the main loop's flag
// (Game::IsInMainLoop), the stopwatch reading (TickStopwatch::Value) and
// the ion blast list's RemoveItem. Expected values by hand.
#include "game/mainloop.h"
#include "ionblast/ionblastclass.h"
#include "messagelist/messagelistclass.h"
#include "runtime/systemtimer.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestMainLoopFlag()
{
	Check("IsInMainLoop: clear at start", !Game::IsInMainLoop());
	Game::EnterMainLoop();
	Check("IsInMainLoop: set", Game::IsInMainLoop() && Game::InMainLoop);
	Game::LeaveMainLoop();
	Check("IsInMainLoop: cleared", !Game::IsInMainLoop());
}

void TestStopwatch()
{
	TickStopwatch watch{-1, {}, 42};
	Check("Value: standing, the gathered ticks", watch.Value() == 42);
	watch.Started = static_cast<int>(SystemTimer::GetTime());
	int const running = watch.Value() - 42;
	Check("Value: running, the ticks since the start added", running >= 0 && running <= 2);
	watch.Started -= 100;
	int const later = watch.Value() - 42;
	Check("Value: 100 ticks ago", later >= 100 && later <= 102);
}

void TestRemoveItem()
{
	DynamicVectorClass<IonBlastClass *> list;
	IonBlastClass * const a = reinterpret_cast<IonBlastClass *>(0x10);
	IonBlastClass * const b = reinterpret_cast<IonBlastClass *>(0x20);
	IonBlastClass * const c = reinterpret_cast<IonBlastClass *>(0x30);
	list.AddItem(a);
	list.AddItem(b);
	list.AddItem(c);
	Check("RemoveItem: the first, the rest down one", list.RemoveItem(0) && list.Count == 2 && list.Items[0] == b
		&& list.Items[1] == c && list.Items[2] == c);
	Check("RemoveItem: past the count", !list.RemoveItem(2) && list.Count == 2);
	Check("RemoveItem: the last", list.RemoveItem(1) && list.Count == 1 && list.Items[0] == b);
}

} // namespace

int main()
{
	// VERIFIES 0x55CBF0
	TestMainLoopFlag();
	// VERIFIES 0x5F1390
	TestStopwatch();
	// VERIFIES 0x53DDA0
	TestRemoveItem();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
