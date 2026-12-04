// The mixer's device made and mixed (wave 20a): the device's creation
// (0x402C70) and the mix routine it installs (0x402F60, from the
// disassembly).

#include "audio/audiocontroller.h"
#include "game/game.h"
#include "runtime/fixes.h"

namespace {

// The busy count's step down: never below 0.
void Unbusy(int & busy)
{
	--busy;
	if (busy < 0) {
		busy = 0;
	}
}

// Whether the level set a channel word holds is there and changed.
bool Changed(std::intptr_t word)
{
	AudioLevelsTag const * const levels = AudioChannelTag::LevelsAt(word);
	return levels != nullptr && levels->AnyChanged(); // 0x4010A0
}

} // namespace

// gamemd 0x402C70 AudioDeviceTag::Create(int, AudioSampleData const *) (?)
AudioDeviceTag * AudioDeviceTag::Create(int index, AudioSampleData const * format)
{
	if (index == -1) {
		index = 0;
	}
	int const asked = index;
	// The drivers' ring through the pointer at 0x815E98 (0x87DD88).
	AudioListNode * node = AudioListNode::First(&Audio::Drivers); // 0x4073C0
	if (node == nullptr) {
		return nullptr;
	}
	AudioDriverNodeTag * driverNode = static_cast<AudioDriverNodeTag *>(node);
	while (driverNode->Opened <= index) { // +0x18, a signed comparison
		index -= driverNode->Opened;
		node = AudioListNode::Next_(driverNode); // 0x4073E0
		if (node == nullptr) {
			return nullptr;
		}
		driverNode = static_cast<AudioDriverNodeTag *>(node);
	}
	// The index is not bounded by the node's 17 slots: a negative one
	// other than -1, or a node claiming more slots than it has, reads (and
	// writes) past Devices.
	if constexpr (Fixes::Enabled) {
		// FIX AudioDeviceSlotBound: the executable reads and writes past
		// the node's 17 Devices for an index outside them; this makes
		// nothing (null) then.
		if (index < 0 || index >= 17) {
			return nullptr;
		}
	}
	AudioDeviceTag * device = driverNode->Devices[index]; // +0x1C
	if (device == nullptr) {
		AudioDeviceDriverTag * const driver = driverNode->Driver; // +0x0C
		device = new AudioDeviceTag(); // 0x7C8E17, 0x1E8 bytes zeroed (rep stos)
		device->InitNode(); // 0x4072D0
		device->Node = driverNode; // +0x18
		device->NodeIndex = index; // +0x1C
		device->UseCount = 0;      // +0x10
		++driverNode->DeviceCount; // +0x10
		driverNode->Devices[index] = device;
		device->ChannelDriver = driver->ChannelDriver; // +0x1D0 from +0x24
		device->Channels.InitHead(); // +0xF8; 0x4072C0
		device->Levels.Init();       // +0x68; 0x401000
		device->unknown_104 = 0;
		device->Mix = MixChannels;   // +0x10C = 0x402F60
		// ThreadTimingType::Init, Set_Interval(0x21), Set_Threshold(0xA5)
		// and Set_Peak_Limit(0xA5), all in line in the executable.
		device->MixTiming.Init();               // +0x110
		device->MixTiming.Set_Interval(0x21);   // PeakLimit 0x14A (__allmul) meanwhile
		device->MixTiming.Set_Threshold(0xA5);  // +0x118
		device->MixTiming.Set_Peak_Limit(0xA5); // +0x130
		device->Timing.Init();                  // +0x170; 0x403820
		device->Timing.Set_Interval(0x21);      // 0x403870
		device->Format.Clear();      // +0x44; 0x4085A0
		device->unknown_24.Clear();  // +0x24
		if (format != nullptr) {
			device->Format = *format; // rep movsd, eight words
		}
		if (driver->StartDevice(device) != 0) { // +0x1C
			device->Discard(); // 0x402EF0
			return nullptr;
		}
		device->CreatedIndex = asked; // +0xEC
		// The mixer's block through the pointer at 0x815E98.
		++Audio::MixerBusy; // +0x18
		Audio::Devices.AddTail(device); // +0xC; 0x407420
		Unbusy(Audio::MixerBusy);
	}
	++device->UseCount; // +0x10
	return device;
}

// gamemd 0x402F60 AudioDeviceTag::MixChannels(AudioDeviceTag *) (?)
int AudioDeviceTag::MixChannels(AudioDeviceTag * device)
{
	if (device->unknown_104 != 0) { // +0x104
		return static_cast<int>(0x80120000u);
	}
	unsigned long long const now = Game::AudioGetTime(); // 0x4093B0
	SessionIpb::ThreadTimingType & timing = device->MixTiming; // +0x110
	if (now - timing.Last < timing.Expected) { // +0x138, +0x110 (unsigned 64-bit)
		return 0;
	}
	timing.Update(now); // ThreadTimingType::Update (0x403920) in line
	AudioLevelsTag & own = device->Levels; // +0x68
	own.Update(); // 0x401080
	AudioLevelsTag * const extra = device->unknown_E8; // +0xE8
	if (extra != nullptr) {
		extra->Update();
	}
	bool deviceChanged = false;
	if (extra != nullptr) {
		deviceChanged = extra->AnyChanged(); // 0x4010A0
	}
	if (!deviceChanged) {
		deviceChanged = own.AnyChanged();
	}
	AudioListNode * const head = &device->Channels; // +0xF8
	AudioListNode * entry = head->Next;
	while (entry != head) {
		AudioListNode * const next = entry->Next; // read before the channel is served
		AudioChannelTag * const channel = static_cast<AudioChannelTag *>(entry);
		if ((channel->Flags & 1) != 0 && channel->unknown_168 != 0) { // +0xA4, +0x168
			channel->Levels.Update(); // +0x10; 0x401080
			if (deviceChanged || channel->Levels.AnyChanged() || Changed(channel->unknown_94)
				|| Changed(channel->unknown_98) || Changed(channel->unknown_9C) || Changed(channel->unknown_90)) {
				channel->MixLevels(); // 0x402220
				channel->Driver->SetLevels(channel); // +0xD4, +0x20
			}
		}
		entry = next;
	}
	if (extra != nullptr) {
		extra->ClearChanged(); // 0x401170
	}
	own.ClearChanged();
	return 0;
}
