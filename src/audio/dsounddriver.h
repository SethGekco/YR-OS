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
// Wave 16b adds the channel's Start (0x40A340), the filling of its buffer
// (0x409880), the decoder set-up (0x409C40), the two IMA ADPCM decoders it
// points at (0x409DE0 and 0x40AA70, which the ledger does not list: from
// the disassembly, without markers) and the sound thread (0x4095B0).
// Wave 22a: the tables themselves, as data (DeviceDriver, ChannelDriver;
// src/audio/audiostart.cpp), with adapters where an entry's shape differs
// from the converted function's (Close and StopDevice take no argument;
// the channel entries the mixer calls as void drop the answer).

#include "platform/systemcall.h"
#include "audio/audioidxdata.h"

struct AudioChannelTag;
struct AudioDeviceDriverTag;
struct AudioDeviceTag;
struct AudioDriverNodeTag;
struct AudioDriverTag;

namespace Platform {
class IDirectSoundBuffer;
}

struct DirectSoundChannelTag;

// (?) One IMA ADPCM channel's state (AdpcmStep).
struct AdpcmStateTag
{
	int Predictor = 0; // +0x00  the last sample, -0x8000 .. 0x7FFF
	int Index = 0;     // +0x04  the step index, 0 .. 88
};

// (?) A decoder the decoder set-up points a channel's state at (+0x70): up
// to `*outSize` bytes of sound for the buffer made at `out` from up to
// `*inSize` bytes at `in`; both sizes become the counts made and used.
// Nonzero when it worked. The state arrives in ECX, `out` in EDX.
using DirectSoundDecoder = int (*)(DirectSoundChannelTag * state, void * out, int * outSize, void const * in,
	int * inSize);

// (?) A channel's DirectSound state (0xE0 bytes, operator new, zeroed;
// +0x158 of the channel, AudioChannelTag::DriverData). Named by behavior.
// The secondary buffer is four frames long; the sound thread refills the
// frames the play cursor has left.
struct DirectSoundChannelTag
{
	AudioChannelTag * Channel = nullptr;             // +0x00  the channel it belongs to
	int unknown_04 = 0;                              // +0x04
	int Queued = 0;                                  // +0x08  (?) bytes of sound written and not played yet
	unsigned Frame = 0;                              // +0x0C  (?) the frame (0 .. 3) the play cursor was in
	unsigned long long LastTime = 0;                 // +0x10  (?) the clock (Game::AudioGetTime) at the last look
	unsigned long long Elapsed = 0;                  // +0x18  (?) the ticks between the last two looks
	void * PieceStart = nullptr;                     // +0x20  (?) the channel's piece (Data) as it was taken
	int PieceSize = 0;                               // +0x24  (?) and its size
	unsigned char const * In = nullptr;              // +0x28  (?) where the decoder reads next
	int InLeft = 0;                                  // +0x2C  (?) bytes of the piece not used yet, -1 once it is used up
	unsigned WriteOffset = 0;                        // +0x30  (?) where the next bytes go in the buffer
	unsigned WriteCursor = 0;                        // +0x34  (?) DirectSound's write cursor as last asked
	int ToEnd = 0;                                   // +0x38  (?) bytes from WriteOffset to the buffer's end
	int Silence = 0;                                 // +0x3C  (?) four frames less the silence written
	int SmallestStep = 0;                            // +0x40  (?) the fewest bytes the thread refilled at once
	AudioSampleData Format;                          // +0x44  the format the buffer was made for
	Platform::IDirectSoundBuffer * Buffer = nullptr; // +0x64  the secondary buffer (made by Start)
	int BufferSize = 0;                              // +0x68  four frames
	int FrameSize = 0;                               // +0x6C
	DirectSoundDecoder Decode = nullptr;             // +0x70
	int Step = 0;                                    // +0x74  (?) the ADPCM decoder's step: 0 collect a block, 1 hand it out, 2 decode it, 3 start one
	int NextStep = 0;                                // +0x78  (?) the step after collecting or handing out
	void * DecodeBuffer = nullptr;                   // +0x7C  (?) the compressed block being collected (malloc'd by the set-up)
	int BlockSize = 0;                               // +0x80  (?) how many bytes the block has
	int BlockLeft = 0;                               // +0x84  (?) how many of them are still to come
	int DecodeCapacity = 0;                          // +0x88  (?) DecodeBuffer's size
	int DecodeWanted = 0;                            // +0x8C  (?) the size the set-up wants for it
	void * BlockBuffer = nullptr;                    // +0x90  (?) the block decoded (malloc'd by the set-up)
	int Decoded = 0;                                 // +0x94  (?) how many bytes the block decoded to
	int DecodedLeft = 0;                             // +0x98  (?) how many of them are still to hand out
	int BlockCapacity = 0;                           // +0x9C  (?) BlockBuffer's size
	int BlockWanted = 0;                             // +0xA0  (?) the size the set-up wants for it
	int Channels = 0;                                // +0xA4  the format's channels
	int unknown_A8 = 0;                              // +0xA8  (?) 1 while the ADPCM decoder holds sound not handed out
	int BlockAlign = 0;                              // +0xAC  the format's block size
	int (*DecodeBlock)(DirectSoundChannelTag * state) = nullptr; // +0xB0  the ADPCM block decoder (state in ECX)
	AdpcmStateTag Adpcm[2];                          // +0xB4  one per channel
	int unknown_C4 = 0;                              // +0xC4
	int unknown_C8 = 0;                              // +0xC8
	int PieceDoneCalled = 0;                         // +0xCC  (?) the channel's PieceDoneHandler was called for the piece
	int Rounds = 0;                                  // +0xD0  (?) the sound thread's looks since the start
	int FramesPlayed = 0;                            // +0xD4  (?) frames the play cursor went on since the start
	unsigned StartFrame = 0;                         // +0xD8  (?) Frame at the start
	unsigned StartOffset = 0;                        // +0xDC  (?) WriteOffset at the start
};

namespace DirectSoundDriver {

// What the driver answers when it cannot do something (0x80040000).
constexpr int Failed = static_cast<int>(0x80040000u);

// (?) The sound thread's parameter (0x87E850 .. 0x87E86B). Named by
// behavior; only Open, Close and the thread use it. The thread also reads
// the block's +0x20, which is MixDevice (0x87E870): here it reads the
// global.
struct ThreadBlockTag
{
	int StopRequest = 0; // +0x00  Close sets it
	int Rounds = 0;      // +0x04  (?) the thread counts its rounds here
	int Stopped = 0;     // +0x08  the thread sets it as it ends (Close waits for it)
	int Unknown0C = 0;   // +0x0C
	int Interval = 0;    // +0x10  Open: 0x21; the thread's sleep in milliseconds
	int Unknown14 = 0;   // +0x14
	int Started = 0;     // +0x18  (?) the thread sets it to 1 as it starts
};

extern ThreadBlockTag ThreadBlock; // 0x87E850
extern void * ThreadHandle;        // 0x87E86C  the sound thread
extern AudioDeviceTag * MixDevice; // 0x87E870  (?) the device the thread mixes for (StartDevice; StopDevice clears it)
extern unsigned ThreadId;          // 0x87E874
extern int ThreadUsers;            // 0x87E878  (?) how many devices opened the thread
extern int ThreadRunning;          // 0x87E898  (?) 1 while the thread exists

// (?) Opens DirectSound for the driver node `node` (in ECX; Audio::
// OpenDriver calls it through the driver's +0x14): the DirectSound object
// (Platform::DirectSound_Create; Failed when there is none), the priority
// level for the game's window (its answer not looked at), the node's
// Opened (+0x18) set to 1, and the sound thread: started (stack 0x1000, priority 15)
// the first time, with its block cleared and an interval of 0x21; one more
// user otherwise. Failed when the thread cannot be made. 0 otherwise; a
// priority that cannot be set is logged (dropped).
//
// InitializeCriticalSection of 0x87E880 at the start is left out (the
// host's sound has no thread of its own; Lock and Unlock below leave the
// section out too).
int Open(AudioDriverNodeTag * node);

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

// (?) The decoder for plain PCM (the decoder set-up points the state's
// +0x70 at it): the smaller of *outSize and *inSize (signed) bytes copied
// from `in` to `out` (in EDX); both sizes become that count unless it is
// 0. 1. The state (in ECX) is not used.
int CopyDecode(DirectSoundChannelTag * state, void * out, int * outSize, void const * in, int * inSize);

// (?) The decoder for IMA ADPCM (0x409DE0; the ledger does not list it):
// a machine over the state's Step. 3 starts a block (BlockSize and
// BlockLeft the format's BlockAlign; nothing more without input), 0
// collects the block's bytes from `in` (unknown_A8 1; asked without
// input it counts the block as whole, the bytes that did not come being
// what DecodeBuffer held), 2 decodes it (DecodeBlock;
// 0 when that fails), 1 hands the decoded bytes out to `out` (unknown_A8 0
// once they are all out). It stops, answering 1, when the input or the
// room for output runs out; the counts used and made go to `*inSize` and
// `*outSize` (when given; null pointers count as 0). 0, without any
// count, when the set-up could not get either buffer.
int AdpcmDecode(DirectSoundChannelTag * state, void * out, int * outSize, void const * in, int * inSize);

// (?) The IMA ADPCM block decoder (0x40AA70; the ledger does not list
// it): the block collected (BlockSize less BlockLeft bytes of
// DecodeBuffer) decoded into BlockBuffer, Decoded its size. A header of
// four bytes a channel (the first sample, 16-bit little-endian, then the
// step index, at most 88, and a zero byte) seeds Adpcm[] and is the first
// sample; then each byte gives two samples (low nibble first). Mono reads
// the bytes in fours; more channels in groups of four bytes a channel,
// interleaved. 1 when the bytes came out even, 0 when they did not (the
// last group read on past them), when the block is shorter than the
// headers or a header is bad.
int AdpcmDecodeBlock(DirectSoundChannelTag * state);

// (?) Sets the channel's state up for the format of its sound (its
// Format, or the device's when it has none; nothing without a sound): the
// ADPCM machine back at step 3, the counts cleared, Channels the
// format's; the decoder for Format 0 is CopyDecode, for 1 AdpcmDecode with
// AdpcmDecodeBlock (DecodeWanted and BlockAlign the format's BlockAlign,
// BlockWanted 4 x that + 0x80), for 2 AdpcmDecode alone (the block decoder
// is left as it was); another Format leaves the decoder as it was. A
// buffer smaller than wanted is freed and made again (malloc; capacity 0
// when that fails). The state arrives in ECX.
void SetUpDecoder(DirectSoundChannelTag * state);

// (?) Writes `bytes` bytes of sound (in EDX) into the buffer at
// WriteOffset, a part up to the buffer's end at a time: each part locked
// (a lost buffer restored and the play position started over, then the
// lock tried again, three more times at most), filled piece by piece
// from the decoder, or with silence (0 for 16-bit sound, 0x80 for 8-bit)
// once the channel has no more sound, and unlocked. Taking the next piece
// calls the channel's PieceDoneHandler (once a piece) and, when there is
// none, its SoundDoneHandler, with the decoder set up again when that
// gave the channel more. 1 when every byte was written; 0 when the buffer
// could not be restored or locked, when the lock handed out other parts
// than asked for, or when the decoder failed. The state arrives in ECX.
int Fill(DirectSoundChannelTag * state, int bytes);

// (?) The table's Start entry for `channel` (in ECX): the channel's
// format taken (AudioChannelTag::SetFormat, from its sound's format or
// the device's); a buffer of another rate, channel count or sample size
// released (the channel's unknown_1A0 1; 0 when the old one is kept); a
// new one made when needed (PCM in the format, frames of 3% of a second
// of sound x 8 rounded up to 1 KB, four of them; DSBCAPS 0xE8). Then the
// play position started over, the counts and cursors taken, the decoder
// set up, the channel's piece taken and the whole buffer filled (Fill),
// the levels set (SetChannelLevels) and the buffer played, looping.
// Failed when the buffer cannot be made, filled or played; 0.
int Start(AudioChannelTag * channel);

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
// The eight pointers are read unchecked (the start points them at their
// sets before any device runs); FIX MixRoundNoLevels passes over a null
// one.
void MixRound(AudioDeviceTag * device);

// (?) The sound thread Open starts (`block` is ThreadBlock). Until Close
// asks it to stop it sleeps (Platform::Sleep_For) for the block's
// Interval a round, 5 ms while the device's unknown_104 is set, and in
// each round with a MixDevice it brings the device's Timing up to date
// and goes over the device's channels: a playing channel (flag 1) whose
// buffer is gone, cannot tell its status or has stopped is stopped and
// its FinishedHandler called; for the others the frames the play cursor
// went on are filled again (Fill), and the buffer stopped once nothing
// is queued or the filling failed. Then the mixing round (MixRound).
// Answers 0. The critical section of 0x87E880 is left out (see Open).
unsigned OPENYR_CALLBACK SoundThread(void * block);

// The device driver's table (0x816358): "Direct Sound Driver V2.0", the tag
// 'AUDm', Open, Close, StartDevice, StopDevice and ChannelDriver; Flags
// and State start 0. Audio::StartDriver points at it.
extern AudioDeviceDriverTag DeviceDriver;

// The channels' table (0x816328): OpenChannel, CloseChannel, Start,
// StopChannel, PauseChannel, ResumeChannel, IsChannelPlaying,
// SetChannelLevels, Again, Lock and Unlock.
extern AudioDriverTag ChannelDriver;

} // namespace DirectSoundDriver
