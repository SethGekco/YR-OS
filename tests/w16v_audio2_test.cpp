// The sound system's helpers of wave 16v's second audio pass: the sound
// block (AudioSoundTag::Create, Destroy, Forget; the fragment's
// ClearOwner), VolumeStruct::WaitForTarget, the keyword readers of
// sound(md).ini, the channel's Create and Destroy, the device's
// FirstChannel and CallMix, the list walk's Step and the DirectSound
// driver's MixRound. Expected values by hand from the disassembly (the
// keyword tables read off 0x816018, 0x816048 and 0x8160C0).
// VERIFIES 0x408600
// VERIFIES 0x408460
// VERIFIES 0x4084C0
// VERIFIES 0x408530
// VERIFIES 0x4070B0
// VERIFIES 0x4067D0
// VERIFIES 0x406820
// VERIFIES 0x406870
// VERIFIES 0x402040
// VERIFIES 0x402170
// VERIFIES 0x4035B0
// VERIFIES 0x403810
// VERIFIES 0x4035D0
// VERIFIES 0x402C20
// VERIFIES 0x4031F0
// VERIFIES 0x40A9A0
// VERIFIES 0x405E80
#include "w19l_callbackprobe.h"

#include "audio/audiobuffer.h"
#include "audio/audiocontroller.h"
#include "audio/dsounddriver.h"
#include "audio/volumestruct.h"
#include "game/globals.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <cstring>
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

void TestSound()
{
	AudioSoundFragmentTag fragment;
	AudioSoundTag owner;
	fragment.Owner = &owner;
	fragment.ClearOwner();
	Check("fragment: the owner forgotten", fragment.Owner == nullptr);

	AudioSoundTag * const sound = AudioSoundTag::Create(100);
	Check("sound: made", sound != nullptr);
	if (sound != nullptr) {
		Check("sound: a block of its own", sound->Data != nullptr && sound->Size == 100);
		Check("sound: no format, an empty chain", sound->Format == nullptr && sound->unknown_18 == 0
			&& sound->FirstFragment() == nullptr && sound->Fragments.Next == &sound->Fragments);
		std::memset(sound->Data, 0x5A, 100); // the block is usable
		sound->Forget();
		Check("sound: Forget changes nothing", sound->Data != nullptr && sound->Size == 100);
		sound->Destroy();
	}
	// A size of 0: operator new gives a block of its own all the same.
	AudioSoundTag * const empty = AudioSoundTag::Create(0);
	Check("sound: an empty block", empty != nullptr && empty->Size == 0 && empty->Data != nullptr);
	if (empty != nullptr) {
		empty->Destroy();
	}
}

unsigned long long Clock = 0;
unsigned long long TestClock() { return Clock; }
int CallBacks = 0;
VolumeStruct * Waited = nullptr;

void TestWait()
{
	auto * const savedClock = Game::AudioGetTimeCallback;
	Game::AudioGetTimeCallback = TestClock;
	VolumeStruct level;
	level.Current = 0x10000;
	level.Target = 0;
	level.Duration = 50;
	Waited = &level;
	Clock = 7;
	{
		CallBackProbe::Probe callback{[]() {
			++CallBacks;
			Clock += 10;
			if (CallBacks == 2) {
				Waited->Current = 0;
			}
		}};
		level.WaitForTarget();
		Check("wait: until the level arrives", CallBacks == 2);
		CallBacks = 0;
		level.WaitForTarget();
		Check("wait: no wait at the target", CallBacks == 0);
	}
	{
		CallBackProbe::Probe callback{[]() {
			++CallBacks;
			Clock += 10;
		}};
		// The deadline is the clock at the call plus Duration: 57; five
		// rounds reach it.
		level.Current = 1;
		Clock = 7;
		level.WaitForTarget();
		Check("wait: at most Duration ticks", CallBacks == 5 && Clock == 57);
		// A deadline past 32 bits (0xFFFFFFFB + 0x10).
		CallBacks = 0;
		Clock = 0xFFFFFFFBull;
		level.Duration = 0x10;
		level.WaitForTarget();
		Check("wait: a 64-bit deadline", CallBacks == 2 && Clock == 0x10000000Full);
	}
	Game::AudioGetTimeCallback = savedClock;
}

void TestKeywords()
{
	int priority = 99;
	Check("priority: critical", AudioEventClassTag::ParsePriority("critical", &priority) && priority == 4);
	Check("priority: LOWEST", AudioEventClassTag::ParsePriority("LOWEST", &priority) && priority == 0);
	Check("priority: an unknown name gives 2", !AudioEventClassTag::ParsePriority("loudest", &priority) && priority == 2);
	Check("priority: no output", AudioEventClassTag::ParsePriority("High", nullptr));

	unsigned control = 0x100;
	Check("control: loop", AudioEventClassTag::ParseControl(&control, "loop") && control == 0x101);
	Check("control: attack", AudioEventClassTag::ParseControl(&control, "Attack") && control == 0x121);
	Check("control: unknown", !AudioEventClassTag::ParseControl(&control, "loops") && control == 0x121);
	Check("control: no output", AudioEventClassTag::ParseControl(nullptr, "ambient"));

	unsigned type = 0x40; // LOCAL
	Check("type: screen replaces local", AudioEventClassTag::ParseType(&type, "screen") && type == 0x20);
	Check("type: local replaces screen", AudioEventClassTag::ParseType(&type, "LOCAL") && type == 0x40);
	Check("type: shroud", AudioEventClassTag::ParseType(&type, "shroud") && type == 0x840);
	Check("type: unshroud replaces shroud", AudioEventClassTag::ParseType(&type, "unshroud") && type == 0x440);
	Check("type: plain bits are added", AudioEventClassTag::ParseType(&type, "gun_shy") && type == 0x640);
	Check("type: normal adds nothing", AudioEventClassTag::ParseType(&type, "normal") && type == 0x640);
	Check("type: ambient", AudioEventClassTag::ParseType(&type, "ambient") && type == 0x1640);
	Check("type: unknown", !AudioEventClassTag::ParseType(&type, "nowhere") && type == 0x1640);
}

std::vector<AudioChannelTag *> Opened;
std::vector<AudioChannelTag *> Closed;
int OpenAnswer = 0;
int RecordOpen(AudioChannelTag * channel)
{
	Opened.push_back(channel);
	return OpenAnswer;
}
int RecordClose(AudioChannelTag * channel)
{
	Closed.push_back(channel);
	return 0;
}

int Mixes = 0;
bool ChangedAtMix = false;
AudioDeviceTag * MixedDevice = nullptr;
int RecordMix(AudioDeviceTag * device)
{
	++Mixes;
	MixedDevice = device;
	ChangedAtMix = Audio::MusicLevels != nullptr && Audio::EffectLevels != nullptr
		&& Audio::MusicLevels->AnyChanged() && Audio::EffectLevels->AnyChanged();
	return 0; // the mix routine answers an HRESULT-like word (wave 20a)
}

void TestChannels()
{
	AudioDriverTag driver;
	driver.Open = RecordOpen;
	driver.Close = RecordClose;
	AudioDeviceTag device;
	device.ChannelDriver = &driver;
	device.Format.Data = 0x11;
	device.Format.Format = 1;
	AudioLevelsTag * const savedLevels = Audio::ChannelLevels;
	AudioLevelsTag channelLevels;
	Audio::ChannelLevels = &channelLevels;

	AudioChannelTag * const channel = AudioChannelTag::Create(&device);
	Check("channel: made", channel != nullptr && Opened.size() == 1 && Opened[0] == channel);
	if (channel != nullptr) {
		Check("channel: in no ring", channel->Next == channel && channel->Prev == channel);
		Check("channel: group 1, no flags", channel->Group == 1 && channel->Flags == 0 && channel->Repeats == 0
			&& channel->Priority == 0);
		Check("channel: its device and driver", channel->Device == &device && channel->Driver == &driver);
		Check("channel: the device's format", std::memcmp(&channel->Format, &device.Format, sizeof(AudioSampleData)) == 0
			&& channel->FormatChanged == 0);
		Check("channel: the mixer's level set", channel->unknown_94 == reinterpret_cast<std::intptr_t>(&channelLevels)
			&& channel->unknown_90 == 0 && channel->unknown_98 == 0 && channel->unknown_9C == 0);
		Check("channel: the three handlers", channel->PieceDoneHandler == &AudioChannelTag::PieceDone
			&& channel->SoundDoneHandler == &AudioChannelTag::SoundDone
			&& channel->FinishedHandler == &AudioChannelTag::Finished);
		Check("channel: levels started", channel->Levels.Volume.Target == 0x40000000 && channel->Mixed.Pan.Target == 0x20000000);
		Check("channel: nothing closed", Closed.empty());
		channel->Destroy();
		Check("channel: destroy closes it", Closed.size() == 1 && Closed[0] == channel);
	}
	Closed.clear();
	OpenAnswer = 1;
	Check("channel: the driver refuses", AudioChannelTag::Create(&device) == nullptr && Opened.size() == 2
		&& Closed.size() == 1 && Closed[0] == Opened[1]);
	Audio::ChannelLevels = savedLevels;

	// The walk over the device's channels.
	device.Channels.InitHead();
	AudioChannelTag first;
	AudioChannelTag second;
	device.Channels.AddTail(&first);
	device.Channels.AddTail(&second);
	AudioListNode * cursor = reinterpret_cast<AudioListNode *>(1);
	device.FirstChannel(&cursor);
	Check("walk: the first channel", cursor == &first);
	Check("walk: the second", AudioListNode::Step(&cursor) == &second && cursor == &second);
	Check("walk: the end", AudioListNode::Step(&cursor) == nullptr && cursor == nullptr);
	Check("walk: stays at the end", AudioListNode::Step(&cursor) == nullptr);
	AudioDeviceTag bare;
	bare.Channels.InitHead();
	bare.FirstChannel(&cursor);
	Check("walk: no channels", cursor == nullptr);

	// MixRound: the level sets are updated, the device mixes, the flags
	// are cleared.
	device.Mix = RecordMix;
	device.CallMix();
	Check("call mix: the device's routine", Mixes == 1 && MixedDevice == &device);
	AudioLevelsTag music;
	AudioLevelsTag effects;
	music.Init();
	effects.Init();
	music.Volume.Set(0x100);
	effects.Pan.Set(0x100);
	// The other six sets as the start makes them (the executable reads
	// all eight unchecked).
	AudioLevelsTag others[6];
	AudioLevelsTag ** const pointers[8] = {&Audio::MusicLevels, &Audio::EffectLevels, &Audio::SpeechLevels,
		&Audio::DeviceLevels, &Audio::MusicLevels2, &SessionClass::PausedLevels, &Audio::SpeechLevels2,
		&Audio::OtherLevels};
	AudioLevelsTag * saved[8];
	for (int i = 0; i < 8; ++i) {
		saved[i] = *pointers[i];
	}
	Audio::MusicLevels = &music;
	Audio::EffectLevels = &effects;
	for (int i = 0; i < 6; ++i) {
		others[i].Init();
		*pointers[2 + i] = &others[i];
	}
	DirectSoundDriver::MixRound(nullptr);
	Check("mix round: nothing without a device", Mixes == 1 && music.Volume.Current != 0x1000000);
	DirectSoundDriver::MixRound(&device);
	Check("mix round: updated before the mix", Mixes == 2 && ChangedAtMix && music.Volume.Current == 0x1000000
		&& effects.Pan.Current == 0x1000000);
	Check("mix round: the flags cleared after it", !music.AnyChanged() && !effects.AnyChanged());
	for (int i = 0; i < 8; ++i) {
		*pointers[i] = saved[i];
	}
}

int HaltStops = 0;
void CountHaltStop(AudioChannelTag *) { ++HaltStops; }
void NoLock(AudioChannelTag *) {}

void TestStopLooping()
{
	int const oldStarted = AudioController::SystemStarted;
	AudioController::SystemStarted = 1;
	AudioEventClassTag looping;
	looping.Control = AudioEventClassTag::ControlLoop;
	AudioEventClassTag counted;
	counted.Control = AudioEventClassTag::ControlLoop;
	counted.Loop = 2;

	{
		// A looping sound: stopped at once, its sample released.
		AudioSampleTag sample;
		sample.UseCount = 2;
		AudioEventTag event;
		event.Type = &looping;
		event.Stamp = 9;
		event.Samples[0] = &sample;
		event.SampleCount = 1;
		event.State = 3;
		AudioController handle;
		handle.SetEvent(&event, nullptr);
		handle.StopLooping();
		Check("stop looping: stopped", (event.Flags & 1) != 0 && event.State == 4 && event.Stamp == 0
			&& event.Controller == nullptr && event.SampleCount == 0 && event.Samples[0] == nullptr);
		Check("stop looping: the sample released", sample.UseCount == 1);
		Check("stop looping: the handle forgets", handle.Event == nullptr && handle.EventType == nullptr);
	}
	{
		// Through its channel, which plays it with flag 2: halted and freed.
		AudioDriverTag driver;
		driver.Lock = NoLock;
		driver.Unlock = NoLock;
		driver.Stop = CountHaltStop;
		AudioChannelTag channel;
		channel.Driver = &driver;
		channel.Flags = 1;
		AudioEventTag event;
		event.Type = &looping;
		event.Stamp = 4;
		event.Flags = 2;
		event.Channel = &channel;
		channel.Event = &event;
		AudioController handle;
		handle.SetEvent(&event, nullptr);
		HaltStops = 0;
		handle.StopLooping();
		Check("stop looping: the channel halted and freed", HaltStops == 1 && channel.Event == nullptr
			&& event.Channel == nullptr && (event.Flags & 1) != 0);
	}
	{
		// A sound with a Loop= count keeps playing; the handle keeps it.
		AudioEventTag event;
		event.Type = &counted;
		event.Stamp = 5;
		event.State = 3;
		AudioController handle;
		handle.SetEvent(&event, nullptr);
		handle.StopLooping();
		Check("stop looping: a counted loop plays on", event.State == 3 && (event.Flags & 1) == 0
			&& handle.Event == &event && handle.EventType == nullptr);
	}
	{
		// Already stopped: only forgotten.
		AudioEventTag event;
		event.Type = &looping;
		event.Stamp = 6;
		event.State = 2;
		event.Flags = 1;
		AudioController handle;
		handle.SetEvent(&event, nullptr);
		handle.StopLooping();
		Check("stop looping: a stopped event is forgotten", event.State == 2 && handle.Event == nullptr);
		// Changed hands (another stamp): forgotten, untouched.
		AudioEventTag other;
		other.Type = &looping;
		other.Stamp = 8;
		other.State = 3;
		handle.SetEvent(&other, nullptr);
		other.Stamp = 11;
		handle.StopLooping();
		Check("stop looping: changed hands", other.State == 3 && handle.Event == nullptr && handle.EventType == nullptr);
		// The system down: only the type is forgotten.
		AudioController::SystemStarted = 0;
		AudioController kept;
		kept.Event = &other;
		kept.EventType = &looping;
		kept.StopLooping();
		Check("stop looping: the system down", kept.Event == &other && kept.EventType == nullptr && other.State == 3);
	}
	AudioController::SystemStarted = oldStarted;
}

} // namespace

int main()
{
	TestSound();
	TestWait();
	TestKeywords();
	TestChannels();
	TestStopLooping();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
