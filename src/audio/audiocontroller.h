#pragma once

#include "audio/audioidxdata.h"
#include "audio/audiolist.h"
#include "audio/volumestruct.h"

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
	// (Declared after the three above, out of offset order, so that code
	// which fills those three in order keeps working.)
	int (*Start)(AudioChannelTag * channel) = nullptr;   // +0x0C  (?) 0 when the device took the channel
	void (*Pause)(AudioChannelTag * channel) = nullptr;  // +0x14  (?) called for a channel with flag 1
	void (*Resume)(AudioChannelTag * channel) = nullptr; // +0x18  (?) called for a channel with flag 4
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

	// (?) Pauses a playing channel (flag 1): the flag is cleared, the
	// device's Pause entry called and flag 4 set, between Lock and Unlock.
	// Named by behavior.
	void Pause();

	// (?) Resumes a paused channel (flag 4): the device's Resume entry is
	// called, flag 4 cleared and flag 1 set, between Lock and Unlock.
	// Named by behavior.
	void Resume();

	// (?) Sets flag 0x10 between Lock and Unlock. Named by behavior.
	void SetFlag10();

	// The driver's Lock and Unlock entries for this channel (two tail jumps
	// in the executable). Named by behavior (?).
	void Lock();
	void Unlock();

	VolumeStruct Volume;                                    // +0x10  (?) the channel's own level (the stream fades it)
	int unknown_90 = 0;                                     // +0x90
	int unknown_94 = 0;                                     // +0x94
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

// (?) What the sound system knows about one sound of sound(md).ini: the
// structure YRpp's VocClass.h lays out under the name VocClass (the field
// names are YRpp's). The game's own VocClass (audio/vocclass.h) is four
// bytes holding a pointer to one of these, which the executable makes with
// 0x4063B0; an event's type and a handle's EventType point here. 0x148
// bytes; every description is in the ring `List`. The name is chosen by
// behavior, after YRpp's "AudioEventTag".
struct AudioEventClassTag : AudioListNode // +0x00  the ring's node
{
	// Bits of Control (YRpp SoundControl); only the ones the converted
	// code tests.
	enum : unsigned
	{
		ControlLoop = 0x1,   // Control=loop
		ControlAttack = 0x20, // Control=attack: the first sample is an intro
		ControlDecay = 0x40,  // Control=decay: the last sample is an outro
	};

	// Bits of Type (YRpp SoundType); only the ones the converted code
	// tests.
	enum : unsigned
	{
		TypeGlobal = 0x10,   // never quieter than MinVolume
		TypeLocal = 0x40,    // the distance counts from the screen's centre, not from its edge
		TypeShroud = 0x800,  // silent on a cell the player has neither mapped nor unfogged
	};

	// The description named `name` (compared without case), or a new one
	// with the defaults (usable, no Control bits, Type 0x20, Limit 3,
	// Priority 2, Range 10, MinVolume 0.2, Volume at 0x4000, the name cut
	// to 31 characters) added at the end of `List`. Null while the sound
	// system is not started.
	static AudioEventClassTag * FindOrCreate(char const * name);

	// Adds the sample named `name` (leading '$' and '#' characters are
	// skipped) from the sound system's index: false, with nothing done,
	// when all 32 places are taken; otherwise true. A name the index does
	// not have marks the whole sound unusable (SamplesOK 0); without a
	// started system or an index nothing is added.
	bool AddSample(char const * name);

	// The setters the INI reader calls (0x406520 .. 0x406640), each a bare
	// store but for the notes.
	void SetAttack(int attack);
	void SetDecay(int decay);
	void SetPriority(int priority);
	// The volume takes `level` at once (VolumeStruct::Set, then Update).
	void SetVolume(int level);
	// Control takes `control`; Attack and Decay follow its bits: with the
	// bit a count of 0 becomes 1, without it the count becomes 0.
	void SetControl(unsigned control);
	void SetType(unsigned type);
	void SetLimit(int limit);
	void SetRange(int range);
	void SetMinVolume(float minVolume);
	void SetDelay(int minDelay, int maxDelay);
	void SetFDelta(int minFDelta, int maxFDelta);
	// Cut to 0 .. 100.
	void SetVShift(int vshift);
	void SetLoop(int loop);

	// Whether the sound repeats until it is ended: Control=loop and no
	// Loop= count.
	bool LoopsForever() const;

	// Range, MinVolume and Type, each 0 while the sound system is not
	// started.
	int GetRange() const;
	float GetMinVolume() const;
	unsigned GetType() const;

	// The name; "no events" while the sound system is not started.
	char const * GetName() const;

	// Every description, in the order they were made (the ring head at
	// 0x87E250; the sound system's start makes it a head).
	static AudioListNode List;

	int SamplesOK = 0;        // +0x0C  0 once a sample was not found
	unsigned Control = 0;     // +0x10  the Control= keywords as SoundControl bits
	unsigned Type = 0;        // +0x14  the Type= keywords as SoundType bits
	VolumeStruct Volume;      // +0x18
	int Priority = 0;         // +0x40
	int Limit = 0;            // +0x48
	int Loop = 0;             // +0x4C  Loop=: how many times a looping sound repeats, 0 for until it is ended
	int Range = 0;            // +0x50
	float MinVolume = 0.0f;   // +0x54
	int MinDelay = 0;         // +0x58
	int MaxDelay = 0;         // +0x5C
	int MinFDelta = 0;        // +0x60
	int MaxFDelta = 0;        // +0x64
	int VShift = 0;           // +0x68
	char Name[0x20] = {};     // +0x6C
	int SampleIndex[0x20] = {}; // +0xB4  indexes into the sound system's index
	int NumSamples = 0;       // +0x134
	int Attack = 0;           // +0x138
	int Decay = 0;            // +0x13C
};

// A sound the mixer is playing (the "AudioEventTag" of YRpp's Audio.h,
// which does not declare it), 0x280 bytes; every one is in the ring
// `List`. Only the fields the converted functions touch are declared,
// named by what they do with them (?).
struct AudioEventTag : AudioListNode // +0x00  the ring's node
{
	// A new event of `type`, linked at the end of `List` with the next
	// stamp: null when the sound system is switched off or not ready, the
	// type's samples are not all there, or the pool has no block left
	// even after every stopped event (flag 1) was taken out of the list
	// and given back (to the pool, or to the heap for one with flag 0x80).
	// The block is zero-filled and its levels started (AudioLevelsTag::
	// Init). `type` is read without a null check.
	static AudioEventTag * Create(AudioEventClassTag * type);

	// Stops the event unless it is stopped already (flag 1): its channel,
	// when it is still playing this event, is halted (only an event with
	// flag 2) and released and forgets the event; the samples are
	// released; the event is marked stopped (flag 1, state 4, stamp 0, no
	// controller).
	void Stop();

	// Sets flag 8.
	void SetFlag8();

	// (?) One more pause: the first one of a waiting event (state 2) turns
	// its due time into the time that was left.
	void Pause();

	// (?) One pause less (never below none): the last one of a waiting
	// event turns the time left back into a due time.
	void Resume();

	// Every event (the ring head at 0x87E180; the sound system's start
	// makes it a head).
	static AudioListNode List;
	// The pool the events come out of (0x87E2A8), made by the sound
	// system's start (0x403ED0, not converted).
	static AudioPoolTag * Pool;
	static int Count;        // 0x87E28C  events alive
	static int Peak;         // 0x87E290  the most there ever were
	static unsigned NextStamp; // 0x81610C  starts at 1
	static int Enabled;      // 0x816108  (?) starts at 1
	static int Ready;        // 0x87E2A4  (?) set once device, index, mixer and pool exist

	unsigned Flags = 0;                    // +0x18   (?) 1: stopped, 2: its channel is halted on Stop, 0x20|0x40: ending, 0x80: its block came from the heap
	int State = 0;                         // +0x1C   (?) 2: waiting, 3: playing, Stop stores 4
	AudioEventClassTag * Type = nullptr;   // +0x24   (?) the sound it plays
	AudioSampleTag * Samples[32] = {};     // +0x28   (?) SampleCount of them are in use
	int SampleCount = 0;                   // +0xA8   (?)
	AudioChannelTag * Channel = nullptr;   // +0xB0   (?) what it plays through
	AudioLevelsTag Levels;                 // +0xB8   volume, +0xE0, panning (+0x108)
	unsigned Stamp = 0;                    // +0x138  (?) which use of this slot it is
	long long DueTime = 0;                 // +0x140  (?) when a waiting event starts; the time left while paused
	int unknown_154 = 0;                   // +0x154
	int PauseCount = 0;                    // +0x158  (?)
	int unknown_1E0 = 0;                   // +0x1E0
	int unknown_268 = 0;                   // +0x268
	AudioController * Controller = nullptr; // +0x278 (?) the handle that holds it
};

// (?) The sound device the system's start (0x406B10) opens. Nothing of it
// is declared: the converted code only asks whether there is one.
struct AudioDeviceTag;

// The sound system as a whole (YRpp's Audio.h has a class Audio of static
// functions).
namespace Audio {

// (?) The device (the pointer at 0x87E728): null until the start made
// one, and again after the shutdown (0x406D40). Named by behavior.
extern AudioDeviceTag * Device;

// (?) Whether there is a device. Named by behavior; the theme player and
// the main loop ask before they touch the music stream.
bool HasDevice();

// (?) The device itself. Named by behavior.
AudioDeviceTag * GetDevice();

} // namespace Audio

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
	void SetEvent(AudioEventTag * event, AudioEventClassTag * eventType);

	// The event, when the sound system is up, this handle points at its
	// index, and the event is still the one that was set: same type and
	// same stamp. An event that has changed hands is forgotten (null from
	// then on).
	AudioEventTag * GetEvent();

	// The event's type as it was set (not checked against the event), null
	// when the sound system is down or the handle is not its own.
	AudioEventClassTag * GetEventType() const;

	// Not a member in the executable (ECX is the event): the type of an
	// event.
	static AudioEventClassTag * GetEventType(AudioEventTag const * event);

	// Not a member in the executable either (the event in ECX, the level
	// in EDX): sets an event's volume to `volume` (cut to 0 .. 0x4000)
	// scaled by its type's own volume (the integer part of the type's
	// current level, times `volume`, shifted right by 14). A playing event
	// (state 3) fades to it; any other takes it at once.
	static void AdjustAudioEventVolume(AudioEventTag * event, unsigned volume);

	// The same for the panning (cut to 0 .. 0x4000, not scaled); an event
	// that is not playing gets the target without the Update that the
	// volume gets.
	static void AdjustAudioEventPanning(AudioEventTag * event, unsigned pan);

	// Set by the sound system's start (0x403ED0), cleared by its shutdown
	// (0x403FA0): the int at 0x87E2A0, named by behavior (?).
	static int SystemStarted;

	AudioEventTag * Event = nullptr;     // +0x00
	unsigned Stamp = 0;                  // +0x04
	AudioEventClassTag * EventType = nullptr; // +0x08
	AudioIDXData ** AudioIndex = nullptr; // +0x0C  &AudioIDXData::Instance
	unsigned Unused = 0;                 // +0x10  not written by the constructor
};
