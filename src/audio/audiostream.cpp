#include "audio/audiostream.h"

#include "audio/audiocontroller.h"
#include "file/ccfileclass.h"
#include "file/rawfileclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "runtime/fixes.h"

#include <cstdlib>
#include <cstring>
#include <new>

AudioStream * AudioStream::Instance = nullptr; // 0xB1D4D8
AudioListNode AudioStream::List;               // 0x87E810
int AudioStream::ListReady = 0;                // 0x87E81C

// gamemd 0x407F40 AudioStream::Halt() (?)
void AudioStream::Halt()
{
	if (Busy == 0 && Channel != nullptr) {
		// EnterCriticalSection(0x87E7F8) .. LeaveCriticalSection around
		// the call in the executable.
		Channel->Halt();
	}
}

// gamemd 0x408070 AudioStream::IsPlaying() const (?)
unsigned AudioStream::IsPlaying() const
{
	return Flags & 1;
}

// gamemd 0x4080B0 AudioStream::FadeIn() (?)
void AudioStream::FadeIn()
{
	Channel->Levels.Volume.Fade(0x4000); // +0x14, +0x10; a tail jump
}

// gamemd 0x4080C0 AudioStream::FadeOut() (?)
void AudioStream::FadeOut()
{
	Channel->Levels.Volume.Fade(0);
}

// gamemd 0x4080D0 AudioStream::IsFading() const (?)
int AudioStream::IsFading() const
{
	if ((Flags & 1) != 0 && Channel->Levels.Volume.Current != Channel->Levels.Volume.Target) {
		return 1;
	}
	return 0;
}

// gamemd 0x4080F0 AudioStream::WaitForFade() (?)
void AudioStream::WaitForFade()
{
	// The deadline: the clock now plus the level's Duration (+0x20 of the
	// channel), a 64-bit sum.
	unsigned long long const deadline = Game::AudioGetTime() + Channel->Levels.Volume.Duration; // 0x4093B0
	while ((Flags & 1) != 0 && Channel->Levels.Volume.Current != Channel->Levels.Volume.Target) { // +0x0C; channel +0x14, +0x18
		if (Game::AudioGetTime() >= deadline) {
			return;
		}
		Game::CallBack(); // 0x48D080
	}
}

// gamemd 0x407B40 AudioStream::SetChannel94(std::intptr_t) (?)
void AudioStream::SetChannel94(std::intptr_t value)
{
	Channel->unknown_94 = value;
}

// gamemd 0x407B50 AudioStream::SetChannel9C(std::intptr_t) (?)
void AudioStream::SetChannel9C(std::intptr_t value)
{
	Channel->unknown_9C = value;
}

// gamemd 0x408080 AudioStream::SetName(char const *) (?)
void AudioStream::SetName(char const * name)
{
	std::strncpy(Name, name, 0x50);
	Name[0x4F] = '\0';
}

// gamemd 0x407F80 AudioStream::AddBusy() (?)
void AudioStream::AddBusy()
{
	++Busy; // +0x88
}

// gamemd 0x4080A0 AudioStream::GetName() (?)
char * AudioStream::GetName()
{
	return Name; // +0xA4
}

// gamemd 0x408140 AudioStream::GetValue20() const (?)
long long AudioStream::GetValue20() const
{
	return unknown_20;
}

// gamemd 0x407FB0 AudioStream::Pause() (?)
void AudioStream::Pause()
{
	if (PauseCount == 0 && Channel != nullptr) {
		// (Inside the mixer's critical section, 0x87E7F8.)
		Channel->Pause();
		if ((Flags & 1) != 0) {
			Flags = (Flags & ~1u) | 2;
		}
	}
	++PauseCount;
}

// gamemd 0x408000 AudioStream::Resume() (?)
void AudioStream::Resume()
{
	if (PauseCount == 0) {
		return;
	}
	--PauseCount;
	if (PauseCount < 0) {
		PauseCount = 0;
	}
	if (PauseCount == 0 && Channel != nullptr) {
		// (Inside the mixer's critical section, 0x87E7F8.)
		if ((Flags & 2) != 0) {
			Flags = (Flags & ~2u) | 1;
		}
		Channel->Resume();
	}
}

namespace {

unsigned Word16(unsigned char const * bytes)
{
	return static_cast<unsigned>(bytes[0]) | static_cast<unsigned>(bytes[1]) << 8;
}

unsigned Word32(unsigned char const * bytes)
{
	return Word16(bytes) | Word16(bytes + 2) << 16;
}

} // namespace

// gamemd 0x408610 Audio::ReadWAVFile(RawFileClass*, AudioSampleData*, int*)
bool Audio::ReadWAVFile(FileClass * file, AudioSampleData * sample, int * dataSize)
{
	if (dataSize != nullptr) {
		*dataSize = 0;
	}
	if (file == nullptr) {
		return false;
	}
	file->Seek(0, FileSeekMode::Set);
	unsigned char header[12] = {};
	if (file->ReadBytes(header, 12) != 12 || Word32(header) != 0x46464952 /* RIFF */
		|| Word32(header + 8) != 0x45564157 /* WAVE */ || !file->HasHandle()) {
		return false;
	}
	unsigned char * format = nullptr; // from malloc
	bool result = false;
	do {
		unsigned char chunk[8] = {};
		if (file->ReadBytes(chunk, 8) != 8) {
			break;
		}
		unsigned const id = Word32(chunk);
		unsigned const size = Word32(chunk + 4);
		if (id == 0x20746D66) { // "fmt "
			if constexpr (Fixes::Enabled) {
				// FIX WavFormatLeak: the executable leaks the block of an
				// earlier "fmt " chunk; this frees it.
				if (format != nullptr) {
					std::free(format);
				}
			}
			std::size_t const length = size < 0x12 ? 0x12 : size;
			if constexpr (Fixes::Enabled) {
				// FIX WavFormatNoBlock: the executable does not check malloc
				// and clears a block it did not get through the null pointer
				// (a fault); this ends the read. A block of 2 GB or more,
				// which no 32-bit process gets, counts as not had.
				format = size > 0x7FFFFFFF ? nullptr : static_cast<unsigned char *>(std::calloc(1, length));
				if (format == nullptr) {
					break;
				}
			} else {
				format = static_cast<unsigned char *>(std::malloc(length)); // unchecked
				std::memset(format, 0, length);
			}
			file->ReadBytes(format, static_cast<int>(size));
			// Quirk: the word after the 16 format bytes (the size of the
			// extra bytes) becomes the low word of the chunk's size.
			format[0x10] = static_cast<unsigned char>(size);
			format[0x11] = static_cast<unsigned char>(size >> 8);
		} else if (id == 0x61746164) { // "data"
			bool place = true;
			if constexpr (Fixes::Enabled) {
				// FIX WavNoDataSize: the executable writes the data size
				// through `dataSize` unchecked (a fault for null; the check
				// at the start covers only the clearing); this skips it.
				place = dataSize != nullptr;
			}
			if (place) {
				*dataSize = static_cast<int>(size);
			}
			if (format == nullptr) {
				return false;
			}
			unsigned const tag = Word16(format);
			if (tag == 0x11) {
				sample->Format = 1;
				sample->BlockAlign = Word16(format + 0xC);
				sample->BytesPerSample = 2;
			} else if (tag == 1) {
				sample->Format = 0;
				sample->BytesPerSample = Word16(format + 0xE) >> 3;
			} else {
				break;
			}
			sample->NumChannels = Word16(format + 2);
			sample->SampleRate = Word32(format + 4);
			sample->Data = 4;
			// (The file's own bytes-per-second figure is stored first and
			// overwritten at once.)
			int const rate = static_cast<int>(sample->BytesPerSample * sample->NumChannels * sample->SampleRate);
			sample->ByteRate = static_cast<unsigned>(rate);
			if (sample->Format == 1 || sample->Format == 2) {
				sample->ByteRate = static_cast<unsigned>(rate >> 2);
			}
			result = true;
			break;
		} else {
			file->Seek(static_cast<int>(size), FileSeekMode::Current);
		}
	} while (file->HasHandle());
	if (format != nullptr) {
		std::free(format);
	}
	return result;
}

// gamemd 0x4079C0 AudioStream::FillChannel(AudioChannelTag *) (?)
int AudioStream::FillChannel(AudioChannelTag * channel)
{
	AudioStream * const stream = static_cast<AudioStream *>(channel->Event);
	stream->Out->Advance(stream->ChunkSize);
	stream->Out->Available();
	stream->ChunkSize = stream->MaxChunk > stream->Out->Run ? stream->Out->Run : stream->MaxChunk;
	channel->DataSize = stream->ChunkSize;
	channel->DataLeft = stream->ChunkSize;
	channel->Data = stream->Out->Position;
	return 0;
}

// What the two callbacks at 0x407A30 and 0x407A60 do.
static void StreamStopped(AudioStream * stream)
{
	if ((stream->Flags & 3) != 0) {
		stream->unknown_20 = static_cast<long long>(Game::AudioGetTime());
	}
	stream->Flags &= ~7u;
	stream->PauseCount = 0;
}

// gamemd 0x407A30 AudioStream::ChannelFinished(AudioChannelTag *) (?)
// (From the disassembly.)
int AudioStream::ChannelFinished(AudioChannelTag * channel)
{
	StreamStopped(static_cast<AudioStream *>(channel->Event));
	return 0;
}

// gamemd 0x407A60 AudioStream::ChannelHalted(AudioChannelTag *) (?)
// (From the disassembly. It leaves 0
// in EAX, which the channel's Halt does not read.)
void AudioStream::ChannelHalted(AudioChannelTag * channel)
{
	StreamStopped(static_cast<AudioStream *>(channel->Event));
}

// gamemd 0x407860 AudioStream::Create(AudioDeviceTag *, unsigned long long) (?)
AudioStream * AudioStream::Create(AudioDeviceTag * device, unsigned long long bufferTime)
{
	if (device == nullptr) {
		return nullptr;
	}
	if (bufferTime < 7000) {
		bufferTime = 7000;
	}
	// operator new(0xF8), zero-filled, not checked: a failed allocation
	// is filled and used through null (a fault).
	AudioStream * const stream = new (std::nothrow) AudioStream{};
	if constexpr (Fixes::Enabled) {
		// FIX AudioStreamNoMemory: the executable zero-fills and uses the
		// null answer of a failed allocation (a fault); this makes no
		// stream.
		if (stream == nullptr) {
			return nullptr;
		}
	}
	stream->InitNode();
	stream->Device = device;
	stream->Channel = device->TakeChannel(0x1000);
	// The executable clears the channel's four level words before it
	// tests the channel: without a free channel it writes through null.
	bool clearLevels = true;
	if constexpr (Fixes::Enabled) {
		// FIX AudioStreamNoChannel: the executable clears the level words
		// of the null channel it got when none was free (a fault); this
		// leaves them, and the stream fails below.
		clearLevels = stream->Channel != nullptr;
	}
	if (clearLevels) {
		stream->Channel->unknown_94 = 0;
		stream->Channel->unknown_90 = 0;
		stream->Channel->unknown_98 = 0;
		stream->Channel->unknown_9C = 0;
	}
	stream->BufferTime = bufferTime;
	stream->Sound.Init();
	stream->Format.Clear();
	stream->PauseCount = 0;
	stream->Busy = 0;
	std::strcpy(stream->Name, "Audio Stream"); // 0x8162C8
	if (stream->Channel != nullptr) {
		stream->Channel->Event = stream;
		stream->Channel->Fill = &FillChannel;                                               // 0x4079C0
		stream->Channel->unknown_B8 = reinterpret_cast<std::intptr_t>(&ChannelFinished);    // 0x407A30
		stream->Channel->Callback = &ChannelHalted;                                         // 0x407A60
		stream->Buffer = AudioBufferTag::Create();
		if (stream->Buffer != nullptr) {
			// (Inside the mixer's critical section, 0x87E7F8.)
			List.AddHead(stream);
			return stream;
		}
	}
	stream->Destroy();
	return nullptr;
}

// gamemd 0x407A90 AudioStream::Destroy() (?)
void AudioStream::Destroy()
{
	if (Prev != this) {
		// (Inside the mixer's critical section, 0x87E7F8.)
		Remove();
	}
	if (Busy == 0 && Channel != nullptr) {
		// (Inside the critical section as well.)
		Channel->Halt();
	}
	if (In != nullptr) {
		In->Close();
		In = nullptr;
	}
	if (Out != nullptr) {
		Out->Close();
		Out = nullptr;
	}
	if (Buffer != nullptr) {
		Buffer->Destroy();
	}
	if (Channel != nullptr) {
		Channel->Release();
	}
	if (File != nullptr) {
		delete File;
	}
	delete this;
}

// gamemd 0x407B60 AudioStream::PlayWAV(const char*, bool)
bool AudioStream::PlayWAV(char const * fileName, bool skipRawFile)
{
	if (Busy != 0) {
		return false;
	}
	if (Channel != nullptr) {
		// (Inside the mixer's critical section, 0x87E7F8.)
		Channel->Halt();
	}
	if (File != nullptr) {
		delete File;
		File = nullptr;
	}
	if (!skipRawFile) {
		File = new (std::nothrow) RawFileClass(fileName);
		if (File != nullptr && !File->Exists(false)) {
			delete File;
			File = nullptr;
		}
	}
	if (File == nullptr) {
		File = new (std::nothrow) CCFileClass(fileName);
	}
	bool usable = false;
	if (File != nullptr) {
		// (Open's answer is tested as a whole register, not as a byte.)
		if (!File->Exists(false) || !File->Open(FileAccessMode::Read)) {
			delete File;
			File = nullptr;
		} else {
			File->SkipCDCheck = true;
			usable = Audio::ReadWAVFile(File, &Format, &DataSize);
		}
	}
	// Without a channel the executable reads its ChunkTime at address
	// 0x1A8; such a stream plays nothing here.
	if (usable && Channel != nullptr) {
		DataLeft = DataSize;
		DataStart = File->Seek(0, FileSeekMode::Current);
		if (In != nullptr) {
			In->Close();
			In = nullptr;
		}
		if (Out != nullptr) {
			Out->Close();
			Out = nullptr;
		}
		AudioBufferTag * const buffer = Buffer;
		int const wanted = Format.BytesForTime(static_cast<long long>(BufferTime));
		MaxChunk = Format.BytesForTime(Channel->ChunkTime * 2);
		if (buffer->GetTotalSize() != wanted) {
			buffer->FreeItems();
			AudioBufferItemTag * const item = AudioBufferItemTag::Create(wanted, 0);
			if (item != nullptr) {
				buffer->AddItem(item);
			}
		}
		if (buffer->GetTotalSize() == wanted) {
			Buffer->Rewind();
			In = Buffer->Open(0);
			Out = Buffer->Open(1);
			if (In != nullptr && Out != nullptr) {
				// How far to read ahead, in ticks: unsigned 64-bit
				// comparisons.
				unsigned long long ahead = static_cast<unsigned long long>(Channel->AheadTime) * 2;
				unsigned long long const service = Audio::StreamInterval * 4;
				if (!(ahead > service)) {
					ahead = service;
				}
				if (ahead <= 4000) {
					ahead = 4000;
				}
				// (From here to the flag test inside the mixer's critical
				// section, 0x87E7F8.)
				int amount;
				if (ahead != 0) {
					amount = Format.BytesForTime(static_cast<long long>(ahead));
					if (amount > DataLeft) {
						amount = DataLeft;
					}
				} else {
					amount = DataLeft; // never: ahead is 4000 at least
				}
				int got = 0;
				Unsorted::IsReadingAudioFile = true;
				int const status = In->Transfer(File, amount, &got);
				Unsorted::IsReadingAudioFile = false;
				DataLeft -= got;
				if (DataLeft <= 0 || status == 2 || status == 0) {
					Flags &= ~4u;
				}
				if (got != 0) {
					Out->Available();
					Sound.Data = Out->Position;
					Sound.Size = Format.BytesForTime(Channel->ChunkTime);
					if (Sound.Size > Out->Run) {
						Sound.Size = Out->Run;
					}
					Sound.Format = &Format;
					ChunkSize = Sound.Size;
					Channel->Levels.Volume.Set(0x4000);
					Channel->SetSound(&Sound);
					Flags |= 1;
					if (Channel->Start() == 0) {
						StartTime = Game::AudioGetTime();
						unknown_20 = static_cast<long long>(StartTime);
						Flags |= 4;
						return true;
					}
					Flags &= ~1u;
					In->Close();
					In = nullptr;
					Out->Close();
					Out = nullptr;
				}
			}
		}
	}
	if (In != nullptr) {
		In->Close();
		In = nullptr;
	}
	if (Out != nullptr) {
		Out->Close();
		Out = nullptr;
	}
	return false;
}

// gamemd 0x4081A0 AudioStream::HaltAll() (?)
void AudioStream::HaltAll()
{
	if (ListReady == 0) {
		return;
	}
	for (AudioListNode * node = AudioListNode::First(&List); node != nullptr; node = AudioListNode::Next_(node)) {
		static_cast<AudioStream *>(node)->Halt(); // 0x407F40, inline
	}
}

// gamemd 0x407F90 AudioStream::RemoveBusy() (?)
void AudioStream::RemoveBusy()
{
	--Busy; // +0x88
	if (Busy < 0) {
		Busy = 0;
	}
}

// gamemd 0x408150 AudioStream::ClearStartedAll() (?)
void AudioStream::ClearStartedAll()
{
	if (ListReady == 0) { // 0x87E81C
		return;
	}
	// The first stream is read before EnterCriticalSection (0x7E11E8) of
	// 0x87E7F8, which is left out with its LeaveCriticalSection (0x7E11EC).
	for (AudioListNode * node = AudioListNode::First(&List); node != nullptr; node = AudioListNode::Next_(node)) { // 0x87E810
		static_cast<AudioStream *>(node)->Flags &= ~4u; // +0x0C
	}
}

// gamemd 0x408200 AudioStream::HoldAll() (?)
void AudioStream::HoldAll()
{
	if (ListReady == 0) {
		return;
	}
	for (AudioListNode * node = AudioListNode::First(&List); node != nullptr; node = AudioListNode::Next_(node)) {
		++static_cast<AudioStream *>(node)->Busy;
	}
}

// gamemd 0x408230 AudioStream::UnholdAll() (?)
void AudioStream::UnholdAll()
{
	if (ListReady == 0) {
		return;
	}
	for (AudioListNode * node = AudioListNode::First(&List); node != nullptr; node = AudioListNode::Next_(node)) {
		AudioStream * const stream = static_cast<AudioStream *>(node);
		--stream->Busy;
		if (stream->Busy < 0) {
			stream->Busy = 0;
		}
	}
}

// gamemd 0x408270 AudioStream::PauseAll() (?)
void AudioStream::PauseAll()
{
	if (ListReady == 0) {
		return;
	}
	for (AudioListNode * node = AudioListNode::First(&List); node != nullptr; node = AudioListNode::Next_(node)) {
		static_cast<AudioStream *>(node)->Pause(); // 0x407FB0, inline
	}
}

// gamemd 0x4082F0 AudioStream::ResumeAll() (?)
void AudioStream::ResumeAll()
{
	if (ListReady == 0) {
		return;
	}
	for (AudioListNode * node = AudioListNode::First(&List); node != nullptr; node = AudioListNode::Next_(node)) {
		static_cast<AudioStream *>(node)->Resume(); // 0x408000, inline
	}
}

// gamemd 0x408390 AudioStream::FadeOutAll() (?)
void AudioStream::FadeOutAll()
{
	if (ListReady == 0) {
		return;
	}
	for (AudioListNode * node = AudioListNode::First(&List); node != nullptr; node = AudioListNode::Next_(node)) {
		static_cast<AudioStream *>(node)->Channel->Levels.Volume.Fade(0);
	}
}

// gamemd 0x4083D0 AudioStream::FadeInAll() (?)
void AudioStream::FadeInAll()
{
	if (ListReady == 0) {
		return;
	}
	for (AudioListNode * node = AudioListNode::First(&List); node != nullptr; node = AudioListNode::Next_(node)) {
		static_cast<AudioStream *>(node)->Channel->Levels.Volume.Fade(0x4000);
	}
}

// gamemd 0x408410 AudioStream::AllSettled() (?)
int AudioStream::AllSettled()
{
	if (ListReady == 0) {
		return 1;
	}
	for (AudioListNode * node = AudioListNode::First(&List); node != nullptr; node = AudioListNode::Next_(node)) {
		AudioStream const * const stream = static_cast<AudioStream *>(node);
		if ((stream->Flags & 1) != 0 && stream->Channel->Levels.Volume.Current != stream->Channel->Levels.Volume.Target) {
			return 0;
		}
	}
	return 1;
}
