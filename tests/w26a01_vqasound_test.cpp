// The movie sound handler's commands out of line (wave 26, batch A01):
// close, pause, resume and stop with a handle, and the stream paused and
// resumed without one. The buffer records what it is asked; the timer's
// kill and the period's end are recorded through their handlers. Expected
// values by hand from the disassembly.
// VERIFIES 0x411CE0
// VERIFIES 0x412230
// VERIFIES 0x412280
// VERIFIES 0x412320
// VERIFIES 0x412550
// VERIFIES 0x4125A0
#include "audio/vqasound.h"
#include "movie/vqalibrary.h"
#include "platform/dsound.h"
#include "platform/mmtimer.h"
#include "runtime/tickclock.h"

#include <cstdio>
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

std::vector<std::string> Calls;

struct FakeBuffer : Platform::IDirectSoundBuffer
{
	int PlayResult = 0;
	unsigned Release() override
	{
		Calls.push_back("release");
		return 0;
	}
	int GetStatus(unsigned * status) override
	{
		*status = 0;
		return 0;
	}
	int Play(unsigned reserved, unsigned priority, unsigned flags) override
	{
		Calls.push_back("play " + std::to_string(reserved) + " " + std::to_string(priority) + " " + std::to_string(flags));
		return PlayResult;
	}
	int SetFormat(Platform::WaveFormatEx const *) override { return 0; }
	int SetVolume(int) override { return 0; }
	int SetPan(int) override { return 0; }
	int SetFrequency(unsigned) override { return 0; }
	int Stop() override
	{
		Calls.push_back("stop");
		return 0;
	}
	int Restore() override { return 0; }
};

unsigned KillEvent(unsigned id)
{
	Calls.push_back("kill " + std::to_string(id));
	return 0;
}

unsigned EndPeriod(unsigned period)
{
	Calls.push_back("end " + std::to_string(period));
	return 0;
}

bool Is(std::vector<std::string> const & expected)
{
	bool const same = Calls == expected;
	Calls.clear();
	return same;
}

void Fill(VQASoundStream & stream, FakeBuffer * buffer)
{
	stream.Buffer = buffer;
	stream.QueueSlot = 1;
	stream.PlaySlot = 1;
	stream.SlotFull[0] = 1;
	stream.SlotFull[1] = 1;
}

bool Emptied(VQASoundStream const & stream)
{
	return stream.Buffer == nullptr && stream.QueueSlot == 0 && stream.PlaySlot == 0 && stream.SlotFull[0] == 0
		&& stream.SlotFull[1] == 0;
}

void TestCommands()
{
	VQAHandle * const handle = new VQAHandle();
	VQASoundStream & stream = VQASound::Stream;
	FakeBuffer buffer;

	// Stop (command 7): the buffer stopped, released, the slots emptied.
	Fill(stream, &buffer);
	Check("stop: -1", VQASound::Stop(handle) == -1);
	Check("stop: stopped and released", Is({"stop", "release"}) && Emptied(stream));
	Check("stop: no buffer, nothing", VQASound::Stop(handle) == -1 && Is({}));

	// Pause (command 6): the flag is set even without an open stream.
	stream.IsOpen = true;
	stream.Buffer = &buffer;
	stream.Flags = 0;
	Check("pause: -1", VQASound::Pause(handle) == -1);
	Check("pause: stopped, flagged", Is({"stop"}) && stream.Flags == 1);
	stream.IsOpen = false;
	stream.Flags = 2;
	Check("pause: closed, flagged only", VQASound::Pause(handle) == -1 && Is({}) && stream.Flags == 3);

	// Resume (command 8).
	stream.Flags = 3;
	Check("resume: closed, -13", VQASound::Resume(handle) == -13 && Is({}) && stream.Flags == 3);
	stream.IsOpen = true;
	stream.Buffer = nullptr;
	Check("resume: no buffer, -13", VQASound::Resume(handle) == -13 && Is({}));
	stream.Buffer = &buffer;
	buffer.PlayResult = 1;
	Check("resume: Play fails, -13", VQASound::Resume(handle) == -13 && Is({"play 0 0 1"}) && stream.Flags == 3);
	buffer.PlayResult = 0;
	stream.LastTicks = 7;
	stream.StartTicks = 0x12345;
	unsigned const before = TickClock::Ticks();
	int const resumed = VQASound::Resume(handle);
	unsigned const after = TickClock::Ticks();
	unsigned const at = stream.StartTicks + 7;
	Check("resume: -1, played, the flag cleared", resumed == -1 && Is({"play 0 0 1"}) && stream.Flags == 2);
	Check("resume: the clock moved by the pause", at - before <= after - before);

	// Close (command 3).
	Platform::TimeKillEventHandler = &KillEvent;
	Platform::TimeEndPeriodHandler = &EndPeriod;
	stream.IsOpen = true;
	Fill(stream, &buffer);
	stream.TimerId = 5;
	Check("close: -1", VQASound::Close(handle) == -1);
	Check("close: released, the timer killed, the period ended", Is({"stop", "release", "kill 5", "end 16"})
		&& Emptied(stream) && stream.TimerId == 0 && !stream.IsOpen);
	stream.IsOpen = true;
	stream.TimerId = 6;
	Check("close: no buffer, the timer still", VQASound::Close(handle) == -1 && Is({"kill 6", "end 16"})
		&& !stream.IsOpen);
	Fill(stream, &buffer);
	Check("close: not open, nothing", VQASound::Close(handle) == -1 && Is({}) && stream.Buffer == &buffer);
	Platform::TimeKillEventHandler = nullptr;
	Platform::TimeEndPeriodHandler = nullptr;

	// Without a handle: only an open stream with a buffer.
	stream.IsOpen = true;
	stream.Flags = 0;
	VQASound::PauseStream();
	Check("pause stream: stopped, flagged", Is({"stop"}) && stream.Flags == 1);
	buffer.PlayResult = 1;
	VQASound::ResumeStream();
	Check("resume stream: played (the answer not read), the flag cleared", Is({"play 0 0 1"}) && stream.Flags == 0);
	stream.IsOpen = false;
	VQASound::PauseStream();
	Check("pause stream: closed, nothing (the flag neither)", Is({}) && stream.Flags == 0);
	stream.Flags = 1;
	VQASound::ResumeStream();
	Check("resume stream: closed, nothing", Is({}) && stream.Flags == 1);
	stream.IsOpen = true;
	stream.Buffer = nullptr;
	VQASound::PauseStream();
	VQASound::ResumeStream();
	Check("no buffer: nothing", Is({}) && stream.Flags == 1);

	stream = VQASoundStream();
	delete handle;
}

} // namespace

int main()
{
	TestCommands();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
