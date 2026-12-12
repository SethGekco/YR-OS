#include "audio/audiocontroller.h"
#include "audio/audiostream.h"

#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "game/game.h"
#include "platform/dsound.h"
#include "platform/stricmp.h"
#include "session/sessionclass.h"
#include "super/chronoscreeneffect.h"

#include <cstdio>
#include <cstring>
#include <new>

int AudioController::SystemStarted = 0; // 0x87E2A0

AudioListNode AudioEventClassTag::List; // 0x87E250
AudioListNode AudioEventTag::List;      // 0x87E180
AudioPoolTag * AudioEventTag::Pool = nullptr; // 0x87E2A8
int AudioEventTag::Count = 0;           // 0x87E28C
int AudioEventTag::Peak = 0;            // 0x87E290
unsigned AudioEventTag::NextStamp = 1;  // 0x81610C
int AudioEventTag::Enabled = 1;         // 0x816108
int AudioEventTag::Ready = 0;           // 0x87E2A4
AudioDeviceTag * AudioEventTag::EventDevice = nullptr; // 0x87E29C
AudioListNode Audio::Drivers;           // 0x87DD88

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

// gamemd 0x402800 AudioChannelTag::SetFormat(AudioSampleData const *) (?)
int AudioChannelTag::SetFormat(AudioSampleData const * format)
{
	// repe cmpsd over the eight words at +0x17C.
	if (std::memcmp(&Format, format, sizeof(AudioSampleData)) == 0) {
		FormatChanged = 0; // +0x19C
		return 0;
	}
	FormatChanged = 1;
	Format = *format; // rep movsd
	return FormatChanged;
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

// gamemd 0x404140 AudioEventTag::ReleaseChannel() (?)
void AudioEventTag::ReleaseChannel()
{
	AudioChannelTag * const channel = Channel; // +0xB0
	if (channel == nullptr || channel->Event != this) { // +0xC0
		return;
	}
	if ((Flags & 2) != 0) { // +0x18
		channel->Halt(); // 0x4025B0
	}
	// The channel is read again for each store.
	Channel->ClearFlag10(); // 0x4026F0
	Channel->Event = nullptr;       // +0xC0
	Channel->Callback = nullptr;    // +0xBC
	Channel->unknown_B4 = 0;
	Channel->unknown_B8 = 0;
	Channel->unknown_90 = 0;
	Channel->unknown_98 = 0;
	Channel->unknown_9C = 0;
	Channel = nullptr;
}

// gamemd 0x404D80 AudioEventTag::ReleaseSamples() (?)
void AudioEventTag::ReleaseSamples()
{
	for (int i = 0; i < SampleCount; ++i) { // +0xA8, read again after each
		Samples[i]->Release(); // 0x401F90; not checked for null
		Samples[i] = nullptr;  // +0x28
	}
	SampleCount = 0;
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

// gamemd 0x405E80 AudioController::StopLooping()
void AudioController::StopLooping()
{
	if (SystemStarted != 0 && AudioIndex == &AudioIDXData::Instance && Event != nullptr) { // 0x87E2A0; +0x0C
		AudioEventTag * const event = Event;
		AudioEventClassTag const * const type = event->Type; // +0x24
		if (EventType == type && Stamp == event->Stamp) { // +0x08; +0x04, event +0x138
			// The type is read without a null check, as in EndLooping.
			if ((type->Control & AudioEventClassTag::ControlLoop) == 0 || type->Loop != 0) { // +0x10, +0x4C
				// Quirk: the event stays in the handle; only the type goes.
				EventType = nullptr;
				return;
			}
			if ((event->Flags & 1) == 0) { // +0x18
				// The same instructions as Stop's.
				StopEvent(event);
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

// gamemd 0x406190 AudioEventTag::SetVolume(unsigned) (?)
void AudioEventTag::SetVolume(unsigned volume)
{
	// The event arrives in ECX, the volume in EDX.
	unsigned level = volume;
	if (volume > 0x4000) {
		level = 0x4000;
	} else if (static_cast<int>(volume) < 0) {
		level = 0; // never taken: such a value is above 0x4000 unsigned
	}
	// The type (+0x24) read without a null check.
	unsigned const scaled = ((static_cast<unsigned>(Type->Volume.Current) >> 16) * level) >> 14; // +0x1C of the type
	Levels.Volume.Set(static_cast<int>(scaled)); // +0xB8; 0x407150
	Levels.Volume.Update();                      // 0x4071C0, a tail jump
}

// gamemd 0x406250 AudioEventTag::SetPan(unsigned) (?)
void AudioEventTag::SetPan(unsigned pan)
{
	if (pan > 0x4000) {
		pan = 0x4000;
	} else if (static_cast<int>(pan) < 0) {
		pan = 0; // never taken, as above
	}
	Levels.Pan.Set(static_cast<int>(pan)); // +0x108; 0x407150, a tail jump
}

// gamemd 0x4062C0 AudioEventTag::SetRates(unsigned, unsigned) (?)
void AudioEventTag::SetRates(unsigned duration, unsigned durationHigh)
{
	Levels.Volume.SetRate(0x4000, duration, durationHigh);     // +0xB8; 0x4071A0
	Levels.unknown_28.SetRate(0x4000, duration, durationHigh); // +0xE0
	Levels.Pan.SetRate(0x4000, duration, durationHigh);        // +0x108
}

// gamemd 0x406320 AudioEventTag::LoopsUntilEnded() const (?)
bool AudioEventTag::LoopsUntilEnded() const
{
	// The type (+0x24) read without a null check.
	return (Type->Control & AudioEventClassTag::ControlLoop) != 0 && Type->Loop == 0; // +0x10, +0x4C
}

// gamemd 0x406340 AudioEventTag::GetName() const (?)
char const * AudioEventTag::GetName() const
{
	if (AudioController::SystemStarted == 0) { // 0x87E2A0
		return "no events"; // 0x816204
	}
	if (Type == nullptr) { // +0x24
		return "unknown"; // 0x816210
	}
	return Type->Name; // +0x6C
}

// gamemd 0x406360 AudioEventClassTag::Find(char const *) (?)
AudioEventClassTag * AudioEventClassTag::Find(char const * name)
{
	// The name arrives in ECX.
	if (AudioController::SystemStarted == 0) {
		return nullptr;
	}
	for (AudioListNode * node = AudioListNode::First(&List); node != nullptr; node = AudioListNode::Next_(node)) { // 0x87E250
		AudioEventClassTag * const known = static_cast<AudioEventClassTag *>(node);
		if (Platform_Stricmp(name, known->Name) == 0) { // 0x7C8D20
			return known;
		}
	}
	return nullptr;
}

// gamemd 0x406760 AudioEventTag::DumpCounts(void (*)(char const *)) (?)
void AudioEventTag::DumpCounts(void (*print)(char const * text))
{
	if (AudioSampleCacheTag::Instance == nullptr) { // 0x87E298
		return;
	}
	char line[200];
	std::sprintf(line, "AudioEvents : %05d - Max: %05d", Count, Peak); // 0x7C8EF4; 0x81624C; 0x87E28C, 0x87E290
	print(line);
	std::sprintf(line, "StaticSounds: %05d - Max: %05d", VocClass::TrackedCount, VocClass::TrackedPeak); // 0x81622C; 0xB1D3A8, 0xB1D3AC
	print(line);
}

// gamemd 0x4050C0 AudioEventTag::FreeStopped() (?)
void AudioEventTag::FreeStopped()
{
	if (AudioController::SystemStarted == 0) { // 0x87E2A0
		return;
	}
	for (AudioListNode * node = List.Next; node != &List;) { // 0x87E180
		AudioListNode * const next = node->Next;
		AudioEventTag * const event = static_cast<AudioEventTag *>(node);
		if ((event->Flags & 1) != 0) { // +0x18
			event->Remove(); // 0x407450
			event->Stamp = 0; // +0x138
			if ((event->Flags & 0x80) != 0) {
				::operator delete(static_cast<void *>(event)); // 0x7C8B3D
			} else {
				Pool->Give(event); // 0x87E2A8, read without a null check; 0x407530
			}
			--Count; // 0x87E28C
		}
		node = next;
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

// gamemd 0x40A7A0 Audio::DirectSound() (?)
void * Audio::DirectSound()
{
	return Platform::DirectSound; // 0x87E89C
}

// gamemd 0x40A7C0 Audio::SetPrimaryFormat(int, int, int) (?)
void Audio::SetPrimaryFormat(int rate, int bits, int channels)
{
	Platform::IDirectSoundBuffer * const buffer = Platform::PrimaryBuffer; // 0x87E8A0
	if (buffer == nullptr) {
		return;
	}
	Platform::WaveFormatEx format;
	format.FormatTag = 1;
	format.Channels = static_cast<unsigned short>(channels);
	format.SamplesPerSec = static_cast<unsigned>(rate);
	// The bytes a sample by a signed division (toward zero), the block
	// size kept to 16 bits before it is multiplied by the rate.
	format.BlockAlign = static_cast<unsigned short>((bits / 8) * channels);
	format.AvgBytesPerSec = static_cast<unsigned>(format.BlockAlign) * static_cast<unsigned>(rate);
	format.BitsPerSample = static_cast<unsigned short>(bits);
	format.ExtraSize = 0;
	buffer->Stop();                                 // +0x48
	Platform::PrimaryBuffer->SetFormat(&format);    // +0x38
	Platform::PrimaryBuffer->Play(0, 0, Platform::DSBPLAY_LOOPING); // +0x30
}

// gamemd 0x40A850 Audio::RestorePrimaryFormat() (?)
void Audio::RestorePrimaryFormat()
{
	AudioDeviceTag const * const device = GetDevice(); // 0x407010
	Platform::IDirectSoundBuffer * const buffer = Platform::PrimaryBuffer; // 0x87E8A0
	if (buffer == nullptr || device == nullptr) {
		return;
	}
	buffer->Stop(); // +0x48
	// The channels and the bytes a sample are read as 16-bit numbers.
	unsigned short const channels = static_cast<unsigned short>(device->Format.NumChannels);  // +0x50
	unsigned short const bytes = static_cast<unsigned short>(device->Format.BytesPerSample);  // +0x54
	unsigned const rate = device->Format.SampleRate;                                            // +0x4C
	Platform::WaveFormatEx format;
	format.FormatTag = 1;
	format.Channels = channels;
	format.SamplesPerSec = rate;
	format.BlockAlign = static_cast<unsigned short>(bytes * channels);
	format.AvgBytesPerSec = static_cast<unsigned>(format.BlockAlign) * rate;
	format.BitsPerSample = static_cast<unsigned short>(bytes * 8);
	format.ExtraSize = 0;
	Platform::PrimaryBuffer->SetFormat(&format); // +0x38
	Platform::PrimaryBuffer->Play(0, 0, Platform::DSBPLAY_LOOPING); // +0x30
}

int const Audio::DecibelTable[101] = { // 0x816380
	-10000, -6644, -5644, -5059, -4644, -4322, -4059, -3837, -3644, -3474,
	-3322, -3184, -3059, -2943, -2837, -2737, -2644, -2556, -2474, -2396,
	-2322, -2252, -2184, -2120, -2059, -2000, -1943, -1889, -1837, -1786,
	-1737, -1690, -1644, -1599, -1556, -1515, -1474, -1434, -1396, -1358,
	-1322, -1286, -1252, -1218, -1184, -1152, -1120, -1089, -1059, -1029,
	-1000, -971, -943, -916, -889, -862, -837, -811, -786, -761,
	-737, -713, -690, -667, -644, -621, -599, -578, -556, -535,
	-515, -494, -474, -454, -434, -415, -396, -377, -358, -340,
	-322, -304, -286, -269, -252, -234, -218, -201, -184, -168,
	-152, -136, -120, -105, -89, -74, -59, -44, -29, -14,
	0,
};

// gamemd 0x40A900 Audio::VolumeToDecibels(int) (?)
int Audio::VolumeToDecibels(int volume)
{
	// volume x 100 wraps in 32 bits; the division by 256 is signed and
	// toward zero (the original adds 0xFF to a negative product before
	// the arithmetic shift).
	int const product = static_cast<int>(static_cast<unsigned>(volume) * 100u);
	int index = product / 256;
	if (index > 100) {
		return DecibelTable[100];
	}
	if (index < 0) {
		index = 0;
	}
	return DecibelTable[index];
}

// gamemd 0x40A940 Audio::StopPrimary() (?)
void Audio::StopPrimary()
{
	if (Platform::PrimaryBuffer != nullptr) { // 0x87E8A0
		Platform::PrimaryBuffer->Stop();  // +0x48
	}
}

// gamemd 0x40A950 Audio::ServicePrimary() (?)
void Audio::ServicePrimary()
{
	if (Platform::PrimaryBuffer == nullptr) { // 0x87E8A0
		return;
	}
	// The status word is a stack slot the original leaves as it was when
	// GetStatus fails without writing it; 0 here. GetStatus's answer is
	// not looked at.
	unsigned status = 0;
	Platform::PrimaryBuffer->GetStatus(&status); // +0x24
	if ((status & Platform::DSBSTATUS_BUFFERLOST) != 0) {
		Platform::PrimaryBuffer->Restore(); // +0x50
	}
	if ((status & Platform::DSBSTATUS_PLAYING) == 0) {
		Platform::PrimaryBuffer->Play(0, 0, Platform::DSBPLAY_LOOPING); // +0x30
	}
}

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
AudioLevelsTag * Audio::MusicLevels = nullptr;     // 0x87E744
AudioLevelsTag * Audio::MusicLevels2 = nullptr;    // 0x87E754
AudioLevelsTag * Audio::DeviceLevels = nullptr;    // 0x87E73C
AudioLevelsTag * Audio::EffectLevels = nullptr;    // 0x87E748
AudioLevelsTag * Audio::OtherLevels = nullptr;     // 0x87E74C
unsigned long long & Audio::StreamInterval = AudioStream::ServiceState.Interval; // 0x87E780
AudioIDXData * Audio::SoundIndex = nullptr;        // 0x87E724
MixFileClass * Audio::AudioMix = nullptr;          // 0x87E734
MixFileClass * Audio::ThemeMix = nullptr;          // 0x87E738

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

// gamemd 0x402040 AudioChannelTag::Create(AudioDeviceTag *) (?)
AudioChannelTag * AudioChannelTag::Create(AudioDeviceTag * device)
{
	AudioChannelTag * const channel = new AudioChannelTag; // 0x7C8E17, 0x1C0 bytes, zero-filled
	channel->InitNode(); // 0x4072D0
	channel->Repeats = 0; // +0xA8
	channel->Flags = 0;   // +0xA4
	channel->Mixed.Init(); // +0xD8; 0x401000
	channel->PieceDoneHandler = &PieceDone; // +0x15C; 0x4022C0
	channel->SoundDoneHandler = &SoundDone; // +0x160; 0x402330
	channel->FinishedHandler = &Finished;   // +0x164; 0x4023F0
	channel->Fill = nullptr;   // +0xB0
	channel->unknown_B4 = 0;
	channel->unknown_B8 = 0;
	channel->Callback = nullptr; // +0xBC
	channel->Event = nullptr;    // +0xC0
	channel->Group = 1;          // +0x0C
	channel->Repeats = 0;
	channel->Flags = 0;
	channel->Priority = 0;       // +0xA0
	channel->unknown_94 = reinterpret_cast<std::intptr_t>(Audio::ChannelLevels); // 0x87DE30
	channel->unknown_90 = 0;
	channel->unknown_98 = 0;
	channel->unknown_9C = 0;
	channel->Levels.Init();      // +0x10; 0x401000
	channel->unknown_168 = 0;
	channel->Device = device;    // +0xAC
	channel->Driver = device->ChannelDriver; // +0xD4 from +0x1D0
	channel->Format = device->Format;        // +0x17C from +0x44, eight words
	channel->FormatChanged = 0;  // +0x19C
	channel->unknown_1A0 = 0;
	if (device->ChannelDriver->Open(channel) != 0) { // +0x04 of the table
		channel->Driver->Close(channel); // +0x08
		delete channel; // 0x7C8B3D
		return nullptr;
	}
	return channel;
}

// gamemd 0x402170 AudioChannelTag::Destroy() (?)
void AudioChannelTag::Destroy()
{
	Driver->Close(this); // +0xD4, +0x08 of the table
	delete this;
}

// gamemd 0x4035B0 AudioDeviceTag::FirstChannel(AudioListNode **) (?)
void AudioDeviceTag::FirstChannel(AudioListNode ** first)
{
	*first = AudioListNode::First(&Channels); // +0xF8; 0x4073C0
}

// gamemd 0x403810 AudioDeviceTag::CallMix() (?)
void AudioDeviceTag::CallMix()
{
	Mix(this); // jmp [ecx+0x10C]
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

namespace {

// The keyword tables of sound(md).ini's reader: a name and its value,
// ended by a null name whose value is what an unknown name gives.
struct SoundKeyword
{
	char const * Name;
	unsigned Value;
};

SoundKeyword const PriorityKeywords[] = { // 0x816018
	{"LOWEST", 0}, {"LOW", 1}, {"NORMAL", 2}, {"HIGH", 3}, {"CRITICAL", 4}, {nullptr, 2},
};

SoundKeyword const TypeKeywords[] = { // 0x816048
	{"AMBIENT", 0x1000}, {"VIOLENT", 0x1}, {"MOVEMENT", 0x2}, {"QUIET", 0x4}, {"LOUD", 0x8},
	{"GLOBAL", 0x10}, {"SCREEN", 0x20}, {"LOCAL", 0x40}, {"PLAYER", 0x80}, {"NORMAL", 0},
	{"GUN_SHY", 0x200}, {"NOISE_SHY", 0x100}, {"UNSHROUD", 0x400}, {"SHROUD", 0x800}, {nullptr, 0},
};

SoundKeyword const ControlKeywords[] = { // 0x8160C0
	{"ALL", 0x4}, {"LOOP", 0x1}, {"RANDOM", 0x2}, {"PREDELAY", 0x8}, {"INTERRUPT", 0x10},
	{"ATTACK", 0x20}, {"DECAY", 0x40}, {"AMBIENT", 0x80}, {nullptr, 0},
};

// The entry `name` matches (without case, 0x7C8D20), or the table's end.
SoundKeyword const & FindKeyword(SoundKeyword const * table, char const * name)
{
	while (table->Name != nullptr && Platform_Stricmp(name, table->Name) != 0) {
		++table;
	}
	return *table;
}

} // namespace

// gamemd 0x4067D0 AudioEventClassTag::ParsePriority(char const *, int *) (?)
bool AudioEventClassTag::ParsePriority(char const * name, int * priority)
{
	SoundKeyword const & entry = FindKeyword(PriorityKeywords, name);
	if (priority != nullptr) {
		*priority = static_cast<int>(entry.Value);
	}
	return entry.Name != nullptr;
}

// gamemd 0x406820 AudioEventClassTag::ParseControl(unsigned *, char const *) (?)
bool AudioEventClassTag::ParseControl(unsigned * control, char const * name)
{
	SoundKeyword const & entry = FindKeyword(ControlKeywords, name);
	if (control != nullptr) {
		*control |= entry.Value;
	}
	return entry.Name != nullptr;
}

// gamemd 0x406870 AudioEventClassTag::ParseType(unsigned *, char const *) (?)
bool AudioEventClassTag::ParseType(unsigned * type, char const * name)
{
	SoundKeyword const & entry = FindKeyword(TypeKeywords, name);
	if (type != nullptr) {
		if ((entry.Value & 0x60) != 0) {
			*type &= ~0x60u; // SCREEN and LOCAL
		} else if ((entry.Value & 0xC00) != 0) {
			*type &= ~0xC00u; // UNSHROUD and SHROUD
		}
		*type |= entry.Value;
	}
	return entry.Name != nullptr;
}

// gamemd 0x402C00 Audio::FirstDriver(AudioListNode **) (?)
void Audio::FirstDriver(AudioListNode ** first)
{
	*first = AudioListNode::First(&Drivers); // the pointer at 0x815E98; 0x4073C0
}

// gamemd 0x405B50 AudioEventTag::GetChannel(int, unsigned) (?)
AudioChannelTag * AudioEventTag::GetChannel(int priority, unsigned flags)
{
	AudioChannelTag * channel = nullptr;
	if (EventDevice != nullptr) { // 0x87E29C
		channel = EventDevice->FindChannel(1); // 0x4035F0
		if (channel != nullptr) {
			if ((channel->Flags & 0x15) != 0 && channel->Priority > priority) { // +0xA4, +0xA0 (signed)
				return nullptr;
			}
			channel->Halt(); // 0x4025B0
			channel->unknown_94 = reinterpret_cast<std::intptr_t>(Audio::EffectLevels);       // 0x87E748
			channel->unknown_9C = reinterpret_cast<std::intptr_t>(SessionClass::PausedLevels); // 0x87E758
			channel->Priority = priority;
			channel->Repeats = (flags & 1) != 0 ? -1 : 0; // +0xA8
		}
	}
	return channel;
}

// gamemd 0x4054A0 AudioEventTag::PlayNextSound() (?)
int AudioEventTag::PlayNextSound()
{
	if (Channel->Event != this) { // +0xB0, its +0xC0
		return 0;
	}
	Channel->Lock(); // 0x4026A0
	AudioSoundTag * const sound = NextSound; // +0x148
	Flags |= 8;
	Channel->SetSound(sound);                     // 0x402790
	Channel->Levels.unknown_28.Set(Frequency);    // +0x38 of the channel; 0x407150
	// 0x4000 less VolumeCut percent of it: the cut shifted left by 14 and
	// divided by 100 unsigned.
	int volume = 0x4000;
	if (VolumeCut > 0) { // +0x150
		volume = 0x4000 - static_cast<int>((static_cast<unsigned>(VolumeCut) << 14) / 100u);
	}
	Channel->Levels.Volume.Set(volume); // +0x10
	State = 3;
	Flags |= 2;
	NextSound = nullptr;
	if (Channel->Start() != 0) { // 0x402720
		State = 1;
		NextSound = sound;
		Flags &= ~2u;
		Channel->Unlock(); // 0x4026B0
		return 0;
	}
	Channel->Unlock();
	return 1;
}

// gamemd 0x402430 AudioChannelTag::IsTaken() const (?)
unsigned AudioChannelTag::IsTaken() const
{
	return Flags & 8; // +0xA4
}

// gamemd 0x401FB0 AudioSampleTag::GetUseCount() const (?)
int AudioSampleTag::GetUseCount() const
{
	return UseCount; // +0x0C
}

// gamemd 0x402020 AudioSampleTag::GetID() const (?)
int AudioSampleTag::GetID() const
{
	return ID; // +0x14
}

// gamemd 0x405490 AudioEventTag::GetPauseCount() const (?)
int AudioEventTag::GetPauseCount() const
{
	return PauseCount; // +0x158
}

// gamemd 0x406730 AudioEventTag::Disable() (?)
void AudioEventTag::Disable()
{
	Enabled = 0; // 0x816108
}

// gamemd 0x406740 AudioEventTag::Enable() (?)
void AudioEventTag::Enable()
{
	Enabled = 1; // 0x816108
}

// gamemd 0x406750 AudioEventTag::IsEnabled() (?)
int AudioEventTag::IsEnabled()
{
	return Enabled; // 0x816108
}

// gamemd 0x40A7B0 Audio::PrimaryBuffer() (?)
void * Audio::PrimaryBuffer()
{
	return Platform::PrimaryBuffer; // 0x87E8A0
}
