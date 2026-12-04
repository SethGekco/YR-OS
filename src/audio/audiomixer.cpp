// The mixer's rings and the sound system's clock (wave 18, lower range):
// channels joining and leaving their device, events given back and ended,
// an event made by name, the mixer's start, and the two clocks the sound
// system installs.

#include "audio/audiocontroller.h"
#include "game/globals.h"
#include "platform/perfcounter.h"
#include "platform/stricmp.h"
#include "platform/time.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"

#include <cstdio>
#include <new>

AudioListNode Audio::Devices;     // 0x87DD94
int Audio::MixerBusy = 0;         // 0x87DDA0
AudioLevelsTag Audio::MixerLevels; // 0x87DDA8
int Audio::MixerStarted = 0;      // 0x87DE2C
int Audio::unknown_87DE28 = 0;    // 0x87DE28

unsigned Audio::ClockLow = 0;      // 0x816320
unsigned Audio::ClockHigh = 1;     // 0x816324
unsigned Audio::ClockReads = 0;    // 0x87E84C
long long Audio::ClockCountsPerMs = 0; // 0x87E828

namespace {

// The busy count's step down: never below 0.
void Unbusy(int & busy)
{
	--busy;
	if (busy < 0) {
		busy = 0;
	}
}

} // namespace

// gamemd 0x402860 AudioDeviceTag::AddChannel(AudioChannelTag *) (?)
void AudioDeviceTag::AddChannel(AudioChannelTag * channel)
{
	// The device arrives in ECX, the channel in EDX.
	channel->Device = this; // +0xAC
	++ChannelCount;         // +0xF0
	++unknown_104;          // +0x104
	Channels.AddTail(channel); // +0xF8; 0x407420
	Unbusy(unknown_104);
}

// gamemd 0x4028B0 AudioChannelTag::LeaveDevice() (?)
void AudioChannelTag::LeaveDevice()
{
	AudioDeviceTag * const device = Device; // +0xAC
	Remove(); // 0x407450
	--device->ChannelCount; // +0xF0, no floor
	++device->unknown_104;
	Remove(); // again (quirk kept): the channel is in no ring now
	Unbusy(device->unknown_104);
}

// gamemd 0x402550 AudioChannelTag::Free() (?)
void AudioChannelTag::Free()
{
	// Halt (0x4025B0), in line.
	Driver->Lock(this); // +0xD4, +0x28 of the table
	if ((Flags & 5) != 0) { // +0xA4
		Driver->Stop(this); // +0x10
	}
	Driver->Unlock(this); // +0x2C
	if (Callback != nullptr) { // +0xBC
		Callback(this);
	}
	unknown_168 = 0; // +0x168
	LeaveDevice(); // 0x4028B0
	// Destroy (0x402170), in line.
	Driver->Close(this); // +0x08
	delete this; // 0x7C8B3D
}

// gamemd 0x4036F0 AudioDeviceTag::FreeChannels(int) (?)
int AudioDeviceTag::FreeChannels(int group)
{
	for (AudioListNode * node = AudioListNode::First(&Channels); node != nullptr;) { // +0xF8; 0x4073C0
		AudioChannelTag * const channel = static_cast<AudioChannelTag *>(node);
		node = AudioListNode::Next_(node); // 0x4073E0
		if (group == -1 || channel->Group == group) { // +0x0C
			channel->Free(); // 0x402550
		}
	}
	return 0;
}

// gamemd 0x4034B0 AudioDeviceTag::AddNewChannel() (?)
AudioChannelTag * AudioDeviceTag::AddNewChannel()
{
	if (ChannelCount >= unknown_F4) { // +0xF0 against +0xF4, signed
		return nullptr;
	}
	AudioChannelTag * const channel = AudioChannelTag::Create(this); // 0x402040
	if (channel == nullptr) {
		return nullptr;
	}
	AddChannel(channel); // the same stores, in line
	return channel;
}

// gamemd 0x403530 AudioDeviceTag::AddNewChannels(int) (?)
int AudioDeviceTag::AddNewChannels(int count)
{
	// The count arrives in EDX. It is decremented after each channel and
	// the loop goes on while it is not 0 (`dec; jne`): 0 or less runs until
	// the device is full (the 32-bit count would only come round to 0
	// after four billion channels).
	int added = 0;
	unsigned left = static_cast<unsigned>(count);
	do {
		if (ChannelCount >= unknown_F4) {
			break;
		}
		AudioChannelTag * const channel = AudioChannelTag::Create(this);
		if (channel == nullptr) {
			break;
		}
		AddChannel(channel); // in line
		++added;
		--left;
	} while (left != 0);
	return added;
}

// gamemd 0x404BB0 AudioEventTag::NextSample() (?)
int AudioEventTag::NextSample()
{
	AudioEventClassTag const * const type = Type; // +0x24
	unsigned const control = type->Control;       // +0x10, read once
	if (unknown_268 == SampleCursor) { // +0x268, +0x270: a new round
		bool const loops = (control & AudioEventClassTag::ControlLoop) != 0;
		if (!loops && Rounds == 1) { // +0x26C
			return -1;
		}
		if (loops && type->Loop != 0 && Rounds >= type->Loop) { // +0x4C
			return -1;
		}
		int count = 0;
		if (type->Attack != 0 && (Flags & 8) == 0) { // +0x138; +0x18
			SampleList[0] = Randomizer::Global.RandomRanged(0, type->Attack - 1); // 0x886B88; 0x65C7E0
			count = 1;
		}
		if ((type->Control & AudioEventClassTag::ControlAll) != 0) { // +0x10 read again
			// Every sample between the attack and the decay ones (+0x134,
			// +0x13C). The type holds at most 32 samples, so the list
			// cannot fill up unless Decay= is negative, which runs past
			// the list (unbounded, as the executable writes it).
			for (int sample = type->Attack; sample < type->NumSamples - type->Decay; ++sample) {
				if constexpr (Fixes::Enabled) {
					// FIX AudioNextSampleListBound: the executable writes
					// past the 32 entries of SampleList (+0x1E8) when
					// Decay= is negative; this stops the list at 32.
					if (count >= 32) {
						break;
					}
				}
				SampleList[count++] = sample;
			}
		} else {
			int sample = 0;
			if ((type->Control & AudioEventClassTag::ControlRandom) == 0) {
				sample = type->Attack;
			} else if (Rounds == 0) {
				sample = Randomizer::Global.RandomRanged(type->Attack, type->NumSamples - type->Decay - 1);
				LoopSample = sample; // +0x274
			} else {
				sample = LoopSample;
			}
			SampleList[count++] = sample;
		}
		unknown_268 = count;
		SampleCursor = 0;
		++Rounds;
	}
	if ((control & AudioEventClassTag::ControlRandom) == 0) {
		// In order. The cursor is not checked against the list (it cannot
		// pass it: the list is made again once it is used up).
		return SampleList[SampleCursor++];
	}
	int first = 0;
	if (type->Attack != 0 && (Flags & 8) == 0) {
		if (SampleCursor < 1) {
			return SampleList[SampleCursor++]; // the attack sample first
		}
		first = 1; // the attack sample stays at the front
	}
	int const index = Randomizer::Global.RandomRanged(first, unknown_268 - 1);
	int const sample = SampleList[index];
	for (int i = index; i < unknown_268 - 1; ++i) {
		SampleList[i] = SampleList[i + 1];
	}
	--unknown_268;
	return sample;
}

// gamemd 0x404DD0 AudioEventTag::Free() (?)
void AudioEventTag::Free()
{
	Remove(); // 0x407450
	Stamp = 0; // +0x138
	if ((Flags & 0x80) != 0) { // +0x18
		::operator delete(static_cast<void *>(this)); // 0x7C8B3D
	} else if (Pool != nullptr) {
		// The pool pointer (0x87E2A8) is read without a null check.
		Pool->Give(this); // 0x407530
	}
	--Count; // 0x87E28C
}

// gamemd 0x405580 AudioEventTag::End() (?)
void AudioEventTag::End()
{
	if ((Flags & 0x20) != 0) {
		return;
	}
	AudioChannelTag * const channel = Channel; // +0xB0
	if (channel != nullptr && channel->Event == this) { // +0xC0
		channel->Lock(); // 0x4026A0
		Flags |= 0x60;
		Channel->Unlock(); // 0x4026B0, a tail jump; the channel read again
		return;
	}
	Flags |= 0x60;
}

// gamemd 0x406670 AudioEventTag::CreateNamed(char const *, int) (?)
AudioEventTag * AudioEventTag::CreateNamed(char const * name, int volume)
{
	// The name arrives in ECX, the volume in EDX.
	if (AudioController::SystemStarted == 0) { // 0x87E2A0
		return nullptr;
	}
	AudioListNode * node = AudioListNode::First(&AudioEventClassTag::List); // 0x87E250; 0x4073C0
	while (node != nullptr) {
		AudioEventClassTag * const type = static_cast<AudioEventClassTag *>(node);
		if (Platform_Stricmp(name, type->Name) == 0) { // 0x7C8D20; +0x6C
			break;
		}
		node = AudioListNode::Next_(node); // 0x4073E0
	}
	if (node == nullptr) {
		return nullptr;
	}
	AudioEventTag * const event = Create(static_cast<AudioEventClassTag *>(node)); // 0x405190
	if (event == nullptr) {
		return nullptr;
	}
	// volume x 0x4000 / 0x100 in 64 bits (0x7C8EC0, then 0x7C92D0: signed,
	// toward zero), then held to 0x4000 by an unsigned comparison.
	long long const quotient = (static_cast<long long>(volume) * 0x4000) / 0x100;
	unsigned level = static_cast<unsigned>(quotient);
	if (level > 0x4000u) {
		level = 0x4000u;
	}
	// The type's own volume: the integer part of its current level (a
	// logical shift); the type is the event's (+0x24).
	unsigned const scaled = ((static_cast<unsigned>(event->Type->Volume.Current) >> 16) * level) >> 14;
	event->Levels.Volume.Set(static_cast<int>(scaled)); // +0xB8; 0x407150
	event->Levels.Volume.Update(); // 0x4071C0
	return event;
}

// gamemd 0x402940 Audio::StartMixer() (?)
int Audio::StartMixer()
{
	// The block is reached through the pointer at 0x815E98 (0x87DD88).
	Drivers.InitHead(); // 0x4072C0
	Devices.InitHead(); // +0xC
	MixerBusy = 0;      // +0x18
	ChannelLevels = &MixerLevels; // 0x87DE30 = +0x20
	MixerLevels.Init(); // 0x401000
	MixerStarted = 1;   // 0x87DE2C
	return 0;
}

namespace {

// Every channel of `device` freed, the next one read before each
// (AudioListNode::First / Next_; StopMixer walks with Step, which reads
// the same).
void FreeAllChannels(AudioDeviceTag * device)
{
	AudioListNode * channel = AudioListNode::First(&device->Channels); // +0xF8; 0x4073C0
	while (channel != nullptr) {
		AudioListNode * const next = AudioListNode::Next_(channel); // 0x4073E0
		static_cast<AudioChannelTag *>(channel)->Free(); // 0x402550
		channel = next;
	}
}

// The device's driver told to stop it, its slot in the node cleared and
// the node's count one less (never below 0), then the device freed.
void ReleaseDevice(AudioDeviceTag * device)
{
	AudioDriverNodeTag * const node = device->Node; // +0x18
	node->Driver->StopDevice(device); // +0x0C, +0x20
	device->Node->Devices[device->NodeIndex] = nullptr; // +0x1C + 4 x +0x1C
	Unbusy(device->Node->DeviceCount); // +0x10
	delete device; // 0x7C8B3D
}

} // namespace

// gamemd 0x403310 AudioDeviceTag::Release() (?)
void AudioDeviceTag::Release()
{
	Unbusy(UseCount); // +0x10
	if (UseCount != 0) {
		return;
	}
	// Close (0x4033C0), in line.
	++Audio::MixerBusy;
	Remove();
	Unbusy(Audio::MixerBusy);
	FreeAllChannels(this);
	ReleaseDevice(this);
}

// gamemd 0x403210 Audio::CloseDevices() (?)
void Audio::CloseDevices()
{
	// The mixer's block through the pointer at 0x815E98.
	++MixerBusy; // +0x18
	AudioListNode * device = AudioListNode::First(&Devices); // +0xC; 0x4073C0
	while (device != nullptr) {
		AudioListNode * const next = AudioListNode::Next_(device); // 0x4073E0
		static_cast<AudioDeviceTag *>(device)->Close(); // 0x4033C0's body, in line
		device = next;
	}
	Unbusy(MixerBusy);
}

// gamemd 0x4033C0 AudioDeviceTag::Close() (?)
void AudioDeviceTag::Close()
{
	// The mixer's block through the pointer at 0x815E98.
	++Audio::MixerBusy; // +0x18
	Remove(); // 0x407450
	Unbusy(Audio::MixerBusy);
	FreeAllChannels(this);
	ReleaseDevice(this);
}

// gamemd 0x402EF0 AudioDeviceTag::Discard() (?)
void AudioDeviceTag::Discard()
{
	FreeAllChannels(this);
	ReleaseDevice(this);
}

// gamemd 0x402990 Audio::StopMixer() (?)
void Audio::StopMixer()
{
	if (MixerStarted == 0) { // 0x87DE2C
		return;
	}
	++MixerBusy;
	AudioListNode * device = AudioListNode::First(&Devices); // +0xC
	while (device != nullptr) {
		AudioListNode * const next = AudioListNode::Next_(device);
		// AudioDeviceTag::Close in line.
		++MixerBusy;
		device->Remove();
		Unbusy(MixerBusy);
		AudioDeviceTag * const tag = static_cast<AudioDeviceTag *>(device);
		FreeAllChannels(tag);
		ReleaseDevice(tag);
		device = next;
	}
	Unbusy(MixerBusy);
	AudioListNode * node = AudioListNode::First(&Drivers); // 0x815E98
	while (node != nullptr) {
		AudioListNode * const next = AudioListNode::Next_(node);
		CloseDriver(static_cast<AudioDriverNodeTag *>(node)); // in line
		node = next;
	}
	MixerStarted = 0;
}

// gamemd 0x402AF0 Audio::OpenDriver(AudioDeviceDriverTag *) (?)
AudioDriverNodeTag * Audio::OpenDriver(AudioDeviceDriverTag * driver)
{
	// operator new(0x60), zeroed (rep stosd), unchecked before the zeroing
	// (a null block faults there); InitNode (0x4072D0).
	AudioDriverNodeTag * const node = new AudioDriverNodeTag;
	node->InitNode();
	node->DeviceCount = 0; // +0x10
	node->Driver = driver; // +0x0C
	if (driver->Open(node) != 0) { // +0x14
		node->Driver->Close(node); // +0x18
		node->Driver->State &= ~1u; // +0x0C
		delete node;
		return nullptr;
	}
	driver->State |= 1u;
	Drivers.AddTail(node); // 0x407420
	if ((driver->Flags & 2u) != 0) { // +0x08
		unknown_87DE28 = 1;
	}
	return node;
}

// gamemd 0x402900 Audio::MixDevices() (?)
void Audio::MixDevices()
{
	if (MixerStarted == 0 || MixerBusy != 0) { // 0x87DE2C; +0x18 of the block at 0x815E98
		return;
	}
	for (AudioListNode * node = Devices.Next; node != &Devices; node = node->Next) { // +0xC
		AudioDeviceTag * const device = static_cast<AudioDeviceTag *>(node);
		if ((device->unknown_0C & 2) == 0) { // the byte at +0x0C
			device->Mix(device); // +0x10C, the device in ECX
		}
	}
}

// gamemd 0x402BB0 Audio::CloseDrivers() (?)
void Audio::CloseDrivers()
{
	AudioListNode * node = AudioListNode::First(&Drivers); // the pointer at 0x815E98; 0x4073C0
	while (node != nullptr) {
		AudioListNode * const next = AudioListNode::Next_(node); // 0x4073E0
		CloseDriver(static_cast<AudioDriverNodeTag *>(node)); // 0x402B80's body, in line
		node = next;
	}
}

// gamemd 0x402C40 Audio::CountDeviceSlots() (?)
int Audio::CountDeviceSlots()
{
	int slots = 0;
	for (AudioListNode * node = AudioListNode::First(&Drivers); node != nullptr; node = AudioListNode::Next_(node)) {
		slots += static_cast<AudioDriverNodeTag *>(node)->Opened; // +0x18
	}
	return slots;
}

// gamemd 0x4031D0 Audio::FirstDevice(AudioListNode **) (?)
void Audio::FirstDevice(AudioListNode ** first)
{
	*first = AudioListNode::First(&Devices); // +0xC of the block at 0x815E98; 0x4073C0
}

// gamemd 0x402850 AudioChannelTag::ClearPrevAndKey() (?)
void AudioChannelTag::ClearPrevAndKey()
{
	Key = 0;       // +0x08
	Prev = nullptr; // +0x04
}

// gamemd 0x403A80 AudioDeviceTag::Dump(void (*)(char const *), int) (?)
void AudioDeviceTag::Dump(void (*print)(char const * text), int names)
{
	// The device arrives in ECX, `print` in EDX (called with the text in
	// ECX), `names` on the stack (ret 4). The executable's line buffer is
	// 200 bytes on the stack, the timing text's 100, the format's 0xBC;
	// no line here is longer.
	char line[200];
	char timing[104];
	char name[208];
	char format[188];
	print("Audio Device Dump ---------------------\n"); // 0x815FEC
	std::sprintf(line, "%s (%d)\n", Node->Driver->Name, CreatedIndex); // 0x7C8EF4; 0x815FE0; +0x18, +0x0C, +0x00; +0xEC
	print(line);
	Timing.Describe(timing); // +0x170; 0x4039C0
	std::sprintf(line, "mixer:%s", timing); // 0x815FD4
	print(line);
	MixTiming.Describe(timing); // +0x110
	std::sprintf(line, "level:%s", timing); // 0x815FC8
	print(line);
	std::sprintf(line, "Frames: %d Oversamp: %d Lag: %d", unknown_1D8, unknown_1DC, unknown_1E0); // 0x815FA8
	print(line);
	if (names != 0) {
		std::sprintf(line, "Chan:TYPE: STATE : FORMAT  :PRI :VOL: NAME\n"); // 0x815F7C
	} else {
		std::sprintf(line, "Chan:TYPE: STATE : FORMAT  :PRI :VOL:\n"); // 0x815F54
	}
	print(line);
	int number = 0;
	for (AudioListNode * node = AudioListNode::First(&Channels); node != nullptr; node = AudioListNode::Next_(node)) { // +0xF8
		AudioChannelTag * const channel = static_cast<AudioChannelTag *>(node);
		char const * state = "FREE   "; // 0x815F3C
		if ((channel->Flags & 1) != 0) { // +0xA4
			state = "PLAYING"; // 0x815F4C
		} else if ((channel->Flags & 4) != 0) {
			state = "PAUSED "; // 0x815F44
		}
		char const * type = "??? "; // 0x815F24
		if (channel->Group >= 0x1000) { // +0x0C, signed
			type = "USER"; // 0x815F34
		} else if (channel->Group == 1) {
			type = "STD "; // 0x815F2C
		}
		name[0] = '\0'; // never filled: the NAME column stays empty
		int const bits = channel->Format.Format != 0 ? 4 : static_cast<int>(channel->Format.BytesPerSample << 3); // +0x180, +0x18C
		std::sprintf(format, "%02d-%2d-%c%c%c", // 0x815F14
			static_cast<int>(channel->Format.SampleRate) / 1000, // +0x184, signed
			bits,
			channel->Format.NumChannels == 1 ? 'M' : 'S', // +0x188
			channel->FormatChanged != 0 ? '*' : ' ', // +0x19C
			channel->unknown_1A0 != 0 ? '+' : ' '); // +0x1A0
		// The mixed volume's whole part (+0xDC) in percent of 0x4000.
		unsigned const volume = ((static_cast<unsigned>(channel->Mixed.Volume.Current) >> 16) * 100) >> 14;
		std::sprintf(line, "#%2d :%s:%s:%s:%4d:%3d:%.10s\n", number, type, state, format, // 0x815EF4
			channel->Priority, static_cast<int>(volume), name); // +0xA0
		print(line);
		++number;
	}
	print("--------------------------------------\n"); // 0x815ECC
}

// gamemd 0x402B80 Audio::CloseDriver(AudioDriverNodeTag *) (?)
void Audio::CloseDriver(AudioDriverNodeTag * node)
{
	node->Remove(); // 0x407450
	node->Driver->Close(node); // +0x0C, +0x18
	node->Driver->State &= ~1u;
	delete node;
	unknown_87DE28 = 0;
}

// gamemd 0x4093F0 Audio::MillisecondClock() (?)
unsigned long long Audio::MillisecondClock()
{
	// The two words are reached through the pointers at 0x7E1760 and
	// 0x7E1764.
	unsigned reads = ++ClockReads;
	unsigned const last = ClockLow;
	unsigned high = ClockHigh;
	for (;;) {
		unsigned const now = Platform_TimeGetTime(); // timeGetTime, 0x7E1530
		if (now < last) {
			++high;
		}
		ClockHigh = high;
		ClockLow = now;
		if (ClockReads == reads) {
			break;
		}
		// Another reader came in between (a thread): read the clock again,
		// against the same last reading and going on from this high word.
		reads = ClockReads;
	}
	return (static_cast<unsigned long long>(ClockHigh) << 32) | ClockLow;
}

// gamemd 0x409360 Audio::StartClock() (?)
void Audio::StartClock()
{
	long long frequency = 0;
	if (Platform::Query_Performance_Frequency(&frequency)) { // 0x7E11D8
		ClockCountsPerMs = frequency / 1000; // 0x7C92D0
		Game::AudioGetTimeCallback = &PerformanceClock; // 0x4093C0
		return;
	}
	Game::AudioGetTimeCallback = &MillisecondClock; // 0x4093F0
}

// gamemd 0x4093C0 Audio::PerformanceClock() (?)
unsigned long long Audio::PerformanceClock()
{
	long long count = 0;
	Platform::Query_Performance_Counter(&count); // 0x7E11D4, its answer not looked at
	// A frequency below 1,000 a second (which no machine has) leaves
	// ClockCountsPerMs 0: the division faults.
	if constexpr (Fixes::Enabled) {
		// FIX AudioClockZeroFrequency: the executable's clock 0x4093C0
		// divides by a ClockCountsPerMs of 0 (an integer divide fault);
		// this stands the clock at 0 then.
		if (ClockCountsPerMs == 0) {
			return 0;
		}
	}
	return static_cast<unsigned long long>(count / ClockCountsPerMs); // 0x7C92D0, signed
}

// gamemd 0x4031B0 AudioDeviceTag::SetFormat(AudioSampleData const *) (?)
void AudioDeviceTag::SetFormat(AudioSampleData const * format)
{
	Format = *format; // +0x44, unchecked
}

// gamemd 0x403490 AudioDeviceTag::GetMostChannels() const (?)
int AudioDeviceTag::GetMostChannels() const
{
	return unknown_F4; // +0xF4
}

// gamemd 0x4034A0 AudioDeviceTag::GetChannelCount() const (?)
int AudioDeviceTag::GetChannelCount() const
{
	return ChannelCount; // +0xF0
}
