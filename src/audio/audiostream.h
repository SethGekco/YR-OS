#pragma once

#include "platform/systemcall.h"
#include "audio/audiobuffer.h"
#include "audio/audioidxdata.h"
#include "audio/audiolist.h"
#include "ui/sessionipb.h"

#include <cstdint>

struct AudioChannelTag;
struct AudioDeviceTag;
struct AudioLevelsTag;
class FileClass;

namespace Audio {

// Reads the header of the WAV file `file` (YRpp Audio.h; the file arrives
// in ECX, `sample` in EDX): true when `sample` describes its data, with
// the file standing at the first data byte and `*dataSize` the number of
// data bytes. The file is rewound first; a RIFF / WAVE header is followed
// by chunks, of which "fmt " is kept, any other skipped, and "data" ends
// the reading. Format tag 1 (PCM) gives Format 0 and the sample width from
// the bits per sample; tag 0x11 (IMA ADPCM) Format 1, two bytes per sample
// and the block alignment; any other tag fails. The Data word is 4,
// ByteRate is BytesPerSample x NumChannels x SampleRate, a quarter of that
// for ADPCM. `*dataSize` is 0 on every failure before a data chunk.
//
// Quirks kept: the reading goes on only while the file is open
// (HasHandle), so the caller opens it first; of several "fmt " chunks the
// last one counts; a format chunk shorter than 18 bytes is read into 18
// zero bytes; the word after the 16 format bytes is overwritten with the
// low word of the chunk's size; the data size is stored before the format
// tag is looked at.
// Quirks kept: `dataSize` is written without a null check at the data
// chunk (FIX WavNoDataSize skips a null one); malloc is not checked (FIX
// WavFormatNoBlock ends the read without a block); the block of an
// earlier "fmt " chunk is leaked (FIX WavFormatLeak frees it).
bool ReadWAVFile(FileClass * file, AudioSampleData * sample, int * dataSize);

} // namespace Audio

// A sound streamed from a file: the music and the spoken announcements
// (YRpp Audio.h, class AudioStream; the one the announcer speaks through is
// VoxClass::Stream, the theme player holds its own at ThemeClass +0x2C),
// 0xF8 bytes, one entry of the ring `List`. YRpp declares only PlayWAV;
// the fields the converted functions touch are declared here with their
// original offsets, named by what the code does with them (?).
class AudioStream : public AudioListNode // +0x00  the ring's node
{
public:
	// (?) A new stream on `device` (it arrives in ECX) that buffers
	// `bufferTime` ticks of sound (less than 7000 means 7000): zero-filled,
	// named "Audio Stream", with a channel taken from the device for group
	// 0x1000 whose owner, Fill, +0xB8 and +0xBC callbacks are the stream's,
	// and an empty buffer; it joins the front of `List`. Null without a
	// device or when the buffer cannot be made (the half-made stream is
	// destroyed). Named by behavior.
	//
	// The executable clears the four level words of the channel before it
	// tests the channel for null, so a missing channel faults there (FIX
	// AudioStreamNoChannel makes it only the failure), as does a failed
	// allocation (null with FIX AudioStreamNoMemory).
	static AudioStream * Create(AudioDeviceTag * device, unsigned long long bufferTime);

	// (?) Ends the stream and frees it (`delete this`): it leaves the ring
	// (when it is in one), its channel is halted (unless the stream is
	// busy) and given back, the two cursors are closed, the buffer and the
	// file freed. Named by behavior.
	void Destroy();

	// Starts playing the WAV file `fileName` (YRpp; the name arrives in
	// EDX): true when the channel took it. Nothing, and false, for a busy
	// stream. Whatever played is halted and its file closed. The file is
	// looked for as a plain file first unless `skipRawFile`, then through
	// CCFileClass; it must exist, open and hold a WAV header. The buffer is
	// made BufferTime long (one block, replacing any of another size), up
	// to max(2 x the channel's AheadTime, 4 x Audio::StreamInterval, 4000)
	// ticks of data are read into it at once, and the channel is handed
	// the first piece (at most its ChunkTime) at full volume. Flag 1 is
	// set while it plays, flag 4 after the start.
	//
	// Quirks kept: flag 4 is cleared when the first read took the whole
	// file or met its end or an error, and set again by the successful
	// start; a start the device refuses leaves the file open. A stream
	// without a channel, which the executable reads through, plays
	// nothing.
	bool PlayWAV(char const * fileName, bool skipRawFile);

	// (?) Halts the stream's channel (AudioChannelTag::Halt) unless the
	// stream is busy (the count at +0x88) or has no channel. The
	// executable does it inside the mixer's critical section (0x87E7F8),
	// which this single-threaded model leaves out. Named by behavior.
	void Halt();

	// (?) One more pause: the first one pauses the channel
	// (AudioChannelTag::Pause; nothing without a channel) and turns flag 1
	// into flag 2. Named by behavior.
	void Pause();

	// (?) One pause less (never below none): the last one turns flag 2
	// back into flag 1 and resumes the channel (AudioChannelTag::Resume;
	// nothing without a channel). Named by behavior.
	void Resume();

	// (?) Flag 1: the stream is playing (PlayWAV sets it, a pause turns
	// it into flag 2). Answers 0 or 1. Named by behavior.
	unsigned IsPlaying() const;

	// (?) Lets the channel's level fade to 0 (VolumeStruct::Fade on the
	// channel's Volume). The channel is not checked for null. Named by
	// behavior.
	void FadeOut();

	// (?) As FadeOut toward the full level, 0x4000. Nothing calls it
	// (0x4080B0, before FadeOut). Named by behavior.
	void FadeIn();

	// (?) Waits for a fade: while the stream plays (flag 1) and the
	// channel's level has not reached its target, the game is serviced
	// (Game::CallBack), for at most the level's Duration in ticks of the
	// audio clock (Game::AudioGetTime, compared as 64-bit unsigned
	// numbers). The channel is not checked for null. Named by behavior.
	void WaitForFade();

	// (?) Whether a playing stream's level is still on its way (the
	// channel's Volume has not reached its target). 0 or 1; the channel is
	// read only when flag 1 is set. Named by behavior.
	int IsFading() const;

	// (?) Stores `value` in the channel's words at +0x94 and +0x9C (the
	// value arrives in EDX): the address of a level set. Named by
	// behavior.
	void OPENYR_FASTCALL SetChannel94(std::intptr_t value);
	void OPENYR_FASTCALL SetChannel9C(std::intptr_t value);

	// (?) Copies up to 0x50 characters of `name` into Name (strncpy: the
	// rest is zero-filled) and ends the buffer's last byte with NUL. Named
	// by behavior.
	void OPENYR_FASTCALL SetName(char const * name);

	// (?) Name (+0xA4), SetName's copy. Nothing calls it (0x4080A0, right
	// after SetName). Named by behavior.
	char * GetName();

	// (?) Busy one more (Halt and PlayWAV then do nothing). Nothing calls
	// it (0x407F80, after Halt). Named by behavior.
	void AddBusy();

	// (?) Busy one less, never below 0. Nothing calls it (0x407F90, after
	// AddBusy). Named by behavior.
	void RemoveBusy();

	// (?) Flag 4 (set by a successful start) cleared on every stream of
	// the list, once the list is ready (ListReady); the walk is inside the
	// streams' critical section (0x87E7F8), left out here as everywhere.
	// Nothing calls it (0x408150, before HaltAll). Named by behavior.
	static void ClearStartedAll();

	// (?) The 64-bit number at +0x20. Named by behavior.
	long long GetValue20() const;

	// (?) The channel's Fill callback of a stream (the channel arrives in
	// ECX; its owner is the stream): the piece that was played is taken
	// out of the buffer, and the next piece (what lies in one stretch, at
	// most MaxChunk bytes) becomes the channel's data. Answers 0. Named by
	// behavior.
	static int FillChannel(AudioChannelTag * channel);

	// (?) The two callbacks a stream gives its channel at +0xB8 (0x407A30,
	// the channel finished) and +0xBC (0x407A60, the channel was halted):
	// the same instructions twice. A stream that played or was paused
	// (flag 1 or 2) notes the time at +0x20; flags 1, 2 and 4 and the
	// pause count are cleared. Neither address is a function of the
	// ledger; written from the disassembly.
	static int ChannelFinished(AudioChannelTag * channel);
	static void ChannelHalted(AudioChannelTag * channel);

	// (?) For every stream of `List`, while ListReady: HaltAll halts the
	// channel as Halt does; HoldAll and UnholdAll count Busy up and down
	// (never below 0); PauseAll and ResumeAll are Pause and Resume;
	// FadeOutAll and FadeInAll let the channel's level fade to 0 and to
	// 0x4000 (the channel is not checked for null); AllSettled answers 0
	// when a playing stream's level is still on its way, else 1. Named
	// by behavior.
	static void HaltAll();
	static void HoldAll();
	static void UnholdAll();
	static void PauseAll();
	static void ResumeAll();
	static void FadeOutAll();
	static void FadeInAll();
	static int AllSettled();

	// The taunt stream (YRpp AudioStream::Instance, the pointer at
	// 0xB1D4D8; the executable names it "Taunt Stream").
	static AudioStream * Instance;

	// Every stream (the ring head at 0x87E810) and whether the stream
	// service is started (0x87E81C, set by the unconverted 0x407550, which
	// also makes the head a head). Named by behavior (?).
	static AudioListNode List;
	static int ListReady;

	// (?) The stream service's thread block (0x87E770, the thread's
	// parameter), the shape of SessionIpb's streamer block with a 64-bit
	// interval: StopRequest is set by StopService, Stopped and Started by
	// the thread, Rounds counts its rounds, Interval (Audio::StreamInterval
	// refers to it) is its sleep a round in milliseconds (the low word),
	// and Timing times its rounds. Named by behavior.
	struct ServiceBlock
	{
		int StopRequest = 0;                     // +0x00  0x87E770
		int Rounds = 0;                          // +0x04  0x87E774
		int Stopped = 0;                         // +0x08  0x87E778
		int unknown_0C = 0;                      // +0x0C
		unsigned long long Interval = 0;         // +0x10  0x87E780
		int Started = 0;                         // +0x18  0x87E788
		int unknown_1C = 0;                      // +0x1C
		SessionIpb::ThreadTimingType Timing;     // +0x20  0x87E790
	};
	static ServiceBlock ServiceState;            // 0x87E770
	static void * ServiceThread;                 // 0x87E7F0  the thread's handle
	static unsigned ServiceThreadID;             // 0x87E7F4
	static int ServiceRunning;                   // 0x87E820  the thread started

	// (?) Starts the stream service: List made an empty head, the
	// service block's requests and counts cleared and Interval 1000, its
	// timing expecting that with a threshold and peak limit of four
	// intervals, and the service thread (Service_Thread on ServiceState,
	// 0x1000 bytes of stack, Platform::Thread_Create) started at priority
	// 2. 0 when no thread is made (ListReady stays 0); otherwise 1 with
	// ServiceRunning and ListReady set (a failed SetThreadPriority only
	// writes a debug line, compiled out). The critical section the
	// executable makes first (0x87E7F8) is left out: one thread here.
	// Named by behavior; the sound system's start (0x406B10) calls it.
	static int StartService();

	// (?) The service thread (0x407680, a label the ledger does not list:
	// a stdcall thread routine written from the disassembly, without a
	// marker): Started set, Stopped cleared; until StopRequest, each round
	// updates Timing with the audio clock (Game::AudioGetTime) and, for
	// every stream of List with flag 4, reads up to DataLeft bytes of its
	// file into its buffer (In->Transfer, IsReadingAudioFile set
	// meanwhile), takes what was read off DataLeft, and clears flag 4 when
	// nothing is left, the read met the file's end (2) or failed (0); then
	// sleeps the low word of Interval and counts the round. A request
	// seen before the first round sets Stopped at once. Stopped is set as
	// it ends; answers 0. The critical section is left out.
	static unsigned OPENYR_CALLBACK Service_Thread(void * parameter);

	// (?) Stops a started stream service (ListReady; nothing otherwise): a
	// running thread is asked to stop (StopRequest), waited for (Sleep(0)
	// until Stopped, then up to five seconds for the thread) and its
	// handle closed (ServiceRunning cleared); then every stream of List,
	// the first one each time, is halted when it is not busy and has a
	// channel (AudioChannelTag::Halt) and destroyed (Destroy, which takes
	// it out of List); ListReady 0. Named by behavior; the sound system's
	// shutdown (0x406D40) calls it.
	static void StopService();

	unsigned Flags = 0;                  // +0x0C  (?) 1: playing, 2: paused while playing, 4: set by a successful start
	AudioDeviceTag * Device = nullptr;   // +0x10
	AudioChannelTag * Channel = nullptr; // +0x14  (?) the mixer channel it plays through
	unsigned long long BufferTime = 0;   // +0x18  (?) how many ticks of sound the buffer holds
	long long unknown_20 = 0;            // +0x20  (?) when it last started or stopped
	unsigned long long StartTime = 0;    // +0x28  (?) when it last started
	AudioBufferTag * Buffer = nullptr;   // +0x30
	AudioBufferCursorTag * In = nullptr; // +0x34  (?) the buffer's cursor 0: the file is read in here
	AudioBufferCursorTag * Out = nullptr; // +0x38 (?) the buffer's cursor 1: the channel plays from here
	AudioSoundTag Sound;                 // +0x3C  (?) what the channel is handed
	AudioSampleData Format;              // +0x5C  (?) the file's format
	FileClass * File = nullptr;          // +0x7C
	int PauseCount = 0;                  // +0x80  (?)
	int unknown_84 = 0;                  // +0x84  (?) nothing converted reads it
	int Busy = 0;                        // +0x88  (?) Halt and PlayWAV do nothing while it is not 0
	int unknown_8C = 0;                  // +0x8C  (?) nothing converted reads it
	int ChunkSize = 0;                   // +0x90  (?) the bytes the channel was handed last
	int DataSize = 0;                    // +0x94  (?) the file's data bytes
	int DataStart = 0;                   // +0x98  (?) where they start in the file
	int DataLeft = 0;                    // +0x9C  (?) how many are not read in yet
	int MaxChunk = 0;                    // +0xA0  (?) the bytes of two ChunkTimes
	char Name[0x50] = {};                // +0xA4  (?) SetName's copy
};
