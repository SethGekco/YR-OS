#pragma once

// The sound system's DirectSound driver (wave 16v, 0x409470 .. 0x40ACD0):
// the functions of the two driver tables the sound system's start puts
// on the device and its channels (the device's at 0x816368: the tag
// 'AUDm', Open 0x409470, Close 0x409FF0, StartDevice 0x40A090, StopDevice
// 0x40A210, then the channels' table 0x816328: OpenChannel, CloseChannel,
// Start 0x40A340, StopChannel, PauseChannel, ResumeChannel,
// IsChannelPlaying, SetChannelLevels, Again, Lock, Unlock), and two pieces
// of the decoding the sound thread does. Named by behavior (the
// executable names none of it; YRpp has none of it). DirectSound itself
// is the platform shim (platform/dsound.h): without a handler there is no
// DirectSound object, so Open fails and no channel ever gets a buffer.
//
// Not converted: the tables themselves (their user, the sound system's
// start 0x403ED0, is not converted), the channel's Start (0x40A340, which
// makes the secondary buffer and prefills it through 0x409880), the
// decoder set-up 0x409C40 and the ADPCM block decoders it points at, and
// the sound thread (0x4095B0, a pending seam here: Open hands it to
// Platform::Thread_Create).

#include "audio/audioidxdata.h"

struct AudioChannelTag;
struct AudioDeviceTag;

namespace Platform {
class IDirectSoundBuffer;
}

// (?) A channel's DirectSound state (0xE0 bytes, operator new, zeroed;
// +0x158 of the channel, AudioChannelTag::DriverData). Only the fields the
// converted functions touch are declared.
struct DirectSoundChannelTag
{
	AudioChannelTag * Channel = nullptr;            // +0x00  the channel it belongs to
	Platform::IDirectSoundBuffer * Buffer = nullptr; // +0x64  the secondary buffer (made by Start)
	void * DecodeBuffer = nullptr;                  // +0x7C  (?) malloc'd by the decoder set-up
	int DecodeCapacity = 0;                         // +0x88  (?) its size
	void * BlockBuffer = nullptr;                   // +0x90  (?) malloc'd by the decoder set-up
	int BlockCapacity = 0;                          // +0x9C  (?) its size
	int unknown_A8 = 0;                             // +0xA8
	int unknown_B0 = 0;                             // +0xB0  (?) the ADPCM decoder the set-up picks
};

// (?) One IMA ADPCM channel's state (AdpcmStep).
struct AdpcmStateTag
{
	int Predictor = 0; // +0x00  the last sample, -0x8000 .. 0x7FFF
	int Index = 0;     // +0x04  the step index, 0 .. 88
};

namespace DirectSoundDriver {

// What the driver answers when it cannot do something (0x80040000).
constexpr int Failed = static_cast<int>(0x80040000u);

// (?) The sound thread's parameter (0x87E850 .. 0x87E86B). Named by
// behavior; only Open, Close and the thread (not converted) use it.
struct ThreadBlockTag
{
	int StopRequest = 0; // +0x00  Close sets it
	int Unknown04 = 0;   // +0x04
	int Stopped = 0;     // +0x08  the thread sets it as it ends (Close waits for it)
	int Unknown0C = 0;   // +0x0C
	int Interval = 0;    // +0x10  Open: 0x21
	int Unknown14 = 0;   // +0x14
	int Unknown18 = 0;   // +0x18
};

extern ThreadBlockTag ThreadBlock; // 0x87E850
extern void * ThreadHandle;        // 0x87E86C  the sound thread
extern AudioDeviceTag * MixDevice; // 0x87E870  (?) the device the thread mixes for (StartDevice; StopDevice clears it)
extern unsigned ThreadId;          // 0x87E874
extern int ThreadUsers;            // 0x87E878  (?) how many devices opened the thread
extern int ThreadRunning;          // 0x87E898  (?) 1 while the thread exists

// (?) Opens DirectSound for `device` (in ECX): the DirectSound object
// (Platform::DirectSound_Create; Failed when there is none), the priority
// level for the game's window (its answer not looked at), the device's
// +0x18 set to 1, and the sound thread: started (stack 0x1000, priority 15)
// the first time, with its block cleared and an interval of 0x21; one more
// user otherwise. Failed when the thread cannot be made. 0 otherwise; a
// priority that cannot be set is logged (dropped).
//
// InitializeCriticalSection of 0x87E880 at the start is left out (the
// host's sound has no thread of its own; Lock and Unlock below leave the
// section out too).
int Open(AudioDeviceTag * device);

// (?) The DirectSound object released and forgotten; with the thread
// running one user less (never below 0), and with none left the thread is
// asked to stop, waited for (it sets Stopped; then up to 5 s for its
// handle) and its handle closed. DeleteCriticalSection is left out (see
// Open). The device in ECX is not used.
void Close();

// (?) Starts `device` (in ECX): +0xF4 becomes 100, the sound thread's
// timing 0x21 ticks a round (threshold 0x420, peak limit 0xC60), the
// device becomes MixDevice and the primary buffer is made
// (DSBCAPS_PRIMARYBUFFER; Failed and no primary buffer when that fails),
// given the device's format (16-bit channels and bytes a sample; a
// failure is logged, dropped), the capabilities asked for (not looked at)
// and played, looping; +0x1D8 = 4, +0x1DC = 8, +0x1E0 = 0. 0.
int StartDevice(AudioDeviceTag * device);

// (?) MixDevice forgotten (inside the section, left out); the primary
// buffer stopped, released and forgotten when there is one.
void StopDevice();

// (?) A channel's own state made (DirectSoundChannelTag, zeroed, its
// Channel the channel), the channel's ChunkTime 0x108 and AheadTime 0x420,
// and its format the device's (AudioChannelTag::SetFormat). 0.
int OpenChannel(AudioChannelTag * channel);

// (?) The channel's state freed: the two decode buffers (free) and the
// secondary buffer (Release) first, each forgotten. Nothing without one.
// 0.
int CloseChannel(AudioChannelTag * channel);

// (?) A playing or paused channel (flag 1 or 4): its buffer stopped and
// its FinishedHandler called (with the channel) when there are those. 0.
int StopChannel(AudioChannelTag * channel);

// (?) The channel's buffer stopped when it has one. 0.
int PauseChannel(AudioChannelTag * channel);

// (?) The channel's buffer played again, looping: 0 when that worked,
// Failed without a buffer or when it did not.
int ResumeChannel(AudioChannelTag * channel);

// (?) DSBSTATUS_PLAYING of the channel's buffer: 0 without a buffer or
// when GetStatus fails.
int IsChannelPlaying(AudioChannelTag * channel);

// (?) The channel's buffer given the mixed levels (Mixed): the volume
// (0 .. 0x4000) as Audio::DecibelTable[volume x 100 >> 14], the panning
// (0 .. 0x4000, centre 0x2000) as p = (pan x 200 >> 14) - 100, left of
// the centre the table's entry 100 + p, right of it the negated entry
// 100 - p, and the frequency the format's rate scaled by the middle level
// (AudioLevelsTag::ScaleByMiddle). The calls' answers are not looked at.
// 0. The buffer is not checked for null.
int SetChannelLevels(AudioChannelTag * channel);

// (?) The table's entry for a sound that starts over: not supported,
// Failed.
int Again(AudioChannelTag * channel);

// (?) The table's Lock and Unlock entries: EnterCriticalSection and
// LeaveCriticalSection of 0x87E880, left out (see Open). 0.
int Lock(AudioChannelTag * channel);
int Unlock(AudioChannelTag * channel);

// (?) The decoder for plain PCM (the decoder set-up 0x409C40 points the
// state's +0x70 at it): the smaller of *inSize and *outSize (signed) bytes
// copied from `in` to `out` (in EDX); both sizes become that count unless
// it is 0. 1. The state (in ECX) is not used.
int CopyDecode(DirectSoundChannelTag * state, void * out, int * inSize, void const * in, int * outSize);

// (?) One IMA ADPCM nibble (in ECX, bits 0 .. 3) applied to `state` (in
// EDX): the step of the state's index (the 89 steps at 0x816558) gives
// the difference (step / 8, plus step / 4, step / 2 and step for bits 0, 1
// and 2; bit 3 negates it), the predictor moves by it and is held to
// -0x8000 .. 0x7FFF, and the index moves by the nibble's entry of the
// table at 0x816518 (-1 for 0 .. 3 and 8 .. 11, 2, 4, 6, 8 for the
// others) and is held to 0 .. 88. The answer is the predictor's low 16
// bits.
short AdpcmStep(unsigned nibble, AdpcmStateTag * state);

// (?) One round of the sound thread's mixing for `device` (in ECX;
// nothing for null): the eight level sets of the sound system brought up
// to date (AudioLevelsTag::Update: Audio::MusicLevels, EffectLevels,
// SpeechLevels, DeviceLevels, MusicLevels2, SessionClass::PausedLevels,
// SpeechLevels2, OtherLevels), the device's Mix routine called, then their
// Changed flags cleared (EffectLevels first, then MusicLevels and the rest
// in the same order). Named by behavior.
//
// Changed: the executable reads the eight pointers unchecked (the start
// points them at their sets before any device runs); a null one, as here
// before the unconverted start, is passed over.
void MixRound(AudioDeviceTag * device);

// The sound thread (0x4095B0, not converted): a pending seam that Open
// hands to Platform::Thread_Create.
unsigned SoundThread(void * block);

} // namespace DirectSoundDriver
