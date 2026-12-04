// The mixer's device made (AudioDeviceTag::Create) and the mix routine it
// installs (MixChannels, 0x402F60, written from the disassembly and not in
// the ledger) (wave 20a). Expected values worked out by hand from the
// pseudocode and the disassembly: the index is counted over the driver
// nodes by their Opened slots; MixTiming's Set_Interval(0x21) makes the
// peak limit 0x14A before Set_Peak_Limit(0xA5) replaces it, Timing keeps
// 0x14A; ThreadTimingType::Init leaves Unknown40 at 5000. The mix routine
// skips a call less than Expected (0x21) ticks after Last.
// VERIFIES 0x402C70
// VERIFIES 0x402F60
#include "audio/audiocontroller.h"
#include "audio/audioidxdata.h"
#include "audio/audiolist.h"
#include "audio/volumestruct.h"
#include "game/globals.h"
#include "runtime/fixes.h"

#include <cstdint>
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

int Starts = 0;
int StartAnswer = 0;
AudioDeviceTag * Started = nullptr;
int Stops = 0;
AudioDeviceTag * Stopped = nullptr;

int StartDevice(AudioDeviceTag * device)
{
	++Starts;
	Started = device;
	return StartAnswer;
}

void StopDevice(AudioDeviceTag * device)
{
	++Stops;
	Stopped = device;
}

int LevelsSet = 0;
AudioChannelTag * LevelsFor = nullptr;

int SetLevels(AudioChannelTag * channel)
{
	++LevelsSet;
	LevelsFor = channel;
	return 0;
}

unsigned long long Now = 0;
unsigned long long Clock()
{
	return Now;
}

AudioDriverTag ChannelDriver;
AudioDeviceDriverTag Driver;
AudioDriverNodeTag NodeA;
AudioDriverNodeTag NodeB;

void Rig()
{
	Driver.StartDevice = StartDevice;
	Driver.StopDevice = StopDevice;
	Driver.ChannelDriver = &ChannelDriver;
	ChannelDriver.SetLevels = SetLevels;
	NodeA.InitNode();
	NodeA.Driver = &Driver;
	NodeA.Opened = 2;
	NodeB.InitNode();
	NodeB.Driver = &Driver;
	NodeB.Opened = 3;
	Audio::Drivers.InitHead();
	Audio::Drivers.AddTail(&NodeA);
	Audio::Drivers.AddTail(&NodeB);
	Audio::Devices.InitHead();
	Audio::MixerBusy = 0;
}

void TestCreate()
{
	Rig();
	AudioSampleData format;
	format.Clear();
	format.SampleRate = 22050;
	format.NumChannels = 2;
	format.BytesPerSample = 2;
	format.ByteRate = 88200;

	// -1 is index 0: the first node's first slot.
	AudioDeviceTag * const first = AudioDeviceTag::Create(-1, &format);
	Check("create -1: a device", first != nullptr);
	if (first == nullptr) {
		return;
	}
	Check("create -1: started once", Starts == 1 && Started == first);
	Check("create -1: in the first node's slot 0", first->Node == &NodeA && first->NodeIndex == 0
		&& NodeA.Devices[0] == first && NodeA.DeviceCount == 1);
	Check("create -1: one use", first->UseCount == 1);
	Check("create -1: the asked index (made 0)", first->CreatedIndex == 0);
	Check("create -1: the node driver's channel driver", first->ChannelDriver == &ChannelDriver);
	Check("create -1: an empty channel ring", first->Channels.Next == &first->Channels
		&& first->Channels.Prev == &first->Channels
		&& first->Channels.Key == reinterpret_cast<std::uintptr_t>(&first->Channels));
	Check("create -1: own levels started", first->Levels.Volume.GetTarget() == 0x4000
		&& first->Levels.unknown_28.GetTarget() == 100 && first->Levels.Pan.GetTarget() == 0x2000);
	Check("create -1: not busy", first->unknown_104 == 0);
	Check("create -1: the mix routine", first->Mix == &AudioDeviceTag::MixChannels);
	Check("create -1: MixTiming 0x21, threshold and peak limit 0xA5", first->MixTiming.Expected == 0x21
		&& first->MixTiming.Threshold == 0xA5 && first->MixTiming.PeakLimit == 0xA5
		&& first->MixTiming.Unknown40 == 5000 && first->MixTiming.Rounds == 0);
	Check("create -1: Timing 0x21 (peak limit ten rounds, 0x14A)", first->Timing.Expected == 0x21
		&& first->Timing.Threshold == 0x21 && first->Timing.PeakLimit == 0x14A && first->Timing.Unknown40 == 5000);
	Check("create -1: the format copied", first->Format.SampleRate == 22050 && first->Format.NumChannels == 2
		&& first->Format.BytesPerSample == 2 && first->Format.ByteRate == 88200);
	Check("create -1: the other format clear", first->unknown_24.SampleRate == 0 && first->unknown_24.ByteRate == 0);
	Check("create -1: in Audio::Devices", AudioListNode::First(&Audio::Devices) == first
		&& Audio::Devices.Count() == 1);
	Check("create -1: the mixer not left busy", Audio::MixerBusy == 0);

	// The same slot again: the same device, one use more, not started.
	AudioDeviceTag * const again = AudioDeviceTag::Create(0, nullptr);
	Check("create 0: the same device, two uses", again == first && first->UseCount == 2 && Starts == 1
		&& NodeA.DeviceCount == 1 && Audio::Devices.Count() == 1);
	Check("create 0: the format kept", first->Format.SampleRate == 22050);

	// Index 1 is the first node's second slot; no format, a clear one.
	AudioDeviceTag * const second = AudioDeviceTag::Create(1, nullptr);
	Check("create 1: a new device in slot 1", second != nullptr && second != first && second->Node == &NodeA
		&& second->NodeIndex == 1 && NodeA.Devices[1] == second && NodeA.DeviceCount == 2);
	Check("create 1: no format", second != nullptr && second->Format.SampleRate == 0
		&& second->Format.ByteRate == 0 && second->CreatedIndex == 1);

	// Index 2 is past the first node's two slots: the second node's slot 0.
	AudioDeviceTag * const third = AudioDeviceTag::Create(2, nullptr);
	Check("create 2: the second node's slot 0", third != nullptr && third->Node == &NodeB && third->NodeIndex == 0
		&& NodeB.Devices[0] == third && NodeB.DeviceCount == 1);
	Check("create 2: the asked index noted", third != nullptr && third->CreatedIndex == 2);
	Check("create 2: three devices, the newest last", Audio::Devices.Count() == 3
		&& Audio::Devices.GetLast() == third);

	// Index 5: 5 - 2 = 3 is not below the second node's 3: no node left.
	Check("create 5: out of nodes, null", AudioDeviceTag::Create(5, nullptr) == nullptr && Starts == 3);

	// A driver that cannot start the device: discarded (stopped, slot and
	// count back), null, not in Audio::Devices.
	StartAnswer = 1;
	int const stops = Stops;
	Check("create 3, start fails: null", AudioDeviceTag::Create(3, nullptr) == nullptr);
	Check("create 3, start fails: started once and stopped", Starts == 4 && Stops == stops + 1 && Stopped == Started);
	Check("create 3, start fails: slot cleared, count back", NodeB.Devices[1] == nullptr && NodeB.DeviceCount == 1);
	Check("create 3, start fails: not in Audio::Devices", Audio::Devices.Count() == 3 && Audio::MixerBusy == 0);
	StartAnswer = 0;

	if constexpr (Fixes::Enabled) {
		// FIX AudioDeviceSlotBound: an index outside a node's 17 slots
		// makes nothing (the executable reads and writes past Devices).
		NodeB.Opened = 40;
		Check("create 19 (slot 17): guarded, null", AudioDeviceTag::Create(19, nullptr) == nullptr && Starts == 4);
		NodeB.Opened = 3;
		Check("create -2: guarded, null", AudioDeviceTag::Create(-2, nullptr) == nullptr && Starts == 4);
	}

	// No driver open: null.
	Audio::Drivers.InitHead();
	Check("create, no drivers: null", AudioDeviceTag::Create(0, nullptr) == nullptr && Starts == 4);
	Audio::Drivers.AddTail(&NodeA);
	Audio::Drivers.AddTail(&NodeB);

	third->Close();
	second->Close();
	first->Close();
	Check("closed: the nodes empty", NodeA.DeviceCount == 0 && NodeB.DeviceCount == 0 && Audio::Devices.Count() == 0);
	Audio::Drivers.InitHead();
}

void TestMix()
{
	Rig();
	auto const savedClock = Game::AudioGetTimeCallback;
	Game::AudioGetTimeCallback = Clock;
	AudioDeviceTag * const device = AudioDeviceTag::Create(0, nullptr);
	Check("mix: a device", device != nullptr);
	if (device == nullptr) {
		Game::AudioGetTimeCallback = savedClock;
		return;
	}

	// A playing channel with a sound, one playing without a sound and one
	// not playing; each with its own levels at rest.
	char sound = 0;
	AudioChannelTag playing;
	AudioChannelTag silent;
	AudioChannelTag idle;
	AudioChannelTag * const channels[3] = {&playing, &silent, &idle};
	for (AudioChannelTag * channel : channels) {
		channel->InitNode();
		channel->Levels.Init();
		channel->Levels.ClearChanged();
		channel->Driver = &ChannelDriver;
		channel->Device = device;
		device->Channels.AddTail(channel);
	}
	playing.Flags = 1;
	playing.unknown_168 = reinterpret_cast<std::intptr_t>(&sound);
	silent.Flags = 1;
	idle.Flags = 0;
	idle.unknown_168 = reinterpret_cast<std::intptr_t>(&sound);

	device->unknown_104 = 1;
	Check("mix, busy: 0x80120000", AudioDeviceTag::MixChannels(device) == static_cast<int>(0x80120000u)
		&& device->MixTiming.Rounds == 0 && LevelsSet == 0);
	device->unknown_104 = 0;

	// 0x20 ticks after Last: too early, nothing counted.
	device->MixTiming.Last = 1000;
	Now = 1000 + 0x20;
	Check("mix, too early: 0", AudioDeviceTag::MixChannels(device) == 0);
	Check("mix, too early: no round, Last kept", device->MixTiming.Rounds == 0 && device->MixTiming.Last == 1000
		&& LevelsSet == 0);

	// 0x21 ticks after: a round. The device's own levels were changed by
	// Create's Init, so the playing channel with a sound is mixed and
	// handed to its driver; the device's changed marks are cleared.
	Now = 1000 + 0x21;
	Check("mix, round 1: 0", AudioDeviceTag::MixChannels(device) == 0);
	Check("mix, round 1: counted", device->MixTiming.Rounds == 1 && device->MixTiming.Delta == 0x21
		&& device->MixTiming.Last == Now && device->MixTiming.Peak == 0x21 && device->MixTiming.Longest == 0x21
		&& device->MixTiming.Overruns == 0);
	Check("mix, round 1: the playing channel's levels set", LevelsSet == 1 && LevelsFor == &playing);
	Check("mix, round 1: the device's marks cleared", !device->Levels.AnyChanged());

	// Nothing changed: no levels set.
	Now += 0x21;
	AudioDeviceTag::MixChannels(device);
	Check("mix, round 2: nothing changed, nothing set", LevelsSet == 1 && device->MixTiming.Rounds == 2);

	// The channel's own levels move: set again.
	playing.Levels.Volume.Set(0x1000);
	Now += 0x21;
	AudioDeviceTag::MixChannels(device);
	Check("mix, own levels moved: set", LevelsSet == 2 && LevelsFor == &playing);

	// A changed set at +0x90: set once (MixLevels clears that one's marks).
	AudioLevelsTag set90;
	set90.Init();
	playing.unknown_90 = reinterpret_cast<std::intptr_t>(&set90);
	Now += 0x21;
	AudioDeviceTag::MixChannels(device);
	Now += 0x21;
	AudioDeviceTag::MixChannels(device);
	Check("mix, +0x90 changed: set once", LevelsSet == 3);
	playing.unknown_90 = 0;

	// A changed set at +0x94 (not cleared by the mix): set every round.
	AudioLevelsTag set94;
	set94.Init();
	playing.unknown_94 = reinterpret_cast<std::intptr_t>(&set94);
	Now += 0x21;
	AudioDeviceTag::MixChannels(device);
	Now += 0x21;
	AudioDeviceTag::MixChannels(device);
	Check("mix, +0x94 changed: set each round", LevelsSet == 5);
	playing.unknown_94 = 0;

	// The device's extra set changed: the channel set, the extra set's
	// marks cleared.
	AudioLevelsTag extra;
	extra.Init();
	device->unknown_E8 = &extra;
	Now += 0x21;
	AudioDeviceTag::MixChannels(device);
	Check("mix, extra set changed: set, marks cleared", LevelsSet == 6 && !extra.AnyChanged());
	Now += 0x21;
	AudioDeviceTag::MixChannels(device);
	Check("mix, extra set at rest: nothing", LevelsSet == 6);
	device->unknown_E8 = nullptr;

	// A round 0xA6 ticks after the last one is over the threshold (0xA5).
	Now += 0xA6;
	AudioDeviceTag::MixChannels(device);
	Check("mix, a late round: an overrun, the longest", device->MixTiming.Overruns == 1
		&& device->MixTiming.Longest == 0xA6 && device->MixTiming.Delta == 0xA6);

	for (AudioChannelTag * channel : channels) {
		channel->Remove();
	}
	device->Close();
	Audio::Drivers.InitHead();
	Game::AudioGetTimeCallback = savedClock;
}

} // namespace

int main()
{
	TestCreate();
	TestMix();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
