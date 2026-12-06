// The sound code of wave 16b: the drivers' walk start (Audio::FirstDriver),
// the event's channel and its next sound (AudioEventTag::GetChannel and
// PlayNextSound), and the DirectSound driver's channel Start, the filling
// of its buffer, the decoder set-up, the two IMA ADPCM decoders and the
// sound thread (audio/dsounddriver.h). DirectSound is a fake object whose
// buffer is a block of host memory and records what it is asked. Expected
// values by hand from the disassembly (the sums in the comments; the ADPCM
// samples worked through the step table at 0x816558 by hand, each step
// written out below).
#include "audio/audiocontroller.h"
#include "audio/dsounddriver.h"
#include "game/globals.h"
#include "platform/dsound.h"
#include "platform/sleep.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"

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

using Calls = std::vector<std::string>;

// A secondary buffer over a block of host memory.
struct MemBuffer : Platform::IDirectSoundBuffer
{
	Calls Log;
	std::vector<unsigned char> Memory;
	unsigned PlayCursor = 0;    // the play cursor GetCurrentPosition reports
	unsigned WriteCursor = 0x100; // and the write cursor
	unsigned Status = Platform::DSBSTATUS_PLAYING;
	int LockFailures = 0;       // how many Locks fail first
	int RestoreResult = 0;
	bool Split = false;         // hand out a second part too
	int PlayResult = 0;
	int Releases = 0;

	unsigned Release() override
	{
		++Releases;
		Log.push_back("release");
		return 0;
	}
	int GetStatus(unsigned * status) override
	{
		*status = Status;
		return 0;
	}
	int Play(unsigned reserved, unsigned priority, unsigned flags) override
	{
		Log.push_back("play " + std::to_string(reserved) + " " + std::to_string(priority) + " " + std::to_string(flags));
		return PlayResult;
	}
	int SetFormat(Platform::WaveFormatEx const *) override
	{
		return 0;
	}
	int SetVolume(int) override
	{
		Log.push_back("volume");
		return 0;
	}
	int SetPan(int) override
	{
		Log.push_back("pan");
		return 0;
	}
	int SetFrequency(unsigned) override
	{
		Log.push_back("frequency");
		return 0;
	}
	int Stop() override
	{
		Log.push_back("stop");
		return 0;
	}
	int Restore() override
	{
		Log.push_back("restore");
		return RestoreResult;
	}
	int GetCurrentPosition(unsigned * play, unsigned * write) override
	{
		Log.push_back("getpos");
		if (play != nullptr) {
			*play = PlayCursor;
		}
		if (write != nullptr) {
			*write = WriteCursor;
		}
		return 0;
	}
	int Lock(unsigned offset, unsigned bytes, void ** ptr1, unsigned * bytes1, void ** ptr2, unsigned * bytes2,
		unsigned flags) override
	{
		Log.push_back("lock " + std::to_string(offset) + " " + std::to_string(bytes) + " " + std::to_string(flags));
		if (LockFailures > 0) {
			--LockFailures;
			return -1;
		}
		*ptr1 = Memory.data() + offset;
		*bytes1 = bytes;
		*ptr2 = Split ? Memory.data() : nullptr;
		*bytes2 = Split ? 4u : 0u;
		return 0;
	}
	int SetCurrentPosition(unsigned position) override
	{
		Log.push_back("setpos " + std::to_string(position));
		return 0;
	}
	int Unlock(void *, unsigned bytes1, void *, unsigned bytes2) override
	{
		Log.push_back("unlock " + std::to_string(bytes1) + " " + std::to_string(bytes2));
		return 0;
	}
};

// A DirectSound object: CreateSoundBuffer hands out Made, its memory as
// large as asked.
struct FakeSound : Platform::IDirectSound
{
	MemBuffer Made;
	int CreateResult = 0;
	int Creates = 0;
	Platform::BufferDesc Desc;
	Platform::WaveFormatEx Wave;

	unsigned Release() override
	{
		return 0;
	}
	int CreateSoundBuffer(Platform::BufferDesc const * desc, Platform::IDirectSoundBuffer ** buffer, void *) override
	{
		++Creates;
		Desc = *desc;
		Wave = *desc->Format;
		if (CreateResult != 0) {
			*buffer = reinterpret_cast<Platform::IDirectSoundBuffer *>(&Made.Status); // anything
			return CreateResult;
		}
		Made.Memory.assign(desc->BufferBytes, 0xEE);
		*buffer = &Made;
		return 0;
	}
	int GetCaps(Platform::Caps *) override
	{
		return 0;
	}
	int SetCooperativeLevel(void *, unsigned) override
	{
		return 0;
	}
};

// A driver table that records what a channel asks of it.
Calls driverLog;
int driverStart = 0;

AudioDriverTag MakeDriver()
{
	AudioDriverTag driver;
	driver.Lock = [](AudioChannelTag *) { driverLog.push_back("lock"); };
	driver.Unlock = [](AudioChannelTag *) { driverLog.push_back("unlock"); };
	driver.Stop = [](AudioChannelTag *) { driverLog.push_back("stop"); };
	driver.Start = [](AudioChannelTag *) {
		driverLog.push_back("start");
		return driverStart;
	};
	return driver;
}

unsigned long long clockNow = 0;
unsigned long long Clock()
{
	return clockNow;
}

void TestFirstDriver()
{
	Audio::Drivers.InitHead();
	AudioListNode * first = &Audio::Drivers;
	// VERIFIES 0x402C00
	Audio::FirstDriver(&first);
	Check("first driver: none", first == nullptr);
	AudioListNode driver;
	driver.InitNode();
	Audio::Drivers.AddTail(&driver);
	Audio::FirstDriver(&first);
	Check("first driver", first == &driver);
	driver.Remove();
}

void TestGetChannel()
{
	AudioDriverTag driver = MakeDriver();
	AudioLevelsTag effects;
	AudioLevelsTag paused;
	AudioLevelsTag * const oldEffects = Audio::EffectLevels;
	AudioLevelsTag * const oldPaused = SessionClass::PausedLevels;
	Audio::EffectLevels = &effects;
	SessionClass::PausedLevels = &paused;

	AudioEventTag::EventDevice = nullptr;
	// VERIFIES 0x405B50
	Check("channel: no device", AudioEventTag::GetChannel(3, 1) == nullptr);
	static AudioDeviceTag device;
	device.Channels.InitHead();
	AudioEventTag::EventDevice = &device;
	Check("channel: no channel", AudioEventTag::GetChannel(3, 1) == nullptr);

	AudioChannelTag channel;
	channel.Group = 1;
	channel.Driver = &driver;
	channel.Flags = 1; // playing
	channel.Priority = 5;
	channel.unknown_168 = 77;
	device.Channels.AddTail(&channel);
	driverLog.clear();
	// Playing at 5, asked for 3: not given up.
	Check("channel: playing higher", AudioEventTag::GetChannel(3, 1) == nullptr && driverLog.empty()
		&& channel.Priority == 5 && channel.unknown_168 == 77);
	// At 5 for 5: halted (stopped, it plays), the level sets, priority,
	// repeats for ever.
	Check("channel: taken", AudioEventTag::GetChannel(5, 3) == &channel);
	Check("channel: taken state", driverLog == Calls{"lock", "stop", "unlock"} && channel.unknown_168 == 0
		&& channel.unknown_94 == reinterpret_cast<std::intptr_t>(&effects)
		&& channel.unknown_9C == reinterpret_cast<std::intptr_t>(&paused) && channel.Priority == 5
		&& channel.Repeats == -1);
	// A free channel for 2, bit 1 clear: no stop, no repeats.
	channel.Flags = 0;
	channel.Repeats = 4;
	driverLog.clear();
	Check("channel: free", AudioEventTag::GetChannel(2, 2) == &channel && driverLog == Calls{"lock", "unlock"}
		&& channel.Priority == 2 && channel.Repeats == 0);
	channel.Remove();
	AudioEventTag::EventDevice = nullptr;
	Audio::EffectLevels = oldEffects;
	SessionClass::PausedLevels = oldPaused;
}

void TestPlayNextSound()
{
	AudioDriverTag driver = MakeDriver();
	static AudioDeviceTag device;
	device.Channels.InitHead();
	AudioChannelTag channel;
	channel.Driver = &driver;
	channel.Device = &device;
	unsigned char data[40] = {};
	AudioSoundTag sound;
	sound.Init();
	sound.Data = data;
	sound.Size = 40;

	AudioEventTag event;
	event.Channel = &channel;
	event.NextSound = &sound;
	event.Frequency = 110;
	event.VolumeCut = 25;
	event.Flags = 0x10;
	AudioEventTag other;
	channel.Event = &other;
	driverLog.clear();
	// VERIFIES 0x4054A0
	Check("next sound: another event's channel", event.PlayNextSound() == 0 && driverLog.empty()
		&& event.Flags == 0x10 && event.NextSound == &sound);

	// Started: 0x4000 less 25% of it (25 << 14 = 409,600 / 100 = 4,096):
	// 0x3000; the middle level 110.
	channel.Event = &event;
	driverStart = 0;
	Check("next sound: started", event.PlayNextSound() == 1);
	Check("next sound: started state", driverLog == Calls{"lock", "lock", "start", "unlock", "unlock"}
		&& event.Flags == 0x1A && event.State == 3 && event.NextSound == nullptr && channel.GetSound() == &sound
		&& channel.Data == data && channel.DataSize == 40 && channel.Levels.unknown_28.Target == (110 << 16)
		&& channel.Levels.Volume.Target == (0x3000 << 16) && (channel.Flags & 1) != 0);

	// A playing channel does not start (0x800F0000): back at state 1, the
	// sound kept, flag 2 cleared, flag 8 kept; a cut of 0 is full volume.
	event.NextSound = &sound;
	event.Flags = 0;
	event.VolumeCut = 0;
	driverLog.clear();
	Check("next sound: not started", event.PlayNextSound() == 0);
	Check("next sound: not started state", driverLog == Calls{"lock", "unlock"} && event.Flags == 8
		&& event.State == 1 && event.NextSound == &sound && channel.Levels.Volume.Target == (0x4000 << 16));
	// A negative cut is full volume too.
	event.VolumeCut = -5;
	channel.Levels.Volume.Target = 0;
	event.PlayNextSound();
	Check("next sound: negative cut", channel.Levels.Volume.Target == (0x4000 << 16));
}

int pieceDone = 0;
int soundDone = 0;

int PieceDoneClears(AudioChannelTag * channel)
{
	++pieceDone;
	channel->DataSize = 0;
	return 0;
}

int SoundDoneCounts(AudioChannelTag *)
{
	++soundDone;
	return 0;
}

bool AllAre(std::vector<unsigned char> const & memory, std::size_t from, std::size_t to, unsigned char value)
{
	for (std::size_t i = from; i < to; ++i) {
		if (memory[i] != value) {
			return false;
		}
	}
	return true;
}

bool StartsWithData(std::vector<unsigned char> const & memory, std::size_t at)
{
	for (std::size_t i = 0; i < 100; ++i) {
		if (memory[at + i] != static_cast<unsigned char>(i + 1)) {
			return false;
		}
	}
	return true;
}

void TestStart()
{
	using namespace DirectSoundDriver;
	FakeSound fake;
	Platform::DirectSound = &fake;
	unsigned long long (*const oldClock)() = Game::AudioGetTimeCallback;
	Game::AudioGetTimeCallback = &Clock;
	clockNow = 1234;

	static AudioDeviceTag device;
	device.Channels.InitHead();
	device.Format.SampleRate = 22050;
	device.Format.NumChannels = 1;
	device.Format.BytesPerSample = 2;
	AudioChannelTag channel;
	channel.Device = &device;
	OpenChannel(&channel);
	DirectSoundChannelTag * const state = static_cast<DirectSoundChannelTag *>(channel.DriverData);
	channel.PieceDoneHandler = &PieceDoneClears;
	channel.SoundDoneHandler = &SoundDoneCounts;

	unsigned char data[100];
	for (int i = 0; i < 100; ++i) {
		data[i] = static_cast<unsigned char>(i + 1);
	}
	AudioSampleData format;
	format.Format = 0;
	format.SampleRate = 22050;
	format.NumChannels = 1;
	format.BytesPerSample = 2;
	AudioSoundTag sound;
	sound.Init();
	sound.Data = data;
	sound.Size = 100;
	sound.Format = &format;
	channel.SetSound(&sound);
	channel.unknown_1A0 = 9;

	// 16-bit mono at 22,050: 44,100 bytes a second, x 3 / 100 = 1,323,
	// x 8 = 10,584, + 0x3FF = 11,607, / 1,024 = 11: a frame of 11,264, a
	// buffer of 45,056. The 100 bytes of sound, then silence (0) to the
	// end: Queued 100, Silence 45,056 - 44,956 = 100.
	// VERIFIES 0x40A340
	Check("start", Start(&channel) == 0);
	Check("start: buffer", state->Buffer == &fake.Made && fake.Creates == 1 && fake.Desc.Size == 0x14
		&& fake.Desc.Flags == 0xE8 && fake.Desc.BufferBytes == 45056 && fake.Wave.FormatTag == 1
		&& fake.Wave.Channels == 1 && fake.Wave.SamplesPerSec == 22050 && fake.Wave.AvgBytesPerSec == 44100
		&& fake.Wave.BlockAlign == 2 && fake.Wave.BitsPerSample == 16 && fake.Wave.ExtraSize == 0
		&& state->FrameSize == 11264 && state->BufferSize == 45056 && state->Format.SampleRate == 22050
		&& channel.unknown_1A0 == 9);
	Check("start: calls", fake.Made.Log == Calls{"setpos 0", "getpos", "getpos", "lock 0 45056 0", "unlock 45056 0",
		"volume", "pan", "frequency", "play 0 0 1"});
	Check("start: memory", StartsWithData(fake.Made.Memory, 0) && AllAre(fake.Made.Memory, 100, 45056, 0));
	Check("start: counts", state->Queued == 100 && state->Silence == 100 && state->WriteOffset == 45056
		&& state->ToEnd == 0 && state->InLeft == -1 && state->In == data + 100 && state->PieceStart == data
		&& state->PieceSize == 100 && state->PieceDoneCalled == 1 && pieceDone == 1 && soundDone == 1
		&& state->LastTime == 1234 && state->Frame == 0 && state->StartFrame == 0 && state->StartOffset == 0
		&& state->WriteCursor == 0x100 && state->SmallestStep == 45056 && state->Rounds == 0
		&& state->FramesPlayed == 0);
	Check("start: decoder", state->Decode == &CopyDecode && state->Step == 3 && state->Channels == 1);

	// The same format again: the buffer kept (unknown_1A0 0); the play
	// cursor in frame 2 (22,528): the half to the end, then the half from
	// the start.
	channel.SetSound(&sound);
	fake.Made.Log.clear();
	fake.Made.PlayCursor = 22528;
	Check("start again", Start(&channel) == 0 && fake.Creates == 1 && channel.unknown_1A0 == 0);
	Check("start again: calls", fake.Made.Log == Calls{"setpos 0", "getpos", "getpos", "lock 22528 22528 0",
		"unlock 22528 0", "lock 0 22528 0", "unlock 22528 0", "volume", "pan", "frequency", "play 0 0 1"});
	Check("start again: memory", StartsWithData(fake.Made.Memory, 22528) && AllAre(fake.Made.Memory, 0, 22528, 0)
		&& AllAre(fake.Made.Memory, 22628, 45056, 0) && state->Frame == 2 && state->StartFrame == 2
		&& state->StartOffset == 22528 && state->WriteOffset == 22528 && state->ToEnd == 22528);

	// 8-bit sound: another buffer (the old one released, unknown_1A0 1);
	// 22,050 bytes a second x 3 / 100 = 661, x 8 = 5,288, + 0x3FF = 6,311,
	// / 1,024 = 6: frames of 6,144, a buffer of 24,576; silence is 0x80.
	format.BytesPerSample = 1;
	channel.SetSound(&sound);
	fake.Made.Log.clear();
	fake.Made.PlayCursor = 0;
	Check("start 8-bit", Start(&channel) == 0 && fake.Creates == 2 && channel.unknown_1A0 == 1
		&& fake.Made.Log.front() == "release" && state->FrameSize == 6144 && state->BufferSize == 24576
		&& fake.Wave.BitsPerSample == 8 && fake.Wave.AvgBytesPerSec == 22050);
	Check("start 8-bit: memory", StartsWithData(fake.Made.Memory, 0) && AllAre(fake.Made.Memory, 100, 24576, 0x80));

	// A buffer that cannot be made: Failed, none left.
	format.SampleRate = 11025;
	channel.SetSound(&sound);
	fake.CreateResult = -1;
	fake.Made.Log.clear();
	Check("start: no buffer", Start(&channel) == Failed && state->Buffer == nullptr
		&& fake.Made.Log == Calls{"release"});

	// A buffer that cannot be filled (the lock fails, the restore too):
	// Failed, not played. 8-bit at 11,025: 11,025 x 3 / 100 = 330, x 8 =
	// 2,640, + 0x3FF = 3,663, / 1,024 = 3: frames of 3,072, 12,288 bytes.
	fake.CreateResult = 0;
	fake.Made.LockFailures = 1;
	fake.Made.RestoreResult = -1;
	fake.Made.Log.clear();
	channel.SetSound(&sound);
	Check("start: not filled", Start(&channel) == Failed
		&& fake.Made.Log == Calls{"setpos 0", "getpos", "getpos", "lock 0 12288 0", "restore"});

	// A buffer that does not play.
	fake.Made.RestoreResult = 0;
	fake.Made.LockFailures = 0;
	fake.Made.PlayResult = 5;
	channel.SetSound(&sound);
	Check("start: not played", Start(&channel) == Failed);
	fake.Made.PlayResult = 0;

	// Fill: nothing to write.
	fake.Made.Log.clear();
	// VERIFIES 0x409880
	Check("fill: nothing", Fill(state, 0) == 1 && fake.Made.Log.empty());
	// A lock that fails three times and works the fourth: three restores,
	// each starting the play position over.
	fake.Made.LockFailures = 3;
	state->WriteOffset = 0;
	state->ToEnd = 100;
	state->InLeft = -1;
	Check("fill: restored", Fill(state, 8) == 1);
	Check("fill: restored calls", fake.Made.Log == Calls{"lock 0 8 0", "restore", "setpos 0", "getpos", "getpos",
		"lock 0 8 0", "restore", "setpos 0", "getpos", "getpos", "lock 0 8 0", "restore", "setpos 0", "getpos",
		"getpos", "lock 0 8 0", "unlock 8 0"});
	// Four failures: four restores, then 0 without an unlock.
	fake.Made.LockFailures = 4;
	fake.Made.Log.clear();
	state->InLeft = -1;
	Check("fill: not locked", Fill(state, 8) == 0 && fake.Made.Log.size() == 4 * 5 && fake.Made.Log.back() == "getpos");
	// A lock that hands out two parts: unlocked, 0.
	fake.Made.LockFailures = 0;
	fake.Made.Split = true;
	fake.Made.Log.clear();
	Check("fill: two parts", Fill(state, 8) == 0 && fake.Made.Log == Calls{"lock 0 8 0", "unlock 8 4"});
	fake.Made.Split = false;

	CloseChannel(&channel);
	Platform::DirectSound = nullptr;
	Game::AudioGetTimeCallback = oldClock;
}

void TestSetUpDecoder()
{
	using namespace DirectSoundDriver;
	static AudioDeviceTag device;
	device.Channels.InitHead();
	device.Format.NumChannels = 2;
	device.Format.Format = 1;
	device.Format.BlockAlign = 0x24;
	AudioChannelTag channel;
	channel.Device = &device;
	OpenChannel(&channel);
	DirectSoundChannelTag * const state = static_cast<DirectSoundChannelTag *>(channel.DriverData);
	state->Step = 1;
	state->DecodedLeft = 5;
	state->unknown_A8 = 1;

	// VERIFIES 0x409C40
	SetUpDecoder(state);
	Check("set-up: no sound", state->Step == 1 && state->DecodedLeft == 5);

	// A sound without a format: the device's, IMA ADPCM, blocks of 0x24:
	// buffers of 0x24 and 0x24 x 4 + 0x80 = 0x110.
	AudioSoundTag sound;
	sound.Init();
	channel.SetSound(&sound);
	SetUpDecoder(state);
	Check("set-up: adpcm", state->Step == 3 && state->DecodedLeft == 0 && state->BlockLeft == 0
		&& state->BlockSize == 0 && state->unknown_A8 == 0 && state->Channels == 2 && state->Decode == &AdpcmDecode
		&& state->DecodeBlock == &AdpcmDecodeBlock && state->DecodeWanted == 0x24 && state->BlockAlign == 0x24
		&& state->BlockWanted == 0x110 && state->DecodeBuffer != nullptr && state->DecodeCapacity == 0x24
		&& state->BlockBuffer != nullptr && state->BlockCapacity == 0x110);
	// PCM: CopyDecode; the buffers are big enough and kept.
	void * const decode = state->DecodeBuffer;
	AudioSampleData pcm;
	pcm.NumChannels = 1;
	sound.Format = &pcm;
	SetUpDecoder(state);
	Check("set-up: pcm", state->Decode == &CopyDecode && state->Channels == 1 && state->DecodeWanted == 0
		&& state->BlockWanted == 0 && state->DecodeBuffer == decode && state->DecodeCapacity == 0x24
		&& state->DecodeBlock == &AdpcmDecodeBlock);
	// Format 2: AdpcmDecode alone; another format leaves the decoder.
	pcm.Format = 2;
	state->DecodeBlock = nullptr;
	SetUpDecoder(state);
	Check("set-up: format 2", state->Decode == &AdpcmDecode && state->DecodeBlock == nullptr);
	pcm.Format = 7;
	state->Decode = &CopyDecode;
	SetUpDecoder(state);
	Check("set-up: other format", state->Decode == &CopyDecode);
	// A larger block: the buffers made again.
	pcm.Format = 1;
	pcm.BlockAlign = 0x40;
	SetUpDecoder(state);
	Check("set-up: larger", state->DecodeCapacity == 0x40 && state->BlockCapacity == 0x180);
	CloseChannel(&channel);
}

short SampleAt(DirectSoundChannelTag const * state, int index)
{
	short sample = 0;
	std::memcpy(&sample, static_cast<unsigned char const *>(state->BlockBuffer) + index * 2, 2);
	return sample;
}

// The mono block: header 16, index 0; then 0x07 0x00 0x08 0x80, nibbles
// low first, with the steps 7, 8, 9, 10, 11, 12, 13, 14, 16 of indexes 0 ..
// 8:
//   7 at 0 (step 7): 0 + 1 + 3 + 7 = 11 -> 27, index 8
//   0 at 8 (step 16): 2 -> 29, index 7
//   0 at 7 (step 14): 1 -> 30, index 6
//   0 at 6 (step 13): 1 -> 31, index 5
//   8 at 5 (step 12): -1 -> 30, index 4
//   0 at 4 (step 11): 1 -> 31, index 3
//   0 at 3 (step 10): 1 -> 32, index 2
//   8 at 2 (step 9): -1 -> 31, index 1
unsigned char const MonoBlock[8] = {0x10, 0x00, 0x00, 0x00, 0x07, 0x00, 0x08, 0x80};
short const MonoSamples[9] = {16, 27, 29, 30, 31, 30, 31, 32, 31};

void LoadBlock(DirectSoundChannelTag * state, unsigned char const * bytes, int count)
{
	std::memcpy(state->DecodeBuffer, bytes, static_cast<std::size_t>(count));
	state->BlockSize = count;
	state->BlockLeft = 0;
}

// VERIFIES 0x40AA70
void TestDecodeBlock()
{
	using namespace DirectSoundDriver;
	DirectSoundChannelTag state;
	state.DecodeBuffer = std::malloc(0x20);
	state.DecodeCapacity = 0x20;
	state.BlockBuffer = std::malloc(0x200);
	state.BlockCapacity = 0x200;
	std::memset(state.DecodeBuffer, 0, 0x20);

	state.Channels = 1;
	LoadBlock(&state, MonoBlock, 8);
	// VERIFIES 0x40AA70
	Check("block: mono", AdpcmDecodeBlock(&state) == 1 && state.Decoded == 18);
	bool same = true;
	for (int i = 0; i < 9; ++i) {
		same = same && SampleAt(&state, i) == MonoSamples[i];
	}
	Check("block: mono samples", same && state.Adpcm[0].Predictor == 31 && state.Adpcm[0].Index == 1);

	// Five bytes after the header: two groups, the second reading on past
	// them (zeros here); 5 - 8 = -3 left: 0. 2 + 32 bytes made.
	unsigned char longer[9] = {0x10, 0x00, 0x00, 0x00, 0x07, 0x00, 0x08, 0x80, 0x00};
	LoadBlock(&state, longer, 9);
	Check("block: uneven", AdpcmDecodeBlock(&state) == 0 && state.Decoded == 34 && SampleAt(&state, 8) == 31);

	// Bad headers and short blocks.
	unsigned char badIndex[8] = {0x10, 0x00, 89, 0x00, 0, 0, 0, 0};
	LoadBlock(&state, badIndex, 8);
	Check("block: index past 88", AdpcmDecodeBlock(&state) == 0 && state.Decoded == 0 && state.Adpcm[0].Index == 89
		&& state.Adpcm[0].Predictor == 16);
	unsigned char badZero[8] = {0x10, 0x00, 0x00, 0x01, 0, 0, 0, 0};
	LoadBlock(&state, badZero, 8);
	Check("block: header byte 3", AdpcmDecodeBlock(&state) == 0);
	LoadBlock(&state, MonoBlock, 3);
	Check("block: short", AdpcmDecodeBlock(&state) == 0 && state.Decoded == 0);
	// Only the header: one sample, nothing left: 1.
	LoadBlock(&state, MonoBlock, 4);
	Check("block: header only", AdpcmDecodeBlock(&state) == 1 && state.Decoded == 2 && SampleAt(&state, 0) == 16);

	// Stereo: headers 16 and 0xFFF0 (-16); the left channel's four bytes as
	// above, the right channel's four zero bytes (step 7 at index 0: 0,
	// the index held at 0): -16 each. Interleaved: 2 x 2 + 8 x 2 x 2 = 36
	// bytes.
	unsigned char stereo[16] = {0x10, 0x00, 0x00, 0x00, 0xF0, 0xFF, 0x00, 0x00, 0x07, 0x00, 0x08, 0x80, 0, 0, 0, 0};
	state.Channels = 2;
	LoadBlock(&state, stereo, 16);
	Check("block: stereo", AdpcmDecodeBlock(&state) == 1 && state.Decoded == 36);
	same = SampleAt(&state, 0) == 16 && SampleAt(&state, 1) == -16;
	for (int i = 1; i < 9; ++i) {
		same = same && SampleAt(&state, i * 2) == MonoSamples[i] && SampleAt(&state, i * 2 + 1) == -16;
	}
	Check("block: stereo samples", same && state.Adpcm[1].Predictor == -16 && state.Adpcm[1].Index == 0);
	if constexpr (Fixes::Enabled) {
		// FIX DSoundBlockChannelBound: three channels refused (the
		// executable writes the predictor states past Adpcm[2]).
		state.Channels = 3;
		LoadBlock(&state, stereo, 16);
		Check("block: three channels", AdpcmDecodeBlock(&state) == 0);
	}
	std::free(state.DecodeBuffer);
	std::free(state.BlockBuffer);
}

// VERIFIES 0x409DE0
void TestAdpcmDecode()
{
	using namespace DirectSoundDriver;
	DirectSoundChannelTag state;
	unsigned char out[64] = {};
	int outSize = 64;
	int inSize = 8;
	// VERIFIES 0x409DE0
	Check("adpcm: no buffers", AdpcmDecode(&state, out, &outSize, MonoBlock, &inSize) == 0 && outSize == 64
		&& inSize == 8);
	state.DecodeBuffer = std::malloc(8);
	state.DecodeCapacity = 8;
	state.BlockBuffer = std::malloc(0xA0);
	state.BlockCapacity = 0xA0;
	state.Channels = 1;
	state.BlockAlign = 8;
	state.Step = 3;
	state.DecodeBlock = &AdpcmDecodeBlock;

	// One whole block: collected, decoded, its 18 bytes handed out, then a
	// new block started that gets no bytes.
	Check("adpcm: a block", AdpcmDecode(&state, out, &outSize, MonoBlock, &inSize) == 1 && inSize == 8
		&& outSize == 18 && state.Step == 0 && state.NextStep == 2 && state.BlockLeft == 8 && state.unknown_A8 == 0);
	short sample = 0;
	std::memcpy(&sample, out + 16, 2);
	Check("adpcm: a block's samples", sample == 31 && std::memcmp(out, state.BlockBuffer, 18) == 0);

	// Five bytes of the next: collected (unknown_A8 1), nothing made.
	outSize = 64;
	inSize = 5;
	Check("adpcm: part of a block", AdpcmDecode(&state, out, &outSize, MonoBlock, &inSize) == 1 && inSize == 5
		&& outSize == 0 && state.BlockLeft == 3 && state.unknown_A8 == 1);
	// The other three, with room for ten bytes: ten handed out, eight left.
	outSize = 10;
	inSize = 3;
	Check("adpcm: room for ten", AdpcmDecode(&state, out, &outSize, MonoBlock + 5, &inSize) == 1 && inSize == 3
		&& outSize == 10 && state.Step == 1 && state.DecodedLeft == 8 && state.unknown_A8 == 1);
	// No input, null counts: no room either, nothing handed out.
	Check("adpcm: no room", AdpcmDecode(&state, out, nullptr, nullptr, nullptr) == 1 && state.Step == 1
		&& state.unknown_A8 == 1 && state.DecodedLeft == 8);
	outSize = 64;
	Check("adpcm: the rest with room", AdpcmDecode(&state, out, &outSize, nullptr, nullptr) == 1 && outSize == 8
		&& state.Step == 3 && state.unknown_A8 == 0);
	std::memcpy(&sample, out + 6, 2);
	Check("adpcm: the rest's samples", sample == 31);

	// A block the input ends in: five bytes come; asked again without
	// input the block counts as whole (BlockLeft cleared), its last three
	// bytes what DecodeBuffer held (here the last block's), and its 18
	// bytes come out.
	outSize = 64;
	inSize = 5;
	AdpcmDecode(&state, out, &outSize, MonoBlock, &inSize);
	outSize = 64;
	Check("adpcm: cut short",AdpcmDecode(&state, out, &outSize, nullptr, nullptr) == 1 && outSize == 18
		&& state.Step == 3 && state.unknown_A8 == 0);
	std::memcpy(&sample, out + 16, 2);
	Check("adpcm: cut short's samples", sample == 31);
	std::free(state.DecodeBuffer);
	std::free(state.BlockBuffer);
}

std::vector<unsigned> sleeps;
int mixes = 0;
int finished = 0;

void SleepStops(unsigned milliseconds)
{
	sleeps.push_back(milliseconds);
	DirectSoundDriver::ThreadBlock.StopRequest = 1;
}

void TestSoundThread()
{
	using namespace DirectSoundDriver;
	void (*const oldSleep)(unsigned) = Platform::SleepHandler;
	unsigned long long (*const oldClock)() = Game::AudioGetTimeCallback;
	AudioDeviceTag * const oldMix = MixDevice;
	Platform::SleepHandler = &SleepStops;
	Game::AudioGetTimeCallback = &Clock;
	// A round updates the eight level sets unchecked (the start points
	// them at their sets before any device runs).
	static AudioLevelsTag sets[8];
	AudioLevelsTag ** const places[8] = {&Audio::MusicLevels, &Audio::EffectLevels, &Audio::SpeechLevels,
		&Audio::DeviceLevels, &Audio::MusicLevels2, &SessionClass::PausedLevels, &Audio::SpeechLevels2,
		&Audio::OtherLevels};
	AudioLevelsTag * kept[8];
	for (int i = 0; i < 8; ++i) {
		kept[i] = *places[i];
		if (*places[i] == nullptr) {
			*places[i] = &sets[i];
		}
	}

	// Asked to stop before it starts: no round.
	ThreadBlock = ThreadBlockTag{};
	ThreadBlock.StopRequest = 1;
	ThreadBlock.Interval = 0x21;
	sleeps.clear();
	// VERIFIES 0x4095B0
	Check("thread: stopped at once", SoundThread(&ThreadBlock) == 0 && ThreadBlock.Started == 1
		&& ThreadBlock.Stopped == 1 && ThreadBlock.Rounds == 0 && sleeps.empty());

	// No device: the interval.
	MixDevice = nullptr;
	ThreadBlock.StopRequest = 0;
	Check("thread: no device", SoundThread(&ThreadBlock) == 0 && sleeps == std::vector<unsigned>{0x21}
		&& ThreadBlock.Rounds == 1 && ThreadBlock.Stopped == 1);

	static AudioDeviceTag device;
	device.Channels.InitHead();
	device.Mix = [](AudioDeviceTag *) { ++mixes; return 0; };
	device.Format.BytesPerSample = 2;
	MixDevice = &device;

	// A held device: 5 ms, nothing mixed.
	device.unknown_104 = 1;
	ThreadBlock.StopRequest = 0;
	sleeps.clear();
	Check("thread: held", SoundThread(&ThreadBlock) == 0 && sleeps == std::vector<unsigned>{5} && mixes == 0);
	device.unknown_104 = 0;

	// A playing channel whose cursor went on one frame (1,024 bytes of
	// 4,096): the frame refilled with silence at 2,048; a channel whose
	// buffer stopped: stopped, its FinishedHandler called; one that does
	// not play: passed over.
	AudioChannelTag playing;
	playing.Device = &device;
	OpenChannel(&playing);
	DirectSoundChannelTag * const state = static_cast<DirectSoundChannelTag *>(playing.DriverData);
	MemBuffer buffer;
	buffer.Memory.assign(4096, 0xEE);
	buffer.PlayCursor = 1024;
	state->Buffer = &buffer;
	state->FrameSize = 1024;
	state->BufferSize = 4096;
	state->Frame = 0;
	state->Queued = 3000;
	state->SmallestStep = 4096;
	state->LastTime = 1000;
	state->WriteOffset = 2048;
	state->ToEnd = 2048;
	state->InLeft = -1;
	playing.Flags = 1;
	playing.Format.BytesPerSample = 2;
	device.Channels.AddTail(&playing);

	AudioChannelTag ended;
	ended.Device = &device;
	OpenChannel(&ended);
	MemBuffer endedBuffer;
	endedBuffer.Status = 0;
	static_cast<DirectSoundChannelTag *>(ended.DriverData)->Buffer = &endedBuffer;
	ended.Flags = 1;
	ended.FinishedHandler = [](AudioChannelTag *) {
		++finished;
		return 0;
	};
	device.Channels.AddTail(&ended);

	AudioChannelTag idle;
	idle.Device = &device;
	OpenChannel(&idle);
	device.Channels.AddTail(&idle);

	clockNow = 1500;
	ThreadBlock.StopRequest = 0;
	ThreadBlock.Rounds = 0;
	sleeps.clear();
	Check("thread: a round", SoundThread(&ThreadBlock) == 0 && sleeps == std::vector<unsigned>{0x21}
		&& ThreadBlock.Rounds == 1 && mixes == 1 && device.Timing.Rounds == 1 && device.Timing.Last == 1500);
	Check("thread: refilled", state->Elapsed == 500 && state->LastTime == 1500 && state->Frame == 1
		&& state->FramesPlayed == 1 && state->SmallestStep == 1024 && state->Queued == 1976 && state->Rounds == 1
		&& state->WriteOffset == 3072 && state->WriteCursor == 0x100 && AllAre(buffer.Memory, 2048, 3072, 0)
		&& AllAre(buffer.Memory, 0, 2048, 0xEE) && buffer.Log == Calls{"getpos", "lock 2048 1024 0", "unlock 1024 0"});
	Check("thread: ended", endedBuffer.Log == Calls{"stop"} && finished == 1);

	// The cursor went round (frame 3 to frame 0): one frame again, the
	// frame number back to 0; with less queued than refilled the buffer is
	// stopped.
	state->Frame = 3;
	state->Queued = 500;
	buffer.PlayCursor = 0;
	buffer.Log.clear();
	ended.Flags = 0;
	ThreadBlock.StopRequest = 0;
	SoundThread(&ThreadBlock);
	Check("thread: round the end", state->Frame == 0 && state->FramesPlayed == 2 && state->Queued == -524
		&& buffer.Log.back() == "stop" && state->Rounds == 2 && state->WriteOffset == 4096 && state->ToEnd == 0);
	// Not moved: only counted.
	buffer.Log.clear();
	ThreadBlock.StopRequest = 0;
	SoundThread(&ThreadBlock);
	Check("thread: not moved", buffer.Log == Calls{"getpos"} && state->Rounds == 3 && state->FramesPlayed == 2);

	playing.Remove();
	ended.Remove();
	idle.Remove();
	CloseChannel(&playing);
	CloseChannel(&ended);
	CloseChannel(&idle);
	MixDevice = oldMix;
	Platform::SleepHandler = oldSleep;
	Game::AudioGetTimeCallback = oldClock;
	for (int i = 0; i < 8; ++i) {
		*places[i] = kept[i];
	}
}

} // namespace

int main()
{
	TestFirstDriver();
	TestGetChannel();
	TestPlayNextSound();
	TestStart();
	TestSetUpDecoder();
	TestDecodeBlock();
	TestAdpcmDecode();
	TestSoundThread();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w16l_audio_test: all passed\n");
	return 0;
}
