// The movie sound's stream (audio/vqasound.h): the VQA clock and sound
// handler VQAClass hands the library (0x4116A0, 0x411820; with the timer
// 0x4123A0 and the clock without sound 0x412540, none of them ledger
// functions, read from the disassembly), and the handler's opening,
// starting and queueing (wave 17b lower). Expected values by hand from the
// disassembly; decibels through the verified Audio::VolumeToDecibels.
// VERIFIES 0x4116A0
// VERIFIES 0x411820
// VERIFIES 0x411B20
// VERIFIES 0x411DF0
// VERIFIES 0x412000
// VERIFIES 0x4123A0
// VERIFIES 0x412540
#include "audio/audiocontroller.h"
#include "audio/vqasound.h"
#include "game/gameoptionsclass.h"
#include "movie/vqalibrary.h"
#include "platform/dsound.h"
#include "platform/mmtimer.h"
#include "runtime/tickclock.h"

#include <cstdio>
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

struct FakeBuffer : Platform::IDirectSoundBuffer
{
	std::vector<std::string> Calls;
	unsigned char Memory[0x200] = {};
	unsigned Size = 0x200;
	unsigned Status = Platform::DSBSTATUS_PLAYING;
	unsigned PlayCursor = 0;
	int PositionResult = 0;
	int PlayResult = 0;
	int Volume = 1;
	unsigned Position = 99;

	unsigned Release() override
	{
		Calls.push_back("release");
		return 0;
	}
	int GetStatus(unsigned * status) override
	{
		*status = Status;
		return 0;
	}
	int Play(unsigned reserved, unsigned priority, unsigned flags) override
	{
		Calls.push_back("play " + std::to_string(reserved) + " " + std::to_string(priority) + " " + std::to_string(flags));
		return PlayResult;
	}
	int SetFormat(Platform::WaveFormatEx const *) override { return 0; }
	int SetVolume(int volume) override
	{
		Calls.push_back("volume");
		Volume = volume;
		return 0;
	}
	int SetPan(int) override { return 0; }
	int SetFrequency(unsigned) override { return 0; }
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
	int GetCurrentPosition(unsigned * play, unsigned * write) override
	{
		if (PositionResult == 0) {
			*play = PlayCursor;
			*write = PlayCursor;
		}
		return PositionResult;
	}
	int Lock(unsigned offset, unsigned bytes, void ** ptr1, unsigned * bytes1, void ** ptr2, unsigned * bytes2,
		unsigned) override
	{
		Calls.push_back("lock " + std::to_string(offset) + " " + std::to_string(bytes));
		unsigned const first = bytes < Size - offset ? bytes : Size - offset;
		*ptr1 = Memory + offset;
		*bytes1 = first;
		*ptr2 = first < bytes ? Memory : nullptr;
		*bytes2 = bytes - first;
		return 0;
	}
	int SetCurrentPosition(unsigned position) override
	{
		Calls.push_back("position");
		Position = position;
		return 0;
	}
	int Unlock(void *, unsigned bytes1, void *, unsigned bytes2) override
	{
		Calls.push_back("unlock " + std::to_string(bytes1) + " " + std::to_string(bytes2));
		return 0;
	}
	bool Has(std::string const & call) const
	{
		for (std::string const & made : Calls) {
			if (made == call) {
				return true;
			}
		}
		return false;
	}
};

struct FakeSound : Platform::IDirectSound
{
	FakeBuffer * Next = nullptr;
	Platform::BufferDesc Desc;
	Platform::WaveFormatEx Format;
	unsigned CapsFlags = 0;
	unsigned CapsSize = 0;
	int Creates = 0;

	unsigned Release() override { return 0; }
	int CreateSoundBuffer(Platform::BufferDesc const * desc, Platform::IDirectSoundBuffer ** buffer, void *) override
	{
		++Creates;
		Desc = *desc;
		Format = *desc->Format;
		*buffer = Next;
		return Next != nullptr ? 0 : -1;
	}
	int GetCaps(Platform::Caps * caps) override
	{
		CapsSize = caps->Size;
		caps->Words[0] = CapsFlags;
		return 0;
	}
	int SetCooperativeLevel(void *, unsigned) override { return 0; }
};

// The multimedia timer's calls.
unsigned timerAnswer = 7;
unsigned periodAnswer = 0;
struct TimerCall
{
	unsigned Delay = 0;
	unsigned Resolution = 0;
	Platform::TimeCallback Callback = nullptr;
	std::uintptr_t User = 0;
	unsigned Flags = 0;
};
TimerCall timerCall;
std::vector<std::string> timeCalls;

unsigned SetEvent(unsigned delay, unsigned resolution, Platform::TimeCallback callback, std::uintptr_t user, unsigned flags)
{
	timerCall = TimerCall{delay, resolution, callback, user, flags};
	timeCalls.push_back("set");
	return timerAnswer;
}
unsigned KillEvent(unsigned id)
{
	timeCalls.push_back("kill " + std::to_string(id));
	return 0;
}
unsigned BeginPeriod(unsigned period)
{
	timeCalls.push_back("begin " + std::to_string(period));
	return periodAnswer;
}
unsigned EndPeriod(unsigned period)
{
	timeCalls.push_back("end " + std::to_string(period));
	return 0;
}

// The library's callbacks: Fill queues the next of two blocks (handler
// command 5), Release records what it is given.
unsigned char blocks[2][0x100];
int fills = 0;
bool fillQueues = true;
std::vector<void *> released;

int TestFill(VQAHandle * handle)
{
	if (fillQueues) {
		VQASound::Handler(handle, 5, blocks[fills % 2], 0x100);
	}
	++fills;
	return 0;
}
int TestRelease(VQAHandle *, void * buffer)
{
	released.push_back(buffer);
	return 0;
}

VQAAudioFormat Format(unsigned short rate)
{
	VQAAudioFormat format;
	format.Rate = rate;
	format.Channels = 1;
	format.Bits = 16;
	format.Unknown04 = 0x1234;
	format.Fill = &TestFill;
	format.Release = &TestRelease;
	return format;
}

VQAHandle * NewHandle()
{
	VQAHandle * const handle = new VQAHandle();
	handle->Config.Unknown5C = 0x100;
	handle->Config.Volume = 0x55;
	handle->Config.Unknown60 = -1;
	handle->Config.Unknown30 = 15;
	handle->FrameRate = 15;
	handle->Config.SoundLatency = 9;
	handle->AudioRate = 60;
	handle->AudioChannels = 1;
	handle->AudioBits = 16;
	return handle;
}

void Close(VQAHandle * handle)
{
	VQASound::Handler(handle, 3, nullptr, 0);
}

void TestOpen(FakeSound & sound)
{
	VQASoundStream & stream = VQASound::Stream;
	VQAHandle * const handle = NewHandle();
	VQAAudioFormat format = Format(22050);

	// No device: -13, nothing opened.
	AudioDeviceTag * const savedDevice = Audio::Device;
	Audio::Device = nullptr;
	Check("open: no device", VQASound::Handler(handle, 2, &format, 0x10) == -13 && !stream.IsOpen);
	Audio::Device = savedDevice;
	Check("open: a format not 0x10 bytes", VQASound::Handler(handle, 2, &format, 0x18) == -13 && !stream.IsOpen);

	timeCalls.clear();
	stream.Busy = 5; // cleared by the opening
	handle->SoundStream = 7; // the entry's index: 0
	Check("open: -1 with a timer", VQASound::Handler(handle, 2, &format, 0x10) == -1);
	Check("open: the handle's +0x34 index", handle->SoundStream == 0);
	Check("open: open, the handle's volume", stream.IsOpen && stream.Volume == 0x55 && stream.Busy == 0);
	Check("open: the format's rate (frames a second the header's)", stream.Rate == 22050);
	Check("open: channels, bits, +0x04", stream.Channels == 1 && stream.Bits == 16 && stream.Unknown24 == 0x1234);
	Check("open: the callbacks kept", VQASound::Fill == &TestFill && VQASound::Release == &TestRelease);
	Check("open: caps asked, a real card: no latency", sound.CapsSize == 0x60 && handle->Config.SoundLatency == 0);
	Check("open: a 16 ms period, a periodic 16 ms timer", timeCalls.size() == 2 && timeCalls[0] == "begin 16"
		&& timerCall.Delay == 16 && timerCall.Resolution == 1 && timerCall.Callback == &VQASound::TimerTick
		&& timerCall.User == reinterpret_cast<std::uintptr_t>(handle) && timerCall.Flags == Platform::TIME_PERIODIC
		&& stream.TimerId == 7);
	Check("open: open already, -13", VQASound::Handler(handle, 2, &format, 0x10) == -13);

	// Closing: the timer stopped, the period given back, closed.
	timeCalls.clear();
	Check("close: -1", VQASound::Handler(handle, 3, nullptr, 0) == -1);
	Check("close: the timer and the period", timeCalls.size() == 2 && timeCalls[0] == "kill 7" && timeCalls[1] == "end 16"
		&& stream.TimerId == 0 && !stream.IsOpen);
	timeCalls.clear();
	Check("close: closed already, nothing", VQASound::Handler(handle, 3, nullptr, 0) == -1 && timeCalls.empty());

	// The rate scaled by the frames a second; an emulated card keeps the
	// latency.
	handle->Config.Unknown30 = 30;
	handle->Config.SoundLatency = 9;
	sound.CapsFlags = 0x20;
	VQASound::Handler(handle, 2, &format, 0x10);
	Check("open: the rate times 30 over 15", stream.Rate == 44100);
	Check("open: emulated, the latency kept", handle->Config.SoundLatency == 9);
	Close(handle);
	sound.CapsFlags = 0;
	handle->Config.Unknown60 = 11025;
	VQASound::Handler(handle, 2, &format, 0x10);
	Check("open: the configuration's rate first", stream.Rate == 11025);
	Close(handle);
	handle->Config.Unknown60 = -1;
	handle->Config.Unknown30 = 15;

	// No timer: -13, the stream left open (quirk kept).
	timerAnswer = 0;
	Check("open: no timer, -13", VQASound::Handler(handle, 2, &format, 0x10) == -13 && stream.IsOpen);
	Close(handle);
	timerAnswer = 7;
	// A period it cannot give: -13 before the timer.
	periodAnswer = Platform::TIMERR_NOCANDO;
	timeCalls.clear();
	Check("open: no period, -13", VQASound::Handler(handle, 2, &format, 0x10) == -13 && timeCalls.size() == 1);
	periodAnswer = 0;
	Close(handle);

	// Command 1: the clock without sound at 60 a second.
	handle->Config.Timer = nullptr;
	handle->Config.TimerRate = 0;
	Check("no sound: -1", VQASound::Handler(handle, 1, nullptr, 0) == -1);
	Check("no sound: the system clock at 60", handle->Config.Timer == &VQASound::NoSoundClock && handle->Config.TimerRate == 60);
	unsigned const before = TickClock::Ticks();
	unsigned const ticks = VQASound::NoSoundClock(nullptr);
	unsigned const after = TickClock::Ticks();
	Check("no sound: the tick clock", ticks >= before && ticks <= after);
	Check("other commands: -1", VQASound::Handler(handle, 0, nullptr, 0) == -1 && VQASound::Handler(handle, 9, nullptr, 0) == -1);
	delete handle;
}

void TestPlay(FakeSound & sound)
{
	VQASoundStream & stream = VQASound::Stream;
	VQAHandle * const handle = NewHandle();
	VQAAudioFormat format = Format(22050);
	GameOptionsClass::Instance.VoiceVolume = 0.5f;
	int const decibels = Audio::VolumeToDecibels(127);
	for (int i = 0; i < 0x100; ++i) {
		blocks[0][i] = static_cast<unsigned char>(i);
		blocks[1][i] = static_cast<unsigned char>(0xFF - i);
	}

	VQASound::Handler(handle, 2, &format, 0x10);
	FakeBuffer * const buffer = new FakeBuffer();
	sound.Next = buffer;
	fills = 0;
	Check("start: -1", VQASound::Handler(handle, 4, nullptr, 0) == -1);
	Check("start: the buffer of two slots", sound.Desc.Size == 0x14 && sound.Desc.Flags == 0x100E0
		&& sound.Desc.BufferBytes == 0x200 && stream.BufferSize == 0x200 && stream.Buffer == buffer);
	Check("start: PCM in the stream's format", sound.Format.FormatTag == 1 && sound.Format.Channels == 1
		&& sound.Format.SamplesPerSec == 22050 && sound.Format.BitsPerSample == 16 && sound.Format.BlockAlign == 2
		&& sound.Format.AvgBytesPerSec == 44100 && sound.Format.ExtraSize == 0);
	Check("start: filled twice: both slots queued and written", fills == 2 && stream.SlotFull[0] == 1
		&& stream.SlotFull[1] == 1 && std::memcmp(buffer->Memory, blocks[0], 0x100) == 0
		&& std::memcmp(buffer->Memory + 0x100, blocks[1], 0x100) == 0);
	Check("start: the write place round to the start, the last write the second slot", stream.WritePos == 0
		&& stream.LastWrite == 0x100 && stream.QueueSlot == 0);
	Check("start: the cursor at the start, the volume, played looping", buffer->Position == 0
		&& stream.Volume == 127 && buffer->Volume == decibels && buffer->Calls.back() == "play 0 0 1");
	Check("start: counters cleared", stream.PlaySlot == 0 && stream.SlotsPlayed == 0);

	// Queue: a full slot refuses; no data refuses.
	Check("queue: no data", VQASound::Queue(handle, nullptr, 0x100) == -13);
	Check("queue: no size", VQASound::Queue(handle, blocks[0], 0) == -13);
	Check("queue: the slot still full", VQASound::Queue(handle, blocks[0], 0x100) == -13);

	// The clock: two slots played, one silent; a slot written: the cursor
	// counts whole. (0x200 + 0x40 - 0x100) bytes = 160 samples = 160 60ths
	// at 60 a second, less the latency 9.
	handle->Config.SoundLatency = 9;
	handle->Unknown38 = 1;
	stream.SlotsPlayed = 2;
	buffer->PlayCursor = 0x40;
	stream.LastBytes = 0;
	unsigned const time = VQASound::Clock(handle);
	Check("clock: the bytes played", time == 151 && stream.Time == 151 && stream.LastBytes == 0x140);
	// The same place: the last answer moved on by the ticks since.
	stream.StartTicks = TickClock::Ticks() - 1000;
	stream.LastTicks = 400;
	unsigned const moved = VQASound::Clock(handle);
	Check("clock: the same place, moved by the ticks", moved >= 751 && moved <= 760 && stream.LastTicks >= 1000
		&& stream.LastTicks <= 1009 && stream.LastBytes == 0x140);
	// Earlier ticks: unchanged.
	stream.LastTicks = 0xFFFFFFF0u;
	Check("clock: no ticks gone, the last answer", VQASound::Clock(handle) == moved);
	// More silence than sound: 0.
	handle->Unknown38 = 10;
	Check("clock: silence beyond the sound, 0", VQASound::Clock(handle) == 0 && stream.LastBytes == 0);
	handle->Unknown38 = 0;
	// Nothing written yet: the cursor past the half counts from the half,
	// before it the whole slot... once something has played.
	stream.LastWrite = 0;
	stream.SlotsPlayed = 0;
	buffer->PlayCursor = 0x180;
	Check("clock: no slot written, past the half", VQASound::Clock(handle) == 64 - 9); // 0x80 bytes, 64 samples
	buffer->PlayCursor = 0x40;
	stream.LastBytes = 0;
	Check("clock: before the half, nothing played: 0", VQASound::Clock(handle) == 0);
	stream.SlotsPlayed = 1;
	Check("clock: before the half after a slot: slot, cursor and half", VQASound::Clock(handle) == 0x240 / 2 - 9);
	// The latency larger than the time: 0.
	handle->Config.SoundLatency = 10000;
	stream.LastBytes = 0;
	Check("clock: under the latency, 0", VQASound::Clock(handle) == 0);
	handle->Config.SoundLatency = 9;
	// A failed cursor read counts the slots alone.
	buffer->PositionResult = -1;
	stream.LastBytes = 0;
	Check("clock: no cursor, the slots", VQASound::Clock(handle) == 0x100 / 2 - 9);
	buffer->PositionResult = 0;

	// Pause: the buffer stopped, the clock frozen; resume moves the start.
	buffer->Calls.clear();
	stream.Time = 33;
	Check("pause: -1", VQASound::Handler(handle, 6, nullptr, 0) == -1);
	Check("pause: stopped, flagged", buffer->Has("stop") && (stream.Flags & 1) != 0);
	Check("pause: the clock frozen", VQASound::Clock(handle) == 33);
	buffer->PlayResult = -5;
	Check("resume: a failed play, -13, still paused", VQASound::Handler(handle, 8, nullptr, 0) == -13 && (stream.Flags & 1) != 0);
	buffer->PlayResult = 0;
	stream.LastTicks = 100;
	unsigned const early = TickClock::Ticks();
	Check("resume: -1", VQASound::Handler(handle, 4, nullptr, 0) == -1); // Start on a paused stream resumes
	unsigned const late = TickClock::Ticks();
	Check("resume: unflagged, the start moved by the play time", (stream.Flags & 1) == 0
		&& stream.StartTicks + 100 >= early && stream.StartTicks + 100 <= late && buffer->Calls.back() == "play 0 0 1");
	Check("resume: the same buffer", stream.Buffer == buffer && sound.Creates == 1);

	// The timer: not this stream's timer, nothing.
	released.clear();
	fills = 0;
	fillQueues = false;
	stream.WritePos = 0x100;
	buffer->PlayCursor = 0x40;
	VQASound::TimerTick(99, 0, reinterpret_cast<std::uintptr_t>(handle), 0, 0);
	Check("timer: another id, nothing", released.empty() && fills == 0);
	// Not playing: nothing.
	buffer->Status = 0;
	VQASound::TimerTick(7, 0, reinterpret_cast<std::uintptr_t>(handle), 0, 0);
	Check("timer: not playing, nothing", released.empty());
	buffer->Status = 4; // looping
	// The cursor behind the write place: slot 0 played.
	stream.SlotFull[0] = 1;
	stream.SlotFull[1] = 1;
	stream.SlotData[0] = blocks[0];
	stream.PlaySlot = 0;
	stream.SlotsPlayed = 0;
	VQASound::TimerTick(7, 0, reinterpret_cast<std::uintptr_t>(handle), 0, 0);
	Check("timer: a slot played: released, counted, emptied, refilled", released.size() == 1 && released[0] == blocks[0]
		&& stream.SlotsPlayed == 1 && stream.SlotFull[0] == 0 && fills == 1);
	Check("timer: the next slot full, it plays", stream.PlaySlot == 1 && stream.Busy == 0);
	// The cursor ahead of the write place in the first half: nothing.
	buffer->PlayCursor = 0x140;
	stream.WritePos = 0x100;
	VQASound::TimerTick(7, 0, reinterpret_cast<std::uintptr_t>(handle), 0, 0);
	Check("timer: ahead in the first half... not yet", released.size() == 1);
	// Past the half with the write place at 0: slot 1 played; the next
	// (0) is empty, so slot 1 stays the one playing.
	stream.WritePos = 0;
	VQASound::TimerTick(7, 0, reinterpret_cast<std::uintptr_t>(handle), 0, 0);
	Check("timer: past the half, write place 0: played", released.size() == 2 && stream.SlotFull[1] == 0
		&& stream.PlaySlot == 1 && stream.SlotsPlayed == 2);
	// Running already (the guard) or paused: nothing.
	stream.Busy = 1;
	VQASound::TimerTick(7, 0, reinterpret_cast<std::uintptr_t>(handle), 0, 0);
	Check("timer: running already, nothing", released.size() == 2 && stream.Busy == 1);
	stream.Busy = 0;
	stream.Flags |= 1;
	VQASound::TimerTick(7, 0, reinterpret_cast<std::uintptr_t>(handle), 0, 0);
	Check("timer: paused, nothing", released.size() == 2);
	stream.Flags &= ~1u;
	// A lost buffer: restored, stopped, rewound, refilled and played again.
	buffer->Calls.clear();
	buffer->PositionResult = static_cast<int>(0x88780096u);
	stream.WritePos = 0x100;
	stream.LastWrite = 0x80;
	stream.PlaySlot = 0;
	VQASound::TimerTick(7, 0, reinterpret_cast<std::uintptr_t>(handle), 0, 0);
	Check("timer: lost: restored, stopped, rewound", buffer->Calls.size() >= 4 && buffer->Calls[0] == "restore"
		&& buffer->Calls[1] == "stop" && buffer->Calls[2] == "position" && stream.WritePos == 0 && stream.LastWrite == 0);
	Check("timer: lost: a slot played and the buffer played again", released.size() == 3
		&& buffer->Calls.back() == "play 0 0 1");
	buffer->PositionResult = 0;
	fillQueues = true;

	// Queue with the volume to set again (127 is not 0.5 times 256) and a
	// write that wraps: the wrapped part copies the data's start again.
	stream.SlotFull[0] = 0;
	stream.QueueSlot = 0;
	stream.WritePos = 0x180;
	buffer->Calls.clear();
	std::memset(buffer->Memory, 0, sizeof(buffer->Memory));
	Check("queue: -1", VQASound::Queue(handle, blocks[1], 0x100) == -1);
	Check("queue: the volume set again", buffer->Has("volume") && stream.Volume == 127);
	Check("queue: locked a slot at the write place", buffer->Has("lock 384 256") && buffer->Has("unlock 128 128"));
	Check("queue: the first part", std::memcmp(buffer->Memory + 0x180, blocks[1], 0x80) == 0);
	Check("queue: the wrapped part from the data's start", std::memcmp(buffer->Memory, blocks[1], 0x80) == 0);
	Check("queue: the write place past the end: 0", stream.WritePos == 0 && stream.LastWrite == 0x180);
	Check("queue: the slot taken, the next one next", stream.SlotFull[0] == 1 && stream.SlotData[0] == blocks[1]
		&& stream.SlotSize[0] == 0x100 && stream.QueueSlot == 1);

	// Stop (7): the buffer let go, the slots emptied.
	buffer->Calls.clear();
	Check("stop: -1", VQASound::Handler(handle, 7, nullptr, 0) == -1);
	Check("stop: stopped and released", buffer->Calls.size() == 2 && buffer->Calls[0] == "stop" && buffer->Calls[1] == "release");
	Check("stop: no buffer, slots empty", stream.Buffer == nullptr && stream.SlotFull[0] == 0 && stream.SlotFull[1] == 0
		&& stream.QueueSlot == 0 && stream.PlaySlot == 0);
	// Without a buffer: queue keeps the slot, writes nothing; resume -13.
	Check("queue without a buffer: the slot taken", VQASound::Queue(handle, blocks[0], 0x40) == -1
		&& stream.SlotFull[0] == 1 && stream.QueueSlot == 1);
	stream.Flags |= 1;
	Check("resume without a buffer: -13", VQASound::Handler(handle, 8, nullptr, 0) == -13);
	stream.Flags &= ~1u;
	// Start without a buffer made: -13.
	sound.Next = nullptr;
	Check("start: no buffer made, -13", VQASound::Handler(handle, 4, nullptr, 0) == -13 && stream.Buffer == nullptr);

	// Close with a buffer: released first.
	FakeBuffer * const second = new FakeBuffer();
	sound.Next = second;
	VQASound::Handler(handle, 4, nullptr, 0);
	second->Calls.clear();
	Close(handle);
	Check("close: the buffer released", second->Calls.size() == 2 && second->Calls[1] == "release"
		&& stream.Buffer == nullptr && !stream.IsOpen);
	delete second;
	delete buffer;
	delete handle;
	GameOptionsClass::Instance.VoiceVolume = 0.0f;
}

} // namespace

int main()
{
	int device = 0;
	Audio::Device = reinterpret_cast<AudioDeviceTag *>(&device);
	FakeSound sound;
	Platform::DirectSound = &sound;
	Platform::TimeSetEventHandler = &SetEvent;
	Platform::TimeKillEventHandler = &KillEvent;
	Platform::TimeBeginPeriodHandler = &BeginPeriod;
	Platform::TimeEndPeriodHandler = &EndPeriod;
	TestOpen(sound);
	TestPlay(sound);
	Platform::DirectSound = nullptr;
	Audio::Device = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
