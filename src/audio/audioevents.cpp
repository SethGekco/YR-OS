// The sound events' service (wave 19b, lower range): the sample cache's
// fetch, an event's samples and rounds, its step and its channel
// callbacks, the choice of the description to silence, and the service of
// all events. Converted from the pseudocode with the disassembly (the
// pseudocode loses the fastcall arguments and the arithmetic of the
// volumes).

#include "audio/audiocontroller.h"

#include "audio/audioidxdata.h"
#include "game/game.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "session/sessionclass.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <new>

int AudioEventTag::Servicing = 0;         // 0x87E2B4
unsigned AudioEventTag::ServiceRound = 0; // 0x87E2AC
unsigned AudioEventTag::CullPass = 0;     // 0x87E2B0
AudioListNode AudioEventClassTag::CullTable[70]; // 0x87DE38

namespace {

// The ring's last sample nobody uses, walking back from its end; null for
// none (Fetch has these steps in line twice).
AudioSampleTag * LastUnused(AudioSampleCacheTag * cache)
{
	AudioListNode * node = cache->Samples.GetLast(); // +0x0C; 0x407480
	while (node != nullptr && static_cast<AudioSampleTag *>(node)->UseCount != 0) { // +0x0C
		node = node->GetLast(); // the entry before it, null at the head
	}
	return static_cast<AudioSampleTag *>(node);
}

// Where a fragment's bytes begin: after its 0x1C bytes in the executable;
// here after the host's structure when that is larger, as the cache sizes
// its fragment blocks (AudioSampleCacheTag::Create).
void * FragmentBytes(AudioSoundFragmentTag * fragment)
{
	return reinterpret_cast<char *>(fragment) + std::max<std::size_t>(0x1C, sizeof(AudioSoundFragmentTag));
}

// Randomizer::Global (0x886B88), RandomRanged (0x65C7E0).
int Random(int low, int high)
{
	return Randomizer::Global.RandomRanged(low, high);
}

// The objects of the second list nodes, as the executable finds them: the
// node's address less its offset (0x0C in an event, 0xA4 in an event's
// description). Neither type is standard-layout (fields in the node base
// and in the type), where offsetof is conditionally supported; both
// compilers support it.
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winvalid-offsetof"
#endif
AudioEventTag * EventOf(AudioListNode * node)
{
	return reinterpret_cast<AudioEventTag *>(reinterpret_cast<char *>(node) - offsetof(AudioEventTag, PlayingNode));
}

AudioEventClassTag * DescriptionOf(AudioListNode * node)
{
	return reinterpret_cast<AudioEventClassTag *>(reinterpret_cast<char *>(node) - offsetof(AudioEventClassTag, CullNode));
}
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

} // namespace

// gamemd 0x401C00 AudioSampleCacheTag::Fetch(int) (?)
AudioSampleTag * AudioSampleCacheTag::Fetch(int id)
{
	// The cache arrives in ECX, `id` in EDX.
	AudioIDXData * const index = static_cast<AudioIDXData *>(Owner); // +0x00
	for (AudioListNode * node = Samples.Next; node != &Samples; node = node->Next) { // +0x0C
		AudioSampleTag * const sample = static_cast<AudioSampleTag *>(node);
		if (sample->ID == id && sample->Loaded != 0) { // +0x14, +0x18
			sample->Remove();        // 0x407450
			Samples.AddHead(sample); // 0x407440
			return sample;
		}
	}
	if (!index->StartSample(id)) { // 0x4016F0
		return nullptr;
	}
	void * block = SamplePool->Take(); // +0x08; 0x407520
	if (block == nullptr) {
		AudioSampleTag * const unused = LastUnused(this);
		if (unused != nullptr) {
			unused->Free(); // 0x401FC0, in line
		}
		block = SamplePool->Take();
		if (block == nullptr) {
			index->ClearCurrentSample(); // 0x401910
			return nullptr;
		}
	}
	AudioSampleTag * const sample = new (block) AudioSampleTag; // the host's object begins here
	sample->ID = id;
	sample->Cache = this;
	sample->InitNode(); // 0x4072D0
	sample->UseCount = 0;
	sample->Sound.Init(); // +0x1C; 0x4084E0
	sample->Info.Clear(); // +0x40; 0x4085A0
	sample->Sound.Format = &sample->Info; // +0x30
	int left = index->CurrentSampleSize; // +0x11C
	while (left != 0) {
		int const size = FragmentSize > left ? left : FragmentSize; // +0x18
		void * piece = FragmentPool->Take(); // +0x04
		while (piece == nullptr) {
			AudioSampleTag * const unused = LastUnused(this);
			if (unused == nullptr) {
				sample->Free(); // in line; the index's current sample is left as it is
				return nullptr;
			}
			unused->Free(); // in line
			piece = FragmentPool->Take();
		}
		AudioSoundFragmentTag * const fragment = new (piece) AudioSoundFragmentTag;
		void * const bytes = FragmentBytes(fragment);
		fragment->Init(bytes, size);         // 0x4085E0
		sample->Sound.AddFragment(fragment); // 0x408500
		int const read = index->ReadSample(bytes, size); // 0x4018C0
		if (read != size) {
			sample->Free(); // in line; as above
			return nullptr;
		}
		left -= read;
	}
	index->GetSampleInformation(sample->ID, &sample->Info); // 0x401640
	Samples.AddHead(sample);
	sample->Loaded = 1;
	index->ClearCurrentSample();
	return sample;
}

// gamemd 0x404E20 AudioEventClassTag::FindCull(int) (?)
AudioEventClassTag * AudioEventClassTag::FindCull(int priority)
{
	// `priority` arrives in ECX; a row is 10 rings of 0x0C bytes. The
	// rows are not bounded by the table's 7: a priority above 7 reads the
	// rings of the memory after CullTable (the head of `List` and on).
	for (int row = 0; row < priority; ++row) {
		if constexpr (Fixes::Enabled) {
			// FIX AudioFindCullBound: the executable reads rows past the
			// table's 7 (the memory after CullTable) for a priority above
			// 7; this stops at the table's end.
			if (row >= 7) {
				break;
			}
		}
		for (int ring = 0; ring < 10; ++ring) {
			AudioListNode * const first = AudioListNode::First(&CullTable[row * 10 + ring]); // 0x4073C0
			if (first != nullptr) {
				return DescriptionOf(first); // the address less 0xA4
			}
		}
	}
	return nullptr;
}

// gamemd 0x4048B0 AudioEventTag::LoadSamples() (?)
void AudioEventTag::LoadSamples()
{
	AudioEventClassTag * const type = Type; // +0x24
	// One more sample: the cache's (0x87E298, not checked) for the
	// description's sample number `number` (+0xB4) in the next place of
	// Samples, counted with one more user when the cache gave it (in line
	// each time). Neither is bounded: a number outside the description's
	// 32 reads past SampleIndex (into NumSamples and on), and a 33rd
	// sample is written over SampleCount (+0xA8) and on.
	auto const add = [this, type](int number) {
		if constexpr (Fixes::Enabled) {
			// FIX AudioEventSampleBound: the executable reads the sample
			// number past the description's 32 and writes a 33rd sample
			// past Samples (over SampleCount); this adds nothing then.
			if (number < 0 || number >= 0x20 || SampleCount >= 32) {
				return;
			}
		}
		AudioSampleTag * const sample = AudioSampleCacheTag::Instance->Fetch(type->SampleIndex[number]);
		Samples[SampleCount] = sample; // +0x28, +0xA8
		if (sample != nullptr) {
			sample->Use(); // 0x401F80
			++SampleCount;
		}
	};
	bool const once = static_cast<unsigned>(type->MinDelay) < 0x21; // +0x58
	if (SampleCount != 0) {
		if (once) {
			return;
		}
		ReleaseSamples(); // in line
	}
	if (once) {
		if (type->Attack != 0) { // +0x138
			add(Random(0, type->Attack - 1));
		}
		if ((type->Control & AudioEventClassTag::ControlAll) != 0) { // +0x10
			// The bound is read again for each sample.
			for (int i = type->Attack; i < type->NumSamples - type->Decay; ++i) { // +0x134, +0x13C
				add(i);
			}
		} else if ((type->Control & AudioEventClassTag::ControlRandom) != 0) {
			add(Random(type->Attack, type->NumSamples - type->Decay - 1));
		} else {
			add(type->Attack);
		}
		if (type->Decay != 0) {
			add(Random(type->NumSamples - type->Decay, type->NumSamples - 1));
		}
		return;
	}
	int decay = -1;
	if (type->Decay != 0 && (type->Control & AudioEventClassTag::ControlDecay) != 0) {
		decay = Random(type->NumSamples - type->Decay, type->NumSamples - 1);
	}
	int const next = NextSample(); // 0x404BB0
	if (next >= 0) {
		add(next);
		if (decay != -1) {
			add(decay);
		}
		return;
	}
	if (decay == -1 || (Flags & 0x10) != 0) {
		return;
	}
	add(decay);
	Flags |= 0x10;
}

// gamemd 0x404700 AudioEventTag::StartRound() (?)
AudioSoundTag * AudioEventTag::StartRound()
{
	unknown_1E0 = SampleCount; // +0x1E0, +0xA8
	if (SampleCount == 0 || (Flags & 0x20) != 0) {
		return nullptr;
	}
	AudioEventClassTag * const type = Type;
	if (static_cast<unsigned>(type->MinDelay) >= 0x21) {
		return Samples[0]->GetSound(); // 0x402030, a tail jump
	}
	int first = 0;
	if ((type->Control & AudioEventClassTag::ControlAttack) != 0) {
		unknown_1E0 = SampleCount - 1;
		first = 1;
		CurrentSample = 0; // +0xAC
	} else {
		CurrentSample = -1;
	}
	if ((type->Control & AudioEventClassTag::ControlDecay) != 0) {
		--unknown_1E0;
	}
	if (unknown_1E0 <= 0) {
		type->SamplesOK = 0; // +0x0C
		return nullptr;
	}
	for (int i = 0; i < unknown_1E0; ++i) {
		Order[i] = first + i; // +0x160
	}
	if ((Flags & 8) != 0 || (Type->Control & AudioEventClassTag::ControlAttack) == 0) {
		return NextRoundSound(); // a tail jump
	}
	return Samples[0]->GetSound();
}

// gamemd 0x4047B0 AudioEventTag::NextRoundSound() (?)
AudioSoundTag * AudioEventTag::NextRoundSound()
{
	AudioEventClassTag * const type = Type;
	unsigned const control = type->Control;
	if (static_cast<unsigned>(type->MinDelay) >= 0x21 && (Flags & 0x20) == 0) {
		return nullptr;
	}
	if (unknown_1E0 != 0 && (Flags & 0x20) == 0) {
		if ((control & AudioEventClassTag::ControlRandom) != 0) {
			int const pick = Random(0, unknown_1E0 - 1);
			CurrentSample = Order[pick];
			for (int i = pick; i < unknown_1E0 - 1; ++i) {
				Order[i] = Order[i + 1];
			}
		} else {
			++CurrentSample;
		}
		--unknown_1E0;
		return Samples[CurrentSample]->GetSound(); // a tail jump
	}
	if ((control & AudioEventClassTag::ControlLoop) != 0 && (Flags & 0x20) == 0
		&& (type->Loop == 0 || LoopRounds < type->Loop - 1)) { // +0x4C, +0x1E4
		++LoopRounds;
		return StartRound(); // a tail jump
	}
	if ((control & AudioEventClassTag::ControlDecay) != 0 && (Flags & 0x10) == 0 && SampleCount >= 1) {
		Flags |= 0x10;
		return Samples[SampleCount - 1]->GetSound();
	}
	return nullptr;
}

// gamemd 0x405AC0 AudioEventTag::SoundDone(AudioChannelTag *) (?)
int AudioEventTag::SoundDone(AudioChannelTag * channel)
{
	AudioEventTag * const event = static_cast<AudioEventTag *>(channel->Event); // +0xC0
	AudioSoundTag * const next = event->NextRoundSound();
	if (static_cast<unsigned>(event->Type->MaxDelay) < 0x21) { // +0x5C
		channel->SetSound(next); // 0x402790
		return 0;
	}
	channel->SetSound(nullptr);
	AudioEventClassTag * const type = event->Type;
	unsigned const delayed = AudioEventClassTag::ControlPredelay | AudioEventClassTag::ControlAmbient;
	if ((type->Control & delayed) != 0 && next == nullptr && event->unknown_268 == 0) {
		return 0;
	}
	int const delay = Random(type->MinDelay, type->MaxDelay);
	if (static_cast<unsigned>(delay) < 0x21) {
		channel->SetSound(next);
		return 0;
	}
	event->Delay = delay;     // +0x13C
	event->NextSound = next;  // +0x148
	return 0;
}

// gamemd 0x405A00 AudioEventTag::Finished(AudioChannelTag *) (?)
int AudioEventTag::Finished(AudioChannelTag * channel)
{
	AudioEventTag * const event = static_cast<AudioEventTag *>(channel->Event);
	event->Flags &= ~2u;
	if (event->State == 4) {
		return 0;
	}
	int next = 4;
	if (event->NextSound == nullptr && event->unknown_268 == 0 && event->Delay == 0) {
		event->Delay = 0; // stored again
	} else {
		next = 1;
	}
	if (event->Delay != 0) {
		event->NextState = next; // +0x20
		// The delay zero-extended to the 64-bit due time.
		unsigned long long const delay = static_cast<unsigned>(event->Delay);
		if (event->PauseCount != 0) { // +0x158: the time left
			event->DueTime = static_cast<long long>(delay);
		} else {
			event->DueTime = static_cast<long long>(Game::AudioGetTime() + delay); // 0x4093B0
		}
		event->State = 2;
		event->Delay = 0;
		return 0;
	}
	event->State = next;
	return 0;
}

// gamemd 0x4059F0 AudioEventTag::Halted(AudioChannelTag *) (?)
void AudioEventTag::Halted(AudioChannelTag * channel)
{
	static_cast<AudioEventTag *>(channel->Event)->State = 4; // the answer 0
}

namespace {

// The end of a sound (flag 0x40; Update's step for states 2 and 3).
void EndSound(AudioEventTag * event)
{
	AudioChannelTag * const channel = event->Channel;
	if (channel == nullptr) {
		event->Flags &= ~0x40u;
		return;
	}
	channel->Lock(); // 0x4026A0
	event->Flags &= ~0x40u;
	event->Channel->Halt(); // 0x4025B0
	if ((event->Type->Control & AudioEventClassTag::ControlDecay) != 0 && (event->Flags & 0x10) == 0) {
		event->State = 1;
		event->NextSound = event->NextRoundSound();
		if (event->PauseCount == 0 && event->PlayNextSound() == 0) { // 0x4054A0
			event->Stop(); // in line
		}
	}
	channel->Unlock(); // 0x4026B0, a tail jump
}

} // namespace

// gamemd 0x4055C0 AudioEventTag::Update() (?)
void AudioEventTag::Update()
{
	if (Enabled == 0) { // 0x816108
		State = 4;
	}
	for (;;) {
		switch (State) { // the table at 0x4059D0
		case 0: {
			AudioEventClassTag * const type = Type;
			if (type->NumSamples == 0 || type->SamplesOK == 0) {
				Stop(); // in line
				return;
			}
			LoopRounds = 0;
			Channel = GetChannel(type->Priority + unknown_154, 0); // 0x405B50; +0x40, +0x154
			if (Channel == nullptr) {
				Stop(); // in line
				return;
			}
			Frequency = Random(type->MinFDelta, type->MaxFDelta) + 100; // +0x60, +0x64
			VolumeCut = Random(0, type->VShift);                      // +0x68
			Channel->SetFlag10(); // 0x4026C0
			Channel->Event = this;
			Channel->unknown_B4 = reinterpret_cast<std::intptr_t>(&SoundDone); // 0x405AC0
			Channel->unknown_B8 = reinterpret_cast<std::intptr_t>(&Finished);  // 0x405A00
			Channel->Callback = &Halted;                                       // 0x4059F0
			State = 1;
			Channel->unknown_90 = reinterpret_cast<std::intptr_t>(&Levels);       // +0xB8
			Channel->unknown_98 = reinterpret_cast<std::intptr_t>(&SharedLevels); // 0x87E1B8
			Channel->unknown_9C = reinterpret_cast<std::intptr_t>(SessionClass::PausedLevels); // 0x87E758
			unsigned const control = type->Control;
			if ((control & (AudioEventClassTag::ControlPredelay | AudioEventClassTag::ControlAmbient)) == 0) {
				return;
			}
			int const low = (control & AudioEventClassTag::ControlAmbient) != 0 ? 0x21 : type->MinDelay;
			int const delay = Random(low, type->MaxDelay);
			if (delay < 0x21) {
				return;
			}
			NextState = 1;
			if (PauseCount != 0) {
				DueTime = delay; // the time left
			} else {
				DueTime = static_cast<long long>(Game::AudioGetTime() + static_cast<unsigned long long>(static_cast<long long>(delay)));
			}
			State = 2;
			return;
		}
		case 2:
			if ((Flags & 0x40) != 0) {
				EndSound(this);
				return;
			}
			if (PauseCount != 0 || Game::AudioGetTime() <= static_cast<unsigned long long>(DueTime)) {
				return;
			}
			State = NextState; // and that state's step at once
			continue;
		case 3: {
			AudioEventClassTag * const type = Type;
			if ((type->Control & AudioEventClassTag::ControlLoop) != 0 && type->Loop == 0 && (Flags & 0x20) == 0) {
				// Held while a handle still holds it (AudioController::
				// GetEvent, in line).
				if (Controller == nullptr || Controller->GetEvent() != this) { // +0x278
					Stop(); // in line
				}
			}
			if ((Flags & 0x40) != 0) {
				EndSound(this);
			}
			return;
		}
		case 4:
			Stop(); // in line
			return;
		default: // 1, and none past 4
			return;
		}
	}
}

// gamemd 0x4041D0 AudioEventTag::ServiceAll() (?)
void AudioEventTag::ServiceAll()
{
	if (AudioController::SystemStarted == 0 || Servicing != 0) { // 0x87E2A0, 0x87E2B4
		return;
	}
	++ServiceRound;
	Servicing = 1;

	// Each description's ring of its playing events, loudest first; the
	// description's Limit holds.
	for (AudioListNode * node = List.Next; node != &List; node = node->Next) {
		AudioEventTag * const event = static_cast<AudioEventTag *>(node);
		if (event->Type->PlayingRound != ServiceRound) { // +0x98
			event->Type->Playing.InitHead(); // +0x8C; 0x4072C0
			event->Type->PlayingCount = 0;   // +0x44
			event->Type->PlayingRound = ServiceRound;
		}
		event->Levels.Update(); // 0x401080
		if (event->State == 4) {
			continue;
		}
		AudioEventClassTag * const type = event->Type;
		unsigned const loudness = static_cast<unsigned>(event->Levels.Volume.Current) >> 16; // +0xBC
		AudioListNode * before = type->Playing.Next;
		if (before != &type->Playing) {
			// A tenth of the description's volume (+0x1C), unsigned.
			int const window = static_cast<int>((static_cast<unsigned>(type->Volume.Current) >> 16) / 10);
			do {
				AudioEventTag * const other = EventOf(before);
				unsigned const otherLoudness = static_cast<unsigned>(other->Levels.Volume.Current) >> 16;
				int difference = static_cast<int>(otherLoudness - loudness);
				if (difference < 0) {
					difference = -difference;
				}
				if (difference < window) {
					bool const interrupt = (type->Control & AudioEventClassTag::ControlInterrupt) != 0;
					if (interrupt ? other->State != 0 : other->State == 0) {
						break;
					}
				} else if (otherLoudness < loudness) {
					break;
				}
				before = before->Next;
			} while (before != &type->Playing);
		}
		event->PlayingNode.InitNode(); // +0x0C; 0x4072D0
		before->AddTail(&event->PlayingNode); // in front of `before`; 0x407420
		int const count = ++type->PlayingCount;
		if (type->Limit != 0 && count > type->Limit) { // +0x48
			AudioEventTag * const last = EventOf(type->Playing.Prev); // +0x90
			last->PlayingNode.Remove(); // 0x407450
			last->Stop(); // in line: ReleaseChannel (0x404140), ReleaseSamples (0x404D80)
			--type->PlayingCount;
		}
	}
	for (AudioListNode * node = List.Next; node != &List; node = node->Next) {
		static_cast<AudioEventTag *>(node)->Update();
	}

	// The descriptions filed for culling; the stopped events freed. A
	// description goes into CullTable's ring for `priority` and `bucket`
	// (the table's address plus priority x 0x78 plus bucket x 0x0C), not
	// bounded: a ring past the table (a priority of 7 or more, or 6 at full
	// volume) is the memory after it (the head of `List` and on), which
	// the node is linked into.
	auto const file = [](AudioEventClassTag * type, int priority, unsigned bucket) {
		int const ring = priority * 10 + static_cast<int>(bucket);
		if constexpr (Fixes::Enabled) {
			// FIX AudioCullRingBound: the executable links the node into a
			// ring past the table (the memory after CullTable) for a
			// priority of 7 or more; this leaves it unlinked.
			if (ring < 0 || ring >= 70) {
				return;
			}
		}
		AudioEventClassTag::CullTable[ring].AddTail(&type->CullNode); // 0x407420
	};
	unsigned sum = 0;
	for (AudioListNode & ring : AudioEventClassTag::CullTable) {
		ring.InitHead();
	}
	++CullPass;
	AudioListNode * next = nullptr;
	for (AudioListNode * node = List.Next; node != &List; node = next) {
		AudioEventTag * const event = static_cast<AudioEventTag *>(node);
		next = node->Next;
		if (event->Channel == nullptr || event->Channel->Event != event) { // +0xB0, +0xC0
			event->Stop(); // in line
		}
		if ((event->Flags & 1) != 0) {
			event->Free(); // in line
			continue;
		}
		if (event->PauseCount == 0) {
			sum += ((static_cast<unsigned>(event->Type->Volume.Current) >> 16) * 20) >> 14;
		}
		AudioEventClassTag * const type = event->Type;
		int const priority = type->Priority + event->unknown_154;
		unsigned const bucket = (static_cast<unsigned>(event->Levels.Volume.Current) >> 16) / 0x666;
		if (type->CullPass != CullPass) { // +0x9C
			type->CullPriority = priority; // +0xA0
			type->CullPass = CullPass;
			type->CullLoudness = bucket; // +0xB0
			type->CullNode.InitNode();   // +0xA4
			file(type, priority, bucket);
		} else if (priority > type->CullPriority
			|| (priority == type->CullPriority && bucket > type->CullLoudness)) {
			type->CullPriority = priority;
			type->CullLoudness = bucket;
			type->CullNode.Remove();
			file(type, priority, bucket);
		}
	}
	// The shared level: full unless the sum is above 100 (a signed test,
	// an unsigned division).
	int const level = static_cast<int>(sum) > 100 ? static_cast<int>(0x190000u / sum) : 0x4000;
	SharedLevels.Volume.Fade(level); // 0x87E1B8; 0x407170
	SharedLevels.Update();

	// The events to play.
	for (AudioListNode * node = List.Next; node != &List; node = next) {
		AudioEventTag * const event = static_cast<AudioEventTag *>(node);
		next = node->Next;
		if (event->State != 1 || event->PauseCount != 0) {
			continue;
		}
		event->LoadSamples();
		event->NextSound = event->StartRound(); // +0x148
		while (event->NextSound == nullptr) {
			AudioEventClassTag * const cull = AudioEventClassTag::FindCull(event->Type->Priority + event->unknown_154);
			if (cull == nullptr) {
				break;
			}
			cull->CullNode.Remove();
			bool culled = false;
			AudioListNode * after = nullptr;
			for (AudioListNode * other = List.Next; other != &List; other = after) {
				after = other->Next;
				AudioEventTag * const victim = static_cast<AudioEventTag *>(other);
				if (victim->Type == cull) {
					victim->Stop(); // 0x4052F0
					victim->Free(); // 0x404DD0
					culled = true;
				}
			}
			if (!culled) {
				break;
			}
			next = event->Next;
			event->LoadSamples();
			event->NextSound = event->StartRound();
		}
		event->NextSound = event->StartRound(); // quirk kept: the round is made again
		if (event->NextSound == nullptr || event->PlayNextSound() == 0) {
			event->Stop(); // in line
			event->Free();
		}
	}
	Servicing = 0;
}
