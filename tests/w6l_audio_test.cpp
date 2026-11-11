// VERIFIES 0x405BE0 (AudioController::AudioController), VERIFIES 0x4060F0
// (SetEvent), VERIFIES 0x406130 (GetEvent), VERIFIES 0x406170 (GetEventType)
// and VERIFIES 0x406310 (the event's own type). Expected states worked out
// by hand from the disassembly.
#include "audio/audiocontroller.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	AudioEventClassTag * const bang = reinterpret_cast<AudioEventClassTag *>(0x1000);
	AudioEventClassTag * const hum = reinterpret_cast<AudioEventClassTag *>(0x2000);

	AudioController handle;
	Check("constructor: idle and on the sound system's index", handle.Event == nullptr && handle.Stamp == 0
		&& handle.EventType == nullptr && handle.AudioIndex == &AudioIDXData::Instance);

	AudioEventTag event;
	event.Type = hum;
	event.Stamp = 77;

	// A handle that is not the sound system's takes nothing.
	AudioController foreign;
	foreign.AudioIndex = nullptr;
	foreign.SetEvent(&event, bang);
	Check("SetEvent: a foreign handle is left alone", foreign.Event == nullptr && foreign.EventType == nullptr
		&& foreign.Stamp == 0 && event.Controller == nullptr);

	handle.SetEvent(&event, bang);
	Check("SetEvent: the event, the given type and the stamp", handle.Event == &event && handle.EventType == bang && handle.Stamp == 77);
	Check("SetEvent: the event points back", event.Controller == &handle);
	Check("the event's own type", AudioController::GetEventType(&event) == hum);

	AudioController::SystemStarted = 0;
	Check("GetEvent: nothing while the sound system is down", handle.GetEvent() == nullptr && handle.Event == &event);
	Check("GetEventType: nothing while the sound system is down", handle.GetEventType() == nullptr);
	AudioController::SystemStarted = 1;
	Check("GetEventType: as it was set", handle.GetEventType() == bang);
	Check("GetEvent: the type given differs from the event's, so the event is forgotten",
		handle.GetEvent() == nullptr && handle.Event == nullptr);
	Check("GetEventType: still the type that was set", handle.GetEventType() == bang);

	// No type given: the event's own, and the event stays valid.
	AudioController other;
	other.SetEvent(&event, nullptr);
	Check("SetEvent: no type takes the event's", other.EventType == hum && event.Controller == &other);
	Check("GetEvent: the event while nothing changed", other.GetEvent() == &event && other.Event == &event);
	event.Stamp = 78;
	Check("GetEvent: a reused slot is forgotten", other.GetEvent() == nullptr && other.Event == nullptr);
	Check("GetEvent: and stays forgotten", other.GetEvent() == nullptr);

	// A null event: the type is kept as given, the stamp is not touched.
	other.SetEvent(nullptr, bang);
	Check("SetEvent: no event", other.Event == nullptr && other.EventType == bang && other.Stamp == 77);
	Check("GetEvent: no event", other.GetEvent() == nullptr);

	other.AudioIndex = nullptr;
	Check("GetEventType: not for a foreign handle", other.GetEventType() == nullptr);
	other.Event = &event;
	Check("GetEvent: not for a foreign handle", other.GetEvent() == nullptr && other.Event == &event);
	AudioController::SystemStarted = 0;

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
