// The VQA library's frame loading: the frame chunks read into the frame
// and codebook rings, the marker cache, and the seeks (movie/vqalibrary.h),
// wave 16b, middle range.

#include "movie/lcw.h"
#include "movie/vqainternal.h"
#include "movie/vqalibrary.h"

#include <cstring>

using namespace VQAInternal;

namespace {

unsigned const VQFR = Id('V', 'Q', 'F', 'R');
unsigned const VQFK = Id('V', 'Q', 'F', 'K');
unsigned const VQFL = Id('V', 'Q', 'F', 'L');
unsigned const CBF0 = Id('C', 'B', 'F', '0');
unsigned const CBFZ = Id('C', 'B', 'F', 'Z');
unsigned const CBP0 = Id('C', 'B', 'P', '0');
unsigned const CBPZ = Id('C', 'B', 'P', 'Z');
unsigned const CPL0 = Id('C', 'P', 'L', '0');
unsigned const CPLZ = Id('C', 'P', 'L', 'Z');
unsigned const VPT0 = Id('V', 'P', 'T', '0');
unsigned const VPTD = Id('V', 'P', 'T', 'D');
unsigned const VPTK = Id('V', 'P', 'T', 'K');
unsigned const VPTR = Id('V', 'P', 'T', 'R');
unsigned const VPTZ = Id('V', 'P', 'T', 'Z');
unsigned const VPDZ = Id('V', 'P', 'D', 'Z');
unsigned const VPKZ = Id('V', 'P', 'K', 'Z');
unsigned const VPRZ = Id('V', 'P', 'R', 'Z');
unsigned const SND0 = Id('S', 'N', 'D', '0');
unsigned const SND1 = Id('S', 'N', 'D', '1');
unsigned const SND2 = Id('S', 'N', 'D', '2');
unsigned const SNA0 = Id('S', 'N', 'A', '0');
unsigned const SNA1 = Id('S', 'N', 'A', '1');
unsigned const SNA2 = Id('S', 'N', 'A', '2');
unsigned const SN2J = Id('S', 'N', '2', 'J');

// 0xB78198: the size of the chunk VQA::ReadFrame read last. A global of
// the executable's, kept across calls: a frame resumed after a sound wait
// (Flags 1) does not read its chunk header again.
unsigned ChunkSize = 0;

// The chunk header into ChunkId and ChunkSizeBE (+0x198); the size comes
// back swapped. 0 when the read worked.
int ReadChunkHeader(VQAHandle * handle, unsigned & size)
{
	unsigned char bytes[8];
	int const result = Read(handle, bytes, 8);
	if (result == 0) {
		std::memcpy(&handle->ChunkId, bytes, 4);
		std::memcpy(&handle->ChunkSizeBE, bytes + 4, 4);
		size = Swap(handle->ChunkSizeBE);
	}
	return result;
}

// CBF0: a whole codebook, as it is, into the next codebook buffer.
int ReadCodebook(VQAHandle * handle, unsigned size)
{
	VQACodebookNode * const codebook = handle->CodebookLoad; // +0x164
	if (ReadInto(handle, codebook->Data, static_cast<unsigned>(handle->CodebookSize) + 4, Even(size)) != 0) {
		return -4;
	}
	handle->CodebookPartsRead = 0; // +0x174
	codebook->Offset = 0;
	codebook->Size = static_cast<int>(size);
	codebook->Flags = 8;
	handle->CodebookCurrent = codebook; // +0x168
	handle->CodebookLoad = codebook->Next;
	return -1;
}

// CPL0: the palette, as it is, into the frame buffer read into; the
// handle's palette too for a movie of one frame group.
int ReadPalette(VQAHandle * handle, unsigned size)
{
	VQAFrameNode * const node = handle->FrameLoad; // +0x170
	if (ReadInto(handle, node->Palette, static_cast<unsigned>(handle->PaletteRoom) + 4, Even(size)) != 0) {
		return -4;
	}
	node->PaletteOffset = 0;
	node->Flags &= ~8u;
	node->PaletteSize = static_cast<int>(size);
	if (handle->GroupCount == 1) { // +0x758
		TakePalette(handle, node->Palette, node->PaletteSize);
	}
	return -1;
}

// VPT0, VPTD, VPTK, VPTR: the block pointers, as they are.
int ReadPointers(VQAHandle * handle, unsigned size)
{
	VQAFrameNode * const node = handle->FrameLoad;
	if (ReadInto(handle, node->Data, static_cast<unsigned>(handle->PointerSize) + 4, Even(size)) != 0) {
		return -4;
	}
	node->Flags &= ~0x10u;
	node->PointerOffset = 0;
	return -1;
}

// VPTZ, VPDZ, VPKZ, VPRZ: the block pointers compressed, read to the end
// of the pointer room (an end mark after them before version 3).
int ReadPointersCompressed(VQAHandle * handle, unsigned size)
{
	VQAFrameNode * const node = handle->FrameLoad;
	unsigned const even = Even(size);
	if constexpr (Fixes::Enabled) {
		// FIX VqaPointersPastRoom: compressed pointers bigger than the
		// room are read before the buffer in the executable; this fails
		// as a read.
		if (even > static_cast<unsigned>(handle->PointerSize)) {
			return -4;
		}
	}
	int const offset = handle->PointerSize - static_cast<int>(even); // +0x76C
	unsigned char * const data = node->Data + offset;
	if (Read(handle, data, even) != 0) {
		return -4;
	}
	node->Flags |= 0x10;
	node->PointerOffset = offset;
	if (handle->HeaderVersion < 3) { // +0xE8
		data[size + 1] = 0x80;
	}
	return -1;
}

// A custom chunk (MFCT or MSCT type `index`) into its type's next buffer.
// -1, -4 a failed read; false in `known` when the type keeps no buffers.
int ReadCustom(VQAHandle * handle, VQAChunkSlot * slots, VQAChunkType const * types, unsigned index, bool frameTypes, unsigned size)
{
	VQAChunkSlot & slot = slots[index];
	if constexpr (Fixes::Enabled) {
		// FIX VqaCustomNoBuffers: a type without buffers (an MFCT
		// interval of 0) is read through a null list in the executable;
		// this skips its chunks.
		if (slot.Buffers == nullptr || slot.Count <= 0) {
			return Skip(handle, Even(size)) != 0 ? -6 : -1;
		}
	}
	VQAChunkBuffer & buffer = slot.Buffers[slot.Next];
	buffer.Size = static_cast<int>(size);
	buffer.Frame = handle->LoadFrame; // +0x180
	int const next = slot.Next + 1;
	slot.Next = static_cast<unsigned>(next) >= static_cast<unsigned>(slot.Count) ? 0 : next;
	unsigned const stride = frameTypes ? types[index].Value8 : types[index].Value4;
	if (ReadInto(handle, buffer.Data, Even(stride), Even(size)) != 0) {
		return -4;
	}
	handle->FrameLoad->Flags |= 0x400;
	return -1;
}

// The CINF size of the codebook loaded with the frame read next: the
// entry after the frame (0 past the last).
int ExpectedCodebook(VQAHandle const * handle)
{
	int const count = handle->CodebookInfoCount; // +0x74C
	for (int i = 0; i < count; ++i) {
		if (static_cast<int>(CodebookInfoFrame(handle, i)) > handle->LoadFrame) {
			return CodebookInfoSize(handle, i);
		}
	}
	return 0;
}

} // namespace

// gamemd 0x7BF470 VQA::LoadFrame(VQAHandle *, int) (?)
int VQA::LoadFrame(VQAHandle * handle, int flags)
{
	int const frame = handle->LoadFrame; // +0x180
	bool cached = false;
	VQAStreamHandler saved = nullptr;
	if ((handle->Config.OptionFlags & 0x20) != 0 && (handle->AllocFlags & 4) != 0 && handle->Marker >= 0) { // +0x84, +0x154, +0x120
		int const place = frame < handle->Frames ? Place(handle, frame) : 0;
		if (frame == handle->RangeStart && handle->Marker != handle->Unknown710) {
			// A new marker: the cache starts over at its first frame and
			// covers as many of its frames as fit.
			if (frame != handle->Unknown708) {
				handle->CacheStart = place; // +0x6FC
				handle->CacheFill = 0;      // +0x700
				handle->CacheRead = 0;      // +0x704
			}
			handle->Unknown710 = handle->Marker;
			handle->Unknown708 = handle->RangeStart;
			handle->Unknown70C = -1;
			int total = 0;
			for (int f = handle->RangeStart; f <= handle->RangeEnd; ++f) {
				if (f < handle->Frames - 1) {
					total += Place(handle, f + 1) - Place(handle, f);
				} else {
					int fileSize = 0;
					if (Stream(handle, 9, &fileSize, 0) != 0) {
						handle->Unknown70C = f - 1;
						break;
					}
					total += fileSize - Place(handle, handle->RangeEnd);
				}
				if (total >= handle->CacheSize) { // +0x6F8
					handle->Unknown70C = f - 1;
					break;
				}
			}
			if (total < handle->CacheSize && handle->Unknown70C == -1) {
				handle->Unknown70C = handle->RangeEnd;
			}
		}
		if (frame >= handle->Unknown708 && frame <= handle->Unknown70C) {
			if (place == handle->CacheStart + handle->CacheFill) {
				// The frame is the next to cache: read it in.
				int bytes = 0;
				bool known = true;
				if (frame < handle->Frames - 1) {
					bytes = Place(handle, frame + 1) - place;
				} else {
					int fileSize = 0;
					if (Stream(handle, 9, &fileSize, 0) != 0) {
						known = false;
					} else {
						bytes = fileSize - place;
					}
				}
				bool fits = true;
				if constexpr (Fixes::Enabled) {
					// FIX VqaCacheFillPastEnd: the executable writes a fill
					// past the cache's end; this makes none (the frame
					// comes from the file).
					fits = handle->CacheRead >= 0 && handle->CacheRead + bytes <= handle->CacheSize;
				}
				if (known && bytes > 0 && fits) {
					if (handle->Config.StreamHandler != &CacheStream) {
						SeekTo(handle, place);
					}
					if (Read(handle, handle->Cache + handle->CacheRead, static_cast<unsigned>(bytes)) != 0) {
						return -4;
					}
					handle->CacheFill += bytes;
				}
			}
			bool after = true;
			if constexpr (Fixes::Enabled) {
				// FIX VqaCacheBeforeStart: a frame placed before the cache
				// (offsets out of order) reads before it in the
				// executable; this reads it from the file.
				after = place >= handle->CacheStart;
			}
			if (after && place < handle->CacheStart + handle->CacheFill) {
				handle->CacheRead = place - handle->CacheStart;
				cached = true;
				saved = handle->Config.StreamHandler;
				handle->Config.StreamHandler = &CacheStream; // 0x7BF3A0
			}
		}
	}
	if ((frame == 0 || StartsMarker(handle, frame)) && (flags & 0x20) == 0) {
		handle->CodebookCurrent = handle->CodebookLoad; // a codebook starts with the frame
	}
	int const result = ReadFrame(handle, flags); // 0x7BF740
	if (cached) {
		handle->Config.StreamHandler = saved;
	}
	return result;
}

// gamemd 0x7BF740 VQA::ReadFrame(VQAHandle *, int) (?)
int VQA::ReadFrame(VQAHandle * handle, int flags)
{
	VQAConfig const & config = handle->Config;
	VQAFrameNode * const node = handle->FrameLoad; // +0x170
	if ((config.OptionFlags & 0x20) != 0 && (handle->LoopCount > 0 || handle->LoopCount == -1) && handle->LoadFrame > handle->RangeEnd) {
		// The range is done and loops (or the queued range follows): the
		// file goes back to its start.
		int const savedEnd = handle->RangeEnd;   // +0x12C
		int const queued = handle->QueuedEnd;    // +0x130
		int const savedStop = handle->StopFrame; // +0x11C
		if (queued != -1) {
			handle->RangeEnd = queued;
			handle->QueuedEnd = -1;
			handle->StopFrame = queued;
		}
		int result = -1;
		if (handle->LoadFrame != handle->RangeStart) {
			int const start = handle->RangeStart;
			handle->LoadFrame = start;
			bool same = false;
			if ((handle->FrameLoad->Flags & 1) != 0) {
				result = -9;
			} else if (start >= handle->StopFrame || handle->FrameOffsets == nullptr
				|| ((config.OptionFlags & 1) != 0 && (handle->HeaderFlags & 8) == 0)) {
				result = -6; // sound that cannot seek
			} else {
				if (handle->HeaderColorMode == 0 && start != 0 && !StartsMarker(handle, start)) {
					result = SeekGroup(handle, start, 1); // 0x7C0530
				}
				if (result == -1) {
					result = SeekPrepare(handle, start, handle->CodebookParts, false, false, &same); // 0x7C0740
				}
				handle->LoadFrame = start;
				if (result == -1) {
					result = LoadFrame(handle, same ? 0x30 : 0x20);
				}
			}
			if (result != -1 && result != -11) {
				handle->RangeEnd = savedEnd;
				handle->QueuedEnd = queued;
				handle->StopFrame = savedStop;
				handle->LoadFrame = savedEnd + 1;
				return result;
			}
		}
		handle->Flags |= 0x80; // +0x150: a range looped
		if (queued == -1) {
			node->Flags |= 0x100; // a marker starts
			if (handle->LoopCount != -1) {
				--handle->LoopCount;
			}
			return result;
		}
		node->Flags |= 0x200; // a marker ends
		handle->Unknown140 = savedEnd;
		handle->LoopCount = handle->QueuedCount; // +0x134
		handle->QueuedCount = -1;
		handle->Flags |= 0x100;
		return result;
	}
	if (handle->LoadFrame > handle->StopFrame) {
		// The end: the last sound goes into the ring.
		if ((flags & 2) == 0 && (config.OptionFlags & 1) != 0 && (config.OptionFlags & 0x40) == 0) {
			if (CopyAudio(handle) == -11) { // 0x7BD2D0
				handle->Flags |= 1;
				return -11;
			}
			handle->Flags &= ~1u;
			handle->Unknown7BC |= 0x100;
		}
		return -2;
	}
	if ((node->Flags & 1) != 0 && (node->Flags & 0x800) == 0) {
		++handle->FrameWaits; // +0x188
		return -9;
	}
	if ((handle->Flags & 1) == 0) {
		handle->FrameBytes = 0; // +0x190
		node->Codebook = handle->CodebookCurrent;
	}
	bool keptCodebook = false; // a VQFL chunk brought the codebook
	for (;;) {
		if ((handle->Flags & 1) == 0) { // not resumed after a sound wait
			unsigned size = 0;
			if (ReadChunkHeader(handle, size) != 0) {
				return -2;
			}
			ChunkSize = size;
			handle->FrameBytes += static_cast<int>(size);
		}
		unsigned const id = handle->ChunkId; // +0x198
		unsigned const size = ChunkSize;
		bool skip = false;
		bool done = false;
		int result = -1;
		if (id == VQFK || id == VQFR) {
			if ((flags & 0x1D) == 0x1D) {
				skip = true;
				done = true;
			} else {
				if (ReadFrameChunks(handle, static_cast<int>(size), flags) != -1) { // 0x7C0C80
					return -4;
				}
				if (id == VQFK) {
					node->Flags |= 2; // a key frame
				}
				done = true;
			}
		} else if (id == VQFL) {
			if ((flags & 0x20) != 0) {
				skip = true;
			} else {
				if (ReadFrameChunks(handle, static_cast<int>(size), flags) != -1) {
					return -4;
				}
				keptCodebook = true;
				done = (handle->HeaderFlags & 0x10) != 0 && (flags & 4) != 0;
			}
		} else if (id == CBF0 || id == CBFZ) {
			if ((flags & 0x10) != 0) {
				skip = true;
			} else {
				result = id == CBF0 ? ReadCodebook(handle, size) : ReadCodebookCompressed(handle, static_cast<int>(size)); // 0x7C1D90
			}
		} else if (id == CBP0 || id == CBPZ) {
			if ((flags & 8) != 0) {
				skip = true;
			} else {
				result = id == CBP0 ? ReadCodebookPart(handle, static_cast<int>(size)) : ReadCodebookPartCompressed(handle, static_cast<int>(size)); // 0x7C1E10, 0x7C1F30
			}
		} else if (id == CPL0 || id == CPLZ) {
			if ((flags & 1) != 0) {
				skip = true;
			} else {
				result = id == CPL0 ? ReadPalette(handle, size) : ReadPaletteCompressed(handle, static_cast<int>(size)); // 0x7C20B0
				if (result == -1) {
					node->Flags |= 4;
				}
			}
		} else if (id == SND0 || id == SND1 || id == SND2 || id == SNA0 || id == SNA1 || id == SNA2) {
			// SNDx for the first sound track, SNAx for the second.
			bool const second = id == SNA0 || id == SNA1 || id == SNA2;
			bool const secondChosen = (config.OptionFlags & 0x40) != 0;
			if ((flags & 2) != 0 || (config.OptionFlags & 1) == 0 || second != secondChosen) {
				skip = true;
			} else {
				if (CopyAudio(handle) == -11) {
					handle->Flags |= 1;
					return -11;
				}
				handle->Flags &= ~1u;
				if (id == SND0 || id == SNA0) {
					result = ReadSound(handle, static_cast<int>(size)); // 0x7C2180
				} else if (id == SND1 || id == SNA1) {
					result = ReadSoundWW(handle, static_cast<int>(size)); // 0x7C2250
				} else {
					result = ReadSoundIMA(handle, static_cast<int>(size)); // 0x7C2410
				}
			}
		} else if (id == SN2J) {
			// The IMA decoder's state for a movie started in the middle.
			if ((flags & 2) != 0 || (config.OptionFlags & 1) == 0 || (config.OptionFlags & 0x40) != 0) {
				skip = true;
			} else {
				unsigned const even = Even(size);
				if ((config.OptionFlags & 1) == 0 || handle->AudioBuffer == nullptr) {
					if (Skip(handle, even) != 0) {
						return -4;
					}
				} else {
					if (even > 12) {
						return -4;
					}
					// Modelling: a short chunk leaves stack bytes in the
					// state in the executable (whatever lay there); zeroes
					// here.
					unsigned char state[12] = {};
					if (Read(handle, state, even) != 0) {
						return -4;
					}
					// Per channel the index word, then the sample dword; the
					// state keeps the sample first.
					std::memcpy(handle->AdpcmState, state + 2, 4);     // +0x7D0
					std::memcpy(handle->AdpcmState + 4, state, 2);     // +0x7D4
					if (handle->AudioChannels == 2) {                  // +0x3E
						std::memcpy(handle->AdpcmState + 6, state + 8, 4); // +0x7D6
						std::memcpy(handle->AdpcmState + 10, state + 6, 2); // +0x7DA
					}
				}
			}
		} else if (id == VPT0 || id == VPTD || id == VPTK || id == VPTR) {
			if ((flags & 4) != 0) {
				skip = true;
			} else {
				if (ReadPointers(handle, size) != -1) {
					return -4;
				}
				if (id == VPTK) {
					node->Flags |= 2;
				} else if (id == VPTR) {
					node->Flags |= 0x20; // drawn by the second drawer
				}
			}
			done = true;
		} else if (id == VPTZ || id == VPDZ || id == VPKZ || id == VPRZ) {
			if ((flags & 4) != 0) {
				skip = true;
			} else {
				if (ReadPointersCompressed(handle, size) != -1) {
					return -4;
				}
				if (id == VPKZ) {
					node->Flags |= 2;
				} else if (id == VPRZ) {
					node->Flags |= 0x20;
				}
			}
			done = true;
		} else {
			// A custom chunk of the MFCT or MSCT tables, else skipped.
			skip = true;
			for (unsigned i = 0; i < handle->ChunkTypeCount; ++i) { // +0x724
				if (handle->ChunkTypes[i].Id == id) {
					result = ReadCustom(handle, handle->ChunkSlots, handle->ChunkTypes, i, true, size);
					skip = false;
					break;
				}
			}
			if (skip) {
				for (unsigned i = 0; i < handle->StreamTypeCount; ++i) { // +0x73C
					if (handle->StreamTypes[i].Id == id) {
						result = ReadCustom(handle, handle->StreamSlots, handle->StreamTypes, i, false, size);
						skip = false;
						break;
					}
				}
			}
			if (result == -6) {
				return -6;
			}
		}
		if (result != -1) {
			return -4;
		}
		if (skip) {
			if (Skip(handle, Even(size)) != 0) {
				return -6;
			}
		}
		if (done) {
			break;
		}
	}
	int const frame = handle->LoadFrame;
	if (frame > 0 && handle->FrameBytes > handle->LargestFrame) { // +0x194
		handle->LargestFrame = handle->FrameBytes;
	}
	if ((frame == 0 || StartsMarker(handle, frame)) && (flags & 0x20) == 0 && !keptCodebook) {
		// The codebook read with this frame is the one it draws with.
		VQACodebookNode * const codebook = handle->CodebookLoad->Prev;
		handle->CodebookCurrent = codebook;
		node->Codebook = codebook;
	}
	if ((flags & 4) == 0) {
		node->Frame = frame;
		handle->LastLoaded = frame; // +0x184
		handle->CodebookDrawn = node->Codebook; // +0x16C
		node->Flags |= 1; // loaded
		handle->FrameLoad = node->Next;
	}
	++handle->LoadFrame;
	return -1;
}

// gamemd 0x7C0490 VQA::Preload(VQAHandle *) (?)
int VQA::Preload(VQAHandle * handle)
{
	for (int i = 0; i < handle->Config.Unknown48; ++i) { // +0x88
		int const result = LoadFrame(handle, 0x20);
		if (result == -1) {
			++handle->Unknown14;
		} else if (result != -9 && result != -11) {
			return result;
		}
	}
	return -1;
}

// gamemd 0x7C0530 VQA::SeekGroup(VQAHandle *, int, int) (?)
int VQA::SeekGroup(VQAHandle * handle, int frame, int full)
{
	VQAFrameNode * const node = handle->FrameLoad; // +0x170
	if (frame > handle->StopFrame || handle->FrameOffsets == nullptr) {
		return -6;
	}
	int target = -1;
	if (handle->GroupStarts != nullptr) { // +0x760: the PINF groups
		FrameGroup(handle, frame, &target, nullptr); // 0x7C06B0
		if (full == 0) {
			int current = -1;
			FrameGroup(handle, handle->LastLoaded, &current, nullptr);
			if (target == current) {
				return -1;
			}
		}
	} else {
		// The key frame at or before.
		for (int f = frame; f >= 0; --f) {
			if ((handle->FrameOffsets[f] & 0x40000000u) != 0) {
				target = f;
				break;
			}
		}
		if (full == 0) {
			int current = -1;
			for (int f = handle->LastLoaded; f >= 0; --f) {
				if ((handle->FrameOffsets[f] & 0x40000000u) != 0) {
					current = f;
					break;
				}
			}
			if (target == current) {
				return -1;
			}
		}
	}
	if (target < 0) {
		return -1;
	}
	if (SeekTo(handle, Place(handle, target)) != 0) {
		return -6;
	}
	if (full != 0) {
		handle->CodebookPartsRead = 0;
		handle->CodebookBytesRead = 0;
		handle->CodebookCurrent = handle->CodebookNodes; // +0x6EC
		handle->CodebookLoad = handle->CodebookNodes;
		handle->LoadFrame = 0;
		node->Flags = 0;
	}
	// The group's first frame read for its codebook only (no sound,
	// pointers or codebook parts; not kept).
	return LoadFrame(handle, 0x1E);
}

// gamemd 0x7C0740 VQA::SeekPrepare(VQAHandle *, int, int, bool, bool, bool *) (?)
int VQA::SeekPrepare(VQAHandle * handle, int frame, int parts, bool audio, bool full, bool * sameCodebook)
{
	if (handle->FrameOffsets == nullptr) {
		return -6;
	}
	VQAConfig const & config = handle->Config;
	int group = 0;
	int first = 0;
	int last = 0;
	int start = frame; // the first frame read
	bool same = false;
	if (config.Unknown4C <= 1) { // +0x8C: a single codebook buffer
		same = true;
		first = frame;
		last = frame;
	} else {
		int current;
		if (parts > 0) {
			group = frame / parts;
			first = group * parts;
			if (first >= parts) {
				first -= parts;
			}
			last = group == 0 ? -1 : first + parts - 1;
			current = handle->LastLoaded / parts;
		} else {
			group = CodebookGroup(handle, frame, &first, &last); // 0x7C19F0
			current = CodebookGroup(handle, handle->LastLoaded, nullptr, nullptr);
		}
		start = first;
		if (full) {
			handle->CodebookCurrent = handle->CodebookNodes; // +0x6EC
			handle->CodebookLoad = handle->CodebookNodes;
		} else if (current == group) {
			// The codebook in use stays: only the frames after the
			// group's last are read.
			same = true;
			start = last + 1;
			handle->CodebookCurrent = handle->CodebookDrawn;
			handle->CodebookLoad = handle->CodebookCurrent->Next;
		} else if (handle->CodebookPartsRead == 0) {
			// A codebook no loaded frame draws with is read into again.
			VQAFrameNode * walk = handle->DrawNode; // +0x1A0
			bool used = false;
			do {
				if (handle->CodebookCurrent == walk->Codebook && (walk->Flags & 1) != 0) {
					used = true;
					break;
				}
				walk = walk->Next;
			} while (walk != handle->DrawNode);
			if (!used) {
				handle->CodebookLoad = handle->CodebookCurrent;
			}
		}
		handle->CodebookPartsRead = 0;
		handle->CodebookBytesRead = 0;
	}
	*sameCodebook = same;
	int soundStart = frame;
	int preload = 0;
	if ((config.OptionFlags & 1) != 0 && handle->AudioBuffer != nullptr) {
		int const second = (handle->AudioBits >> 3) * handle->AudioChannels * handle->AudioRate;
		int rate = config.Unknown30; // +0x70
		if constexpr (Fixes::Enabled) {
			// FIX VqaPreloadNoRate: a frame rate of 0, or less than a byte
			// of sound a frame, divides by zero in the executable; this
			// counts it as 1.
			if (rate == 0) {
				rate = 1;
			}
		}
		int perFrame = second / rate;
		if constexpr (Fixes::Enabled) {
			if (perFrame == 0) {
				perFrame = 1;
			}
		}
		preload = static_cast<int>(handle->AudioPreload); // +0x10E
		if ((handle->HeaderFlags & 8) == 0 && preload == 0) {
			preload = second / 2;
		}
		if (audio && preload > 0) {
			// Reading starts as many frames back as the sound stored ahead
			// covers.
			int frames = preload / perFrame;
			int const whole = frames * perFrame;
			if (preload > whole) {
				++frames;
			}
			soundStart = frame - frames;
			if (soundStart < 0) {
				soundStart = 0;
				handle->AudioChunkRead = static_cast<unsigned>(perFrame * frame); // +0x7AC
			} else {
				handle->AudioChunkRead = static_cast<unsigned>(whole - preload + perFrame);
			}
			if (soundStart < start) {
				start = soundStart;
			}
		} else {
			soundStart = frame;
			handle->AudioChunkRead = 0;
		}
		if (full) {
			std::memset(handle->AudioSlotFull, 0, handle->AudioSlots);
			std::memset(handle->AudioBuffer, 0, static_cast<unsigned>(config.Unknown58));
			handle->AudioChunkSize = 0;
			if (soundStart == 0) {
				handle->AudioWrite = 0;
			} else {
				handle->AudioWrite = static_cast<unsigned>(preload);
				unsigned const slot = static_cast<unsigned>(config.Unknown5C);
				unsigned const count = slot != 0 ? static_cast<unsigned>(preload) / slot : 0;
				for (unsigned i = 0; i < count && i < handle->AudioSlots; ++i) {
					handle->AudioSlotFull[i] = 1;
				}
			}
		}
	} else {
		audio = false;
		soundStart = frame;
		handle->AudioChunkRead = 0;
	}
	if (frame == 0 || StartsMarker(handle, frame)) {
		// A codebook starts here: only this frame's chunks are needed.
		if (full) {
			handle->FrameLoad->Flags = 0;
		}
		int loadFlags = 0;
		if (same) {
			loadFlags = 0x10;
		} else {
			handle->CodebookCurrent = handle->CodebookLoad;
		}
		int result = -1;
		bool cacheShort = false;
		if ((handle->AllocFlags & 4) != 0 && frame == handle->Unknown708 && handle->CacheFill != 0) {
			// The marker cache holds the frame: read from its start.
			if (handle->CacheStart + handle->CacheFill <= Place(handle, handle->RangeEnd)) {
				cacheShort = true;
			}
			handle->CacheRead = 0;
		} else if (SeekTo(handle, Place(handle, frame)) != 0) {
			result = -6;
		}
		if (result == -1) {
			if (frame > 0 && ((loadFlags & 0x10) == 0 || (handle->HeaderFlags & 0x10) == 0)) {
				result = LoadFrame(handle, loadFlags | 6);
			}
			if (result == -1 && cacheShort) {
				// The file goes on where the cache ends.
				if (Stream(handle, 8, nullptr, handle->CacheStart + handle->CacheFill) != 0) {
					result = -6;
				}
			}
		}
		if (full && (result == -9 || result == -11)) {
			return -1;
		}
		return result;
	}
	if (SeekTo(handle, Place(handle, start)) != 0) {
		return -6;
	}
	int result = -1;
	int current = start;
	handle->LoadFrame = start;
	int loadFlags = group != 0 ? 0x15 : 0x5; // no palette or pointers (nor whole codebooks past the first group)
	if (!audio) {
		loadFlags |= 2;
	}
	int const count = frame - start;
	for (int i = 0; i < count; ++i, ++current) {
		if (full) {
			handle->FrameLoad->Flags &= ~1u;
		}
		if (audio) {
			if (full && current == soundStart) {
				handle->AudioChunkSize = 0;
			}
			if (current >= soundStart) {
				loadFlags &= ~2;
			} else {
				loadFlags |= 2;
			}
		}
		if (same && current <= last) {
			loadFlags |= 8;
		} else {
			loadFlags &= ~8;
		}
		result = LoadFrame(handle, loadFlags);
		if (result != -1) {
			if (!full || (result != -9 && result != -11)) {
				return result;
			}
			result = -1;
		}
	}
	return result;
}

// gamemd 0x7C0C80 VQA::ReadFrameChunks(VQAHandle *, int, int) (?)
int VQA::ReadFrameChunks(VQAHandle * handle, int size, int flags)
{
	VQAFrameNode * const node = handle->FrameLoad; // +0x170
	unsigned const total = Even(static_cast<unsigned>(size));
	unsigned place = 0;
	while (place < total) {
		unsigned chunk = 0;
		if (ReadChunkHeader(handle, chunk) != 0) {
			return -2;
		}
		unsigned const id = handle->ChunkId;
		place += Even(chunk) + 8;
		bool skip = false;
		int result = -1;
		if (id == CBP0) {
			if ((flags & 8) != 0) {
				skip = true;
			} else {
				result = ReadCodebookPart(handle, static_cast<int>(chunk));
			}
		} else if (id == CBPZ) {
			if ((flags & 8) != 0) {
				skip = true;
			} else {
				result = ReadCodebookPartCompressed(handle, static_cast<int>(chunk));
			}
		} else if (id == CBF0) {
			if ((flags & 0x10) != 0) {
				skip = true;
			} else {
				result = ReadCodebook(handle, chunk);
			}
		} else if (id == CBFZ) {
			if ((flags & 0x10) != 0) {
				skip = true;
			} else {
				result = ReadCodebookCompressed(handle, static_cast<int>(chunk));
			}
		} else if (id == CPL0 || id == CPLZ) {
			if ((flags & 1) != 0) {
				skip = true;
			} else {
				result = id == CPL0 ? ReadPalette(handle, chunk) : ReadPaletteCompressed(handle, static_cast<int>(chunk));
				if (result == -1) {
					node->Flags |= 4;
				}
			}
		} else if (id == VPT0 || id == VPTD || id == VPTK || id == VPTR) {
			if ((flags & 4) != 0) {
				skip = true;
			} else {
				result = ReadPointers(handle, chunk);
				if (result == -1 && id == VPTK) {
					node->Flags |= 2;
				} else if (result == -1 && id == VPTR) {
					node->Flags |= 0x20;
				}
			}
		} else if (id == VPTZ || id == VPDZ || id == VPKZ || id == VPRZ) {
			if ((flags & 4) != 0) {
				skip = true;
			} else {
				result = ReadPointersCompressed(handle, chunk);
				if (result == -1 && id == VPKZ) {
					node->Flags |= 2;
				} else if (result == -1 && id == VPRZ) {
					node->Flags |= 0x20;
				}
			}
		} else {
			return -4; // no other chunk belongs in a frame
		}
		if (result != -1) {
			return -4;
		}
		if (skip && Skip(handle, Even(chunk)) != 0) {
			return -6;
		}
	}
	return -1;
}

// gamemd 0x7C1D90 VQA::ReadCodebookCompressed(VQAHandle *, int) (?)
int VQA::ReadCodebookCompressed(VQAHandle * handle, int size)
{
	VQACodebookNode * const codebook = handle->CodebookLoad; // +0x164
	unsigned const even = Even(static_cast<unsigned>(size));
	if constexpr (Fixes::Enabled) {
		// FIX VqaCodebookPastRoom: a compressed codebook bigger than the
		// buffer is read before it in the executable; this fails as a
		// read.
		if (even > static_cast<unsigned>(handle->CodebookSize)) {
			return -4;
		}
	}
	int const offset = handle->CodebookSize - static_cast<int>(even); // +0x768: read to the buffer's end
	unsigned char * const data = codebook->Data + offset;
	if (Read(handle, data, even) != 0) {
		return -4;
	}
	handle->CodebookPartsRead = 0;
	codebook->Flags = 0xA; // compressed, to be translated
	codebook->Offset = offset;
	handle->CodebookCurrent = codebook;
	handle->CodebookLoad = codebook->Next;
	if (handle->HeaderVersion < 3) {
		data[size + 1] = 0x80;
	}
	return -1;
}

// gamemd 0x7C1E10 VQA::ReadCodebookPart(VQAHandle *, int) (?)
int VQA::ReadCodebookPart(VQAHandle * handle, int size)
{
	VQACodebookNode * const codebook = handle->CodebookLoad;
	if (handle->CodebookParts == 0 && handle->CodebookBytesRead == 0) { // +0xF5, +0x178
		handle->CodebookExpected = ExpectedCodebook(handle); // +0x17C
	}
	unsigned const room = static_cast<unsigned>(handle->CodebookSize) + 4;
	unsigned const read = static_cast<unsigned>(handle->CodebookBytesRead);
	bool past = false;
	if constexpr (Fixes::Enabled) {
		// FIX VqaCodebookPartsPastEnd: parts past the buffer's end are
		// read there in the executable; this fails as a read.
		past = read > room;
	}
	if (past || ReadInto(handle, codebook->Data + read, room - read, Even(static_cast<unsigned>(size))) != 0) {
		return -4;
	}
	handle->CodebookBytesRead += size;
	++handle->CodebookPartsRead;
	if (handle->CodebookParts != 0) {
		if (handle->CodebookPartsRead != handle->CodebookParts) {
			return -1;
		}
	} else if (handle->CodebookBytesRead != handle->CodebookExpected) {
		return handle->CodebookBytesRead < handle->CodebookExpected ? -1 : -4;
	}
	// The codebook is whole.
	codebook->Size = handle->CodebookBytesRead;
	handle->CodebookPartsRead = 0;
	handle->CodebookBytesRead = 0;
	codebook->Offset = 0;
	codebook->Flags = 8;
	handle->CodebookCurrent = codebook;
	handle->CodebookLoad = codebook->Next;
	return -1;
}

// gamemd 0x7C1F30 VQA::ReadCodebookPartCompressed(VQAHandle *, int) (?)
int VQA::ReadCodebookPartCompressed(VQAHandle * handle, int size)
{
	VQACodebookNode * const codebook = handle->CodebookLoad;
	int const parts = handle->CodebookParts; // +0xF5
	unsigned const even = Even(static_cast<unsigned>(size));
	if (handle->CodebookBytesRead == 0) {
		if (parts != 0) {
			// Every part taken as big as this one.
			handle->CodebookExpected = parts * static_cast<int>(even) + static_cast<int>(Even(static_cast<unsigned>(parts)));
		} else {
			handle->CodebookExpected = ExpectedCodebook(handle);
		}
		if ((handle->AllocFlags & 1) == 0) { // +0x154: no shared codebook, unpacked in place
			codebook->Offset = handle->CodebookSize - handle->CodebookExpected;
		} else {
			codebook->Offset = 0;
		}
	}
	unsigned const room = static_cast<unsigned>(handle->CodebookSize) + 4;
	long long const at = static_cast<long long>(codebook->Offset) + handle->CodebookBytesRead;
	bool outside = false;
	if constexpr (Fixes::Enabled) {
		// FIX VqaCodebookPartsPastEnd, as above, for parts outside the
		// buffer.
		outside = at < 0 || at > room;
	}
	if (outside || ReadInto(handle, codebook->Data + at, room - static_cast<unsigned>(at), even) != 0) {
		return -4;
	}
	handle->CodebookBytesRead += size;
	++handle->CodebookPartsRead;
	if (parts != 0) {
		if (handle->CodebookPartsRead != parts) {
			return -1;
		}
	} else if (handle->CodebookBytesRead != handle->CodebookExpected) {
		return handle->CodebookBytesRead < handle->CodebookExpected ? -1 : -4;
	}
	handle->CodebookPartsRead = 0;
	handle->CodebookBytesRead = 0;
	codebook->Flags = 0xA;
	handle->CodebookCurrent = codebook;
	handle->CodebookLoad = codebook->Next;
	if (handle->HeaderVersion < 3) {
		long long const mark = static_cast<long long>(handle->CodebookExpected) + codebook->Offset + 1;
		bool inside = true;
		if constexpr (Fixes::Enabled) {
			// FIX VqaCodebookMarkOutside: the executable writes the end
			// mark wherever the sizes put it; this writes it only inside
			// the buffer.
			inside = mark >= 0 && mark < room;
		}
		if (inside) {
			codebook->Data[mark] = 0x80;
		}
	}
	return -1;
}

// gamemd 0x7C20B0 VQA::ReadPaletteCompressed(VQAHandle *, int) (?)
int VQA::ReadPaletteCompressed(VQAHandle * handle, int size)
{
	VQAFrameNode * const node = handle->FrameLoad; // +0x170
	unsigned const even = Even(static_cast<unsigned>(size));
	if constexpr (Fixes::Enabled) {
		// FIX VqaPalettePastRoom: a compressed palette bigger than the
		// room is read before it in the executable; this fails as a read.
		if (even > static_cast<unsigned>(handle->PaletteRoom)) {
			return -4;
		}
	}
	int const offset = handle->PaletteRoom - static_cast<int>(even); // +0x770: read to the room's end
	unsigned char * const data = node->Palette + offset;
	if (Read(handle, data, even) != 0) {
		return -4;
	}
	node->Flags |= 8;
	node->PaletteOffset = offset;
	node->PaletteSize = size;
	if (handle->HeaderVersion < 3) {
		data[size + 1] = 0x80;
	}
	if (handle->GroupCount == 1) { // +0x758: unpacked now for the handle
		int const unpacked = LCW_Uncompress(node->Palette + node->PaletteOffset, node->Palette, handle->PaletteRoom); // 0x7C81DB
		node->Flags &= ~8u;
		node->PaletteSize = unpacked;
		TakePalette(handle, node->Palette, unpacked);
	}
	return -1;
}
