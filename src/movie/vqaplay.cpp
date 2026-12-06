// The VQA library's play: the clock, the frame steppers and presenters,
// drawing, seeking (movie/vqalibrary.h), wave 16b, middle range.

#include "movie/lcw.h"
#include "movie/vqainternal.h"
#include "movie/vqalibrary.h"
#include "runtime/fixes.h"

#include <cstdint>
#include <cstring>

using namespace VQAInternal;

namespace {

// The marker and custom chunk events of a frame shown (or skipped): its
// flags 0x100 / 0x200 (a marker's first / last frame, commands 4 and 5)
// and 0x400 (custom chunks), each cleared once handed over.
void FrameEvents(VQAHandle * handle, VQAFrameNode * node)
{
	if ((node->Flags & 0x100) != 0) {
		Event(handle, 4, reinterpret_cast<void *>(static_cast<std::intptr_t>(node->Frame)), handle->Marker); // +0x120
		node->Flags &= ~0x100u;
	}
	if ((node->Flags & 0x200) != 0) {
		Event(handle, 5, reinterpret_cast<void *>(static_cast<std::intptr_t>(node->Frame)), handle->Marker);
		node->Flags &= ~0x200u;
	}
	if ((node->Flags & 0x400) != 0) {
		VQA::ChunkEvents(handle, node->Frame); // 0x7BE830
		node->Flags &= ~0x400u;
	}
}

// The palette of the frame presented (its own, else a new one of the
// handle's) to the event handler (command 2).
void PresentPaletteOf(VQAHandle * handle, VQAFrameNode * node)
{
	if ((node->Flags & 4) != 0) {
		if (handle->Config.EventHandler != nullptr) {
			Event(handle, 2, node->Palette, node->PaletteSize);
		}
	} else if ((handle->DrawFlags2 & 1) != 0) { // +0x1A4
		handle->DrawFlags2 &= ~1u;
		if (handle->Config.EventHandler != nullptr) {
			Event(handle, 2, handle->Palette, handle->PaletteSize); // +0x1C4, +0x1C0
		}
	}
}

// The frame callback (Config.Unknown0C): true when it says stop.
bool CallbackStops(VQAHandle * handle, VQAHandle * argument, int frame)
{
	VQAFrameCallback const callback = handle->Config.Unknown0C; // +0x4C
	return callback != nullptr && callback(argument, frame) != 0;
}

// The frame the draw node stands on was not loaded: counted, and with a
// step back asked for (DrawFlags2 4) while loading goes on, the draw node
// steps back (true; the caller answers -1).
bool StepBack(VQAHandle * handle)
{
	++handle->DrawMisses; // +0x6D8
	if ((handle->DrawFlags2 & 4) == 0 || (handle->Flags & 4) != 0) {
		return false;
	}
	VQAFrameNode * const previous = handle->DrawNode->Prev;
	handle->DrawNode = previous;
	previous->Flags = previous->SavedFlags;
	return true;
}

} // namespace

// gamemd 0x7BE830 VQA::ChunkEvents(VQAHandle *, int) (?)
void VQA::ChunkEvents(VQAHandle * handle, int frame)
{
	if constexpr (Fixes::Enabled) {
		// FIX VQAChunkEventsNoHandler: the executable calls the event
		// handler (+0x48) for each buffer of the frame without checking
		// it (a fault without one); this hands nothing over then.
		if (handle->Config.EventHandler == nullptr) {
			return;
		}
	}
	// The executable counts each slot's buffers down to 0 as unsigned;
	// the counts stored are never negative.
	auto const hand = [handle, frame](VQAChunkSlot const * slots, VQAChunkType const * types, unsigned count) {
		for (unsigned i = 0; i < count; ++i) {
			VQAChunkSlot const & slot = slots[i];
			for (int j = 0; j < slot.Count; ++j) {
				VQAChunkBuffer const & buffer = slot.Buffers[j];
				if (buffer.Frame == frame) {
					Event(handle, static_cast<int>(types[i].Id), buffer.Data, buffer.Size);
				}
			}
		}
	};
	hand(handle->ChunkSlots, handle->ChunkTypes, handle->ChunkTypeCount);    // +0x738, +0x734, +0x724
	hand(handle->StreamSlots, handle->StreamTypes, handle->StreamTypeCount); // +0x748, +0x744, +0x73C
}

// gamemd 0x7BE940 VQA::DrawFrame(VQAHandle *, VQAFrameNode *) (?)
void VQA::DrawFrame(VQAHandle * handle, VQAFrameNode * node)
{
	VQACodebookNode * const codebook = node->Codebook;
	if ((handle->DrawFlags2 & 2) != 0) { // +0x1A4: stepping, nothing drawn
		return;
	}
	VQAEventHandler const events = handle->Config.EventHandler; // +0x48
	void * buffer = events != nullptr ? events(handle, 6, nullptr, 0) : nullptr;
	if (buffer == nullptr) {
		buffer = handle->DrawBuffer; // +0x1A8
		if (buffer == nullptr) {
			return;
		}
	}
	unsigned char * const target = static_cast<unsigned char *>(buffer) + handle->DrawOffset; // +0x1BC
	void const * const pointers = (node->Flags & 0x40) != 0 ? handle->SharedPointers : node->Data; // +0x6E8
	unsigned const flags = codebook->Flags;
	unsigned char * const book = (flags & 4) != 0 ? handle->SharedCodebook : codebook->Data; // +0x6F0
	if (events != nullptr && (flags & 8) != 0) {
		codebook->Flags = flags & ~8u;
		events(handle, 3, book, codebook->Size); // the codebook's colours translated
	}
	VQADrawer const drawer = (node->Flags & 0x20) != 0 ? handle->Drawer2 : handle->Drawer1; // +0x788, +0x784
	drawer(book, pointers, target, handle->BlocksAcross, handle->BlocksDown, static_cast<int>(handle->DrawWidth)); // +0x6C4, +0x6C8, +0x1AC
	if (events != nullptr) {
		events(handle, 7, nullptr, 0);
	}
}

// gamemd 0x7BEA40 VQA::StepFrame(VQAHandle *) (?)
int VQA::StepFrame(VQAHandle * handle)
{
	int const result = AdvanceFrame(handle); // 0x7BEA80
	if (result != -1) {
		return result;
	}
	UnpackFrame(handle); // 0x7BEFE0
	handle->Presented = handle->DrawNode; // +0x6DC
	if ((handle->DrawFlags2 & 8) == 0) { // not held
		handle->DrawNode = handle->DrawNode->Next;
	}
	return -1;
}

// gamemd 0x7BEA80 VQA::AdvanceFrame(VQAHandle *) (?)
int VQA::AdvanceFrame(VQAHandle * handle)
{
	VQAConfig const & config = handle->Config;
	VQAFrameNode * node = handle->DrawNode; // +0x1A0
	if ((node->Flags & 1) == 0) {
		if (!StepBack(handle)) {
			return -9;
		}
		if ((handle->DrawFlags2 & 0x10) != 0) {
			handle->DrawFlags2 |= 8;
			node->Flags |= 0x80;
		}
		return -1;
	}
	if ((handle->DrawFlags2 & 0x10) != 0) { // the frame held
		handle->Mark6D0 = handle->DrawNode->Frame;
		handle->DrawFlags2 |= 8;
		node->Flags |= 0x80;
		return -1;
	}
	if ((config.OptionFlags & 2) != 0) { // +0x84: the clock follows the frames
		handle->Mark6D0 = node->Frame;
		SetTime(handle, static_cast<unsigned>(FrameTime(handle, node->Frame))); // 0x7C3910
		return -1;
	}
	unsigned const now = GetTime(handle); // 0x7C3960
	int const step = (handle->DrawFlags2 & 2) != 0 ? 2 : 1;
	if (static_cast<int>(now) < FrameTime(handle, handle->Mark6D0 + step)) {
		if ((handle->DrawFlags2 & 4) == 0) {
			return -10; // too early
		}
		int const frame = TargetFrame(handle, &handle->Config, &handle->DrawNode, node, now); // 0x7BEE20
		if (frame == handle->Mark6D0 && (node->Flags & 0x80) != 0) {
			handle->Mark6D0 = node->Frame;
			return -1;
		}
		handle->Mark6D0 = node->Frame;
		handle->DrawFlags2 |= 8;
		node->Flags |= 0x80;
		return -1;
	}
	int const frame = TargetFrame(handle, &handle->Config, &handle->DrawNode, node, now);
	if ((config.DrawFlags & 4) != 0) { // +0x80: every frame shown
		handle->Mark6D0 = handle->DrawNode->Frame;
		return -1;
	}
	// Late: frames are skipped (their palettes and events handed over) up
	// to the clock's, a key frame, or a third of a second.
	int limit = config.Unknown30 / 3 - 1; // +0x70
	if (limit < 0) {
		limit = 0;
	}
	if (node->Frame != frame) {
		for (;;) {
			if ((node->Flags & 2) != 0) {
				break;
			}
			int const current = handle->DrawNode->Frame;
			int const mark = handle->Mark6D0;
			int const end = handle->Unknown140;
			int gap;
			if (current >= mark && current <= end) {
				gap = current - mark;
			} else if (end - mark < 0 || current - handle->RangeStart < 0) {
				gap = config.Unknown30 / 3;
			} else {
				gap = current - handle->RangeStart + (end - mark) + 1;
			}
			if (gap > limit) {
				break;
			}
			if ((node->Flags & 4) != 0) {
				if ((node->Flags & 8) != 0) {
					node->PaletteSize = LCW_Uncompress(node->Palette + node->PaletteOffset, node->Palette, handle->PaletteRoom); // 0x7C81DB
					node->Flags &= ~8u;
				}
				TakePalette(handle, node->Palette, node->PaletteSize);
			}
			if (config.EventHandler != nullptr) {
				FrameEvents(handle, node);
			}
			if (CallbackStops(handle, nullptr, node->Frame)) {
				return -2;
			}
			node->SavedFlags = node->Flags;
			node->Flags = 0;
			node = node->Next;
			handle->DrawNode = node;
			++handle->Unknown1C; // the frames skipped
			if ((node->Flags & 1) == 0) {
				return StepBack(handle) ? -1 : -9;
			}
			if (node->Frame == frame) {
				break;
			}
		}
	}
	handle->Mark6D0 = handle->DrawNode->Frame;
	return -1;
}

// gamemd 0x7BEE20 VQA::TargetFrame(VQAHandle *, const VQAConfig *, VQAFrameNode * *, VQAFrameNode *, unsigned) (?)
int VQA::TargetFrame(VQAHandle * handle, VQAConfig const * config, VQAFrameNode ** drawNode, VQAFrameNode * node, unsigned now)
{
	// The executable reaches DrawFlags2 through `drawNode` (+4 from the
	// draw node's field); the handle's field is the same.
	(void)drawNode;
	int const rate = config->Unknown30; // +0x30: the frames a second
	int const frame = node->Frame;
	int divisor = rate;
	if constexpr (Fixes::Enabled) {
		// FIX VqaTargetNoRate: the executable divides by a rate of 0;
		// this counts it as 1.
		if (divisor == 0) {
			divisor = 1;
		}
	}
	int target = static_cast<int>(static_cast<unsigned>(rate) * now / 60u);
	if ((handle->DrawFlags2 & 2) != 0) {
		--target;
	}
	int end = handle->RangeEnd; // +0x12C
	bool looped = false;
	if ((handle->Flags & 0x80) != 0) { // +0x150: a range looped
		if ((handle->Flags & 0x100) != 0) {
			end = handle->Unknown140;
		}
		for (;;) {
			bool const locked = (config->DrawFlags & 4) != 0;
			bool const behind = locked ? frame == handle->RangeStart && !looped : target > end;
			if (!behind) {
				break;
			}
			// The clock moves back by the range.
			int const back = handle->RangeStart - end - 1;
			AddTime(handle, back * 60 / divisor); // 0x7C3950
			target = static_cast<int>(GetTime(handle) * static_cast<unsigned>(rate)) / 60; // a signed division here
			looped = true;
			if (back == 0) {
				break;
			}
		}
	}
	if ((config->DrawFlags & 4) != 0) {
		if (target > frame) {
			// Every frame shown: the clock is held back to the frame.
			if ((handle->HeaderFlags & 1) == 0 || (config->OptionFlags & 1) == 0) {
				AddTime(handle, (frame - target) * 60 / divisor);
			}
			handle->Flags |= 0x800;
			target = frame;
		} else {
			handle->Flags &= ~0x800u;
		}
	}
	if (looped) {
		if ((handle->DrawFlags2 & 2) != 0 && (config->DrawFlags & 4) == 0) {
			--target;
			if (target < handle->RangeStart) {
				target = end;
			}
		}
		if (handle->Unknown138 != -1) {
			handle->RangeStart = handle->Unknown13C;
			handle->Unknown13C = -1;
			handle->RangeEnd = handle->Unknown138;
			handle->Unknown138 = -1;
		}
		if ((handle->Flags & 0x100) == 0) {
			handle->Unknown144 = handle->RangeStart;
			handle->Unknown140 = handle->RangeEnd;
		}
		handle->Flags &= ~0x180u;
	}
	return target;
}

// gamemd 0x7BEFE0 VQA::UnpackFrame(VQAHandle *) (?)
void VQA::UnpackFrame(VQAHandle * handle)
{
	VQAFrameNode * const node = handle->DrawNode; // +0x1A0
	VQACodebookNode * const codebook = node->Codebook;
	if ((handle->DrawFlags2 & 2) != 0) {
		return;
	}
	if ((codebook->Flags & 2) != 0) { // compressed
		unsigned char * target;
		int room;
		if ((handle->AllocFlags & 1) != 0) { // +0x154
			target = handle->SharedCodebook; // +0x6F0
			codebook->Flags |= 4;
			room = handle->SharedCodebookSize;
		} else {
			target = codebook->Data;
			room = handle->SharedCodebookSize;
			if constexpr (Fixes::Enabled) {
				// FIX VqaUnpackPastRoom: the executable unpacks up to the
				// shared codebook's size into the codebook's own buffer;
				// this stops at the buffer's room.
				if (handle->CodebookSize + 4 < room) {
					room = handle->CodebookSize + 4;
				}
			}
		}
		codebook->Size = LCW_Uncompress(codebook->Data + codebook->Offset, target, room); // 0x7C81DB
		codebook->Flags &= ~2u;
	}
	if ((node->Flags & 8) != 0) {
		node->PaletteSize = LCW_Uncompress(node->Palette + node->PaletteOffset, node->Palette, handle->PaletteRoom);
		node->Flags &= ~8u;
	}
	if ((node->Flags & 0x10) != 0) {
		unsigned char * target;
		int room;
		if ((handle->AllocFlags & 2) != 0) {
			target = handle->SharedPointers; // +0x6E8
			node->Flags |= 0x40;
			room = handle->SharedPointerSize;
		} else {
			target = node->Data;
			room = handle->SharedPointerSize;
			if constexpr (Fixes::Enabled) {
				// FIX VqaUnpackPastRoom: as above, for the pointers.
				if (handle->PointerSize + 4 < room) {
					room = handle->PointerSize + 4;
				}
			}
		}
		LCW_Uncompress(node->Data + node->PointerOffset, target, room);
		node->Flags &= ~0x10u;
	}
}

// gamemd 0x7BF0B0 VQA::PresentFrame(VQAHandle *) (?)
int VQA::PresentFrame(VQAHandle * handle)
{
	VQAFrameNode * const node = handle->Presented; // +0x6DC
	PresentPaletteOf(handle, node);
	DrawFrame(handle, node); // 0x7BE940
	return CallbackStops(handle, handle, node->Frame) ? -2 : -1;
}

// gamemd 0x7BF140 VQA::StepAndDraw(VQAHandle *) (?)
int VQA::StepAndDraw(VQAHandle * handle)
{
	int const result = AdvanceFrame(handle);
	if (result != -1) {
		return result;
	}
	UnpackFrame(handle);
	VQAFrameNode * const node = handle->DrawNode;
	DrawFrame(handle, node);
	handle->Presented = node;
	if ((handle->DrawFlags2 & 8) == 0) {
		handle->DrawNode = node->Next;
	}
	return -1;
}

// gamemd 0x7BF190 VQA::PresentPalette(VQAHandle *) (?)
int VQA::PresentPalette(VQAHandle * handle)
{
	VQAFrameNode * const node = handle->Presented;
	PresentPaletteOf(handle, node);
	return CallbackStops(handle, handle, node->Frame) ? -2 : -1;
}

// gamemd 0x7C2D00 VQA::Play(VQAHandle *, int, int)
int VQA::Play(VQAHandle * handle, int mode, int flags)
{
	int result = -1;
	VQAConfig const & config = handle->Config;
	if ((handle->Flags & 8) == 0) { // +0x150: play starts
		result = ClearMark(handle); // 0x7BE660
		if (result != -1) {
			return result;
		}
		if ((handle->Flags & 0x10) == 0) {
			MakeDrawBuffer(handle); // 0x7BE4A0, the answer not read
		}
		if ((config.OptionFlags & 1) != 0 && handle->AudioSlotFull[0] != 0) {
			StartAudio(handle); // 0x7BD270
		}
		SetTime(handle, static_cast<unsigned>(FrameTime(handle, handle->DrawNode->Frame)));
		handle->Unknown20 = static_cast<int>(GetTime(handle));
		handle->Flags |= 8;
	}
	// The second clock: its longest step is kept.
	int const clock = config.Unknown14 != nullptr ? config.Unknown14(handle) : -1; // +0x54
	if (handle->Unknown28 == -1) {
		handle->Unknown28 = clock;
		handle->Unknown2C = 0;
	} else {
		int const step = clock - handle->Unknown28;
		handle->Unknown28 = clock;
		if (step > handle->Unknown2C) {
			handle->Unknown2C = step;
		}
	}
	if (mode == 2) {
		// Paused; `flags` 2 steps a frame.
		if ((handle->Flags & 0x40) == 0) {
			handle->Flags |= 0x40;
			handle->Unknown24 = static_cast<int>(GetTime(handle));
			if ((handle->Unknown7BC & 0x40) != 0) {
				PauseAudio(handle); // 0x7BD290
			}
		}
		if ((flags & 2) != 0) {
			handle->DrawFlags2 |= 0x14;
			result = handle->Loader(handle); // +0x77C
			if (result == -1) {
				result = FinishFrame(handle); // 0x7C3750
				if (result != -1) {
					handle->Flags |= 6;
				} else {
					result = handle->Mark6D0;
				}
			} else if (result == -9 && (handle->Flags & 4) != 0) {
				handle->Flags |= 2;
			}
			handle->DrawFlags2 &= ~0x16u;
		} else {
			result = -14;
		}
	} else {
		if ((handle->Flags & 0x40) != 0) { // resumed
			handle->Flags &= ~0x40u;
			if ((config.OptionFlags & 1) != 0) {
				StartAudio(handle);
			}
			SetTime(handle, static_cast<unsigned>(handle->Unknown24));
		}
		while ((handle->Flags & 6) != 6) {
			if ((handle->Flags & 4) == 0) { // loading goes on
				result = LoadFrame(handle, 0); // 0x7BF470
				if (result == -1) {
					++handle->Unknown14;
				} else if (result != -9 && result != -11) {
					handle->Flags |= 4; // loading done
				}
				if ((config.OptionFlags & 0x200) != 0) { // sound waits for the frames
					if (result == -9 || (handle->Flags & 4) != 0) {
						if ((handle->Flags & 0x200) != 0 && (handle->Flags & 0x800) == 0) {
							handle->Flags |= 0x400;
							if ((config.OptionFlags & 1) != 0) {
								StartAudio(handle);
							}
						}
					} else if ((handle->Unknown7BC & 0x400) != 0) { // about to run dry
						if ((handle->Unknown7BC & 0x40) != 0) {
							PauseAudio(handle);
						}
						handle->Flags |= 0x200;
						handle->Unknown7BC &= ~0x400u;
					}
				}
			}
			if ((config.DrawFlags & 2) != 0) { // +0x80: nothing drawn
				handle->Flags |= 2;
				handle->DrawNode->Flags = 0;
				handle->DrawNode = handle->DrawNode->Next;
			} else {
				if ((config.OptionFlags & 0x200) != 0 && (handle->Flags & 0x200) != 0) {
					if ((handle->Flags & 0x400) != 0) {
						handle->Flags &= ~0x600u;
					} else if ((handle->Flags & 0x800) == 0) {
						result = -10;
						break;
					}
				}
				if ((flags & 1) != 0) {
					handle->DrawFlags2 |= 2;
				} else if ((flags & 2) != 0) {
					handle->DrawFlags2 |= 4;
				}
				result = handle->Loader(handle);
				if (result == -1) {
					if ((handle->DrawFlags2 & 8) == 0) {
						++handle->Unknown18; // the frames drawn
					}
					result = FinishFrame(handle);
					if (result != -1) {
						handle->Flags |= 6;
					} else {
						result = handle->Mark6D0;
					}
				} else if (result == -9 && (handle->Flags & 4) != 0) {
					handle->Flags |= 2;
				}
				handle->DrawFlags2 &= ~6u;
			}
			if (mode == 1) {
				break;
			}
		}
	}
	if ((handle->Flags & 6) == 6 || mode == 3) {
		// The end (or a stop): the clock is kept, the sound stopped.
		handle->Unknown24 = static_cast<int>(GetTime(handle));
		if ((handle->Unknown7BC & 0x40) != 0) {
			StopAudio(handle); // 0x7BD2B0
		}
		result = -2;
	}
	return result;
}

// gamemd 0x7C30D0 VQA::SeekFrame(VQAHandle *, int, int)
int VQA::SeekFrame(VQAHandle * handle, int frame, int)
{
	VQAFrameNode * const node = handle->FrameLoad; // +0x170
	if ((handle->Unknown7BC & 0x40) != 0) {
		StopAudio(handle);
	}
	if (frame > handle->StopFrame || handle->FrameOffsets == nullptr) {
		return -6;
	}
	handle->Unknown710 = -1; // the marker cache forgotten
	handle->Unknown708 = -1;
	handle->Unknown70C = -1;
	ClearMark(handle);
	bool palette = false;
	if (handle->HeaderColorMode == 0 && IsMarkerStart(handle, frame) == 0) { // 0x7C04E0
		int const result = SeekGroup(handle, frame, 1);
		if (result != -1) {
			return result;
		}
		if ((node->Flags & 4) != 0) {
			palette = true;
		}
	}
	handle->LoadFrame = frame;
	bool same = false;
	bool const audio = (handle->HeaderFlags & 8) == 0; // sound that cannot seek is read from earlier frames
	int result = SeekPrepare(handle, frame, handle->CodebookParts, audio, true, &same);
	if (result != -1) {
		return result;
	}
	VQAFrameNode * const load = handle->FrameLoad;
	handle->LoadFrame = frame;
	load->Flags = 0;
	if (palette) {
		load->Flags |= 4;
	}
	for (VQAFrameNode * walk = load->Next; walk != load; walk = walk->Next) {
		walk->Flags = 0;
	}
	handle->DrawNode = load;
	result = Preload(handle); // 0x7C0490
	if (result == -1 || result == -2) {
		SetTime(handle, static_cast<unsigned>(FrameTime(handle, frame)));
		result = frame;
	}
	return result;
}

// gamemd 0x7C3750 VQA::FinishFrame(VQAHandle *) (?)
int VQA::FinishFrame(VQAHandle * handle)
{
	VQAFrameNode * const node = handle->Presented; // +0x6DC
	if (handle->Config.EventHandler != nullptr) {
		FrameEvents(handle, node);
	}
	int const result = handle->Presenter(handle); // +0x780
	handle->PresentedFrame = node->Frame; // +0x6E0
	if ((handle->DrawFlags2 & 8) == 0) {
		node->SavedFlags = node->Flags;
		node->Flags = 0;
		return result;
	}
	if ((handle->DrawFlags2 & 0x10) != 0) {
		node->Flags |= 0x800;
		handle->DrawFlags2 &= ~0x10u;
	}
	handle->DrawFlags2 &= ~8u;
	return result;
}
