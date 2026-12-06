// The VQA library's opening, closing, buffers and header chunks
// (movie/vqalibrary.h), wave 16b, middle range.

#include "audio/vqasound.h"
#include "movie/vqainternal.h"
#include "movie/vqalibrary.h"
#include "platform/crtfile.h"
#include "runtime/fixes.h"

#include <cstdint>
#include <cstring>
#include <new>

using namespace VQAInternal;

namespace {

unsigned const FORM = Id('F', 'O', 'R', 'M');
unsigned const WVQA = Id('W', 'V', 'Q', 'A');
unsigned const VQHD = Id('V', 'Q', 'H', 'D');
unsigned const FINF = Id('F', 'I', 'N', 'F');
unsigned const LINF = Id('L', 'I', 'N', 'F');
unsigned const LINH = Id('L', 'I', 'N', 'H');
unsigned const LIND = Id('L', 'I', 'N', 'D');
unsigned const CINF = Id('C', 'I', 'N', 'F');
unsigned const CINH = Id('C', 'I', 'N', 'H');
unsigned const CIND = Id('C', 'I', 'N', 'D');
unsigned const PINF = Id('P', 'I', 'N', 'F');
unsigned const PINH = Id('P', 'I', 'N', 'H');
unsigned const PIND = Id('P', 'I', 'N', 'D');
unsigned const MFCI = Id('M', 'F', 'C', 'I');
unsigned const MFCH = Id('M', 'F', 'C', 'H'); // 0x4843464D, as 0x7C12DA compares it
unsigned const MFCD = Id('M', 'F', 'C', 'D');
unsigned const MFCT = Id('M', 'F', 'C', 'T');
unsigned const MSCI = Id('M', 'S', 'C', 'I');
unsigned const MSCH = Id('M', 'S', 'C', 'H'); // 0x4843534D, as 0x7C175A compares it
unsigned const MSCT = Id('M', 'S', 'C', 'T');
unsigned const CLIP = Id('C', 'L', 'I', 'P');

struct ChunkHeader
{
	unsigned Id;
	unsigned Size; // big-endian in the file
};

// The VQHD chunk's 0x2A bytes into the handle's fields (+0xE8 ..
// +0x111; the executable reads them there directly).
void StoreHeader(VQAHandle * handle, unsigned char const * bytes)
{
	auto const word = [bytes](int at) {
		unsigned short value;
		std::memcpy(&value, bytes + at, 2);
		return value;
	};
	auto const dword = [bytes](int at) {
		unsigned value;
		std::memcpy(&value, bytes + at, 4);
		return value;
	};
	handle->HeaderVersion = word(0x00);       // +0xE8
	handle->HeaderFlags = word(0x02);         // +0xEA
	handle->HeaderFrames = word(0x04);        // +0xEC
	handle->ImageWidth = word(0x06);          // +0xEE
	handle->ImageHeight = word(0x08);         // +0xF0
	handle->BlockWidth = bytes[0x0A];         // +0xF2
	handle->BlockHeight = bytes[0x0B];        // +0xF3
	handle->HeaderRate = bytes[0x0C];         // +0xF4
	handle->CodebookParts = bytes[0x0D];      // +0xF5
	handle->HeaderColors = word(0x0E);        // +0xF6
	handle->MaxBlocks = word(0x10);           // +0xF8
	handle->X = word(0x12);                   // +0xFA
	handle->Y = word(0x14);                   // +0xFC
	handle->MaxPointerSize = word(0x16);      // +0xFE
	handle->HeaderAudioRate = word(0x18);     // +0x100
	handle->HeaderAudioChannels = bytes[0x1A]; // +0x102
	handle->HeaderAudioBits = bytes[0x1B];    // +0x103
	handle->AltAudioRate = word(0x1C);        // +0x104
	handle->AltAudioChannels = bytes[0x1E];   // +0x106
	handle->AltAudioBits = bytes[0x1F];       // +0x107
	handle->HeaderColorMode = bytes[0x20];    // +0x108
	handle->Header109 = bytes[0x21];          // +0x109
	handle->MaxCodebookSize = dword(0x22);    // +0x10A
	handle->AudioPreload = dword(0x26);       // +0x10E
}

// Reads a chunk header; `size` comes back byte-swapped.
int ReadHeader(VQAHandle * handle, ChunkHeader & header)
{
	int const result = Read(handle, &header, 8);
	header.Size = Swap(header.Size);
	return result;
}

// The two blocks a custom chunk type keeps per frame buffer: the slot's
// buffers (12 bytes each in the executable) and their data, `stride`
// bytes apart (`room` each). False when either allocation failed.
bool MakeSlot(VQAHandle * handle, VQAChunkSlot & slot, int count, unsigned stride)
{
	slot.Count = count;
	slot.Next = 0;
	auto * const buffers = static_cast<VQAChunkBuffer *>(Allocate(handle, static_cast<int>(sizeof(VQAChunkBuffer)) * count, count * SlotSize));
	if (buffers == nullptr) {
		return false;
	}
	slot.Buffers = buffers;
	int const dataSize = static_cast<int>(Even(stride)) * count;
	auto * const data = static_cast<unsigned char *>(Allocate(handle, dataSize, dataSize));
	if (data == nullptr) {
		return false;
	}
	for (int i = 0; i < count; ++i) {
		// The executable sets the data pointer and the frame (-1) and
		// leaves the size as the allocation had it; zero here.
		new (&buffers[i]) VQAChunkBuffer{};
		buffers[i].Data = data + static_cast<unsigned>(i) * stride;
		buffers[i].Frame = -1;
	}
	return true;
}

} // namespace

// gamemd 0x7C2590 VQA::Open(const char *, VQAConfig *, VQAHandle * *)
int VQA::Open(char const * name, VQAConfig * config, VQAHandle ** result)
{
	*result = nullptr;
	if (config == nullptr) {
		return -0x11;
	}
	if (config->Timer == nullptr) { // +0x10
		return -0xF;
	}
	if (config->TimerRate == 0) { // +0x38
		return -0x10;
	}
	VQAMemoryHandler const memory = config->MemoryHandler != nullptr ? config->MemoryHandler : &DefaultMemoryHandler; // 0x7BE5D0
	void * const block = memory(nullptr, 2, nullptr, static_cast<int>(sizeof(VQAHandle)));
	if (block == nullptr) {
		return -8;
	}
	memory(static_cast<VQAHandle *>(block), 4, block, static_cast<int>(sizeof(VQAHandle)));
	VQAHandle * const handle = new (block) VQAHandle{}; // the 0x1F7 dwords zeroed
	handle->MemoryUsed = HandleSize; // +0x30
	handle->Config = *config;        // +0x40, 0x22 dwords
	if (handle->Config.MemoryHandler == nullptr) {
		handle->Config.MemoryHandler = &DefaultMemoryHandler;
	}
	if (handle->Config.StreamHandler == nullptr) {
		handle->Config.StreamHandler = &FileStream; // 0x7BF240
	}
	if (Stream(handle, 3, const_cast<char *>(name), 0) != 0) {
		handle->Config.MemoryHandler(handle, 5, handle, static_cast<int>(sizeof(VQAHandle)));
		handle->Config.MemoryHandler(handle, 3, handle, 0);
		return -3;
	}
	std::size_t const length = std::strlen(name);
	std::size_t const skip = length > 0x1F ? length - 0x1F : 0;
	std::strcpy(handle->NameTail, name + skip); // +0xC8

	ChunkHeader header;
	if (Read(handle, &header, 8) != 0) {
		Close(handle);
		return -4;
	}
	if (header.Id != FORM || header.Size == 0) { // the size not swapped, only tested
		Close(handle);
		return -7;
	}
	if (Read(handle, &header, 4) != 0) {
		Close(handle);
		return -4;
	}
	if (header.Id != WVQA) {
		Close(handle);
		return -7;
	}
	VQAConfig & own = handle->Config;
	for (;;) {
		if (ReadHeader(handle, header) != 0) {
			Close(handle);
			return -4;
		}
		int const size = static_cast<int>(header.Size);
		int answer = -1;
		if (header.Id == VQHD) {
			if (size != 0x2A) {
				Close(handle);
				return -7;
			}
			unsigned char bytes[0x2A];
			if (Read(handle, bytes, 0x2A) != 0) {
				Close(handle);
				return -4;
			}
			StoreHeader(handle, bytes);
			handle->Version = handle->HeaderVersion;       // +0x00
			handle->Frames = handle->HeaderFrames;         // +0x10, zero-extended
			handle->Width = handle->ImageWidth;            // +0x02
			handle->Height = handle->ImageHeight;          // +0x04
			handle->ColorMode = handle->HeaderColorMode;   // +0x0C
			handle->FrameRate = handle->HeaderRate;        // +0x0E
			if (own.Unknown30 == -1) { // +0x70
				own.Unknown30 = handle->HeaderRate;
			}
			if (own.Unknown34 == -1) { // +0x74
				own.Unknown34 = handle->HeaderRate;
			}
			if (own.Unknown34 == -1 || own.Unknown34 == 0) {
				own.Unknown34 = handle->HeaderRate;
			}
			if (handle->HeaderVersion > 1 && (handle->HeaderFlags & 2) == 0) {
				own.OptionFlags &= ~0x40u; // +0x84: no second track to play
			}
			continue;
		}
		if (header.Id == FINF) {
			break;
		}
		if (header.Id == CINF) {
			answer = ReadCodebookInfo(handle, size); // 0x7C1A70
		} else if (header.Id == LINF) {
			answer = ReadMarkers(handle, size); // 0x7C1150
		} else if (header.Id == PINF) {
			answer = ReadGroupInfo(handle, size); // 0x7C1BE0
		} else if (header.Id == MFCI) {
			answer = ReadChunkInfo(handle, size); // 0x7C12B0
		} else if (header.Id == MSCI) {
			answer = ReadStreamInfo(handle, size); // 0x7C1730
		} else if (header.Id == CLIP) {
			answer = ReadClip(handle, size); // 0x7C1130
		} else {
			if (Skip(handle, Even(header.Size)) != 0) {
				Close(handle);
				return -6;
			}
			continue;
		}
		if (answer != -1) {
			Close(handle);
			return -4;
		}
	}

	// FINF: the buffers, then the frame table.
	if (AllocBuffers(handle, static_cast<int>(header.Size)) != -1) { // 0x7BD690
		Close(handle);
		return -8;
	}
	if (ReadFrameInfo(handle, static_cast<int>(header.Size)) != -1) { // 0x7C1D40
		Close(handle);
		return -4;
	}
	if (handle->HeaderColorMode == 0 && handle->GroupCount == 0) { // +0x108, +0x758
		// Without a PINF chunk, a group per key frame.
		int keys = 0;
		for (int i = 0; i < handle->Frames; ++i) {
			if ((handle->FrameOffsets[i] & 0x40000000u) != 0) {
				++keys;
			}
		}
		handle->GroupCount = static_cast<unsigned short>(keys);
	}
	Reset(handle); // 0x7C35C0
	if ((handle->HeaderFlags & 1) == 0) { // +0xEA: no sound in the file
		own.OptionFlags &= ~1u;
	}
	if ((own.OptionFlags & 1) != 0) {
		if (own.SoundHandler == nullptr) { // +0x58
			Close(handle);
			return -0x15;
		}
		if ((own.OptionFlags & 0x40) != 0) {
			handle->AudioRate = handle->AltAudioRate;         // +0x3C from +0x104
			handle->AudioChannels = handle->AltAudioChannels; // +0x3E from +0x106
			handle->AudioBits = handle->AltAudioBits;         // +0x3F from +0x107
		} else {
			handle->AudioRate = handle->HeaderAudioRate;
			handle->AudioChannels = handle->HeaderAudioChannels;
			handle->AudioBits = handle->HeaderAudioBits;
		}
		if (OpenAudio(handle) != -1) { // 0x7BD170
			Close(handle);
			return -0xD;
		}
		Audio_Unknown4125F0(); // 0x4125F0, the answer not read
		handle->Unknown7BC |= 0x40000000u;
		ResetAdpcm(handle->AdpcmState); // 0x7C7350
	} else if (own.SoundHandler != nullptr) {
		own.SoundHandler(handle, 1, nullptr, 0); // no sound
	}
	if ((own.OptionFlags & 0x20) != 0) {
		if ((own.OptionFlags & 0x100) != 0 && handle->MarkerCount != 0) { // +0x714
			int fileSize = 0;
			if (Stream(handle, 9, &fileSize, 0) != 0) {
				fileSize = 0;
			}
			handle->CacheSize = LargestMarkerSpan(handle, fileSize); // 0x7C3860
			// Modelling: the executable leaves the limit unset (whatever
			// lay on the stack) for a memory handler that ignores command
			// 6; no limit (-1) here.
			int limit = -1;
			own.MemoryHandler(handle, 6, &limit, 0);
			if (limit < 0) {
				limit = fileSize > 0 ? fileSize : 0;
			}
			if (handle->CacheSize > limit) {
				handle->CacheSize = limit;
			}
			if (handle->CacheSize > 0) {
				handle->Cache = static_cast<unsigned char *>(Allocate(handle, handle->CacheSize, handle->CacheSize)); // +0x6F4
				if (handle->Cache == nullptr) {
					Close(handle);
					return -8;
				}
				handle->AllocFlags |= 4; // +0x154
				handle->Unknown710 = -1;
				handle->Unknown708 = -1;
				handle->Unknown70C = -1;
			}
		}
		if (own.Unknown70 >= 0) { // +0xB0: a marker to start with
			if (PlayMarker(handle, own.Unknown70, own.Unknown74, 2) != -1) { // 0x7C3430
				Close(handle);
				return -0x17;
			}
		} else if (PlayRange(handle, 0, handle->StopFrame, 0, 0) != -1) { // 0x7C34B0
			Close(handle);
			return -0x17;
		}
	} else {
		handle->RangeEnd = handle->StopFrame; // +0x12C from +0x11C
	}
	if (SetupBlocks(handle) != -1) { // 0x7BE670
		return -3; // the handle is not closed (as in the executable)
	}
	if ((own.OptionFlags & 0x20) == 0 || own.Unknown70 < 0) {
		if (Preload(handle) != -1) { // 0x7C0490
			Close(handle);
			return -4;
		}
	}
	*result = handle;
	return -1;
}

// gamemd 0x7C2C60 VQA::Close(VQAHandle *)
void VQA::Close(VQAHandle * handle)
{
	if ((handle->Config.OptionFlags & 1) != 0 && (handle->HeaderFlags & 3) != 0) { // +0x84, +0xEA
		CloseAudio(handle); // 0x7BD210
		if ((handle->Unknown7BC & 0x40000000u) != 0) {
			Audio_Unknown412600(); // 0x412600, the answer not read
			handle->Unknown7BC &= ~0x40000000u;
		}
	}
	if ((handle->Flags & 0x20) != 0 && handle->OwnBuffer != nullptr) { // +0x150, +0x158
		handle->Config.MemoryHandler(handle, 5, handle->OwnBuffer, static_cast<int>(handle->OwnHeight * handle->OwnWidth));
		handle->Config.MemoryHandler(handle, 3, handle->OwnBuffer, 0);
	}
	FreeBuffers(handle); // 0x7BDF80
	Stream(handle, 4, nullptr, 0);
	VQAMemoryHandler const memory = handle->Config.MemoryHandler;
	memory(handle, 5, handle, static_cast<int>(sizeof(VQAHandle))); // 0x7DC in the executable
	memory(handle, 3, handle, 0);
}

// gamemd 0x7BF240 VQA::FileStream(VQAHandle *, int, void *, int) (?)
int VQA::FileStream(VQAHandle * handle, int command, void * buffer, int size)
{
	int const fd = handle->Config.Unknown78; // +0xB8
	switch (command) {
	case 3: {
		int const opened = Platform::Crt_Open(static_cast<char const *>(buffer), Platform::CrtOpenBinary); // 0x7D5433
		if (opened == -1) {
			return -1;
		}
		handle->Config.Unknown78 = opened;
		return 0;
	}
	case 4:
		Platform::Crt_Close(fd); // 0x7D2A74
		return 0;
	case 5:
		return Platform::Crt_Read(fd, buffer, static_cast<unsigned>(size)) != size ? 1 : 0; // 0x7D07DF
	case 6:
		return 1;
	case 7: {
		int const whence = static_cast<int>(reinterpret_cast<std::intptr_t>(buffer));
		return Platform::Crt_Lseek(fd, size, whence) == -1 ? 1 : 0; // 0x7D7638
	}
	case 8: {
		// The place is checked by reading the byte before it (or, for a
		// place at or before the origin, the byte at it and stepping back).
		int const whence = static_cast<int>(reinterpret_cast<std::intptr_t>(buffer));
		unsigned char byte;
		if (size > 0) {
			if (Platform::Crt_Lseek(fd, size - 1, whence) == -1) {
				return 1;
			}
			return Platform::Crt_Read(fd, &byte, 1) == 1 ? 0 : 1;
		}
		if (Platform::Crt_Lseek(fd, size, whence) == -1) {
			return 1;
		}
		if (Platform::Crt_Read(fd, &byte, 1) != 1) {
			return 1;
		}
		return Platform::Crt_Lseek(fd, -1, 1) == -1 ? 1 : 0;
	}
	case 9:
		*static_cast<int *>(buffer) = static_cast<int>(Platform::Crt_FileLength(fd)); // 0x7DDF78
		return 0;
	default:
		return 0;
	}
}

int VQA::CacheStream(VQAHandle * handle, int command, void * buffer, int size)
{
	switch (command) {
	case 5:
		if (handle->CacheRead + size > handle->CacheFill) { // +0x704, +0x700
			return 1;
		}
		std::memcpy(buffer, handle->Cache + handle->CacheRead, static_cast<std::size_t>(size)); // +0x6F4
		handle->CacheRead += size;
		return 0;
	case 6:
		return 1;
	case 7:
	case 8: {
		int const whence = static_cast<int>(reinterpret_cast<std::intptr_t>(buffer));
		if (whence == 0) {
			if (size < handle->CacheStart) { // +0x6FC
				return 1;
			}
			handle->CacheRead = size - handle->CacheStart;
			return 0;
		}
		if (whence == 1) {
			handle->CacheRead += size;
			return 0;
		}
		return 1;
	}
	default:
		return 0;
	}
}

// gamemd 0x7BD690 VQA::AllocBuffers(VQAHandle *, int) (?)
int VQA::AllocBuffers(VQAHandle * handle, int)
{
	VQAConfig & config = handle->Config;
	if (config.Unknown48 == 0) { // +0x88
		return -8;
	}
	// The shared codebook: an entry per block, 4-byte aligned (the low two
	// bits of the low byte cleared), twice for 16-bit pixels.
	unsigned shared = (static_cast<unsigned>(handle->MaxBlocks) * handle->BlockWidth * handle->BlockHeight + 4) & ~3u; // +0xF8, +0xF2, +0xF3
	if (handle->HeaderColorMode == 1 || handle->HeaderColorMode == 4) {
		shared += shared;
	}
	handle->SharedCodebookSize = static_cast<int>(shared); // +0x774
	if (handle->MaxCodebookSize > shared) { // +0x10A
		return -3;
	}
	if (handle->MaxCodebookSize == 0) {
		handle->MaxCodebookSize = shared;
	}
	if (config.Unknown4C <= 0) { // +0x8C: work the codebook buffers out
		int parts = handle->CodebookInfoCount != 0 ? handle->CodebookInfoParts : handle->CodebookParts; // +0x74C, +0x74E, +0xF5
		if (parts == handle->Frames) {
			config.Unknown4C = 1;
		} else {
			int count = 0;
			if (config.Unknown48 > 1) {
				if constexpr (Fixes::Enabled) {
					// FIX VqaAllocNoParts: the executable divides by zero
					// for a movie without codebook parts and CINF; this
					// counts one part.
					if (parts == 0) {
						parts = 1;
					}
				}
				count = (config.Unknown48 - 2) / parts + 1;
				if ((config.OptionFlags & 0x20) != 0) {
					int const markers = handle->MarkerCount; // +0x714
					if (markers == 0) {
						count += 2;
					} else {
						int const every = handle->CodebookParts;
						bool startsAway = false;
						bool endsAway = false;
						if (every > 0) {
							for (int i = 0; i < markers; ++i) {
								if (handle->Markers[i].Start % every != 0) {
									startsAway = true;
									break;
								}
							}
							for (int i = 0; i < markers; ++i) {
								if (handle->Markers[i].End % every != 0) {
									endsAway = true;
									break;
								}
							}
						} else {
							// From the CINF table: a marker start (or end)
							// that is a codebook's first frame ends the
							// search for that side.
							int const entries = handle->CodebookInfoCount;
							startsAway = true;
							endsAway = true;
							for (int m = 0; m < markers && (startsAway || endsAway); ++m) {
								if (startsAway) {
									for (int e = 0; e < entries; ++e) {
										if (handle->Markers[m].Start == CodebookInfoFrame(handle, e)) {
											startsAway = false;
											break;
										}
									}
								}
								if (endsAway) {
									for (int e = 0; e < entries; ++e) {
										if (handle->Markers[m].End == CodebookInfoFrame(handle, e)) {
											endsAway = false;
											break;
										}
									}
								}
							}
						}
						if (startsAway) {
							++count;
						}
						if (endsAway) {
							++count;
						}
					}
				}
			}
			config.Unknown4C = count + 2;
		}
	}
	handle->AllocFlags |= 1; // +0x154
	handle->CodebookSize = static_cast<int>((handle->MaxCodebookSize + 0x10) & ~3u); // +0x768
	handle->SharedCodebook = static_cast<unsigned char *>(Allocate(handle, handle->SharedCodebookSize, handle->SharedCodebookSize)); // +0x6F0
	if (handle->SharedCodebook == nullptr) {
		FreeBuffers(handle);
		return -8;
	}
	VQACodebookNode * previous = nullptr;
	VQACodebookNode * node = nullptr;
	for (int i = 0; i < config.Unknown4C; ++i) {
		int const bytes = handle->CodebookSize;
		void * const block = Allocate(handle, static_cast<int>(sizeof(VQACodebookNode)) + bytes, CodebookHeader + bytes);
		if (block == nullptr) {
			FreeBuffers(handle);
			return -8;
		}
		node = new (block) VQACodebookNode{};
		node->Data = reinterpret_cast<unsigned char *>(node + 1);
		if (previous == nullptr) {
			handle->CodebookNodes = node; // +0x6EC
		} else {
			previous->Next = node;
			node->Prev = previous;
		}
		previous = node;
	}
	if (node != nullptr) {
		node->Next = handle->CodebookNodes;
		handle->CodebookNodes->Prev = node;
	}
	handle->CodebookLoad = handle->CodebookNodes;    // +0x164
	handle->CodebookCurrent = handle->CodebookNodes; // +0x168
	handle->CodebookSize -= 4;
	handle->PaletteRoom = 0x3FC; // +0x770
	// FIX VqaZeroBlockSize: a zero block size divides by zero in the
	// executable; this makes no blocks.
	int const across = !Fixes::Enabled || handle->BlockWidth != 0 ? handle->ImageWidth / handle->BlockWidth : 0;
	int const down = !Fixes::Enabled || handle->BlockHeight != 0 ? handle->ImageHeight / handle->BlockHeight : 0;
	handle->SharedPointerSize = static_cast<int>(static_cast<unsigned>(across * down * 2 + 4) & ~3u); // +0x778
	unsigned pointers;
	if (handle->MaxPointerSize == 0) { // +0xFE
		pointers = static_cast<unsigned>(handle->SharedPointerSize);
	} else {
		pointers = handle->MaxPointerSize;
		if (handle->HeaderVersion > 2) { // +0xE8: counted in 256 bytes
			pointers <<= 8;
		}
	}
	handle->AllocFlags |= 2;
	handle->PointerSize = static_cast<int>((pointers + 8) & ~3u); // +0x76C
	handle->SharedPointers = static_cast<unsigned char *>(Allocate(handle, handle->SharedPointerSize, handle->SharedPointerSize)); // +0x6E8
	if (handle->SharedPointers == nullptr) {
		FreeBuffers(handle);
		return -8;
	}
	VQAFrameNode * previousFrame = nullptr;
	VQAFrameNode * frame = nullptr;
	for (int i = 0; i < config.Unknown48; ++i) {
		int const bytes = handle->PaletteRoom + handle->PointerSize;
		void * const block = Allocate(handle, static_cast<int>(sizeof(VQAFrameNode)) + bytes, FrameHeader + bytes);
		if (block == nullptr) {
			FreeBuffers(handle);
			return -8;
		}
		frame = new (block) VQAFrameNode{};
		frame->Data = reinterpret_cast<unsigned char *>(frame + 1);
		frame->Codebook = nullptr;
		frame->Palette = frame->Data + handle->PointerSize;
		if (previousFrame == nullptr) {
			handle->FrameNodes = frame; // +0x6E4
		} else {
			previousFrame->Next = frame;
			frame->Prev = previousFrame;
		}
		previousFrame = frame;
	}
	if (frame != nullptr) {
		frame->Next = handle->FrameNodes;
		handle->FrameNodes->Prev = frame;
	}
	handle->FrameLoad = handle->FrameNodes; // +0x170
	handle->DrawNode = handle->FrameNodes;  // +0x1A0
	handle->Presented = handle->FrameNodes; // +0x6DC
	handle->PaletteRoom -= 4;
	handle->PointerSize -= 4;
	if ((handle->HeaderFlags & 1) != 0 && (config.OptionFlags & 1) != 0) {
		if (handle->HeaderVersion < 2) {
			handle->AudioChannels = 1;
			handle->AudioRate = 0x5622; // 22050
			handle->AudioBits = 8;
			handle->AudioBytesPerSecond = 0x5622; // +0x7CC
		} else {
			unsigned char bits;
			if ((config.OptionFlags & 0x40) != 0 && (handle->HeaderFlags & 2) != 0) {
				handle->AudioRate = handle->AltAudioRate;
				handle->AudioChannels = handle->AltAudioChannels;
				bits = handle->AltAudioBits;
			} else {
				handle->AudioRate = handle->HeaderAudioRate;
				handle->AudioChannels = handle->HeaderAudioChannels;
				bits = handle->HeaderAudioBits;
			}
			handle->AudioBits = bits;
			handle->AudioBytesPerSecond = (static_cast<unsigned>(bits) >> 3) * handle->AudioRate * handle->AudioChannels;
		}
		unsigned const slot = static_cast<unsigned>(config.Unknown5C); // +0x9C
		if (config.Unknown58 == -1) { // +0x98: a second and a half, whole slots
			unsigned const second = handle->AudioBytesPerSecond;
			// FIX VqaZeroSlotSize: a zero slot size divides by zero in
			// the executable (here and below); this makes no sound buffer
			// (the -0x12 below).
			config.Unknown58 = !Fixes::Enabled || slot != 0 ? static_cast<int>(((second >> 1) + second) / slot * slot) : 0;
		}
		if (config.Unknown58 <= 0 || (Fixes::Enabled && slot == 0)) {
			FreeBuffers(handle);
			return -0x12;
		}
		if (config.Unknown54 == nullptr) { // +0x94
			handle->AudioBuffer = static_cast<unsigned char *>(Allocate(handle, config.Unknown58, config.Unknown58)); // +0x78C
			if (handle->AudioBuffer == nullptr) {
				FreeBuffers(handle);
				return -8;
			}
		} else {
			handle->AudioBuffer = static_cast<unsigned char *>(config.Unknown54);
		}
		handle->AudioSlots = static_cast<unsigned>(config.Unknown58 / static_cast<int>(slot)); // +0x79C
		int const slots = static_cast<int>(handle->AudioSlots);
		handle->AudioSlotFull = static_cast<unsigned char *>(Allocate(handle, slots, slots)); // +0x794
		if (handle->AudioSlotFull == nullptr) {
			FreeBuffers(handle);
			return -8;
		}
		std::memset(handle->AudioSlotFull, 0, handle->AudioSlots);
		handle->AudioSlotPlays = static_cast<unsigned short *>(Allocate(handle, slots * 2, slots * 2)); // +0x798
		if (handle->AudioSlotPlays == nullptr) {
			FreeBuffers(handle);
			return -8;
		}
		std::memset(handle->AudioSlotPlays, 0, handle->AudioSlots * 2);
		// A frame's sound and some: twice a frame's bytes and 100.
		// FIX VqaChunkRoomNoRate: a header without a frame rate divides by
		// zero in the executable; this counts one frame a second.
		unsigned const rate = !Fixes::Enabled || handle->HeaderRate != 0 ? handle->HeaderRate : 1;
		handle->AudioChunkRoom = handle->AudioBytesPerSecond / rate * 2 + 0x64; // +0x7B4
		handle->AudioChunk = static_cast<unsigned char *>(Allocate(handle, static_cast<int>(handle->AudioChunkRoom), static_cast<int>(handle->AudioChunkRoom))); // +0x7A8
		if (handle->AudioChunk == nullptr) {
			FreeBuffers(handle);
			return -8;
		}
		handle->AudioSilence = static_cast<unsigned char *>(handle->Config.MemoryHandler(handle, 2, nullptr, static_cast<int>(slot))); // +0x7B8
		if (handle->AudioSilence == nullptr) {
			FreeBuffers(handle);
			return -8;
		}
		handle->Config.MemoryHandler(handle, 4, handle->AudioSilence, static_cast<int>(slot));
		std::memset(handle->AudioSilence, 0, slot);
		handle->MemoryUsed += static_cast<int>(slot); // counted after the clear
	}
	int const table = static_cast<int>(handle->HeaderFrames) * 4; // +0xEC
	handle->FrameOffsets = static_cast<unsigned *>(Allocate(handle, table, table)); // +0x764
	if (handle->FrameOffsets == nullptr) {
		FreeBuffers(handle);
		return -8;
	}
	return -1;
}

// gamemd 0x7BDF80 VQA::FreeBuffers(VQAHandle *) (?)
void VQA::FreeBuffers(VQAHandle * handle)
{
	// The blocks are freed and their pointers left set, but for the shared
	// pointers and codebook.
	// FIX VqaFreeClears: VQA::Open's failure path frees each block a
	// second time through VQA::Close in the executable; this clears each
	// pointer once its block is freed.
	constexpr bool Clear = Fixes::Enabled;
	VQAConfig const & config = handle->Config;
	if (handle->Cache != nullptr) { // +0x6F4
		Free(handle, handle->Cache, handle->CacheSize);
		if (Clear) {
			handle->Cache = nullptr;
		}
	}
	if (handle->FrameOffsets != nullptr) { // +0x764
		Free(handle, handle->FrameOffsets, static_cast<int>(handle->HeaderFrames) * 4);
		if (Clear) {
			handle->FrameOffsets = nullptr;
		}
	}
	if (config.Unknown54 == nullptr && handle->AudioBuffer != nullptr) { // +0x94, +0x78C
		Free(handle, handle->AudioBuffer, config.Unknown58);
		if (Clear) {
			handle->AudioBuffer = nullptr;
		}
	}
	if (handle->AudioSlotFull != nullptr) { // +0x794
		Free(handle, handle->AudioSlotFull, static_cast<int>(handle->AudioSlots));
		if (Clear) {
			handle->AudioSlotFull = nullptr;
		}
	}
	if (handle->AudioSlotPlays != nullptr) { // +0x798
		Free(handle, handle->AudioSlotPlays, static_cast<int>(handle->AudioSlots) * 2);
		if (Clear) {
			handle->AudioSlotPlays = nullptr;
		}
	}
	if (handle->AudioChunk != nullptr) { // +0x7A8
		Free(handle, handle->AudioChunk, static_cast<int>(handle->AudioChunkRoom));
		if (Clear) {
			handle->AudioChunk = nullptr;
		}
	}
	if (handle->AudioSilence != nullptr) { // +0x7B8
		Free(handle, handle->AudioSilence, config.Unknown5C);
		if (Clear) {
			handle->AudioSilence = nullptr;
		}
	}
	// The ring sizes grow by 4 for every buffer freed (the executable adds
	// the 4 back inside the loop), so the unlock sizes after the first are
	// 4 bytes too many each; kept.
	VQAFrameNode * frame = handle->FrameNodes; // +0x6E4
	for (int i = 0; i < config.Unknown48 && frame != nullptr; ++i) { // +0x88
		VQAFrameNode * const next = frame->Next;
		handle->PointerSize += 4;  // +0x76C
		handle->PaletteRoom += 4;  // +0x770
		Free(handle, frame, static_cast<int>(sizeof(VQAFrameNode)) + handle->PointerSize + handle->PaletteRoom);
		frame = next;
	}
	if (Clear) {
		handle->FrameNodes = nullptr;
		handle->FrameLoad = nullptr;
		handle->DrawNode = nullptr;
		handle->Presented = nullptr;
	}
	if ((handle->AllocFlags & 2) != 0 && handle->SharedPointers != nullptr) { // +0x154, +0x6E8
		Free(handle, handle->SharedPointers, handle->SharedPointerSize);
		handle->SharedPointers = nullptr;
	}
	VQACodebookNode * codebook = handle->CodebookNodes; // +0x6EC
	for (int i = 0; i < config.Unknown4C && codebook != nullptr; ++i) { // +0x8C
		VQACodebookNode * const next = codebook->Next;
		handle->CodebookSize += 4; // +0x768
		Free(handle, codebook, static_cast<int>(sizeof(VQACodebookNode)) + handle->CodebookSize);
		codebook = next;
	}
	if (Clear) {
		handle->CodebookNodes = nullptr;
		handle->CodebookLoad = nullptr;
		handle->CodebookCurrent = nullptr;
		handle->CodebookDrawn = nullptr;
	}
	if ((handle->AllocFlags & 1) != 0 && handle->SharedCodebook != nullptr) { // +0x6F0
		Free(handle, handle->SharedCodebook, handle->SharedCodebookSize);
		handle->SharedCodebook = nullptr;
	}
	if (handle->GroupStarts != nullptr) { // +0x760
		Free(handle, handle->GroupStarts, handle->GroupCount * 2);
		if (Clear) {
			handle->GroupStarts = nullptr;
		}
	}
	if (handle->CodebookInfo != nullptr) { // +0x754
		Free(handle, handle->CodebookInfo, handle->CodebookInfoCount * 6);
		if (Clear) {
			handle->CodebookInfo = nullptr;
		}
	}
	// The custom chunk buffers: per type its data (the stride rounded up,
	// times the buffers) and its buffer list.
	auto const freeSlots = [handle](VQAChunkSlot * slots, VQAChunkType const * types, unsigned count, bool frameTypes) {
		for (unsigned i = 0; i < count; ++i) {
			VQAChunkSlot & slot = slots[i];
			VQAChunkBuffer * const buffers = slot.Buffers;
			if constexpr (Fixes::Enabled) {
				// FIX VqaFreeNoBuffers: the executable reads the first
				// buffer's data through a type's null list; this passes
				// over the type.
				if (buffers == nullptr) {
					continue;
				}
			}
			if (buffers[0].Data != nullptr) {
				unsigned const stride = frameTypes ? types[i].Value8 : types[i].Value4;
				Free(handle, buffers[0].Data, static_cast<int>(Even(stride)) * slot.Count);
			}
			Free(handle, buffers, static_cast<int>(sizeof(VQAChunkBuffer)) * slot.Count);
		}
	};
	unsigned const streamTypes = handle->StreamTypeCount; // +0x73C
	// The slots are walked for the count unchecked.
	// FIX VqaFreeNoSlots: the executable walks a null slot list when the
	// count is set; this walks only a list there is.
	if (!Fixes::Enabled || handle->StreamSlots != nullptr) {
		freeSlots(handle->StreamSlots, handle->StreamTypes, streamTypes, false);
	}
	if (handle->StreamSlots != nullptr) { // +0x748
		Free(handle, handle->StreamSlots, static_cast<int>(sizeof(VQAChunkSlot) * streamTypes));
		if (Clear) {
			handle->StreamSlots = nullptr;
		}
	}
	if (handle->StreamTypes != nullptr) { // +0x744
		Free(handle, handle->StreamTypes, static_cast<int>(streamTypes * 16));
		if (Clear) {
			handle->StreamTypes = nullptr;
		}
	}
	unsigned const chunkTypes = handle->ChunkTypeCount; // +0x724
	if (!Fixes::Enabled || handle->ChunkSlots != nullptr) { // FIX VqaFreeNoSlots, as above
		freeSlots(handle->ChunkSlots, handle->ChunkTypes, chunkTypes, true);
	}
	if (handle->ChunkSlots != nullptr) { // +0x738
		Free(handle, handle->ChunkSlots, static_cast<int>(sizeof(VQAChunkSlot) * chunkTypes));
		if (Clear) {
			handle->ChunkSlots = nullptr;
		}
	}
	if (handle->ChunkTypes != nullptr) { // +0x734
		Free(handle, handle->ChunkTypes, static_cast<int>(chunkTypes * 16));
		if (Clear) {
			handle->ChunkTypes = nullptr;
		}
	}
	if (handle->ChunkFrames != nullptr) { // +0x730
		Free(handle, handle->ChunkFrames, static_cast<int>(handle->ChunkFrameCount * 0x18));
		if (Clear) {
			handle->ChunkFrames = nullptr;
		}
	}
	if (handle->Markers != nullptr) { // +0x71C
		Free(handle, handle->Markers, handle->MarkerCount * 4);
		if (Clear) {
			handle->Markers = nullptr;
		}
	}
}

// gamemd 0x7BE670 VQA::SetupBlocks(VQAHandle *) (?)
int VQA::SetupBlocks(VQAHandle * handle)
{
	// FIX VqaZeroBlockSize, as in AllocBuffers.
	handle->BlocksAcross = !Fixes::Enabled || handle->BlockWidth != 0 ? handle->ImageWidth / handle->BlockWidth : 0;   // +0x6C4
	handle->BlocksDown = !Fixes::Enabled || handle->BlockHeight != 0 ? handle->ImageHeight / handle->BlockHeight : 0;  // +0x6C8
	handle->BlockCount = handle->BlocksAcross * handle->BlocksDown; // +0x6CC
	handle->Drawer1 = &NoDrawer; // 0x7BF220
	handle->Drawer2 = &NoDrawer;
	// The presenter that shows nothing first, overwritten below either way.
	handle->Presenter = &NoPresenter; // 0x7BF230
	unsigned const flags = handle->Config.DrawFlags; // +0x80
	if ((flags & 1) == 0) {
		handle->Loader = &StepFrame;        // +0x77C; 0x7BEA40
		handle->Presenter = &PresentFrame;  // +0x780; 0x7BF0B0
	} else {
		handle->Loader = &StepAndDraw;      // 0x7BF140
		handle->Presenter = &PresentPalette; // 0x7BF190
	}
	int const size = (handle->BlockWidth << 8) | handle->BlockHeight;
	if (size == 0x404) {
		switch (handle->HeaderColorMode) { // +0x108
		case 0:
			handle->Drawer1 = &DrawBlocks4x4;
			if ((handle->HeaderFlags & 4) != 0) { // +0xEA
				if ((flags & 0x80) != 0) {
					handle->Drawer2 = &DrawPartial4x4Opaque;
				} else if ((flags & 0x40) != 0) {
					handle->Drawer2 = &DrawPartial4x4Half;
				} else {
					handle->Drawer2 = &DrawPartial4x4;
				}
			} else if ((flags & 0x40) != 0) {
				handle->Drawer1 = &DrawBlocks4x4Half;
			}
			break;
		case 1:
			handle->Drawer1 = &DrawBlocks4x4Raw;
			handle->Drawer2 = &DrawRuns4x4;
			break;
		case 4:
			handle->Drawer1 = &DrawWords4x4;
			handle->Drawer2 = &DrawCodes4x4;
			break;
		default:
			break;
		}
	} else if (size == 0x402) {
		if (handle->HeaderColorMode == 0) {
			handle->Drawer1 = &DrawBlocks4x2;
			if ((handle->HeaderFlags & 4) != 0) {
				handle->Drawer2 = (flags & 0x80) != 0 ? &DrawPartial4x2Opaque : &DrawPartial4x2;
			}
		} else if (handle->HeaderColorMode == 4) {
			handle->Drawer1 = &DrawWords4x2;
			handle->Drawer2 = &DrawCodes4x2;
		}
	}
	return -1;
}

// gamemd 0x7C1130 VQA::ReadClip(VQAHandle *, int) (?)
int VQA::ReadClip(VQAHandle * handle, int size)
{
	return ReadRegion(handle, handle->ClipData, sizeof(handle->ClipData), Even(static_cast<unsigned>(size))) == 0 ? -1 : -4; // +0x112
}

// gamemd 0x7C1150 VQA::ReadMarkers(VQAHandle *, int) (?)
int VQA::ReadMarkers(VQAHandle * handle, int)
{
	ChunkHeader header;
	if (ReadHeader(handle, header) != 0) {
		return -2;
	}
	if (header.Id != LINH) {
		return -4;
	}
	unsigned char region[8];
	std::memcpy(region, &handle->MarkerCount, 2);
	std::memcpy(region + 2, &handle->MarkerFlags, 2);
	std::memcpy(region + 4, handle->LinhRest, 4);
	if (ReadRegion(handle, region, sizeof(region), Even(header.Size)) != 0) { // +0x714
		return -4;
	}
	std::memcpy(&handle->MarkerCount, region, 2);
	std::memcpy(&handle->MarkerFlags, region + 2, 2);
	std::memcpy(handle->LinhRest, region + 4, 4);
	int const count = handle->MarkerCount;
	if (count > 0) {
		handle->Markers = static_cast<VQAMarker *>(Allocate(handle, count * 4, count * 4)); // +0x71C
		if (handle->Markers == nullptr) {
			return -8;
		}
		if (ReadHeader(handle, header) != 0) {
			return -2;
		}
		if (header.Id != LIND) {
			return -4;
		}
		if (ReadInto(handle, handle->Markers, static_cast<unsigned>(count) * 4, Even(header.Size)) != 0) {
			return -4;
		}
	}
	return -1;
}

// gamemd 0x7C12B0 VQA::ReadChunkInfo(VQAHandle *, int) (?)
int VQA::ReadChunkInfo(VQAHandle * handle, int)
{
	ChunkHeader header;
	if (ReadHeader(handle, header) != 0) {
		return -2;
	}
	if (header.Id != MFCH) {
		return -4;
	}
	unsigned char region[16];
	std::memcpy(region, &handle->ChunkFrameCount, 4);
	std::memcpy(region + 4, &handle->ChunkTypeCount, 4);
	std::memcpy(region + 8, handle->MfhcRest, 8);
	if (ReadRegion(handle, region, sizeof(region), Even(header.Size)) != 0) { // +0x720
		return -4;
	}
	std::memcpy(&handle->ChunkFrameCount, region, 4);
	std::memcpy(&handle->ChunkTypeCount, region + 4, 4);
	std::memcpy(handle->MfhcRest, region + 8, 8);
	unsigned const frames = handle->ChunkFrameCount;
	if (frames > 0) {
		int const bytes = static_cast<int>(frames * 0x18);
		handle->ChunkFrames = static_cast<VQAChunkFrame *>(Allocate(handle, bytes, bytes)); // +0x730
		if (handle->ChunkFrames == nullptr) {
			return -8;
		}
		if (ReadHeader(handle, header) != 0) {
			return -2;
		}
		if (header.Id != MFCD) {
			return -4;
		}
		if (ReadInto(handle, handle->ChunkFrames, static_cast<unsigned>(bytes), Even(header.Size)) != 0) {
			return -4;
		}
	}
	unsigned const types = handle->ChunkTypeCount; // +0x724
	if (types > 0) {
		int const bytes = static_cast<int>(types * 16);
		handle->ChunkTypes = static_cast<VQAChunkType *>(Allocate(handle, bytes, bytes)); // +0x734
		if (handle->ChunkTypes == nullptr) {
			return -8;
		}
		if (ReadHeader(handle, header) != 0) {
			return -2;
		}
		if (header.Id != MFCT) {
			return -4;
		}
		if (ReadInto(handle, handle->ChunkTypes, static_cast<unsigned>(bytes), Even(header.Size)) != 0) {
			return -4;
		}
		handle->ChunkSlots = static_cast<VQAChunkSlot *>(Allocate(handle, static_cast<int>(sizeof(VQAChunkSlot) * types), static_cast<int>(types) * SlotSize)); // +0x738
		if (handle->ChunkSlots == nullptr) {
			return -8;
		}
		for (unsigned i = 0; i < types; ++i) {
			new (&handle->ChunkSlots[i]) VQAChunkSlot{};
		}
		for (unsigned i = 0; i < types; ++i) {
			VQAChunkType const & type = handle->ChunkTypes[i];
			unsigned const interval = type.Value4;
			if (interval == 0) {
				continue;
			}
			// A buffer per `interval` frame buffers, one more when a
			// marker's chunks would need another.
			int count = static_cast<int>((static_cast<unsigned>(handle->Config.Unknown48) - 1) / interval + 1);
			int const markers = handle->MarkerCount;
			int tail = 0;
			for (int m = 0; m < markers; ++m) {
				VQAMarker const & marker = handle->Markers[m];
				int head = -1;
				for (unsigned e = 0; e < frames; ++e) {
					VQAChunkFrame const & entry = handle->ChunkFrames[e];
					if (entry.Type != type.Id || entry.Frame < marker.Start) {
						continue;
					}
					if (entry.Frame > marker.End) {
						break;
					}
					if (head < 0) {
						head = static_cast<int>(entry.Frame - marker.Start);
					}
					tail = static_cast<int>(marker.End - entry.Frame);
				}
				if (head > 0 && static_cast<unsigned>(head + tail + 1) < interval) {
					++count;
					break;
				}
			}
			if (count > 0 && !MakeSlot(handle, handle->ChunkSlots[i], count, type.Value8)) {
				return -8;
			}
		}
	}
	return -1;
}

// gamemd 0x7C1730 VQA::ReadStreamInfo(VQAHandle *, int) (?)
int VQA::ReadStreamInfo(VQAHandle * handle, int)
{
	ChunkHeader header;
	if (ReadHeader(handle, header) != 0) {
		return -2;
	}
	if (header.Id != MSCH) {
		return -4;
	}
	unsigned char region[8];
	std::memcpy(region, &handle->StreamTypeCount, 4);
	std::memcpy(region + 4, handle->MshcRest, 4);
	if (ReadRegion(handle, region, sizeof(region), Even(header.Size)) != 0) { // +0x73C
		return -4;
	}
	std::memcpy(&handle->StreamTypeCount, region, 4);
	std::memcpy(handle->MshcRest, region + 4, 4);
	unsigned const types = handle->StreamTypeCount;
	if (types > 0) {
		int const bytes = static_cast<int>(types * 16);
		handle->StreamTypes = static_cast<VQAChunkType *>(Allocate(handle, bytes, bytes)); // +0x744
		if (handle->StreamTypes == nullptr) {
			return -8;
		}
		if (ReadHeader(handle, header) != 0) {
			return -2;
		}
		if (header.Id != MSCT) {
			return -4;
		}
		if (ReadInto(handle, handle->StreamTypes, static_cast<unsigned>(bytes), Even(header.Size)) != 0) {
			return -4;
		}
		handle->StreamSlots = static_cast<VQAChunkSlot *>(Allocate(handle, static_cast<int>(sizeof(VQAChunkSlot) * types), static_cast<int>(types) * SlotSize)); // +0x748
		if (handle->StreamSlots == nullptr) {
			return -8;
		}
		for (unsigned i = 0; i < types; ++i) {
			new (&handle->StreamSlots[i]) VQAChunkSlot{};
		}
		int const count = handle->Config.Unknown48; // a buffer per frame buffer
		for (unsigned i = 0; i < types; ++i) {
			if (count > 0 && !MakeSlot(handle, handle->StreamSlots[i], count, handle->StreamTypes[i].Value4)) {
				return -8;
			}
		}
	}
	return -1;
}

// gamemd 0x7C19F0 VQA::CodebookGroup(VQAHandle const *, int, int *, int *) (?)
int VQA::CodebookGroup(VQAHandle const * handle, int frame, int * first, int * last)
{
	int const count = handle->CodebookInfoCount; // +0x74C
	if constexpr (Fixes::Enabled) {
		// FIX VQACodebookGroupNoTable: without CINF entries the executable
		// goes on with group -1 and reads the entries before the table
		// (a null CodebookInfo: a fault) for `first` and `last`; this
		// answers -1 and leaves them.
		if (count == 0) {
			return -1;
		}
	}
	// No entries: -1, and `first` and `last` (when asked) read from the
	// entries -2 and -1, before the table.
	int group = count - 1;
	for (int i = 1; i < count; ++i) {
		if (frame >= static_cast<int>(CodebookInfoFrame(handle, i - 1)) && frame < static_cast<int>(CodebookInfoFrame(handle, i))) {
			group = i - 1;
			break;
		}
	}
	int const before = group == 0 ? 0 : group - 1;
	if (first != nullptr) {
		*first = static_cast<int>(CodebookInfoFrame(handle, before));
	}
	if (last != nullptr) {
		*last = static_cast<int>(CodebookInfoFrame(handle, group)) - 1;
	}
	return group;
}

// gamemd 0x7C1A70 VQA::ReadCodebookInfo(VQAHandle *, int) (?)
int VQA::ReadCodebookInfo(VQAHandle * handle, int)
{
	ChunkHeader header;
	if (ReadHeader(handle, header) != 0) {
		return -2;
	}
	if (header.Id != CINH) {
		return -4;
	}
	unsigned char region[8];
	std::memcpy(region, &handle->CodebookInfoCount, 2);
	std::memcpy(region + 2, &handle->CodebookInfoParts, 2);
	std::memcpy(region + 4, handle->CinhRest, 4);
	if (ReadRegion(handle, region, sizeof(region), Even(header.Size)) != 0) { // +0x74C
		return -4;
	}
	std::memcpy(&handle->CodebookInfoCount, region, 2);
	std::memcpy(&handle->CodebookInfoParts, region + 2, 2);
	std::memcpy(handle->CinhRest, region + 4, 4);
	if (handle->CodebookParts == 0 && handle->CodebookInfoCount != 0) { // +0xF5
		int const bytes = handle->CodebookInfoCount * 6;
		handle->CodebookInfo = static_cast<unsigned char *>(Allocate(handle, bytes, bytes)); // +0x754
		if (handle->CodebookInfo == nullptr) {
			return -8;
		}
		if (ReadHeader(handle, header) != 0) {
			return -2;
		}
		if (header.Id != CIND) {
			return -4;
		}
		if (ReadInto(handle, handle->CodebookInfo, static_cast<unsigned>(bytes), Even(header.Size)) != 0) {
			return -4;
		}
	}
	return -1;
}

// gamemd 0x7C1BE0 VQA::ReadGroupInfo(VQAHandle *, int) (?)
int VQA::ReadGroupInfo(VQAHandle * handle, int)
{
	ChunkHeader header;
	if (ReadHeader(handle, header) != 0) {
		return -2;
	}
	if (header.Id != PINH) {
		return -4;
	}
	unsigned char region[8];
	std::memcpy(region, &handle->GroupCount, 2);
	std::memcpy(region + 2, handle->PinhRest, 6);
	if (ReadRegion(handle, region, sizeof(region), Even(header.Size)) != 0) { // +0x758
		return -4;
	}
	std::memcpy(&handle->GroupCount, region, 2);
	std::memcpy(handle->PinhRest, region + 2, 6);
	if (handle->GroupCount != 0) {
		int const bytes = handle->GroupCount * 2;
		handle->GroupStarts = static_cast<unsigned short *>(Allocate(handle, bytes, bytes)); // +0x760
		if (handle->GroupStarts == nullptr) {
			return -8;
		}
		if (ReadHeader(handle, header) != 0) {
			return -2;
		}
		if (header.Id != PIND) {
			return -4;
		}
		if (ReadInto(handle, handle->GroupStarts, static_cast<unsigned>(bytes), Even(header.Size)) != 0) {
			return -4;
		}
	}
	return -1;
}
