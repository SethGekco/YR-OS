// The stream service: its start, its thread's rounds (Service_Thread,
// 0x407680, called directly: not in the ledger), its stop, and the sound
// system's shutdown that ends with it (wave 20a). Expected values worked
// out by hand from the pseudocode and the disassembly: the service sleeps
// Interval (1000) a round, its timing expects that with a threshold and
// peak limit of 4 x 1000; a stream reading in (flag 4) loses the flag when
// nothing is left to read, at the end of its file (2) or on an error (0).
// The shutdown's order is traced through the drivers' calls.
// VERIFIES 0x407550
// VERIFIES 0x407680
// VERIFIES 0x407780
// VERIFIES 0x406D40
#include "audio/audiobuffer.h"
#include "audio/audiocontroller.h"
#include "audio/audioidxdata.h"
#include "audio/audiostream.h"
#include "audio/voxclass.h"
#include "file/ramfileclass.h"
#include "game/globals.h"
#include "mix/mixfileclass.h"
#include "platform/sleep.h"
#include "platform/thread.h"

#include <cstdio>
#include <initializer_list>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::string calls;

unsigned long long Now = 0;
unsigned long long Clock()
{
	return Now;
}

char ThreadStandIn = 0;

// The thread calls, recorded.
unsigned CreatedStack = 0;
unsigned (*CreatedRoutine)(void *) = nullptr;
void * CreatedParameter = nullptr;
unsigned CreatedFlags = 99;
unsigned * CreatedId = nullptr;
void * PriorityThread = nullptr;
int PriorityAsked = 0;
int PriorityAnswer = 1;

// The system made no thread (CreateThread's null): the host's default,
// a handler on Windows, where the default makes a real one.
void * NoThread(unsigned, unsigned (*)(void *), void *, unsigned, unsigned *)
{
	return nullptr;
}

void * CreateThread(unsigned stackSize, unsigned (*routine)(void *), void * parameter, unsigned flags, unsigned * threadId)
{
	CreatedStack = stackSize;
	CreatedRoutine = routine;
	CreatedParameter = parameter;
	CreatedFlags = flags;
	CreatedId = threadId;
	*threadId = 77;
	return &ThreadStandIn;
}

int SetPriority(void * thread, int priority)
{
	PriorityThread = thread;
	PriorityAsked = priority;
	return PriorityAnswer;
}

unsigned WaitThread(void * thread, unsigned milliseconds)
{
	calls += (thread == &ThreadStandIn && milliseconds == 5000) ? 'W' : 'w';
	return 0;
}

int CloseThread(void * thread)
{
	calls += thread == &ThreadStandIn ? 'T' : 't';
	return 1;
}

// A memory file that notes whether the audio-file flag was up while it was
// read, and can fail (-1) instead.
class WatchedFile : public RAMFileClass
{
public:
	WatchedFile(void * buffer, int length, bool fail) : RAMFileClass(buffer, length), Fail(fail)
	{
		Open(FileAccessMode::Read);
	}
	int ReadBytes(void * buffer, int count) override
	{
		++Reads;
		FlagUp = FlagUp && Unsorted::IsReadingAudioFile;
		if (Fail) {
			return -1;
		}
		return RAMFileClass::ReadBytes(buffer, count);
	}
	bool Fail = false;
	bool FlagUp = true;
	int Reads = 0;
};

char Bytes[100] = {};

// A stream reading `fileBytes` bytes (or failing) into a buffer of `room`
// bytes, with `dataLeft` still to read; flag 4 when `reading`.
AudioStream * MakeStream(int room, int fileBytes, int dataLeft, bool reading, bool fail, WatchedFile ** file)
{
	AudioStream * const stream = new AudioStream;
	stream->InitNode();
	stream->Buffer = AudioBufferTag::Create();
	stream->Buffer->AddItems(1, room, 0);
	stream->In = stream->Buffer->Open(0);
	*file = new WatchedFile(Bytes, fileBytes, fail);
	stream->File = *file;
	stream->DataLeft = dataLeft;
	stream->Flags = reading ? 4u : 0u;
	AudioStream::List.AddTail(stream);
	return stream;
}

void TestStartService()
{
	// Whatever the block held before is cleared.
	AudioStream::ServiceState.StopRequest = 1;
	AudioStream::ServiceState.Stopped = 1;
	AudioStream::ServiceState.Started = 1;
	AudioStream::ServiceState.Rounds = 9;
	AudioStream::ServiceState.Interval = 5;
	AudioStream::ListReady = 0;
	AudioStream::ServiceRunning = 0;

	// No thread made: 0, nothing marked ready.
	Platform::ThreadCreateHandler = NoThread;
	Check("start, no thread: 0", AudioStream::StartService() == 0);
	Check("start, no thread: not ready, not running", AudioStream::ListReady == 0 && AudioStream::ServiceRunning == 0
		&& AudioStream::ServiceThread == nullptr);
	Check("start: the block cleared", AudioStream::ServiceState.StopRequest == 0
		&& AudioStream::ServiceState.Stopped == 0 && AudioStream::ServiceState.Started == 0
		&& AudioStream::ServiceState.Rounds == 0 && AudioStream::ServiceState.Interval == 1000);
	SessionIpb::ThreadTimingType const & timing = AudioStream::ServiceState.Timing;
	Check("start: timing 1000, threshold and peak limit 4000", timing.Expected == 1000 && timing.Threshold == 4000
		&& timing.PeakLimit == 4000 && timing.Unknown40 == 5000 && timing.Rounds == 0);
	Check("start: an empty list", AudioStream::List.Next == &AudioStream::List && AudioStream::List.Count() == 0);

	// A thread: 0x1000 bytes of stack, Service_Thread on the block, priority
	// 2. A failed SetThreadPriority only writes a debug line.
	Platform::ThreadCreateHandler = CreateThread;
	Platform::ThreadPriorityHandler = SetPriority;
	PriorityAnswer = 0;
	Check("start: 1", AudioStream::StartService() == 1);
	Check("start: the thread asked for", CreatedStack == 0x1000 && CreatedRoutine == &AudioStream::Service_Thread
		&& CreatedParameter == &AudioStream::ServiceState && CreatedFlags == 0
		&& CreatedId == &AudioStream::ServiceThreadID && AudioStream::ServiceThreadID == 77);
	Check("start: its handle kept, priority 2", AudioStream::ServiceThread == &ThreadStandIn
		&& PriorityThread == &ThreadStandIn && PriorityAsked == 2);
	Check("start: running and ready", AudioStream::ServiceRunning == 1 && AudioStream::ListReady == 1);
	Platform::ThreadCreateHandler = nullptr;
	Platform::ThreadPriorityHandler = nullptr;
	PriorityAnswer = 1;
}

int Sleeps = 0;
unsigned SleptFor = 0;

void TestServiceThread()
{
	AudioStream::ServiceBlock & block = AudioStream::ServiceState;

	// Asked to stop before it starts: started and stopped at once.
	block.StopRequest = 1;
	block.Stopped = 0;
	block.Started = 0;
	Sleeps = 0;
	Platform::SleepHandler = [](unsigned) { ++Sleeps; };
	Check("thread, stop asked: 0", AudioStream::Service_Thread(&block) == 0);
	Check("thread, stop asked: started, stopped, no round", block.Started == 1 && block.Stopped == 1
		&& block.Rounds == 0 && Sleeps == 0 && block.Timing.Rounds == 0);
	block.StopRequest = 0;

	// Two rounds; the second sleep asks it to stop. The clock moves on by
	// the sleep.
	WatchedFile * fileA = nullptr;
	WatchedFile * fileB = nullptr;
	WatchedFile * fileC = nullptr;
	WatchedFile * fileD = nullptr;
	WatchedFile * fileE = nullptr;
	AudioStream * const a = MakeStream(4, 100, 10, true, false, &fileA);  // no room for all: keeps reading
	AudioStream * const b = MakeStream(16, 100, 10, false, false, &fileB); // not reading
	AudioStream * const c = MakeStream(16, 6, 6, true, false, &fileC);    // reads all that is left
	AudioStream * const d = MakeStream(16, 3, 10, true, false, &fileD);   // the file ends first (2)
	AudioStream * const e = MakeStream(16, 100, 10, true, true, &fileE);  // an error (0)
	auto const savedClock = Game::AudioGetTimeCallback;
	Game::AudioGetTimeCallback = Clock;
	Now = 5000;
	Sleeps = 0;
	Platform::SleepHandler = [](unsigned milliseconds) {
		SleptFor = milliseconds;
		Now += milliseconds;
		if (++Sleeps == 2) {
			AudioStream::ServiceState.StopRequest = 1;
		}
	};
	Unsorted::IsReadingAudioFile = false;
	Check("thread, two rounds: 0", AudioStream::Service_Thread(&block) == 0);
	Check("thread: two rounds, Interval each", block.Rounds == 2 && Sleeps == 2 && SleptFor == 1000 && block.Stopped == 1);
	// Round 1 at 5000 (5000 since 0: over the 4000 threshold), round 2 at
	// 6000 (1000).
	Check("thread: the timing", block.Timing.Rounds == 2 && block.Timing.Last == 6000 && block.Timing.Delta == 1000
		&& block.Timing.Longest == 5000 && block.Timing.Overruns == 1);
	Check("thread: no room: 4 of 10 read, still reading", a->DataLeft == 6 && (a->Flags & 4) != 0 && fileA->Reads == 1);
	Check("thread: not reading: untouched", b->DataLeft == 10 && fileB->Reads == 0);
	Check("thread: all read: done", c->DataLeft == 0 && (c->Flags & 4) == 0);
	Check("thread: the file ended: done", d->DataLeft == 7 && (d->Flags & 4) == 0);
	Check("thread: an error: done, nothing taken off", e->DataLeft == 10 && (e->Flags & 4) == 0 && fileE->Reads == 1);
	Check("thread: the audio-file flag up while reading, down after", fileA->FlagUp && fileC->FlagUp && fileD->FlagUp
		&& fileE->FlagUp && !Unsorted::IsReadingAudioFile);
	Game::AudioGetTimeCallback = savedClock;
	Platform::SleepHandler = nullptr;
}

void DriverStop(AudioChannelTag * channel)
{
	calls += 'S';
	channel->Flags &= ~5u;
}
void DriverLock(AudioChannelTag *) { calls += 'L'; }
void DriverUnlock(AudioChannelTag *) { calls += 'U'; }
int DriverClose(AudioChannelTag *)
{
	calls += 'C';
	return 0;
}

AudioDriverTag ChannelDriver;

void TestStopService()
{
	ChannelDriver.Stop = DriverStop;
	ChannelDriver.Lock = DriverLock;
	ChannelDriver.Unlock = DriverUnlock;
	ChannelDriver.Close = DriverClose;
	Platform::ThreadWaitHandler = WaitThread;
	Platform::ThreadCloseHandler = CloseThread;

	// Not ready: nothing at all.
	AudioStream::ListReady = 0;
	AudioStream::ServiceRunning = 1;
	AudioStream::ServiceState.StopRequest = 0;
	calls.clear();
	AudioStream::StopService();
	Check("stop, not ready: nothing", calls.empty() && AudioStream::ServiceRunning == 1
		&& AudioStream::ServiceState.StopRequest == 0 && AudioStream::List.Count() == 5);

	// Ready and running: asked to stop, waited for (two Sleep(0) until it
	// says it stopped), then the thread waited for and closed. Every
	// stream is destroyed; a stream that is not busy has its channel
	// halted first (and Destroy halts it again), a busy one not.
	AudioChannelTag playing;
	playing.Driver = &ChannelDriver;
	playing.Flags = 1;
	AudioChannelTag held;
	held.Driver = &ChannelDriver;
	held.Flags = 1;
	AudioStream * const first = static_cast<AudioStream *>(AudioListNode::First(&AudioStream::List));
	AudioStream * const second = static_cast<AudioStream *>(AudioListNode::Next_(first));
	first->Channel = &playing;
	second->Channel = &held;
	second->Busy = 1;
	AudioStream::ListReady = 1;
	AudioStream::ServiceRunning = 1;
	AudioStream::ServiceThread = &ThreadStandIn;
	AudioStream::ServiceState.Stopped = 0;
	Sleeps = 0;
	Platform::SleepHandler = [](unsigned milliseconds) {
		calls += milliseconds == 0 ? 'z' : 'Z';
		if (++Sleeps == 2) {
			AudioStream::ServiceState.Stopped = 1;
		}
	};
	calls.clear();
	AudioStream::StopService();
	// zz: waiting; WT: the thread; LSU: the first stream's channel halted,
	// LU: halted again by Destroy (no longer playing); the busy stream's
	// channel is not touched.
	Check("stop: the order", calls == "zzWTLSULU");
	Check("stop: asked, no longer running", AudioStream::ServiceState.StopRequest == 1
		&& AudioStream::ServiceRunning == 0);
	Check("stop: every stream destroyed", AudioStream::List.Count() == 0 && AudioStream::List.Next == &AudioStream::List);
	Check("stop: not ready", AudioStream::ListReady == 0);
	Check("stop: the busy stream's channel still playing", held.Flags == 1);

	// Ready but not running: the streams only.
	AudioStream::ListReady = 1;
	calls.clear();
	AudioStream::StopService();
	Check("stop, not running: no thread calls", calls.empty() && AudioStream::ListReady == 0);

	Platform::SleepHandler = nullptr;
}

// The shutdown: a device with a channel of group 1 and one of group 2, the
// index, both mix files, the stream service running (already stopped),
// the mixer started.
int DeviceStart(AudioDeviceTag *)
{
	return 0;
}
void DeviceStop(AudioDeviceTag *) { calls += 'D'; }
void NodeClose(AudioDriverNodeTag *) { calls += 'N'; }

int MixesDeleted = 0;
class CountedMix : public MixFileClass
{
public:
	~CountedMix() override { ++MixesDeleted; }
};

void TestShutDown()
{
	AudioDeviceDriverTag deviceDriver;
	deviceDriver.StartDevice = DeviceStart;
	deviceDriver.StopDevice = DeviceStop;
	deviceDriver.Close = NodeClose;
	AudioDriverNodeTag * const node = new AudioDriverNodeTag; // CloseDriver deletes it
	node->InitNode();
	node->Driver = &deviceDriver;
	node->Opened = 1;
	Audio::Drivers.InitHead();
	Audio::Drivers.AddTail(node);
	Audio::Devices.InitHead();
	Audio::MixerStarted = 1;
	AudioDeviceTag * const device = AudioDeviceTag::Create(0, nullptr);
	Check("shutdown: a device", device != nullptr);
	if (device == nullptr) {
		return;
	}
	AudioChannelTag * const one = new AudioChannelTag; // Free deletes them
	AudioChannelTag * const two = new AudioChannelTag;
	for (AudioChannelTag * channel : {one, two}) {
		channel->InitNode();
		channel->Driver = &ChannelDriver;
		channel->Device = device;
		channel->Flags = 1;
		device->Channels.AddTail(channel);
		++device->ChannelCount;
	}
	one->Group = 1;
	two->Group = 2;
	Audio::Device = device;
	Audio::SoundIndex = new AudioIDXData;
	MixesDeleted = 0;
	Audio::AudioMix = new CountedMix;
	Audio::ThemeMix = new CountedMix;
	AudioEventTag::List.InitHead();
	AudioEventClassTag::List.InitHead();
	AudioController::SystemStarted = 1;
	AudioEventTag::Ready = 1;
	AudioStream::List.InitHead();
	AudioStream::ListReady = 1;
	AudioStream::ServiceRunning = 1;
	AudioStream::ServiceThread = &ThreadStandIn;
	AudioStream::ServiceState.Stopped = 1;
	calls.clear();
	Audio::ShutDown();
	// LSU: group 1 halted (HaltChannels(1)); WT: the stream service
	// stopped; LUC: channel one freed by the device's Close (no longer
	// playing), LSUC: channel two (still playing), D: the device stopped;
	// N: the driver node closed by StopMixer, last.
	Check("shutdown: the order", calls == "LSUWTLUCLSUCDN");
	Check("shutdown: the sound system stopped", AudioController::SystemStarted == 0 && AudioEventTag::Ready == 0);
	Check("shutdown: the index deleted", Audio::SoundIndex == nullptr);
	Check("shutdown: both mix files deleted", MixesDeleted == 2 && Audio::AudioMix == nullptr
		&& Audio::ThemeMix == nullptr);
	Check("shutdown: the device closed and forgotten", Audio::Device == nullptr && Audio::Devices.Count() == 0);
	Check("shutdown: the mixer stopped", Audio::MixerStarted == 0 && Audio::Drivers.Count() == 0);
	Check("shutdown: the stream service stopped", AudioStream::ListReady == 0 && AudioStream::ServiceRunning == 0);

	// Again with nothing left: nothing called.
	calls.clear();
	Audio::ShutDown();
	Check("shutdown again: nothing", calls.empty() && Audio::Device == nullptr);

	Platform::ThreadWaitHandler = nullptr;
	Platform::ThreadCloseHandler = nullptr;
}

} // namespace

int main()
{
	TestStartService();
	TestServiceThread();
	TestStopService();
	TestShutDown();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
