// The session recorder's streamer thread routine,
// SessionIpb::Streamer_Thread (0x53E070), wave 27 batch b14: run on this
// thread until the Sleep handler asks it to stop (as
// w16n_sessionipb_test, which runs it without a buffer). Expected values
// by hand from the disassembly:
// - Started (+0x18) 1, Stopped (+0x08) 0; when StopRequest (+0x00) is set
//   already, Stopped 1 and out (answer 0).
// - Each round: the timing (+0x20) updated with the audio clock (0x4093B0,
//   0x403920); then, when the buffer (0xAA045C), KeyStateMode (0xAA0444)
//   and the file (0xAA0468) are all set: mode 2 (playing back): half the
//   buffer's size (0x408D50, shr 1), and when less is readable (0x408D30,
//   unsigned) and cursor 0 (0xAA0460) is set, cursor 0 fills from the file
//   what is writable (0x408D40; 0x409030), EndOfFile (0xAA046C) set unless
//   that answers 1; mode 1 (recording): when less than half is writable
//   and cursor 1 (0xAA0464) is set, cursor 1 writes half the buffer's size
//   to the file (0x409030) and the file is flushed (0x7CB19C); then the
//   Interval's (+0x10) sleep (0x7E11F0) and Rounds (+0x04) counted; again
//   until StopRequest; then Stopped 1, answer 0.
// The buffer is 64 bytes (one item, as Set_Up makes it), the file a
// temporary file.
// VERIFIES 0x53E070
#include "audio/audiobuffer.h"
#include "game/globals.h"
#include "platform/sleep.h"
#include "ui/inputmanagerclass.h"
#include "ui/sessionipb.h"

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

using namespace SessionIpb;

StreamerBlock * running = nullptr;
std::vector<unsigned> sleeps;
std::size_t stopAt = 1;
unsigned long long audioClock = 0;

// A block that runs `rounds` rounds of `interval` ms.
void Run(StreamerBlock & block, std::size_t rounds)
{
	running = &block;
	sleeps.clear();
	stopAt = rounds;
	Check("the routine answers 0", Streamer_Thread(&block) == 0);
}

void SetUpBuffer()
{
	Buffer = AudioBufferTag::Create();
	Buffer->AddItems(1, 64, 0);
	Buffer->Rewind();
	WriteCursor = Buffer->Open(0);
	ReadCursor = Buffer->Open(1);
}

void TakeDownBuffer()
{
	WriteCursor->Close();
	ReadCursor->Close();
	Buffer->Destroy();
	Buffer = nullptr;
	WriteCursor = nullptr;
	ReadCursor = nullptr;
}

std::FILE * FileOf(std::size_t bytes)
{
	std::FILE * const file = std::tmpfile();
	for (std::size_t i = 0; i < bytes; ++i) {
		std::fputc(static_cast<int>('A' + i % 26), file);
	}
	std::rewind(file);
	return file;
}

std::string Contents(std::FILE * file)
{
	std::fflush(file);
	long const at = std::ftell(file);
	std::rewind(file);
	std::string text;
	for (int c = std::fgetc(file); c != EOF; c = std::fgetc(file)) {
		text += static_cast<char>(c);
	}
	std::fseek(file, at, SEEK_SET);
	return text;
}

void Put(int bytes)
{
	char data[64];
	for (int i = 0; i < bytes; ++i) {
		data[i] = static_cast<char>('a' + i % 26);
	}
	WriteCursor->CopyBytes(data, bytes);
}

void TestFlags()
{
	StreamerBlock stopped;
	stopped.StopRequest = 1;
	stopped.Stopped = 0;
	Run(stopped, 1);
	Check("asked to stop first: started, stopped, no round", stopped.Started == 1 && stopped.Stopped == 1
		&& stopped.Rounds == 0 && sleeps.empty() && stopped.Timing.Rounds == 0);

	// No buffer: rounds of sleep and timing only.
	StreamerBlock block;
	block.Interval = 17;
	block.Unknown14 = 9; // the high word: not slept
	block.Stopped = 5;
	KeyStateMode = 2;
	File = FileOf(8);
	Run(block, 3);
	Check("no buffer: three rounds of 17 ms", block.Rounds == 3 && sleeps == std::vector<unsigned>{17, 17, 17}
		&& block.Started == 1 && block.Stopped == 1 && block.Timing.Rounds == 3);
	Check("no buffer: the file untouched", std::ftell(File) == 0 && EndOfFile == 0);
	std::fclose(File);
	File = nullptr;
}

void TestPlayingBack()
{
	SetUpBuffer();
	KeyStateMode = 2;
	EndOfFile = 0;
	Check("set up: 64 bytes, all writable", Buffer->GetTotalSize() == 64 && Buffer->Writable() == 64
		&& Buffer->Readable() == 0);

	// Empty: what is writable read in (64 bytes of 100); full after, so
	// the second round reads nothing.
	File = FileOf(100);
	StreamerBlock block;
	Run(block, 2);
	Check("playing back: 64 bytes read in, once", std::ftell(File) == 64 && Buffer->Readable() == 64
		&& EndOfFile == 0 && block.Rounds == 2);
	std::fclose(File);
	File = nullptr;
	TakeDownBuffer();

	// 31 readable: less than half, the 33 writable read in.
	SetUpBuffer();
	Put(31);
	File = FileOf(100);
	StreamerBlock second;
	Run(second, 1);
	Check("playing back, 31 readable: 33 read in", std::ftell(File) == 33 && Buffer->Readable() == 64 && EndOfFile == 0);
	std::fclose(File);
	File = nullptr;
	TakeDownBuffer();

	// 32 readable: half, nothing read.
	SetUpBuffer();
	Put(32);
	File = FileOf(100);
	StreamerBlock third;
	Run(third, 1);
	Check("playing back, 32 readable: nothing", std::ftell(File) == 0 && Buffer->Readable() == 32);
	std::fclose(File);
	File = nullptr;
	TakeDownBuffer();

	// A short file: its ten bytes, then the end of the file.
	SetUpBuffer();
	File = FileOf(10);
	StreamerBlock fourth;
	Run(fourth, 1);
	Check("playing back, ten bytes: read, the end of the file", Buffer->Readable() == 10 && EndOfFile == 1);
	EndOfFile = 0;
	std::fclose(File);
	File = nullptr;

	// No cursor 0: nothing.
	TakeDownBuffer();
	SetUpBuffer();
	AudioBufferCursorTag * const cursor = WriteCursor;
	WriteCursor = nullptr;
	File = FileOf(100);
	StreamerBlock fifth;
	Run(fifth, 1);
	Check("playing back, no cursor 0: nothing", std::ftell(File) == 0 && Buffer->Readable() == 0 && EndOfFile == 0);
	WriteCursor = cursor;
	std::fclose(File);
	File = nullptr;
	TakeDownBuffer();
}

void TestRecording()
{
	SetUpBuffer();
	KeyStateMode = 1;
	Put(40);
	Check("set up: 24 writable", Buffer->Writable() == 24 && Buffer->Readable() == 40);
	File = std::tmpfile();
	StreamerBlock block;
	Run(block, 2);
	// Half the size (32) written once; then 56 writable, nothing more.
	std::string expected;
	for (int i = 0; i < 32; ++i) {
		expected += static_cast<char>('a' + i % 26);
	}
	Check("recording: half the buffer written out once", Contents(File) == expected && Buffer->Readable() == 8
		&& block.Rounds == 2);
	std::fclose(File);
	File = nullptr;
	TakeDownBuffer();

	// 32 writable: half, nothing.
	SetUpBuffer();
	Put(32);
	File = std::tmpfile();
	StreamerBlock second;
	Run(second, 1);
	Check("recording, 32 writable: nothing", Contents(File).empty() && Buffer->Readable() == 32);
	std::fclose(File);
	File = nullptr;

	// No cursor 1: nothing.
	TakeDownBuffer();
	SetUpBuffer();
	Put(40);
	AudioBufferCursorTag * const cursor = ReadCursor;
	ReadCursor = nullptr;
	File = std::tmpfile();
	StreamerBlock third;
	Run(third, 1);
	Check("recording, no cursor 1: nothing", Contents(File).empty() && Buffer->Readable() == 40);
	ReadCursor = cursor;

	// No mode: nothing either way.
	KeyStateMode = 0;
	StreamerBlock fourth;
	Run(fourth, 1);
	Check("no mode: nothing", Contents(File).empty() && Buffer->Readable() == 40 && fourth.Rounds == 1);
	// No file: nothing.
	std::fclose(File);
	File = nullptr;
	KeyStateMode = 1;
	StreamerBlock fifth;
	Run(fifth, 1);
	Check("no file: nothing", Buffer->Readable() == 40 && fifth.Rounds == 1);
	KeyStateMode = 0;
	TakeDownBuffer();
}

} // namespace

int main()
{
	Game::AudioGetTimeCallback = []() -> unsigned long long {
		audioClock += 40;
		return audioClock;
	};
	Platform::SleepHandler = [](unsigned milliseconds) {
		sleeps.push_back(milliseconds);
		if (sleeps.size() == stopAt) {
			running->StopRequest = 1;
		}
	};
	TestFlags();
	TestPlayingBack();
	TestRecording();
	Platform::SleepHandler = nullptr;
	Game::AudioGetTimeCallback = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
