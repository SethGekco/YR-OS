// The primary buffer's helpers in audio/audiocontroller.h, the channel's
// SetFormat and the event's ReleaseChannel and ReleaseSamples, the
// DirectSound driver (audio/dsounddriver.h) and the DirectSound shim
// (platform/dsound.h), wave 16v. DirectSound is a fake object and fake
// buffers that record what they are asked; the thread calls go to the
// platform/thread.h handlers. Expected values by hand from the disassembly
// (the sums in the comments; the decibel table read off 0x816380); the
// ADPCM steps by a small Python model of the disassembly (the step sums
// written out below).
#include "audio/audiocontroller.h"
#include "audio/dsounddriver.h"
#include "game/globals.h"
#include "platform/dsound.h"
#include "platform/thread.h"
#include "runtime/fixes.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A buffer that records its calls in Calls ("stop", "play 1", ...).
struct FakeBuffer : Platform::IDirectSoundBuffer
{
	std::vector<std::string> Calls;
	unsigned Status = 0;
	int StatusResult = 0;
	int PlayResult = 0;
	int SetFormatResult = 0;
	Platform::WaveFormatEx Format;
	int Volume = 1;
	int Pan = 1;
	unsigned Frequency = 1;
	int Releases = 0;

	unsigned Release() override
	{
		++Releases;
		Calls.push_back("release");
		return 0;
	}
	int GetStatus(unsigned * status) override
	{
		Calls.push_back("status");
		if (StatusResult == 0) {
			*status = Status;
		}
		return StatusResult;
	}
	int Play(unsigned reserved, unsigned priority, unsigned flags) override
	{
		Calls.push_back("play " + std::to_string(reserved) + " " + std::to_string(priority) + " " + std::to_string(flags));
		return PlayResult;
	}
	int SetFormat(Platform::WaveFormatEx const * format) override
	{
		Calls.push_back("format");
		Format = *format;
		return SetFormatResult;
	}
	int SetVolume(int volume) override
	{
		Calls.push_back("volume");
		Volume = volume;
		return 0;
	}
	int SetPan(int pan) override
	{
		Calls.push_back("pan");
		Pan = pan;
		return 0;
	}
	int SetFrequency(unsigned frequency) override
	{
		Calls.push_back("frequency");
		Frequency = frequency;
		return 0;
	}
	int Stop() override
	{
		Calls.push_back("stop");
		return 0;
	}
	int Restore() override
	{
		Calls.push_back("restore");
		return 0;
	}
};

// A DirectSound object: CreateSoundBuffer hands out Made.
struct FakeSound : Platform::IDirectSound
{
	std::vector<std::string> Calls;
	FakeBuffer Made;
	int CreateResult = 0;
	Platform::BufferDesc Desc;
	unsigned CapsSize = 0;
	void * Window = nullptr;
	unsigned Level = 0;
	int Releases = 0;

	unsigned Release() override
	{
		++Releases;
		return 0;
	}
	int CreateSoundBuffer(Platform::BufferDesc const * desc, Platform::IDirectSoundBuffer ** buffer, void * outer) override
	{
		Calls.push_back(outer == nullptr ? "create" : "create outer");
		Desc = *desc;
		// A failing DirectSound may leave anything in *buffer.
		*buffer = CreateResult == 0 ? &Made : reinterpret_cast<Platform::IDirectSoundBuffer *>(&Made.Status);
		return CreateResult;
	}
	int GetCaps(Platform::Caps * caps) override
	{
		Calls.push_back("caps");
		CapsSize = caps->Size;
		return 0;
	}
	int SetCooperativeLevel(void * window, unsigned level) override
	{
		Calls.push_back("level");
		Window = window;
		Level = level;
		return 0;
	}
};

bool SameFormat(Platform::WaveFormatEx const & f, unsigned short tag, unsigned short channels, unsigned rate,
	unsigned avg, unsigned short align, unsigned short bits)
{
	return f.FormatTag == tag && f.Channels == channels && f.SamplesPerSec == rate && f.AvgBytesPerSec == avg
		&& f.BlockAlign == align && f.BitsPerSample == bits && f.ExtraSize == 0;
}

// --- the shim and the primary buffer ----------------------------------------

void TestShim()
{
#ifndef _WIN32
	// The host's stand-in (Windows makes the real DirectSound: wave 28e).
	Platform::IDirectSound * object = reinterpret_cast<Platform::IDirectSound *>(&failures);
	Check("shim: no driver", Platform::DirectSound_Create(nullptr, &object, nullptr) == Platform::DSERR_NODRIVER
		&& object == nullptr);
#endif
	Check("shim: no sound", Platform::DirectSound == nullptr && Platform::PrimaryBuffer == nullptr);
	Check("shim: DirectSound()", Audio::DirectSound() == nullptr);
	FakeSound sound;
	Platform::DirectSound = &sound;
	Check("shim: DirectSound() answers the object", Audio::DirectSound() == static_cast<Platform::IDirectSound *>(&sound));
	Platform::DirectSound = nullptr;
}

void TestPrimary()
{
	// Nothing without a primary buffer.
	Audio::SetPrimaryFormat(44100, 16, 2);
	Audio::RestorePrimaryFormat();
	Audio::StopPrimary();
	Audio::ServicePrimary();

	FakeBuffer primary;
	Platform::PrimaryBuffer = &primary;
	// 44,100 Hz, 16 bits, 2 channels: block 2 x 2 = 4, 176,400 a second.
	Audio::SetPrimaryFormat(44100, 16, 2);
	Check("primary: format", primary.Calls == std::vector<std::string>{"stop", "format", "play 0 0 1"}
		&& SameFormat(primary.Format, 1, 2, 44100, 176400, 4, 16));
	// bits / 8 signed: -8 / 8 = -1, x 2 channels = -2, kept to 16 bits:
	// 0xFFFE; x 1000 = 65,534,000.
	primary.Calls.clear();
	Audio::SetPrimaryFormat(1000, -8, 2);
	Check("primary: signed bits", SameFormat(primary.Format, 1, 2, 1000, 65534000u, 0xFFFE, 0xFFF8));
	// 12 bits: 12 / 8 = 1 byte, block 1 x 1.
	Audio::SetPrimaryFormat(8000, 12, 1);
	Check("primary: bits cut", SameFormat(primary.Format, 1, 1, 8000, 8000, 1, 12));

	// Restore: nothing without a device (not even the stop).
	AudioDeviceTag * const savedDevice = Audio::Device;
	Audio::Device = nullptr;
	primary.Calls.clear();
	Audio::RestorePrimaryFormat();
	Check("primary: restore without a device", primary.Calls.empty());
	static AudioDeviceTag device;
	device.Channels.InitHead();
	device.Format.SampleRate = 22050;
	device.Format.NumChannels = 0x10002; // read as 16 bits: 2
	device.Format.BytesPerSample = 0x20002; // 2
	Audio::Device = &device;
	Audio::RestorePrimaryFormat();
	Check("primary: restore", primary.Calls == std::vector<std::string>{"stop", "format", "play 0 0 1"}
		&& SameFormat(primary.Format, 1, 2, 22050, 88200, 4, 16));
	Audio::Device = savedDevice;

	primary.Calls.clear();
	Audio::StopPrimary();
	Check("primary: stop", primary.Calls == std::vector<std::string>{"stop"});

	// Service: lost and stopped: restored and played; playing: nothing more.
	primary.Calls.clear();
	primary.Status = Platform::DSBSTATUS_BUFFERLOST;
	Audio::ServicePrimary();
	Check("primary: service lost", primary.Calls == std::vector<std::string>{"status", "restore", "play 0 0 1"});
	primary.Calls.clear();
	primary.Status = Platform::DSBSTATUS_PLAYING;
	Audio::ServicePrimary();
	Check("primary: service playing", primary.Calls == std::vector<std::string>{"status"});
	// GetStatus fails without writing: the status is taken as 0.
	primary.Calls.clear();
	primary.StatusResult = -1;
	Audio::ServicePrimary();
	Check("primary: service, no status", primary.Calls == std::vector<std::string>{"status", "play 0 0 1"});
	Platform::PrimaryBuffer = nullptr;
}

void TestDecibels()
{
	// volume x 100 / 256: 0x100 -> 100 (0 dB), 0x80 -> 50 (-1000), 3 -> 1
	// (-6644), 1 -> 0 (-10000), 0x103 -> 101 (held: 0), -5 -> -1 (toward
	// zero; held to 0: -10000), 0x7FFFFFFF x 100 wraps to -100 -> 0.
	Check("decibels: full", Audio::VolumeToDecibels(0x100) == 0);
	Check("decibels: half", Audio::VolumeToDecibels(0x80) == -1000);
	Check("decibels: 3", Audio::VolumeToDecibels(3) == -6644);
	Check("decibels: 1", Audio::VolumeToDecibels(1) == -10000);
	Check("decibels: past full", Audio::VolumeToDecibels(0x103) == 0);
	Check("decibels: negative", Audio::VolumeToDecibels(-5) == -10000);
	Check("decibels: wrapping product", Audio::VolumeToDecibels(0x7FFFFFFF) == -10000);
	Check("decibels: the table's ends", Audio::DecibelTable[0] == -10000 && Audio::DecibelTable[100] == 0
		&& Audio::DecibelTable[99] == -14);
}

// --- channels and events ------------------------------------------------------

std::string DriverLog;
void LogStop(AudioChannelTag *) { DriverLog += 'S'; }
void LogLock(AudioChannelTag *) { DriverLog += 'L'; }
void LogUnlock(AudioChannelTag *) { DriverLog += 'U'; }
void LogHalted(AudioChannelTag *) { DriverLog += 'C'; }

void TestSetFormat()
{
	AudioChannelTag channel;
	AudioSampleData format;
	format.SampleRate = 22050;
	format.NumChannels = 1;
	Check("format: changed", channel.SetFormat(&format) == 1 && channel.FormatChanged == 1
		&& std::memcmp(&channel.Format, &format, sizeof format) == 0);
	Check("format: the same", channel.SetFormat(&format) == 0 && channel.FormatChanged == 0);
	format.Flags = 1; // the last word counts too
	Check("format: last word", channel.SetFormat(&format) == 1 && channel.Format.Flags == 1);
}

void TestReleaseChannel()
{
	AudioDriverTag driver;
	driver.Stop = LogStop;
	driver.Lock = LogLock;
	driver.Unlock = LogUnlock;
	AudioChannelTag channel;
	channel.Driver = &driver;
	AudioEventTag event;
	AudioEventTag other;

	// No channel: nothing.
	event.ReleaseChannel();
	Check("release channel: none", event.Channel == nullptr && DriverLog.empty());

	// The channel plays another event: nothing.
	event.Channel = &channel;
	channel.Event = &other;
	event.ReleaseChannel();
	Check("release channel: another event's", event.Channel == &channel && DriverLog.empty());

	// Flag 2 and a playing channel: halted (lock, stop, unlock, callback),
	// then flag 0x10 cleared between lock and unlock; everything forgotten.
	channel.Event = &event;
	channel.Flags = 0x11;
	channel.Callback = LogHalted;
	channel.unknown_B4 = 1;
	channel.unknown_B8 = 2;
	channel.unknown_90 = 3;
	channel.unknown_94 = 4;
	channel.unknown_98 = 5;
	channel.unknown_9C = 6;
	channel.unknown_168 = 7;
	event.Flags = 2;
	event.ReleaseChannel();
	Check("release channel: halted", DriverLog == "LSUCLU" && channel.Flags == 1 && channel.unknown_168 == 0);
	Check("release channel: forgotten", event.Channel == nullptr && channel.Event == nullptr
		&& channel.Callback == nullptr && channel.unknown_B4 == 0 && channel.unknown_B8 == 0
		&& channel.unknown_90 == 0 && channel.unknown_94 == 4 && channel.unknown_98 == 0 && channel.unknown_9C == 0);

	// Without flag 2: no halt.
	DriverLog.clear();
	event.Channel = &channel;
	channel.Event = &event;
	channel.Flags = 0x10;
	event.Flags = 0;
	event.ReleaseChannel();
	Check("release channel: not halted", DriverLog == "LU" && channel.Flags == 0 && event.Channel == nullptr);
	DriverLog.clear();
}

void TestReleaseSamples()
{
	AudioEventTag event;
	AudioSampleTag one;
	AudioSampleTag two;
	one.UseCount = 2;
	two.UseCount = 0;
	event.Samples[0] = &one;
	event.Samples[1] = &two;
	event.Samples[2] = &one; // past the count: kept
	event.SampleCount = 2;
	event.ReleaseSamples();
	Check("release samples", one.UseCount == 1 && two.UseCount == 0 && event.Samples[0] == nullptr
		&& event.Samples[1] == nullptr && event.Samples[2] == &one && event.SampleCount == 0);
	event.SampleCount = -3;
	event.ReleaseSamples();
	Check("release samples: none", event.SampleCount == 0 && event.Samples[2] == &one);
}

// --- the driver ---------------------------------------------------------------

void * createdRoutine = nullptr;
void * createdParameter = nullptr;
unsigned createdStack = 0;
unsigned createdFlags = 0;
int threadCreates = 0;
void * threadResult = nullptr;
// The system made no thread (CreateThread's null): the host's default,
// a handler on Windows, where the default makes a real one.
void * NoThread(unsigned, unsigned (*)(void *), void *, unsigned, unsigned *)
{
	return nullptr;
}

void * CreateThread(unsigned stackSize, unsigned (*routine)(void *), void * parameter, unsigned flags, unsigned * id)
{
	++threadCreates;
	createdStack = stackSize;
	createdRoutine = reinterpret_cast<void *>(routine);
	createdParameter = parameter;
	createdFlags = flags;
	*id = 77;
	return threadResult;
}
int priorityAsked = 0;
int SetPriority(void *, int priority)
{
	priorityAsked = priority;
	return 0; // fails: logged, dropped
}
std::string ThreadLog;
unsigned WaitThread(void * thread, unsigned milliseconds)
{
	ThreadLog += "wait " + std::to_string(reinterpret_cast<std::uintptr_t>(thread)) + " " + std::to_string(milliseconds) + ";";
	return 0;
}
int CloseThread(void * thread)
{
	ThreadLog += "close " + std::to_string(reinterpret_cast<std::uintptr_t>(thread)) + ";";
	return 1;
}

FakeSound * soundToMake = nullptr;
int MakeSound(void const * guid, Platform::IDirectSound ** object, void * outer)
{
	if (guid != nullptr || outer != nullptr) {
		return -1;
	}
	*object = soundToMake;
	return 0;
}

void TestOpenClose()
{
	using namespace DirectSoundDriver;
	// The driver node Audio::OpenDriver hands over (0x60 bytes).
	static AudioDriverNodeTag device;
	void * const savedWindow = Game::hWnd;
	Game::hWnd = &device;

#ifndef _WIN32
	// No DirectSound (the host's stand-in; Windows makes the real one:
	// wave 28e): Failed, the node untouched.
	Check("open: no DirectSound", Open(&device) == Failed && device.Opened == 0 && Platform::DirectSound == nullptr);
#endif

	FakeSound sound;
	soundToMake = &sound;
	Platform::DirectSoundCreateHandler = MakeSound;
	// No thread made: Failed, though the object stays and the block was
	// set up.
	Platform::ThreadCreateHandler = NoThread;
	ThreadBlock.Interval = 5;
	ThreadBlock.Stopped = 9;
	ThreadUsers = 4;
	Check("open: no thread", Open(&device) == Failed && Platform::DirectSound == &sound && device.Opened == 1
		&& sound.Calls == std::vector<std::string>{"level"} && sound.Window == &device
		&& sound.Level == Platform::DSSCL_PRIORITY && ThreadBlock.Interval == 0x21 && ThreadBlock.Stopped == 0
		&& ThreadUsers == 0 && ThreadRunning == 0 && ThreadHandle == nullptr);

	// A thread: started on the block, one user, running, priority 15
	// asked (its failure only logged).
	Platform::ThreadCreateHandler = CreateThread;
	Platform::ThreadPriorityHandler = SetPriority;
	Platform::ThreadWaitHandler = WaitThread;
	Platform::ThreadCloseHandler = CloseThread;
	threadResult = reinterpret_cast<void *>(0x1234);
	Check("open: thread", Open(&device) == 0 && threadCreates == 1 && createdStack == 0x1000
		&& createdRoutine == reinterpret_cast<void *>(&SoundThread) && createdParameter == &ThreadBlock
		&& createdFlags == 0 && ThreadId == 77 && ThreadHandle == threadResult && ThreadUsers == 1
		&& ThreadRunning == 1 && priorityAsked == 15);
	// Again: one more user, no new thread.
	Check("open: second user", Open(&device) == 0 && threadCreates == 1 && ThreadUsers == 2);

	// Close: the object released; one user less.
	Close();
	Check("close: one user left", sound.Releases == 1 && Platform::DirectSound == nullptr && ThreadUsers == 1
		&& ThreadRunning == 1 && ThreadBlock.StopRequest == 0 && ThreadLog.empty());
	// The last user: stop asked, waited for (the thread said it stopped),
	// handle closed.
	ThreadBlock.Stopped = 1;
	Close();
	Check("close: thread ended", sound.Releases == 1 && ThreadUsers == 0 && ThreadRunning == 0
		&& ThreadBlock.StopRequest == 1 && ThreadLog == "wait 4660 5000;close 4660;");
	// No thread: only the object (none now).
	ThreadLog.clear();
	Close();
	Check("close: nothing", ThreadLog.empty());
	// A count gone below zero is held to zero, which ends the thread.
	ThreadRunning = 1;
	ThreadUsers = 0;
	Close();
	Check("close: count held to zero", ThreadUsers == 0 && ThreadRunning == 0 && ThreadLog == "wait 4660 5000;close 4660;");

	Platform::DirectSoundCreateHandler = nullptr;
	Platform::ThreadCreateHandler = nullptr;
	Platform::ThreadPriorityHandler = nullptr;
	Platform::ThreadWaitHandler = nullptr;
	Platform::ThreadCloseHandler = nullptr;
	ThreadBlock = ThreadBlockTag{};
	ThreadHandle = nullptr;
	ThreadId = 0;
	Game::hWnd = savedWindow;
}

void TestStartStopDevice()
{
	using namespace DirectSoundDriver;
	static AudioDeviceTag device;
	device.Channels.InitHead();
	device.Format.SampleRate = 44100;
	device.Format.NumChannels = 2;
	device.Format.BytesPerSample = 2;
	FakeSound sound;
	Platform::DirectSound = &sound;

	// The primary buffer cannot be made: Failed, none kept; the timing and
	// MixDevice are set already, +0x1D8 is not.
	sound.CreateResult = -5;
	Check("start: no buffer", StartDevice(&device) == Failed && Platform::PrimaryBuffer == nullptr
		&& device.unknown_F4 == 100 && MixDevice == &device && device.unknown_1D8 == 0
		&& device.Timing.Expected == 0x21 && device.Timing.Threshold == 0x420 && device.Timing.PeakLimit == 0xC60);
	Check("start: the description", sound.Desc.Size == 0x14 && sound.Desc.Flags == Platform::DSBCAPS_PRIMARYBUFFER
		&& sound.Desc.BufferBytes == 0 && sound.Desc.Reserved == 0 && sound.Desc.Format == nullptr
		&& sound.Calls == std::vector<std::string>{"create"});

	// Made: the device's format (block 2 x 2 = 4, 176,400 a second, 16
	// bits), the capabilities asked for, played looping.
	sound.Calls.clear();
	sound.CreateResult = 0;
	sound.Made.SetFormatResult = -1; // logged only
	device.unknown_1E0 = 9;
	Check("start: started", StartDevice(&device) == 0 && Platform::PrimaryBuffer == &sound.Made
		&& sound.Calls == std::vector<std::string>{"create", "caps"} && sound.CapsSize == 0x60
		&& sound.Made.Calls == std::vector<std::string>{"format", "play 0 0 1"}
		&& SameFormat(sound.Made.Format, 1, 2, 44100, 176400, 4, 16)
		&& device.unknown_1D8 == 4 && device.unknown_1DC == 8 && device.unknown_1E0 == 0);

	// Stop: MixDevice forgotten, the buffer stopped and released.
	sound.Made.Calls.clear();
	StopDevice();
	Check("stop device", MixDevice == nullptr && Platform::PrimaryBuffer == nullptr
		&& sound.Made.Calls == std::vector<std::string>{"stop", "release"});
	StopDevice();
	Check("stop device: nothing", sound.Made.Releases == 1);
	Platform::DirectSound = nullptr;
}

void SetLevel(VolumeStruct & level, int whole)
{
	level.Current = static_cast<int>(static_cast<unsigned>(whole) << 16);
}

void TestChannels()
{
	using namespace DirectSoundDriver;
	static AudioDeviceTag device;
	device.Channels.InitHead();
	device.Format.SampleRate = 22050;
	device.Format.NumChannels = 1;
	device.Format.BytesPerSample = 2;
	AudioChannelTag channel;
	channel.Device = &device;

	Check("open channel", OpenChannel(&channel) == 0 && channel.DriverData != nullptr);
	DirectSoundChannelTag * const state = static_cast<DirectSoundChannelTag *>(channel.DriverData);
	Check("open channel: state", state->Channel == &channel && state->Buffer == nullptr
		&& state->DecodeBuffer == nullptr && state->BlockBuffer == nullptr && channel.ChunkTime == 0x108
		&& channel.AheadTime == 0x420 && channel.FormatChanged == 1 && channel.Format.SampleRate == 22050
		&& channel.Format.BytesPerSample == 2);

	// Without a buffer.
	Check("channel: pause without a buffer", PauseChannel(&channel) == 0);
	Check("channel: resume without a buffer", ResumeChannel(&channel) == Failed);
	Check("channel: status without a buffer", IsChannelPlaying(&channel) == 0);
	static int finished = 0;
	channel.FinishedHandler = [](AudioChannelTag *) {
		++finished;
		return 5;
	};
	channel.Flags = 0;
	Check("channel: stop, not playing", StopChannel(&channel) == 0 && finished == 0);
	channel.Flags = 1;
	Check("channel: stop without a buffer", StopChannel(&channel) == 0 && finished == 1);

	FakeBuffer buffer;
	state->Buffer = &buffer;
	channel.Flags = 4;
	Check("channel: stop paused", StopChannel(&channel) == 0 && finished == 2
		&& buffer.Calls == std::vector<std::string>{"stop"});
	channel.FinishedHandler = nullptr;
	channel.Flags = 1;
	Check("channel: stop without a handler", StopChannel(&channel) == 0 && finished == 2 && buffer.Calls.size() == 2);
	buffer.Calls.clear();
	Check("channel: pause", PauseChannel(&channel) == 0 && buffer.Calls == std::vector<std::string>{"stop"});
	buffer.Calls.clear();
	Check("channel: resume", ResumeChannel(&channel) == 0 && buffer.Calls == std::vector<std::string>{"play 0 0 1"});
	buffer.PlayResult = 7;
	Check("channel: resume fails", ResumeChannel(&channel) == Failed);
	buffer.Status = 3;
	Check("channel: playing", IsChannelPlaying(&channel) == 1);
	buffer.Status = 2;
	Check("channel: lost, not playing", IsChannelPlaying(&channel) == 0);
	buffer.Status = 1;
	buffer.StatusResult = -1;
	Check("channel: status fails", IsChannelPlaying(&channel) == 0);

	// Levels: volume 0x2000 -> 50 -> -1000; panning 0x1000 -> 50 - 100 =
	// -50 -> entry 50 = -1000; the middle level 50 of 22,050 -> 11,025.
	buffer.Calls.clear();
	SetLevel(channel.Mixed.Volume, 0x2000);
	SetLevel(channel.Mixed.Pan, 0x1000);
	SetLevel(channel.Mixed.unknown_28, 50);
	Check("levels", SetChannelLevels(&channel) == 0 && buffer.Volume == -1000 && buffer.Pan == -1000
		&& buffer.Frequency == 11025 && buffer.Calls == std::vector<std::string>{"volume", "pan", "frequency"});
	// Full volume, panned right 0x3000 -> 150 - 100 = 50 -> -(entry 50) =
	// 1000; centred 0x2000 -> 0 -> -(entry 100) = 0; full right 0x4000 ->
	// 100 -> -(entry 0) = 10,000; full left 0 -> -100 -> entry 0.
	SetLevel(channel.Mixed.Volume, 0x4000);
	SetLevel(channel.Mixed.Pan, 0x3000);
	SetChannelLevels(&channel);
	Check("levels: right", buffer.Volume == 0 && buffer.Pan == 1000);
	SetLevel(channel.Mixed.Pan, 0x2000);
	SetChannelLevels(&channel);
	Check("levels: centre", buffer.Pan == 0);
	SetLevel(channel.Mixed.Pan, 0x4000);
	SetLevel(channel.Mixed.Volume, 0);
	SetChannelLevels(&channel);
	Check("levels: full right, silent", buffer.Pan == 10000 && buffer.Volume == -10000);
	SetLevel(channel.Mixed.Pan, 0);
	SetChannelLevels(&channel);
	Check("levels: full left", buffer.Pan == -10000);
	// 0x2001 x 100 >> 14 = 50 (cut); 0x2001 x 200 >> 14 = 100 -> 0.
	SetLevel(channel.Mixed.Volume, 0x2001);
	SetLevel(channel.Mixed.Pan, 0x2001);
	SetChannelLevels(&channel);
	Check("levels: cut", buffer.Volume == -1000 && buffer.Pan == 0);

	Check("again: not supported", Again(&channel) == Failed);
	Check("lock and unlock", Lock(&channel) == 0 && Unlock(&channel) == 0);

	// Close: the decode buffers freed, the buffer released, the state gone.
	state->DecodeBuffer = std::malloc(8);
	state->DecodeCapacity = 8;
	state->BlockBuffer = std::malloc(4);
	state->BlockCapacity = 4;
	buffer.Calls.clear();
	Check("close channel", CloseChannel(&channel) == 0 && channel.DriverData == nullptr
		&& buffer.Calls == std::vector<std::string>{"release"});
	Check("close channel: nothing", CloseChannel(&channel) == 0);
}

void TestDecoders()
{
	using namespace DirectSoundDriver;
	unsigned char in[5] = {1, 2, 3, 4, 5};
	unsigned char out[5] = {};
	int inSize = 5;
	int outSize = 3;
	Check("copy: the smaller", CopyDecode(nullptr, out, &inSize, in, &outSize) == 1 && inSize == 3 && outSize == 3
		&& out[0] == 1 && out[2] == 3 && out[3] == 0);
	inSize = 2;
	outSize = 4;
	Check("copy: input shorter", CopyDecode(nullptr, out + 3, &inSize, in + 3, &outSize) == 1 && inSize == 2
		&& outSize == 2 && out[3] == 4 && out[4] == 5);
	inSize = 0;
	outSize = 4;
	Check("copy: nothing", CopyDecode(nullptr, out, &inSize, in, &outSize) == 1 && inSize == 0 && outSize == 4);
	if constexpr (Fixes::Enabled) {
		// FIX DSoundCopyNegativeCount: nothing copied (the executable
		// copies about 4 GB).
		inSize = -1;
		outSize = 4;
		Check("copy: negative", CopyDecode(nullptr, out, &inSize, in, &outSize) == 1 && inSize == -1 && outSize == 4);
	}

	// The model: step 7 at index 0; nibble 7: 7/8 + 7/4 + 7/2 + 7 = 0 + 1 + 3
	// + 7 = 11; index + 8.
	AdpcmStateTag state;
	Check("adpcm: 7", AdpcmStep(7, &state) == 11 && state.Predictor == 11 && state.Index == 8);
	// Step 16 at index 8; nibble 0xF: -(2 + 4 + 8 + 16) = -30 -> -19; index
	// 16.
	Check("adpcm: 0xF", AdpcmStep(0xF, &state) == -19 && state.Predictor == -19 && state.Index == 16);
	// Held high: 0x7FF0 + (32,767 / 8 + 32,767) = 0x7FF0 + 36,862 -> 0x7FFF;
	// index 88 + 2 -> 88.
	state = AdpcmStateTag{0x7FF0, 88};
	Check("adpcm: held high", AdpcmStep(4, &state) == 0x7FFF && state.Predictor == 0x7FFF && state.Index == 88);
	state = AdpcmStateTag{-0x7FF0, 88};
	Check("adpcm: held low", AdpcmStep(0xC, &state) == -0x8000 && state.Predictor == -0x8000 && state.Index == 88);
	// Index below 0 held: nibble 0 at index 0 (step 7: 7/8 = 0).
	state = AdpcmStateTag{5, 0};
	Check("adpcm: index held", AdpcmStep(0, &state) == 5 && state.Index == 0);
	// The answer is the low 16 bits: 0x7FFF fits; a predictor set outside
	// the range by the caller is held first.
	// Quirk: the index table is read with the whole low byte; 16 reads the
	// step table's first entry (7).
	state = AdpcmStateTag{0, 0};
	Check("adpcm: past the index table", AdpcmStep(16, &state) == 0 && state.Index == 7);
	// 0x113: the low byte 0x13 = 19 reads step entry 3 (10); bits 0, 1: 7/8 +
	// 7/4 + 7/2 = 4 (index 0).
	state = AdpcmStateTag{0, 0};
	Check("adpcm: the low byte", AdpcmStep(0x113, &state) == 4 && state.Index == 10);
}

} // namespace

// VERIFIES 0x40A7A0
// VERIFIES 0x40A7C0
// VERIFIES 0x40A850
// VERIFIES 0x40A900
// VERIFIES 0x40A940
// VERIFIES 0x40A950
// VERIFIES 0x402800
// VERIFIES 0x404140
// VERIFIES 0x404D80
// VERIFIES 0x409470
// VERIFIES 0x409FF0
// VERIFIES 0x40A090
// VERIFIES 0x40A210
// VERIFIES 0x40A260
// VERIFIES 0x40A2D0
// VERIFIES 0x40A610
// VERIFIES 0x40A650
// VERIFIES 0x40A670
// VERIFIES 0x40A6A0
// VERIFIES 0x40A6D0
// VERIFIES 0x40A770
// VERIFIES 0x40A780
// VERIFIES 0x40A790
// VERIFIES 0x409D90
// VERIFIES 0x40ACD0
int main()
{
	TestShim();
	TestPrimary();
	TestDecibels();
	TestSetFormat();
	TestReleaseChannel();
	TestReleaseSamples();
	TestOpenClose();
	TestStartStopDevice();
	TestChannels();
	TestDecoders();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w16v audio: all passed\n");
	return 0;
}
