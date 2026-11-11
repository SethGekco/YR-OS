// The mixer channel's start and handlers, the device's channel search and
// the pause switches of the sound system (wave 10a, audio).
// VERIFIES 0x402720 (AudioChannelTag::Start)
// VERIFIES 0x402790 (AudioChannelTag::SetSound)
// VERIFIES 0x402220 (AudioChannelTag::MixLevels)
// VERIFIES 0x402440 (AudioChannelTag::Take)
// VERIFIES 0x4024A0 (AudioChannelTag::Release)
// VERIFIES 0x402190 (AudioChannelTag::Reset)
// VERIFIES 0x4022C0 (AudioChannelTag::PieceDone)
// VERIFIES 0x402330 (AudioChannelTag::SoundDone)
// VERIFIES 0x4023F0 (AudioChannelTag::Finished)
// VERIFIES 0x401F80 (AudioSampleTag::Use)
// VERIFIES 0x402030 (AudioSampleTag::GetSound)
// VERIFIES 0x4035F0 (AudioDeviceTag::FindChannel)
// VERIFIES 0x4036C0 (AudioDeviceTag::TakeChannel)
// VERIFIES 0x403730 (AudioDeviceTag::HaltChannels)
// VERIFIES 0x403770 (AudioDeviceTag::PauseChannels)
// VERIFIES 0x4037C0 (AudioDeviceTag::ResumeChannels)
// VERIFIES 0x404FD0 (AudioEventTag::PauseAll)
// VERIFIES 0x405040 (AudioEventTag::ResumeAll)
// VERIFIES 0x406EA0 (Audio::PauseEffects)
// VERIFIES 0x406EC0 (Audio::ResumeEffects)
// VERIFIES 0x406F00 (Audio::Pause)
// VERIFIES 0x406F40 (Audio::Resume)
//
// Expected values by hand from the disassembly (the level products are
// worked out in the comments).
#include "audio/audiocontroller.h"
#include "audio/audiostream.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "super/chronoscreeneffect.h"

#include <cstdint>
#include <cstdio>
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

unsigned long long now = 0;

unsigned long long Clock()
{
	return now;
}

constexpr int Full = 0x4000 << 16;
constexpr int Centre = 0x2000 << 16;

// The device entries, logged as a letter and the channel's number (its
// place in `channels`, or 'x' for a channel outside it).
AudioChannelTag channels[5];
std::string calls;
int startResult = 0;

void Log(char what, AudioChannelTag * channel)
{
	calls += what;
	if (channel >= channels && channel < channels + 5) {
		calls += static_cast<char>('0' + (channel - channels));
	} else {
		calls += 'x';
	}
}

void DriverStop(AudioChannelTag * channel) { Log('S', channel); }
void DriverLock(AudioChannelTag * channel) { Log('L', channel); }
void DriverUnlock(AudioChannelTag * channel) { Log('U', channel); }
int DriverStart(AudioChannelTag * channel)
{
	Log('G', channel);
	return startResult;
}
void DriverPause(AudioChannelTag * channel) { Log('P', channel); }
void DriverResume(AudioChannelTag * channel) { Log('R', channel); }
void DriverAgain(AudioChannelTag * channel) { Log('A', channel); }
void Halted(AudioChannelTag * channel) { Log('C', channel); }

AudioDriverTag driver;

void SetUpDriver()
{
	driver.Stop = DriverStop;
	driver.Lock = DriverLock;
	driver.Unlock = DriverUnlock;
	driver.Start = DriverStart;
	driver.Pause = DriverPause;
	driver.Resume = DriverResume;
	driver.Again = DriverAgain;
	for (AudioChannelTag & channel : channels) {
		channel.Driver = &driver;
	}
}

int fillResult = 0;
int fills = 0;
int Fill(AudioChannelTag *)
{
	++fills;
	return fillResult;
}

int loops = 0;
int Looped(AudioChannelTag *)
{
	++loops;
	return 99; // not read
}

int Done(AudioChannelTag *)
{
	return 42;
}

void Level(VolumeStruct & level, int whole, unsigned flags = 0)
{
	level = VolumeStruct{};
	level.Current = static_cast<int>(static_cast<unsigned>(whole) << 16);
	level.Target = level.Current;
	level.Flags = flags;
}

void Levels(AudioLevelsTag & levels, int volume, int middle, int pan, unsigned flags = 0)
{
	Level(levels.Volume, volume, flags);
	Level(levels.unknown_28, middle, flags);
	Level(levels.Pan, pan, flags);
}

void TestSoundAndHandlers()
{
	AudioChannelTag & channel = channels[0];
	char block[16] = {};
	AudioSoundTag sound;
	sound.Init();
	sound.Data = block;
	sound.Size = 16;

	channel.SetSound(&sound);
	Check("SetSound: one block", channel.unknown_168 == reinterpret_cast<std::intptr_t>(&sound) && channel.GetSound() == &sound
		&& channel.Fragment == nullptr && channel.Data == block && channel.DataSize == 16 && channel.DataLeft == 16
		&& sound.Data == block);

	AudioSoundTag pieces;
	pieces.Init();
	pieces.Data = block + 10;
	AudioSoundFragmentTag first;
	AudioSoundFragmentTag second;
	first.Init(block, 4);
	second.Init(block + 4, 6);
	pieces.AddFragment(&first);
	pieces.AddFragment(&second);
	channel.SetSound(&pieces);
	Check("SetSound: the first fragment", channel.GetSound() == &pieces && channel.Fragment == &first && channel.Data == block
		&& channel.DataSize == 4 && channel.DataLeft == 4);
	Check("SetSound: a sound with fragments loses its own block", pieces.Data == nullptr);
	channel.SetSound(nullptr);
	Check("SetSound: none only clears the word", channel.unknown_168 == 0 && channel.Fragment == &first && channel.DataSize == 4);

	// PieceDone: the fragments one after the other.
	channel.Fill = nullptr;
	Check("PieceDone: the next fragment", AudioChannelTag::PieceDone(&channel) == 0 && channel.Fragment == &second
		&& channel.Data == block + 4 && channel.DataSize == 6 && channel.DataLeft == 6);
	Check("PieceDone: no fragment left", AudioChannelTag::PieceDone(&channel) == 0 && channel.Fragment == nullptr
		&& channel.DataSize == 0 && channel.DataLeft == 6 && channel.Data == block + 4);
	channel.DataSize = 3;
	Check("PieceDone: no fragments at all", AudioChannelTag::PieceDone(&channel) == 0 && channel.DataSize == 0);
	// A Fill callback is asked instead.
	channel.Fill = &Fill;
	channel.Fragment = &first;
	channel.Data = block;
	channel.DataSize = 4;
	channel.DataLeft = 4;
	fillResult = 0;
	Check("PieceDone: the Fill callback answers 0", AudioChannelTag::PieceDone(&channel) == 0 && fills == 1
		&& channel.Fragment == &first && channel.Data == block && channel.DataSize == 4 && channel.DataLeft == 4);
	fillResult = 7;
	Check("PieceDone: a Fill callback that fails leaves no data", AudioChannelTag::PieceDone(&channel) == 7 && fills == 2
		&& channel.Data == nullptr && channel.DataSize == 0 && channel.DataLeft == 0 && channel.Fragment == &first);
	channel.Fill = nullptr;

	// SoundDone.
	calls.clear();
	channel.unknown_B4 = 0;
	channel.Repeats = 0;
	channel.unknown_168 = reinterpret_cast<std::intptr_t>(&sound);
	Check("SoundDone: no repeats, the sound is forgotten", AudioChannelTag::SoundDone(&channel) == 0 && channel.unknown_168 == 0
		&& calls.empty() && loops == 0);
	channel.unknown_B4 = reinterpret_cast<std::intptr_t>(&Looped);
	channel.Repeats = 2;
	channel.SetSound(&sound);
	channel.Data = nullptr;
	channel.DataSize = 0;
	Check("SoundDone: a repeat starts the sound over", AudioChannelTag::SoundDone(&channel) == 0 && channel.Repeats == 1
		&& channel.Data == block && channel.DataSize == 16 && channel.DataLeft == 16 && loops == 1 && calls == "A0");
	channel.Repeats = -1;
	AudioChannelTag::SoundDone(&channel);
	Check("SoundDone: -1 repeats for ever", channel.Repeats == -1 && loops == 2 && calls == "A0A0");
	// With fragments the channel stands at the first one again.
	pieces.Data = block + 10;
	channel.unknown_168 = reinterpret_cast<std::intptr_t>(&pieces);
	channel.Fragment = nullptr;
	channel.Repeats = 1;
	AudioChannelTag::SoundDone(&channel);
	Check("SoundDone: the first fragment again", channel.Repeats == 0 && channel.Fragment == &first && channel.Data == block
		&& channel.DataSize == 4 && pieces.Data == nullptr);
	// The last repeat is used up: the next end forgets the sound, calls
	// the callback and not the driver.
	calls.clear();
	AudioChannelTag::SoundDone(&channel);
	Check("SoundDone: the last time", channel.unknown_168 == 0 && loops == 4 && calls.empty());
	// Repeats without a sound: counted, nothing else.
	channel.Repeats = 3;
	AudioChannelTag::SoundDone(&channel);
	Check("SoundDone: repeats without a sound", channel.Repeats == 2 && calls.empty() && loops == 5);
	channel.unknown_B4 = 0;

	// Finished.
	channel.unknown_168 = reinterpret_cast<std::intptr_t>(&sound);
	channel.Flags = 0x1D;
	channel.Repeats = 3;
	channel.unknown_B8 = 0;
	Levels(channel.Levels, 5, 6, 7);
	now = 400;
	Check("Finished: without a callback", AudioChannelTag::Finished(&channel) == 0);
	Check("Finished: the sound, flags 1 and 4 and the repeats go", channel.unknown_168 == 0 && channel.Flags == 0x18
		&& channel.Repeats == 0);
	Check("Finished: the levels start afresh", channel.Levels.Volume.Current == Full && channel.Levels.unknown_28.Current == (100 << 16)
		&& channel.Levels.Pan.Current == Centre && channel.Levels.Volume.LastTime == 400);
	channel.unknown_B8 = reinterpret_cast<std::intptr_t>(&Done);
	Check("Finished: the callback's answer", AudioChannelTag::Finished(&channel) == 42);
	channel.unknown_B8 = 0;

	// The cached sample.
	AudioSampleTag sample;
	sample.UseCount = 2;
	sample.Use();
	Check("Use: one user more", sample.UseCount == 3);
	Check("GetSound: the sample's sound", sample.GetSound() == &sample.Sound);
}

void TestTakeAndReset()
{
	AudioChannelTag & channel = channels[1];
	AudioLevelsTag mixerLevels;
	AudioLevelsTag * const savedLevels = Audio::ChannelLevels;
	Audio::ChannelLevels = &mixerLevels;
	AudioDeviceTag device;
	char data = 0;

	auto const mess = [&] {
		channel.PieceDoneHandler = nullptr;
		channel.SoundDoneHandler = nullptr;
		channel.FinishedHandler = nullptr;
		channel.Fill = &Fill;
		channel.unknown_B4 = 4;
		channel.unknown_B8 = 5;
		channel.Callback = &Halted;
		channel.Event = &channel;
		channel.Group = 0x1000;
		channel.Repeats = 3;
		channel.Priority = 9;
		channel.unknown_90 = 1;
		channel.unknown_94 = 2;
		channel.unknown_98 = 3;
		channel.unknown_9C = 4;
		Levels(channel.Levels, 5, 6, 7);
		channel.unknown_168 = 6;
		channel.Device = &device;
		channel.Data = &data;
		channel.DataSize = 11;
	};
	auto const fresh = [&] {
		return channel.PieceDoneHandler == &AudioChannelTag::PieceDone && channel.SoundDoneHandler == &AudioChannelTag::SoundDone
			&& channel.FinishedHandler == &AudioChannelTag::Finished && channel.Fill == nullptr && channel.unknown_B4 == 0
			&& channel.unknown_B8 == 0 && channel.Callback == nullptr && channel.Event == nullptr && channel.Group == 1
			&& channel.Repeats == 0 && channel.Flags == 0 && channel.Priority == 0 && channel.unknown_90 == 0
			&& channel.unknown_94 == reinterpret_cast<std::intptr_t>(&mixerLevels) && channel.unknown_98 == 0
			&& channel.unknown_9C == 0 && channel.Levels.Volume.Current == Full && channel.Levels.Pan.Current == Centre
			&& channel.unknown_168 == 0;
	};

	mess();
	channel.Flags = 0x1F;
	channel.Reset();
	Check("Reset: a new channel's state", fresh());
	Check("Reset: device, driver and data stay", channel.Device == &device && channel.Driver == &driver && channel.Data == &data
		&& channel.DataSize == 11);

	mess();
	channel.Flags = 0x15;
	channel.Release();
	Check("Release: nothing for a channel that was not taken", channel.Flags == 0x15 && channel.Group == 0x1000
		&& channel.unknown_168 == 6 && channel.Callback == &Halted);
	channel.Flags = 0x1D;
	channel.Release();
	Check("Release: a taken channel is new again", fresh());

	// Take.
	calls.clear();
	channel.Flags = 1;
	channel.Callback = &Halted;
	channel.unknown_168 = 5;
	channel.Take(0x1000);
	Check("Take: a playing channel is stopped", channel.Group == 0x1000 && calls == "L1S1U1C1" && channel.unknown_168 == 0
		&& channel.Flags == 9);
	calls.clear();
	channel.Flags = 0x10;
	channel.Callback = nullptr;
	channel.Take(7);
	Check("Take: an idle channel", channel.Group == 7 && calls == "L1U1" && channel.Flags == 0x18);
	channel.Flags = 0;
	channel.Group = 0;
	Audio::ChannelLevels = savedLevels;
}

void TestMixAndStart()
{
	AudioChannelTag & channel = channels[2];
	AudioDeviceTag device;
	AudioLevelsTag set90;
	AudioLevelsTag set94;
	AudioLevelsTag set9C;
	AudioLevelsTag extra;
	// Volume: 0x4000 (a fresh mix) x 0x4000 (channel) x 0x2000 (+0x90)
	// x 0x4000 (+0x94) x 0x2000 (+0x9C) x 0x2000 (device) x 0x4000
	// (extra), each product shifted right by 14: 0x800.
	// Middle: 100 x 100 x 50 x 100 x 100 x 100 x 200, each over 100: 100.
	// Panning: 0x2000 + 0x1000 (+0x90) - 0x800 (+0x9C): 0x2800.
	Levels(channel.Levels, 0x4000, 100, 0x2000, VolumeStruct::Changed);
	Levels(set90, 0x2000, 50, 0x3000, VolumeStruct::Changed);
	Levels(set94, 0x4000, 100, 0x2000, VolumeStruct::Changed);
	Levels(set9C, 0x2000, 100, 0x1800);
	Levels(device.Levels, 0x2000, 100, 0x2000);
	Levels(extra, 0x4000, 200, 0x2000);
	device.unknown_E8 = &extra;
	channel.Device = &device;
	channel.unknown_90 = reinterpret_cast<std::intptr_t>(&set90);
	channel.unknown_94 = reinterpret_cast<std::intptr_t>(&set94);
	channel.unknown_98 = 0;
	channel.unknown_9C = reinterpret_cast<std::intptr_t>(&set9C);
	Levels(channel.Mixed, 1, 2, 3);
	channel.MixLevels();
	Check("MixLevels: the volumes multiply", channel.Mixed.Volume.Current == (0x800 << 16));
	Check("MixLevels: the middle levels", channel.Mixed.unknown_28.Current == (100 << 16));
	Check("MixLevels: the pannings add up", channel.Mixed.Pan.Current == (0x2800 << 16));
	Check("MixLevels: the channel's own Changed flags are cleared", (channel.Levels.Volume.Flags & VolumeStruct::Changed) == 0
		&& (channel.Levels.unknown_28.Flags & VolumeStruct::Changed) == 0 && (channel.Levels.Pan.Flags & VolumeStruct::Changed) == 0);
	Check("MixLevels: and those of the set at +0x90 only", (set90.Volume.Flags & VolumeStruct::Changed) == 0
		&& (set90.Pan.Flags & VolumeStruct::Changed) == 0 && (set94.Volume.Flags & VolumeStruct::Changed) != 0);
	Check("MixLevels: the sets are only read", set9C.Volume.Current == Centre && device.Levels.Volume.Current == Centre);

	device.unknown_E8 = nullptr;
	channel.MixLevels();
	// Without the extra set the middle level stays at 50.
	Check("MixLevels: no extra set", channel.Mixed.Volume.Current == (0x800 << 16) && channel.Mixed.unknown_28.Current == (50 << 16));
	channel.Device = nullptr;
	channel.MixLevels();
	// Without a device its half volume is missing too: 0x1000.
	Check("MixLevels: no device", channel.Mixed.Volume.Current == (0x1000 << 16) && channel.Mixed.Pan.Current == (0x2800 << 16));
	channel.unknown_90 = 0;
	channel.unknown_94 = 0;
	channel.unknown_9C = 0;
	channel.Device = &device;

	// Start.
	AudioSoundTag sound;
	sound.Init();
	calls.clear();
	channel.unknown_168 = reinterpret_cast<std::intptr_t>(&sound);
	channel.Flags = 1;
	Check("Start: a playing channel", static_cast<unsigned>(channel.Start()) == 0x800F0000u && calls.empty());
	channel.Flags = 0x1C;
	Check("Start: a paused channel", static_cast<unsigned>(channel.Start()) == 0x800F0000u && calls.empty());
	channel.Flags = 0x18;
	channel.unknown_168 = 0;
	Check("Start: no sound", static_cast<unsigned>(channel.Start()) == 0x80070000u && calls.empty() && channel.Flags == 0x18);
	channel.unknown_168 = reinterpret_cast<std::intptr_t>(&sound);
	// The channel's volume is asked to be a quarter at once; Start
	// brings it there and mixes it with the device's half: an eighth.
	Levels(channel.Levels, 0x4000, 100, 0x2000);
	channel.Levels.Volume.Set(0x1000);
	startResult = 0;
	Check("Start: the device takes it", channel.Start() == 0 && calls == "L2G2U2" && channel.Flags == 0x19);
	Check("Start: the levels were updated and mixed", channel.Levels.Volume.Current == (0x1000 << 16)
		&& channel.Mixed.Volume.Current == (0x800 << 16));
	calls.clear();
	channel.Flags = 8;
	startResult = 5;
	Check("Start: the device refuses", channel.Start() == 5 && calls == "L2G2U2" && channel.Flags == 8);
	startResult = 0;
	channel.Flags = 0;
	channel.unknown_168 = 0;
}

void TestDevice()
{
	AudioDeviceTag device;
	device.Channels.InitHead();
	Check("FindChannel: a device without channels", device.FindChannel(1) == nullptr && device.TakeChannel(5) == nullptr);
	AudioChannelTag * const c = channels;
	for (int i = 0; i < 4; ++i) {
		c[i].Flags = 0;
		c[i].Group = 1;
		c[i].Priority = 0;
		c[i].Callback = nullptr;
		device.Channels.AddTail(&c[i]);
	}

	// The group.
	c[0].Group = 2;
	Check("FindChannel: the first free channel of the group", device.FindChannel(1) == &c[1] && device.FindChannel(2) == &c[0]);
	Check("FindChannel: -1 means group 1", device.FindChannel(-1) == &c[1]);
	Check("FindChannel: a group without channels", device.FindChannel(3) == nullptr);
	c[0].Group = 1;

	// A taken channel (flag 8) still counts as free; playing, paused and
	// held ones (1, 4, 0x10) do not.
	c[0].Flags = 1;
	c[1].Flags = 4;
	c[2].Flags = 0x10;
	c[3].Flags = 8;
	Check("FindChannel: flags 1, 4 and 0x10 are passed over", device.FindChannel(1) == &c[3]);

	// None free. Playing: c0 (priority 5) and c3 (4); not playing: c1
	// (held, 3) and c2 (paused, 2). The lowest idle priority (2) is no
	// higher than the lowest playing one (4): c2.
	c[0].Flags = 1;
	c[0].Priority = 5;
	c[1].Flags = 0x10;
	c[1].Priority = 3;
	c[2].Flags = 4;
	c[2].Priority = 2;
	c[3].Flags = 1;
	c[3].Priority = 4;
	Check("FindChannel: the idle channel of the lowest priority", device.FindChannel(1) == &c[2]);
	c[2].Priority = 6;
	c[1].Priority = 5;
	Check("FindChannel: a playing channel of a lower priority than every idle one", device.FindChannel(1) == &c[3]);
	c[1].Priority = 4;
	Check("FindChannel: an idle channel wins a tie", device.FindChannel(1) == &c[1]);
	// An idle channel at priority 0x7F or above is never found.
	c[1].Priority = 0x7F;
	c[2].Priority = 0x7F;

	// Two playing channels of one priority: the later one only when its
	// mixed volume is 0x666 or more below the earlier one's.
	c[0].Priority = 4;
	c[0].Mixed.Volume.Current = 0x2000;
	c[3].Mixed.Volume.Current = 0x1000;
	Check("FindChannel: the quieter of two", device.FindChannel(1) == &c[3]);
	c[3].Mixed.Volume.Current = 0x2000 - 0x665;
	Check("FindChannel: not quieter by enough", device.FindChannel(1) == &c[0]);
	c[3].Mixed.Volume.Current = 0x2000 - 0x666;
	Check("FindChannel: quieter by exactly 0x666", device.FindChannel(1) == &c[3]);
	c[3].Mixed.Volume.Current = 0x3000;
	Check("FindChannel: the earlier one when the later is louder", device.FindChannel(1) == &c[0]);

	// TakeChannel: always of group 1, taken for the group given.
	calls.clear();
	c[0].Callback = &Halted;
	c[0].unknown_168 = 3;
	Check("TakeChannel: found and taken", device.TakeChannel(0x1000) == &c[0] && c[0].Group == 0x1000 && c[0].Flags == 9
		&& calls == "L0S0U0C0" && c[0].unknown_168 == 0);
	c[0].Callback = nullptr;

	// Halt / Pause / Resume by group. c0 is group 0x1000 now.
	for (int i = 0; i < 4; ++i) {
		c[i].Flags = 1;
		c[i].unknown_168 = 1;
	}
	c[2].Flags = 0;
	calls.clear();
	device.HaltChannels(1);
	Check("HaltChannels: one group", calls == "L1S1U1L2U2L3S3U3" && c[0].unknown_168 == 1 && c[1].unknown_168 == 0);
	calls.clear();
	device.HaltChannels(-1);
	Check("HaltChannels: all", calls == "L0S0U0L1S1U1L2U2L3S3U3");
	calls.clear();
	device.PauseChannels(1);
	Check("PauseChannels: the playing ones of the group", calls == "L1P1U1L3P3U3" && c[0].Flags == 1 && c[1].Flags == 4
		&& c[2].Flags == 0 && c[3].Flags == 4);
	calls.clear();
	device.PauseChannels(-1);
	Check("PauseChannels: all that still play", calls == "L0P0U0" && c[0].Flags == 4);
	calls.clear();
	device.ResumeChannels(1);
	Check("ResumeChannels: the paused ones of the group", calls == "L1R1U1L3R3U3" && c[0].Flags == 4 && c[1].Flags == 1
		&& c[3].Flags == 1);
	calls.clear();
	device.ResumeChannels(-1);
	Check("ResumeChannels: all that are still paused", calls == "L0R0U0" && c[0].Flags == 1);
	for (int i = 0; i < 4; ++i) {
		c[i].Flags = 0;
		c[i].Group = 0;
		c[i].Priority = 0;
		c[i].unknown_168 = 0;
		c[i].InitNode();
	}
}

void TestPauseSwitches()
{
	// Events.
	static AudioEventTag waiting;
	static AudioEventTag playing;
	AudioEventTag::List.InitHead();
	waiting.State = 2;
	waiting.DueTime = 5000;
	playing.State = 3;
	playing.DueTime = 700;
	playing.PauseCount = 1;
	AudioEventTag::List.AddTail(&waiting);
	AudioEventTag::List.AddTail(&playing);
	int const savedStarted = AudioController::SystemStarted;
	AudioController::SystemStarted = 0;
	now = 1000;
	AudioEventTag::PauseAll();
	AudioEventTag::ResumeAll();
	Check("PauseAll / ResumeAll: nothing while the sound system is not started", waiting.PauseCount == 0 && playing.PauseCount == 1
		&& waiting.DueTime == 5000);
	AudioController::SystemStarted = 1;
	AudioEventTag::PauseAll();
	Check("PauseAll: a waiting event keeps the time that was left", waiting.PauseCount == 1 && waiting.DueTime == 4000);
	Check("PauseAll: any other event only counts", playing.PauseCount == 2 && playing.DueTime == 700);
	now = 1500;
	AudioEventTag::ResumeAll();
	Check("ResumeAll: the waiting event is due later", waiting.PauseCount == 0 && waiting.DueTime == 5500
		&& playing.PauseCount == 1 && playing.DueTime == 700);
	AudioEventTag::ResumeAll();
	Check("ResumeAll: never below none", waiting.PauseCount == 0 && waiting.DueTime == 5500 && playing.PauseCount == 0);

	// The switches. A device with a playing channel of group 1 (c1) and
	// one of group 2 (c2), a tracked sound, the taunt stream on c3.
	static AudioDeviceTag device;
	device.Channels.InitHead();
	AudioChannelTag * const c = channels;
	c[1].Group = 1;
	c[1].Flags = 1;
	c[2].Group = 2;
	c[2].Flags = 1;
	c[3].Group = 0x1000;
	c[3].Flags = 1;
	device.Channels.AddTail(&c[1]);
	device.Channels.AddTail(&c[2]);
	device.Channels.AddTail(&c[3]);
	AudioDeviceTag * const savedDevice = Audio::Device;
	Audio::Device = &device;
	static VocTrackedSound tracked;
	VocClass::TrackedList.InitHead();
	VocClass::TrackedList.AddTail(&tracked);
	static AudioStream taunts;
	taunts.Channel = &c[3];
	taunts.Flags = 1;
	AudioStream * const savedInstance = AudioStream::Instance;
	AudioStream * const savedStream = VoxClass::Stream;
	AudioStream::Instance = &taunts;
	VoxClass::Stream = nullptr;
	VoxClass::PauseCount = 0;
	int const savedChrono = ChronoScreenEffect::Status;
	ChronoScreenEffect::Status = 0;

	Audio::PauseEffects();
	Check("PauseEffects: the device's channels of group 1", c[1].Flags == 4 && c[2].Flags == 1 && c[3].Flags == 1);
	Check("PauseEffects: the events and the tracked sounds", waiting.PauseCount == 1 && playing.PauseCount == 1
		&& tracked.PauseCount == 1);
	Check("PauseEffects: not the announcer", VoxClass::PauseCount == 0 && taunts.PauseCount == 0);
	Audio::ResumeEffects();
	Check("ResumeEffects: all back", c[1].Flags == 1 && waiting.PauseCount == 0 && playing.PauseCount == 0
		&& tracked.PauseCount == 0);

	Audio::Pause();
	Check("Pause: the effects", c[1].Flags == 4 && c[2].Flags == 1 && waiting.PauseCount == 1 && tracked.PauseCount == 1);
	Check("Pause: the announcer and the taunt stream", VoxClass::PauseCount == 1 && taunts.PauseCount == 1 && taunts.Flags == 2
		&& c[3].Flags == 4);
	Audio::Resume();
	Check("Resume: all back", c[1].Flags == 1 && waiting.PauseCount == 0 && tracked.PauseCount == 0 && VoxClass::PauseCount == 0
		&& taunts.PauseCount == 0 && taunts.Flags == 1 && c[3].Flags == 1);

	// While the chrono screen effect runs the effects are left alone.
	ChronoScreenEffect::Status = 1;
	Audio::Pause();
	Check("Pause: not the effects during the chrono effect", c[1].Flags == 1 && waiting.PauseCount == 0 && tracked.PauseCount == 0
		&& VoxClass::PauseCount == 1 && taunts.PauseCount == 1);
	// Resume does not ask: the effects are resumed in every case.
	c[1].Flags = 4;
	waiting.PauseCount = 2;
	tracked.PauseCount = 2;
	Audio::Resume();
	Check("Resume: the effects in every case", c[1].Flags == 1 && waiting.PauseCount == 1 && tracked.PauseCount == 1
		&& VoxClass::PauseCount == 0 && taunts.PauseCount == 0);
	ChronoScreenEffect::Status = 0;

	// Without a device the rest still happens.
	Audio::Device = nullptr;
	c[1].Flags = 1;
	Audio::PauseEffects();
	Check("PauseEffects: no device", c[1].Flags == 1 && waiting.PauseCount == 2 && tracked.PauseCount == 2);
	Audio::ResumeEffects();
	Audio::Pause();
	Audio::Resume();
	Check("Pause / Resume: no device", c[1].Flags == 1 && waiting.PauseCount == 1 && tracked.PauseCount == 1
		&& VoxClass::PauseCount == 0);

	ChronoScreenEffect::Status = savedChrono;
	AudioStream::Instance = savedInstance;
	VoxClass::Stream = savedStream;
	Audio::Device = savedDevice;
	VocClass::TrackedList.InitHead();
	AudioEventTag::List.InitHead();
	AudioController::SystemStarted = savedStarted;
}

} // namespace

int main()
{
	Game::AudioGetTimeCallback = &Clock;
	SetUpDriver();
	TestSoundAndHandlers();
	TestTakeAndReset();
	TestMixAndStart();
	TestDevice();
	TestPauseSwitches();
	Game::AudioGetTimeCallback = nullptr;

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
