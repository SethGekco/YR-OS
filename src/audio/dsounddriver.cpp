// The sound system's DirectSound driver (see audio/dsounddriver.h), wave
// 16v.

#include "audio/dsounddriver.h"

#include "audio/audiocontroller.h"
#include "game/globals.h"
#include "platform/dsound.h"
#include "platform/thread.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"

#include <cstdlib>
#include <cstring>

namespace DirectSoundDriver {

ThreadBlockTag ThreadBlock;         // 0x87E850
void * ThreadHandle = nullptr;      // 0x87E86C
AudioDeviceTag * MixDevice = nullptr; // 0x87E870
unsigned ThreadId = 0;              // 0x87E874
int ThreadUsers = 0;                // 0x87E878
int ThreadRunning = 0;              // 0x87E898

} // namespace DirectSoundDriver

namespace {

// The channel's DirectSound state.
DirectSoundChannelTag * StateOf(AudioChannelTag * channel)
{
	return static_cast<DirectSoundChannelTag *>(channel->DriverData); // +0x158
}

// The ADPCM index table (0x816518, 16 entries) and the step table right
// after it (0x816558, 89 entries), as the one block of memory they are:
// AdpcmStep reads the index table with the whole low byte of the nibble.
int const AdpcmTables[16 + 89] = {
	-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8,
	7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31,
	34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143,
	157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658,
	724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024,
	3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
	15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767,
};
int const * const AdpcmIndexTable = AdpcmTables;     // 0x816518
int const * const AdpcmStepTable = AdpcmTables + 16; // 0x816558

} // namespace

// gamemd 0x409470 DirectSoundDriver::Open(AudioDeviceTag *) (?)
int DirectSoundDriver::Open(AudioDeviceTag * device)
{
	// InitializeCriticalSection(0x87E880): left out.
	if (Platform::DirectSound_Create(nullptr, &Platform::DirectSound, nullptr) != Platform::DS_OK) { // 0x7C89DA
		return Failed;
	}
	Platform::DirectSound->SetCooperativeLevel(Game::hWnd, Platform::DSSCL_PRIORITY); // +0x18, 0xB73550
	device->unknown_18 = 1;
	if (ThreadRunning != 0) { // 0x87E898
		++ThreadUsers;
		return 0;
	}
	ThreadUsers = 0;
	ThreadBlock.StopRequest = 0;
	ThreadBlock.Stopped = 0;
	ThreadBlock.Unknown18 = 0;
	ThreadBlock.Interval = 0x21;
	ThreadBlock.Unknown14 = 0;
	ThreadBlock.Unknown04 = 0;
	ThreadHandle = Platform::Thread_Create(0x1000, &SoundThread, &ThreadBlock, 0, &ThreadId); // CreateThread
	if (ThreadHandle == nullptr) {
		return Failed;
	}
	++ThreadUsers;
	ThreadRunning = 1;
	if (Platform::Thread_SetPriority(ThreadHandle, 15) == 0) {
		// GetLastError, FormatMessageA into a 0x400-byte buffer and the
		// log line (0x8166D8): dropped.
	}
	return 0;
}

// gamemd 0x409FF0 DirectSoundDriver::Close() (?)
void DirectSoundDriver::Close()
{
	if (Platform::DirectSound != nullptr) { // 0x87E89C
		Platform::DirectSound->Release(); // +0x08
		Platform::DirectSound = nullptr;
	}
	if (ThreadRunning != 0) {
		if (--ThreadUsers < 0) {
			ThreadUsers = 0;
		}
		if (ThreadUsers == 0) {
			ThreadBlock.StopRequest = 1;
			// Spins until the thread says it has ended (read once, then in
			// a loop).
			int volatile const & stopped = ThreadBlock.Stopped;
			while (stopped == 0) {
			}
			Platform::Thread_Wait(ThreadHandle, 5000); // WaitForSingleObject
			Platform::Thread_Close(ThreadHandle);      // CloseHandle
			ThreadRunning = 0;
		}
	}
	// DeleteCriticalSection(0x87E880): left out.
}

// gamemd 0x40A090 DirectSoundDriver::StartDevice(AudioDeviceTag *) (?)
int DirectSoundDriver::StartDevice(AudioDeviceTag * device)
{
	device->unknown_F4 = 100;
	device->Timing.Set_Interval(0x21);    // 0x403870, +0x170
	device->Timing.Set_Threshold(0x420);  // 0x4038A0
	device->Timing.Set_Peak_Limit(0xC60); // 0x4038C0
	MixDevice = device; // 0x87E870
	// The format: the channels and bytes a sample read as 16 bits, the
	// block size kept to 16 bits before it is multiplied by the rate.
	unsigned short const bytes = static_cast<unsigned short>(device->Format.BytesPerSample);  // +0x54
	unsigned short const channels = static_cast<unsigned short>(device->Format.NumChannels);  // +0x50
	unsigned const rate = device->Format.SampleRate;                                            // +0x4C
	Platform::WaveFormatEx format;
	format.FormatTag = 1;
	format.Channels = channels;
	format.SamplesPerSec = rate;
	format.BlockAlign = static_cast<unsigned short>(bytes * channels);
	format.AvgBytesPerSec = static_cast<unsigned>(format.BlockAlign) * rate;
	format.BitsPerSample = static_cast<unsigned short>(bytes << 3);
	format.ExtraSize = 0;
	Platform::BufferDesc desc;
	desc.Flags = Platform::DSBCAPS_PRIMARYBUFFER;
	if (Platform::DirectSound->CreateSoundBuffer(&desc, &Platform::PrimaryBuffer, nullptr) != Platform::DS_OK) { // +0x0C
		Platform::PrimaryBuffer = nullptr; // 0x87E8A0
		return Failed;
	}
	if (Platform::PrimaryBuffer->SetFormat(&format) != Platform::DS_OK) { // +0x38
		// "Unable to set the desired primary..." (0x81677C): the log is
		// dropped.
	}
	Platform::Caps caps;
	Platform::DirectSound->GetCaps(&caps); // +0x10, not looked at
	Platform::PrimaryBuffer->Play(0, 0, Platform::DSBPLAY_LOOPING); // +0x30
	device->unknown_1D8 = 4;
	device->unknown_1DC = 8;
	device->unknown_1E0 = 0;
	return 0;
}

// gamemd 0x40A210 DirectSoundDriver::StopDevice() (?)
void DirectSoundDriver::StopDevice()
{
	// EnterCriticalSection .. LeaveCriticalSection(0x87E880) around the
	// store: left out.
	MixDevice = nullptr; // 0x87E870
	if (Platform::PrimaryBuffer != nullptr) { // 0x87E8A0
		Platform::PrimaryBuffer->Stop();    // +0x48
		Platform::PrimaryBuffer->Release(); // +0x08
		Platform::PrimaryBuffer = nullptr;
	}
}

// gamemd 0x40A260 DirectSoundDriver::OpenChannel(AudioChannelTag *) (?)
int DirectSoundDriver::OpenChannel(AudioChannelTag * channel)
{
	DirectSoundChannelTag * const state = new DirectSoundChannelTag{}; // 0x7C8E17, 0xE0 bytes zeroed
	channel->DriverData = state; // +0x158
	state->Channel = channel;
	channel->ChunkTime = 0x108; // +0x1A8
	channel->AheadTime = 0x420; // +0x1B0
	// The original zeroes +0xB0, +0x7C, +0x90 and +0xA8 once more.
	state->unknown_B0 = 0;
	state->DecodeBuffer = nullptr;
	state->BlockBuffer = nullptr;
	state->unknown_A8 = 0;
	state->Channel->SetFormat(&state->Channel->Device->Format); // 0x402800, the device's +0x44
	return 0;
}

// gamemd 0x40A2D0 DirectSoundDriver::CloseChannel(AudioChannelTag *) (?)
int DirectSoundDriver::CloseChannel(AudioChannelTag * channel)
{
	DirectSoundChannelTag * const state = StateOf(channel);
	if (state == nullptr) {
		return 0;
	}
	if (state->DecodeBuffer != nullptr) {
		std::free(state->DecodeBuffer); // 0x7C93E8
		state->DecodeBuffer = nullptr;
		state->DecodeCapacity = 0;
	}
	if (state->BlockBuffer != nullptr) {
		std::free(state->BlockBuffer);
		state->BlockBuffer = nullptr;
		state->BlockCapacity = 0;
	}
	if (state->Buffer != nullptr) {
		state->Buffer->Release(); // +0x08
		state->Buffer = nullptr;
	}
	delete state; // 0x7C8B3D
	channel->DriverData = nullptr;
	return 0;
}

// gamemd 0x40A610 DirectSoundDriver::StopChannel(AudioChannelTag *) (?)
int DirectSoundDriver::StopChannel(AudioChannelTag * channel)
{
	if ((channel->Flags & 5) != 0) { // +0xA4
		Platform::IDirectSoundBuffer * const buffer = StateOf(channel)->Buffer; // +0x64
		if (buffer != nullptr) {
			buffer->Stop(); // +0x48
		}
		if (channel->FinishedHandler != nullptr) { // +0x164
			channel->FinishedHandler(channel);
		}
	}
	return 0;
}

// gamemd 0x40A650 DirectSoundDriver::PauseChannel(AudioChannelTag *) (?)
int DirectSoundDriver::PauseChannel(AudioChannelTag * channel)
{
	Platform::IDirectSoundBuffer * const buffer = StateOf(channel)->Buffer;
	if (buffer != nullptr) {
		buffer->Stop(); // +0x48
	}
	return 0;
}

// gamemd 0x40A670 DirectSoundDriver::ResumeChannel(AudioChannelTag *) (?)
int DirectSoundDriver::ResumeChannel(AudioChannelTag * channel)
{
	Platform::IDirectSoundBuffer * const buffer = StateOf(channel)->Buffer;
	if (buffer != nullptr && buffer->Play(0, 0, Platform::DSBPLAY_LOOPING) == Platform::DS_OK) { // +0x30
		return 0;
	}
	return Failed;
}

// gamemd 0x40A6A0 DirectSoundDriver::IsChannelPlaying(AudioChannelTag *) (?)
int DirectSoundDriver::IsChannelPlaying(AudioChannelTag * channel)
{
	Platform::IDirectSoundBuffer * const buffer = StateOf(channel)->Buffer;
	if (buffer != nullptr) {
		unsigned status = 0;
		if (buffer->GetStatus(&status) == Platform::DS_OK) { // +0x24
			return static_cast<int>(status & Platform::DSBSTATUS_PLAYING);
		}
	}
	return 0;
}

// gamemd 0x40A6D0 DirectSoundDriver::SetChannelLevels(AudioChannelTag *) (?)
int DirectSoundDriver::SetChannelLevels(AudioChannelTag * channel)
{
	DirectSoundChannelTag * const state = StateOf(channel);
	Platform::IDirectSoundBuffer * const buffer = state->Buffer; // +0x64, not checked
	// The volume's whole part x 100 >> 14 (unsigned): 0 .. 100 for the
	// levels' 0 .. 0x4000. Deliberate guard: a level past 0x4000 (which
	// the levels never reach) would read past the table; it is held to
	// the last entry.
	unsigned volume = ((static_cast<unsigned>(channel->Mixed.Volume.Current) >> 16) * 100u) >> 14; // +0xDC
	if (volume > 100) {
		volume = 100;
	}
	buffer->SetVolume(Audio::DecibelTable[volume]); // +0x3C, 0x816380
	// The panning's whole part x 200 >> 14 (unsigned), less 100: -100 ..
	// 100. The table at 0x816510 is the volume table's last entry: left
	// of the centre the entry 100 + p, right of it the negated entry
	// 100 - p. Deliberate guard as above for a panning past 0x4000.
	int pan = static_cast<int>(((static_cast<unsigned>(channel->Mixed.Pan.Current) >> 16) * 200u) >> 14) - 100; // +0x12C
	if (pan > 100) {
		pan = 100;
	}
	if (pan < 0) {
		buffer->SetPan(Audio::DecibelTable[100 + pan]); // +0x40
	} else {
		buffer->SetPan(-Audio::DecibelTable[100 - pan]);
	}
	// The format's rate (+0x184 of the channel) as the percentage.
	int const frequency = channel->Mixed.ScaleByMiddle(static_cast<int>(state->Channel->Format.SampleRate)); // 0x401190
	buffer->SetFrequency(static_cast<unsigned>(frequency)); // +0x44
	return 0;
}

// gamemd 0x40A770 DirectSoundDriver::Again(AudioChannelTag *) (?)
int DirectSoundDriver::Again(AudioChannelTag *)
{
	return Failed;
}

// gamemd 0x40A780 DirectSoundDriver::Lock(AudioChannelTag *) (?)
int DirectSoundDriver::Lock(AudioChannelTag *)
{
	// EnterCriticalSection(0x87E880): left out.
	return 0;
}

// gamemd 0x40A790 DirectSoundDriver::Unlock(AudioChannelTag *) (?)
int DirectSoundDriver::Unlock(AudioChannelTag *)
{
	// LeaveCriticalSection(0x87E880): left out.
	return 0;
}

// gamemd 0x409D90 DirectSoundDriver::CopyDecode(DirectSoundChannelTag *, void *, int *, const void *, int *) (?)
int DirectSoundDriver::CopyDecode(DirectSoundChannelTag *, void * out, int * inSize, void const * in, int * outSize)
{
	int count = *inSize;
	if (*outSize < count) { // signed
		count = *outSize;
	}
	// Deliberate guard: a negative count would have rep movs copy about 4
	// GB; nothing is copied and the sizes stay as they are.
	if (count <= 0) {
		return 1;
	}
	std::memcpy(out, in, static_cast<std::size_t>(count));
	*inSize = count;
	*outSize = count;
	return 1;
}

// gamemd 0x40A9A0 DirectSoundDriver::MixRound(AudioDeviceTag *) (?)
void DirectSoundDriver::MixRound(AudioDeviceTag * device)
{
	if (device == nullptr) {
		return;
	}
	AudioLevelsTag * const updated[8] = {
		Audio::MusicLevels,          // 0x87E744
		Audio::EffectLevels,         // 0x87E748
		Audio::SpeechLevels,         // 0x87E740
		Audio::DeviceLevels,         // 0x87E73C
		Audio::MusicLevels2,         // 0x87E754
		SessionClass::PausedLevels,  // 0x87E758
		Audio::SpeechLevels2,        // 0x87E750
		Audio::OtherLevels,          // 0x87E74C
	};
	for (AudioLevelsTag * levels : updated) {
		if (levels != nullptr) {
			levels->Update(); // 0x401080
		}
	}
	device->CallMix(); // 0x403810
	AudioLevelsTag * const cleared[8] = {
		Audio::EffectLevels, Audio::MusicLevels, Audio::SpeechLevels, Audio::DeviceLevels,
		Audio::MusicLevels2, SessionClass::PausedLevels, Audio::SpeechLevels2, Audio::OtherLevels,
	};
	for (AudioLevelsTag * levels : cleared) {
		if (levels != nullptr) {
			levels->ClearChanged(); // 0x401170
		}
	}
}

// gamemd 0x40ACD0 DirectSoundDriver::AdpcmStep(unsigned, AdpcmStateTag *) (?)
short DirectSoundDriver::AdpcmStep(unsigned nibble, AdpcmStateTag * state)
{
	int const step = AdpcmStepTable[state->Index]; // 0x816558
	int difference = step >> 3;
	if ((nibble & 1) != 0) {
		difference += step >> 2;
	}
	if ((nibble & 2) != 0) {
		difference += step >> 1;
	}
	if ((nibble & 4) != 0) {
		difference += step;
	}
	if ((nibble & 8) != 0) {
		difference = -difference;
	}
	state->Predictor += difference;
	if (state->Predictor > 0x7FFF) {
		state->Predictor = 0x7FFF;
	} else if (state->Predictor < -0x8000) {
		state->Predictor = -0x8000;
	}
	// The index table is read with the nibble's whole low byte; past the
	// 16 entries the original reads on into the step table (kept: the two
	// tables are one block here). Deliberate guard: a byte past both
	// tables (105 and up) moves the index by 0.
	unsigned const entry = nibble & 0xFF;
	int const move = entry < 16 + 89 ? AdpcmIndexTable[entry] : 0; // 0x816518
	state->Index += move;
	if (state->Index < 0) {
		state->Index = 0;
	} else if (state->Index > 0x58) {
		state->Index = 0x58;
	}
	return static_cast<short>(state->Predictor);
}

// pending 0x4095B0 DirectSoundDriver::SoundThread(void *) (?)
unsigned DirectSoundDriver::SoundThread(void * block)
{
	return Pending::Call<unsigned>(0x4095B0, block);
}
