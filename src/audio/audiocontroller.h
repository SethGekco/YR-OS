#pragma once

#include "audio/audioidxdata.h"

class VocClass;
struct AudioController;

struct AudioChannelTag;

// (?) The table of device functions a mixer channel points at (+0xD4 of the
// channel). Each entry takes the channel in ECX. Only the three entries the
// converted functions call are declared, named by behavior.
struct AudioDriverTag
{
	void (*Stop)(AudioChannelTag * channel) = nullptr;   // +0x10  (?) called for a channel with flag 1 or 4
	void (*Lock)(AudioChannelTag * channel) = nullptr;   // +0x28  (?) called before the channel is changed
	void (*Unlock)(AudioChannelTag * channel) = nullptr; // +0x2C  (?) and after
};

struct AudioEventTag;

// (?) A mixer channel: what an AudioEventTag plays through (+0xB0 of the
// event). YRpp does not declare it; only the fields the converted functions
// touch are declared, named by behavior.
struct AudioChannelTag
{
	// (?) Stops the channel's device (only when flag 1 or 4 is set) between
	// Lock and Unlock, calls the completion callback when there is one, and
	// clears the word at +0x168. Named by behavior.
	void Halt();

	// (?) Clears flag 0x10 between Lock and Unlock. Named by behavior.
	void ClearFlag10();

	// The driver's Lock and Unlock entries for this channel (two tail jumps
	// in the executable). Named by behavior (?).
	void Lock();
	void Unlock();

	int unknown_90 = 0;                                     // +0x90
	int unknown_98 = 0;                                     // +0x98
	int unknown_9C = 0;                                     // +0x9C
	unsigned Flags = 0;                                     // +0xA4
	int unknown_B4 = 0;                                     // +0xB4
	int unknown_B8 = 0;                                     // +0xB8
	void (*Callback)(AudioChannelTag * channel) = nullptr;  // +0xBC  (?) called by Halt, channel in ECX
	AudioEventTag * Event = nullptr;                        // +0xC0  (?) the event playing through it
	AudioDriverTag * Driver = nullptr;                      // +0xD4
	int unknown_168 = 0;                                    // +0x168
};

// (?) A loaded sample an event refers to (the pointers at +0x28 of the
// event). Only its use count is declared.
struct AudioSampleTag
{
	// One user less; the count does not go below 0.
	void Release();

	int UseCount = 0; // +0x0C (?)
};

// A sound the mixer is playing (the "AudioEventTag" of YRpp's Audio.h,
// which does not declare it). Only the fields the converted
// AudioController functions touch are declared, named by what they do with
// them (?); the real structure is longer (at least 0x27C bytes).
struct AudioEventTag
{
	unsigned Flags = 0;                    // +0x18   (?) 1: stopped, 2: its channel is halted on Stop, 0x20|0x40: ending
	int State = 0;                         // +0x1C   (?) Stop stores 4
	VocClass * Type = nullptr;             // +0x24   (?) the sound it plays
	AudioSampleTag * Samples[32] = {};     // +0x28   (?) SampleCount of them are in use
	int SampleCount = 0;                   // +0xA8   (?)
	AudioChannelTag * Channel = nullptr;   // +0xB0   (?) what it plays through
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

	// As Stop, and the handle then no longer points at the sound system's
	// index (AudioIndex null), so a second call does nothing more.
	~AudioController();

	// Stops the sound at once (YRpp). Only for a started sound system, a
	// handle that points at its index and an event that is still the one
	// that was set (same type, same stamp) and not stopped yet: the
	// event's channel, when it is still playing this event, is halted
	// (only an event with flag 2) and released and forgets the event; the
	// event's samples are released; the event is marked stopped (flag 1,
	// state 4, stamp 0, no controller). The handle forgets event and type
	// in every case (the event only when the system is up and the handle
	// its own).
	void Stop();

	// Ends the sound, letting it fade out (YRpp): under the same conditions
	// as Stop, an event without flag 0x20 gets flags 0x60 (between Lock and
	// Unlock of its channel when the channel still plays it). The handle
	// forgets event and type as in Stop.
	void End();

	// As End, but only for a sound that loops until it is ended (its type
	// has Control=loop and no Loop= count): any other sound keeps playing
	// and the handle keeps its event, forgetting only the type. A handle
	// whose event has changed hands forgets it as in End.
	void EndLooping();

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
