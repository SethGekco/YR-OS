#pragma once

#include "audio/audioidxdata.h"

class VocClass;
struct AudioController;

// A sound the mixer is playing (the "AudioEventTag" of YRpp's Audio.h,
// which does not declare it). Only the three fields the converted
// AudioController functions touch are declared, named by what they do with
// them (?); the real structure is longer (at least 0x27C bytes).
struct AudioEventTag
{
	VocClass * Type = nullptr;             // +0x24   (?) the sound it plays
	unsigned Stamp = 0;                    // +0x138  (?) which use of this slot it is
	AudioController * Controller = nullptr; // +0x278 (?) the handle that holds it
};

// The handle an object keeps on a sound it is playing (YRpp Audio.h,
// AudioController), 0x14 bytes. ObjectClass carries two (the ambient
// sound and a custom sound).
struct AudioController
{
	// Clears the first three words and points AudioIndex at the one
	// AudioIDXData pointer (0x87E294); Unused is not written (it starts 0
	// here).
	AudioController();

	// Takes `event` (a null one too) and `eventType`, but only when this
	// handle points at the sound system's index. From an event it copies
	// the stamp, takes the event's own type when none was given, and
	// writes itself into the event.
	void SetEvent(AudioEventTag * event, VocClass * eventType);

	// The event, when the sound system is up, this handle points at its
	// index, and the event is still the one that was set: same type and
	// same stamp. An event that has changed hands is forgotten (null from
	// then on).
	AudioEventTag * GetEvent();

	// The event's type as it was set (not checked against the event), null
	// when the sound system is down or the handle is not its own.
	VocClass * GetEventType() const;

	// Not a member in the executable (ECX is the event): the type of an
	// event.
	static VocClass * GetEventType(AudioEventTag const * event);

	// Set by the sound system's start (0x403ED0), cleared by its shutdown
	// (0x403FA0): the int at 0x87E2A0, named by behavior (?).
	static int SystemStarted;

	AudioEventTag * Event = nullptr;     // +0x00
	unsigned Stamp = 0;                  // +0x04
	VocClass * EventType = nullptr;      // +0x08
	AudioIDXData ** AudioIndex = nullptr; // +0x0C  &AudioIDXData::Instance
	unsigned Unused = 0;                 // +0x10  not written by the constructor
};
