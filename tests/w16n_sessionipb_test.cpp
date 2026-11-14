// The session recorder's set-up (SessionIpb::Set_Up, 0x53DE00) and the
// thread timing block it fills (0x403820 .. 0x403920), wave 16a network
// pass, with the streamer thread stood for by the thread shim's handlers
// (no thread runs) and a Sleep handler that says the thread has stopped.
// The streamer thread's routine (0x53E070, not in the ledger) is run on
// this thread until the Sleep handler asks it to stop. Expected values by
// hand from the disassembly.
// VERIFIES 0x403820
// VERIFIES 0x403870
// VERIFIES 0x4038A0
// VERIFIES 0x4038C0
// VERIFIES 0x403920
// VERIFIES 0x53DE00
#include "audio/audiobuffer.h"
#include "game/globals.h"
#include "platform/sleep.h"
#include "platform/thread.h"
#include "ui/inputmanagerclass.h"
#include "ui/sessionipb.h"

#include <cstdio>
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

using SessionIpb::ThreadTimingType;

void TestTiming()
{
	ThreadTimingType timing;
	timing.Expected = 1;
	timing.Peak = 2;
	timing.PeakLimit = 77;
	timing.Rounds = 3;
	timing.Overruns = 4;
	timing.Unknown38 = 5;
	timing.Unknown54 = 6;
	timing.Init();
	Check("Init", timing.Expected == 0 && timing.Peak == 0 && timing.Rounds == 0 && timing.Overruns == 0
		&& timing.Unknown38 == 0 && timing.Unknown54 == 0 && timing.Unknown40 == 5000);
	Check("Init: the peak limit kept", timing.PeakLimit == 77);
	timing.Set_Interval(100);
	Check("Set_Interval", timing.Expected == 100 && timing.Threshold == 100 && timing.PeakLimit == 1000);
	timing.Set_Threshold(400);
	timing.Set_Peak_Limit(400);
	Check("Set_Threshold and Set_Peak_Limit", timing.Threshold == 400 && timing.PeakLimit == 400
		&& timing.Expected == 100);

	timing.Update(100);
	Check("Update: the first round", timing.Delta == 100 && timing.Peak == 100 && timing.Longest == 100
		&& timing.Overruns == 0 && timing.Rounds == 1 && timing.Last == 100);
	timing.Update(600);
	Check("Update: an overrun", timing.Delta == 500 && timing.Peak == 500 && timing.Longest == 500
		&& timing.Overruns == 1 && timing.Rounds == 2);
	timing.Update(650);
	Check("Update: a peak over the limit starts again", timing.Delta == 50 && timing.Peak == 50
		&& timing.Longest == 500 && timing.Overruns == 1 && timing.Rounds == 3);
	timing.Update(0x100000000ull + 650);
	Check("Update: 64-bit", timing.Delta == 0x100000000ull && timing.Peak == 0x100000000ull
		&& timing.Longest == 0x100000000ull && timing.Overruns == 2 && timing.Last == 0x100000000ull + 650);
}

struct ThreadLog
{
	unsigned StackSize = 0;
	unsigned (*Routine)(void *) = nullptr;
	void * Parameter = nullptr;
	unsigned Flags = 99;
	int Priority = -1;
	void * PriorityThread = nullptr;
	int Waited = 0;
	int Closed = 0;
	int Sleeps = 0;
};

ThreadLog Log;
int threadStandIn = 0;
void * createAnswer = &threadStandIn;
int priorityAnswer = 1;

void InstallThread()
{
	Log = ThreadLog{};
	Platform::ThreadCreateHandler = [](unsigned stackSize, unsigned (*routine)(void *), void * parameter,
										unsigned flags, unsigned * threadId) -> void * {
		Log.StackSize = stackSize;
		Log.Routine = routine;
		Log.Parameter = parameter;
		Log.Flags = flags;
		*threadId = 77;
		return createAnswer;
	};
	Platform::ThreadPriorityHandler = [](void * thread, int priority) -> int {
		Log.PriorityThread = thread;
		Log.Priority = priority;
		return priorityAnswer;
	};
	Platform::ThreadWaitHandler = [](void *, unsigned) -> unsigned {
		++Log.Waited;
		return 0;
	};
	Platform::ThreadCloseHandler = [](void *) -> int {
		++Log.Closed;
		return 1;
	};
	// The thread ends as soon as it is waited for.
	Platform::SleepHandler = [](unsigned) {
		++Log.Sleeps;
		SessionIpb::Streamer.Stopped = 1;
	};
}

void RemoveThread()
{
	Platform::ThreadCreateHandler = nullptr;
	Platform::ThreadPriorityHandler = nullptr;
	Platform::ThreadWaitHandler = nullptr;
	Platform::ThreadCloseHandler = nullptr;
	Platform::SleepHandler = nullptr;
}

void TestSetUp()
{
	using namespace SessionIpb;
	InstallThread();
	char window = 0;
	Game::hWnd = &window;
	RecordedKeyStates[7] = 0x1234;
	Check("Set_Up: no windows", Set_Up(0, 0x4000) == 0 && SectionsMade == 0 && Log.Routine == nullptr
		&& Active == 0);

	Check("Set_Up", Set_Up(3, 0x100) == 1);
	Check("Set_Up: the thread", Log.StackSize == 0x1000 && Log.Routine == Streamer_Thread
		&& Log.Parameter == &Streamer && Log.Flags == 0 && StreamerThread == &threadStandIn
		&& StreamerThreadID == 77 && ThreadRunning == 1 && Log.Priority == 2 && Log.PriorityThread == &threadStandIn);
	Check("Set_Up: the streamer block", Streamer.Interval == 100 && Streamer.Unknown14 == 0 && Streamer.Rounds == 0
		&& Streamer.StopRequest == 0 && Streamer.Stopped == 0 && Streamer.Started == 0);
	Check("Set_Up: its timing", Streamer.Timing.Expected == 100 && Streamer.Timing.Threshold == 400
		&& Streamer.Timing.PeakLimit == 400 && Streamer.Timing.Unknown40 == 5000);
	Check("Set_Up: the buffer, at least 0x2800 bytes", Buffer != nullptr && Buffer->GetTotalSize() == 0x2800
		&& WriteCursor != nullptr && ReadCursor != nullptr && WriteCursor != ReadCursor);
	Check("Set_Up: active, the window registered", Active == 1 && SectionsMade == 1 && WindowCount == 3
		&& Windows[0] == &window && Windows[1] == nullptr && Windows[2] == nullptr && RegisteredCount == 1);
	Check("Set_Up: the key states cleared", RecordedKeyStates[7] == 0);
	Take_Down();
	Check("Take_Down after", Buffer == nullptr && ThreadRunning == 0 && Log.Waited == 1 && Log.Closed == 1
		&& Windows == nullptr && Active == 0);

	Log = ThreadLog{};
	Game::hWnd = nullptr;
	Check("Set_Up: a larger buffer, no window", Set_Up(2, 0x3000) == 1 && Buffer->GetTotalSize() == 0x3000
		&& RegisteredCount == 0 && Windows[0] == nullptr);
	Take_Down();

	Log = ThreadLog{};
	createAnswer = nullptr;
	Check("Set_Up: no thread", Set_Up(2, 0x3000) == 0 && ThreadRunning == 0 && Buffer == nullptr
		&& Windows == nullptr && Log.Priority == -1 && SectionsMade == 0 && Active == 0);
	createAnswer = &threadStandIn;

	Log = ThreadLog{};
	priorityAnswer = 0;
	Check("Set_Up: the priority not set", Set_Up(2, 0x3000) == 0 && Buffer == nullptr && ThreadRunning == 0
		&& Log.Waited == 1 && Log.Closed == 1 && Streamer.StopRequest == 1 && Active == 0);
	priorityAnswer = 1;
	RemoveThread();
}

SessionIpb::StreamerBlock * running = nullptr;
std::vector<unsigned> sleeps;
unsigned long long audioClock = 0;

void TestStreamerThread()
{
	using namespace SessionIpb;
	StreamerBlock block;
	block.Interval = 30;
	block.Timing.Set_Interval(30);
	running = &block;
	sleeps.clear();
	audioClock = 0;
	Game::AudioGetTimeCallback = []() -> unsigned long long {
		audioClock += 40;
		return audioClock;
	};
	Platform::SleepHandler = [](unsigned milliseconds) {
		sleeps.push_back(milliseconds);
		if (sleeps.size() == 3) {
			running->StopRequest = 1;
		}
	};
	Check("Streamer_Thread: answers 0", Streamer_Thread(&block) == 0);
	Check("Streamer_Thread: three rounds", block.Started == 1 && block.Stopped == 1 && block.Rounds == 3
		&& sleeps == std::vector<unsigned>{30, 30, 30});
	Check("Streamer_Thread: timed on the audio clock", block.Timing.Rounds == 3 && block.Timing.Last == 120
		&& block.Timing.Delta == 40 && block.Timing.Overruns == 3);
	StreamerBlock stopped;
	stopped.StopRequest = 1;
	Check("Streamer_Thread: asked to stop before it starts", Streamer_Thread(&stopped) == 0 && stopped.Started == 1
		&& stopped.Stopped == 1 && stopped.Rounds == 0);
	Platform::SleepHandler = nullptr;
	Game::AudioGetTimeCallback = nullptr;
}

} // namespace

int main()
{
	TestTiming();
	TestSetUp();
	TestStreamerThread();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
