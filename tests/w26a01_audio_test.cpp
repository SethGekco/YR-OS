// The sound system's functions nothing calls (wave 26, batch A01): the
// index's entry written back, the sample cache's find, forget and free, the
// ring helpers, the mixer's device and driver walks, a device's release and
// dump, the thread timing's due test and line, the events' helpers, a
// stream's busy count and flags, a buffer cursor's restart and a fade in.
// Expected values by hand from the disassembly (the dump's lines worked out
// in the comments).
// VERIFIES 0x4016B0
// VERIFIES 0x401BB0
// VERIFIES 0x401BE0
// VERIFIES 0x401EF0
// VERIFIES 0x402850
// VERIFIES 0x402900
// VERIFIES 0x402BB0
// VERIFIES 0x402C40
// VERIFIES 0x4031D0
// VERIFIES 0x403210
// VERIFIES 0x403310
// VERIFIES 0x4038E0
// VERIFIES 0x4039C0
// VERIFIES 0x403A80
// VERIFIES 0x4050C0
// VERIFIES 0x4059F0
// VERIFIES 0x405A00
// VERIFIES 0x406190
// VERIFIES 0x406250
// VERIFIES 0x4062C0
// VERIFIES 0x406320
// VERIFIES 0x406340
// VERIFIES 0x406360
// VERIFIES 0x406760
// VERIFIES 0x406DE0
// VERIFIES 0x406E60
// VERIFIES 0x407060
// VERIFIES 0x407330
// VERIFIES 0x407380
// VERIFIES 0x407400
// VERIFIES 0x407F90
// VERIFIES 0x408150
// VERIFIES 0x4092B0
#include "audio/audiobuffer.h"
#include "audio/audiocontroller.h"
#include "audio/audioidxdata.h"
#include "audio/audiostream.h"
#include "audio/vocclass.h"
#include "game/globals.h"
#include "ui/sessionipb.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>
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

unsigned long long Now = 100;
unsigned long long Clock()
{
	return Now;
}

std::vector<std::string> Lines;
void Print(char const * text)
{
	Lines.push_back(text);
}

void TestIndexEntry()
{
	AudioIDXEntry entries[2] = {};
	entries[1].Flags = 8 | 2;
	entries[1].SampleRate = 1;
	AudioIDXData index;
	index.Samples = entries;
	index.SampleCount = 2;
	AudioSampleData info;
	info.SampleRate = 11025;
	info.NumChannels = 2;
	info.BytesPerSample = 2;
	index.SetSampleInformation(1, &info);
	Check("entry: stereo 16-bit", entries[1].SampleRate == 11025 && entries[1].Flags == 5);
	info.NumChannels = 1;
	info.BytesPerSample = 2;
	index.SetSampleInformation(1, &info);
	Check("entry: mono 16-bit", entries[1].Flags == 4);
	info.NumChannels = 2;
	info.BytesPerSample = 1;
	info.SampleRate = 22050;
	index.SetSampleInformation(0, &info);
	Check("entry: stereo 8-bit", entries[0].Flags == 1 && entries[0].SampleRate == 22050);
	info.NumChannels = 3;
	info.BytesPerSample = 4;
	index.SetSampleInformation(0, &info);
	Check("entry: neither", entries[0].Flags == 0);
	index.Samples = nullptr;
}

// A sample taken from the cache's pool, in no ring, with an empty sound.
AudioSampleTag * NewSample(AudioSampleCacheTag * cache, int id, int loaded)
{
	AudioSampleTag * const sample = new (cache->SamplePool->Take()) AudioSampleTag;
	sample->InitNode();
	sample->ID = id;
	sample->Loaded = loaded;
	sample->Cache = cache;
	sample->Sound.Init();
	return sample;
}

void TestCache()
{
	AudioSampleCacheTag * const cache = AudioSampleCacheTag::Create(nullptr, 4 * (8 + 0x1C), 4, 8);
	Check("cache: made", cache != nullptr && cache->SamplePool->FreeCount() == 4);
	if (cache == nullptr) {
		return;
	}
	// The ring, front to back: c (id 7, loaded), b (id 5, not loaded), a (id 5, loaded).
	AudioSampleTag * const a = NewSample(cache, 5, 1);
	AudioSampleTag * const b = NewSample(cache, 5, 0);
	AudioSampleTag * const c = NewSample(cache, 7, 1);
	cache->Samples.AddHead(a);
	cache->Samples.AddHead(b);
	cache->Samples.AddHead(c);
	Check("find: the loaded one of the id", cache->Find(5) == a && cache->Find(7) == c);
	Check("find: none", cache->Find(6) == nullptr);
	cache->ForgetLoaded();
	Check("forget: none loaded", a->Loaded == 0 && b->Loaded == 0 && c->Loaded == 0 && cache->Find(5) == nullptr
		&& cache->Find(7) == nullptr);

	// The last sample nobody uses, from the back: a is used, b is not.
	a->Use();
	Check("free last unused: 1", cache->FreeLastUnused() == 1);
	Check("free last unused: b out of the ring, its block back", cache->Samples.Next == c && c->Next == a
		&& a->Next == &cache->Samples && cache->SamplePool->FreeCount() == 2);
	c->Use();
	Check("free last unused: all used, 0", cache->FreeLastUnused() == 0 && cache->SamplePool->FreeCount() == 2);
	c->Release();
	Check("free last unused: c", cache->FreeLastUnused() == 1 && cache->Samples.Next == a
		&& cache->SamplePool->FreeCount() == 3);
	a->Release();
	cache->Destroy();

	AudioSampleCacheTag * const empty = AudioSampleCacheTag::Create(nullptr, 0x100, 2, 8);
	Check("free last unused: an empty ring, 0", empty != nullptr && empty->FreeLastUnused() == 0);
	empty->ForgetLoaded();
	if (empty != nullptr) {
		empty->Destroy();
	}
}

AudioListNode Keyed(std::uintptr_t key)
{
	AudioListNode node;
	node.InitNode();
	node.Key = key;
	return node;
}

void TestLists()
{
	AudioListNode head;
	head.InitHead();
	AudioListNode n5 = Keyed(5);
	AudioListNode n9 = Keyed(9);
	AudioListNode n7 = Keyed(7);
	AudioListNode n7b = Keyed(7);
	AudioListNode n1 = Keyed(1);
	head.AddSortedDescending(&n5); // empty: at the end
	head.AddSortedDescending(&n9); // before 5
	head.AddSortedDescending(&n7); // before 5, after 9
	head.AddSortedDescending(&n7b); // before the first not above 7: the other 7
	head.AddSortedDescending(&n1); // at the end
	Check("descending: 9 7 7 5 1", head.Next == &n9 && n9.Next == &n7b && n7b.Next == &n7 && n7.Next == &n5
		&& n5.Next == &n1 && n1.Next == &head && head.Prev == &n1 && n7.Prev == &n7b && n1.Prev == &n5);
	AudioListNode minus = Keyed(static_cast<std::uintptr_t>(-3));
	head.AddSortedDescending(&minus); // signed: below 1
	Check("descending: a negative key last", n1.Next == &minus && minus.Next == &head);

	Check("at: 0 and 2", head.GetAt(0) == &n9 && head.GetAt(2) == &n7);
	Check("at: the last", head.GetAt(5) == &minus);
	Check("at: past the end", head.GetAt(6) == nullptr && head.GetAt(-1) == nullptr);
	AudioListNode none;
	none.InitHead();
	Check("at: an empty ring", none.GetAt(0) == nullptr);

	// Moved before n_x of another ring: other = x, then the six, then y.
	AudioListNode other;
	other.InitHead();
	AudioListNode x = Keyed(0);
	AudioListNode y = Keyed(0);
	other.AddTail(&x);
	other.AddTail(&y);
	head.MoveAllBefore(&y);
	Check("move: the entries before y", other.Next == &x && x.Next == &n9 && n9.Prev == &x && minus.Next == &y
		&& y.Prev == &minus && y.Next == &other && other.Prev == &y);
	Check("move: the head empty", head.Next == &head && head.Prev == &head
		&& head.Key == reinterpret_cast<std::uintptr_t>(&head));
	none.Key = 0; // not its own address: MoveAllBefore of an empty ring does nothing
	none.MoveAllBefore(&x);
	Check("move: an empty ring, nothing", none.Next == &none && none.Key == 0 && other.Next == &x);
	// Onto the end of the ring `other` heads.
	AudioListNode third;
	third.InitHead();
	x.Remove();
	third.AddTail(&x);
	third.MoveAllBefore(&other);
	Check("move: to a ring's end", y.Next == &x && x.Next == &other && other.Prev == &x && third.Next == &third);

	AudioChannelTag channel;
	AudioListNode ring;
	ring.InitHead();
	channel.InitNode();
	channel.Key = 9;
	ring.AddTail(&channel);
	channel.ClearPrevAndKey();
	Check("clear: Prev and Key, Next kept", channel.Prev == nullptr && channel.Key == 0 && channel.Next == &ring);
}

// The mixer's stand-ins: drivers and devices counted.
int StopDevices = 0;
int CloseNodes = 0;
std::vector<AudioDeviceTag *> Mixed;

void StopDevice(AudioDeviceTag *)
{
	++StopDevices;
}

void CloseNode(AudioDriverNodeTag *)
{
	++CloseNodes;
}

int Mix(AudioDeviceTag * device)
{
	Mixed.push_back(device);
	return 0;
}

AudioDeviceDriverTag Driver;

AudioDriverNodeTag * NewNode(int opened)
{
	AudioDriverNodeTag * const node = new AudioDriverNodeTag;
	node->InitNode();
	node->Driver = &Driver;
	node->Opened = opened;
	Driver.State |= 1;
	Audio::Drivers.AddTail(node);
	return node;
}

AudioDeviceTag * NewDevice(AudioDriverNodeTag * node, int slot)
{
	AudioDeviceTag * const device = new AudioDeviceTag();
	device->InitNode();
	device->Channels.InitHead();
	device->Node = node;
	device->NodeIndex = slot;
	device->UseCount = 1;
	device->Mix = &Mix;
	node->Devices[slot] = device;
	++node->DeviceCount;
	Audio::Devices.AddTail(device);
	return device;
}

void TestMixer()
{
	Driver.Name = "w26a01";
	Driver.StopDevice = &StopDevice;
	Driver.Close = &CloseNode;
	Audio::StartMixer();
	AudioListNode * first = &Audio::Drivers;
	Audio::FirstDevice(&first);
	Check("first device: none", first == nullptr);
	Check("slots: no drivers", Audio::CountDeviceSlots() == 0);
	AudioDriverNodeTag * const one = NewNode(2);
	AudioDriverNodeTag * const two = NewNode(3);
	Check("slots: 2 + 3", Audio::CountDeviceSlots() == 5);
	AudioDeviceTag * const a = NewDevice(one, 0);
	AudioDeviceTag * const b = NewDevice(one, 1);
	AudioDeviceTag * const c = NewDevice(two, 0);
	Audio::FirstDevice(&first);
	Check("first device: a", first == a);

	b->unknown_0C = 2;
	Audio::MixDevices();
	Check("mix: a and c, b passed over", Mixed.size() == 2 && Mixed[0] == a && Mixed[1] == c);
	Mixed.clear();
	b->unknown_0C = 1;
	Audio::MixerBusy = 1;
	Audio::MixDevices();
	Check("mix: busy, none", Mixed.empty());
	Audio::MixerBusy = 0;
	Audio::MixerStarted = 0;
	Audio::MixDevices();
	Check("mix: not started, none", Mixed.empty());
	Audio::MixerStarted = 1;
	Audio::MixDevices();
	Check("mix: all three", Mixed.size() == 3 && Mixed[1] == b);

	// Release: one use less; at none the device closes.
	a->UseCount = 2;
	a->Release();
	Check("release: one use left, open", a->UseCount == 1 && Audio::Devices.Next == a && StopDevices == 0);
	a->Release();
	Check("release: closed", Audio::Devices.Next == b && StopDevices == 1 && one->Devices[0] == nullptr
		&& one->DeviceCount == 1 && Audio::MixerBusy == 0);
	b->UseCount = 0;
	b->Release(); // never below 0: closed as well
	Check("release: from 0, closed", Audio::Devices.Next == c && StopDevices == 2 && one->DeviceCount == 0);

	NewDevice(one, 0);
	Audio::CloseDevices();
	Check("close devices: all", Audio::Devices.Next == &Audio::Devices && StopDevices == 4 && one->DeviceCount == 0
		&& two->DeviceCount == 0 && two->Devices[0] == nullptr && Audio::MixerBusy == 0);
	Audio::MixerBusy = 0;
	Audio::CloseDevices();
	Check("close devices: none left", StopDevices == 4 && Audio::MixerBusy == 0);

	Audio::unknown_87DE28 = 1;
	Audio::CloseDrivers();
	Check("close drivers: both", CloseNodes == 2 && Audio::Drivers.Next == &Audio::Drivers && (Driver.State & 1) == 0
		&& Audio::unknown_87DE28 == 0);
	Check("slots: none again", Audio::CountDeviceSlots() == 0);
}

// The sound system's own device: a driver whose node has one slot, a
// device that takes `Most` channels, and channels that open.
int Most = 16;
int OpenNode(AudioDriverNodeTag * node)
{
	node->Opened = 1;
	return 0;
}
int StartDeviceAt(AudioDeviceTag * device)
{
	device->unknown_F4 = Most;
	return 0;
}
int ChannelOpen(AudioChannelTag *)
{
	return 0;
}
void ChannelQuiet(AudioChannelTag *)
{
}
int ChannelClose(AudioChannelTag *)
{
	return 0;
}

void TestOwnDevice()
{
	static AudioDriverTag channels;
	channels.Open = &ChannelOpen;
	channels.Close = &ChannelClose;
	channels.Lock = &ChannelQuiet;
	channels.Unlock = &ChannelQuiet;
	channels.Stop = &ChannelQuiet;
	static AudioDeviceDriverTag driver;
	driver.Name = "w26a01 own";
	driver.Open = &OpenNode;
	driver.Close = &CloseNode;
	driver.StartDevice = &StartDeviceAt;
	driver.StopDevice = &StopDevice;
	driver.ChannelDriver = &channels;
	AudioDeviceDriverTag * const before = Audio::StartDriver;
	Audio::StartDriver = &driver;
	Audio::StartMixer();
	CloseNodes = 0;
	StopDevices = 0;

	Check("open device: 16 channels, 1", Audio::OpenDevice() == 1 && Audio::Device != nullptr);
	AudioDeviceTag * const device = Audio::Device;
	Check("open device: 22,050 Hz 16-bit stereo PCM, sixteen channels", device != nullptr
		&& device->Format.SampleRate == 22050 && device->Format.NumChannels == 2 && device->Format.BytesPerSample == 2
		&& device->Format.Format == 0 && device->Format.Data == 4 && device->Format.ByteRate == 88200
		&& device->ChannelCount == 16 && Audio::CountDeviceSlots() == 1);
	Audio::CloseDevice();
	Check("close device: closed and forgotten", Audio::Device == nullptr && StopDevices == 1
		&& Audio::Devices.Next == &Audio::Devices);
	Audio::CloseDevice();
	Check("close device: none, nothing", StopDevices == 1);
	Audio::CloseDrivers();

	// Ten channels at most: 0, the device kept.
	Most = 10;
	Check("open device: ten channels, 0", Audio::OpenDevice() == 0 && Audio::Device != nullptr
		&& Audio::Device->ChannelCount == 10);
	Audio::CloseDevice();
	Audio::CloseDrivers();
	Check("own device: two nodes closed", CloseNodes == 2);
	Audio::StartDriver = before;
}

void TestTiming()
{
	SessionIpb::ThreadTimingType timing;
	timing.Expected = 33;
	timing.Last = 100;
	Check("due: 32 ticks, no", !timing.IsDue(132));
	Check("due: 33 ticks, yes", timing.IsDue(133));
	timing.Last = 200;
	Check("due: before Last (unsigned), yes", timing.IsDue(100));

	// Rounds changed: the spinner moves on, from the last back to the first.
	Game::AudioGetTimeCallback = &Clock;
	Now = 100;
	SessionIpb::ThreadTimingType line;
	line.Init(); // Unknown40 5000
	line.Expected = 33;
	line.Delta = 10;
	line.Longest = 40;
	line.Peak = 20;
	line.Overruns = 2;
	line.Rounds = 7;
	line.Unknown54 = 3;
	char buffer[200] = {};
	line.Describe(buffer);
	Check("describe: the line", std::strcmp(buffer, "00033ms (0010,0040,0020,~ 2) | \n") == 0);
	Check("describe: the spinner from the start, Rounds noted", line.Unknown54 == 0 && line.Unknown50 == 7
		&& line.Longest == 40 && line.Unknown38 == 0);
	line.Describe(buffer);
	Check("describe: Rounds unchanged, the same character", line.Unknown54 == 0 && buffer[29] == '|');
	line.Rounds = 8;
	line.Describe(buffer);
	Check("describe: the next character", line.Unknown54 == 1 && std::strcmp(buffer, "00033ms (0010,0040,0020,~ 2) / \n") == 0);
	// More than 5000 since Unknown38: Longest back to Expected.
	Now = 5001;
	line.Describe(buffer);
	Check("describe: Longest set back", line.Longest == 33 && line.Unknown38 == 5001
		&& std::strcmp(buffer, "00033ms (0010,0033,0020,~ 2) / \n") == 0);
	Now = 10001;
	line.Describe(buffer);
	Check("describe: 5000 exactly, kept", line.Unknown38 == 5001);
	Game::AudioGetTimeCallback = nullptr;
}

AudioChannelTag * DumpChannel(AudioDeviceTag & device, unsigned flags, int group, unsigned rate, unsigned format,
	unsigned channels, unsigned bytes, int changed, int extra, int priority, int volume)
{
	AudioChannelTag * const channel = new AudioChannelTag;
	channel->InitNode();
	channel->Flags = flags;
	channel->Group = group;
	channel->Format.SampleRate = rate;
	channel->Format.Format = format;
	channel->Format.NumChannels = channels;
	channel->Format.BytesPerSample = bytes;
	channel->FormatChanged = changed;
	channel->unknown_1A0 = extra;
	channel->Priority = priority;
	channel->Mixed.Volume.Current = volume << 16;
	device.Channels.AddTail(channel);
	return channel;
}

void TestDump()
{
	Game::AudioGetTimeCallback = &Clock;
	Now = 100;
	AudioDeviceDriverTag driver;
	driver.Name = "Drv";
	AudioDriverNodeTag node;
	node.Driver = &driver;
	AudioDeviceTag device;
	device.Node = &node;
	device.CreatedIndex = 3;
	device.Channels.InitHead();
	device.Timing.Init();
	device.Timing.Expected = 33;
	device.Timing.Delta = 10;
	device.Timing.Longest = 40;
	device.Timing.Peak = 20;
	device.Timing.Overruns = 2;
	device.Timing.Rounds = 5;
	device.Timing.Unknown50 = 5;
	device.Timing.Unknown54 = 1;
	// MixTiming all 0: 0 + 0 < 100 sets Longest to Expected (0).
	device.unknown_1D8 = 4;
	device.unknown_1DC = 8;
	device.unknown_1E0 = 0;
	// 22,050 Hz 16-bit stereo, changed: "22-16-S* "; 0x2000 is 50 %.
	AudioChannelTag * const c0 = DumpChannel(device, 1, 1, 22050, 0, 2, 2, 1, 0, 5, 0x2000);
	// ADPCM (4 bits) mono 11,025 Hz with +0x1A0: "11- 4-M +".
	AudioChannelTag * const c1 = DumpChannel(device, 4, 0x1000, 11025, 1, 1, 2, 0, 1, 0, 0);
	// Nothing: rate 0, 8 bits, no channels (S), priority -1; full volume 100 %.
	AudioChannelTag * const c2 = DumpChannel(device, 8, 0, 0, 0, 0, 1, 0, 0, -1, 0x4000);
	Lines.clear();
	device.Dump(&Print, 0);
	std::vector<std::string> const expected = {
		"Audio Device Dump ---------------------\n",
		"Drv (3)\n",
		"mixer:00033ms (0010,0040,0020,~ 2) / \n",
		"level:00000ms (0000,0000,0000,~ 0) | \n",
		"Frames: 4 Oversamp: 8 Lag: 0",
		"Chan:TYPE: STATE : FORMAT  :PRI :VOL:\n",
		"# 0 :STD :PLAYING:22-16-S* :   5: 50:\n",
		"# 1 :USER:PAUSED :11- 4-M +:   0:  0:\n",
		"# 2 :??? :FREE   :00- 8-S  :  -1:100:\n",
		"--------------------------------------\n",
	};
	Check("dump: ten lines", Lines.size() == expected.size());
	for (std::size_t i = 0; i < Lines.size() && i < expected.size(); ++i) {
		if (Lines[i] != expected[i]) {
			std::printf("line %zu: [%s]\n", i, Lines[i].c_str());
		}
		Check("dump: a line", Lines[i] == expected[i]);
	}
	Check("dump: MixTiming's Unknown38 noted", device.MixTiming.Unknown38 == 100);
	Lines.clear();
	device.Dump(&Print, 1);
	Check("dump: the NAME header", Lines.size() == 10 && Lines[5] == "Chan:TYPE: STATE : FORMAT  :PRI :VOL: NAME\n");
	for (AudioChannelTag * channel : {c0, c1, c2}) {
		channel->Remove();
		delete channel;
	}
	Game::AudioGetTimeCallback = nullptr;
}

void TestEvents()
{
	Game::AudioGetTimeCallback = &Clock;
	Now = 100;
	AudioEventClassTag type;
	type.Volume.Current = 0x4000 << 16; // the full level
	std::strcpy(type.Name, "W26A01Boom");
	AudioEventTag event;
	event.Type = &type;
	event.SetVolume(0x2000);
	Check("volume: set at once", event.Levels.Volume.Target == (0x2000 << 16) && event.Levels.Volume.Current == (0x2000 << 16));
	event.SetVolume(0x5000);
	Check("volume: held to 0x4000", event.Levels.Volume.Current == (0x4000 << 16));
	event.SetVolume(0xFFFFFFFFu);
	Check("volume: a negative one is 0x4000 (unsigned)", event.Levels.Volume.Current == (0x4000 << 16));
	type.Volume.Current = 0x2000 << 16; // half
	event.SetVolume(0x4000);
	Check("volume: the type's half", event.Levels.Volume.Current == (0x2000 << 16));

	event.Levels.Pan.Current = 0;
	event.Levels.Pan.Flags = 0;
	event.SetPan(0x3000);
	Check("pan: set, not updated", event.Levels.Pan.Target == (0x3000 << 16) && event.Levels.Pan.Current == 0
		&& (event.Levels.Pan.Flags & VolumeStruct::Immediate) != 0);
	event.SetPan(0x80000000u);
	Check("pan: held to 0x4000", event.Levels.Pan.Target == (0x4000 << 16));

	event.SetRates(1000, 0);
	// (0x4000 << 16) / 1000, unsigned.
	Check("rates: all three", event.Levels.Volume.Step == 1073741 && event.Levels.unknown_28.Step == 1073741
		&& event.Levels.Pan.Step == 1073741 && event.Levels.Volume.Duration == 1000 && event.Levels.Pan.Duration == 1000);
	event.SetRates(0x4000, 1);
	Check("rates: the high half", event.Levels.unknown_28.Step == 0x10000 && event.Levels.unknown_28.Duration == 0x100004000ull);

	type.Control = AudioEventClassTag::ControlLoop | AudioEventClassTag::ControlRandom;
	type.Loop = 0;
	Check("loops: until ended", event.LoopsUntilEnded());
	type.Loop = 2;
	Check("loops: twice, no", !event.LoopsUntilEnded());
	type.Control = AudioEventClassTag::ControlRandom;
	type.Loop = 0;
	Check("loops: no loop control, no", !event.LoopsUntilEnded());

	int const started = AudioController::SystemStarted;
	AudioController::SystemStarted = 0;
	Check("name: not started", std::strcmp(event.GetName(), "no events") == 0);
	AudioController::SystemStarted = 1;
	Check("name: the type's", event.GetName() == type.Name);
	event.Type = nullptr;
	Check("name: no type", std::strcmp(event.GetName(), "unknown") == 0);

	// The descriptions' ring: two, found by name.
	AudioEventClassTag::List.InitHead();
	AudioEventClassTag other;
	std::strcpy(other.Name, "W26A01Bang");
	type.InitNode();
	other.InitNode();
	AudioEventClassTag::List.AddTail(&type);
	AudioEventClassTag::List.AddTail(&other);
	Check("find: by name, any case", AudioEventClassTag::Find("w26a01bang") == &other
		&& AudioEventClassTag::Find("W26A01BOOM") == &type);
	Check("find: none", AudioEventClassTag::Find("W26A01") == nullptr);
	AudioController::SystemStarted = 0;
	Check("find: not started", AudioEventClassTag::Find("W26A01Bang") == nullptr);
	AudioEventClassTag::List.InitHead();

	// The counts: nothing without a sample cache.
	AudioSampleCacheTag * const cache = AudioSampleCacheTag::Instance;
	AudioSampleCacheTag::Instance = nullptr;
	Lines.clear();
	AudioEventTag::DumpCounts(&Print);
	Check("counts: no cache, no lines", Lines.empty());
	AudioSampleCacheTag dummy;
	AudioSampleCacheTag::Instance = &dummy;
	int const count = AudioEventTag::Count;
	int const peak = AudioEventTag::Peak;
	int const tracked = VocClass::TrackedCount;
	int const trackedPeak = VocClass::TrackedPeak;
	AudioEventTag::Count = 3;
	AudioEventTag::Peak = 7;
	VocClass::TrackedCount = 1;
	VocClass::TrackedPeak = 12345;
	AudioEventTag::DumpCounts(&Print);
	Check("counts: two lines", Lines.size() == 2 && Lines[0] == "AudioEvents : 00003 - Max: 00007"
		&& Lines[1] == "StaticSounds: 00001 - Max: 12345");
	AudioSampleCacheTag::Instance = cache;
	VocClass::TrackedCount = tracked;
	VocClass::TrackedPeak = trackedPeak;

	// The stopped events given back: from the pool (flag 1), from the
	// heap (flags 0x81), and one still on (no flag 1).
	AudioPoolTag * const pool = AudioEventTag::Pool;
	AudioEventTag::Pool = AudioPoolTag::Create(2, sizeof(AudioEventTag));
	AudioEventTag::List.InitHead();
	AudioEventTag * const pooled = new (AudioEventTag::Pool->Take()) AudioEventTag;
	AudioEventTag * const heaped = new (::operator new(sizeof(AudioEventTag))) AudioEventTag;
	AudioEventTag * const playing = new (AudioEventTag::Pool->Take()) AudioEventTag;
	for (AudioEventTag * one : {pooled, heaped, playing}) {
		one->InitNode();
		one->Stamp = 9;
		AudioEventTag::List.AddTail(one);
	}
	pooled->Flags = 1;
	heaped->Flags = 0x81;
	playing->Flags = 8;
	AudioEventTag::Count = 3;
	AudioEventTag::FreeStopped();
	Check("not started: nothing given back", AudioEventTag::Count == 3 && AudioEventTag::Pool->FreeCount() == 0);
	AudioController::SystemStarted = 1;
	AudioEventTag::FreeStopped();
	Check("free stopped: two gone, one left", AudioEventTag::Count == 1 && AudioEventTag::List.Next == playing
		&& playing->Next == &AudioEventTag::List && AudioEventTag::Pool->FreeCount() == 1 && pooled->Stamp == 0
		&& playing->Stamp == 9);
	AudioEventTag::List.InitHead();
	AudioPoolTag::Destroy(AudioEventTag::Pool);
	AudioEventTag::Pool = pool;
	AudioEventTag::Count = count;
	AudioEventTag::Peak = peak;
	AudioController::SystemStarted = started;
	Game::AudioGetTimeCallback = nullptr;
}

// The channel callbacks an event gives its channel.
void TestCallbacks()
{
	Game::AudioGetTimeCallback = &Clock;
	Now = 1000;
	AudioEventTag event;
	AudioChannelTag channel;
	channel.Event = &event;
	event.State = 3;
	AudioEventTag::Halted(&channel);
	Check("halted: state 4", event.State == 4);

	// Finished: flag 2 cleared; stopped stays stopped.
	event.Flags = 2 | 8;
	Check("finished: stopped", AudioEventTag::Finished(&channel) == 0 && event.State == 4 && event.Flags == 8);
	// Nothing more: state 4, Delay stored again.
	event.State = 3;
	Check("finished: nothing more", AudioEventTag::Finished(&channel) == 0 && event.State == 4 && event.Delay == 0);
	// More to play without a delay: state 1.
	event.State = 3;
	event.unknown_268 = 1;
	Check("finished: more", AudioEventTag::Finished(&channel) == 0 && event.State == 1);
	// A delay: waiting, due at the clock plus the delay (zero-extended).
	event.State = 3;
	event.unknown_268 = 0;
	event.Delay = -1;
	Check("finished: a delay", AudioEventTag::Finished(&channel) == 0 && event.State == 2 && event.NextState == 1
		&& event.Delay == 0 && event.DueTime == 1000 + 0xFFFFFFFFll);
	// Paused: the delay is the time left.
	event.State = 3;
	event.Delay = 50;
	event.PauseCount = 1;
	Check("finished: a delay while paused", AudioEventTag::Finished(&channel) == 0 && event.State == 2
		&& event.NextState == 1 && event.DueTime == 50);
	Game::AudioGetTimeCallback = nullptr;
}

void TestStreams()
{
	static AudioStream one;
	static AudioStream two;
	one.Busy = 2;
	one.RemoveBusy();
	Check("busy: one less", one.Busy == 1);
	one.RemoveBusy();
	one.RemoveBusy();
	Check("busy: not below 0", one.Busy == 0);

	int const ready = AudioStream::ListReady;
	AudioStream::List.InitHead();
	one.InitNode();
	two.InitNode();
	AudioStream::List.AddTail(&one);
	AudioStream::List.AddTail(&two);
	one.Flags = 4 | 1;
	two.Flags = 4 | 2;
	AudioStream::ListReady = 0;
	AudioStream::ClearStartedAll();
	Check("started: not ready, kept", one.Flags == 5 && two.Flags == 6);
	AudioStream::ListReady = 1;
	AudioStream::ClearStartedAll();
	Check("started: cleared on both", one.Flags == 1 && two.Flags == 2);
	AudioStream::List.InitHead();
	one.InitNode();
	two.InitNode();
	AudioStream::ListReady = ready;
}

void TestCursorAndFade()
{
	AudioBufferItemTag item;
	char bytes[8] = {};
	item.Regions[1].Data = bytes;
	item.Regions[1].Size = 8;
	AudioBufferCursorTag cursor;
	cursor.Which = 1;
	cursor.Start = &item;
	cursor.Current = nullptr;
	cursor.Position = bytes + 5;
	cursor.Pending = 3;
	cursor.Run = 2;
	cursor.Flags = 1 | 4;
	cursor.Limit = 7;
	cursor.Done = 7;
	Check("restart: nothing left, 0", cursor.Restart() == 0);
	Check("restart: back at the start", cursor.Current == &item && cursor.Position == bytes && cursor.Pending == 0
		&& cursor.Run == 0 && cursor.Flags == 4);
	cursor.Start = nullptr;
	cursor.Restart();
	Check("restart: no start item", cursor.Current == nullptr && cursor.Position == nullptr);

	Game::AudioGetTimeCallback = &Clock;
	Now = 777;
	VolumeStruct level;
	level.Flags = VolumeStruct::Immediate;
	level.Current = 0x1000 << 16;
	level.Target = 0x1000 << 16;
	level.FadeIn();
	Check("fade in: to the full level, stamped", level.Target == (0x4000 << 16) && level.LastTime == 777
		&& (level.Flags & VolumeStruct::Immediate) == 0);
	Now = 900;
	level.FadeIn();
	Check("fade in: moving already, not stamped", level.LastTime == 777);
	Game::AudioGetTimeCallback = nullptr;
}

} // namespace

int main()
{
	TestIndexEntry();
	TestCache();
	TestLists();
	TestMixer();
	TestOwnDevice();
	TestTiming();
	TestDump();
	TestEvents();
	TestCallbacks();
	TestStreams();
	TestCursorAndFade();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
