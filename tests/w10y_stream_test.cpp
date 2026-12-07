// The audio stream: the WAV header reader, making and ending a stream,
// PlayWAV and the stream's channel callbacks (wave 10a, audio).
// VERIFIES 0x408610 (Audio::ReadWAVFile)
// VERIFIES 0x407860 (AudioStream::Create)
// VERIFIES 0x407A30 (AudioStream::ChannelFinished)
// VERIFIES 0x407A60 (AudioStream::ChannelHalted)
// VERIFIES 0x407A90 (AudioStream::Destroy)
// VERIFIES 0x407B60 (AudioStream::PlayWAV)
// VERIFIES 0x4079C0 (AudioStream::FillChannel)
// VERIFIES 0x4081A0 (AudioStream::HaltAll)
// VERIFIES 0x408200 (AudioStream::HoldAll)
// VERIFIES 0x408230 (AudioStream::UnholdAll)
// VERIFIES 0x408270 (AudioStream::PauseAll)
// VERIFIES 0x4082F0 (AudioStream::ResumeAll)
// VERIFIES 0x408390 (AudioStream::FadeOutAll)
// VERIFIES 0x4083D0 (AudioStream::FadeInAll)
// VERIFIES 0x408410 (AudioStream::AllSettled)
//
// Expected values by hand from the disassembly. The WAV files are 8-bit
// mono at 1000 samples a second, so that a tick of sound is one byte: a
// stream buffers 7000 bytes, reads 4000 ahead at its start (4 x the
// service interval of 1000 ticks) and hands its channel 250 bytes at
// first (the channel's ChunkTime), 500 at most afterwards.
//
// The test writes and removes small .wav files in its working directory.
#include "audio/audiocontroller.h"
#include "audio/audiostream.h"
#include "file/fileclass.h"
#include "file/ramfileclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "runtime/fixes.h"

#include <cstdint>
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

unsigned long long now = 0;

unsigned long long Clock()
{
	return now;
}

constexpr int Full = 0x4000 << 16;

std::string calls;
int startResult = 0;

void DriverStop(AudioChannelTag * channel)
{
	calls += 'S';
	channel->Flags &= ~5u; // what the device does
}
void DriverLock(AudioChannelTag *) { calls += 'L'; }
void DriverUnlock(AudioChannelTag *) { calls += 'U'; }
int DriverStart(AudioChannelTag *)
{
	calls += 'G';
	return startResult;
}
void DriverPause(AudioChannelTag *) { calls += 'P'; }
void DriverResume(AudioChannelTag *) { calls += 'R'; }

AudioDriverTag driver;
AudioDeviceTag device;
AudioChannelTag channels[2];

void SetUp()
{
	driver.Stop = DriverStop;
	driver.Lock = DriverLock;
	driver.Unlock = DriverUnlock;
	driver.Start = DriverStart;
	driver.Pause = DriverPause;
	driver.Resume = DriverResume;
	device.Channels.InitHead();
	device.Levels.Init();
	for (AudioChannelTag & channel : channels) {
		channel.Driver = &driver;
		channel.Device = &device;
		channel.Group = 1;
		channel.ChunkTime = 250;
		channel.AheadTime = 100;
		channel.Levels.Init();
		device.Channels.AddTail(&channel);
	}
	AudioStream::List.InitHead();
	Audio::StreamInterval = 1000;
}

void Put16(std::vector<unsigned char> & bytes, unsigned value)
{
	bytes.push_back(static_cast<unsigned char>(value));
	bytes.push_back(static_cast<unsigned char>(value >> 8));
}

void Put32(std::vector<unsigned char> & bytes, unsigned value)
{
	Put16(bytes, value & 0xFFFF);
	Put16(bytes, value >> 16);
}

void PutTag(std::vector<unsigned char> & bytes, char const * tag)
{
	bytes.insert(bytes.end(), tag, tag + 4);
}

// A "fmt " chunk of `size` bytes (the fields that fit).
void PutFormat(std::vector<unsigned char> & bytes, unsigned size, unsigned tag, unsigned channelCount, unsigned rate,
	unsigned blockAlign, unsigned bits)
{
	PutTag(bytes, "fmt ");
	Put32(bytes, size);
	std::vector<unsigned char> body;
	Put16(body, tag);
	Put16(body, channelCount);
	Put32(body, rate);
	Put32(body, 0x11223344); // the file's bytes per second: not used
	Put16(body, blockAlign);
	Put16(body, bits);
	Put16(body, 0x5A5A);
	Put16(body, 0x6B6B);
	body.resize(size);
	bytes.insert(bytes.end(), body.begin(), body.end());
}

void PutHeader(std::vector<unsigned char> & bytes)
{
	PutTag(bytes, "RIFF");
	Put32(bytes, 0);
	PutTag(bytes, "WAVE");
}

void PutData(std::vector<unsigned char> & bytes, unsigned count)
{
	PutTag(bytes, "data");
	Put32(bytes, count);
	for (unsigned i = 0; i < count; ++i) {
		bytes.push_back(static_cast<unsigned char>(i * 7 + 3));
	}
}

// An 8-bit mono PCM file of `rate` samples a second: a 44-byte header and
// `count` data bytes.
std::vector<unsigned char> PlainWav(unsigned rate, unsigned count)
{
	std::vector<unsigned char> bytes;
	PutHeader(bytes);
	PutFormat(bytes, 16, 1, 1, rate, 1, 8);
	PutData(bytes, count);
	return bytes;
}

bool WriteFile(char const * name, std::vector<unsigned char> const & bytes)
{
	std::FILE * const file = std::fopen(name, "wb");
	if (file == nullptr) {
		return false;
	}
	std::size_t const written = std::fwrite(bytes.data(), 1, bytes.size(), file);
	std::fclose(file);
	return written == bytes.size();
}

struct Parsed
{
	bool Ok = false;
	int DataSize = -7;
	int Position = 0;
	AudioSampleData Sample;
};

Parsed Parse(std::vector<unsigned char> bytes, bool open = true)
{
	Parsed parsed;
	parsed.Sample.BlockAlign = 0x77;
	parsed.Sample.Flags = 0x88;
	RAMFileClass file(reinterpret_cast<char *>(bytes.data()), static_cast<int>(bytes.size()));
	if (open) {
		file.Open(FileAccessMode::Read);
		file.Seek(5, FileSeekMode::Set); // the reader starts over at 0
	}
	parsed.Ok = Audio::ReadWAVFile(&file, &parsed.Sample, &parsed.DataSize);
	parsed.Position = file.Offset;
	return parsed;
}

void TestReadWAVFile()
{
	// 16-bit stereo PCM at 22050, an unknown chunk before the format.
	{
		std::vector<unsigned char> bytes;
		PutHeader(bytes);
		PutTag(bytes, "LIST");
		Put32(bytes, 6);
		bytes.insert(bytes.end(), 6, 0xEE);
		PutFormat(bytes, 16, 1, 2, 22050, 4, 16);
		PutData(bytes, 40);
		Parsed const parsed = Parse(bytes);
		Check("ReadWAVFile: PCM", parsed.Ok && parsed.DataSize == 40);
		Check("ReadWAVFile: PCM format", parsed.Sample.Data == 4 && parsed.Sample.Format == 0 && parsed.Sample.SampleRate == 22050
			&& parsed.Sample.NumChannels == 2 && parsed.Sample.BytesPerSample == 2 && parsed.Sample.ByteRate == 88200);
		Check("ReadWAVFile: PCM leaves BlockAlign and Flags", parsed.Sample.BlockAlign == 0x77 && parsed.Sample.Flags == 0x88);
		// 12 + 14 + 24 + 8 bytes before the data.
		Check("ReadWAVFile: the file stands at the data", parsed.Position == 58);
	}
	// IMA ADPCM, mono, blocks of 512 bytes, a 20-byte format chunk: two
	// bytes per sample, a quarter of the byte rate.
	{
		std::vector<unsigned char> bytes;
		PutHeader(bytes);
		PutFormat(bytes, 20, 0x11, 1, 22050, 512, 4);
		PutData(bytes, 10);
		Parsed const parsed = Parse(bytes);
		Check("ReadWAVFile: ADPCM", parsed.Ok && parsed.DataSize == 10 && parsed.Sample.Format == 1
			&& parsed.Sample.BlockAlign == 512 && parsed.Sample.BytesPerSample == 2 && parsed.Sample.NumChannels == 1
			&& parsed.Sample.ByteRate == 11025 && parsed.Sample.Data == 4);
	}
	// Any other format tag fails, after the data size was stored.
	{
		std::vector<unsigned char> bytes;
		PutHeader(bytes);
		PutFormat(bytes, 16, 2, 1, 8000, 1, 8);
		PutData(bytes, 9);
		Parsed const parsed = Parse(bytes);
		Check("ReadWAVFile: an unknown format tag", !parsed.Ok && parsed.DataSize == 9 && parsed.Sample.Data == 0
			&& parsed.Sample.SampleRate == 0);
	}
	// Data before any format.
	{
		std::vector<unsigned char> bytes;
		PutHeader(bytes);
		PutData(bytes, 5);
		PutFormat(bytes, 16, 1, 1, 8000, 1, 8);
		Parsed const parsed = Parse(bytes);
		Check("ReadWAVFile: data before the format", !parsed.Ok && parsed.DataSize == 5);
	}
	// No data chunk.
	{
		std::vector<unsigned char> bytes;
		PutHeader(bytes);
		PutFormat(bytes, 16, 1, 1, 8000, 1, 8);
		Parsed const parsed = Parse(bytes);
		Check("ReadWAVFile: no data chunk", !parsed.Ok && parsed.DataSize == 0);
	}
	// Not RIFF, not WAVE, too short.
	{
		std::vector<unsigned char> bytes = PlainWav(1000, 4);
		bytes[0] = 'X';
		Check("ReadWAVFile: not RIFF", !Parse(bytes).Ok && Parse(bytes).DataSize == 0);
		bytes[0] = 'R';
		bytes[11] = 'X';
		Check("ReadWAVFile: not WAVE", !Parse(bytes).Ok);
		bytes[11] = 'E';
		Check("ReadWAVFile: whole again", Parse(bytes).Ok && Parse(bytes).DataSize == 4 && Parse(bytes).Position == 44);
		bytes.resize(11);
		Check("ReadWAVFile: shorter than the header", !Parse(bytes).Ok);
	}
	// The file must be open: a closed memory file gives the header and is
	// then found closed.
	{
		Parsed const parsed = Parse(PlainWav(1000, 4), false);
		Check("ReadWAVFile: a closed file", !parsed.Ok && parsed.DataSize == 0);
	}
	// A format chunk of 14 bytes is read into 18 zero bytes: no sample
	// width, so no byte rate.
	{
		std::vector<unsigned char> bytes;
		PutHeader(bytes);
		PutFormat(bytes, 14, 1, 2, 8000, 2, 8);
		PutData(bytes, 3);
		Parsed const parsed = Parse(bytes);
		Check("ReadWAVFile: a short format chunk", parsed.Ok && parsed.DataSize == 3 && parsed.Sample.BytesPerSample == 0
			&& parsed.Sample.ByteRate == 0 && parsed.Sample.NumChannels == 2 && parsed.Sample.SampleRate == 8000);
	}
	// A second format chunk replaces the first.
	{
		std::vector<unsigned char> bytes;
		PutHeader(bytes);
		PutFormat(bytes, 16, 1, 2, 8000, 2, 8);
		PutFormat(bytes, 16, 1, 1, 4000, 2, 16);
		PutData(bytes, 3);
		Parsed const parsed = Parse(bytes);
		Check("ReadWAVFile: the last format chunk counts", parsed.Ok && parsed.Sample.NumChannels == 1
			&& parsed.Sample.SampleRate == 4000 && parsed.Sample.ByteRate == 8000);
	}
	// No file; no place for the size.
	{
		AudioSampleData sample;
		int size = 5;
		Check("ReadWAVFile: no file", !Audio::ReadWAVFile(nullptr, &sample, &size) && size == 0);
		std::vector<unsigned char> bytes = PlainWav(1000, 4);
		RAMFileClass file(reinterpret_cast<char *>(bytes.data()), static_cast<int>(bytes.size()));
		file.Open(FileAccessMode::Read);
		// FIX WavNoDataSize: the executable writes the size through the
		// null pointer (a fault).
		if constexpr (Fixes::Enabled) {
			Check("ReadWAVFile: no place for the data size", Audio::ReadWAVFile(&file, &sample, nullptr)
				&& sample.ByteRate == 1000);
		}
	}
}

bool Reset(AudioChannelTag const & channel)
{
	return channel.Group == 1 && channel.Flags == 0 && channel.Event == nullptr && channel.Fill == nullptr
		&& channel.unknown_B8 == 0 && channel.Callback == nullptr && channel.PieceDoneHandler == &AudioChannelTag::PieceDone
		&& channel.unknown_168 == 0;
}

void TestCreateAndDestroy()
{
	AudioChannelTag & first = channels[0];
	AudioChannelTag & second = channels[1];

	Check("Create: no device", AudioStream::Create(nullptr, 3000) == nullptr);
	if constexpr (Fixes::Enabled) {
		// No free channel: both are of another group. The executable
		// clears the null channel's level words (a fault); FIX
		// AudioStreamNoChannel makes it the failure.
		first.Group = 2;
		second.Group = 2;
		Check("Create: no channel (fixed)", AudioStream::Create(&device, 3000) == nullptr && AudioStream::List.Count() == 0);
		first.Group = 1;
		second.Group = 1;
	}

	first.unknown_90 = 1;
	first.unknown_94 = 2;
	first.unknown_98 = 3;
	first.unknown_9C = 4;
	calls.clear();
	AudioStream * const stream = AudioStream::Create(&device, 3000);
	Check("Create: made", stream != nullptr);
	if (stream == nullptr) {
		return;
	}
	Check("Create: less than 7000 ticks means 7000", stream->BufferTime == 7000);
	Check("Create: the device and its first free channel", stream->Device == &device && stream->Channel == &first
		&& first.Group == 0x1000 && first.Flags == 8 && calls == "LU");
	Check("Create: the channel's callbacks are the stream's", first.Event == stream && first.Fill == &AudioStream::FillChannel
		&& first.unknown_B8 == reinterpret_cast<std::intptr_t>(&AudioStream::ChannelFinished)
		&& first.Callback == &AudioStream::ChannelHalted);
	Check("Create: the channel's level words are cleared", first.unknown_90 == 0 && first.unknown_94 == 0 && first.unknown_98 == 0
		&& first.unknown_9C == 0);
	Check("Create: named, idle, with an empty buffer", std::strcmp(stream->Name, "Audio Stream") == 0 && stream->Flags == 0
		&& stream->PauseCount == 0 && stream->Busy == 0 && stream->Buffer != nullptr && stream->Buffer->ItemCount == 0
		&& stream->In == nullptr && stream->Out == nullptr && stream->File == nullptr);
	Check("Create: the sound and the format are empty", stream->Sound.Fragments.Next == &stream->Sound.Fragments
		&& stream->Sound.Data == nullptr && stream->Format.ByteRate == 0);
	Check("Create: in the ring of streams", AudioStream::List.Count() == 1 && AudioListNode::First(&AudioStream::List) == stream);

	AudioStream * const other = AudioStream::Create(&device, 9000);
	Check("Create: a second stream on the next channel, at the front", other != nullptr && other->Channel == &second
		&& other->BufferTime == 9000 && AudioStream::List.Count() == 2 && AudioListNode::First(&AudioStream::List) == other);
	if constexpr (Fixes::Enabled) {
		// FIX AudioStreamNoChannel, as above.
		Check("Create: both channels are taken now (fixed)", AudioStream::Create(&device, 3000) == nullptr);
	}

	// The two channel callbacks: the time is noted for a stream that was
	// playing or paused; flags 1, 2, 4 and the pause count go.
	now = 777;
	stream->Flags = 0xD;
	stream->PauseCount = 3;
	stream->unknown_20 = 5;
	Check("ChannelFinished: answers 0", AudioStream::ChannelFinished(&first) == 0);
	Check("ChannelFinished: a playing stream stops", stream->Flags == 8 && stream->PauseCount == 0 && stream->unknown_20 == 777);
	now = 900;
	stream->Flags = 0xC;
	AudioStream::ChannelFinished(&first);
	Check("ChannelFinished: a stream that did not play keeps its time", stream->Flags == 8 && stream->unknown_20 == 777);
	stream->Flags = 2;
	stream->PauseCount = 1;
	AudioStream::ChannelHalted(&first);
	Check("ChannelHalted: the same for a paused stream", stream->Flags == 0 && stream->PauseCount == 0 && stream->unknown_20 == 900);

	// Destroy: out of the ring, the channel halted and new again.
	calls.clear();
	first.Flags = 9;
	stream->Flags = 1;
	now = 1000;
	stream->Destroy();
	Check("Destroy: the stream leaves the ring", AudioStream::List.Count() == 1 && AudioListNode::First(&AudioStream::List) == other);
	Check("Destroy: the channel is halted and given back", calls == "LSU" && Reset(first));
	// A busy stream's channel is not halted, but still given back.
	calls.clear();
	second.Flags = 9;
	other->Busy = 1;
	other->Destroy();
	Check("Destroy: a busy stream", calls.empty() && second.Group == 1 && second.Flags == 0 && second.Event == nullptr
		&& AudioStream::List.Count() == 0);
}

void TestPlayWAV()
{
	char const * const name = "w10y_stream_test.wav";
	char const * const smallName = "w10y_stream_small.wav";
	char const * const badName = "w10y_stream_bad.wav";
	std::vector<unsigned char> const wav = PlainWav(1000, 9000);
	Check("the test files are written", WriteFile(name, wav) && WriteFile(smallName, PlainWav(2000, 100))
		&& WriteFile(badName, std::vector<unsigned char>(64, 0x21)));

	AudioChannelTag & channel = channels[0];
	AudioStream * const stream = AudioStream::Create(&device, 3000);
	Check("a stream for PlayWAV", stream != nullptr && stream->Channel == &channel);
	if (stream == nullptr) {
		return;
	}

	// A busy stream does nothing at all.
	calls.clear();
	stream->Busy = 1;
	Check("PlayWAV: a busy stream", !stream->PlayWAV(name, false) && calls.empty() && stream->File == nullptr);
	stream->Busy = 0;

	// No such file: whatever played is halted all the same.
	Check("PlayWAV: no such file", !stream->PlayWAV("w10y_stream_none.wav", false) && calls == "LU" && stream->File == nullptr
		&& stream->In == nullptr && stream->Out == nullptr && stream->Flags == 0);
	// A file that is no WAV file stays open in the stream.
	Check("PlayWAV: not a WAV file", !stream->PlayWAV(badName, false) && stream->File != nullptr && stream->In == nullptr
		&& stream->Flags == 0 && stream->Buffer->ItemCount == 0);

	// The 9000-byte file.
	calls.clear();
	now = 5000;
	startResult = 0;
	Unsorted::IsReadingAudioFile = false;
	Check("PlayWAV: plays", stream->PlayWAV(name, false));
	Check("PlayWAV: the channel was halted, then started", calls == "LULGU");
	Check("PlayWAV: the file is open and its CD check off", stream->File != nullptr && stream->File->HasHandle()
		&& stream->File->SkipCDCheck);
	Check("PlayWAV: the format", stream->Format.Format == 0 && stream->Format.SampleRate == 1000 && stream->Format.NumChannels == 1
		&& stream->Format.BytesPerSample == 1 && stream->Format.ByteRate == 1000);
	Check("PlayWAV: the data", stream->DataSize == 9000 && stream->DataStart == 44 && stream->DataLeft == 5000);
	AudioBufferTag * const buffer = stream->Buffer;
	AudioBufferItemTag * const item = static_cast<AudioBufferItemTag *>(buffer->Items.Next);
	Check("PlayWAV: a buffer of one block of 7000 bytes", buffer->ItemCount == 1 && buffer->TotalSize == 7000
		&& item->Size == 7000 && buffer->OpenCount == 2 && stream->In == &buffer->Cursors[0]
		&& stream->Out == &buffer->Cursors[1]);
	Check("PlayWAV: 4000 bytes were read ahead", stream->In->Left() == 3000 && stream->Out->Left() == 4000
		&& std::memcmp(item->Data, wav.data() + 44, 4000) == 0);
	Check("PlayWAV: the first piece is the channel's ChunkTime", stream->Sound.Data == item->Data && stream->Sound.Size == 250
		&& stream->Sound.Format == &stream->Format && stream->ChunkSize == 250 && stream->MaxChunk == 500);
	Check("PlayWAV: the channel has the sound at full volume", channel.GetSound() == &stream->Sound && channel.Data == item->Data
		&& channel.DataSize == 250 && channel.DataLeft == 250 && channel.Levels.Volume.Target == Full && channel.Flags == 9);
	Check("PlayWAV: the stream plays since now", stream->Flags == 5 && stream->StartTime == 5000 && stream->unknown_20 == 5000
		&& stream->IsPlaying() == 1);
	Check("PlayWAV: the audio read switch is off again", !Unsorted::IsReadingAudioFile);

	// The Fill callback: the piece played leaves the buffer, the next is
	// 500 bytes at most.
	Check("FillChannel: answers 0", AudioStream::FillChannel(&channel) == 0);
	Check("FillChannel: the next piece", stream->Out->Left() == 3750 && stream->In->Left() == 3250 && stream->ChunkSize == 500
		&& channel.Data == item->Data + 250 && channel.DataSize == 500 && channel.DataLeft == 500);
	AudioStream::FillChannel(&channel);
	Check("FillChannel: and the one after", stream->Out->Left() == 3250 && channel.Data == item->Data + 750
		&& stream->ChunkSize == 500);
	// 300 bytes left to play: the 500 asked for are cut to them.
	stream->Out->Advance(2950);
	stream->ChunkSize = 0;
	AudioStream::FillChannel(&channel);
	Check("FillChannel: what is left", stream->ChunkSize == 300 && channel.DataSize == 300 && channel.Data == item->Data + 3700);
	AudioStream::FillChannel(&channel);
	Check("FillChannel: nothing left", stream->ChunkSize == 0 && channel.DataSize == 0 && stream->Out->Left() == 0
		&& stream->In->Left() == 7000);

	// Again, while it plays: halted through the device, the buffer kept.
	calls.clear();
	now = 6000;
	Check("PlayWAV: again while playing", stream->PlayWAV(name, true));
	Check("PlayWAV: stopped first", calls == "LSULGU" && stream->Flags == 5 && stream->StartTime == 6000);
	Check("PlayWAV: the same block is used again", buffer->ItemCount == 1 && static_cast<AudioBufferItemTag *>(buffer->Items.Next) == item
		&& buffer->OpenCount == 2 && stream->Out->Left() == 4000 && stream->DataLeft == 5000);

	// The device refuses the start: nothing plays, the cursors are given
	// back, the file stays open.
	calls.clear();
	startResult = 5;
	Check("PlayWAV: the device refuses", !stream->PlayWAV(name, false) && calls == "LSULGU");
	Check("PlayWAV: refused, nothing plays", stream->Flags == 0 && stream->In == nullptr && stream->Out == nullptr
		&& buffer->OpenCount == 0 && stream->File != nullptr && channel.Flags == 8);
	startResult = 0;

	// A small file at twice the rate: the buffer is made anew (14000
	// bytes), the whole file is read (flag 4 is set by the start all the
	// same), and the first piece is all there is.
	calls.clear();
	Check("PlayWAV: a small file", stream->PlayWAV(smallName, false));
	AudioBufferItemTag * const bigger = static_cast<AudioBufferItemTag *>(buffer->Items.Next);
	Check("PlayWAV: a buffer of the new size", buffer->ItemCount == 1 && buffer->TotalSize == 14000 && bigger->Size == 14000);
	Check("PlayWAV: the whole file was read", stream->DataSize == 100 && stream->DataLeft == 0 && stream->Flags == 5
		&& stream->Sound.Size == 100 && stream->ChunkSize == 100 && stream->MaxChunk == 1000 && stream->In->Left() == 13900);

	// A stream without a channel plays nothing.
	AudioStream * const mute = new AudioStream{};
	mute->InitNode();
	mute->Buffer = AudioBufferTag::Create();
	Check("PlayWAV: no channel", !mute->PlayWAV(name, false) && mute->File != nullptr && mute->In == nullptr);
	mute->Destroy();

	calls.clear();
	stream->Destroy();
	Check("Destroy: after playing", calls == "LSU" && Reset(channel) && AudioStream::List.Count() == 0);
	std::remove(name);
	std::remove(smallName);
	std::remove(badName);
}

void TestAllStreams()
{
	AudioChannelTag & first = channels[0];
	AudioChannelTag & second = channels[1];
	AudioStream * const one = AudioStream::Create(&device, 3000);
	AudioStream * const two = AudioStream::Create(&device, 3000);
	Check("two streams", one != nullptr && two != nullptr && one->Channel == &first && two->Channel == &second);
	if (one == nullptr || two == nullptr) {
		return;
	}
	one->Flags = 1;
	first.Flags = 9;
	second.Flags = 8;

	// Nothing while the stream service is not started.
	AudioStream::ListReady = 0;
	calls.clear();
	AudioStream::HaltAll();
	AudioStream::HoldAll();
	AudioStream::PauseAll();
	AudioStream::FadeOutAll();
	Check("the stream service is not started: nothing", calls.empty() && one->Busy == 0 && one->PauseCount == 0
		&& first.Levels.Volume.Target == Full && AudioStream::AllSettled() == 1);
	AudioStream::ListReady = 1;

	AudioStream::HoldAll();
	AudioStream::HoldAll();
	Check("HoldAll", one->Busy == 2 && two->Busy == 2);
	AudioStream::HaltAll();
	Check("HaltAll: held streams are left", calls.empty());
	AudioStream::UnholdAll();
	AudioStream::UnholdAll();
	AudioStream::UnholdAll();
	Check("UnholdAll: never below none", one->Busy == 0 && two->Busy == 0);

	AudioStream::PauseAll();
	Check("PauseAll", one->PauseCount == 1 && two->PauseCount == 1 && one->Flags == 2 && two->Flags == 0 && first.Flags == 0xC
		&& second.Flags == 8 && calls == "LULPU");
	AudioStream::PauseAll();
	Check("PauseAll: a second pause only counts", one->PauseCount == 2 && calls == "LULPU");
	AudioStream::ResumeAll();
	Check("ResumeAll: still paused once", one->PauseCount == 1 && one->Flags == 2 && calls == "LULPU");
	calls.clear();
	AudioStream::ResumeAll();
	Check("ResumeAll", one->PauseCount == 0 && two->PauseCount == 0 && one->Flags == 1 && first.Flags == 9 && calls == "LULRU");

	// The fades: `two` is listed first (the newest stream is at the
	// front), but every stream is told.
	now = 2000;
	AudioStream::FadeOutAll();
	Check("FadeOutAll", first.Levels.Volume.Target == 0 && second.Levels.Volume.Target == 0
		&& (first.Levels.Volume.Flags & VolumeStruct::Immediate) == 0 && first.Levels.Volume.Current == Full);
	Check("AllSettled: a playing stream's level is on its way", AudioStream::AllSettled() == 0);
	one->Flags = 0;
	Check("AllSettled: only playing streams count", AudioStream::AllSettled() == 1);
	one->Flags = 1;
	first.Levels.Volume.Current = 0;
	Check("AllSettled: the level arrived", AudioStream::AllSettled() == 1);
	AudioStream::FadeInAll();
	Check("FadeInAll", first.Levels.Volume.Target == Full && second.Levels.Volume.Target == Full
		&& AudioStream::AllSettled() == 0);

	calls.clear();
	AudioStream::HaltAll();
	Check("HaltAll", calls == "LULSU" && one->Flags == 0 && first.Flags == 8);

	AudioStream::ListReady = 0;
	one->Destroy();
	two->Destroy();
}

} // namespace

int main()
{
	Game::AudioGetTimeCallback = &Clock;
	SetUp();
	TestReadWAVFile();
	TestCreateAndDestroy();
	TestPlayWAV();
	TestAllStreams();
	Game::AudioGetTimeCallback = nullptr;

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
