#pragma once

#include "platform/systemcall.h"
#include "audio/audiobuffer.h"
#include "audio/audioidxdata.h"
#include "audio/audiolist.h"
#include "audio/volumestruct.h"
#include "ui/sessionipb.h"

#include <cstdint>

struct AudioController;
class MixFileClass;

struct AudioChannelTag;

// (?) The table of device functions a mixer channel points at (+0xD4 of the
// channel). Each entry takes the channel in ECX. Only the entries the
// converted functions call are declared, named by behavior.
struct AudioDriverTag
{
	unsigned unknown_00 = 0;                               // +0x00  0 in DirectSound's table
	int (*Open)(AudioChannelTag * channel) = nullptr;    // +0x04  (?) a new channel's own state made; 0 when that worked
	int (*Close)(AudioChannelTag * channel) = nullptr;   // +0x08  (?) and freed
	int (*Start)(AudioChannelTag * channel) = nullptr;   // +0x0C  (?) 0 when the device took the channel
	void (*Stop)(AudioChannelTag * channel) = nullptr;   // +0x10  (?) called for a channel with flag 1 or 4
	void (*Pause)(AudioChannelTag * channel) = nullptr;  // +0x14  (?) called for a channel with flag 1
	void (*Resume)(AudioChannelTag * channel) = nullptr; // +0x18  (?) called for a channel with flag 4
	// (?) Whether the channel's device still plays it (DirectSound:
	// IsChannelPlaying 0x40A6A0). No converted code calls it.
	int (*IsPlaying)(AudioChannelTag * channel) = nullptr; // +0x1C
	// (?) The channel's mixed levels handed to the device (DirectSound:
	// SetChannelLevels 0x40A6D0); the device's mix routine calls it for a
	// playing channel whose levels changed.
	int (*SetLevels)(AudioChannelTag * channel) = nullptr; // +0x20
	void (*Again)(AudioChannelTag * channel) = nullptr;  // +0x24  (?) called when a channel's sound ended and starts over or goes on
	void (*Lock)(AudioChannelTag * channel) = nullptr;   // +0x28  (?) called before the channel is changed
	void (*Unlock)(AudioChannelTag * channel) = nullptr; // +0x2C  (?) and after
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

	// (?) Takes the channel out of its device's ring: one channel less
	// (ChannelCount), the device busy (unknown_104) while it goes. Quirk
	// kept: the channel is taken out once before the count and again inside
	// the busy count (the second time it is in no ring and nothing
	// happens). Named by behavior.
	void LeaveDevice();

	// (?) The channel done with for good: halted (as Halt: the device
	// stopped between Lock and Unlock when flag 1 or 4 is set, the
	// completion callback called, the sound word cleared), taken out of
	// its device (LeaveDevice), then the driver's Close entry and the
	// block freed (as Destroy). Named by behavior.
	void Free();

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
	void OPENYR_FASTCALL SetSound(AudioSoundTag * sound);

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
	void OPENYR_FASTCALL Take(int group);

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
	int OPENYR_FASTCALL SetFormat(AudioSampleData const * format);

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

	// (?) The words at +0x04 and +0x08 of the object in ECX cleared: on a
	// channel its ring node's Prev and Key. Nothing calls it (0x402850,
	// between SetFormat and AudioDeviceTag::AddChannel); its class is a
	// guess by those neighbours. Named by behavior.
	void ClearPrevAndKey();

	int Group = 0;                                          // +0x0C  (?) 1 on a free channel; a stream takes its channel with 0x1000
	AudioLevelsTag Levels;                                  // +0x10  (?) the channel's own levels
	std::intptr_t unknown_90 = 0;                           // +0x90  an AudioLevelsTag *
	std::intptr_t unknown_94 = 0;                           // +0x94  an AudioLevelsTag *
	std::intptr_t unknown_98 = 0;                           // +0x98  an AudioLevelsTag *
	std::intptr_t unknown_9C = 0;                           // +0x9C  an AudioLevelsTag *
	int Priority = 0;                                       // +0xA0  (?) FindChannel gives up the lowest
	// (?) Flags' taken bit (8): 8 when taken, else 0. Nothing calls it
	// (0x402430, between Finished and Take). Named by behavior.
	unsigned IsTaken() const;

	unsigned Flags = 0;                                     // +0xA4  1: playing, 4: paused, 8: taken (Take), 0x10: held by an event
	int Repeats = 0;                                        // +0xA8  (?) how often the sound starts over, -1 for ever
	AudioDeviceTag * Device = nullptr;                      // +0xAC
	int (*Fill)(AudioChannelTag * channel) = nullptr;       // +0xB0  (?) asked for the next piece by PieceDone
	std::intptr_t unknown_B4 = 0;                           // +0xB4  a callback SoundDone calls
	std::intptr_t unknown_B8 = 0;                           // +0xB8  a callback Finished calls
	void (*Callback)(AudioChannelTag * channel) = nullptr;  // +0xBC  (?) called by Halt, channel in ECX
	AudioListNode * Event = nullptr;                        // +0xC0  (?) what plays through it: an AudioEventTag, or an AudioStream
	int unknown_C4[4] = {};                                 // +0xC4  (?) nothing converted reads them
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

struct AudioSampleCacheTag;

// (?) A loaded sample an event refers to (the pointers at +0x28 of the
// event): a node of its cache's ring, 0x64 bytes from the cache's sample
// pool. Only the fields the converted functions touch are declared.
struct AudioSampleTag : AudioListNode // +0x00  the cache's ring (AudioSampleCacheTag::Samples)
{
	// One user more.
	void Use();

	// One user less; the count does not go below 0.
	void Release();

	// The sound to hand a channel (the address of Sound).
	AudioSoundTag * GetSound();

	// (?) UseCount and ID read. Nothing calls them (0x401FB0 after
	// Release, 0x402020 after Free). Named by behavior.
	int GetUseCount() const;
	int GetID() const;

	// (?) Gives the sample back to its cache: out of the cache's ring
	// (when it is in one), each fragment of its sound out of the chain,
	// its owner forgotten and the fragment back to the cache's fragment
	// pool; the sound forgotten (AudioSoundTag::Forget) and the sample's
	// block back to the cache's sample pool. Named by behavior.
	void Free();

	int UseCount = 0;    // +0x0C (?)
	int unknown_10 = 0;  // +0x10 (?) nothing converted reads it
	int ID = 0;          // +0x14 (?) the index's entry it was read from (Fetch)
	int Loaded = 0;      // +0x18 (?) 1 once all of it was read (Fetch)
	AudioSoundTag Sound; // +0x1C (?)
	AudioSampleCacheTag * Cache = nullptr; // +0x3C (?) the cache it came from
	AudioSampleData Info; // +0x40 (?) its format (the index's GetSampleInformation); Sound.Format points here
};

// (?) The cache the loaded samples live in, 0xE8 bytes: two pools, one of
// samples and one of the fragments their sounds are made of, and the ring
// of samples. Named by behavior; YRpp does not declare it. Its maker is
// not known (no converted code makes one).
struct AudioSampleCacheTag
{
	// (?) A new cache (zero-filled) for `owner` (in ECX, kept at +0x00):
	// fragments of `fragmentSize` bytes of sound each (kept at +0x18),
	// as many as `bytes` (in EDX) holds counting 0x1C bytes of header
	// each (signed, toward zero), and `samples` samples. Null, with what
	// was made freed (the samples in the new ring first, of which there
	// are none), when a pool cannot be had. Here a block of either pool
	// is large enough for the host's structure as well (the executable's
	// blocks are 0x1C + `fragmentSize` and 0x64 bytes). Named by behavior.
	static AudioSampleCacheTag * Create(void * owner, int bytes, int samples, int fragmentSize);

	// (?) The cache the sound system's start makes (0x87E298): owned by
	// the index (AudioIDXData::Instance), 0x100000 bytes of 0x2000-byte
	// fragments, 200 samples. Null until then and after its shutdown.
	static AudioSampleCacheTag * Instance;

	// (?) Gives every sample of the ring back as AudioSampleTag::Free does
	// (only one already in a ring is taken out, which every one of the
	// ring is), then destroys the two pools (when there are those) and
	// frees the cache. Named by behavior.
	void Destroy();

	// (?) The sample of the index's entry `id` (in EDX), read into the
	// cache when it is not there. A loaded sample of the ring (Loaded set)
	// is moved to the ring's front. Otherwise the owner (an AudioIDXData)
	// starts the entry (StartSample; null when it cannot); a sample block
	// is taken, or, when the pool has none, the ring's last sample nobody
	// uses (UseCount 0, walking back from the end) is freed first
	// (AudioSampleTag::Free, in line) and the pool asked once more (none:
	// the owner's current sample cleared, null). The new sample (its ID,
	// its cache, in no ring, no users, an empty sound whose format is
	// Info) gets the entry's bytes in fragments of FragmentSize (the last
	// one smaller), each from the fragment pool, freeing unused samples
	// from the end of the ring as long as the pool has none, and read
	// (ReadSample) into the fragment's bytes after its header. Then it
	// takes the entry's format, goes to the ring's front, is Loaded and
	// the owner's current sample is cleared. Quirk kept: when no fragment
	// can be had, or a read comes short, the new sample is freed and the
	// answer is null with the owner's current sample left as it is. Named
	// by behavior.
	AudioSampleTag * OPENYR_FASTCALL Fetch(int id);

	// (?) The loaded sample (Loaded set) of the index's entry `id` (in
	// EDX), the ring walked from the front; null when there is none.
	// Nothing calls it (0x401BB0, before Fetch, which has the walk in
	// line). Named by behavior.
	AudioSampleTag * OPENYR_FASTCALL Find(int id);

	// (?) Every sample of the ring marked not loaded (Loaded 0), so that
	// Fetch reads each again. Nothing calls it (0x401BE0). Named by
	// behavior.
	void ForgetLoaded();

	// (?) The ring's last sample nobody uses (UseCount 0, walking back
	// from the end) freed as AudioSampleTag::Free does (in line): 1; 0
	// when every sample is in use. Nothing calls it (0x401EF0, after
	// Fetch, which has the same steps in line). Named by behavior.
	int FreeLastUnused();

	void * Owner = nullptr;               // +0x00 (?) the sound system's start gives the index (AudioIDXData)
	AudioPoolTag * FragmentPool = nullptr; // +0x04
	AudioPoolTag * SamplePool = nullptr;  // +0x08
	AudioListNode Samples;                // +0x0C  a ring head
	int FragmentSize = 0;                 // +0x18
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
		ControlRandom = 0x2, // Control=random: the samples in a random order
		ControlAll = 0x4,    // Control=all: every sample a round
		ControlPredelay = 0x8,   // Control=predelay: a random delay before the sound
		ControlInterrupt = 0x10, // Control=interrupt: a new event goes before the started ones of a volume
		ControlAttack = 0x20, // Control=attack: the first sample is an intro
		ControlDecay = 0x40,  // Control=decay: the last sample is an outro
		ControlAmbient = 0x80, // Control=ambient: a delay of at least 0x21 ticks before the sound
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

	// (?) The description named `name` (in ECX; _stricmp with Name), the
	// ring walked from the front; null when there is none or the sound
	// system is not started. FindOrCreate without the making. Nothing
	// calls it (0x406360). Named by behavior.
	static AudioEventClassTag * Find(char const * name);

	// Adds the sample named `name` (leading '$' and '#' characters are
	// skipped) from the sound system's index: false, with nothing done,
	// when all 32 places are taken; otherwise true. A name the index does
	// not have marks the whole sound unusable (SamplesOK 0); without a
	// started system or an index nothing is added.
	bool OPENYR_FASTCALL AddSample(char const * name);

	// The setters the INI reader calls (0x406520 .. 0x406640), each a bare
	// store but for the notes.
	void OPENYR_FASTCALL SetAttack(int attack);
	void OPENYR_FASTCALL SetDecay(int decay);
	void OPENYR_FASTCALL SetPriority(int priority);
	// The volume takes `level` at once (VolumeStruct::Set, then Update).
	void SetVolume(int level);
	// Control takes `control`; Attack and Decay follow its bits: with the
	// bit a count of 0 becomes 1, without it the count becomes 0.
	void OPENYR_FASTCALL SetControl(unsigned control);
	void OPENYR_FASTCALL SetType(unsigned type);
	void OPENYR_FASTCALL SetLimit(int limit);
	void OPENYR_FASTCALL SetRange(int range);
	void SetMinVolume(float minVolume);
	void OPENYR_FASTCALL SetDelay(int minDelay, int maxDelay);
	void OPENYR_FASTCALL SetFDelta(int minFDelta, int maxFDelta);
	// Cut to 0 .. 100.
	void OPENYR_FASTCALL SetVShift(int vshift);
	void OPENYR_FASTCALL SetLoop(int loop);

	// Whether the sound repeats until it is ended: Control=loop and no
	// Loop= count.
	bool LoopsForever() const;

	// (?) The keyword readers of sound(md).ini's reader (VocClass::
	// ReadSoundList and ReadINI), each looking `name` up (without case) in a table of the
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

	// (?) The rings the events' service files the descriptions in (their
	// CullNode), 7 priorities of 10 volume buckets (0x87DE38, 0x78 bytes
	// a priority): ring priority x 10 + bucket. Named by behavior.
	static AudioListNode CullTable[70];

	// (?) The description to silence to make room for a sound of
	// `priority` (in ECX): the first entry of the rings of CullTable for
	// priorities 0 .. `priority` - 1, each row's 10 rings in order (null
	// for none). Rows past the table's 7 are read too (the memory after
	// it) for a priority above 7; FIX AudioFindCullBound in the body stops
	// at the table's end. Named by behavior.
	static AudioEventClassTag * FindCull(int priority);

	int SamplesOK = 0;        // +0x0C  0 once a sample was not found
	unsigned Control = 0;     // +0x10  the Control= keywords as SoundControl bits
	unsigned Type = 0;        // +0x14  the Type= keywords as SoundType bits
	VolumeStruct Volume;      // +0x18
	int Priority = 0;         // +0x40
	int PlayingCount = 0;     // +0x44  (?) the events in Playing (AudioEventTag::ServiceAll)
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
	// (?) What the events' service (AudioEventTag::ServiceAll) keeps per
	// description. Playing: a ring of this round's events of the
	// description that are not stopped, loudest first (their PlayingNode),
	// made afresh in the first round an event of it is seen in
	// (PlayingRound). The cull fields: the highest priority (the
	// description's plus the event's) and, at it, the loudest volume
	// bucket of the events that play, and CullNode filed under the two in
	// CullTable, made afresh in each pass (CullPass).
	AudioListNode Playing;    // +0x8C  a ring head
	unsigned PlayingRound = 0; // +0x98
	unsigned CullPass = 0;    // +0x9C
	int CullPriority = 0;     // +0xA0
	AudioListNode CullNode;                // +0xA4  a node of CullTable (the description is its address less the offset)
	unsigned CullLoudness = 0; // +0xB0  the volume's whole part / 0x666: 0 .. 10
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

	// (?) Every stopped event (flag 1) of the list taken out and given
	// back as DestroyAll gives events back (its Stamp 0, to the heap for
	// flag 0x80, else to the pool, one event less), the next one read
	// first; nothing while the sound system is not started. Create has
	// the same walk in line. Nothing calls it (0x4050C0, after ResumeAll).
	// Named by behavior.
	static void FreeStopped();

	// (?) The event's volume set at once: `volume` (in EDX) held to 0 ..
	// 0x4000 (unsigned: a negative one is 0x4000), scaled by the type's
	// volume as AdjustAudioEventVolume does, Set and Updated. Nothing
	// calls it (0x406190, before AdjustAudioEventVolume, which fades a
	// playing event instead). Named by behavior.
	void OPENYR_FASTCALL SetVolume(unsigned volume);

	// (?) The event's panning set at once (Set, no Update): `pan` (in EDX)
	// held to 0 .. 0x4000 the same way. Nothing calls it (0x406250).
	// Named by behavior.
	void OPENYR_FASTCALL SetPan(unsigned pan);

	// (?) The pace of all three levels: each moves its full range (0x4000)
	// in the 64-bit `duration` (its two halves on the stack;
	// VolumeStruct::SetRate). Nothing calls it (0x4062C0). Named by
	// behavior.
	void SetRates(unsigned duration, unsigned durationHigh);

	// (?) Whether the event's type loops until it is ended: Control=loop
	// (ControlLoop) with a Loop of 0. Nothing calls it (0x406320). Named
	// by behavior.
	bool LoopsUntilEnded() const;

	// (?) The name of the event's type: "no events" while the sound system
	// is not started (0x816204), "unknown" without a type (0x816210).
	// Nothing calls it (0x406340). Named by behavior.
	char const * GetName() const;

	// (?) Two lines for debugging handed to `print` (in ECX; called with
	// the text in ECX) when there is a sample cache: the events alive and
	// the most there were (Count, Peak), and the tracked static sounds and
	// their most (VocClass::TrackedCount, TrackedPeak). Nothing calls it
	// (0x406760). Named by behavior.
	static void DumpCounts(void (*print)(char const * text));

	// (?) The events' service; Audio::Service runs it. Nothing while the
	// sound system is not started or while it runs already (Servicing).
	// Named by behavior. A new round (ServiceRound one more), then:
	//
	// 1. Each event of `List`: its description's Playing ring is made
	//    afresh (no events) in the first round one of its events is seen
	//    in; the event's levels are updated (AudioLevelsTag::Update); an
	//    event that is not stopped (state 4) goes into its description's
	//    ring before the first one that is quieter by a tenth of the
	//    description's volume or more, or, within that much, the first
	//    one that has not started (state 0; with Control=interrupt the
	//    first one that has); with more than Limit (when there is one)
	//    the ring's last event leaves it and is stopped (Stop, in line).
	// 2. Each event is updated (Update).
	// 3. A new cull pass (CullPass one more, CullTable's rings empty); an
	//    event its channel no longer plays is stopped (in line), and each
	//    stopped event leaves `List` and is freed (Free, in line). Each
	//    other one adds its description's volume x 20 / 0x4000 to a sum
	//    unless it is paused, and files its description in CullTable
	//    under the event's priority (the description's plus the event's
	//    unknown_154) and volume bucket (the event's volume / 0x666) when
	//    the priority is above the description's CullPriority of this
	//    pass (or the first of the pass), or equal with a louder bucket.
	//    A ring past the table (a priority of 7 or more, or 6 at full
	//    volume) is the memory after the table (the head of `List`), and
	//    the node is linked into it; FIX AudioCullRingBound in the body
	//    leaves it unlinked.
	// 4. SharedLevels fades to 0x4000, or 0x190000 / the sum when the sum
	//    is above 100 (unsigned), and is updated.
	// 5. Each event waiting for its sound (state 1, not paused) loads its
	//    samples (LoadSamples) and starts a round (StartRound, the sound
	//    to play next); while it has none, the description FindCull gives
	//    for the event's priority leaves CullTable and every event of it
	//    is stopped and freed (Stop, Free), then the event loads and
	//    starts again (up to a description of which there was no event,
	//    or none). Then the round is started once more (quirk kept: the
	//    order is made again) and the sound played (PlayNextSound); with
	//    none, or when it does not play, the event is stopped (in line)
	//    and freed.
	static void ServiceAll();

	// (?) One step of the event, by its state (all states 4 while the
	// event system is not Enabled). Named by behavior.
	// 0 (new): a description without samples or with SamplesOK 0, or no
	//    channel (GetChannel for the event's priority, flags 0), stops the
	//    event (in line). Otherwise LoopRounds is 0, the channel's, the
	//    random Frequency (100 plus MinFDelta .. MaxFDelta) and VolumeCut
	//    (0 .. VShift) are set, the channel is held (SetFlag10), plays the
	//    event, gets the three callbacks (SoundDone, Finished, Halted) and
	//    the level sets (the event's, SharedLevels, the paused ones,
	//    +0x90, +0x98, +0x9C), and the event is at state 1. With
	//    Control=predelay or ambient a delay of MinDelay (0x21 for
	//    ambient) .. MaxDelay ticks of 0x21 or more makes it wait (state
	//    2, then 1): DueTime is the clock plus the delay, or the delay
	//    itself while paused (the time left).
	// 1: nothing (the service plays it).
	// 2 (waiting): ending (flag 0x40) goes to the end below; paused, or
	//    not due yet (the clock not past DueTime, 64-bit unsigned), it
	//    waits; then it takes NextState and that state's step at once.
	// 3 (playing): a sound that loops until it is ended and is not ending
	//    is stopped (in line) unless a handle (Controller, GetEvent in
	//    line) still holds it; then, when ending (flag 0x40): without a
	//    channel only the flag is cleared; otherwise, between Lock and
	//    Unlock of the channel, the flag is cleared, the channel halted,
	//    and with Control=decay and no decay sample played yet (flag
	//    0x10) the event goes back to state 1 with the round's next sound
	//    (NextRoundSound), played at once unless paused (stopped in line
	//    when that fails).
	// 4: stopped (in line) unless it is already.
	void Update();

	// (?) The samples the event plays, from the sample cache
	// (AudioSampleCacheTag::Instance, not checked). Each one asked for
	// (Fetch) is added when the cache gives it, one more user (Use).
	// With MinDelay below 0x21 the samples are loaded once (an event that
	// has some keeps them): a random attack sample (when the description
	// has some), then every sample between attack and decay ones
	// (Control=all), or a random one of them (Control=random), or the
	// first one; then a random decay sample (when it has some). Otherwise
	// the samples are released first and NextSample picks one, followed
	// by a random decay sample with Control=decay; when the sound is over
	// (none picked) the decay sample alone, once (flag 0x10). A sample
	// number outside the description's 32, or a 33rd sample, is read and
	// written past the arrays as the executable does; FIX
	// AudioEventSampleBound in the body adds nothing then. Named by
	// behavior.
	void LoadSamples();

	// (?) A new round of the loaded samples: the sound to play first, null
	// when there is none. Order is made of the samples between the
	// attack and decay ones (unknown_1E0 of them, from SampleCount; with
	// none the description's SamplesOK becomes 0); CurrentSample is the
	// attack sample's place 0 (or -1 without one). The first sound is the
	// attack sample's while the event has not started (flag 8), else
	// NextRoundSound's. With MinDelay of 0x21 or more the round is the
	// first sample alone. Null when nothing is loaded or the event is
	// ending (flag 0x20). Named by behavior.
	AudioSoundTag * StartRound();

	// (?) The round's next sound (for MinDelay below 0x21, or while the
	// event ends): one taken out of Order at random (Control=random) or the
	// next in order; when the round is used up, a new round for a sound
	// that loops (Control=loop, not ending, LoopRounds below Loop - 1 or
	// no Loop count; LoopRounds one more); else the last loaded sample once
	// for Control=decay (flag 0x10); else null. Named by behavior.
	AudioSoundTag * NextRoundSound();

	// (?) The event's three channel callbacks (Update hands them to the
	// channel; each takes the channel in ECX and answers 0). Named by
	// behavior.
	// SoundDone (+0xB4): the round's next sound (NextRoundSound) is the
	// channel's (SetSound) at once with MaxDelay below 0x21; otherwise the
	// channel's sound is cleared and, unless a predelay or ambient sound
	// has nothing more (no next sound, NextSample's list used up), a
	// random delay of MinDelay .. MaxDelay below 0x21 plays the next sound
	// at once, and 0x21 or more keeps it (NextSound) with the delay
	// (Delay).
	static int SoundDone(AudioChannelTag * channel);
	// Finished (+0xB8; 0x405A00): flag 2
	// cleared; a stopped event stays so. Otherwise the next state is 1
	// while there is more to play (a NextSound, NextSample's list not used
	// up, or a Delay) and 4 when not; with a Delay the event waits for it
	// first (state 2 with that next state, DueTime as in Update, the delay
	// zero-extended; Delay cleared).
	static int Finished(AudioChannelTag * channel);
	// Halted (+0xBC; 0x4059F0): the event is at state 4 (the executable
	// answers 0 in EAX, which the channel's Halt does not read).
	static void Halted(AudioChannelTag * channel);

	// Every event (the ring head at 0x87E180; the sound system's start
	// makes it a head).
	static AudioListNode List;
	// The pool the events come out of (0x87E2A8), made by the sound
	// system's start (Audio::StartSoundSystem): 300 blocks of 0x280 bytes.
	static AudioPoolTag * Pool;
	// (?) The level set every event's channel gets at +0x98 (0x87E1B8);
	// the sound system's start starts it afresh (AudioLevelsTag::Init).
	// Named by behavior.
	static AudioLevelsTag SharedLevels;
	static int Count;        // 0x87E28C  events alive
	static int Peak;         // 0x87E290  the most there ever were
	static unsigned NextStamp; // 0x81610C  starts at 1
	static int Enabled;      // 0x816108  (?) starts at 1
	static int Ready;        // 0x87E2A4  (?) set once device, index, mixer and pool exist
	static int Servicing;    // 0x87E2B4  (?) set while ServiceAll runs
	static unsigned ServiceRound; // 0x87E2AC  (?) ServiceAll's rounds
	static unsigned CullPass;     // 0x87E2B0  (?) ServiceAll's cull passes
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

	// (?) The number of the type's sample to play next, -1 when the sound
	// is over. Named by behavior. The numbers come out of SampleList; when
	// it is used up (unknown_268 equal to SampleCursor) a new round is
	// made, unless the sound is over: a sound without Control=loop after
	// its first round, a looping one with a Loop= count once that many
	// rounds were made. A round: one of the attack samples (0 .. Attack -
	// 1, picked by Randomizer::Global) unless the event has started (flag
	// 8); then with Control=all every sample between the attack and the
	// decay ones, else one: the first after the attack ones, or with
	// Control=random one picked between them on the first round
	// (LoopSample, kept for later rounds). Without Control=random the
	// numbers are given in order; with it, the attack sample first (while
	// the event has not started), then a random one of the rest, taken out
	// of the list.
	int NextSample();

	// (?) Gives a finished event's block back: out of `List`, no stamp,
	// the block back to the pool (to the heap for one with flag 0x80), one
	// event less (Count). The pool pointer is read without a null check;
	// no pool takes nothing back here. Named by behavior.
	void Free();

	// (?) Lets the event fade out: an event without flag 0x20 gets flags
	// 0x60, between Lock and Unlock of its channel when the channel still
	// plays it (AudioController::End's step, as a function). Named by
	// behavior.
	void End();

	// (?) A new event of the description named `name` (in ECX, compared
	// without case; the first of `List` with that name) at `volume` (in
	// EDX; 0x100 is full): null while the sound system is not started,
	// without such a description, or when Create gives none. The event's
	// volume is set at once (Set, then Update) to the description's own
	// volume (the integer part of its current level) times `volume` x
	// 0x4000 / 0x100 (a signed 64-bit quotient, toward zero, then held to
	// 0x4000 as an unsigned number: a negative `volume` is full), shifted
	// right by 14. Named by behavior.
	static AudioEventTag * CreateNamed(char const * name, int volume);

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

	AudioListNode PlayingNode;             // +0x0C (?) its place in its description's Playing ring (ServiceAll; the event is its address less the offset)
	unsigned Flags = 0;                    // +0x18   (?) 1: stopped, 2: its channel is halted on Stop, 8: started, 0x10: the decay sample was taken, 0x20|0x40: ending, 0x80: its block came from the heap
	int State = 0;                         // +0x1C   (?) 0: new, 1: to play, 2: waiting, 3: playing, 4: stopped
	int NextState = 0;                     // +0x20   (?) the state a wait (state 2) ends in
	AudioEventClassTag * Type = nullptr;   // +0x24   (?) the sound it plays
	AudioSampleTag * Samples[32] = {};     // +0x28   (?) SampleCount of them are in use
	int SampleCount = 0;                   // +0xA8   (?)
	int CurrentSample = 0;                 // +0xAC   (?) the place in Samples of the round's sound (StartRound)
	AudioChannelTag * Channel = nullptr;   // +0xB0   (?) what it plays through
	AudioLevelsTag Levels;                 // +0xB8   volume, +0xE0, panning (+0x108)
	unsigned Stamp = 0;                    // +0x138  (?) which use of this slot it is
	int Delay = 0;                         // +0x13C  (?) ticks to wait before the next sound (SoundDone, Finished)
	long long DueTime = 0;                 // +0x140  (?) when a waiting event starts; the time left while paused
	AudioSoundTag * NextSound = nullptr;   // +0x148  (?) the sound PlayNextSound plays
	int Frequency = 0;                     // +0x14C  (?) 100 plus the type's random FDelta: the channel's middle level
	int VolumeCut = 0;                     // +0x150  (?) a random part of the type's VShift, in percent
	int unknown_154 = 0;                   // +0x154
	// (?) PauseCount read. Nothing calls it (0x405490, after Resume).
	// Named by behavior.
	int GetPauseCount() const;

	// (?) Enabled cleared, set and read (0x406730, 0x406740, 0x406750,
	// after CreateNamed). Nothing calls them. Named by behavior.
	static void Disable();
	static void Enable();
	static int IsEnabled();

	int PauseCount = 0;                    // +0x158  (?)
	int unknown_15C = 0;                   // +0x15C  (?) nothing converted reads it
	int Order[32] = {};                    // +0x160  (?) the places in Samples a round has left (StartRound)
	int unknown_1E0 = 0;                   // +0x1E0  (?) how many of Order are left
	int LoopRounds = 0;                    // +0x1E4  (?) the rounds a looping sound made (NextRoundSound)
	int SampleList[32] = {};               // +0x1E8  (?) the sample numbers of a round (NextSample)
	int unknown_268 = 0;                   // +0x268  (?) how many of SampleList are in use
	int Rounds = 0;                        // +0x26C  (?) the rounds NextSample has made
	int SampleCursor = 0;                  // +0x270  (?) the next of SampleList in order
	int LoopSample = 0;                    // +0x274  (?) the sample a Control=random sound loops on
	AudioController * Controller = nullptr; // +0x278 (?) the handle that holds it
};

struct AudioDriverNodeTag;

// (?) A device driver of the mixer: the DirectSound one is the table at
// 0x816358 (its name, two words, the tag 'AUDm' at +0x10, then Open
// 0x409470, Close 0x409FF0, StartDevice 0x40A090, StopDevice 0x40A210
// and the channel driver 0x816328 at +0x24). Only the words the
// converted functions use are declared, named by behavior.
struct AudioDeviceDriverTag
{
	char const * Name = nullptr; // +0x00 (?) "Direct Sound Driver V2.0" (0x8166BC) for DirectSound's
	unsigned unknown_04 = 0;     // +0x04
	unsigned Flags = 0; // +0x08 (?) bit 1 (2): Audio::OpenDriver sets Audio::unknown_87DE28
	unsigned State = 0; // +0x0C (?) bit 0 while a node holds it open
	unsigned Tag = 0;            // +0x10 (?) 'AUDm' (the bytes "AUDm") for DirectSound's
	int (*Open)(AudioDriverNodeTag * node) = nullptr;       // +0x14 0 when it opened
	void (*Close)(AudioDriverNodeTag * node) = nullptr;     // +0x18
	// (?) The device started (in ECX): 0 when it was (DirectSound:
	// StartDevice 0x40A090). The device's creation (0x402C70) calls it.
	int (*StartDevice)(AudioDeviceTag * device) = nullptr;  // +0x1C
	void (*StopDevice)(AudioDeviceTag * device) = nullptr;  // +0x20
	// (?) The channel driver a device made on it gives its channels
	// (DirectSound's table at 0x816328).
	AudioDriverTag * ChannelDriver = nullptr;               // +0x24
};

// (?) An open device driver: the 0x60-byte node Audio::OpenDriver makes
// (zeroed) and puts in the ring Audio::Drivers; the devices made on it
// point at it (+0x18) and are listed here by their NodeIndex. Named by
// behavior.
struct AudioDriverNodeTag : AudioListNode // +0x00  its place in Audio::Drivers
{
	AudioDeviceDriverTag * Driver = nullptr; // +0x0C
	int DeviceCount = 0;                     // +0x10 (?) the devices made on it
	int unknown_14 = 0;                      // +0x14
	// (?) 1 once DirectSoundDriver::Open made the DirectSound object; the
	// device's creation (0x402C70) reads it as the number of device slots
	// the node has (a device index walks the nodes by it).
	int Opened = 0;                          // +0x18
	AudioDeviceTag * Devices[17] = {};       // +0x1C (?) by the device's NodeIndex
};

// (?) The sound device the system's start (0x406B10) opens. Only the
// fields the converted functions touch are declared, named by behavior.
struct AudioDeviceTag : AudioListNode // +0x00  its place in Audio::Devices
{
	// (?) The device closed and deleted (in ECX; made by operator new):
	// taken out of Audio::Devices with the mixer busy meanwhile
	// (MixerBusy, never below 0), every channel freed
	// (AudioChannelTag::Free, the next read first), the driver's
	// StopDevice called, its slot in the node cleared and the node's
	// count one less (never below 0). Named by behavior; the system's
	// shutdown (0x406D40) calls it.
	void Close();

	// (?) As Close without leaving Audio::Devices: the device's
	// creation (0x402C70) calls it when the device cannot be started.
	// Named by behavior.
	void Discard();

	// (?) A channel of `group` (-1 means 1; it arrives in EDX) to play
	// something new through: the first one that neither plays nor is
	// paused nor held (flags 1, 4, 0x10); else, of the ones that do not
	// play, the one with the lowest Priority, when that is no higher than
	// the lowest of the playing ones; else the playing one with the lowest
	// Priority (of several, a later one only when its mixed volume is
	// 0x666 or more below). Null when the group has no channel.
	AudioChannelTag * OPENYR_FASTCALL FindChannel(int group);

	// (?) FindChannel(1), and the channel found is taken for `group`
	// (AudioChannelTag::Take). Null when there is none.
	AudioChannelTag * OPENYR_FASTCALL TakeChannel(int group);

	// (?) Halts, pauses and resumes every channel of `group` (-1 for all;
	// it arrives in EDX); only playing channels (flag 1) are paused and
	// only paused ones (flag 4) resumed.
	void OPENYR_FASTCALL HaltChannels(int group);
	void OPENYR_FASTCALL PauseChannels(int group);
	void OPENYR_FASTCALL ResumeChannels(int group);

	// (?) Frees (AudioChannelTag::Free) every channel of `group` (-1 for
	// all; it arrives in EDX), the next one read before each is freed; 0.
	// Named by behavior.
	int OPENYR_FASTCALL FreeChannels(int group);

	// (?) The first channel of the device's ring (null for none) into
	// `*first` (in EDX): where the sound thread's walk over the channels
	// starts. Named by behavior.
	void OPENYR_FASTCALL FirstChannel(AudioListNode ** first);

	// (?) Calls the device's Mix routine with the device (a jump through
	// +0x10C). Named by behavior.
	void CallMix();

	// (?) Puts `channel` (in EDX) at the end of the device's ring: the
	// channel's Device is this device, one channel more (ChannelCount), the
	// device busy (unknown_104) while it goes in; the busy count does not
	// go below 0. Named by behavior.
	void OPENYR_FASTCALL AddChannel(AudioChannelTag * channel);

	// (?) A new channel (AudioChannelTag::Create) put in the ring as
	// AddChannel does, while the device has fewer than unknown_F4 (its
	// most); null when it has that many or Create gives none. Named by
	// behavior.
	AudioChannelTag * AddNewChannel();

	// (?) AddNewChannel up to `count` times (in EDX), stopping at the most
	// or at a channel Create does not give: how many were added. Quirk
	// kept: the count is only tested after a channel was added (a decrement
	// to 0), so a count of 0 or less adds channels until the device is
	// full. Named by behavior.
	int OPENYR_FASTCALL AddNewChannels(int count);

	// (?) The device at `index` (in ECX; -1 means 0) of the open drivers,
	// counted over the ring Audio::Drivers by each node's slots (Opened):
	// the node's device there when it has one (one more use), else a new
	// one (0x1E8 bytes, zeroed: here a value-initialized AudioDeviceTag)
	// made in that slot (the node one device more) with the node driver's
	// channel driver, an empty channel ring, its own levels started
	// afresh, Mix the mix routine (MixChannels), MixTiming expecting 0x21
	// ticks with a threshold and peak limit of 0xA5, Timing expecting
	// 0x21, both formats cleared and Format a copy of `format` (in EDX)
	// when one is given. The node driver's StartDevice must answer 0, or
	// the device is discarded (Discard) and the answer is null; a started
	// device notes `index` (CreatedIndex), joins Audio::Devices (the mixer
	// busy meanwhile, never below 0) and is answered with one use. Null
	// when the walk runs out of nodes. Named by behavior; the sound
	// system's start (0x406B10) makes its device with it.
	static AudioDeviceTag * Create(int index, AudioSampleData const * format);

	// (?) The device's mix routine (0x402F60, a label the ledger does not
	// list: written from the disassembly, without a marker; the device's
	// creation puts it into Mix and CallMix jumps to it): 0x80120000 while
	// the device is busy (unknown_104). Otherwise, when at least
	// MixTiming.Expected ticks of the sound clock (Game::AudioGetTime)
	// have passed since MixTiming.Last, a round is counted on MixTiming
	// (ThreadTimingType::Update in line), the device's levels (and the
	// extra set at unknown_E8) are updated, and every playing channel
	// (flag 1) with a sound has its own levels updated and, when the
	// device's levels changed (the extra set's, else its own) or any of
	// the channel's own, +0x94, +0x98, +0x9C or +0x90 sets did, mixed
	// again (MixLevels) and handed to its driver (SetLevels); then the
	// changed marks of the extra set and the device's set are cleared.
	// 0 in both those cases. Named by behavior.
	static int MixChannels(AudioDeviceTag * device);

	// (?) One use less (UseCount, never below 0); at none left the device
	// is closed as Close does (in line). Nothing calls it (0x403310,
	// before Close). Named by behavior.
	void Release();

	// (?) A dump of the device for debugging, each line handed to `print`
	// (in EDX; a fastcall taking the text in ECX): a title, the driver's
	// name with CreatedIndex, "mixer:" with the sound thread's Timing and
	// "level:" with MixTiming (ThreadTimingType::Describe), the frames,
	// oversampling and lag words (unknown_1D8, unknown_1DC, unknown_1E0),
	// a header (with a NAME column when `names` is set), then one line
	// for each channel of the ring: its number, its type (USER for a
	// Group of 0x1000 or more, STD for 1, ??? else), its state (PLAYING
	// for flag 1, PAUSED for flag 4, FREE), its format (the rate in
	// thousands, the bits (4 for ADPCM), M or S, '*' when FormatChanged,
	// '+' when unknown_1A0 is set), Priority, the mixed volume in percent
	// and an empty name; a closing line. Nothing calls it (0x403A80).
	// Named by behavior.
	void Dump(void (*print)(char const * text), int names);

	// (?) +0x0C: bit 1 (2) makes Audio::MixDevices pass the device over.
	// Nothing converted sets it.
	unsigned unknown_0C = 0;               // +0x0C
	int UseCount = 0;                      // +0x10  (?) one more each time Create answers the device
	AudioDriverNodeTag * Node = nullptr;   // +0x18  (?) the open driver it was made on
	int NodeIndex = 0;                     // +0x1C  (?) its slot in the node's Devices
	// (?) The format the device mixes in (the primary buffer's: Rate,
	// channels and bytes a sample are read as 16-bit numbers there), which
	// the primary buffer is given back after a movie
	// (Audio::RestorePrimaryFormat) and which a new channel starts with.
	// Named by behavior.
	AudioSampleData unknown_24;            // +0x24  (?) cleared by Create, read by nothing converted
	AudioSampleData Format;                // +0x44

	AudioLevelsTag Levels;                 // +0x68  (?) the device's own levels (the pointer at 0x87E73C points here once it is open)
	AudioLevelsTag * unknown_E8 = nullptr; // +0xE8  (?) one more level set for every channel
	int CreatedIndex = 0;                  // +0xEC  (?) the index Create was asked for (-1 made 0)
	// (?) Format set to a copy of `format` (it arrives in EDX; eight
	// words, rep movsd). Nothing calls it (0x4031B0, after MixChannels).
	// Named by behavior.
	void OPENYR_FASTCALL SetFormat(AudioSampleData const * format);
	// (?) unknown_F4 and ChannelCount read. Nothing calls them (0x403490,
	// 0x4034A0, before AddNewChannel). Named by behavior.
	int GetMostChannels() const;
	int GetChannelCount() const;

	int ChannelCount = 0;                  // +0xF0  (?) the channels in the ring (AddChannel, LeaveDevice)
	int unknown_F4 = 0;                    // +0xF4  (?) the most channels (AddNewChannel); 100 once DirectSoundDriver::StartDevice ran
	AudioListNode Channels;                // +0xF8  a ring head
	int unknown_104 = 0;                   // +0x104 (?) busy: counted up while the ring changes; while set the sound thread only sleeps (5 ms a round)
	// (?) The routine that mixes the device's channels (MixChannels,
	// 0x402F60; the device's creation 0x402C70 puts it here).
	int (*Mix)(AudioDeviceTag * device) = nullptr; // +0x10C
	// (?) The timing of the mix routine's rounds (Create: 0x21 ticks a
	// round, threshold and peak limit 0xA5; MixChannels skips a call that
	// comes before Expected ticks have passed).
	SessionIpb::ThreadTimingType MixTiming; // +0x110
	// (?) The timing of the sound thread's rounds (StartDevice: 0x21 ticks
	// a round, threshold 0x420, peak limit 0xC60).
	SessionIpb::ThreadTimingType Timing;   // +0x170
	// (?) The channel driver every new channel gets (the DirectSound
	// one's table is at 0x816328).
	AudioDriverTag * ChannelDriver = nullptr;       // +0x1D0
	int unknown_1D8 = 0;                   // +0x1D8 (?) StartDevice: 4
	int unknown_1DC = 0;                   // +0x1DC (?) StartDevice: 8
	int unknown_1E0 = 0;                   // +0x1E0 (?) StartDevice: 0
};

// The sound system as a whole (YRpp's Audio.h has a class Audio of static
// functions).
namespace Audio {

// (?) The device (the pointer at 0x87E728): null until the start made
// one, and again after the shutdown (0x406D40). Named by behavior.
extern AudioDeviceTag * Device;

// (?) The device opened as the sound system's start opens it: the start
// driver opened (OpenDriver(StartDriver), the node not kept), Device made
// (AudioDeviceTag::Create(-1, ...)) in 22,050 Hz 16-bit stereo PCM and
// given 16 channels (AddNewChannels): 1 when all 16 were added; 0
// otherwise (Device is kept either way). Nothing calls it (0x406DE0,
// after ShutDown). Named by behavior.
int OpenDevice();

// (?) Device closed (AudioDeviceTag::Close) and forgotten when there is
// one. Nothing calls it (0x406E60). Named by behavior.
void CloseDevice();

// (?) The ring of the mixer's drivers (the head at 0x87DD88, which the
// pointer at 0x815E98 points at; the mixer's start 0x402940, not
// converted, makes it a head). Named by behavior.
extern AudioListNode Drivers;

// (?) The rest of the mixer's block that starts with Drivers (0x87DD88):
// the ring of open devices (0x87DD94, +0xC), the mixer's busy count
// (0x87DDA0, +0x18; counted up while a ring changes) and its own level
// set (0x87DDA8, +0x20, which ChannelLevels points at once the mixer
// started); then whether the mixer is started (0x87DE2C). Named by
// behavior.
extern AudioListNode Devices;
extern int MixerBusy;
extern AudioLevelsTag MixerLevels;
extern int MixerStarted;

// (?) Starts the mixer: the two rings made empty heads, no busy count,
// ChannelLevels pointed at MixerLevels and those started afresh
// (AudioLevelsTag::Init), MixerStarted 1. 0. Named by behavior.
int StartMixer();

// (?) While the mixer is started and not busy (MixerBusy 0), every open
// device without bit 1 (2) of its unknown_0C mixed (its Mix routine).
// Nothing calls it (0x402900, before StartMixer). Named by behavior.
void MixDevices();

// (?) Every open driver closed (CloseDriver in line, the next one read
// first), as StopMixer ends. Nothing calls it (0x402BB0, after
// CloseDriver). Named by behavior.
void CloseDrivers();

// (?) The device slots of the open drivers: their Opened words summed.
// Nothing calls it (0x402C40, after FirstDriver). Named by behavior.
int CountDeviceSlots();

// (?) The first open device (null for none) into `*first` (in ECX): a
// walk over the devices starts there. Nothing calls it (0x4031D0, as
// FirstDriver). Named by behavior.
void FirstDevice(AudioListNode ** first);

// (?) Every open device closed (AudioDeviceTag::Close in line, the next
// one read first) with the mixer busy meanwhile (never below 0), as
// StopMixer begins. Nothing calls it (0x403210). Named by behavior.
void CloseDevices();

// (?) Stops a started mixer (MixerStarted; nothing otherwise): with the
// mixer busy, every device of Audio::Devices goes as
// AudioDeviceTag::Close has it (in line, the next read first); then
// every driver node goes as CloseDriver has it (in line); MixerStarted
// 0. Named by behavior.
void StopMixer();

// (?) Opens `driver` (in ECX): a new node (0x60 bytes, zeroed, a node of
// no ring) on it, the driver's Open called with the node; when it opens
// (0), the driver's State gets bit 0, the node goes at the end of
// Audio::Drivers, a driver with Flags bit 2 sets unknown_87DE28, and the
// node is the answer. Otherwise the driver's Close is called with the
// node, State loses bit 0, the node is freed and the answer is null.
// Named by behavior.
AudioDriverNodeTag * OpenDriver(AudioDeviceDriverTag * driver);

// (?) Closes `node` (in ECX): out of Audio::Drivers, the driver's Close
// called with it, the driver's State without bit 0, the node freed,
// unknown_87DE28 0. Named by behavior.
void CloseDriver(AudioDriverNodeTag * node);

// (?) 1 once a driver with Flags bit 2 opened (OpenDriver); 0 again when
// a node is closed. Nothing in the executable reads it.
extern int unknown_87DE28;

// (?) The sound system's clock without a performance counter (0x4093F0):
// timeGetTime's milliseconds as the low word of a 64-bit time whose high
// word (ClockHigh) counts the times the 32-bit clock went round, seen as a
// reading below the last one (ClockLow). The reads are repeated while
// ClockReads (one more each call) changes underneath, which only another
// thread can do. Named by behavior.
unsigned long long MillisecondClock();
extern unsigned ClockLow;   // 0x816320  the last reading (starts 0)
extern unsigned ClockHigh;  // 0x816324  starts 1: the clock starts at 2^32
extern unsigned ClockReads; // 0x87E84C

// (?) Installs the sound system's clock (Game::AudioGetTimeCallback):
// with a performance counter (QueryPerformanceFrequency answers) its
// counts a millisecond (the frequency over 1000, signed 64-bit, toward
// zero) go to ClockCountsPerMs and the clock is PerformanceClock;
// otherwise it is MillisecondClock. Named by behavior.
void StartClock();
extern long long ClockCountsPerMs; // 0x87E828

// (?) The clock with a performance counter (0x4093C0, a label the ledger
// does not list as a function; converted with StartClock): the counter
// over ClockCountsPerMs (signed 64-bit, toward zero). Named by behavior.
unsigned long long PerformanceClock();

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
// until the start (Audio::Start) points them at their sets. Named by
// behavior.
extern AudioLevelsTag * SpeechLevels;
extern AudioLevelsTag * SpeechLevels2;

// (?) Two more of them: the ones the music stream gets at +0x94 (the
// pointer at 0x87E744, the set at 0x87E4E0) and at +0x9C (0x87E754, the
// set at 0x87E6A0); ThemeClass::Init hands them over. Null until the
// start (Audio::Start) points them at their sets. Named by behavior.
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

// (?) The sound system's start (0x406B10, `enable` in ECX; Game::Init's
// caller 0x52BA60 passes SoundAllowed): the sound clock installed
// (StartClock); the eight level sets started afresh (AudioLevelsTag::Init)
// and their pointers pointed at them (DeviceLevels, MusicLevels,
// SpeechLevels, EffectLevels, OtherLevels, MusicLevels2, SpeechLevels2,
// SessionClass::PausedLevels). With `enable`: the mixer started, the
// driver StartDriver points at opened (OpenDriver; its node not kept), the
// device made (AudioDeviceTag::Create(-1) with the format 22,050 samples a
// second, two channels, two bytes a sample, PCM, its Data word 4) and given
// 16 channels; with all 16, DeviceLevels points at the device's own levels,
// the audio archive opened (AUDIOMD.MIX when that file exists, else
// AUDIO.MIX, with MixFileClass::ArchiveKey; null when the allocation
// fails) and the sound index made (AudioIDXData::Create("audio", null)).
// Without a device, with fewer channels or without an index `enable`
// becomes 0 (the device is kept). In every case the stream service is
// started, then the sound events (StartSoundSystem with the device and
// the index; its failure makes `enable` 0), the announcer (VoxClass::Init)
// and the taunt stream; SoundStarted becomes `enable`. Answers 1. Named
// by behavior.
int Start(int enable);

// (?) Whether the game may have sound (0x840A70): 1, cleared by the
// command line's -NOAUDIO (0x52F620). Named by behavior.
extern int SoundAllowed;

// (?) What the start made of its `enable` (0x87E72C); nothing in the
// executable reads it. Named by behavior.
extern int SoundStarted;

// (?) The device driver the start opens (the pointer at 0x816514):
// DirectSound's (DirectSoundDriver::DeviceDriver). Named by behavior.
extern AudioDeviceDriverTag * StartDriver;

// (?) The eight level sets the start makes (0x87E2C0 .. 0x87E6A0), named
// after the pointers it points at them. Named by behavior.
extern AudioLevelsTag DeviceLevelSet;  // 0x87E2C0
extern AudioLevelsTag OtherLevelSet;   // 0x87E340
extern AudioLevelsTag PausedLevelSet;  // 0x87E3C0
extern AudioLevelsTag EffectLevelSet;  // 0x87E450
extern AudioLevelsTag MusicLevelSet;   // 0x87E4E0
extern AudioLevelsTag SpeechLevelSet;  // 0x87E578
extern AudioLevelsTag SpeechLevelSet2; // 0x87E5F8
extern AudioLevelsTag MusicLevelSet2;  // 0x87E6A0

// (?) Starts the sound events (device in ECX, index in EDX): the event
// and event-type rings made empty heads, AudioIDXData::Instance `index`,
// AudioEventTag::EventDevice `device`, AudioEventTag::SharedLevels
// started afresh, no events counted (Count, Peak), the system started
// (AudioController::SystemStarted) and switched on (AudioEventTag::
// Enabled). With an index the sample cache (AudioSampleCacheTag::Instance)
// and the event pool (300 blocks of 0x280 bytes; here no smaller than an
// AudioEventTag) are made. 1, and AudioEventTag::Ready set, when cache,
// index, device and pool are all there; else 0. Named by behavior.
int StartSoundSystem(AudioDeviceTag * device, AudioIDXData * index);

// (?) Its shutdown: while the system is started every event ends as
// AudioEventTag::DestroyAll ends it (in line); a second pass, for the
// stopped events still in the ring, finds it empty. Then every event type
// leaves its ring and is freed, the sample cache is destroyed and the
// event pool too (each pointer cleared), and the system is neither ready
// nor started. Named by behavior.
void StopSoundSystem();

// (?) How many ticks pass between two services of the streams (the 64-bit
// number at 0x87E780; the stream service's start 0x407550 stores 1000):
// the Interval of AudioStream::ServiceState. Named by behavior.
extern unsigned long long & StreamInterval;

// (?) The sound index the system's start made for the bag (the pointer
// at 0x87E724, AudioIDXData::Create; AudioIDXData::Instance points at it
// too once the events are started), and the archives it and the theme
// code opened: AUDIOMD.MIX or AUDIO.MIX (0x87E734) and THEMEMD.MIX or
// THEME.MIX (0x87E738). Null when not made. Named by behavior.
extern AudioIDXData * SoundIndex;
extern MixFileClass * AudioMix;
extern MixFileClass * ThemeMix;

// (?) The sound system's shutdown: the device's channels of group 1
// halted (when there is a device), every event ended
// (AudioEventTag::DestroyAll), the streams halted (AudioStream::HaltAll),
// the announcer and the taunt stream shut down (VoxClass::Shutdown,
// ShutdownTauntStream), the events stopped (StopSoundSystem), the stream
// service stopped (AudioStream::StopService); then the sound index, the
// audio archive and the theme archive are deleted, the device closed
// (AudioDeviceTag::Close), each pointer cleared, and the mixer stopped
// (StopMixer, a tail jump). Named by behavior; Game::FreeGameData
// (0x6BE1C0) calls it.
void ShutDown();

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

// (?) The primary sound buffer (0x87E8A0, Platform::PrimaryBuffer): null
// without sound. Nothing calls it (0x40A7B0, after DirectSound). Named by
// behavior.
void * PrimaryBuffer();

// (?) The sound system's service, which the game's idle work runs first
// (Game::CallBack): nothing while it runs already (ServiceBusy) or
// without a device; otherwise, busy meanwhile, it reads the sound clock
// (Game::AudioGetTime) and, when more than 33 ticks have passed since
// LastService (the 64-bit difference: any high word, or a low word above
// 0x21), services the events (AudioEventTag::ServiceAll), the tracked
// sounds (VocClass::UpdateTracked), the announcer (VoxClass::PlayNext),
// the music (ThemeClass::AI) and the active mouse (0x7B84D0), and
// LastService becomes the reading. Named by behavior.
void Service();
extern int ServiceBusy;                // 0x87E75C
extern unsigned long long LastService; // 0x87E760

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

// (?) How many holds the primary buffer is under (0x87E730). Named by
// behavior.
extern int PrimaryHolds;

// (?) The primary buffer held: the first hold stops it (StopPrimary).
// Named by behavior.
void HoldPrimary();

// (?) A hold let go: the last one keeps the primary buffer going again
// (ServicePrimary); nothing without a hold. Named by behavior.
void ReleasePrimary();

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
	void OPENYR_FASTCALL SetEvent(AudioEventTag * event, AudioEventClassTag * eventType);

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
