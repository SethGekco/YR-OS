// The mixer's rings and the sound system's clocks (wave 18, lower range):
// channels joining and leaving their device, events given back, ended and
// made by name, the mixer's start, the millisecond clock and the clock's
// installation.
//
// Expected values by hand from the disassembly. The device's channel
// driver is a table of the test's functions that count what they are
// asked; the events come out of a pool of the test's. The sample picker
// runs with the global generator switched off (Disabled: every pick is
// the range's low end) but for one case that only checks that every
// sample comes out once. The millisecond
// clock reads the host's clock (platform/time.h), so its low word is only
// checked to lie between two readings taken around it; the performance
// counter is the test's (platform/perfcounter.h handlers).
// VERIFIES 0x402860
// VERIFIES 0x4093C0
// VERIFIES 0x4028B0
// VERIFIES 0x402550
// VERIFIES 0x4034B0
// VERIFIES 0x403530
// VERIFIES 0x404DD0
// VERIFIES 0x405580
// VERIFIES 0x406670
// VERIFIES 0x402940
// VERIFIES 0x4093F0
// VERIFIES 0x409360
// VERIFIES 0x404BB0
// VERIFIES 0x4036F0
#include "audio/audiocontroller.h"
#include "game/game.h"
#include "game/globals.h"
#include "platform/perfcounter.h"
#include "platform/time.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"

#include <algorithm>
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

std::vector<std::string> calls;
int openAnswer = 0;
int opened = 0;
int closed = 0;

AudioDriverTag MakeDriver()
{
	AudioDriverTag driver;
	driver.Open = [](AudioChannelTag *) {
		++opened;
		return openAnswer;
	};
	driver.Close = [](AudioChannelTag *) {
		++closed;
		return 0;
	};
	driver.Lock = [](AudioChannelTag *) { calls.push_back("lock"); };
	driver.Unlock = [](AudioChannelTag *) { calls.push_back("unlock"); };
	return driver;
}

int RingCount(AudioListNode const & head)
{
	return head.Count();
}

void TestChannels()
{
	AudioDriverTag driver = MakeDriver();
	static AudioDeviceTag device;
	device.Channels.InitHead();
	device.ChannelDriver = &driver;
	device.unknown_104 = 0;

	// AddChannel: at the end of the ring, the device its own, counted, the
	// busy count back where it was.
	AudioChannelTag first;
	first.InitNode();
	AudioChannelTag second;
	second.InitNode();
	device.AddChannel(&first);
	device.AddChannel(&second);
	Check("add: two in the ring, in order", RingCount(device.Channels) == 2 && device.Channels.Next == &first
		&& first.Next == &second);
	Check("add: the device and the count", first.Device == &device && second.Device == &device
		&& device.ChannelCount == 2 && device.unknown_104 == 0);
	// A busy count of 3 is back at 3; one of -2 comes out at 0 (held there).
	AudioChannelTag third;
	third.InitNode();
	device.unknown_104 = 3;
	device.AddChannel(&third);
	Check("add: busy 3 kept", device.unknown_104 == 3 && device.ChannelCount == 3);
	third.Remove();
	device.ChannelCount = 2;
	device.unknown_104 = -2;
	device.AddChannel(&third);
	Check("add: busy below 0 held at 0", device.unknown_104 == 0);

	// LeaveDevice: out of the ring, one less; the busy count as for add.
	second.LeaveDevice();
	Check("leave: out, linked to itself", RingCount(device.Channels) == 2 && second.Next == &second
		&& second.Prev == &second && device.Channels.Next == &first && first.Next == &third);
	Check("leave: one less, still the device's", device.ChannelCount == 2 && second.Device == &device
		&& device.unknown_104 == 0);
	device.unknown_104 = 5;
	third.LeaveDevice();
	Check("leave: busy kept", device.unknown_104 == 5 && device.ChannelCount == 1);
	device.unknown_104 = 0;
	// The count has no floor.
	device.ChannelCount = 0;
	first.LeaveDevice();
	Check("leave: the count goes below 0", device.ChannelCount == -1 && RingCount(device.Channels) == 0);
	device.ChannelCount = 0;

	// AddNewChannel: a new channel while there are fewer than the most.
	device.unknown_F4 = 2;
	opened = 0;
	AudioChannelTag * const made = device.AddNewChannel();
	Check("new: made and added", made != nullptr && made->Device == &device && device.ChannelCount == 1
		&& device.Channels.Next == made && opened == 1 && made->Group == 1);
	AudioChannelTag * const made2 = device.AddNewChannel();
	Check("new: the second", made2 != nullptr && device.ChannelCount == 2 && made->Next == made2);
	Check("new: full", device.AddNewChannel() == nullptr && device.ChannelCount == 2 && opened == 2);
	// Create fails: nothing added.
	device.unknown_F4 = 5;
	openAnswer = 1;
	closed = 0;
	Check("new: Create fails", device.AddNewChannel() == nullptr && device.ChannelCount == 2 && closed == 1);
	openAnswer = 0;

	// AddNewChannels: up to the count, the most, or a failure.
	{
		int const added = device.AddNewChannels(2);
		Check("many: two of two", added == 2 && device.ChannelCount == 4 && RingCount(device.Channels) == 4);
		Check("many: one left to the most", device.AddNewChannels(3) == 1 && device.ChannelCount == 5);
		Check("many: full", device.AddNewChannels(3) == 0 && device.ChannelCount == 5);
		// A count of 0 fills the device (the quirk).
		device.unknown_F4 = 8;
		Check("many: 0 fills", device.AddNewChannels(0) == 3 && device.ChannelCount == 8);
		device.unknown_F4 = 10;
		Check("many: -1 fills too", device.AddNewChannels(-1) == 2 && device.ChannelCount == 10);
		// Create failing after one: one.
		device.unknown_F4 = 20;
		openAnswer = 1;
		Check("many: Create fails at once", device.AddNewChannels(4) == 0 && device.ChannelCount == 10);
		openAnswer = 0;
	}
	// Free: a playing channel stopped between lock and unlock, its callback
	// told, out of the ring, closed and freed; a quiet one is not stopped.
	{
		driver.Stop = [](AudioChannelTag *) { calls.push_back("stop"); };
		AudioChannelTag * const victim = static_cast<AudioChannelTag *>(AudioListNode::First(&device.Channels));
		victim->Flags = 1;
		victim->Callback = [](AudioChannelTag *) { calls.push_back("callback"); };
		victim->unknown_168 = 77;
		calls.clear();
		closed = 0;
		victim->Free();
		Check("free: stopped, told, in order", calls == std::vector<std::string>{"lock", "stop", "unlock", "callback"});
		Check("free: out and closed", device.ChannelCount == 9 && RingCount(device.Channels) == 9 && closed == 1
			&& device.unknown_104 == 0);
		AudioChannelTag * const quiet = static_cast<AudioChannelTag *>(AudioListNode::First(&device.Channels));
		quiet->Flags = 2;
		calls.clear();
		quiet->Free();
		Check("free: flag 2 not stopped, no callback", calls == std::vector<std::string>{"lock", "unlock"}
			&& device.ChannelCount == 8 && closed == 2);
		// Flag 4 (paused) is stopped too.
		AudioChannelTag * const paused = static_cast<AudioChannelTag *>(AudioListNode::First(&device.Channels));
		paused->Flags = 4;
		calls.clear();
		paused->Free();
		Check("free: flag 4 stopped", calls == std::vector<std::string>{"lock", "stop", "unlock"}
			&& device.ChannelCount == 7 && RingCount(device.Channels) == 7);
	}
	// FreeChannels: the channels of one group freed, the others kept in
	// order; -1 frees them all. Seven channels: groups 1, 2, 1, 3, 1, 2, 1.
	{
		int const groups[7] = {1, 2, 1, 3, 1, 2, 1};
		int at = 0;
		for (AudioListNode * node = AudioListNode::First(&device.Channels); node != nullptr;
			node = AudioListNode::Next_(node)) {
			AudioChannelTag * const channel = static_cast<AudioChannelTag *>(node);
			channel->Group = groups[at++];
			channel->Flags = 0;
			channel->Callback = nullptr;
		}
		closed = 0;
		calls.clear();
		Check("free group: 0", device.FreeChannels(1) == 0);
		Check("free group 1: four closed, three kept", closed == 4 && device.ChannelCount == 3
			&& RingCount(device.Channels) == 3);
		AudioChannelTag const * const a = static_cast<AudioChannelTag *>(AudioListNode::First(&device.Channels));
		AudioChannelTag const * const b = static_cast<AudioChannelTag *>(a->Next);
		AudioChannelTag const * const c = static_cast<AudioChannelTag *>(b->Next);
		Check("free group 1: groups 2, 3, 2 left in order", a->Group == 2 && b->Group == 3 && c->Group == 2);
		Check("free group 7: none", device.FreeChannels(7) == 0 && closed == 4 && device.ChannelCount == 3);
		Check("free all", device.FreeChannels(-1) == 0 && closed == 7 && device.ChannelCount == 0
			&& RingCount(device.Channels) == 0);
		// Every channel freed was locked and unlocked, none stopped.
		Check("free all: lock and unlock only", calls.size() == 14
			&& std::count(calls.begin(), calls.end(), "stop") == 0);
	}
	// The channels made are the test's to free.
	for (AudioListNode * node = AudioListNode::First(&device.Channels); node != nullptr;
		node = AudioListNode::First(&device.Channels)) {
		AudioChannelTag * const channel = static_cast<AudioChannelTag *>(node);
		channel->Remove();
		delete channel;
	}
	device.ChannelCount = 0;
}

void StartSystem(unsigned blocks)
{
	AudioController::SystemStarted = 1;
	AudioEventTag::Enabled = 1;
	AudioEventTag::Ready = 1;
	AudioEventTag::List.InitHead();
	AudioEventTag::Pool = AudioPoolTag::Create(blocks, sizeof(AudioEventTag));
	AudioEventTag::Count = 0;
	AudioEventTag::Peak = 0;
	AudioEventTag::NextStamp = 1;
	AudioEventClassTag::List.InitHead();
}

void StopSystem()
{
	AudioPoolTag::Destroy(AudioEventTag::Pool);
	AudioEventTag::Pool = nullptr;
	AudioEventTag::Ready = 0;
	AudioController::SystemStarted = 0;
	AudioEventTag::List.InitHead();
	AudioEventClassTag::List.InitHead();
}

int VolumeOf(AudioEventTag const * event)
{
	return static_cast<int>(static_cast<unsigned>(event->Levels.Volume.Current) >> 16);
}

void TestEvents()
{
	StartSystem(2);
	AudioEventClassTag * const bang = AudioEventClassTag::FindOrCreate("Bang");
	AudioEventClassTag * const hum = AudioEventClassTag::FindOrCreate("Hum");
	AudioEventClassTag * const bang2 = new AudioEventClassTag;
	bang2->InitNode();
	std::strcpy(bang2->Name, "BANG");
	bang2->SamplesOK = 1;
	AudioEventClassTag::List.AddTail(bang2);
	hum->SetVolume(0x2000);
	hum->Volume.Update();

	// CreateNamed: the first of that name, without case; volume x 0x40
	// scaled by the type's.
	AudioEventTag * const a = AudioEventTag::CreateNamed("bAnG", 0x80);
	Check("named: the first Bang", a != nullptr && a->Type == bang && AudioEventTag::Count == 1);
	Check("named: half volume", a != nullptr && VolumeOf(a) == 0x2000);
	AudioEventTag * const b = AudioEventTag::CreateNamed("Hum", 0x100);
	Check("named: full of a half-volume type", b != nullptr && b->Type == hum && VolumeOf(b) == 0x2000);
	// The pool of two is empty now (both still play): null.
	Check("named: no block", AudioEventTag::CreateNamed("Hum", 0x100) == nullptr);
	Check("named: no such sound", AudioEventTag::CreateNamed("Whizz", 0x100) == nullptr);

	// Free: back to the pool, out of the list, no stamp, one less.
	unsigned const stampA = a->Stamp;
	Check("events: stamped", stampA != 0);
	a->Free();
	Check("free: out, no stamp, one less", a->Stamp == 0 && AudioEventTag::Count == 1 && a->Next == a
		&& AudioEventTag::List.Count() == 1);
	// The pool hands the block out again.
	AudioEventTag * const c = AudioEventTag::CreateNamed("BANG", 1); // 0x40
	Check("free: the block again", c == a && VolumeOf(c) == 0x40);
	c->Free();
	// Above full: held to full; below zero: full as well (an unsigned
	// comparison).
	AudioEventTag * const d = AudioEventTag::CreateNamed("Bang", 0x300);
	Check("named: held to full", d != nullptr && VolumeOf(d) == 0x4000);
	d->Free();
	AudioEventTag * const e = AudioEventTag::CreateNamed("Bang", -1);
	Check("named: negative is full", e != nullptr && VolumeOf(e) == 0x4000);
	e->Free();
	AudioEventTag * const z = AudioEventTag::CreateNamed("Bang", 0);
	Check("named: zero", z != nullptr && VolumeOf(z) == 0);
	z->Free();
	b->Free();
	Check("free: none left", AudioEventTag::Count == 0 && AudioEventTag::List.Count() == 0);

	// A block from the heap (flag 0x80) goes back to the heap.
	void * const memory = ::operator new(sizeof(AudioEventTag));
	AudioEventTag * const heap = new (memory) AudioEventTag;
	heap->InitNode();
	heap->Flags = 0x80;
	heap->Stamp = 9;
	AudioEventTag::List.AddTail(heap);
	AudioEventTag::Count = 1;
	heap->Free(); // the block is freed: nothing of it is read again
	Check("free: from the heap", AudioEventTag::Count == 0 && AudioEventTag::List.Count() == 0);

	// Not started: nothing.
	AudioController::SystemStarted = 0;
	Check("named: not started", AudioEventTag::CreateNamed("Bang", 0x100) == nullptr);
	AudioController::SystemStarted = 1;

	// End: flags 0x60, under the channel's lock when it still plays the
	// event.
	AudioDriverTag driver = MakeDriver();
	AudioChannelTag channel;
	channel.Driver = &driver;
	AudioEventTag event;
	event.Flags = 2;
	calls.clear();
	event.End();
	Check("end: no channel", event.Flags == 0x62 && calls.empty());
	event.Flags = 0;
	event.Channel = &channel;
	channel.Event = nullptr;
	event.End();
	Check("end: the channel plays another", event.Flags == 0x60 && calls.empty());
	event.Flags = 1;
	channel.Event = &event;
	event.End();
	Check("end: under the lock", event.Flags == 0x61 && calls == std::vector<std::string>{"lock", "unlock"});
	calls.clear();
	event.Flags = 0x20;
	event.End();
	Check("end: ending already", event.Flags == 0x20 && calls.empty());

	delete bang2;
	StopSystem();
	delete bang;
	delete hum;
}

void TestMixer()
{
	AudioListNode stray;
	stray.InitNode();
	Audio::Drivers.InitHead();
	Audio::Drivers.AddTail(&stray);
	Audio::MixerBusy = 7;
	Audio::MixerStarted = 0;
	AudioLevelsTag * const oldLevels = Audio::ChannelLevels;
	Audio::ChannelLevels = nullptr;
	Audio::MixerLevels.Volume.Target = 5;
	Check("mixer: 0", Audio::StartMixer() == 0);
	Check("mixer: the rings empty heads", Audio::Drivers.Next == &Audio::Drivers
		&& Audio::Drivers.Key == reinterpret_cast<std::uintptr_t>(&Audio::Drivers)
		&& Audio::Devices.Next == &Audio::Devices && Audio::Devices.Prev == &Audio::Devices);
	AudioLevelsTag fresh;
	fresh.Init();
	Check("mixer: busy, levels, started", Audio::MixerBusy == 0 && Audio::ChannelLevels == &Audio::MixerLevels
		&& Audio::MixerLevels.Volume.Target == fresh.Volume.Target
		&& Audio::MixerLevels.Pan.Target == fresh.Pan.Target && Audio::MixerStarted == 1);
	Audio::ChannelLevels = oldLevels;
	Audio::MixerStarted = 0;
}

long long frequency = 0;
bool haveCounter = true;
long long counter = 0;

void TestClocks()
{
	// The millisecond clock: the host's milliseconds under the high word.
	Audio::ClockLow = 0;
	Audio::ClockHigh = 1;
	Audio::ClockReads = 0;
	unsigned const before = Platform_TimeGetTime();
	unsigned long long const time = Audio::MillisecondClock();
	unsigned const after = Platform_TimeGetTime();
	unsigned const low = static_cast<unsigned>(time);
	Check("clock: the high word 1", (time >> 32) == 1 && Audio::ClockHigh == 1);
	Check("clock: the low word now", (before <= after ? low >= before && low <= after : true) && Audio::ClockLow == low);
	Check("clock: one read", Audio::ClockReads == 1);
	// A reading below the last: the clock went round.
	Audio::ClockLow = 0xFFFFFFFFu;
	Audio::ClockHigh = 5;
	unsigned long long const round = Audio::MillisecondClock();
	Check("clock: round once", (round >> 32) == 6 && Audio::ClockHigh == 6 && Audio::ClockReads == 2);
	// The same or later: no round.
	unsigned long long const again = Audio::MillisecondClock();
	Check("clock: no round", (again >> 32) == 6 && again >= round);

	// StartClock: with a counter, counts a millisecond and the counter's
	// clock.
	unsigned long long (*const oldCallback)() = Game::AudioGetTimeCallback;
	Platform::QueryPerformanceFrequencyHandler = [](long long * value) {
		*value = haveCounter ? frequency : 0;
		return haveCounter;
	};
	Platform::QueryPerformanceCounterHandler = [](long long * value) {
		*value = counter;
		return true;
	};
	frequency = 3579545;
	Audio::StartClock();
	Check("start: 3,579 counts a millisecond", Audio::ClockCountsPerMs == 3579
		&& Game::AudioGetTimeCallback == &Audio::PerformanceClock);
	counter = 3579LL * 1234 + 3578;
	Check("start: the counter's milliseconds", Game::AudioGetTime() == 1234);
	counter = 3579LL * 5000000000LL;
	Check("start: past 32 bits", Game::AudioGetTime() == 5000000000ULL);
	frequency = 1000;
	Audio::StartClock();
	counter = 77;
	Check("start: a counter of milliseconds", Audio::ClockCountsPerMs == 1 && Game::AudioGetTime() == 77);
	// A frequency below 1,000: no counts a millisecond (the clock would
	// divide by zero).
	frequency = 999;
	Audio::StartClock();
	Check("start: below 1,000 a second", Audio::ClockCountsPerMs == 0);
	if constexpr (Fixes::Enabled) {
		// FIX AudioClockZeroFrequency: the clock at 0.
		Check("start: below 1,000 a second, the clock at 0", Game::AudioGetTime() == 0);
	}
	// No counter: the millisecond clock; the counts kept.
	haveCounter = false;
	Audio::ClockCountsPerMs = 42;
	Audio::StartClock();
	Check("start: no counter", Game::AudioGetTimeCallback == &Audio::MillisecondClock && Audio::ClockCountsPerMs == 42);
	Audio::ClockHigh = 3;
	Audio::ClockLow = 0;
	Check("start: through the millisecond clock", (Game::AudioGetTime() >> 32) == 3);
	Platform::QueryPerformanceFrequencyHandler = nullptr;
	Platform::QueryPerformanceCounterHandler = nullptr;
	Game::AudioGetTimeCallback = oldCallback;
	Audio::ClockCountsPerMs = 0;
}

std::vector<int> Samples(AudioEventTag & event, int calls)
{
	std::vector<int> out;
	for (int i = 0; i < calls; ++i) {
		out.push_back(event.NextSample());
	}
	return out;
}

void Fresh(AudioEventTag & event, AudioEventClassTag & type)
{
	event.Type = &type;
	event.Flags = 0;
	event.unknown_268 = 0;
	event.SampleCursor = 0;
	event.Rounds = 0;
	event.LoopSample = 0;
}

using Ints = std::vector<int>;

void TestNextSample()
{
	bool const wasDisabled = Randomizer::Global.Disabled;
	Randomizer::Global.Disabled = true;
	AudioEventClassTag type;
	AudioEventTag event;

	// No Control: the first sample after the attack ones, one round.
	type.Control = 0;
	type.NumSamples = 3;
	type.Attack = 0;
	type.Decay = 0;
	Fresh(event, type);
	Check("plain: 0, then over", Samples(event, 3) == (Ints{0, -1, -1}) && event.Rounds == 1);
	// Two attack samples, one decay: an attack sample (the low end, 0),
	// then sample 2.
	type.NumSamples = 5;
	type.Attack = 2;
	type.Decay = 1;
	Fresh(event, type);
	Check("attack: 0, 2, over", Samples(event, 3) == (Ints{0, 2, -1}) && event.unknown_268 == 2);
	// Started (flag 8): no attack sample.
	Fresh(event, type);
	event.Flags = 8;
	Check("started: 2, over", Samples(event, 2) == (Ints{2, -1}));

	// Control=loop with Loop=2: two rounds.
	type.Control = AudioEventClassTag::ControlLoop;
	type.Loop = 2;
	type.Attack = 0;
	Fresh(event, type);
	Check("loop 2: two rounds", Samples(event, 3) == (Ints{0, 0, -1}) && event.Rounds == 2);
	// Loop=0: for ever.
	type.Loop = 0;
	Fresh(event, type);
	Check("loop: for ever", Samples(event, 5) == (Ints{0, 0, 0, 0, 0}) && event.Rounds == 5);
	// Without Control=loop a second round is over only after exactly one:
	// a count of 2 (not made by the game) makes another.
	type.Control = 0;
	Fresh(event, type);
	event.Rounds = 2;
	Check("rounds 2 without loop: one more", event.NextSample() == 0 && event.Rounds == 3);

	// Control=all: the attack sample, then 1 .. 3 (5 samples, the last
	// the decay one), in order.
	type.Control = AudioEventClassTag::ControlAll;
	type.Attack = 1;
	type.Decay = 1;
	Fresh(event, type);
	Check("all: 0, 1, 2, 3, over", Samples(event, 5) == (Ints{0, 1, 2, 3, -1}));

	// Control=random|all: the attack sample, then picks from the rest (the
	// low end each time: the first after the attack), each taken out.
	type.Control = AudioEventClassTag::ControlRandom | AudioEventClassTag::ControlAll;
	Fresh(event, type);
	Check("random all: 0, 1, 2, 3, over", Samples(event, 5) == (Ints{0, 1, 2, 3, -1}));
	Check("random all: the list after", event.unknown_268 == 1 && event.SampleCursor == 1 && event.SampleList[0] == 0);
	// Started: no attack sample; the picks start at the list's front.
	Fresh(event, type);
	event.Flags = 8;
	Check("random all, started: 1, 2, 3, over", Samples(event, 4) == (Ints{1, 2, 3, -1}));
	// The generator on: the attack sample first, then each of 1 .. 3 once.
	Randomizer::Global.Disabled = false;
	type.NumSamples = 6; // 1 .. 4 between attack and decay
	Fresh(event, type);
	Ints const picked = Samples(event, 6);
	Ints sorted(picked.begin() + 1, picked.begin() + 5);
	std::sort(sorted.begin(), sorted.end());
	Check("random all, generator: attack 0, then 1 .. 4 once each, over", picked[0] == 0
		&& sorted == (Ints{1, 2, 3, 4}) && picked[5] == -1);
	Randomizer::Global.Disabled = true;
	type.NumSamples = 5;

	// Control=random|loop (not all): the attack sample, then the loop
	// sample picked on the first round (the low end, 1) and kept.
	type.Control = AudioEventClassTag::ControlRandom | AudioEventClassTag::ControlLoop;
	Fresh(event, type);
	Check("random loop: round 1", Samples(event, 2) == (Ints{0, 1}) && event.LoopSample == 1);
	event.LoopSample = 3;
	Check("random loop: later rounds keep the loop sample", Samples(event, 4) == (Ints{0, 3, 0, 3})
		&& event.Rounds == 3);
	// Without attack samples the one sample is picked from a list of one.
	type.Attack = 0;
	Fresh(event, type);
	event.LoopSample = 9;
	Check("random loop, no attack", Samples(event, 2) == (Ints{0, 0}) && event.LoopSample == 0);

	Randomizer::Global.Disabled = wasDisabled;
}

} // namespace

int main()
{
	TestChannels();
	TestEvents();
	TestMixer();
	TestClocks();
	TestNextSample();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_audiomixer: all passed\n");
	return 0;
}
