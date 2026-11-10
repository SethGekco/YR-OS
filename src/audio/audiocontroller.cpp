#include "audio/audiocontroller.h"

#include "audio/vocclass.h"

int AudioController::SystemStarted = 0;

// gamemd 0x405BE0 AudioController::AudioController()
AudioController::AudioController()
{
	AudioIndex = &AudioIDXData::Instance;
	Event = nullptr;
	Stamp = 0;
	EventType = nullptr;
}

// gamemd 0x4060F0 AudioController::SetEvent(void*, VocClass*)
void AudioController::SetEvent(AudioEventTag * event, VocClass * eventType)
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
VocClass * AudioController::GetEventType() const
{
	if (SystemStarted != 0 && AudioIndex == &AudioIDXData::Instance) {
		return EventType;
	}
	return nullptr;
}

// gamemd 0x406310 AudioController::GetEventType(void*)
VocClass * AudioController::GetEventType(AudioEventTag const * event)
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

// What Stop (0x405D40) and the destructor (0x405C00) both do to an event
// that is still theirs; the two bodies are the same instructions in the
// executable.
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
		VocClass const * const type = event->Type;
		if (EventType == type && Stamp == event->Stamp) {
			// The type is read without a null check (a handle whose type
			// and the event's are both null would read address 0x10 in the
			// original; SetEvent never leaves that pair behind for a live
			// event that has a type).
			if ((type->Control & VocClass::ControlLoop) == 0 || type->Loop != 0) {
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
