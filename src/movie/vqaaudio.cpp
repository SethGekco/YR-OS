// The VQA library's sound: the sound handler's calls, the ring of sound
// slots and the two ADPCM decoders (movie/vqalibrary.h), wave 16b, middle
// range.

#include "movie/vqainternal.h"
#include "movie/vqalibrary.h"
#include "runtime/fixes.h"

#include <cstring>

using namespace VQAInternal;

namespace {

int Sound(VQAHandle * handle, int command, void * data, int size)
{
	return handle->Config.SoundHandler(handle, command, data, size); // +0x58
}

// The slot `place` bytes into the ring lies in: the slot count subtracted
// once, which leaves an index past the flags for a chunk longer than the
// ring (FIX VqaSlotWrap wraps it).
unsigned SlotOf(VQAHandle const * handle, unsigned place)
{
	unsigned const slot = static_cast<unsigned>(handle->Config.Unknown5C); // +0x9C
	unsigned index = slot != 0 ? place / slot : 0;
	if (index >= handle->AudioSlots) {
		index -= handle->AudioSlots;
	}
	if constexpr (Fixes::Enabled) {
		// FIX VqaSlotWrap: the executable leaves an index past the flags
		// for a chunk longer than the ring; this wraps it.
		if (handle->AudioSlots != 0 && index >= handle->AudioSlots) {
			index %= handle->AudioSlots;
		}
	}
	return index;
}

// The slots a sound read straight into the ring fills (from the ring's
// start, `bytes` long) are marked full.
void MarkSlots(VQAHandle * handle, unsigned bytes)
{
	unsigned const slot = static_cast<unsigned>(handle->Config.Unknown5C);
	unsigned const count = slot != 0 ? bytes / slot : 0;
	for (unsigned i = 0; i < count && i < handle->AudioSlots; ++i) {
		handle->AudioSlotFull[i] = 1; // +0x794
	}
}

// The skip of a sound chunk that is not played: -1, or -6.
int SkipSound(VQAHandle * handle, unsigned even)
{
	return Skip(handle, even) != 0 ? -6 : -1;
}

bool SoundOn(VQAHandle const * handle)
{
	return (handle->Config.OptionFlags & 1) != 0 && handle->AudioBuffer != nullptr; // +0x84, +0x78C
}

// The IMA ADPCM step table and index moves (the executable keeps them
// folded into 0x879B30 and 0x87B170, a delta and a next index for every
// index and code, which the code below works out the same way).
int const ImaSteps[89] = {
	7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130,
	143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282,
	1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493,
	10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
int const ImaMoves[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

// One channel: `samples` 16-bit samples, `stride` bytes apart, from the
// nibbles at `source` (the low nibble first). The state is the sample (a
// dword) and the step index times 32 (a word), as the executable keeps it.
void DecodeChannel(unsigned char const * source, unsigned char * destination, int stride, int samples, unsigned char * state)
{
	int sample;
	std::memcpy(&sample, state, 4);
	unsigned short scaled;
	std::memcpy(&scaled, state + 4, 2);
	int index = scaled >> 5;
	if constexpr (Fixes::Enabled) {
		// FIX VqaImaIndexBound: an index past the table (a state the
		// decoder did not write) reads past it in the executable; this
		// holds it at the last.
		if (index > 88) {
			index = 88;
		}
	}
	for (int k = 0; k < samples; ++k) {
		unsigned const byte = source[k >> 1];
		unsigned const code = (k & 1) != 0 ? byte >> 4 : byte & 0xF;
		int const step = ImaSteps[index];
		int delta = step >> 3;
		if ((code & 4) != 0) {
			delta += step;
		}
		if ((code & 2) != 0) {
			delta += step >> 1;
		}
		if ((code & 1) != 0) {
			delta += step >> 2;
		}
		if ((code & 8) != 0) {
			delta = -delta;
		}
		sample += delta;
		if (sample > 0x7FFF) {
			sample = 0x7FFF;
		} else if (sample < -0x8000) {
			sample = -0x8000;
		}
		short const value = static_cast<short>(sample);
		std::memcpy(destination + k * stride, &value, 2);
		index += ImaMoves[code & 7];
		if (index < 0) {
			index = 0;
		} else if (index > 88) {
			index = 88;
		}
	}
	std::memcpy(state, &sample, 4);
	scaled = static_cast<unsigned short>(index << 5);
	std::memcpy(state + 4, &scaled, 2);
}

// The Westwood ADPCM deltas (0x7C80F2 and 0x7C80F6).
signed char const WWDeltas2[4] = {-2, -1, 0, 1};
signed char const WWDeltas4[16] = {-9, -8, -6, -5, -4, -3, -2, -1, 0, 1, 2, 3, 4, 5, 6, 8};

// The sample moved by `delta`, held within 0 .. 255.
unsigned char Saturate(unsigned char sample, int delta)
{
	int const value = sample + delta;
	return static_cast<unsigned char>(value < 0 ? 0 : (value > 0xFF ? 0xFF : value));
}

} // namespace

// gamemd 0x7BD170 VQA::OpenAudio(VQAHandle *) (?)
int VQA::OpenAudio(VQAHandle * handle)
{
	if (handle->AudioBuffer == nullptr) { // +0x78C
		return -0xD;
	}
	handle->Unknown7A0 = 0;
	handle->Unknown7A4 = -1;
	handle->Unknown7C4 = 0;
	handle->Unknown38 = 0;
	VQAAudioFormat format;
	format.Rate = handle->AudioRate;         // +0x3C
	format.Channels = handle->AudioChannels; // +0x3E
	format.Bits = handle->AudioBits;         // +0x3F
	format.Fill = &FillAudio;       // 0x7BD470
	format.Release = &ReleaseAudio; // 0x7BD5C0
	int const result = Sound(handle, 2, &format, 0x10);
	if (result < 0 && result != -1) {
		return result;
	}
	handle->Unknown7BC |= 0x80000000u; // +0x7BC
	return -1;
}

// gamemd 0x7BD210 VQA::CloseAudio(VQAHandle *) (?)
void VQA::CloseAudio(VQAHandle * handle)
{
	if ((handle->Unknown7BC & 0x40) != 0) {
		Sound(handle, 7, nullptr, 0);
		handle->Unknown7BC &= ~0x40u;
	}
	Sound(handle, 3, nullptr, 0);
	// The executable compares the 0x80000000 bit with 1, which never
	// matches, so the bit stays set; kept.
	if ((handle->Unknown7BC & 0x80000000u) == 1) {
		handle->Unknown7BC &= 0x7FFFFFFFu;
	}
}

// gamemd 0x7BD270 VQA::StartAudio(VQAHandle *) (?)
void VQA::StartAudio(VQAHandle * handle)
{
	Sound(handle, 4, nullptr, 0);
	handle->Unknown7BC |= 0x40;
}

// gamemd 0x7BD290 VQA::PauseAudio(VQAHandle *) (?)
void VQA::PauseAudio(VQAHandle * handle)
{
	Sound(handle, 6, nullptr, 0);
	handle->Unknown7BC &= ~0x40u;
}

// gamemd 0x7BD2B0 VQA::StopAudio(VQAHandle *) (?)
void VQA::StopAudio(VQAHandle * handle)
{
	Sound(handle, 7, nullptr, 0);
	handle->Unknown7BC &= ~0x40u;
}

// gamemd 0x7BD2D0 VQA::CopyAudio(VQAHandle *) (?)
int VQA::CopyAudio(VQAHandle * handle)
{
	if ((handle->Config.OptionFlags & 1) == 0 || handle->AudioBuffer == nullptr || handle->AudioChunkSize == 0) { // +0x84, +0x78C, +0x7B0
		return -1;
	}
	unsigned char const * source = handle->AudioChunk + handle->AudioChunkRead; // +0x7A8, +0x7AC
	unsigned bytes = handle->AudioChunkSize - handle->AudioChunkRead;
	unsigned const write = handle->AudioWrite; // +0x790
	unsigned const ring = static_cast<unsigned>(handle->Config.Unknown58); // +0x98
	if constexpr (Fixes::Enabled) {
		// FIX VqaChunkPastRing: a chunk longer than the ring is copied
		// past the ring's end in the executable; this cuts it to the ring.
		if (bytes > ring) {
			bytes = ring;
		}
	}
	unsigned const slotSize = static_cast<unsigned>(handle->Config.Unknown5C); // +0x9C
	unsigned const first = slotSize != 0 ? write / slotSize : 0; // not wrapped (as in the executable)
	unsigned const last = SlotOf(handle, write + bytes);
	if (handle->AudioSlotFull[last] == 1) { // +0x794
		++handle->AudioWaits; // +0x18C
		return -11;
	}
	if (first <= last) {
		unsigned copied = bytes;
		if constexpr (Fixes::Enabled) {
			// FIX VqaChunkPastRing, as above: a copy that would pass the
			// ring's end (the ring full to its last byte before) is cut
			// there.
			unsigned const room = write < ring ? ring - write : 0;
			copied = bytes < room ? bytes : room;
		}
		std::memcpy(handle->AudioBuffer + write, source, copied);
		handle->AudioChunkSize = 0;
		handle->AudioChunkRead = 0;
		handle->AudioWrite = write + bytes;
		for (unsigned i = first; i < last; ++i) {
			handle->AudioSlotFull[i] = 1;
		}
		return -1;
	}
	unsigned const head = write < ring ? ring - write : 0;
	unsigned const tail = bytes > head ? bytes - head : 0;
	std::memcpy(handle->AudioBuffer + write, source, head);
	std::memcpy(handle->AudioBuffer, source + head, tail);
	handle->AudioWrite = tail;
	handle->AudioChunkSize = 0;
	handle->AudioChunkRead = 0;
	for (unsigned i = first; i < handle->AudioSlots; ++i) {
		handle->AudioSlotFull[i] = 1;
	}
	for (unsigned i = 0; i < last; ++i) {
		handle->AudioSlotFull[i] = 1;
	}
	return -1;
}

// gamemd 0x7BD470 VQA::FillAudio(VQAHandle *) (?)
int VQA::FillAudio(VQAHandle * handle)
{
	unsigned flags = handle->Unknown7BC; // +0x7BC
	int size = handle->Config.Unknown5C; // +0x9C
	if ((flags & 0x200) != 0) { // drained
		return 0;
	}
	int slot = handle->Unknown7A0;    // +0x7A0
	int place = handle->Unknown7C4;   // +0x7C4
	if ((handle->Config.OptionFlags & 0x200) != 0) { // +0x84
		int next = slot + 1;
		if (static_cast<unsigned>(next) >= handle->AudioSlots) {
			next = 0;
		}
		if ((flags & 0x100) == 0 && handle->AudioSlotFull[next] == 0) {
			flags |= 0x400; // about to run dry
			handle->Unknown7BC = flags;
		}
	}
	bool silent = false;
	if (handle->AudioSlotFull[slot] == 1) {
		if (handle->Unknown7A4 == -1) { // +0x7A4
			handle->Unknown7A4 = slot;
			handle->AudioReleaseAt = static_cast<unsigned>(place); // +0x7C0
		}
		handle->AudioSlotPlays[slot] = 0; // +0x798
		int nextSlot = slot + 1;
		int nextPlace = place + size;
		if (nextPlace >= handle->Config.Unknown58) { // +0x98
			nextPlace = 0;
			nextSlot = 0;
		}
		handle->Unknown7C4 = nextPlace;
		handle->Unknown7A0 = nextSlot;
	} else if ((handle->Unknown7BC & 0x100) != 0) { // the last sound is in
		handle->Unknown7BC |= 0x200;
		unsigned const write = handle->AudioWrite; // +0x790
		if (static_cast<unsigned>(place) >= write) {
			return 0;
		}
		size = static_cast<int>(write - static_cast<unsigned>(place));
	} else {
		// Silence, counted against the slot played before.
		handle->Unknown7BC |= 0x80;
		++handle->Unknown38;
		place -= size;
		--slot;
		silent = true;
		if (place < 0) {
			place = handle->Config.Unknown58 - size;
			slot = static_cast<int>(handle->AudioSlots) - 1;
		}
		++handle->AudioSlotPlays[slot];
	}
	if (size <= 0) {
		return size;
	}
	if (silent) {
		Sound(handle, 5, handle->AudioSilence, size); // +0x7B8
		return size;
	}
	Sound(handle, 5, handle->AudioBuffer + place, size);
	return size;
}

// gamemd 0x7BD5C0 VQA::ReleaseAudio(VQAHandle *, void *) (?)
int VQA::ReleaseAudio(VQAHandle * handle, void * buffer)
{
	if (buffer != handle->AudioBuffer + handle->AudioReleaseAt && buffer != handle->AudioSilence) { // +0x7C0, +0x7B8
		return -0x13;
	}
	int slot = handle->Unknown7A4; // +0x7A4
	if (slot == -1) {
		return -0x14;
	}
	if (handle->AudioSlotPlays[slot] != 0) { // +0x798: a silence played over it
		--handle->AudioSlotPlays[slot];
		return -1;
	}
	handle->AudioSlotFull[slot] = 0; // +0x794
	++slot;
	if (static_cast<unsigned>(slot) >= handle->AudioSlots) {
		slot = 0;
	}
	if (handle->AudioSlotFull[slot] == 1) {
		handle->AudioReleaseAt += static_cast<unsigned>(handle->Config.Unknown5C);
		if (handle->AudioReleaseAt >= static_cast<unsigned>(handle->Config.Unknown58)) {
			handle->AudioReleaseAt = 0;
		}
		handle->Unknown7A4 = slot;
		return -1;
	}
	handle->Unknown7A4 = -1;
	return -1;
}

// gamemd 0x7C2180 VQA::ReadSound(VQAHandle *, int) (?)
int VQA::ReadSound(VQAHandle * handle, int size)
{
	unsigned const even = Even(static_cast<unsigned>(size));
	if (!SoundOn(handle)) {
		return SkipSound(handle, even);
	}
	if (even > handle->AudioChunkRoom && handle->AudioWrite == 0) { // +0x7B4, +0x790
		// The sound stored ahead of the frames, read straight into the
		// ring.
		if (ReadInto(handle, handle->AudioBuffer, static_cast<unsigned>(handle->Config.Unknown58), even) != 0) {
			return -4;
		}
		handle->AudioWrite += static_cast<unsigned>(size);
		MarkSlots(handle, static_cast<unsigned>(size));
		return -1;
	}
	if (ReadInto(handle, handle->AudioChunk, handle->AudioChunkRoom, even) != 0) { // +0x7A8
		return -4;
	}
	handle->AudioChunkSize = static_cast<unsigned>(size); // +0x7B0
	return -1;
}

// gamemd 0x7C2250 VQA::ReadSoundWW(VQAHandle *, int) (?)
int VQA::ReadSoundWW(VQAHandle * handle, int size)
{
	unsigned even = Even(static_cast<unsigned>(size));
	if (!SoundOn(handle)) {
		return SkipSound(handle, even);
	}
	unsigned short header[2]; // the samples, then the bytes that follow
	if (Read(handle, header, 4) != 0) {
		return -4;
	}
	unsigned const samples = header[0];
	if constexpr (Fixes::Enabled) {
		// FIX VqaSoundShortChunk: a chunk shorter than its header
		// underflows the size in the executable; this fails as a read.
		if (even < 4) {
			return -4;
		}
	}
	even -= 4;
	bool const raw = header[0] == header[1];
	if (samples > handle->AudioChunkRoom && handle->AudioWrite == 0) {
		unsigned const ring = static_cast<unsigned>(handle->Config.Unknown58);
		if constexpr (Fixes::Enabled) {
			// FIX VqaSoundPastRoom: data or samples that do not fit the
			// ring fail as a read does (the executable writes past it).
			if (even > ring || samples > ring) {
				return -4;
			}
		}
		if (raw) {
			if (Read(handle, handle->AudioBuffer, even) != 0) {
				return -4;
			}
		} else {
			// Read to the ring's end, then decoded from its start.
			unsigned char * const packed = handle->AudioBuffer + ring - even;
			if (Read(handle, packed, even) != 0) {
				return -4;
			}
			DecodeWW(packed, handle->AudioBuffer, static_cast<int>(samples), static_cast<int>(even)); // 0x7C7F20
		}
		handle->AudioWrite += samples;
		MarkSlots(handle, samples);
		return -1;
	}
	unsigned const room = handle->AudioChunkRoom; // +0x7B4
	if constexpr (Fixes::Enabled) {
		// FIX VqaSoundPastRoom, as above, for the chunk buffer.
		if (even > room || samples > room) {
			return -4;
		}
	}
	if (raw) {
		if (Read(handle, handle->AudioChunk, even) != 0) {
			return -4;
		}
	} else {
		unsigned char * const packed = handle->AudioChunk + room - even;
		if (Read(handle, packed, even) != 0) {
			return -4;
		}
		DecodeWW(packed, handle->AudioChunk, static_cast<int>(samples), static_cast<int>(even));
	}
	handle->AudioChunkSize = samples; // +0x7B0
	return -1;
}

// gamemd 0x7C2410 VQA::ReadSoundIMA(VQAHandle *, int) (?)
int VQA::ReadSoundIMA(VQAHandle * handle, int size)
{
	unsigned const even = Even(static_cast<unsigned>(size));
	if (!SoundOn(handle)) {
		return SkipSound(handle, even);
	}
	unsigned const bytes = (static_cast<unsigned>(handle->AudioBits) >> 2) * static_cast<unsigned>(size); // +0x3F: 4-bit codes to samples
	unsigned const room = handle->AudioChunkRoom; // +0x7B4
	if (bytes > room && handle->AudioWrite == 0) {
		unsigned const ring = static_cast<unsigned>(handle->Config.Unknown58);
		if constexpr (Fixes::Enabled) {
			// FIX VqaSoundPastRoom: data or samples that do not fit the
			// ring fail as a read does (the executable writes past it).
			if (even > ring || bytes > ring) {
				return -4;
			}
		}
		unsigned char * const packed = handle->AudioBuffer + ring - even;
		if (Read(handle, packed, even) != 0) {
			return -4;
		}
		DecodeIMA(packed, handle->AudioBuffer, handle->AudioBits, handle->AudioChannels, static_cast<int>(bytes), handle->AdpcmState); // 0x7C7371
		unsigned kept = bytes;
		if (handle->AudioChunkRead != 0) { // +0x7AC: the part before the frame play starts at
			unsigned const drop = handle->AudioChunkRead < bytes ? handle->AudioChunkRead : bytes;
			kept = bytes - drop;
			std::memmove(handle->AudioBuffer, handle->AudioBuffer + drop, kept);
			handle->AudioChunkRead = 0;
		}
		handle->AudioWrite += kept;
		MarkSlots(handle, kept);
		return -1;
	}
	if constexpr (Fixes::Enabled) {
		// FIX VqaSoundPastRoom, as above, for the chunk buffer.
		if (even > room || bytes > room) {
			return -4;
		}
	}
	unsigned char * const packed = handle->AudioChunk + room - even;
	if (Read(handle, packed, even) != 0) {
		return -4;
	}
	DecodeIMA(packed, handle->AudioChunk, handle->AudioBits, handle->AudioChannels, static_cast<int>(bytes), handle->AdpcmState);
	handle->AudioChunkSize = bytes; // +0x7B0
	return -1;
}

// gamemd 0x7C7350 VQA::ResetAdpcm(unsigned char *) (?)
void VQA::ResetAdpcm(unsigned char * state)
{
	std::memset(state, 0, 12);
}

// gamemd 0x7C7371 VQA::DecodeIMA(const void *, void *, int, int, int, unsigned char *) (?)
void VQA::DecodeIMA(void const * source, void * destination, int bits, int channels, int size, unsigned char * state)
{
	// The executable compares the low words of `bits` and `channels`; only
	// 16-bit sound is decoded (8-bit returns at once).
	if (static_cast<unsigned short>(bits) != 16) {
		return;
	}
	auto const * const from = static_cast<unsigned char const *>(source);
	auto * const to = static_cast<unsigned char *>(destination);
	unsigned const bytes = static_cast<unsigned>(size);
	if (static_cast<unsigned short>(channels) == 1) {
		DecodeChannel(from, to, 2, static_cast<int>(bytes >> 1), state);
	} else if (static_cast<unsigned short>(channels) == 2) {
		// The left channel's codes first, then the right's (from an eighth
		// of `size` on); the samples interleave.
		int const samples = static_cast<int>((bytes >> 1) >> 1);
		DecodeChannel(from, to, 4, samples, state);
		DecodeChannel(from + (bytes >> 3), to + 2, 4, samples, state + 6);
	}
}

// gamemd 0x7C7F20 VQA::DecodeWW(const void *, void *, int) (?)
int VQA::DecodeWW(void const * source, void * destination, int size, int available)
{
	if (source == nullptr || destination == nullptr || size == 0) {
		return 0;
	}
	auto const * from = static_cast<unsigned char const *>(source);
	auto * to = static_cast<unsigned char *>(destination);
	int read = 0;
	int left = size;
	int written = 0;
	unsigned char sample = 0x80;
	// FIX VqaWWBounds: the executable writes a code's whole run past
	// `size` and reads past the data; this stops writes at `size` and
	// reads at `available`.
	constexpr bool Guarded = Fixes::Enabled;
	auto const put = [&](unsigned char value) {
		if (!Guarded || written < size) {
			to[written] = value;
		}
		++written;
	};
	auto const next = [&]() -> int {
		if (Guarded && read >= available) {
			return -1;
		}
		return from[read++];
	};
	while (left > 0) {
		int const byte = next();
		if (byte < 0) {
			break;
		}
		int const code = byte >> 6;
		int const count = byte & 0x3F;
		if (code == 2) {
			if ((count & 0x20) != 0) {
				// A 5-bit signed delta (bit 4 the sign), not held within
				// 0 .. 255.
				int const low = count & 0x1F;
				int const delta = (low & 0x10) != 0 ? low - 0x20 : low;
				sample = static_cast<unsigned char>(sample + delta);
				put(sample);
				--left;
			} else {
				// count + 1 bytes as they are; the last is the sample.
				int const run = count + 1;
				for (int i = 0; i < run; ++i) {
					int const value = next();
					sample = static_cast<unsigned char>(value < 0 ? 0 : value);
					put(sample);
				}
				left -= run;
			}
		} else if (code == 1) {
			// count + 1 bytes of two 4-bit deltas (the low nibble first).
			for (int i = 0; i <= count; ++i) {
				int const value = next();
				if (value < 0) {
					break;
				}
				sample = Saturate(sample, WWDeltas4[value & 0xF]);
				put(sample);
				sample = Saturate(sample, WWDeltas4[value >> 4]);
				put(sample);
				left -= 2;
			}
		} else if (code == 0) {
			// count + 1 bytes of four 2-bit deltas (the low bits first).
			for (int i = 0; i <= count; ++i) {
				int const value = next();
				if (value < 0) {
					break;
				}
				for (int shift = 0; shift < 8; shift += 2) {
					sample = Saturate(sample, WWDeltas2[(value >> shift) & 3]);
					put(sample);
				}
				left -= 4;
			}
		} else {
			// count + 1 copies of the sample.
			for (int i = 0; i <= count; ++i) {
				put(sample);
			}
			left -= count + 1;
		}
	}
	return read;
}
