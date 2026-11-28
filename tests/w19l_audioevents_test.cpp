// The sound events' service (wave 19b, lower range): the sample cache's
// fetch, an event's samples and rounds, its step and channel callbacks,
// the description to silence, and the service of all events. The index
// reads a bag of 64 bytes (byte i is i + 1) through a file stand-in; the
// channels' driver records what it is asked; the random generator is
// disabled, so each RandomRanged answers its low bound. Expected values by
// hand from the disassembly (the volume sums and buckets worked out in the
// comments).
// VERIFIES 0x401C00
// VERIFIES 0x404E20
// VERIFIES 0x4048B0
// VERIFIES 0x404700
// VERIFIES 0x4047B0
// VERIFIES 0x405AC0
// VERIFIES 0x4055C0
// VERIFIES 0x4041D0
#include "audio/audiocontroller.h"
#include "audio/audioidxdata.h"
#include "file/rawfileclass.h"
#include "game/globals.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "session/sessionclass.h"

#include <algorithm>
#include <cstdint>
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

// The bag: 64 bytes, byte i is i + 1; Short (when not -1) cuts each read.
class MemBag : public RawFileClass
{
public:
	MemBag() : RawFileClass(nullptr)
	{
		for (int i = 0; i < 64; ++i) {
			Bytes.push_back(static_cast<unsigned char>(i + 1));
		}
	}
	int Seek(int offset, FileSeekMode) override
	{
		++Seeks;
		At = offset;
		return offset;
	}
	int ReadBytes(void * buffer, int count) override
	{
		++Reads;
		int n = count;
		if (Short >= 0) {
			n = std::min(n, Short);
		}
		n = std::min(n, static_cast<int>(Bytes.size()) - At);
		std::memcpy(buffer, Bytes.data() + At, static_cast<std::size_t>(n));
		At += n;
		return n;
	}
	std::vector<unsigned char> Bytes;
	int At = 0;
	int Seeks = 0;
	int Reads = 0;
	int Short = -1;
};

MemBag * bag = nullptr;
AudioIDXData * bagIndex = nullptr;

// Six entries: 0 is 20 bytes at 0 (22050 Hz, mono 8-bit), 1 five at 20,
// 2 empty, 3 eight at 25, 4 four at 33, 5 four at 37.
void MakeIndex()
{
	AudioIDXEntry * const entries = static_cast<AudioIDXEntry *>(::operator new(sizeof(AudioIDXEntry) * 6));
	std::memset(entries, 0, sizeof(AudioIDXEntry) * 6);
	int const offsets[6] = {0, 20, 0, 25, 33, 37};
	int const sizes[6] = {20, 5, 0, 8, 4, 4};
	for (int i = 0; i < 6; ++i) {
		std::snprintf(entries[i].Name, sizeof entries[i].Name, "w19ls%d", i);
		entries[i].Offset = offsets[i];
		entries[i].Size = sizes[i];
		entries[i].SampleRate = 22050;
	}
	bagIndex = new AudioIDXData;
	bagIndex->Samples = entries;
	bagIndex->SampleCount = 6;
	bag = new MemBag;
	bagIndex->BagFile = bag;
}

// A cache of `fragments` fragments of 8 bytes and `samples` samples.
AudioSampleCacheTag * MakeCache(int fragments, int samples)
{
	return AudioSampleCacheTag::Create(bagIndex, fragments * (8 + 0x1C), samples, 8);
}

std::vector<AudioSoundFragmentTag *> Fragments(AudioSampleTag * sample)
{
	std::vector<AudioSoundFragmentTag *> list;
	for (AudioListNode * node = sample->Sound.Fragments.Next; node != &sample->Sound.Fragments; node = node->Next) {
		list.push_back(static_cast<AudioSoundFragmentTag *>(node));
	}
	return list;
}

unsigned char ByteOf(AudioSoundFragmentTag * fragment, int i)
{
	return static_cast<unsigned char *>(fragment->Data)[i];
}

void TestFetch()
{
	AudioSampleCacheTag * const cache = MakeCache(10, 2);
	AudioSampleTag * const first = cache->Fetch(0);
	Check("fetch: a sample", first != nullptr);
	if (first == nullptr) {
		return;
	}
	Check("fetch: its fields", first->ID == 0 && first->Loaded == 1 && first->UseCount == 0 && first->Cache == cache
		&& first->Sound.Format == &first->Info && first->Sound.Data == nullptr && first->Sound.Size == 20);
	std::vector<AudioSoundFragmentTag *> const pieces = Fragments(first);
	// 20 bytes in pieces of 8: 8, 8, 4; bytes 1 .. 20.
	Check("fetch: three fragments", pieces.size() == 3 && pieces[0]->Size == 8 && pieces[1]->Size == 8
		&& pieces[2]->Size == 4 && pieces[0]->Owner == &first->Sound);
	Check("fetch: the bytes", pieces.size() == 3 && ByteOf(pieces[0], 0) == 1 && ByteOf(pieces[0], 7) == 8
		&& ByteOf(pieces[1], 0) == 9 && ByteOf(pieces[2], 3) == 20);
	Check("fetch: the format", first->Info.Data == 4 && first->Info.SampleRate == 22050 && first->Info.NumChannels == 1
		&& first->Info.BytesPerSample == 1 && first->Info.Format == 0);
	Check("fetch: at the ring's front", cache->Samples.Next == first && first->Next == &cache->Samples);
	Check("fetch: the index's sample cleared", bagIndex->CurrentSampleFile == nullptr);
	Check("fetch: one seek, three reads", bag->Seeks == 1 && bag->Reads == 3);

	// Loaded already: the same, nothing read.
	Check("fetch: cached", cache->Fetch(0) == first && bag->Seeks == 1);
	AudioSampleTag * const third = cache->Fetch(3);
	Check("fetch: a second one in front", third != nullptr && cache->Samples.Next == third && third->Next == first);
	Check("fetch: one fragment of 8 (bytes 26 .. 33)", third != nullptr && third->Sound.Size == 8
		&& Fragments(third).size() == 1 && ByteOf(Fragments(third)[0], 0) == 26);
	Check("fetch: a cached one moves to the front", cache->Fetch(0) == first && cache->Samples.Next == first
		&& first->Next == third);

	// No sample block left: the last unused sample (3) is freed.
	first->Use();
	AudioSampleTag * const second = cache->Fetch(1);
	Check("fetch: room made", second != nullptr && second->ID == 1 && second->Sound.Size == 5
		&& cache->Samples.Next == second && second->Next == first && first->Next == &cache->Samples);
	// Both used: none; the index's sample cleared.
	if (second != nullptr) {
		second->Use();
	}
	Check("fetch: no room", cache->Fetch(3) == nullptr && bagIndex->CurrentSampleFile == nullptr
		&& cache->Samples.Next == second && second->Next == first);
	// An entry that does not start: null, the index's sample left set.
	Check("fetch: an empty entry", cache->Fetch(2) == nullptr && bagIndex->CurrentSampleFile == bag);
	bagIndex->ClearCurrentSample();
	cache->Destroy();
}

void TestFetchFragments()
{
	AudioSampleCacheTag * const cache = MakeCache(3, 4);
	AudioSampleTag * const first = cache->Fetch(0);
	Check("fragments: all three taken", first != nullptr && Fragments(first).size() == 3);
	// None left: the unused sample 0 gives its three back.
	AudioSampleTag * const third = cache->Fetch(3);
	Check("fragments: room made", third != nullptr && cache->Samples.Next == third
		&& third->Next == &cache->Samples);
	if (third == nullptr) {
		return;
	}
	// Two left, three wanted, none to free: null, the index's sample left
	// set (quirk), the two fragments back.
	third->Use();
	Check("fragments: not enough", cache->Fetch(0) == nullptr && bagIndex->CurrentSampleFile == bag
		&& cache->Samples.Next == third && third->Next == &cache->Samples);
	AudioSampleTag * const second = cache->Fetch(1);
	Check("fragments: given back", second != nullptr && cache->Samples.Next == second);
	// A short read: null, the sample freed.
	bag->Short = 3;
	Check("fragments: a short read", cache->Fetch(4) == nullptr && bagIndex->CurrentSampleFile == bag
		&& cache->Samples.Next == second && second->Next == third);
	bag->Short = -1;
	bagIndex->ClearCurrentSample();
	cache->Destroy();
}

void TestFindCull()
{
	for (AudioListNode & ring : AudioEventClassTag::CullTable) {
		ring.InitHead();
	}
	AudioEventClassTag a{};
	AudioEventClassTag b{};
	a.CullNode.Of = &a;
	b.CullNode.Of = &b;
	AudioEventClassTag::CullTable[2 * 10 + 3].AddTail(&a.CullNode);
	AudioEventClassTag::CullTable[0 * 10 + 9].AddTail(&b.CullNode);
	Check("cull: none below 0", AudioEventClassTag::FindCull(0) == nullptr);
	Check("cull: row 0's last ring", AudioEventClassTag::FindCull(1) == &b);
	Check("cull: the lowest row first", AudioEventClassTag::FindCull(3) == &b);
	b.CullNode.Remove();
	Check("cull: row 2 is not below 2", AudioEventClassTag::FindCull(2) == nullptr);
	Check("cull: row 2 below 3", AudioEventClassTag::FindCull(3) == &a);
	Check("cull: row 2 found before the rows past the table", AudioEventClassTag::FindCull(100) == &a);
	a.CullNode.Remove();
	Check("cull: empty", AudioEventClassTag::FindCull(7) == nullptr);
	if constexpr (Fixes::Enabled) {
		// FIX AudioFindCullBound: the rows past the table are not read.
		Check("cull: empty, rows past the table not read", AudioEventClassTag::FindCull(100) == nullptr);
	}
}

std::vector<int> IDs(AudioEventTag const & event)
{
	std::vector<int> ids;
	for (int i = 0; i < event.SampleCount; ++i) {
		ids.push_back(event.Samples[i]->ID);
	}
	return ids;
}

AudioSoundTag * SoundAt(AudioEventTag & event, int place)
{
	return &event.Samples[place]->Sound;
}

void TestRounds()
{
	AudioSampleCacheTag * const saved = AudioSampleCacheTag::Instance;
	AudioSampleCacheTag::Instance = MakeCache(20, 8);

	// Loaded once: the attack sample (0 of 0 .. 0), all between (1, 2),
	// the decay sample (3 of 3 .. 3).
	AudioEventClassTag type{};
	type.NumSamples = 4;
	int const indexes[4] = {0, 1, 3, 4};
	std::memcpy(type.SampleIndex, indexes, sizeof indexes);
	type.Attack = 1;
	type.Decay = 1;
	type.Control = AudioEventClassTag::ControlAttack | AudioEventClassTag::ControlDecay | AudioEventClassTag::ControlAll;
	AudioEventTag event{};
	event.Type = &type;
	event.LoadSamples();
	Check("load: four samples", IDs(event) == std::vector<int>{0, 1, 3, 4} && event.Samples[0]->UseCount == 1);
	event.LoadSamples();
	Check("load: kept", event.SampleCount == 4 && event.Samples[0]->UseCount == 1);

	// The round: the attack sample first, then 1 and 2 in order, then the
	// decay sample once.
	Check("round: the attack first", event.StartRound() == SoundAt(event, 0));
	Check("round: its state", event.unknown_1E0 == 2 && event.Order[0] == 1 && event.Order[1] == 2
		&& event.CurrentSample == 0);
	Check("round: 1", event.NextRoundSound() == SoundAt(event, 1) && event.unknown_1E0 == 1);
	Check("round: 2", event.NextRoundSound() == SoundAt(event, 2) && event.unknown_1E0 == 0);
	Check("round: the decay", event.NextRoundSound() == SoundAt(event, 3) && (event.Flags & 0x10) != 0);
	Check("round: over", event.NextRoundSound() == nullptr);

	// Looping twice (Loop=2), started (flag 8): no attack; the second round
	// once, then the decay sample.
	type.Control |= AudioEventClassTag::ControlLoop;
	type.Loop = 2;
	event.Flags = 8;
	event.LoopRounds = 0;
	Check("loop: 1", event.StartRound() == SoundAt(event, 1));
	Check("loop: 2", event.NextRoundSound() == SoundAt(event, 2));
	Check("loop: again 1", event.NextRoundSound() == SoundAt(event, 1) && event.LoopRounds == 1);
	Check("loop: again 2", event.NextRoundSound() == SoundAt(event, 2));
	Check("loop: the decay", event.NextRoundSound() == SoundAt(event, 3) && event.Flags == 0x18);
	Check("loop: over", event.NextRoundSound() == nullptr);

	// Ending: no round (the count set all the same), the decay sample.
	event.Flags = 0x20;
	Check("ending: no round", event.StartRound() == nullptr && event.unknown_1E0 == 4);
	Check("ending: the decay", event.NextRoundSound() == SoundAt(event, 3));

	// Nothing between attack and decay: the description is not OK.
	AudioEventClassTag thin{};
	thin.NumSamples = 2;
	thin.SampleIndex[0] = 0;
	thin.SampleIndex[1] = 1;
	thin.Decay = 1;
	thin.SamplesOK = 1;
	thin.Control = AudioEventClassTag::ControlAttack | AudioEventClassTag::ControlDecay;
	AudioEventTag thinEvent{};
	thinEvent.Type = &thin;
	thinEvent.LoadSamples();
	Check("thin: first and decay", IDs(thinEvent) == std::vector<int>{0, 1});
	Check("thin: no round", thinEvent.StartRound() == nullptr && thin.SamplesOK == 0);

	// Control=random: one taken out of Order (the first, here).
	AudioEventClassTag random{};
	random.NumSamples = 3;
	random.SampleIndex[0] = 0;
	random.SampleIndex[1] = 1;
	random.SampleIndex[2] = 3;
	random.Control = AudioEventClassTag::ControlAll | AudioEventClassTag::ControlRandom;
	AudioEventTag randomEvent{};
	randomEvent.Type = &random;
	randomEvent.LoadSamples();
	Check("random: all three", randomEvent.SampleCount == 3);
	Check("random: the first taken out", randomEvent.StartRound() == SoundAt(randomEvent, 0)
		&& randomEvent.CurrentSample == 0 && randomEvent.Order[0] == 1 && randomEvent.Order[1] == 2
		&& randomEvent.unknown_1E0 == 2);

	// MinDelay of 0x21 or more: NextSample's sample and the decay one, the
	// round the first alone; then the decay sample alone, once.
	AudioEventClassTag slow{};
	slow.MinDelay = 0x40;
	slow.NumSamples = 3;
	slow.SampleIndex[0] = 0;
	slow.SampleIndex[1] = 1;
	slow.SampleIndex[2] = 3;
	slow.Decay = 1;
	slow.Control = AudioEventClassTag::ControlDecay;
	AudioEventTag slowEvent{};
	slowEvent.Type = &slow;
	slowEvent.LoadSamples();
	Check("slow: NextSample's and the decay", IDs(slowEvent) == std::vector<int>{0, 3});
	Check("slow: the round the first", slowEvent.StartRound() == SoundAt(slowEvent, 0) && slowEvent.unknown_1E0 == 2);
	Check("slow: no next", slowEvent.NextRoundSound() == nullptr);
	AudioSampleTag * const kept = slowEvent.Samples[0];
	int const uses = kept->UseCount;
	slowEvent.LoadSamples();
	Check("slow: over, the decay alone", IDs(slowEvent) == std::vector<int>{3} && (slowEvent.Flags & 0x10) != 0
		&& kept->UseCount == uses - 1);
	slowEvent.LoadSamples();
	Check("slow: nothing more", slowEvent.SampleCount == 0);

	AudioSampleCacheTag::Instance->Destroy();
	AudioSampleCacheTag::Instance = saved;
}

// The channels' driver: what it is asked, in order.
std::string driverLog;
int driverStart = 0;

AudioDriverTag MakeDriver()
{
	AudioDriverTag driver;
	driver.Lock = [](AudioChannelTag *) { driverLog += "lock "; };
	driver.Unlock = [](AudioChannelTag *) { driverLog += "unlock "; };
	driver.Stop = [](AudioChannelTag *) { driverLog += "stop "; };
	driver.Start = [](AudioChannelTag *) {
		driverLog += "start ";
		return driverStart;
	};
	return driver;
}

unsigned long long clockNow = 1000;
unsigned long long Clock()
{
	return clockNow;
}

void TestCallbacks()
{
	AudioSampleCacheTag * const saved = AudioSampleCacheTag::Instance;
	AudioSampleCacheTag::Instance = MakeCache(8, 4);
	AudioEventClassTag type{};
	type.NumSamples = 2;
	type.SampleIndex[0] = 0;
	type.SampleIndex[1] = 1;
	type.MaxDelay = 0x10;
	AudioEventTag event{};
	event.Type = &type;
	event.LoadSamples(); // sample 0 alone
	AudioChannelTag channel;
	channel.Event = &event;

	// SoundDone, MaxDelay below 0x21: the next sound at once.
	event.unknown_1E0 = 1;
	event.CurrentSample = -1;
	event.Order[0] = 0;
	AudioEventTag::SoundDone(&channel);
	Check("sound done: at once", channel.GetSound() == SoundAt(event, 0));
	// MaxDelay 0x40, MinDelay 0x22: NextRoundSound has none (MinDelay of
	// 0x21 or more); the delay 0x22 kept with it.
	type.MaxDelay = 0x40;
	type.MinDelay = 0x22;
	AudioSoundTag marker;
	event.NextSound = &marker;
	AudioEventTag::SoundDone(&channel);
	Check("sound done: a delay", channel.GetSound() == nullptr && event.Delay == 0x22 && event.NextSound == nullptr);
	// MinDelay 0: a delay of 0 plays the next sound at once.
	type.MinDelay = 0;
	event.Delay = 0;
	event.unknown_1E0 = 1;
	event.CurrentSample = -1;
	AudioEventTag::SoundDone(&channel);
	Check("sound done: a short delay", channel.GetSound() == SoundAt(event, 0) && event.Delay == 0);
	// A predelay sound with nothing more: the sound cleared, nothing kept.
	type.Control = AudioEventClassTag::ControlPredelay;
	event.NextSound = &marker;
	AudioEventTag::SoundDone(&channel);
	Check("sound done: nothing more", channel.GetSound() == nullptr && event.Delay == 0 && event.NextSound == &marker);

	// Finished: flag 2 cleared; on with a next sound, stopped without.
	event.State = 3;
	event.Flags = 0xA;
	event.NextSound = &marker;
	AudioEventTag::Finished(&channel);
	Check("finished: on", event.State == 1 && event.Flags == 8);
	event.State = 3;
	event.NextSound = nullptr;
	AudioEventTag::Finished(&channel);
	Check("finished: over", event.State == 4);
	event.State = 3;
	event.unknown_268 = 1;
	AudioEventTag::Finished(&channel);
	Check("finished: NextSample's list not used up", event.State == 1);
	event.unknown_268 = 0;
	// A delay: wait for it (the clock 1000 plus 0x50), then on.
	event.State = 3;
	event.Delay = 0x50;
	AudioEventTag::Finished(&channel);
	Check("finished: a delay", event.State == 2 && event.NextState == 1 && event.DueTime == 1080 && event.Delay == 0);
	// Paused: the time left, zero-extended.
	event.State = 3;
	event.Delay = -1;
	event.PauseCount = 1;
	AudioEventTag::Finished(&channel);
	Check("finished: paused", event.State == 2 && event.DueTime == 0xFFFFFFFFll);
	event.PauseCount = 0;
	// Stopped already: stays so.
	event.State = 4;
	event.Flags = 2;
	event.NextSound = &marker;
	AudioEventTag::Finished(&channel);
	Check("finished: stopped", event.State == 4 && event.Flags == 0);

	event.State = 3;
	AudioEventTag::Halted(&channel);
	Check("halted", event.State == 4);

	event.ReleaseSamples();
	AudioSampleCacheTag::Instance->Destroy();
	AudioSampleCacheTag::Instance = saved;
}

void TestUpdate()
{
	AudioDriverTag driver = MakeDriver();
	static AudioDeviceTag device;
	device.Channels.InitHead();
	AudioChannelTag channel;
	channel.Group = 1;
	channel.Driver = &driver;
	device.Channels.AddTail(&channel);

	AudioEventClassTag type{};
	AudioEventTag event{};
	event.Type = &type;

	// Not Enabled: stopped.
	AudioEventTag::Enabled = 0;
	event.State = 3;
	event.Update();
	Check("update: disabled", event.State == 4 && (event.Flags & 1) != 0);
	AudioEventTag::Enabled = 1;

	// New without samples, or without a channel: stopped.
	event = AudioEventTag{};
	event.Type = &type;
	event.Update();
	Check("update: no samples", event.State == 4 && (event.Flags & 1) != 0);
	type.NumSamples = 1;
	type.SamplesOK = 1;
	type.Priority = 2;
	event = AudioEventTag{};
	event.Type = &type;
	event.LoopRounds = 5;
	AudioEventTag::EventDevice = nullptr;
	event.Update();
	Check("update: no channel", event.State == 4 && (event.Flags & 1) != 0 && event.LoopRounds == 0);

	// A channel: priority 2 + 1, the frequency 100 - 5, no cut.
	AudioEventTag::EventDevice = &device;
	type.MinFDelta = -5;
	type.MaxFDelta = 5;
	type.VShift = 7;
	event = AudioEventTag{};
	event.Type = &type;
	event.unknown_154 = 1;
	event.Update();
	Check("update: a channel", event.Channel == &channel && event.State == 1 && channel.Priority == 3
		&& event.Frequency == 95 && event.VolumeCut == 0 && (channel.Flags & 0x10) != 0 && channel.Event == &event);
	Check("update: the callbacks", channel.unknown_B4 == reinterpret_cast<std::intptr_t>(&AudioEventTag::SoundDone)
		&& channel.unknown_B8 == reinterpret_cast<std::intptr_t>(&AudioEventTag::Finished)
		&& channel.Callback == &AudioEventTag::Halted);
	Check("update: the level sets", channel.unknown_90 == reinterpret_cast<std::intptr_t>(&event.Levels)
		&& channel.unknown_98 == reinterpret_cast<std::intptr_t>(&AudioEventTag::SharedLevels)
		&& channel.unknown_9C == reinterpret_cast<std::intptr_t>(SessionClass::PausedLevels));

	// Predelay 0x30 .. 0x40: wait 0x30 from the clock (1000).
	// A channel given back as Stop gives it (no event, no callbacks).
	auto const fresh = [&]() {
		channel.Event = nullptr;
		channel.Callback = nullptr;
		channel.unknown_B4 = 0;
		channel.unknown_B8 = 0;
		channel.Flags = 0;
		event = AudioEventTag{};
		event.Type = &type;
	};
	type.Control = AudioEventClassTag::ControlPredelay;
	type.MinDelay = 0x30;
	type.MaxDelay = 0x40;
	fresh();
	event.Update();
	Check("update: predelay", event.State == 2 && event.NextState == 1 && event.DueTime == 1048);
	fresh();
	event.PauseCount = 1;
	event.Update();
	Check("update: predelay paused", event.State == 2 && event.DueTime == 0x30);
	// Ambient: at least 0x21.
	type.Control = AudioEventClassTag::ControlAmbient;
	type.MinDelay = 0;
	fresh();
	event.Update();
	Check("update: ambient", event.State == 2 && event.DueTime == 1033);
	// A delay below 0x21: no wait.
	type.Control = AudioEventClassTag::ControlPredelay;
	type.MinDelay = 5;
	fresh();
	event.Update();
	Check("update: short predelay", event.State == 1);

	// Waiting: due once the clock is past DueTime, then the next state's
	// step at once.
	type.Control = 0;
	fresh();
	event.State = 2;
	event.NextState = 1;
	event.DueTime = 1048;
	clockNow = 1048;
	event.Update();
	Check("update: not due", event.State == 2);
	clockNow = 1049;
	event.PauseCount = 1;
	event.Update();
	Check("update: paused", event.State == 2);
	event.PauseCount = 0;
	event.Update();
	Check("update: due", event.State == 1);
	event.State = 2;
	event.NextState = 4;
	event.Update();
	Check("update: due to stop", event.State == 4 && (event.Flags & 1) != 0);
	fresh();
	event.State = 2;
	event.NextState = 7;
	event.DueTime = 0;
	event.Update();
	Check("update: due to no state", event.State == 7 && event.Flags == 0);
	clockNow = 1000;

	// Playing a sound that loops until it is ended: held by its handle.
	type.Control = AudioEventClassTag::ControlLoop;
	fresh();
	event.State = 3;
	event.Update();
	Check("update: loop without a handle", event.State == 4 && (event.Flags & 1) != 0);
	int const savedStarted = AudioController::SystemStarted;
	AudioController::SystemStarted = 1;
	AudioController handle;
	fresh();
	event.State = 3;
	event.Stamp = 9;
	event.Controller = &handle;
	handle.Event = &event;
	handle.Stamp = 9;
	handle.EventType = &type;
	event.Update();
	Check("update: loop held", event.State == 3 && event.Flags == 0);
	handle.Stamp = 8;
	event.Update();
	Check("update: loop no longer held", event.State == 4 && (event.Flags & 1) != 0 && handle.Event == nullptr);
	handle.Event = nullptr;
	AudioController::SystemStarted = savedStarted;
	type.Loop = 2;
	fresh();
	event.State = 3;
	event.Update();
	Check("update: a counted loop", event.State == 3 && event.Flags == 0);
	type.Loop = 0;

	// Ending (flag 0x40): without a channel the flag goes.
	type.Control = 0;
	fresh();
	event.State = 3;
	event.Flags = 0x40;
	event.Update();
	Check("update: ending without a channel", event.State == 3 && event.Flags == 0);
	// With one: halted between Lock and Unlock (its callback stops the
	// event).
	fresh();
	event.State = 3;
	event.Flags = 0x40;
	event.Channel = &channel;
	channel.Event = &event;
	channel.Flags = 1;
	channel.Callback = &AudioEventTag::Halted;
	driverLog.clear();
	event.Update();
	Check("update: ending", event.State == 4 && event.Flags == 0 && driverLog == "lock lock stop unlock unlock ");
	// With Control=decay, paused: the decay sound kept for later.
	AudioSampleCacheTag * const saved = AudioSampleCacheTag::Instance;
	AudioSampleCacheTag::Instance = MakeCache(8, 4);
	type.Control = AudioEventClassTag::ControlDecay;
	type.SampleIndex[0] = 3;
	fresh();
	event.LoadSamples();
	event.State = 2;
	event.Flags = 0x40;
	event.PauseCount = 1;
	event.Channel = &channel;
	channel.Event = &event;
	event.Update();
	Check("update: ending with a decay", event.State == 1 && event.Flags == 0x10 && event.SampleCount == 1
		&& event.NextSound == SoundAt(event, 0));
	event.ReleaseSamples();
	AudioSampleCacheTag::Instance->Destroy();
	AudioSampleCacheTag::Instance = saved;

	// Stopped: stopped once; state 1: nothing.
	type.Control = 0;
	fresh();
	event.State = 4;
	event.Update();
	Check("update: stop", (event.Flags & 1) != 0);
	fresh();
	event.State = 1;
	event.Update();
	Check("update: to play", event.State == 1 && event.Flags == 0);

	channel.Event = nullptr;
	channel.Callback = nullptr;
	channel.Remove();
	AudioEventTag::EventDevice = nullptr;
}

AudioEventTag * NewEvent(AudioEventClassTag * type, int volume, int state, AudioChannelTag * channel)
{
	AudioEventTag * const event = AudioEventTag::Create(type);
	if (event == nullptr) {
		return nullptr;
	}
	event->Levels.Volume.Current = volume << 16;
	event->Levels.Volume.Target = volume << 16;
	event->State = state;
	if (channel != nullptr) {
		event->Channel = channel;
		channel->Event = event;
	}
	return event;
}

bool InList(AudioEventTag const * event)
{
	for (AudioListNode * node = AudioEventTag::List.Next; node != &AudioEventTag::List; node = node->Next) {
		if (node == event) {
			return true;
		}
	}
	return false;
}

void TestServiceAll()
{
	AudioDriverTag driver = MakeDriver();
	int const savedStarted = AudioController::SystemStarted;
	AudioEventTag::List.InitHead();
	AudioEventTag::Count = 0;
	AudioEventTag::Ready = 1;
	AudioEventTag::Enabled = 1;
	AudioEventTag::Pool = AudioPoolTag::Create(16, static_cast<unsigned>(std::max<std::size_t>(0x280, sizeof(AudioEventTag))));

	// Not started, or running already: nothing.
	AudioController::SystemStarted = 0;
	unsigned const round = AudioEventTag::ServiceRound;
	AudioEventTag::ServiceAll();
	Check("service: not started", AudioEventTag::ServiceRound == round);
	AudioController::SystemStarted = 1;
	AudioEventTag::Servicing = 1;
	AudioEventTag::ServiceAll();
	Check("service: running", AudioEventTag::ServiceRound == round);
	AudioEventTag::Servicing = 0;

	// Three playing events of a description with Limit=2 at volumes
	// 0x1000, 0x3000, 0x2000 (the window a tenth of 0x4000: 1638): the
	// ring loudest first, the quietest one stopped and freed.
	AudioEventClassTag type{};
	type.SamplesOK = 1;
	type.NumSamples = 1;
	type.Priority = 2;
	type.Limit = 2;
	type.MinDelay = 0x40;
	type.Volume.Current = 0x4000 << 16;
	type.Volume.Target = 0x4000 << 16;
	AudioChannelTag channels[3];
	for (AudioChannelTag & channel : channels) {
		channel.Driver = &driver;
	}
	AudioEventTag * const quiet = NewEvent(&type, 0x1000, 3, &channels[0]);
	AudioEventTag * const loud = NewEvent(&type, 0x3000, 3, &channels[1]);
	AudioEventTag * const middle = NewEvent(&type, 0x2000, 3, &channels[2]);
	Check("service: three events", quiet != nullptr && loud != nullptr && middle != nullptr
		&& AudioEventTag::Count == 3);
	if (quiet == nullptr || loud == nullptr || middle == nullptr) {
		return;
	}
	unsigned const pass = AudioEventTag::CullPass;
	AudioEventTag::SharedLevels.Volume.Target = 0;
	AudioEventTag::ServiceAll();
	Check("service: a round", AudioEventTag::ServiceRound == round + 1 && AudioEventTag::CullPass == pass + 1
		&& AudioEventTag::Servicing == 0);
	Check("service: the ring", type.Playing.Next == &loud->PlayingNode && loud->PlayingNode.Next == &middle->PlayingNode
		&& middle->PlayingNode.Next == &type.Playing && type.PlayingCount == 2 && type.PlayingRound == round + 1);
	Check("service: the quietest freed", AudioEventTag::Count == 2 && !InList(quiet) && InList(loud) && InList(middle)
		&& channels[0].Event == nullptr);
	// Priority 2, the loudest bucket 0x3000 / 0x666 = 7: ring 27.
	Check("service: filed for culling", type.CullPriority == 2 && type.CullLoudness == 7 && type.CullPass == pass + 1
		&& AudioEventClassTag::CullTable[27].Next == &type.CullNode);
	// Two events of 0x4000 x 20 >> 14 = 20: 40, not above 100.
	Check("service: the shared level full", AudioEventTag::SharedLevels.Volume.Target == (0x4000 << 16));
	AudioEventTag::DestroyAll();

	// Volumes within the window: the ones not started go behind; the sum
	// above 100: 2 x (0xFFFF x 20 >> 14 = 79) = 158 (the paused one not
	// counted): 0x190000 / 158 = 10369. A full volume (0x4000 / 0x666 =
	// 10) is filed in the next priority's first ring.
	AudioEventClassTag loudType{};
	loudType.SamplesOK = 1;
	loudType.NumSamples = 1;
	loudType.Priority = 1;
	loudType.MinDelay = 0x40;
	loudType.Volume.Current = static_cast<int>(0xFFFF0000u);
	AudioEventClassTag full{};
	full.SamplesOK = 1;
	full.NumSamples = 1;
	full.MinDelay = 0x40;
	AudioChannelTag more[4];
	for (AudioChannelTag & channel : more) {
		channel.Driver = &driver;
	}
	AudioEventTag * const first = NewEvent(&loudType, 0x1000, 3, &more[0]);
	AudioEventTag * const second = NewEvent(&loudType, 0x1100, 3, &more[1]);
	AudioEventTag * const paused = NewEvent(&loudType, 0x1000, 3, &more[2]);
	AudioEventTag * const loudest = NewEvent(&full, 0x4000, 3, &more[3]);
	if (first == nullptr || second == nullptr || paused == nullptr || loudest == nullptr) {
		Check("service 2: events", false);
		return;
	}
	paused->PauseCount = 1;
	AudioEventTag::ServiceAll();
	Check("service 2: in order", loudType.Playing.Next == &first->PlayingNode
		&& first->PlayingNode.Next == &second->PlayingNode && second->PlayingNode.Next == &paused->PlayingNode);
	Check("service 2: the shared level", AudioEventTag::SharedLevels.Volume.Target == (10369 << 16));
	Check("service 2: a full volume", full.CullLoudness == 10 && AudioEventClassTag::CullTable[10].Next == &full.CullNode);
	AudioEventTag::DestroyAll();

	// A started event within the window of a new one (not started, state
	// 0) goes in front of it without Control=interrupt, behind it with.
	for (int interrupt = 0; interrupt < 2; ++interrupt) {
		loudType.Control = interrupt != 0 ? AudioEventClassTag::ControlInterrupt : 0u;
		AudioEventTag * const fresh = NewEvent(&loudType, 0x1000, 0, nullptr);
		AudioEventTag * const playing = NewEvent(&loudType, 0x1000, 3, &more[0]);
		if (fresh == nullptr || playing == nullptr) {
			Check("service 3: events", false);
			return;
		}
		AudioEventTag::ServiceAll();
		AudioListNode * const expected = interrupt != 0 ? static_cast<AudioListNode *>(&fresh->PlayingNode)
		                                                : static_cast<AudioListNode *>(&playing->PlayingNode);
		Check(interrupt != 0 ? "service 3: behind the new one" : "service 3: in front of the new one",
			loudType.Playing.Next == expected);
		// The new one found no channel (no event device) and was freed.
		Check("service 3: the new one freed", !InList(fresh) && InList(playing));
		AudioEventTag::DestroyAll();
	}

	// To play: an event of priority 3 whose sample the cache cannot hold
	// (one sample, used by an event of priority 1) silences that one and
	// plays. Ring 1 x 10 + 10 = 20 is in row 2, below 3.
	AudioSampleCacheTag * const saved = AudioSampleCacheTag::Instance;
	AudioSampleCacheTag::Instance = MakeCache(10, 1);
	AudioEventClassTag low{};
	low.SamplesOK = 1;
	low.NumSamples = 1;
	low.Priority = 1;
	low.SampleIndex[0] = 0;
	AudioEventClassTag high{};
	high.SamplesOK = 1;
	high.NumSamples = 1;
	high.Priority = 3;
	high.SampleIndex[0] = 3;
	AudioChannelTag lowChannel;
	lowChannel.Driver = &driver;
	AudioChannelTag highChannel;
	highChannel.Driver = &driver;
	AudioEventTag * const lowEvent = NewEvent(&low, 0x4000, 3, &lowChannel);
	AudioEventTag * const highEvent = NewEvent(&high, 0x4000, 1, &highChannel);
	if (lowEvent == nullptr || highEvent == nullptr) {
		Check("service 4: events", false);
		return;
	}
	lowEvent->LoadSamples();
	Check("service 4: the low one's sample", lowEvent->SampleCount == 1);
	driverStart = 0;
	AudioEventTag::ServiceAll();
	Check("service 4: the low one silenced", !InList(lowEvent) && lowChannel.Event == nullptr && AudioEventTag::Count == 1);
	Check("service 4: the high one plays", highEvent->State == 3 && (highEvent->Flags & 0xA) == 0xA
		&& highEvent->NextSound == nullptr && highEvent->SampleCount == 1 && highEvent->Samples[0]->ID == 3
		&& highChannel.GetSound() == SoundAt(*highEvent, 0));
	Check("service 4: the cache", AudioSampleCacheTag::Instance->Samples.Next == highEvent->Samples[0]
		&& highEvent->Samples[0]->Next == &AudioSampleCacheTag::Instance->Samples);
	AudioEventTag::DestroyAll();

	// No sound and nothing to silence: stopped and freed.
	AudioEventClassTag empty{};
	empty.SamplesOK = 1;
	empty.NumSamples = 1;
	empty.SampleIndex[0] = 2; // an empty entry
	AudioChannelTag emptyChannel;
	emptyChannel.Driver = &driver;
	AudioEventTag * const emptyEvent = NewEvent(&empty, 0x4000, 1, &emptyChannel);
	if (emptyEvent != nullptr) {
		AudioEventTag::ServiceAll();
		Check("service 5: stopped and freed", !InList(emptyEvent) && emptyChannel.Event == nullptr
			&& AudioEventTag::Count == 0);
	}
	bagIndex->ClearCurrentSample();
	AudioEventTag::DestroyAll();
	AudioSampleCacheTag::Instance->Destroy();
	AudioSampleCacheTag::Instance = saved;

	AudioPoolTag::Destroy(AudioEventTag::Pool);
	AudioEventTag::Pool = nullptr;
	AudioEventTag::Ready = 0;
	AudioController::SystemStarted = savedStarted;
}

} // namespace

int main()
{
	auto const savedClock = Game::AudioGetTimeCallback;
	Game::AudioGetTimeCallback = Clock;
	bool const savedDisabled = Randomizer::Global.Disabled;
	Randomizer::Global.Disabled = true;
	MakeIndex();

	TestFetch();
	TestFetchFragments();
	TestFindCull();
	TestRounds();
	TestCallbacks();
	TestUpdate();
	TestServiceAll();

	delete bagIndex;
	Randomizer::Global.Disabled = savedDisabled;
	Game::AudioGetTimeCallback = savedClock;
	if (failures == 0) {
		std::printf("w19l_audioevents: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
