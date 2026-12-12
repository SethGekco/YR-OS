#pragma once

#include "platform/dsound.h"

#include <cstdint>

struct VQAAudioFormat;
struct VQAHandle;

// The lower range's sound code the VQA library (movie/vqalibrary.h) calls
// around a movie's sound: two six-byte functions, both `mov eax, 1; ret`.
// VQA::Open calls the first after the sound opened, VQA::Close the second
// when the first was called; neither reads the answer. The ledger's names.
int Audio_Unknown4125F0();
int Audio_Unknown412600();

// The movie sound's stream (the executable's table of one 0xBC-byte entry
// at 0x887778): a DirectSound buffer of two slots the VQA library's sound
// is queued into, fed by a 16 ms multimedia timer, and the clock read off
// its play cursor. Named by behavior (?); the executable names none of it.
//
// The entry's critical section (+0xA0, taken around every touch of the
// buffer, the timer's thread against the game's) is left out: the host's
// timer is a test's call on the game's thread (platform/mmtimer.h). So is
// the timer's re-entry guard's interlocked arithmetic (+0xB8): plain
// arithmetic here.
//
// The handle's +0x34 (VQAHandle::SoundStream, wave 18a) holds the entry's
// index (VQASound::Open writes it, everything else reads it); with one
// entry the index is always 0: the entry is used directly.
struct VQASoundStream
{
	bool IsOpen = false;          // +0x00
	int Volume = 0;               // +0x04  the volume set last (VoiceVolume times 255)
	unsigned short Rate = 0;      // +0x08  the samples a second the buffer plays
	unsigned char Channels = 0;   // +0x0A
	unsigned char Bits = 0;       // +0x0B
	int unknown_0C[2] = {};       // +0x0C  (?) nothing converted reads them
	unsigned LastBytes = 0;       // +0x14  the bytes played at the clock's last position
	unsigned LastTicks = 0;       // +0x18  the play ticks then
	unsigned StartTicks = 0;      // +0x1C  TickClock::Ticks less the play ticks
	unsigned Time = 0;            // +0x20  the clock's last answer
	int Unknown24 = 0;            // +0x24  the audio format's +0x04
	unsigned Flags = 0;           // +0x28  1: paused
	int unknown_2C[5] = {};       // +0x2C  (?) nothing converted reads them
	int QueueSlot = 0;            // +0x40  the slot the next queued sound takes
	int PlaySlot = 0;             // +0x44  the slot playing
	int SlotFull[2] = {};         // +0x48
	void * SlotData[2] = {};      // +0x50  the queued sound
	unsigned SlotSize[2] = {};    // +0x58
	unsigned TimerId = 0;         // +0x60
	Platform::BufferDesc Desc;    // +0x64
	Platform::WaveFormatEx Format; // +0x78
	Platform::IDirectSoundBuffer * Buffer = nullptr; // +0x8C
	unsigned BufferSize = 0;      // +0x90  two slots
	unsigned SlotsPlayed = 0;     // +0x94
	unsigned LastWrite = 0;       // +0x98  where the last slot was written
	unsigned WritePos = 0;        // +0x9C  where the next one goes
	int unknown_A0[6] = {};       // +0xA0  (?) nothing converted reads them
	int Busy = 0;                 // +0xB8  the timer's re-entry guard
};

namespace VQASound {

// The stream (0x887778) and the VQA library's two sound callbacks the
// sound's opening keeps (0x88776C, 0x887770: VQAAudioFormat Fill and
// Release).
extern VQASoundStream Stream;
extern int (*Fill)(VQAHandle * handle);
extern int (*Release)(VQAHandle * handle, void * buffer);

// (?) The movie's clock with sound (VQAConfig::Timer; 0x4116A0), in 60ths
// of a second. Paused: the last answer. Otherwise the bytes played (the
// slots played times the handle's slot size, VQAConfig::Unknown5C, plus
// the play cursor's place: with a slot written, all of it; otherwise past
// the buffer's half, or before it once something has played, counted from
// the half), less the handle's silent slots (Unknown38) times the slot
// size (0 when that is more). A new place (0, or beyond the last one)
// becomes the answer: the samples it holds (by the handle's AudioBits and
// AudioChannels) times 60 over AudioRate, less the configuration's
// SoundLatency (0 when below it); the tick clock is noted. The same or an
// earlier place: the last answer moved on by the ticks since.
unsigned Clock(VQAHandle * handle);

// (?) The movie's sound handler (VQAConfig::SoundHandler; 0x411820). 1: no
// sound, the handle's clock becomes NoSoundClock at 60 a second; 2 Open;
// 3 the sound closed: with an open stream its buffer released, the timer
// stopped and the period given back, the stream closed; 4 Start; 5 Queue;
// 6 paused: an open stream's buffer stopped, the stream flagged paused; 7
// the buffer stopped, released and the slots emptied; 8 resumed (as Start
// for a paused stream). -1 for anything else and for 1, 3, 6 and 7.
int Handler(VQAHandle * handle, int command, void * data, int size);

// (?) Opens the stream (handler command 2): -13 without a sound device
// (Audio::HasDevice), with the stream open already or a `size` other than
// 0x10. The stream is cleared and opened with the handle's volume; its
// rate is the configuration's Unknown60 when set, else the format's,
// scaled by the configuration's frames a second (Unknown30) over the
// header's (FrameRate) when they differ. On a sound card that is not
// emulated (DirectSound's caps, DSCAPS_EMULDRIVER) the handle's
// SoundLatency becomes 0. The format's channels, bits, +0x04 and callbacks
// are kept; the timer resolution is set to 16 ms (-13 when it cannot be)
// and a periodic 16 ms timer (TimerTick, the handle its user word)
// started: -1 with a timer, -13 without.
int Open(VQAHandle * handle, VQAAudioFormat const * format, int size);

// (?) Starts the sound (command 4). A paused stream resumes (as command 8:
// -13 for a closed stream, no buffer or a failed Play; the tick clock is
// moved by the pause, the flag cleared, -1). Otherwise a buffer of two
// slots (twice the configuration's Unknown5C) is made in the stream's
// format (PCM, its rate, channels and bits; DSBCAPS 0x100E0), an old one
// stopped and released first (-13 without one), filled twice (Fill), its
// cursor put at the start, its volume set (VoiceVolume times 255, the low
// byte through Audio::VolumeToDecibels) and played looping: -1, or -13
// when Play fails.
int Start(VQAHandle * handle);

// (?) Queues `size` bytes of sound at `data` (command 5): -13 without data
// or size, or when the slot is still full. The volume is set again when
// VoiceVolume times 256 is not the one set (quirk kept: the one set is
// times 255, so nearly always). The slot takes the data; with a buffer,
// the slot's size from the write place is locked and the data copied in
// (quirk kept: the part that wraps to the buffer's start is copied from
// the data's start again, not its continuation), the write place noted and
// moved on (back to 0 at the buffer's end). The next slot is next (two in
// turn). -1.
int Queue(VQAHandle * handle, void * data, unsigned size);

// (?) The timer (0x4123A0, every 16 ms): unless it is running already or
// the stream is paused, and for this stream's timer with a buffer that
// plays: a lost buffer is restored, stopped and put back at the start (the
// write places 0) and played again after; when the play cursor is behind
// the write place, or in the second half with nothing written there, or
// after a loss, the slot playing is released (Release), counted, emptied
// and the next one filled (Fill), and it becomes the slot playing when it
// is full.
void TimerTick(unsigned id, unsigned message, std::uintptr_t user, std::uintptr_t word1, std::uintptr_t word2);

// (?) The handler's commands out of line, each with the handle (none of
// them is called: the handler has their bodies in line). Close (0x411CE0)
// is command 3 with its log lines (Debug::Log), Pause (0x412230) command
// 6, Resume (0x412280) command 8 (its log line "Ahandle: PauseAdjust"
// with the new StartTicks), Stop (0x412320) command 7. -1, or -13 when
// Resume finds no open stream with a buffer or Play fails. Named by
// behavior.
int Close(VQAHandle * handle);
int Pause(VQAHandle * handle);
int Resume(VQAHandle * handle);
int Stop(VQAHandle * handle);

// (?) The stream (0x887778) paused and resumed without a handle: when it
// is open with a buffer, the buffer stopped and the stream flagged paused
// (PauseStream, 0x412550), or played looping again (its answer not read)
// and the flag cleared (ResumeStream, 0x4125A0); nothing otherwise, the
// flag included. The play clock is not moved. Nothing calls them. Named
// by behavior.
void PauseStream();
void ResumeStream();

// (?) The clock of a movie without sound (0x412540, a five-byte jump to
// TickClock::Ticks); the handle is not read.
unsigned NoSoundClock(VQAHandle * handle);

} // namespace VQASound
