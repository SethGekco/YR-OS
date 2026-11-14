#pragma once

#include "audio/audiobuffer.h"
#include "audio/audioidxdata.h"
#include "audio/audiolist.h"
#include "audio/volumestruct.h"
#include "ui/sessionipb.h"

#include <cstdint>

struct AudioController;

struct AudioChannelTag;

// (?) The table of device functions a mixer channel points at (+0xD4 of the
// channel). Each entry takes the channel in ECX. Only the entries the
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
	void (*Again)(AudioChannelTag * channel) = nullptr;  // +0x24  (?) called when a channel's sound ended and starts over or goes on
	int (*Open)(AudioChannelTag * channel) = nullptr;    // +0x04  (?) a new channel's own state made; 0 when that worked
	int (*Close)(AudioChannelTag * channel) = nullptr;   // +0x08  (?) and freed
};

struct AudioEventTag;
struct AudioDeviceTag;

// (?) A mixer channel: what an AudioEventTag or an AudioStream plays
// through (+0xB0 of the event, +0x14 of the stream), 0x1C0 bytes, one entry
// of its device's ring of channels. YRpp does not declare it; only the
// fields the converted functions touch are declared, named by behavior.
//
// The words at +0x90 .. +0x9C, +0xB4, +0xB8 and +0x168 hold addresses in the
// executable (level sets, two callbacks, the sound). They are integers of
// pointer size here because the tests of waves 7a and 9b store plain
// numbers in them (MERGE: typed pointers once those tests set real
// objects); LevelsAt and GetSound read them as what they are.
struct AudioChannelTag : AudioListNode // +0x00  the ring's node
{
	AudioChannelTag() = default;
	// Volume refers into the object itself.
	AudioChannelTag(AudioChannelTag const &) = delete;
	AudioChannelTag & operator=(AudioChannelTag const &) = delete;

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

	// (?) Starts the device on the sound that was set: 0x800F0000 for a
	// channel that plays or is paused (flag 1 or 4), 0x80070000 without a
	// sound; otherwise the channel's levels are brought up to date and
	// mixed (MixLevels) and the driver's Start entry is called between
	// Lock and Unlock. Its answer is this function's; 0 sets flag 1.
	// Named by behavior.
	int Start();

	// (?) Gives the channel `sound` to play (it arrives in EDX; null only
	// clears the word): the channel stands at the sound's first fragment,
	// or at its one block when it has no fragments. Named by behavior.
	//
	// Quirk kept: a sound with fragments has its own Data pointer cleared.
	void SetSound(AudioSoundTag * sound);

	// (?) Works out Mixed, the levels the device plays at: the channel's
	// own levels combined (AudioLevelsTag::Combine) with the level sets at
	// +0x90 .. +0x9C that are there, the device's, and the device's extra
	// set when there is one. The Changed flags of the channel's levels and
	// of the set at +0x90 are cleared. Named by behavior. A channel
	// without a device, which the executable reads through, stops after
	// its own four sets.
	void MixLevels();

	// (?) Marks the channel as taken by `group` (it arrives in EDX): the
	// device is stopped as in Halt, the completion callback called, the
	// sound forgotten, flag 8 set. Named by behavior.
	void Take(int group);

	// (?) A new channel of `device` (in ECX): 0x1C0 bytes from operator
	// new, zero-filled, in no ring, its state as Reset makes it (the mixed
	// levels started afresh too), the device's driver (+0x1D0) and format,
	// FormatChanged and +0x1A0 cleared; then the driver's Open entry is
	// asked for it. Null, with the driver's Close entry called and the
	// channel freed, when that fails. Named by behavior.
	static AudioChannelTag * Create(AudioDeviceTag * device);

	// (?) The driver's Close entry, then the channel freed. Named by
	// behavior.
	void Destroy();

	// (?) Gives a taken channel (flag 8) back: every flag, callback and
	// level is as on a new channel again (Reset). Nothing for a channel
	// without flag 8. Named by behavior.
	void Release();

	// (?) A new channel's state: the three handlers below, no callbacks,
	// no owner, group 1, no flags, the level set at +0x94 the mixer's
	// (Audio::ChannelLevels) and the other three none, the own levels
	// started afresh, no sound. Named by behavior.
	void Reset();

	// (?) The format the channel's sound comes in becomes `format` (it
	// arrives in EDX): FormatChanged and the answer are 1 when it differs
	// from Format (all eight words compared) and it is copied; 0 when it
	// is the same. Named by behavior.
	int SetFormat(AudioSampleData const * format);

	// (?) The three handlers a channel starts with (+0x15C, +0x160,
	// +0x164), each taking the channel in ECX and answering 0 unless
	// noted. Named by behavior; the mixer (not converted) calls them.
	//
	// PieceDone: the piece at Data is used up. A channel with a Fill
	// callback asks it; a non-zero answer (which is this function's
	// answer too) leaves the channel without data. Otherwise the next
	// fragment becomes the piece, or DataSize is cleared when there is
	// none.
	static int PieceDone(AudioChannelTag * channel);
	// SoundDone: the whole sound is used up. With repeats left (one less,
	// unless the count is -1) the channel stands at the sound's start
	// again as in SetSound; without, the sound is forgotten. The callback
	// at +0xB4 is called when there is one, then the driver's Again entry
	// when the channel still has a sound.
	static int SoundDone(AudioChannelTag * channel);
	// Finished: the sound is forgotten, flags 1 and 4 and the repeat
	// count cleared, the levels started afresh; the answer is that of the
	// callback at +0xB8 when there is one.
	static int Finished(AudioChannelTag * channel);

	// The level set a word at +0x90 .. +0x9C holds (null for 0).
	static AudioLevelsTag * LevelsAt(std::intptr_t word)
	{
		return reinterpret_cast<AudioLevelsTag *>(word);
	}

	// The sound the word at +0x168 holds.
	AudioSoundTag * GetSound() const
	{
		return reinterpret_cast<AudioSoundTag *>(unknown_168);
	}

	int Group = 0;                                          // +0x0C  (?) 1 on a free channel; a stream takes its channel with 0x1000
	AudioLevelsTag Levels;                                  // +0x10  (?) the channel's own levels
	VolumeStruct & Volume = Levels.Volume;                  // +0x10  (the stream fades it)
	std::intptr_t unknown_90 = 0;                           // +0x90  an AudioLevelsTag *
	std::intptr_t unknown_94 = 0;                           // +0x94  an AudioLevelsTag *
	std::intptr_t unknown_98 = 0;                           // +0x98  an AudioLevelsTag *
	std::intptr_t unknown_9C = 0;                           // +0x9C  an AudioLevelsTag *
	int Priority = 0;                                       // +0xA0  (?) FindChannel gives up the lowest
	unsigned Flags = 0;                                     // +0xA4  1: playing, 4: paused, 8: taken (Take), 0x10: held by an event
	int Repeats = 0;                                        // +0xA8  (?) how often the sound starts over, -1 for ever
	AudioDeviceTag * Device = nullptr;                      // +0xAC
	int (*Fill)(AudioChannelTag * channel) = nullptr;       // +0xB0  (?) asked for the next piece by PieceDone
	std::intptr_t unknown_B4 = 0;                           // +0xB4  a callback SoundDone calls
	std::intptr_t unknown_B8 = 0;                           // +0xB8  a callback Finished calls
	void (*Callback)(AudioChannelTag * channel) = nullptr;  // +0xBC  (?) called by Halt, channel in ECX
	AudioListNode * Event = nullptr;                        // +0xC0  (?) what plays through it: an AudioEventTag, or an AudioStream
	AudioDriverTag * Driver = nullptr;                      // +0xD4
	AudioLevelsTag Mixed;                                   // +0xD8  (?) what MixLevels worked out
	void * DriverData = nullptr;                            // +0x158 (?) the driver's own state (DirectSound: a DirectSoundChannelTag, audio/dsounddriver.h)
	int (*PieceDoneHandler)(AudioChannelTag * channel) = nullptr; // +0x15C
	int (*SoundDoneHandler)(AudioChannelTag * channel) = nullptr; // +0x160
	int (*FinishedHandler)(AudioChannelTag * channel) = nullptr;  // +0x164
	std::intptr_t unknown_168 = 0;                          // +0x168 an AudioSoundTag *: the sound it plays
	AudioSoundFragmentTag * Fragment = nullptr;             // +0x16C (?) the fragment Data is
	void * Data = nullptr;                                  // +0x170 (?) the piece being played
	int DataSize = 0;                                       // +0x174 (?) its size
	int DataLeft = 0;                                       // +0x178 (?) set with DataSize
	AudioSampleData Format;                                 // +0x17C (?) the format the sound comes in (SetFormat)
	int FormatChanged = 0;                                  // +0x19C (?) 1 when SetFormat changed Format
	int unknown_1A0 = 0;                                    // +0x1A0 (?) Create clears it
	long long ChunkTime = 0;                                // +0x1A8 (?) ticks of sound a stream hands over at a time
	long long AheadTime = 0;                                // +0x1B0 (?) a stream reads at least twice this many ticks ahead at its start
};

// (?) A loaded sample an event refers to (the pointers at +0x28 of the
// event). Only its use count and its sound are declared.
struct AudioSampleTag
{
	// One user more.
	void Use();

	// One user less; the count does not go below 0.
	void Release();

	// The sound to hand a channel (the address of Sound).
	AudioSoundTag * GetSound();

	int UseCount = 0;    // +0x0C (?)
	AudioSoundTag Sound; // +0x1C (?)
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

	// (?) The keyword readers of sound(md).ini's reader (0x7510D0, not
	// converted), each looking `name` up (without case) in a table of the
	// executable and answering whether it was found. Named by behavior.
	//
	// ParsePriority (name in ECX, `priority` in EDX): LOWEST 0, LOW 1,
	// NORMAL 2, HIGH 3, CRITICAL 4 (the table at 0x816018). `*priority`
	// (when given) is the value; an unknown name gives the table end's 2.
	static bool ParsePriority(char const * name, int * priority);
	// ParseControl (`control` in ECX, name in EDX): ALL 4, LOOP 1, RANDOM
	// 2, PREDELAY 8, INTERRUPT 0x10, ATTACK 0x20, DECAY 0x40, AMBIENT 0x80
	// (0x8160C0), or-ed into `*control` (when given; 0 for an unknown
	// name).
	static bool ParseControl(unsigned * control, char const * name);
	// ParseType (`type` in ECX, name in EDX): AMBIENT 0x1000, VIOLENT 1,
	// MOVEMENT 2, QUIET 4, LOUD 8, GLOBAL 0x10, SCREEN 0x20, LOCAL 0x40,
	// PLAYER 0x80, NORMAL 0, GUN_SHY 0x200, NOISE_SHY 0x100, UNSHROUD
	// 0x400, SHROUD 0x800 (0x816048), or-ed into `*type` (when given);
	// SCREEN and LOCAL first clear each other (both bits, 0x60), UNSHROUD
	// and SHROUD likewise (0xC00).
	static bool ParseType(unsigned * type, char const * name);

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

	// (?) The first half of Stop: the channel, when it still plays this
	// event, is halted (only for an event with flag 2), loses flag 0x10 and
	// forgets the event (its event, callbacks and the level sets at +0x90,
	// +0x98 and +0x9C cleared), and the event forgets the channel. Nothing
	// without a channel or when the channel plays another event. Named by
	// behavior.
	void ReleaseChannel();

	// (?) The second half: each sample in use is released (not checked for
	// null; the count is read again after each) and forgotten, then the
	// count is 0. Named by behavior.
	void ReleaseSamples();

	// (?) One more pause: the first one of a waiting event (state 2) turns
	// its due time into the time that was left.
	void Pause();

	// (?) One pause less (never below none): the last one of a waiting
	// event turns the time left back into a due time.
	void Resume();

	// (?) Pause and Resume for every event of `List`, while the sound
	// system is started. Named by behavior.
	static void PauseAll();
	static void ResumeAll();

	// (?) Ends every event of `List`, while the sound system is started:
	// each is stopped (Stop, in line), taken out of the list, loses its
	// stamp and gives its block back (to the pool, or to the heap for one
	// with flag 0x80); `Count` goes down with each. Named by behavior.
	static void DestroyAll();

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
	// (?) The device the events play on (0x87E29C; the sound system's
	// start 0x403ED0 sets it). Named by behavior.
	static AudioDeviceTag * EventDevice;

	// (?) A channel of the event device for a sound of `priority` (in
	// ECX; `flags` in EDX): the one AudioDeviceTag::FindChannel(1) picks.
	// Null without an event device or a channel, and when the channel
	// plays, is paused or held (flags 1, 4, 0x10) at a higher Priority.
	// Otherwise the channel is halted, gets the effects' level set at
	// +0x94 (Audio::EffectLevels) and the paused one at +0x9C
	// (SessionClass::PausedLevels), `priority`, and repeats for ever (-1)
	// when bit 1 of `flags` is set, never (0) otherwise. Named by
	// behavior.
	static AudioChannelTag * GetChannel(int priority, unsigned flags);

	// (?) Plays NextSound on the event's channel, when the channel still
	// plays this event: between Lock and Unlock the event gets flag 8, the
	// channel the sound, the middle level Frequency and the volume 0x4000
	// less VolumeCut percent of it (0x4000 for a cut of 0 or less); the
	// event's state 3, flag 2, NextSound null, and the channel is started
	// (AudioChannelTag::Start). When the start fails the event is back at
	// state 1 with its NextSound and without flag 2 (flag 8 stays): 0.
	// 1 when the channel started; 0 too when the channel plays another
	// event. The channel is not checked for null. Named by behavior.
	int PlayNextSound();

	unsigned Flags = 0;                    // +0x18   (?) 1: stopped, 2: its channel is halted on Stop, 0x20|0x40: ending, 0x80: its block came from the heap
	int State = 0;                         // +0x1C   (?) 2: waiting, 3: playing, Stop stores 4
	AudioEventClassTag * Type = nullptr;   // +0x24   (?) the sound it plays
	AudioSampleTag * Samples[32] = {};     // +0x28   (?) SampleCount of them are in use
	int SampleCount = 0;                   // +0xA8   (?)
	AudioChannelTag * Channel = nullptr;   // +0xB0   (?) what it plays through
	AudioLevelsTag Levels;                 // +0xB8   volume, +0xE0, panning (+0x108)
	unsigned Stamp = 0;                    // +0x138  (?) which use of this slot it is
	long long DueTime = 0;                 // +0x140  (?) when a waiting event starts; the time left while paused
	AudioSoundTag * NextSound = nullptr;   // +0x148  (?) the sound PlayNextSound plays
	int Frequency = 0;                     // +0x14C  (?) 100 plus the type's random FDelta: the channel's middle level
	int VolumeCut = 0;                     // +0x150  (?) a random part of the type's VShift, in percent
	int unknown_154 = 0;                   // +0x154
	int PauseCount = 0;                    // +0x158  (?)
	int unknown_1E0 = 0;                   // +0x1E0
	int unknown_268 = 0;                   // +0x268
	AudioController * Controller = nullptr; // +0x278 (?) the handle that holds it
};

// (?) The sound device the system's start (0x406B10) opens. Only the
// fields the converted functions touch are declared, named by behavior.
struct AudioDeviceTag
{
	// (?) A channel of `group` (-1 means 1; it arrives in EDX) to play
	// something new through: the first one that neither plays nor is
	// paused nor held (flags 1, 4, 0x10); else, of the ones that do not
	// play, the one with the lowest Priority, when that is no higher than
	// the lowest of the playing ones; else the playing one with the lowest
	// Priority (of several, a later one only when its mixed volume is
	// 0x666 or more below). Null when the group has no channel.
	AudioChannelTag * FindChannel(int group);

	// (?) FindChannel(1), and the channel found is taken for `group`
	// (AudioChannelTag::Take). Null when there is none.
	AudioChannelTag * TakeChannel(int group);

	// (?) Halts, pauses and resumes every channel of `group` (-1 for all;
	// it arrives in EDX); only playing channels (flag 1) are paused and
	// only paused ones (flag 4) resumed.
	void HaltChannels(int group);
	void PauseChannels(int group);
	void ResumeChannels(int group);

	// (?) The first channel of the device's ring (null for none) into
	// `*first` (in EDX): where the sound thread's walk over the channels
	// starts. Named by behavior.
	void FirstChannel(AudioListNode ** first);

	// (?) Calls the device's Mix routine with the device (a jump through
	// +0x10C). Named by behavior.
	void CallMix();

	int unknown_18 = 0;                    // +0x18  (?) 1 once DirectSoundDriver::Open made the DirectSound object
	// (?) The format the device mixes in (the primary buffer's: Rate,
	// channels and bytes a sample are read as 16-bit numbers there), which
	// the primary buffer is given back after a movie
	// (Audio::RestorePrimaryFormat) and which a new channel starts with.
	// Named by behavior.
	AudioSampleData Format;                // +0x44

	AudioLevelsTag Levels;                 // +0x68  (?) the device's own levels (the pointer at 0x87E73C points here once it is open)
	AudioLevelsTag * unknown_E8 = nullptr; // +0xE8  (?) one more level set for every channel
	int unknown_F4 = 0;                    // +0xF4  (?) 100 once DirectSoundDriver::StartDevice ran
	AudioListNode Channels;                // +0xF8  a ring head
	int unknown_104 = 0;                   // +0x104 (?) while set the sound thread only sleeps (5 ms a round)
	// (?) The timing of the sound thread's rounds (StartDevice: 0x21 ticks
	// a round, threshold 0x420, peak limit 0xC60).
	SessionIpb::ThreadTimingType Timing;   // +0x170
	int unknown_1D8 = 0;                   // +0x1D8 (?) StartDevice: 4
	int unknown_1DC = 0;                   // +0x1DC (?) StartDevice: 8
	int unknown_1E0 = 0;                   // +0x1E0 (?) StartDevice: 0
	// (?) The routine that mixes the device's channels (0x402F60, not
	// converted; the device's creation 0x402C70 puts it here).
	void (*Mix)(AudioDeviceTag * device) = nullptr; // +0x10C
	// (?) The channel driver every new channel gets (the DirectSound
	// one's table is at 0x816328).
	AudioDriverTag * ChannelDriver = nullptr;       // +0x1D0
};

// The sound system as a whole (YRpp's Audio.h has a class Audio of static
// functions).
namespace Audio {

// (?) The device (the pointer at 0x87E728): null until the start made
// one, and again after the shutdown (0x406D40). Named by behavior.
extern AudioDeviceTag * Device;

// (?) The ring of the mixer's drivers (the head at 0x87DD88, which the
// pointer at 0x815E98 points at; the mixer's start 0x402940, not
// converted, makes it a head). Named by behavior.
extern AudioListNode Drivers;

// (?) The first driver of the ring (null for none) into `*first` (in
// ECX): where a walk over the drivers starts (AudioListNode::Step, the
// copy at 0x402C20, goes on). Named by behavior.
void FirstDriver(AudioListNode ** first);

// (?) Whether there is a device. Named by behavior; the theme player and
// the main loop ask before they touch the music stream.
bool HasDevice();

// (?) The device itself. Named by behavior.
AudioDeviceTag * GetDevice();

// (?) The level set every new channel gets at +0x94 (the pointer at
// 0x87DE30; the mixer's start 0x402940 points it at its own set). Named
// by behavior.
extern AudioLevelsTag * ChannelLevels;

// (?) Two of the eight level sets the system's start (0x406B10) makes: the
// ones the announcer's stream gets at +0x94 (the pointer at 0x87E740, the
// set at 0x87E578) and at +0x9C (0x87E750, the set at 0x87E5F8). Null
// until the unconverted start points them at their sets. Named by
// behavior.
extern AudioLevelsTag * SpeechLevels;
extern AudioLevelsTag * SpeechLevels2;

// (?) Two more of them: the ones the music stream gets at +0x94 (the
// pointer at 0x87E744, the set at 0x87E4E0) and at +0x9C (0x87E754, the
// set at 0x87E6A0); ThemeClass::Init hands them over. Null until the
// unconverted start points them at their sets. Named by behavior.
extern AudioLevelsTag * MusicLevels;
extern AudioLevelsTag * MusicLevels2;

// (?) The last three of the eight: the device's own (0x87E73C; the start
// points it at the device's Levels once the device is open), the one the
// sound effects' channels get at +0x94 (0x87E748; 0x405B50) and one no
// converted code reads (0x87E74C). The eighth (0x87E758) is
// SessionClass::PausedLevels. Named by behavior.
extern AudioLevelsTag * DeviceLevels;
extern AudioLevelsTag * EffectLevels;
extern AudioLevelsTag * OtherLevels;

// (?) How many ticks pass between two services of the streams (the 64-bit
// number at 0x87E780; the stream service's start 0x407550 stores 1000).
// Named by behavior.
extern unsigned long long StreamInterval;

// (?) Pauses the sound effects: the device's channels of group 1, every
// event (AudioEventTag::PauseAll) and the tracked sounds
// (VocClass::PauseAllTracked); and resumes them, in the opposite order.
// Named by behavior.
void PauseEffects();
void ResumeEffects();

// (?) Stops the sound effects for good: the device's channels of group 1
// are halted (when there is a device) and every event is ended
// (AudioEventTag::DestroyAll). StopAll halts the streams as well
// (AudioStream::HaltAll). Named by behavior.
void StopEffects();
void StopAll();

// (?) Pauses the sound effects as PauseEffects does, though not while the
// chrono screen effect runs (ChronoScreenEffect::Active), then the
// announcer (VoxClass::Pause) and the taunt stream. Resume undoes it, the
// taunt stream first and the effects in every case. Named by behavior.
void Pause();
void Resume();

// (?) The DirectSound object (0x87E89C, Platform::DirectSound): null
// without sound. Named by behavior.
void * DirectSound();

// (?) The primary buffer stopped, set to PCM at `rate` samples a second,
// `bits` bits a sample and `channels` channels, and played again
// (looping); nothing without a primary buffer. A __fastcall (`rate` in
// ECX, `bits` in EDX). The calls' answers are not looked at. Named by
// behavior.
void SetPrimaryFormat(int rate, int bits, int channels);

// (?) The same with the device's own format (its Format's rate, channels
// and bytes a sample, each read as 16 bits); nothing without a primary
// buffer or a device. Named by behavior.
void RestorePrimaryFormat();

// (?) DirectSound's volume for `volume` (0 .. 0x100, full at 0x100; it
// arrives in ECX): hundredths of a decibel from the table at 0x816380,
// index volume x 100 / 256 (signed, toward zero; the product wraps in 32
// bits), held to 0 .. 100. Named by behavior.
int VolumeToDecibels(int volume);

// (?) The primary buffer stopped (nothing without one). Named by
// behavior.
void StopPrimary();

// (?) The primary buffer kept going: a lost buffer (DSBSTATUS_BUFFERLOST)
// is restored and one that does not play is played again, looping.
// Nothing without a primary buffer. Named by behavior.
void ServicePrimary();

// The 101 volumes VolumeToDecibels and DirectSoundDriver::SetChannelLevels
// read (0x816380): hundredths of a decibel for 0 .. 100 percent, from
// -10,000 to 0.
extern int const DecibelTable[101];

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

	// As Stop, but only for a sound that loops until it is ended (YRpp):
	// any other sound keeps playing and the handle keeps its event,
	// forgetting only the type (the quirk of EndLooping). A handle whose
	// event has changed hands forgets it as in Stop; a looping event that
	// is stopped already (flag 1) is only forgotten.
	void StopLooping();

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
