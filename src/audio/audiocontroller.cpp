#include "audio/audiocontroller.h"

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
