#include "audio/vqasound.h"

#include "audio/audiocontroller.h"
#include "game/gameoptionsclass.h"
#include "movie/vqalibrary.h"
#include "platform/mmtimer.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/tickclock.h"

#include <cstring>

// gamemd 0x4125F0 FUN_004125F0()
int Audio_Unknown4125F0()
{
	return 1;
}

// gamemd 0x412600 FUN_00412600()
int Audio_Unknown412600()
{
	return 1;
}

VQASoundStream VQASound::Stream;                                   // 0x887778
int (*VQASound::Fill)(VQAHandle * handle) = nullptr;                // 0x88776C
int (*VQASound::Release)(VQAHandle * handle, void * buffer) = nullptr; // 0x887770

namespace {

// DSBSTATUS_LOOPING and DSERR_BUFFERLOST, which platform/dsound.h does not
// declare.
constexpr unsigned StatusLooping = 0x4;
constexpr int BufferLost = static_cast<int>(0x88780096u);
// DSCAPS_EMULDRIVER, in the caps' flags (the word after the size).
constexpr unsigned EmulatedDriver = 0x20;

// The stream of `handle`: the entry its +0x34 index names, always 0 here
// (a table of one; see the header).
VQASoundStream & StreamOf(VQAHandle * handle)
{
	(void)handle->SoundStream; // +0x34
	return VQASound::Stream;
}

// The buffer stopped, released and forgotten, the slots emptied (handler
// commands 3 and 7, inlined twice in the executable).
void ReleaseBuffer(VQASoundStream & stream)
{
	stream.Buffer->Stop();    // +0x48
	stream.Buffer->Release(); // +0x08
	stream.Buffer = nullptr;
	stream.QueueSlot = 0;
	stream.PlaySlot = 0;
	stream.SlotFull[0] = 0;
	stream.SlotFull[1] = 0;
}

// The volume set again from the options: VoiceVolume (0xA8EB9C) times 255,
// truncated (_ftol 0x7C5F00); DirectSound gets the low byte's decibels.
void SetVolume(VQASoundStream & stream)
{
	stream.Volume = FPU::Ftol(static_cast<double>(GameOptionsClass::Instance.VoiceVolume) * 255.0); // 0x7E2220
	stream.Buffer->SetVolume(Audio::VolumeToDecibels(stream.Volume & 0xFF)); // 0x40A900; slot +0x3C
}

// rep movs: nothing for no bytes (whatever the pointers).
void Copy(void * target, void const * source, unsigned bytes)
{
	if (bytes != 0) {
		std::memcpy(target, source, bytes);
	}
}

// Handler command 8, and Start for a paused stream.
int ResumePlaying(VQASoundStream & stream)
{
	if (!stream.IsOpen || stream.Buffer == nullptr) {
		return -13;
	}
	if (stream.Buffer->Play(0, 0, Platform::DSBPLAY_LOOPING) != Platform::DS_OK) { // +0x30
		return -13;
	}
	// The pause is taken out of the play time (the log line "PauseAdjust"
	// is dropped).
	stream.StartTicks = TickClock::Ticks() - stream.LastTicks; // 0x4E24A0
	stream.Flags &= ~1u;
	return -1;
}

} // namespace

// gamemd 0x4116A0 VQASound::Clock(VQAHandle *) (?)
unsigned VQASound::Clock(VQAHandle * handle)
{
	VQASoundStream & stream = StreamOf(handle);
	if ((stream.Flags & 1) != 0) { // +0x28
		return stream.Time; // +0x20 (a log line dropped)
	}
	unsigned const ticks = TickClock::Ticks() - stream.StartTicks; // 0x4E24A0; +0x1C
	unsigned const size = stream.BufferSize; // +0x90
	unsigned const slot = static_cast<unsigned>(handle->Config.Unknown5C); // +0x9C
	unsigned bytes = stream.SlotsPlayed * slot; // +0x94
	unsigned const silent = static_cast<unsigned>(handle->Unknown38); // +0x38
	unsigned const lastWrite = stream.LastWrite; // +0x98
	if (stream.Buffer != nullptr) {
		unsigned play = 0;
		unsigned write = 0;
		if (stream.Buffer->GetCurrentPosition(&play, &write) == Platform::DS_OK) { // +0x10
			if (lastWrite != 0) {
				bytes += play;
			} else {
				unsigned const half = size >> 1;
				if (play >= half) {
					bytes += play - half;
				} else if (bytes != 0) {
					bytes += play + half;
				}
			}
		}
	}
	unsigned place = bytes - slot * silent;
	if (place > bytes) {
		place = 0; // more silence than sound
	} else if (place != 0 && place <= stream.LastBytes) { // +0x14
		// No new place: the last answer moves on with the clock.
		if (ticks > stream.LastTicks) { // +0x18
			stream.Time += ticks - stream.LastTicks;
			stream.LastTicks = ticks;
		}
		return stream.Time;
	}
	stream.LastBytes = place;
	stream.LastTicks = ticks;
	unsigned const sampleBytes = static_cast<unsigned>(handle->AudioBits >> 3) * handle->AudioChannels; // +0x3F, +0x3E
	// The executable divides by both unchecked (a fault for a format of
	// no bytes a sample or no rate); 0 here.
	if (sampleBytes == 0 || handle->AudioRate == 0) { // +0x3C
		stream.Time = 0;
		return 0;
	}
	unsigned time = place / sampleBytes * 60 / handle->AudioRate;
	unsigned const latency = static_cast<unsigned>(handle->Config.SoundLatency); // +0xC4
	time = time >= latency ? time - latency : 0;
	stream.Time = time;
	return time;
}

// gamemd 0x411820 VQASound::Handler(VQAHandle *, int, void *, int) (?)
int VQASound::Handler(VQAHandle * handle, int command, void * data, int size)
{
	VQASoundStream & stream = StreamOf(handle);
	switch (command) {
	case 1:
		handle->Config.Timer = &NoSoundClock; // +0x50; 0x412540
		handle->Config.TimerRate = 60;        // +0x78
		return -1;
	case 2:
		return Open(handle, static_cast<VQAAudioFormat const *>(data), size); // 0x411B20
	case 3:
		// The log lines of each step are dropped; DeleteCriticalSection
		// of +0xA0 is left out (see the header).
		if (stream.IsOpen) {
			if (stream.Buffer != nullptr) {
				ReleaseBuffer(stream);
			}
			Platform::Time_Kill_Event(stream.TimerId); // 0x7E1528
			stream.TimerId = 0;
			Platform::Time_End_Period(16); // 0x7E152C
			stream.IsOpen = false;
		}
		return -1;
	case 4:
		return Start(handle); // 0x411DF0
	case 5:
		return Queue(handle, data, static_cast<unsigned>(size)); // 0x412000
	case 6:
		if (stream.IsOpen && stream.Buffer != nullptr) {
			stream.Buffer->Stop(); // +0x48
		}
		stream.Flags |= 1;
		return -1;
	case 7:
		if (stream.Buffer != nullptr) {
			ReleaseBuffer(stream);
		}
		return -1;
	case 8:
		return ResumePlaying(stream);
	default:
		return -1;
	}
}

// gamemd 0x411B20 VQASound::Open(VQAHandle *, VQAAudioFormat const *, int) (?)
int VQASound::Open(VQAHandle * handle, VQAAudioFormat const * format, int size)
{
	Platform::IDirectSound * const sound = static_cast<Platform::IDirectSound *>(Audio::DirectSound()); // 0x40A7A0
	// The log lines (the thread's id among them) are dropped.
	if (!Audio::HasDevice()) { // 0x407000
		return -13;
	}
	// The first free entry of the table of one (index 1: none).
	if (Stream.IsOpen || size != 0x10) {
		return -13;
	}
	handle->SoundStream = 0;          // +0x34: the entry's index
	VQASoundStream & stream = Stream;
	stream = VQASoundStream{};        // 0x2F words cleared
	stream.IsOpen = true;
	stream.Volume = handle->Config.Volume; // +0xA4
	// InitializeCriticalSection of +0xA0 is left out.
	if (handle->Config.Unknown60 != -1) { // +0xA0
		stream.Rate = static_cast<unsigned short>(handle->Config.Unknown60);
	} else if (static_cast<unsigned>(handle->Config.Unknown30) == handle->FrameRate) { // +0x70, +0x0E
		stream.Rate = format->Rate;
	} else {
		// The executable divides by the header's rate unchecked (a fault
		// for 0).
		if constexpr (Fixes::Enabled) {
			// FIX VQASoundZeroFrameRate: the executable divides by a VQA
			// header's frame rate of 0 (a divide fault); this takes the
			// format's rate.
			if (handle->FrameRate == 0) {
				stream.Rate = format->Rate;
			} else {
				stream.Rate = static_cast<unsigned short>(format->Rate * static_cast<unsigned>(handle->Config.Unknown30) / handle->FrameRate);
			}
		} else {
			stream.Rate = static_cast<unsigned short>(format->Rate * static_cast<unsigned>(handle->Config.Unknown30) / handle->FrameRate);
		}
	}
	Platform::Caps caps{};
	caps.Size = 0x60;
	// A device without the DirectSound object faults here.
	if constexpr (Fixes::Enabled) {
		// FIX VQASoundNoDirectSound: the executable asks a null DirectSound
		// object for its caps (a fault); this asks nothing (read as a card
		// that is not emulated).
		if (sound != nullptr) {
			sound->GetCaps(&caps); // +0x10, its answer not read
		}
	} else {
		sound->GetCaps(&caps); // +0x10, its answer not read
	}
	if ((caps.Words[0] & EmulatedDriver) == 0) {
		handle->Config.SoundLatency = 0; // +0xC4
	}
	stream.Channels = format->Channels; // +0x02
	stream.Bits = format->Bits;         // +0x03
	stream.Unknown24 = format->Unknown04;
	Fill = format->Fill;       // +0x08
	Release = format->Release; // +0x0C
	if (Platform::Time_Begin_Period(16) == Platform::TIMERR_NOCANDO) { // 0x7E1538
		return -13;
	}
	stream.TimerId = Platform::Time_Set_Event(16, 1, &TimerTick, reinterpret_cast<std::uintptr_t>(handle),
		Platform::TIME_PERIODIC); // 0x7E1534; 0x4123A0
	return stream.TimerId != 0 ? -1 : -13;
}

// gamemd 0x411DF0 VQASound::Start(VQAHandle *) (?)
int VQASound::Start(VQAHandle * handle)
{
	VQASoundStream & stream = StreamOf(handle);
	if ((stream.Flags & 1) != 0) {
		return ResumePlaying(stream);
	}
	if (stream.Buffer != nullptr) {
		stream.Buffer->Stop();
		stream.Buffer->Release();
		stream.Buffer = nullptr;
	}
	stream.BufferSize = static_cast<unsigned>(handle->Config.Unknown5C) * 2; // +0x9C
	stream.Desc = Platform::BufferDesc{};
	stream.Desc.Size = 0x14;
	stream.Desc.Flags = 0x100E0;
	stream.Desc.BufferBytes = stream.BufferSize;
	stream.Desc.Format = &stream.Format;
	stream.Format = Platform::WaveFormatEx{};
	stream.Format.FormatTag = 1; // PCM
	stream.Format.BitsPerSample = stream.Bits;
	stream.Format.BlockAlign = static_cast<unsigned short>((stream.Bits >> 3) * stream.Channels);
	stream.Format.SamplesPerSec = stream.Rate;
	stream.Format.Channels = stream.Channels;
	stream.Format.AvgBytesPerSec = static_cast<unsigned>(stream.Format.BlockAlign) * stream.Rate;
	Platform::IDirectSound * const sound = static_cast<Platform::IDirectSound *>(Audio::DirectSound()); // 0x40A7A0
	// Without the DirectSound object the executable faults; no buffer here.
	if (sound != nullptr) {
		sound->CreateSoundBuffer(&stream.Desc, &stream.Buffer, nullptr); // +0x0C, its answer not read
	}
	if (stream.Buffer == nullptr) {
		return -13;
	}
	Fill(handle); // 0x88776C, twice: both slots
	Fill(handle);
	stream.PlaySlot = 0;
	stream.WritePos = 0;
	stream.SlotsPlayed = 0;
	stream.Buffer->SetCurrentPosition(0); // +0x34
	SetVolume(stream);
	return stream.Buffer->Play(0, 0, Platform::DSBPLAY_LOOPING) != Platform::DS_OK ? -13 : -1;
}

// gamemd 0x412000 VQASound::Queue(VQAHandle *, void *, unsigned) (?)
int VQASound::Queue(VQAHandle * handle, void * data, unsigned size)
{
	VQASoundStream & stream = StreamOf(handle);
	if (data == nullptr || size == 0) {
		return -13;
	}
	if (stream.Buffer != nullptr) {
		// x87: the volume set (as a 64-bit integer) against VoiceVolume
		// times 256 (0x7E2224); both exact in doubles.
		if (static_cast<double>(stream.Volume) != static_cast<double>(GameOptionsClass::Instance.VoiceVolume) * 256.0) {
			SetVolume(stream);
		}
	}
	int const slot = stream.QueueSlot; // +0x40
	if (stream.SlotFull[slot] == 1) { // +0x48
		return -13;
	}
	stream.SlotData[slot] = data; // +0x50
	stream.SlotSize[slot] = size; // +0x58
	stream.SlotFull[slot] = 1;
	if (stream.Buffer != nullptr) {
		unsigned const at = stream.WritePos; // +0x9C
		void * first = nullptr;
		unsigned firstBytes = 0;
		void * second = nullptr;
		unsigned secondBytes = 0;
		if (stream.Buffer->Lock(at, static_cast<unsigned>(handle->Config.Unknown5C), &first, &firstBytes, &second,
				&secondBytes, 0) == Platform::DS_OK) { // +0x2C
			unsigned char const * const source = static_cast<unsigned char const *>(stream.SlotData[slot]);
			unsigned const bytes = stream.SlotSize[slot];
			if (bytes > firstBytes) {
				Copy(first, source, firstBytes);
				unsigned const rest = bytes - firstBytes;
				// Quirk kept: the wrapped part starts from the data's
				// start again.
				Copy(second, source, rest > secondBytes ? secondBytes : rest);
			} else {
				Copy(first, source, bytes);
			}
			stream.Buffer->Unlock(first, firstBytes, second, secondBytes); // +0x4C
			stream.LastWrite = at; // +0x98
			stream.WritePos = at + bytes;
			if (stream.WritePos >= stream.BufferSize) { // +0x90
				stream.WritePos = 0;
			}
		}
	}
	stream.QueueSlot = slot + 1 < 2 ? slot + 1 : 0;
	return -1;
}

// gamemd 0x4123A0 VQASound::TimerTick(unsigned, unsigned, std::uintptr_t, std::uintptr_t, std::uintptr_t) (?)
void VQASound::TimerTick(unsigned id, unsigned message, std::uintptr_t user, std::uintptr_t word1, std::uintptr_t word2)
{
	(void)message;
	(void)word1;
	(void)word2;
	VQAHandle * const handle = reinterpret_cast<VQAHandle *>(user);
	VQASoundStream & stream = StreamOf(handle);
	// InterlockedIncrement / InterlockedDecrement of +0xB8 (0x7E11C8,
	// 0x7E11CC): plain here.
	++stream.Busy;
	if (stream.Busy == 1 && (stream.Flags & 1) == 0 && stream.Buffer != nullptr && stream.TimerId == id) { // +0x60
		unsigned status = 0;
		stream.Buffer->GetStatus(&status); // +0x24
		if ((status & (Platform::DSBSTATUS_PLAYING | StatusLooping)) != 0) {
			bool restarted = false;
			// The executable leaves the cursors unset when the call fails;
			// they start at 0 here.
			unsigned play = 0;
			unsigned write = 0;
			if (stream.Buffer->GetCurrentPosition(&play, &write) == BufferLost) { // +0x10
				stream.Buffer->Restore();               // +0x50
				stream.Buffer->Stop();                  // +0x48
				stream.Buffer->SetCurrentPosition(0);   // +0x34
				stream.LastWrite = 0;
				stream.WritePos = 0;
				restarted = true;
			}
			if (play < stream.WritePos || (play >= (stream.BufferSize >> 1) && stream.WritePos == 0) || restarted) {
				int const current = stream.PlaySlot; // +0x44
				Release(handle, stream.SlotData[current]); // 0x887770
				++stream.SlotsPlayed; // +0x94
				int const next = current + 1 < 2 ? current + 1 : 0;
				stream.SlotFull[current] = 0;
				Fill(handle); // 0x88776C
				if (stream.SlotFull[next] != 0) {
					stream.PlaySlot = next;
				}
				if (restarted) {
					stream.Buffer->Play(0, 0, Platform::DSBPLAY_LOOPING);
				}
			}
		}
	}
	--stream.Busy;
}

// gamemd 0x412540 VQASound::NoSoundClock(VQAHandle *) (?)
unsigned VQASound::NoSoundClock(VQAHandle * handle)
{
	(void)handle;
	return TickClock::Ticks(); // 0x4E24A0
}

// gamemd 0x411CE0 VQASound::Close(VQAHandle *) (?)
int VQASound::Close(VQAHandle * handle)
{
	Debug::Log("Closing VQ audio handler\n"); // 0x4068E0; 0x817964
	VQASoundStream & stream = StreamOf(handle);
	if (stream.IsOpen) {
		if (stream.Buffer != nullptr) { // +0x8C
			Debug::Log("Stop_Audio_Handler\n"); // 0x817950
			// Read again through the handle's index; the critical section
			// (+0xA0) around the release is left out (see the header).
			if (stream.Buffer != nullptr) {
				ReleaseBuffer(stream);
			}
		}
		Debug::Log("Calling timeKillEvent\n"); // 0x817938
		Platform::Time_Kill_Event(stream.TimerId); // 0x7E1528; +0x60
		stream.TimerId = 0;
		Debug::Log("Calling timeEndPeriod\n"); // 0x817920
		Platform::Time_End_Period(16); // 0x7E152C
		stream.IsOpen = false;
		Debug::Log("Deleting the critical section object\n"); // 0x8178F8; DeleteCriticalSection left out
	}
	Debug::Log("VQ audio handler closed OK\n"); // 0x8178DC
	return -1;
}

// gamemd 0x412230 VQASound::Pause(VQAHandle *) (?)
int VQASound::Pause(VQAHandle * handle)
{
	VQASoundStream & stream = StreamOf(handle);
	if (stream.IsOpen && stream.Buffer != nullptr) {
		stream.Buffer->Stop(); // +0x48
	}
	stream.Flags |= 1; // +0x28
	return -1;
}

// gamemd 0x412280 VQASound::Resume(VQAHandle *) (?)
int VQASound::Resume(VQAHandle * handle)
{
	VQASoundStream & stream = StreamOf(handle);
	if (!stream.IsOpen || stream.Buffer == nullptr) {
		return -13;
	}
	if (stream.Buffer->Play(0, 0, Platform::DSBPLAY_LOOPING) != Platform::DS_OK) { // +0x30
		return -13;
	}
	stream.StartTicks = TickClock::Ticks() - stream.LastTicks; // 0x4E24A0; +0x1C, +0x18
	Debug::Log("Ahandle: PauseAdjust %ld\n", static_cast<long>(stream.StartTicks)); // 0x8178C0
	stream.Flags &= ~1u;
	return -1;
}

// gamemd 0x412320 VQASound::Stop(VQAHandle *) (?)
int VQASound::Stop(VQAHandle * handle)
{
	VQASoundStream & stream = StreamOf(handle);
	if (stream.Buffer != nullptr) {
		ReleaseBuffer(stream);
	}
	return -1;
}

// gamemd 0x412550 VQASound::PauseStream() (?)
void VQASound::PauseStream()
{
	if (Stream.IsOpen && Stream.Buffer != nullptr) { // 0x887778, 0x887804
		Stream.Buffer->Stop(); // +0x48
		Stream.Flags |= 1;     // 0x8877A0
	}
}

// gamemd 0x4125A0 VQASound::ResumeStream() (?)
void VQASound::ResumeStream()
{
	if (Stream.IsOpen && Stream.Buffer != nullptr) {
		Stream.Buffer->Play(0, 0, Platform::DSBPLAY_LOOPING); // +0x30, the answer not read
		Stream.Flags &= ~1u;
	}
}
