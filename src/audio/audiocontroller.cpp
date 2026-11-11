#include "audio/audiocontroller.h"

#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "game/game.h"
#include "platform/stricmp.h"
#include "super/chronoscreeneffect.h"

#include <cstring>
#include <new>

int AudioController::SystemStarted = 0;

AudioListNode AudioEventClassTag::List; // 0x87E250
AudioListNode AudioEventTag::List;      // 0x87E180
AudioPoolTag * AudioEventTag::Pool = nullptr; // 0x87E2A8
int AudioEventTag::Count = 0;           // 0x87E28C
int AudioEventTag::Peak = 0;            // 0x87E290
unsigned AudioEventTag::NextStamp = 1;  // 0x81610C
int AudioEventTag::Enabled = 1;         // 0x816108
int AudioEventTag::Ready = 0;           // 0x87E2A4

// gamemd 0x405BE0 AudioController::AudioController()
AudioController::AudioController()
{
	AudioIndex = &AudioIDXData::Instance;
	Event = nullptr;
	Stamp = 0;
	EventType = nullptr;
}

// gamemd 0x4060F0 AudioController::SetEvent(void*, VocClass*)
void AudioController::SetEvent(AudioEventTag * event, AudioEventClassTag * eventType)
{
	// The event arrives in EDX, the type on the stack.
	if (AudioIndex != &AudioIDXData::Instance) {
		return;
	}
	Event = event;
	EventType = eventType;
	if (event != nullptr) {
		Stamp = event->Stamp;
		if (eventType == nullptr) {
			EventType = event->Type;
		}
		event->Controller = this;
	}
}

// gamemd 0x406130 AudioController::GetEvent()
AudioEventTag * AudioController::GetEvent()
{
	if (SystemStarted == 0 || AudioIndex != &AudioIDXData::Instance) {
		return nullptr;
	}
	AudioEventTag * event = Event;
	if (event != nullptr && (EventType != event->Type || Stamp != event->Stamp)) {
		event = nullptr;
		Event = nullptr;
	}
	return event;
}

// gamemd 0x406170 AudioController::GetEventType()
AudioEventClassTag * AudioController::GetEventType() const
{
	if (SystemStarted != 0 && AudioIndex == &AudioIDXData::Instance) {
		return EventType;
	}
	return nullptr;
}

// gamemd 0x406310 AudioController::GetEventType(void*)
AudioEventClassTag * AudioController::GetEventType(AudioEventTag const * event)
{
	return event->Type;
}

// gamemd 0x401F90 AudioSampleTag::Release() (?)
void AudioSampleTag::Release()
{
	--UseCount;
	if (UseCount < 0) {
		UseCount = 0;
	}
}

// gamemd 0x4025B0 AudioChannelTag::Halt() (?)
void AudioChannelTag::Halt()
{
	Driver->Lock(this);
	if ((Flags & 5) != 0) {
		Driver->Stop(this);
	}
	Driver->Unlock(this);
	if (Callback != nullptr) {
		Callback(this);
	}
	unknown_168 = 0;
}

// gamemd 0x4026A0 AudioChannelTag::Lock() (?)
void AudioChannelTag::Lock()
{
	Driver->Lock(this);
}

// gamemd 0x4026B0 AudioChannelTag::Unlock() (?)
void AudioChannelTag::Unlock()
{
	Driver->Unlock(this);
}

// gamemd 0x4026F0 AudioChannelTag::ClearFlag10() (?)
void AudioChannelTag::ClearFlag10()
{
	Driver->Lock(this);
	Flags &= ~0x10u;
	Driver->Unlock(this);
}

// What Stop (0x405D40), the destructor (0x405C00) and the event's own Stop
// (0x4052F0) all do to an event that is not stopped yet; the three bodies
// are the same instructions in the executable.
static void StopEvent(AudioEventTag * event)
{
	AudioChannelTag * const channel = event->Channel;
	if (channel != nullptr && channel->Event == event) {
		if ((event->Flags & 2) != 0) {
			channel->Halt();
		}
		event->Channel->ClearFlag10();
		event->Channel->Event = nullptr;
		event->Channel->Callback = nullptr;
		event->Channel->unknown_B4 = 0;
		event->Channel->unknown_B8 = 0;
		event->Channel->unknown_90 = 0;
		event->Channel->unknown_98 = 0;
		event->Channel->unknown_9C = 0;
		event->Channel = nullptr;
	}
	// The count is read again after every sample.
	for (int i = 0; i < event->SampleCount; ++i) {
		event->Samples[i]->Release(); // not checked for null
		event->Samples[i] = nullptr;
	}
	event->SampleCount = 0;
	event->State = 4;
	event->Stamp = 0;
	event->Controller = nullptr;
	event->Flags |= 1;
}

// gamemd 0x405C00 AudioController::~AudioController()
AudioController::~AudioController()
{
	if (SystemStarted != 0 && AudioIndex == &AudioIDXData::Instance && Event != nullptr) {
		AudioEventTag * const event = Event;
		if (EventType == event->Type && Stamp == event->Stamp && (event->Flags & 1) == 0) {
			StopEvent(event);
		}
		Event = nullptr;
	}
	EventType = nullptr;
	AudioIndex = nullptr;
}

// gamemd 0x405D40 AudioController::Stop()
void AudioController::Stop()
{
	if (SystemStarted != 0 && AudioIndex == &AudioIDXData::Instance && Event != nullptr) {
		AudioEventTag * const event = Event;
		if (EventType == event->Type && Stamp == event->Stamp && (event->Flags & 1) == 0) {
			StopEvent(event);
		}
		Event = nullptr;
	}
	EventType = nullptr;
}

// gamemd 0x405FD0 AudioController::End()
void AudioController::End()
{
	if (SystemStarted != 0 && AudioIndex == &AudioIDXData::Instance && Event != nullptr) {
		AudioEventTag * const event = Event;
		if (EventType == event->Type && Stamp == event->Stamp && (event->Flags & 0x20) == 0) {
			AudioChannelTag * const channel = event->Channel;
			if (channel != nullptr && channel->Event == event) {
				channel->Lock();
				event->Flags |= 0x60;
				event->Channel->Unlock();
			} else {
				event->Flags |= 0x60;
			}
		}
		Event = nullptr;
	}
	EventType = nullptr;
}

// gamemd 0x406060 AudioController::EndLooping()
void AudioController::EndLooping()
{
	if (SystemStarted != 0 && AudioIndex == &AudioIDXData::Instance && Event != nullptr) {
		AudioEventTag * const event = Event;
		AudioEventClassTag const * const type = event->Type;
		if (EventType == type && Stamp == event->Stamp) {
			// The type is read without a null check (a handle whose type
			// and the event's are both null would read address 0x10 in the
			// original; SetEvent never leaves that pair behind for a live
			// event that has a type).
			if ((type->Control & AudioEventClassTag::ControlLoop) == 0 || type->Loop != 0) {
				// Quirk: the event stays in the handle; only the type goes.
				EventType = nullptr;
				return;
			}
			if ((event->Flags & 0x20) == 0) {
				AudioChannelTag * const channel = event->Channel;
				if (channel != nullptr && channel->Event == event) {
					channel->Lock();
					event->Flags |= 0x60;
					event->Channel->Unlock();
				} else {
					event->Flags |= 0x60;
				}
			}
		}
		Event = nullptr;
	}
	EventType = nullptr;
}

// gamemd 0x4052F0 AudioEventTag::Stop() (?)
void AudioEventTag::Stop()
{
	if ((Flags & 1) == 0) {
		StopEvent(this);
	}
}

// gamemd 0x4052E0 AudioEventTag::SetFlag8() (?)
void AudioEventTag::SetFlag8()
{
	Flags |= 8;
}

// gamemd 0x4053E0 AudioEventTag::Pause() (?)
void AudioEventTag::Pause()
{
	if (PauseCount == 0 && State == 2) {
		DueTime -= static_cast<long long>(Game::AudioGetTime());
	}
	++PauseCount;
}

// gamemd 0x405430 AudioEventTag::Resume() (?)
void AudioEventTag::Resume()
{
	if (PauseCount == 0) {
		return;
	}
	--PauseCount;
	if (PauseCount < 0) {
		PauseCount = 0;
	}
	if (PauseCount == 0 && State == 2) {
		DueTime += static_cast<long long>(Game::AudioGetTime());
	}
}

// gamemd 0x405190 AudioEventTag::Create(AudioEventClassTag *) (?)
AudioEventTag * AudioEventTag::Create(AudioEventClassTag * type)
{
	// The type arrives in ECX.
	if (Enabled == 0 || Ready == 0 || type->SamplesOK == 0) {
		return nullptr;
	}
	// The pool pointer is read without a null check (Ready is only set
	// once the pool exists); no pool is no block here.
	void * block = Pool != nullptr ? Pool->Take() : nullptr;
	if (block == nullptr) {
		if (AudioController::SystemStarted != 0) {
			// Every stopped event leaves the list and gives its block
			// back. The next entry is read before the event goes.
			for (AudioListNode * node = List.Next; node != &List;) {
				AudioListNode * const next = node->Next;
				AudioEventTag * const event = static_cast<AudioEventTag *>(node);
				if ((event->Flags & 1) != 0) {
					event->Remove();
					event->Stamp = 0;
					if ((event->Flags & 0x80) != 0) {
						::operator delete(static_cast<void *>(event));
					} else if (Pool != nullptr) {
						Pool->Give(event);
					}
					--Count;
				}
				node = next;
			}
		}
		block = Pool != nullptr ? Pool->Take() : nullptr;
		if (block == nullptr) {
			return nullptr;
		}
	}
	++Count;
	if (Count > Peak) {
		Peak = Count;
	}
	// The executable zero-fills the 0x280 bytes; a value-initialized
	// event is all zero.
	AudioEventTag * const event = new (block) AudioEventTag{};
	event->Type = type;
	event->InitNode();
	event->State = 0;
	event->unknown_154 = 0;
	event->unknown_268 = 0;
	event->unknown_1E0 = 0;
	event->SampleCount = 0;
	event->Levels.Init();
	event->PauseCount = 0;
	List.AddTail(event);
	event->Stamp = NextStamp;
	++NextStamp;
	return event;
}

// gamemd 0x4061D0 AudioController::AdjustAudioEventVolume(void*, unsigned int)
void AudioController::AdjustAudioEventVolume(AudioEventTag * event, unsigned volume)
{
	unsigned level = volume;
	if (volume > 0x4000) {
		level = 0x4000;
	} else if (static_cast<int>(volume) < 0) {
		level = 0; // never taken: such a value is above 0x4000 unsigned
	}
	// The type's own volume: the integer part of its current level (a
	// logical shift), read without a null check of the type.
	unsigned const scaled = ((static_cast<unsigned>(event->Type->Volume.Current) >> 16) * level) >> 14;
	if (event->State == 3) {
		event->Levels.Volume.Fade(static_cast<int>(scaled));
	} else {
		event->Levels.Volume.Set(static_cast<int>(scaled));
		event->Levels.Volume.Update();
	}
}

// gamemd 0x406270 AudioController::AdjustAudioEventPanning(void*, unsigned int)
void AudioController::AdjustAudioEventPanning(AudioEventTag * event, unsigned pan)
{
	if (pan > 0x4000) {
		pan = 0x4000;
	} else if (static_cast<int>(pan) < 0) {
		pan = 0; // never taken, as above
	}
	if (event->State == 3) {
		event->Levels.Pan.Fade(static_cast<int>(pan));
	} else {
		event->Levels.Pan.Set(static_cast<int>(pan));
	}
}

// gamemd 0x4063B0 AudioEventClassTag::FindOrCreate(char const *) (?)
AudioEventClassTag * AudioEventClassTag::FindOrCreate(char const * name)
{
	// The name arrives in ECX.
	if (AudioController::SystemStarted == 0) {
		return nullptr;
	}
	for (AudioListNode * node = AudioListNode::First(&List); node != nullptr; node = AudioListNode::Next_(node)) {
		AudioEventClassTag * const known = static_cast<AudioEventClassTag *>(node);
		if (Platform_Stricmp(name, known->Name) == 0) {
			return known;
		}
	}
	// operator new(0x148), not checked, zero-filled (twice).
	AudioEventClassTag * const made = new AudioEventClassTag{};
	made->InitNode();
	made->SamplesOK = 1;
	made->Control = 0;
	made->Type = 0x20;
	made->Limit = 3;
	made->Priority = 2;
	made->Range = 10;
	made->MinVolume = 0.2f; // 0x3E4CCCCD
	made->Volume.Init(0x4000);
	std::strncpy(made->Name, name, 0x1F);
	made->Name[0x1F] = '\0';
	List.AddTail(made);
	return made;
}

// gamemd 0x4064A0 AudioEventClassTag::AddSample(char const *) (?)
bool AudioEventClassTag::AddSample(char const * name)
{
	if (NumSamples == 0x20) {
		return false;
	}
	if (AudioController::SystemStarted == 0 || AudioIDXData::Instance == nullptr) {
		return true;
	}
	while (*name == '$' || *name == '#') {
		++name;
	}
	int const index = AudioIDXData::Instance->FindSampleIndex(name);
	if (index == -1) {
		// (A debug print of the name, compiled out: 0x4068E0.)
		SamplesOK = 0;
		return true;
	}
	SampleIndex[NumSamples] = index;
	++NumSamples;
	return true;
}

// gamemd 0x406520 AudioEventClassTag::SetAttack(int) (?)
void AudioEventClassTag::SetAttack(int attack)
{
	Attack = attack;
}

// gamemd 0x406530 AudioEventClassTag::SetDecay(int) (?)
void AudioEventClassTag::SetDecay(int decay)
{
	Decay = decay;
}

// gamemd 0x406540 AudioEventClassTag::SetPriority(int) (?)
void AudioEventClassTag::SetPriority(int priority)
{
	Priority = priority;
}

// gamemd 0x406550 AudioEventClassTag::SetVolume(int) (?)
void AudioEventClassTag::SetVolume(int level)
{
	Volume.Set(level);
	Volume.Update(); // a tail jump
}

// gamemd 0x406570 AudioEventClassTag::SetControl(unsigned) (?)
void AudioEventClassTag::SetControl(unsigned control)
{
	Control = control;
	if ((control & ControlAttack) != 0) {
		if (Attack == 0) {
			Attack = 1;
		}
	} else {
		Attack = 0;
	}
	if ((control & ControlDecay) != 0) {
		if (Decay == 0) {
			Decay = 1;
		}
	} else {
		Decay = 0;
	}
}

// gamemd 0x4065C0 AudioEventClassTag::SetType(unsigned) (?)
void AudioEventClassTag::SetType(unsigned type)
{
	Type = type;
}

// gamemd 0x4065D0 AudioEventClassTag::SetLimit(int) (?)
void AudioEventClassTag::SetLimit(int limit)
{
	Limit = limit;
}

// gamemd 0x4065E0 AudioEventClassTag::SetRange(int) (?)
void AudioEventClassTag::SetRange(int range)
{
	Range = range;
}

// gamemd 0x4065F0 AudioEventClassTag::SetMinVolume(float) (?)
void AudioEventClassTag::SetMinVolume(float minVolume)
{
	MinVolume = minVolume;
}

// gamemd 0x406600 AudioEventClassTag::SetDelay(int, int) (?)
void AudioEventClassTag::SetDelay(int minDelay, int maxDelay)
{
	MinDelay = minDelay;
	MaxDelay = maxDelay;
}

// gamemd 0x406610 AudioEventClassTag::SetFDelta(int, int) (?)
void AudioEventClassTag::SetFDelta(int minFDelta, int maxFDelta)
{
	MinFDelta = minFDelta;
	MaxFDelta = maxFDelta;
}

// gamemd 0x406620 AudioEventClassTag::SetVShift(int) (?)
void AudioEventClassTag::SetVShift(int vshift)
{
	if (vshift > 100) {
		VShift = 100;
	} else if (vshift < 0) {
		VShift = 0;
	} else {
		VShift = vshift;
	}
}

// gamemd 0x406640 AudioEventClassTag::SetLoop(int) (?)
void AudioEventClassTag::SetLoop(int loop)
{
	Loop = loop;
}

// gamemd 0x406650 AudioEventClassTag::LoopsForever() const (?)
bool AudioEventClassTag::LoopsForever() const
{
	// Only the low byte of Control is read.
	return (Control & ControlLoop) != 0 && Loop == 0;
}

// gamemd 0x405130 AudioEventClassTag::GetRange() const (?)
int AudioEventClassTag::GetRange() const
{
	if (AudioController::SystemStarted == 0) {
		return 0;
	}
	return Range;
}

// gamemd 0x405140 AudioEventClassTag::GetMinVolume() const (?)
float AudioEventClassTag::GetMinVolume() const
{
	if (AudioController::SystemStarted == 0) {
		return 0.0f;
	}
	return MinVolume;
}

// gamemd 0x405160 AudioEventClassTag::GetType() const (?)
unsigned AudioEventClassTag::GetType() const
{
	if (AudioController::SystemStarted == 0) {
		return 0;
	}
	return Type;
}

// gamemd 0x405170 AudioEventClassTag::GetName() const (?)
char const * AudioEventClassTag::GetName() const
{
	if (AudioController::SystemStarted == 0) {
		return "no events"; // 0x816204
	}
	return Name;
}

AudioDeviceTag * Audio::Device = nullptr; // 0x87E728

// gamemd 0x407000 Audio::HasDevice() (?)
bool Audio::HasDevice()
{
	return Device != nullptr;
}

// gamemd 0x407010 Audio::GetDevice() (?)
AudioDeviceTag * Audio::GetDevice()
{
	return Device;
}

// gamemd 0x402600 AudioChannelTag::Pause() (?)
void AudioChannelTag::Pause()
{
	Driver->Lock(this);
	if ((Flags & 1) != 0) {
		Flags &= ~1u;
		Driver->Pause(this);
		Flags |= 4;
	}
	Driver->Unlock(this);
}

// gamemd 0x402650 AudioChannelTag::Resume() (?)
void AudioChannelTag::Resume()
{
	Driver->Lock(this);
	if ((Flags & 4) != 0) {
		Driver->Resume(this);
		Flags &= ~4u;
		Flags |= 1;
	}
	Driver->Unlock(this);
}

// gamemd 0x4026C0 AudioChannelTag::SetFlag10() (?)
void AudioChannelTag::SetFlag10()
{
	Driver->Lock(this);
	Flags |= 0x10;
	Driver->Unlock(this);
}

// gamemd 0x401F80 AudioSampleTag::Use() (?)
void AudioSampleTag::Use()
{
	++UseCount;
}

// gamemd 0x402030 AudioSampleTag::GetSound() (?)
AudioSoundTag * AudioSampleTag::GetSound()
{
	return &Sound;
}

AudioLevelsTag * Audio::ChannelLevels = nullptr;   // 0x87DE30
AudioLevelsTag * Audio::SpeechLevels = nullptr;    // 0x87E740
AudioLevelsTag * Audio::SpeechLevels2 = nullptr;   // 0x87E750
unsigned long long Audio::StreamInterval = 0;      // 0x87E780

// What SetSound (0x402790) and SoundDone (0x402330) both do with a sound
// that is there: the same instructions in the executable.
static void StandAtStart(AudioChannelTag * channel, AudioSoundTag * sound)
{
	AudioSoundFragmentTag * const first = sound->FirstFragment();
	channel->Fragment = first;
	if (first != nullptr) {
		channel->Data = first->Data;
		channel->DataSize = first->Size;
		channel->DataLeft = first->Size;
		sound->Data = nullptr; // quirk: the sound loses its own block
		return;
	}
	channel->Data = sound->Data;
	channel->DataSize = sound->Size;
	channel->DataLeft = sound->Size;
}

// gamemd 0x402790 AudioChannelTag::SetSound(AudioSoundTag *) (?)
void AudioChannelTag::SetSound(AudioSoundTag * sound)
{
	unknown_168 = reinterpret_cast<std::intptr_t>(sound);
	if (sound != nullptr) {
		StandAtStart(this, sound);
	}
}

// gamemd 0x402220 AudioChannelTag::MixLevels() (?)
void AudioChannelTag::MixLevels()
{
	AudioDeviceTag * const device = Device; // read first
	Mixed.Init();
	Mixed.Combine(Levels);
	Levels.ClearChanged();
	if (unknown_90 != 0) {
		Mixed.Combine(*LevelsAt(unknown_90));
		LevelsAt(unknown_90)->ClearChanged();
	}
	if (unknown_94 != 0) {
		Mixed.Combine(*LevelsAt(unknown_94));
	}
	if (unknown_98 != 0) {
		Mixed.Combine(*LevelsAt(unknown_98));
	}
	if (unknown_9C != 0) {
		Mixed.Combine(*LevelsAt(unknown_9C));
	}
	if (device == nullptr) {
		// Not tested in the executable, which reads the device's levels
		// at address 0x68.
		return;
	}
	Mixed.Combine(device->Levels);
	if (device->unknown_E8 != nullptr) {
		Mixed.Combine(*device->unknown_E8);
	}
}

// gamemd 0x402720 AudioChannelTag::Start() (?)
int AudioChannelTag::Start()
{
	if ((Flags & 5) != 0) {
		return static_cast<int>(0x800F0000u);
	}
	if (unknown_168 == 0) {
		return static_cast<int>(0x80070000u);
	}
	Levels.Update();
	MixLevels();
	Driver->Lock(this);
	int const result = Driver->Start(this);
	if (result == 0) {
		Flags |= 1;
	}
	Driver->Unlock(this);
	return result;
}

// gamemd 0x402440 AudioChannelTag::Take(int) (?)
void AudioChannelTag::Take(int group)
{
	Group = group;
	// Halt (0x4025B0), inline.
	Driver->Lock(this);
	if ((Flags & 5) != 0) {
		Driver->Stop(this);
	}
	Driver->Unlock(this);
	if (Callback != nullptr) {
		Callback(this);
	}
	unknown_168 = 0;
	Flags |= 8;
}

// gamemd 0x402190 AudioChannelTag::Reset() (?)
void AudioChannelTag::Reset()
{
	PieceDoneHandler = &PieceDone;   // 0x4022C0
	SoundDoneHandler = &SoundDone;   // 0x402330
	FinishedHandler = &Finished;     // 0x4023F0
	Fill = nullptr;
	unknown_B4 = 0;
	unknown_B8 = 0;
	Callback = nullptr;
	Event = nullptr;
	Group = 1;
	Repeats = 0;
	Flags = 0;
	Priority = 0;
	unknown_94 = reinterpret_cast<std::intptr_t>(Audio::ChannelLevels);
	unknown_90 = 0;
	unknown_98 = 0;
	unknown_9C = 0;
	Levels.Init();
	unknown_168 = 0;
}

// gamemd 0x4024A0 AudioChannelTag::Release() (?)
void AudioChannelTag::Release()
{
	if ((Flags & 8) == 0) {
		return;
	}
	Flags &= ~8u;
	Reset(); // the same stores, inline
}

// gamemd 0x4022C0 AudioChannelTag::PieceDone(AudioChannelTag *) (?)
int AudioChannelTag::PieceDone(AudioChannelTag * channel)
{
	if (channel->Fill != nullptr) {
		int const result = channel->Fill(channel);
		if (result == 0) {
			return 0;
		}
		channel->DataSize = 0;
		channel->DataLeft = 0;
		channel->Data = nullptr;
		return result;
	}
	if (channel->Fragment != nullptr) {
		// The entry after the fragment, null when that is the ring's head.
		AudioSoundFragmentTag * const next = static_cast<AudioSoundFragmentTag *>(channel->Fragment->GetFirst());
		channel->Fragment = next;
		if (next != nullptr) {
			channel->Data = next->Data;
			channel->DataSize = next->Size;
			channel->DataLeft = next->Size;
			return 0;
		}
	}
	channel->DataSize = 0;
	return 0;
}

// gamemd 0x402330 AudioChannelTag::SoundDone(AudioChannelTag *) (?)
int AudioChannelTag::SoundDone(AudioChannelTag * channel)
{
	if (channel->Repeats != 0) {
		if (channel->Repeats != -1) {
			--channel->Repeats;
		}
		AudioSoundTag * const sound = channel->GetSound();
		if (sound != nullptr) {
			StandAtStart(channel, sound);
		}
	} else {
		channel->unknown_168 = 0;
	}
	if (channel->unknown_B4 != 0) {
		reinterpret_cast<int (*)(AudioChannelTag *)>(channel->unknown_B4)(channel);
	}
	if (channel->unknown_168 != 0) {
		channel->Driver->Again(channel);
	}
	return 0;
}

// gamemd 0x4023F0 AudioChannelTag::Finished(AudioChannelTag *) (?)
int AudioChannelTag::Finished(AudioChannelTag * channel)
{
	channel->unknown_168 = 0;
	channel->Flags &= ~5u;
	channel->Repeats = 0;
	channel->Levels.Init();
	if (channel->unknown_B8 != 0) {
		return reinterpret_cast<int (*)(AudioChannelTag *)>(channel->unknown_B8)(channel); // a tail jump
	}
	return 0;
}

// gamemd 0x4035F0 AudioDeviceTag::FindChannel(int) (?)
AudioChannelTag * AudioDeviceTag::FindChannel(int group)
{
	if (group == -1) {
		group = 1;
	}
	int lowestPlaying = 0x7F;
	AudioChannelTag * playing = nullptr;
	unsigned playingVolume = 0xFFFFFFFFu;
	int lowestIdle = 0x7F;
	AudioChannelTag * idle = nullptr;
	for (AudioListNode * node = AudioListNode::First(&Channels); node != nullptr; node = AudioListNode::Next_(node)) {
		AudioChannelTag * const channel = static_cast<AudioChannelTag *>(node);
		if (channel->Group != group) {
			continue;
		}
		if ((channel->Flags & 0x15) == 0) {
			return channel;
		}
		int const priority = channel->Priority;
		if ((channel->Flags & 1) != 0) {
			// The mixed volume as it stands (+0xDC, unsigned).
			unsigned const volume = static_cast<unsigned>(channel->Mixed.Volume.Current);
			if (priority < lowestPlaying) {
				playingVolume = volume;
				lowestPlaying = priority;
				playing = channel;
			} else if (priority == lowestPlaying && volume < playingVolume && playingVolume - volume >= 0x666) {
				lowestPlaying = priority;
				playing = channel;
				playingVolume = volume;
			}
		} else if (priority < lowestIdle) {
			lowestIdle = priority;
			idle = channel;
		}
	}
	if (idle != nullptr && lowestIdle <= lowestPlaying) {
		return idle;
	}
	return playing;
}

// gamemd 0x4036C0 AudioDeviceTag::TakeChannel(int) (?)
AudioChannelTag * AudioDeviceTag::TakeChannel(int group)
{
	AudioChannelTag * const channel = FindChannel(1);
	if (channel != nullptr) {
		channel->Take(group);
	}
	return channel;
}

// gamemd 0x403730 AudioDeviceTag::HaltChannels(int) (?)
void AudioDeviceTag::HaltChannels(int group)
{
	// The next channel is read before this one is halted.
	for (AudioListNode * node = AudioListNode::First(&Channels); node != nullptr;) {
		AudioChannelTag * const channel = static_cast<AudioChannelTag *>(node);
		node = AudioListNode::Next_(node);
		if (group == -1 || channel->Group == group) {
			channel->Halt();
		}
	}
}

// gamemd 0x403770 AudioDeviceTag::PauseChannels(int) (?)
void AudioDeviceTag::PauseChannels(int group)
{
	for (AudioListNode * node = AudioListNode::First(&Channels); node != nullptr; node = AudioListNode::Next_(node)) {
		AudioChannelTag * const channel = static_cast<AudioChannelTag *>(node);
		if ((channel->Flags & 1) != 0 && (group == -1 || channel->Group == group)) {
			channel->Pause();
		}
	}
}

// gamemd 0x4037C0 AudioDeviceTag::ResumeChannels(int) (?)
void AudioDeviceTag::ResumeChannels(int group)
{
	for (AudioListNode * node = AudioListNode::First(&Channels); node != nullptr; node = AudioListNode::Next_(node)) {
		AudioChannelTag * const channel = static_cast<AudioChannelTag *>(node);
		if ((channel->Flags & 4) != 0 && (group == -1 || channel->Group == group)) {
			channel->Resume();
		}
	}
}

// gamemd 0x404FD0 AudioEventTag::PauseAll() (?)
void AudioEventTag::PauseAll()
{
	if (AudioController::SystemStarted == 0) {
		return;
	}
	for (AudioListNode * node = List.Next; node != &List; node = node->Next) {
		static_cast<AudioEventTag *>(node)->Pause(); // 0x4053E0, inline
	}
}

// gamemd 0x405040 AudioEventTag::ResumeAll() (?)
void AudioEventTag::ResumeAll()
{
	if (AudioController::SystemStarted == 0) {
		return;
	}
	for (AudioListNode * node = List.Next; node != &List; node = node->Next) {
		static_cast<AudioEventTag *>(node)->Resume(); // 0x405430, inline
	}
}

// gamemd 0x406EA0 Audio::PauseEffects() (?)
void Audio::PauseEffects()
{
	if (Device != nullptr) {
		Device->PauseChannels(1);
	}
	AudioEventTag::PauseAll();
	VocClass::PauseAllTracked(); // a tail jump
}

// gamemd 0x406EC0 Audio::ResumeEffects() (?)
void Audio::ResumeEffects()
{
	VocClass::ResumeAllTracked();
	AudioEventTag::ResumeAll();
	if (Device != nullptr) {
		Device->ResumeChannels(1); // a tail jump
	}
}

// gamemd 0x406F00 Audio::Pause() (?)
void Audio::Pause()
{
	if (!ChronoScreenEffect::Active()) {
		// PauseEffects (0x406EA0), inline.
		if (Device != nullptr) {
			Device->PauseChannels(1);
		}
		AudioEventTag::PauseAll();
		VocClass::PauseAllTracked();
	}
	VoxClass::Pause();
	VoxClass::PauseSecondStream(); // a tail jump
}

// gamemd 0x406F40 Audio::Resume() (?)
void Audio::Resume()
{
	VoxClass::ResumeSecondStream();
	VoxClass::Resume();
	// ResumeEffects (0x406EC0), inline; the chrono screen effect is not
	// asked here.
	VocClass::ResumeAllTracked();
	AudioEventTag::ResumeAll();
	if (Device != nullptr) {
		Device->ResumeChannels(1); // a tail jump
	}
}

#include "audio/audiostream.h"

// gamemd 0x404E70 AudioEventTag::DestroyAll() (?)
void AudioEventTag::DestroyAll()
{
	if (AudioController::SystemStarted == 0) { // 0x87E2A0
		return;
	}
	// The next entry is read before the event goes.
	for (AudioListNode * node = List.Next; node != &List;) { // 0x87E180
		AudioListNode * const next = node->Next;
		AudioEventTag * const event = static_cast<AudioEventTag *>(node);
		event->Stop(); // 0x4052F0, in line
		event->Remove();
		event->Stamp = 0; // +0x138
		if ((event->Flags & 0x80) != 0) {
			::operator delete(static_cast<void *>(event));
		} else if (Pool != nullptr) {
			// The pool pointer is read without a null check; no pool
			// takes nothing back here.
			Pool->Give(event);
		}
		--Count; // 0x87E28C
		node = next;
	}
}

// gamemd 0x406E80 Audio::StopEffects() (?)
void Audio::StopEffects()
{
	if (Device != nullptr) { // 0x87E728
		Device->HaltChannels(1);
	}
	AudioEventTag::DestroyAll(); // a tail jump
}

// gamemd 0x406EE0 Audio::StopAll() (?)
void Audio::StopAll()
{
	if (Device != nullptr) {
		Device->HaltChannels(1);
	}
	AudioEventTag::DestroyAll();
	AudioStream::HaltAll(); // a tail jump
}
