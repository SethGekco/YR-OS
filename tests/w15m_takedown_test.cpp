// The session recorder's take-down (SessionIpb::Take_Down, 0x53E1D0),
// wave 15b, middle range: the recorder set up by hand as the set-up
// (0x53DE00) leaves it (a buffer with its two cursors, a window table from
// operator new, a recording file), the streamer thread stood for by the
// thread shim's handlers and a Sleep handler that says the thread has
// stopped on its third call. Expected values by hand from the disassembly.
#include "audio/audiobuffer.h"
#include "platform/sleep.h"
#include "platform/thread.h"
#include "ui/inputmanagerclass.h"
#include "ui/sessionipb.h"

#include <cstdio>
#include <cstring>
#include <new>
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

struct ThreadLog
{
	std::vector<unsigned> Sleeps;
	int StopRequestAtSleep = -1;
	std::vector<void *> Waited;
	std::vector<unsigned> WaitTimes;
	std::vector<void *> Closed;
	int StoppedAfter = 3;
};

ThreadLog Log;

void InstallThread()
{
	Log = ThreadLog{};
	Platform::SleepHandler = [](unsigned milliseconds) {
		Log.Sleeps.push_back(milliseconds);
		Log.StopRequestAtSleep = SessionIpb::Streamer.StopRequest;
		if (static_cast<int>(Log.Sleeps.size()) == Log.StoppedAfter) {
			SessionIpb::Streamer.Stopped = 1; // the thread ends
		}
	};
	Platform::ThreadWaitHandler = [](void * thread, unsigned milliseconds) -> unsigned {
		Log.Waited.push_back(thread);
		Log.WaitTimes.push_back(milliseconds);
		return 0;
	};
	Platform::ThreadCloseHandler = [](void * thread) -> int {
		Log.Closed.push_back(thread);
		return 1;
	};
}

void RemoveThread()
{
	Platform::SleepHandler = nullptr;
	Platform::ThreadWaitHandler = nullptr;
	Platform::ThreadCloseHandler = nullptr;
}

// The recorder as the set-up leaves it: four window slots (two
// registered), a 64-byte buffer and its cursors.
void SetUp()
{
	using namespace SessionIpb;
	Windows = static_cast<void **>(::operator new(4 * sizeof(void *)));
	static int first;
	static int second;
	Windows[0] = &first;
	Windows[1] = &second;
	Windows[2] = nullptr;
	Windows[3] = nullptr;
	WindowCount = 4;
	RegisteredCount = 2;
	Buffer = AudioBufferTag::Create();
	Buffer->AddItems(1, 64, 0);
	WriteCursor = Buffer->Open(0);
	ReadCursor = Buffer->Open(1);
	Active = 1;
	SectionsMade = 1;
	KeyStateMode = 0;
	File = nullptr;
}

std::string ReadBack(char const * path)
{
	std::FILE * const file = std::fopen(path, "rb");
	if (file == nullptr) {
		return "(none)";
	}
	char bytes[64] = {};
	std::size_t const got = std::fread(bytes, 1, sizeof(bytes), file);
	std::fclose(file);
	return std::string(bytes, got);
}

char const RecordPath[] = "w15mtakedown.rec";

void TestNothingUp()
{
	InstallThread();
	SessionIpb::Active = 0;
	SessionIpb::SectionsMade = 1;
	SessionIpb::RegisteredCount = 3;
	SessionIpb::Take_Down();
	Check("nothing up: the sections gone, nothing else", SessionIpb::SectionsMade == 0 && SessionIpb::Active == 0
		&& SessionIpb::RegisteredCount == 0 && Log.Sleeps.empty() && Log.Waited.empty() && Log.Closed.empty());
	RemoveThread();
}

void TestRecording()
{
	InstallThread();
	SetUp();
	// Recording: five bytes recorded, not written out yet.
	SessionIpb::File = std::fopen(RecordPath, "wb");
	KeyStateMode = 1;
	char recorded[5] = {'a', 'b', 'c', 'd', 'e'};
	Check("recording: five bytes in", SessionIpb::WriteCursor->CopyBytes(recorded, 5) == 5
		&& SessionIpb::ReadCursor->Left() == 5);
	// The streamer thread running, not yet stopped.
	static int thread;
	SessionIpb::StreamerThread = &thread;
	SessionIpb::ThreadRunning = 1;
	SessionIpb::Streamer = SessionIpb::StreamerBlock{};
	SessionIpb::Take_Down();
	Check("recording: written out, the file closed", ReadBack(RecordPath) == "abcde" && SessionIpb::File == nullptr
		&& KeyStateMode == 0);
	Check("recording: the window table gone", SessionIpb::Windows == nullptr && SessionIpb::RegisteredCount == 0);
	// Sleep(0) until the thread says it stopped (the third time), then a
	// five-second wait and the handle closed.
	Check("recording: the thread asked to stop and waited for", SessionIpb::Streamer.StopRequest == 1
		&& Log.StopRequestAtSleep == 1 && Log.Sleeps == std::vector<unsigned>{0, 0, 0}
		&& Log.Waited == std::vector<void *>{&thread} && Log.WaitTimes == std::vector<unsigned>{5000}
		&& Log.Closed == std::vector<void *>{&thread} && SessionIpb::ThreadRunning == 0);
	Check("recording: the buffer gone", SessionIpb::Buffer == nullptr && SessionIpb::WriteCursor == nullptr
		&& SessionIpb::ReadCursor == nullptr);
	Check("recording: down", SessionIpb::Active == 0 && SessionIpb::SectionsMade == 0);
	std::remove(RecordPath);
	RemoveThread();
}

void TestPlayingBack()
{
	InstallThread();
	SetUp();
	// Playing back: nothing is written; the file is closed. A thread that
	// stopped already is not slept for.
	std::FILE * const make = std::fopen(RecordPath, "wb");
	std::fputs("xyz", make);
	std::fclose(make);
	SessionIpb::File = std::fopen(RecordPath, "rb");
	KeyStateMode = 2;
	static int thread;
	SessionIpb::StreamerThread = &thread;
	SessionIpb::ThreadRunning = 1;
	SessionIpb::Streamer = SessionIpb::StreamerBlock{};
	SessionIpb::Streamer.Stopped = 1;
	SessionIpb::Take_Down();
	Check("playing back: the file closed, kept", SessionIpb::File == nullptr && KeyStateMode == 0
		&& ReadBack(RecordPath) == "xyz");
	Check("playing back: no sleep, the wait and the close", Log.Sleeps.empty() && Log.Waited.size() == 1
		&& Log.Closed.size() == 1 && SessionIpb::Active == 0);
	std::remove(RecordPath);

	// Not Active (set up, but cleared): nothing written or closed; the
	// rest taken down all the same.
	SetUp();
	SessionIpb::Active = 0;
	SessionIpb::File = std::fopen(RecordPath, "wb");
	KeyStateMode = 1;
	char recorded[2] = {'q', 'r'};
	SessionIpb::WriteCursor->CopyBytes(recorded, 2);
	SessionIpb::ThreadRunning = 0;
	SessionIpb::Take_Down();
	Check("not active: the file left open, nothing written", SessionIpb::File != nullptr && KeyStateMode == 1);
	Check("not active: the rest down", SessionIpb::Windows == nullptr && SessionIpb::Buffer == nullptr
		&& SessionIpb::WriteCursor == nullptr && SessionIpb::ReadCursor == nullptr && Log.Waited.size() == 1);
	std::fclose(SessionIpb::File);
	SessionIpb::File = nullptr;
	KeyStateMode = 0;
	Check("not active: the file empty", ReadBack(RecordPath).empty());
	std::remove(RecordPath);
	RemoveThread();
}

} // namespace

int main()
{
	// VERIFIES 0x53E1D0
	TestNothingUp();
	TestRecording();
	TestPlayingBack();
	SessionIpb::WindowCount = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
