// The sound system's DirectSound driver (see audio/dsounddriver.h), wave
// 16v.

#include "platform/systemcall.h"
#include "audio/dsounddriver.h"

#include "audio/audiocontroller.h"
#include "game/game.h"
#include "game/globals.h"
#include "platform/dsound.h"
#include "platform/sleep.h"
#include "platform/thread.h"
#include "runtime/fixes.h"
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

// The frame the play cursor `play` is in (in line in Start, Fill and the
// sound thread): a frame size of 0 (a buffer too small for one frame) is
// a divide fault.
unsigned FrameOf(DirectSoundChannelTag const * state, unsigned play)
{
	unsigned const size = static_cast<unsigned>(state->FrameSize); // +0x6C
	if constexpr (Fixes::Enabled) {
		// FIX DSoundFrameSizeZero: the executable's Start (0x40A340), Fill
		// (0x409880) and sound thread (0x4095B0) divide the play cursor by
		// a FrameSize of 0 (an integer divide fault); this counts it as
		// frame 0.
		if (size == 0) {
			return 0;
		}
	}
	return play / size;
}

// The play position started over and the counts and cursors taken again:
// the same instructions in Start (0x40A3B2) and in Fill's restore of a
// lost buffer (0x409945), written once here.
void RestartPosition(DirectSoundChannelTag * state)
{
	state->InLeft = 0;  // +0x2C
	state->Queued = 0;  // +0x08
	state->Silence = static_cast<int>(static_cast<unsigned>(state->FrameSize) << 2); // +0x3C
	state->Buffer->SetCurrentPosition(0); // +0x34
	unsigned play = 0; // a local the original leaves as it is when the call fails
	state->Buffer->GetCurrentPosition(&play, &state->WriteCursor); // +0x10
	state->Frame = FrameOf(state, play);
	state->LastTime = Game::AudioGetTime(); // 0x4093B0
	state->SmallestStep = state->BufferSize; // +0x40, +0x68
	state->Buffer->GetCurrentPosition(&state->WriteOffset, &state->WriteCursor);
	state->ToEnd = state->BufferSize - static_cast<int>(state->WriteOffset); // +0x38
	state->Rounds = 0;                         // +0xD0
	state->StartFrame = state->Frame;          // +0xD8
	state->FramesPlayed = 0;                   // +0xD4
	state->StartOffset = state->WriteOffset;   // +0xDC
}

// A byte of the block being decoded (AdpcmDecodeBlock, 0x40AA70): the
// last group of a block reads on up to seven bytes past what was
// collected, past the end of DecodeBuffer too (the heap block after it).
unsigned BlockByte(DirectSoundChannelTag const * state, std::size_t at)
{
	if constexpr (Fixes::Enabled) {
		// FIX DSoundBlockReadPast: the executable's block decoder 0x40AA70
		// reads on past the end of DecodeBuffer (the heap block after it;
		// C++ cannot reproduce those bytes); this reads 0 there.
		if (at >= static_cast<std::size_t>(state->DecodeCapacity)) {
			return 0;
		}
	}
	return static_cast<unsigned char const *>(state->DecodeBuffer)[at];
}

// One 16-bit sample stored at byte `at` of BlockBuffer, unbounded (the
// decoder never gets past BlockCapacity for one or two channels).
void PutSample(DirectSoundChannelTag const * state, std::size_t at, short sample)
{
	if constexpr (Fixes::Enabled) {
		// FIX DSoundBlockWritePast: the executable's block decoder 0x40AA70
		// writes samples past BlockBuffer's end for more than two channels;
		// this drops them.
		if (at + 2 > static_cast<std::size_t>(state->BlockCapacity)) {
			return;
		}
	}
	std::memcpy(static_cast<unsigned char *>(state->BlockBuffer) + at, &sample, 2);
}

} // namespace

// gamemd 0x409470 DirectSoundDriver::Open(AudioDriverNodeTag *) (?)
int DirectSoundDriver::Open(AudioDriverNodeTag * node)
{
	// InitializeCriticalSection(0x87E880): left out.
	if (Platform::DirectSound_Create(nullptr, &Platform::DirectSound, nullptr) != Platform::DS_OK) { // 0x7C89DA
		return Failed;
	}
	Platform::DirectSound->SetCooperativeLevel(Game::hWnd, Platform::DSSCL_PRIORITY); // +0x18, 0xB73550
	node->Opened = 1; // +0x18
	if (ThreadRunning != 0) { // 0x87E898
		++ThreadUsers;
		return 0;
	}
	ThreadUsers = 0;
	ThreadBlock.StopRequest = 0;
	ThreadBlock.Stopped = 0;
	ThreadBlock.Started = 0;
	ThreadBlock.Interval = 0x21;
	ThreadBlock.Unknown14 = 0;
	ThreadBlock.Rounds = 0;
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
	state->DecodeBlock = nullptr;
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
	// levels' 0 .. 0x4000. A level past 0x4000 (which the levels never
	// reach) reads past the table.
	unsigned volume = ((static_cast<unsigned>(channel->Mixed.Volume.Current) >> 16) * 100u) >> 14; // +0xDC
	if constexpr (Fixes::Enabled) {
		// FIX DSoundLevelBound: the executable reads the decibel table
		// (0x816380) past its 101 entries for a volume or panning past
		// 0x4000; this holds them to the last entry.
		if (volume > 100) {
			volume = 100;
		}
	}
	buffer->SetVolume(Audio::DecibelTable[volume]); // +0x3C, 0x816380
	// The panning's whole part x 200 >> 14 (unsigned), less 100: -100 ..
	// 100. The table at 0x816510 is the volume table's last entry: left
	// of the centre the entry 100 + p, right of it the negated entry
	// 100 - p. A panning past 0x4000 reads before the table.
	int pan = static_cast<int>(((static_cast<unsigned>(channel->Mixed.Pan.Current) >> 16) * 200u) >> 14) - 100; // +0x12C
	if constexpr (Fixes::Enabled) {
		// FIX DSoundLevelBound (as above)
		if (pan > 100) {
			pan = 100;
		}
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
int DirectSoundDriver::CopyDecode(DirectSoundChannelTag *, void * out, int * outSize, void const * in, int * inSize)
{
	int count = *outSize;
	if (*inSize < count) { // signed
		count = *inSize;
	}
	if (count == 0) {
		return 1;
	}
	// A negative count has rep movs copy about 4 GB (a fault).
	if constexpr (Fixes::Enabled) {
		// FIX DSoundCopyNegativeCount: the executable copies a negative
		// count as about 4 GB (rep movs); this copies nothing and leaves
		// the sizes as they are.
		if (count < 0) {
			return 1;
		}
	}
	std::memcpy(out, in, static_cast<std::size_t>(static_cast<unsigned>(count)));
	*outSize = count;
	*inSize = count;
	return 1;
}

// gamemd 0x409DE0 DirectSoundDriver::AdpcmDecode(DirectSoundChannelTag *, void *, int *, void const *, int *) (?)
// A decoder the set-up points +0x70 at (from the disassembly).
int DirectSoundDriver::AdpcmDecode(DirectSoundChannelTag * state, void * out, int * outSize, void const * in,
	int * inSize)
{
	if (state->BlockBuffer == nullptr || state->DecodeBuffer == nullptr) { // +0x90, +0x7C
		return 0;
	}
	int inLeft = inSize != nullptr ? *inSize : 0;
	int outLeft = outSize != nullptr ? *outSize : 0;
	int inUsed = 0;
	int outMade = 0;
	unsigned char const * source = static_cast<unsigned char const *>(in);
	unsigned char * target = static_cast<unsigned char *>(out);
	for (;;) {
		switch (state->Step) { // +0x74, a jump table of four (0x409FDC)
		case 0: { // collect the block's bytes
			int const need = state->BlockLeft; // +0x84
			if (need == 0 || source == nullptr) {
				state->BlockLeft = 0;
				state->Step = state->NextStep; // +0x78
				continue;
			}
			int const count = need > inLeft ? inLeft : need; // signed
			if (count == 0) {
				break;
			}
			// A negative count (a negative *inSize) has rep movs copy
			// about 4 GB (a fault).
			if constexpr (Fixes::Enabled) {
				// FIX DSoundDecodeNegativeCount: the executable's ADPCM
				// decoder 0x409DE0 copies a negative count (a negative
				// *inSize or *outSize) as about 4 GB (rep movs); this ends
				// the call as a count of 0 does.
				if (count < 0) {
					break;
				}
			}
			std::memcpy(static_cast<unsigned char *>(state->DecodeBuffer) + (state->BlockSize - need), source,
				static_cast<std::size_t>(static_cast<unsigned>(count)));
			source += count;
			inLeft -= count;
			inUsed += count;
			state->BlockLeft -= count;
			state->unknown_A8 = 1;
			continue;
		}
		case 1: { // hand the decoded bytes out
			int const left = state->DecodedLeft; // +0x98
			if (left == 0) {
				state->unknown_A8 = 0;
				state->Step = state->NextStep;
				continue;
			}
			int const count = left > outLeft ? outLeft : left; // signed
			if (count == 0) {
				break;
			}
			if constexpr (Fixes::Enabled) {
				// FIX DSoundDecodeNegativeCount (as above)
				if (count < 0) {
					break;
				}
			}
			std::memcpy(target, static_cast<unsigned char const *>(state->BlockBuffer) + (state->Decoded - left),
				static_cast<std::size_t>(static_cast<unsigned>(count)));
			outMade += count;
			target += count;
			outLeft -= count;
			state->DecodedLeft -= count;
			continue;
		}
		case 2: // decode the block
			// For Format 2 the set-up leaves +0xB0 as it was, null on a new
			// channel, and it is called through all the same (a fault).
			if constexpr (Fixes::Enabled) {
				// FIX DSoundNullBlockDecoder: the executable's ADPCM decoder
				// 0x409DE0 calls the block decoder (+0xB0) the set-up left
				// null for Format 2; this fails as a failed block does.
				if (state->DecodeBlock == nullptr) {
					return 0;
				}
			}
			if (state->DecodeBlock(state) == 0) { // +0xB0
				return 0;
			}
			state->DecodedLeft = state->Decoded; // +0x98, +0x94
			state->Step = 1;
			state->NextStep = 3;
			continue;
		case 3: // start a block
			if (source == nullptr) {
				break;
			}
			state->Step = 0;
			state->BlockSize = state->BlockAlign; // +0x80, +0xAC
			state->BlockLeft = state->BlockAlign; // +0x84
			state->NextStep = 2;
			continue;
		default:
			if constexpr (Fixes::Enabled) {
				// FIX DSoundDecodeStepBound: the executable jumps back to
				// the step's test for ever on a step past 3 (none is ever
				// stored), a hang; this fails.
				return 0;
			}
			// The step read again and again (ja 0x409E36) while it stays
			// past 3.
			while (static_cast<unsigned>(*static_cast<int volatile *>(&state->Step)) > 3u) {
			}
			continue;
		}
		break;
	}
	if (inSize != nullptr) {
		*inSize = inUsed;
	}
	if (outSize != nullptr) {
		*outSize = outMade;
	}
	return 1;
}

// gamemd 0x40AA70 DirectSoundDriver::AdpcmDecodeBlock(DirectSoundChannelTag *) (?)
// The block decoder the set-up points +0xB0 at (from the disassembly).
int DirectSoundDriver::AdpcmDecodeBlock(DirectSoundChannelTag * state)
{
	int length = state->BlockSize - state->BlockLeft; // +0x80 less +0x84
	int const channels = state->Channels;             // +0xA4
	state->Decoded = 0;                               // +0x94
	if (length < static_cast<int>(static_cast<unsigned>(channels) * 4u)) { // signed
		return 0;
	}
	// With no channels the loop below goes on for ever on a block with
	// bytes after the headers (a negative count runs until the length
	// wraps); with three to five channels the predictor states are written
	// over the fields after +0xC4, and with more past the 0xE0 bytes (the
	// game's sounds have one or two channels).
	if constexpr (Fixes::Enabled) {
		// FIX DSoundBlockChannelBound: the executable's block decoder
		// 0x40AA70 loops for ever for no channels and writes the predictor
		// states past Adpcm[2] for three or more; this fails the block
		// instead.
		if (channels > 2 || (channels <= 0 && length > 0)) {
			return 0;
		}
	}
	std::size_t at = 0;
	for (int i = 0; i < channels; ++i) {
		AdpcmStateTag & adpcm = state->Adpcm[i]; // +0xB4, 8 bytes each
		int predictor = static_cast<int>(BlockByte(state, at) | BlockByte(state, at + 1) << 8);
		if ((predictor & 0x8000) != 0) {
			predictor -= 0x10000; // add 0xFFFF0000
		}
		adpcm.Predictor = predictor;
		adpcm.Index = static_cast<int>(BlockByte(state, at + 2));
		if (adpcm.Index > 0x58) {
			return 0;
		}
		if (BlockByte(state, at + 3) != 0) {
			return 0;
		}
		PutSample(state, static_cast<std::size_t>(state->Decoded), static_cast<short>(adpcm.Predictor));
		at += 4;
		length -= 4;
		state->Decoded += 2;
	}
	if (channels == 1) {
		if (length <= 0) {
			return length == 0;
		}
		// Groups of four bytes (eight samples), rounded up: the last group
		// reads on past the block when the length is not a multiple of 4,
		// and the answer is then 0.
		unsigned groups = (static_cast<unsigned>(length) + 3u) >> 2;
		int const rest = length - static_cast<int>(groups * 4u);
		do {
			std::size_t sample = static_cast<std::size_t>(state->Decoded);
			for (int k = 0; k < 4; ++k) {
				unsigned const byte = BlockByte(state, at++);
				PutSample(state, sample, AdpcmStep(byte & 0xF, &state->Adpcm[0])); // 0x40ACD0
				PutSample(state, sample + 2, AdpcmStep(byte >> 4, &state->Adpcm[0]));
				sample += 4;
			}
			state->Decoded += 0x10;
		} while (--groups != 0);
		return rest == 0;
	}
	if (length <= 0) {
		return length == 0;
	}
	// Two channels: four bytes of the first, then four of the second, each
	// giving eight samples interleaved with the other channel's.
	if (channels == 0) {
		// Nothing a round: the length never goes down (the executable's
		// loop at 0x40AC91 for ever).
		static int volatile spin = 0;
		for (;;) {
			(void)spin;
		}
	}
	do {
		for (int channel = 0; channel < channels; ++channel) {
			std::size_t sample = static_cast<std::size_t>(state->Decoded) + static_cast<std::size_t>(channel) * 2;
			for (int k = 0; k < 4; ++k) {
				unsigned const byte = BlockByte(state, at++);
				PutSample(state, sample, AdpcmStep(byte & 0xF, &state->Adpcm[channel]));
				sample += static_cast<std::size_t>(channels) * 2;
				PutSample(state, sample, AdpcmStep(byte >> 4, &state->Adpcm[channel]));
				sample += static_cast<std::size_t>(channels) * 2;
			}
		}
		// 32-bit wrapping sums, as the executable's (a negative count runs
		// until the length wraps).
		state->Decoded = static_cast<int>(static_cast<unsigned>(state->Decoded) + static_cast<unsigned>(channels) * 0x10u);
		length = static_cast<int>(static_cast<unsigned>(length) - static_cast<unsigned>(channels) * 4u);
	} while (length > 0);
	return length == 0;
}

// gamemd 0x409C40 DirectSoundDriver::SetUpDecoder(DirectSoundChannelTag *) (?)
void DirectSoundDriver::SetUpDecoder(DirectSoundChannelTag * state)
{
	AudioSoundTag * const sound = state->Channel->GetSound(); // +0x168
	if (sound == nullptr) {
		return;
	}
	AudioSampleData const * format = sound->Format; // +0x14
	if (format == nullptr) {
		format = &state->Channel->Device->Format; // +0xAC, its +0x44
	}
	state->DecodedLeft = 0;  // +0x98
	state->BlockLeft = 0;    // +0x84
	state->BlockSize = 0;    // +0x80
	state->Step = 3;         // +0x74
	state->DecodeWanted = 0; // +0x8C
	state->BlockWanted = 0;  // +0xA0
	state->unknown_A8 = 0;
	state->Channels = static_cast<int>(format->NumChannels); // +0x0C
	switch (format->Format) { // +0x04
	case 0:
		state->Decode = &CopyDecode; // 0x409D90
		break;
	case 1:
		state->Decode = &AdpcmDecode;           // 0x409DE0
		state->DecodeBlock = &AdpcmDecodeBlock; // 0x40AA70
		state->DecodeWanted = static_cast<int>(format->BlockAlign); // +0x18
		state->BlockAlign = static_cast<int>(format->BlockAlign);
		state->BlockWanted = static_cast<int>(format->BlockAlign * 4u + 0x80u);
		break;
	case 2:
		state->Decode = &AdpcmDecode;
		break;
	default:
		break;
	}
	if (state->DecodeCapacity < state->DecodeWanted) { // signed
		if (state->DecodeBuffer != nullptr) {
			std::free(state->DecodeBuffer); // 0x7C93E8
		}
		state->DecodeBuffer = std::malloc(static_cast<std::size_t>(state->DecodeWanted));
		state->DecodeCapacity = state->DecodeBuffer != nullptr ? state->DecodeWanted : 0;
	}
	if (state->BlockCapacity < state->BlockWanted) {
		if (state->BlockBuffer != nullptr) {
			std::free(state->BlockBuffer);
		}
		state->BlockBuffer = std::malloc(static_cast<std::size_t>(state->BlockWanted));
		state->BlockCapacity = state->BlockBuffer != nullptr ? state->BlockWanted : 0;
	}
}

// gamemd 0x409880 DirectSoundDriver::Fill(DirectSoundChannelTag *, int) (?)
int DirectSoundDriver::Fill(DirectSoundChannelTag * state, int bytes)
{
	AudioChannelTag * const channel = state->Channel;
	void * ptr1 = nullptr;
	unsigned bytes1 = 0;
	void * ptr2 = nullptr;
	unsigned bytes2 = 0;
	int locked = 0;
	int want = bytes;
	if (want <= 0) {
		return 1;
	}
	for (;;) {
		if (state->ToEnd <= 0) { // +0x38
			state->WriteOffset = 0;              // +0x30
			state->ToEnd = state->BufferSize;    // +0x68
		}
		int done = 0;
		unsigned chunk = static_cast<unsigned>(want);
		if (chunk > static_cast<unsigned>(state->ToEnd)) { // unsigned
			chunk = static_cast<unsigned>(state->ToEnd);
		}
		if (locked != 0) {
			state->Buffer->Unlock(ptr1, bytes1, ptr2, bytes2); // +0x4C
			locked = 0;
		}
		unsigned const offset = state->WriteOffset;
		int tries = 3;
		int result = state->Buffer->Lock(offset, chunk, &ptr1, &bytes1, &ptr2, &bytes2, 0); // +0x2C
		while (result != Platform::DS_OK) {
			if (state->Buffer->Restore() != Platform::DS_OK) { // +0x50
				// "Failed to restore buffer" (0x81674C): the log is dropped.
				return 0;
			}
			RestartPosition(state);
			// "Restored buffer" (0x816768): the log is dropped.
			if (tries-- == 0) {
				// "Failed to lock buffer" (0x816734): the log is dropped.
				return 0;
			}
			// The offset as it was before the restore.
			result = state->Buffer->Lock(offset, chunk, &ptr1, &bytes1, &ptr2, &bytes2, 0);
		}
		locked = 1;
		if (ptr2 != nullptr || bytes1 != chunk || bytes2 != 0) {
			// "Buffer management out by %d bytes" (0x816710): the log is
			// dropped.
			state->Buffer->Unlock(ptr1, bytes1, ptr2, bytes2);
			return 0;
		}
		unsigned char * target = static_cast<unsigned char *>(ptr1);
		int left = static_cast<int>(chunk);
		while (left != 0) {
			int piece = left;
			if (state->InLeft == 0) { // +0x2C: the piece is used up
				state->InLeft = -1;
				if (state->PieceDoneCalled == 0) { // +0xCC
					channel->PieceDoneHandler(channel); // +0x15C, its answer not looked at
					state->PieceDoneCalled = 1;
				}
				if (channel->DataSize == 0 && state->unknown_A8 == 0) { // +0x174
					channel->SoundDoneHandler(channel); // +0x160
					if (channel->DataSize != 0) {
						SetUpDecoder(state);
					}
				}
				if (channel->DataSize != 0) {
					state->PieceDoneCalled = 0;
					state->In = static_cast<unsigned char const *>(channel->Data); // +0x170
					state->PieceStart = channel->Data;
					state->PieceSize = channel->DataSize;
					state->InLeft = channel->DataSize;
				}
				if (state->InLeft == 0) {
					state->InLeft = -1;
				}
			}
			if (state->InLeft <= 0 && state->unknown_A8 == 0) {
				// No more sound: silence, 0 for 16-bit samples and 0x80 for
				// 8-bit ones (the format's BytesPerSample, +0x18C of the
				// channel).
				int const fill = channel->Format.BytesPerSample == 2 ? 0 : 0x80;
				std::memset(target, fill, static_cast<std::size_t>(piece));
				state->Silence -= piece; // +0x3C
			} else {
				int inLeft = state->InLeft;
				int used = 0;
				if (inLeft <= 0) {
					// The decoder still holds sound: it is asked without
					// input.
					if (state->Decode(state, target, &piece, nullptr, nullptr) == 0) { // +0x70
						state->Buffer->Unlock(ptr1, bytes1, ptr2, bytes2);
						return 0;
					}
					state->InLeft = 0;
				} else {
					if (state->Decode(state, target, &piece, state->In, &inLeft) == 0) {
						state->Buffer->Unlock(ptr1, bytes1, ptr2, bytes2);
						return 0;
					}
					used = inLeft;
				}
				state->In += used;      // +0x28
				state->InLeft -= used;
				state->Queued += piece; // +0x08
			}
			target += piece;
			state->WriteOffset += static_cast<unsigned>(piece);
			state->ToEnd -= piece;
			left -= piece;
			done += piece;
		}
		want -= done;
		if (want <= 0) {
			state->Buffer->Unlock(ptr1, bytes1, ptr2, bytes2);
			return 1;
		}
	}
}

// gamemd 0x40A340 DirectSoundDriver::Start(AudioChannelTag *) (?)
int DirectSoundDriver::Start(AudioChannelTag * channel)
{
	DirectSoundChannelTag * const state = StateOf(channel);
	// The sound (+0x168) is read without a null check: AudioChannelTag::
	// Start calls this only with one.
	AudioSampleData const * format = channel->GetSound()->Format; // +0x14
	if (format == nullptr) {
		format = &channel->Device->Format; // +0xAC, its +0x44
	}
	state->Channel->SetFormat(format); // 0x402800, its answer not looked at
	bool make = true;
	if (state->Buffer != nullptr) { // +0x64
		if (state->Format.NumChannels == format->NumChannels && state->Format.SampleRate == format->SampleRate
			&& state->Format.BytesPerSample == format->BytesPerSample) {
			state->Channel->unknown_1A0 = 0;
			make = false;
		} else {
			state->Channel->unknown_1A0 = 1;
		}
	}
	if (make) {
		if (state->Buffer != nullptr) {
			state->Buffer->Release(); // +0x08
			state->Buffer = nullptr;
		}
		// PCM in the format: channels and bytes a sample read as 16 bits.
		unsigned short const channels = static_cast<unsigned short>(format->NumChannels);
		unsigned short const bytesPerSample = static_cast<unsigned short>(format->BytesPerSample);
		Platform::WaveFormatEx wave;
		wave.FormatTag = 1;
		wave.Channels = channels;
		wave.SamplesPerSec = format->SampleRate;
		wave.BlockAlign = static_cast<unsigned short>(bytesPerSample * channels);
		wave.AvgBytesPerSec = static_cast<unsigned>(wave.BlockAlign) * format->SampleRate;
		wave.BitsPerSample = static_cast<unsigned short>(bytesPerSample << 3);
		wave.ExtraSize = 0;
		state->Format = *format; // +0x44, the eight words
		// A frame: 3% of a second of bytes (unsigned, the product wraps)
		// x 8, rounded up to 1 KB (a signed division toward zero).
		unsigned const part = wave.AvgBytesPerSec * 3u / 100u;
		int const rounded = static_cast<int>(part * 8u + 0x3FFu);
		state->FrameSize = static_cast<int>(static_cast<unsigned>(rounded / 1024) << 10); // +0x6C
		// "Sound frame size = %d bytes" (0x816808): the log is dropped.
		Platform::BufferDesc desc;
		desc.Size = 0x14;
		desc.Flags = 0xE8; // DSBCAPS_CTRLVOLUME, CTRLPAN, CTRLFREQUENCY, LOCSOFTWARE
		desc.BufferBytes = static_cast<unsigned>(state->FrameSize) << 2;
		desc.Reserved = 0;
		desc.Format = &wave;
		if (Platform::DirectSound->CreateSoundBuffer(&desc, &state->Buffer, nullptr) != Platform::DS_OK) { // 0x87E89C, +0x0C
			state->Buffer = nullptr;
			// "Failed to create playback buffer" (0x8167E4): the log is
			// dropped.
			return Failed;
		}
		state->BufferSize = static_cast<int>(desc.BufferBytes); // +0x68
		// "Sound buffer size = %d bytes" (0x8167C4): the log is dropped.
	}
	RestartPosition(state);
	SetUpDecoder(state); // 0x409C40
	state->PieceDoneCalled = 0;
	AudioChannelTag * const own = state->Channel;
	state->In = static_cast<unsigned char const *>(own->Data); // +0x170
	state->PieceStart = own->Data;
	state->PieceSize = own->DataSize; // +0x174
	state->InLeft = own->DataSize;
	if (Fill(state, state->BufferSize) == 0) { // 0x409880
		// "Failed to prefill buffer" (0x816828): the log is dropped.
		return Failed;
	}
	SetChannelLevels(channel); // 0x40A6D0
	if (state->Buffer->Play(0, 0, Platform::DSBPLAY_LOOPING) != Platform::DS_OK) { // +0x30
		// "Failed to start playback" (0x8167A8): the log is dropped.
		return Failed;
	}
	return 0;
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
		if constexpr (Fixes::Enabled) {
			// FIX MixRoundNoLevels: the executable updates the eight sets
			// unchecked (the start points them at their sets before any
			// device runs); this passes over a null one.
			if (levels == nullptr) {
				continue;
			}
		}
		levels->Update(); // 0x401080
	}
	device->CallMix(); // 0x403810
	AudioLevelsTag * const cleared[8] = {
		Audio::EffectLevels, Audio::MusicLevels, Audio::SpeechLevels, Audio::DeviceLevels,
		Audio::MusicLevels2, SessionClass::PausedLevels, Audio::SpeechLevels2, Audio::OtherLevels,
	};
	for (AudioLevelsTag * levels : cleared) {
		if constexpr (Fixes::Enabled) {
			// FIX MixRoundNoLevels, as above.
			if (levels == nullptr) {
				continue;
			}
		}
		levels->ClearChanged(); // 0x401170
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
	// tables are one block here); a byte past both tables (105 and up)
	// reads what follows them.
	unsigned const entry = nibble & 0xFF;
	int move = 0;
	if constexpr (Fixes::Enabled) {
		// FIX AdpcmIndexPastTables: the executable reads the index table
		// with a byte past both tables (105 and up; C++ cannot reproduce
		// what follows them); this moves the index by 0 then.
		move = entry < 16 + 89 ? AdpcmIndexTable[entry] : 0;
	} else {
		move = AdpcmIndexTable[entry]; // 0x816518, unbounded
	}
	state->Index += move;
	if (state->Index < 0) {
		state->Index = 0;
	} else if (state->Index > 0x58) {
		state->Index = 0x58;
	}
	return static_cast<short>(state->Predictor);
}

// gamemd 0x4095B0 DirectSoundDriver::SoundThread(void *) (?)
unsigned OPENYR_CALLBACK DirectSoundDriver::SoundThread(void * parameter)
{
	ThreadBlockTag * const block = static_cast<ThreadBlockTag *>(parameter);
	block->Started = 1; // +0x18
	block->Stopped = 0;   // +0x08
	while (block->StopRequest == 0) { // +0x00
		AudioDeviceTag * const device = MixDevice; // the block's +0x20 (0x87E870)
		bool shortWait = false;
		if (device != nullptr) {
			if (device->unknown_104 != 0) {
				shortWait = true;
			} else {
				// EnterCriticalSection(0x87E880): left out.
				unsigned long long const now = Game::AudioGetTime(); // 0x4093B0
				device->Timing.Update(now); // +0x170, 0x403920
				AudioListNode * cursor = nullptr;
				device->FirstChannel(&cursor); // 0x4035B0
				for (AudioListNode * node = cursor; node != nullptr; node = AudioListNode::Step(&cursor)) { // 0x4035D0
					AudioChannelTag * const channel = static_cast<AudioChannelTag *>(node);
					if ((channel->Flags & 1) == 0) { // +0xA4
						continue;
					}
					DirectSoundChannelTag * const state = StateOf(channel);
					unsigned status = 0;
					if (state->Buffer == nullptr || state->Buffer->GetStatus(&status) != Platform::DS_OK // +0x24
						|| (status & Platform::DSBSTATUS_PLAYING) == 0) {
						if (state->Buffer != nullptr) {
							state->Buffer->Stop(); // +0x48
						}
						if (channel->FinishedHandler != nullptr) { // +0x164
							channel->FinishedHandler(channel);
						}
						continue;
					}
					state->Elapsed = now - state->LastTime; // +0x18, +0x10
					state->LastTime = now;
					unsigned play = 0; // a local the original leaves as it is when the call fails
					state->Buffer->GetCurrentPosition(&play, &state->WriteCursor); // +0x10
					unsigned const frame = FrameOf(state, play);
					int moved = static_cast<int>(frame - state->Frame); // +0x0C
					if (moved != 0) {
						if (moved < 0) {
							moved = static_cast<int>(frame - state->Frame + 4u); // the play cursor went round
						}
						if (moved > 0) {
							state->Frame += static_cast<unsigned>(moved);
							if (state->Frame >= 4) { // unsigned
								state->Frame &= 3;
							}
							state->FramesPlayed += moved; // +0xD4
							int const refill = static_cast<int>(static_cast<unsigned>(moved) * static_cast<unsigned>(state->FrameSize));
							int const filled = Fill(state, refill); // 0x409880
							if (state->SmallestStep > refill) { // +0x40
								state->SmallestStep = refill;
							}
							state->Queued -= refill; // +0x08
							if (state->Queued <= 0 || filled == 0) {
								state->Buffer->Stop();
							}
						}
					}
					++state->Rounds; // +0xD0
				}
				// The mixing round: the same instructions as MixRound
				// (0x40A9A0), in line here.
				MixRound(device);
				// LeaveCriticalSection(0x87E880): left out.
			}
		}
		// The block's Interval is read after the round; 5 ms while the
		// device's unknown_104 is set.
		Platform::Sleep_For(shortWait ? 5u : static_cast<unsigned>(block->Interval)); // 0x7E11F0
		++block->Rounds; // +0x04
	}
	block->Stopped = 1;
	return 0;
}
