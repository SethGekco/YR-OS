#include "audio/audiobuffer.h"

#include "file/fileclass.h"
#include "runtime/fixes.h"

#include <cstdint>
#include <cstring>
#include <new>

// gamemd 0x4085E0 AudioSoundFragmentTag::Init(void *, int) (?)
void AudioSoundFragmentTag::Init(void * data, int size)
{
	Size = size;
	Data = data;
	InitNode();
	Owner = nullptr;
}

// gamemd 0x4084E0 AudioSoundTag::Init() (?)
void AudioSoundTag::Init()
{
	Data = nullptr;
	Size = 0;
	Format = nullptr;
	unknown_18 = 0;
	Fragments.InitHead(); // a tail jump
}

// gamemd 0x408500 AudioSoundTag::AddFragment(AudioSoundFragmentTag *) (?)
void AudioSoundTag::AddFragment(AudioSoundFragmentTag * fragment)
{
	// The fragment arrives in EDX.
	Fragments.AddTail(fragment);
	Size += fragment->Size;
	fragment->Owner = this;
}

// gamemd 0x408520 AudioSoundTag::FirstFragment() (?)
AudioSoundFragmentTag * AudioSoundTag::FirstFragment()
{
	return static_cast<AudioSoundFragmentTag *>(Fragments.GetFirst()); // add ecx, 8 and a jump
}

// gamemd 0x408600 AudioSoundFragmentTag::ClearOwner() (?)
void AudioSoundFragmentTag::ClearOwner()
{
	Owner = nullptr; // +0x14
}

// gamemd 0x408460 AudioSoundTag::Create(int) (?)
AudioSoundTag * AudioSoundTag::Create(int size)
{
	AudioSoundTag * const sound = new AudioSoundTag; // 0x7C8E17, 0x20 bytes, zero-filled
	sound->Data = nullptr;
	sound->Size = 0;
	sound->Format = nullptr;  // +0x14
	sound->unknown_18 = 0;    // +0x18
	sound->Fragments.InitHead(); // +0x08; 0x4072C0
	sound->Size = size;
	// The executable's operator new answers null when the block cannot be
	// had; nothrow does the same here.
	sound->Data = ::operator new(static_cast<std::size_t>(static_cast<unsigned>(size)), std::nothrow);
	if (sound->Data == nullptr) {
		delete sound; // 0x7C8B3D
		return nullptr;
	}
	return sound;
}

// gamemd 0x4084C0 AudioSoundTag::Destroy() (?)
void AudioSoundTag::Destroy()
{
	if (Data != nullptr) {
		::operator delete(Data); // 0x7C8B3D
	}
	delete this;
}

// gamemd 0x408530 AudioSoundTag::Forget() (?)
void AudioSoundTag::Forget()
{
}

namespace {

// The item after `item` in its buffer's ring, the head passed over; null
// when there is no other entry than the head. (The executable compares
// with the address of the owner's ring head, owner + 4, without testing
// the owner; an item without an owner has no head to pass over.)
AudioBufferItemTag * Following(AudioBufferItemTag * item)
{
	AudioListNode * const head = item->Owner != nullptr ? &item->Owner->Items : nullptr;
	AudioListNode * next = item->Next;
	if (head != nullptr && next == head) {
		next = next->Next;
		if (next == head) {
			next = nullptr;
		}
	}
	return static_cast<AudioBufferItemTag *>(next);
}

// The part of AudioBufferItemTag::Create (0x408D80) and of
// AudioBufferTag::AddItems (0x408B40) that is the same instructions: a
// zero-filled item (operator new is not checked) with its aligned block.
AudioBufferItemTag * MakeItem(int size, int shift)
{
	AudioBufferItemTag * const item = new AudioBufferItemTag{};
	item->InitNode();
	// The shift count is the low five bits of the register; the block's
	// size is a 32-bit sum that wraps.
	std::uint32_t const unit32 = 1u << (static_cast<unsigned>(shift) & 31);
	std::uintptr_t const unit = unit32;
	void * const block = ::operator new(static_cast<std::size_t>(unit32 + static_cast<std::uint32_t>(size)), std::nothrow);
	item->Block = block;
	if (block == nullptr) {
		delete item;
		return nullptr;
	}
	item->Shift = shift;
	item->Size = size;
	// (block + unit - 1) & (-1 << shift)
	std::uintptr_t const aligned = (reinterpret_cast<std::uintptr_t>(block) + unit - 1) & ~(unit - 1);
	item->Data = reinterpret_cast<char *>(aligned);
	return item;
}

// What Unlink (0x408E20) does, inlined in FreeItems (0x408970) and Destroy
// (0x408840) as well.
void UnlinkItem(AudioBufferItemTag * item)
{
	item->Remove();
	AudioBufferTag * const owner = item->Owner;
	item->Owner = nullptr;
	if (owner != nullptr) {
		--owner->ItemCount;
		owner->TotalSize -= item->Size;
		owner->Flags &= ~2u;
	}
}

// The loop FreeItems (0x408970) and Destroy (0x408840) share: the first
// item of the ring leaves it and is freed, until the ring's first link is
// the head.
void FreeAllItems(AudioBufferTag * buffer)
{
	while (buffer->Items.Next != &buffer->Items) {
		AudioBufferItemTag * const item = static_cast<AudioBufferItemTag *>(buffer->Items.Next);
		UnlinkItem(item);
		if (item->Block != nullptr) {
			::operator delete(item->Block);
		}
		delete item;
	}
}

} // namespace

// gamemd 0x408D80 AudioBufferItemTag::Create(int, int) (?)
AudioBufferItemTag * AudioBufferItemTag::Create(int size, int shift)
{
	return MakeItem(size, shift);
}

// gamemd 0x408E00 AudioBufferItemTag::Free() (?)
void AudioBufferItemTag::Free()
{
	if (Block != nullptr) {
		::operator delete(Block);
	}
	delete this;
}

// gamemd 0x408E20 AudioBufferItemTag::Unlink() (?)
void AudioBufferItemTag::Unlink()
{
	UnlinkItem(this);
}

// gamemd 0x4091C0 AudioBufferCursorTag::Advance(int) (?)
int AudioBufferCursorTag::Advance(int bytes)
{
	int moved = 0;
	int left = Limit - Done - Pending;
	if (left == 0) {
		Run = 0;
		return 0;
	}
	if (left < bytes) {
		bytes = left;
	}
	for (;;) {
		AudioBufferItemTag * const item = Current;
		if constexpr (Fixes::Enabled) {
			// FIX AudioCursorNoItem: the executable reads the region of a
			// cursor's null current item (a fault); this moves no further.
			if (item == nullptr) {
				Run = 0;
				break;
			}
		}
		if ((Flags & Wrapped) == 0) {
			// From Position to the end of the item's region.
			AudioBufferItemTag::Region const & region = item->Regions[Which];
			int const inItem = region.Size - static_cast<int>(Position - region.Data);
			Run = inItem < left ? inItem : left;
		} else {
			Run = left;
		}
		if (bytes == 0) {
			break;
		}
		int step = bytes;
		char * position;
		if (bytes < Run) {
			position = Position + bytes;
		} else {
			// To the end of this piece and on into the next item.
			step = Run;
			AudioBufferItemTag * const next = Following(item);
			Current = next;
			if constexpr (Fixes::Enabled) {
				// FIX AudioCursorNoNextItem: the executable reads the
				// block of the missing next item of a ring with none (a
				// fault); this stops at the piece's end.
				if (next == nullptr) {
					Position = nullptr;
					moved += step;
					left -= step;
					Run = 0;
					break;
				}
			}
			if (next == Start) {
				Flags |= Wrapped;
				position = next->Data;
			} else {
				position = next->Regions[Which].Data;
			}
		}
		bytes -= step;
		moved += step;
		Position = position;
		left -= step;
	}
	Pending += moved;
	Offset += static_cast<unsigned>(moved);
	// An unsigned comparison and division: a buffer without bytes divides
	// by zero.
	if constexpr (Fixes::Enabled) {
		// FIX AudioCursorEmptyBuffer: the executable reads the size of the
		// cursor's buffer unchecked and divides by it, zero for a buffer
		// without bytes (a divide fault); this leaves the offset alone.
		unsigned const total = Owner != nullptr ? static_cast<unsigned>(Owner->TotalSize) : 0u;
		if (total != 0 && Offset >= total) {
			Offset %= total;
		}
	} else {
		unsigned const total = static_cast<unsigned>(Owner->TotalSize); // +0x00, +0x14
		if (Offset >= total) {
			Offset %= total;
		}
	}
	if (Pending != 0 && Hold == 0) {
		Commit();
	}
	return moved;
}

// gamemd 0x409100 AudioBufferCursorTag::Commit() (?)
int AudioBufferCursorTag::Commit()
{
	int const pending = Pending;
	if (pending == 0) {
		return 0;
	}
	// The cursor after this one, the first after the last.
	int other = Which + 1;
	if (other == 2) {
		other = 0;
	}
	Done += pending;
	Owner->Cursors[other].Limit += pending;
	AudioBufferItemTag * item = Start;
	int count = pending;
	do {
		if constexpr (Fixes::Enabled) {
			// FIX AudioBufferCommitNoItem: the executable reads the region
			// of a missing item (no start, or past the last item of the
			// ring with bytes still to pass: null, a fault); this stops
			// there.
			if (item == nullptr) {
				break;
			}
		}
		AudioBufferItemTag::Region & region = item->Regions[Which];
		if (region.Size > count) {
			region.Data += count;
			region.Size -= count;
			break;
		}
		// The whole rest of this item is passed: its region starts over
		// and the next item is the start (also when exactly the end of
		// the item was reached).
		count -= region.Size;
		region.Data = item->Data;
		region.Size = item->Size;
		item = Following(item);
	} while (count != 0);
	Start = item;
	Pending = 0;
	Current = item;
	Position = item != nullptr ? item->Regions[Which].Data : nullptr;
	Run = 0;
	Flags &= ~static_cast<unsigned>(Wrapped);
	Advance(0);
	return pending;
}

// gamemd 0x409310 AudioBufferCursorTag::Available() (?)
int AudioBufferCursorTag::Available()
{
	Advance(0);
	return Run;
}

// gamemd 0x409320 AudioBufferCursorTag::Left() const (?)
int AudioBufferCursorTag::Left() const
{
	return Limit - Done;
}

// gamemd 0x408930 AudioBufferCursorTag::Reset() (?)
void AudioBufferCursorTag::Reset()
{
	Pending = 0;
	Current = Start;
	Position = Start != nullptr ? Start->Regions[Which].Data : nullptr;
	Run = 0;
	Flags &= ~static_cast<unsigned>(Wrapped);
}

// gamemd 0x4092B0 AudioBufferCursorTag::Restart() (?)
int AudioBufferCursorTag::Restart()
{
	Reset();          // 0x408930's body, in line (Pending first)
	return Advance(0); // 0x4091C0, the bytes in EDX
}

// gamemd 0x408E70 AudioBufferCursorTag::Close() (?)
void AudioBufferCursorTag::Close()
{
	--OpenCount;
	if (OpenCount < 0) {
		OpenCount = 0;
	}
	// The buffer is read without a null check.
	--Owner->OpenCount;
	if (Owner->OpenCount < 0) {
		Owner->OpenCount = 0;
	}
}

// gamemd 0x408F80 AudioBufferCursorTag::Transfer(FileClass *, int, int *) (?)
int AudioBufferCursorTag::Transfer(FileClass * file, int bytes, int * moved)
{
	Advance(0);
	int unused = 0;
	if (moved == nullptr) {
		moved = &unused;
	}
	*moved = 0;
	for (;;) {
		int count = Run;
		if (count > bytes) {
			count = bytes;
		}
		if (count == 0) {
			return 1;
		}
		int const got = Which != 0 ? file->WriteBytes(Position, count) : file->ReadBytes(Position, count);
		if (got < 0) {
			Error = static_cast<int>(0x80040000u);
		}
		if (got == 0) {
			return 2;
		}
		if (got == -1) {
			return 0;
		}
		Advance(got);
		bytes -= got;
		*moved += got;
		if (bytes == 0) {
			return 1;
		}
	}
}

// gamemd 0x408EE0 AudioBufferCursorTag::CopyBytes(void *, int) (?)
int AudioBufferCursorTag::CopyBytes(void * data, int bytes)
{
	int copied = 0;
	Advance(0);
	char * at = static_cast<char *>(data);
	for (;;) {
		int count = Run; // +0x08
		if (bytes < count) {
			count = bytes;
		}
		if (count == 0) {
			return copied;
		}
		if (Which != 0) { // +0x14
			std::memcpy(at, Position, static_cast<std::size_t>(count)); // rep movsd, rep movsb
		} else {
			std::memcpy(Position, at, static_cast<std::size_t>(count));
		}
		Advance(count);
		bytes -= count;
		at += count;
		copied += count;
		if (bytes == 0) {
			return copied;
		}
	}
}

// gamemd 0x409030 AudioBufferCursorTag::TransferFile(FILE *, int, int *) (?)
int AudioBufferCursorTag::TransferFile(std::FILE * file, int bytes, int * moved)
{
	Advance(0);
	int unused = 0;
	if (moved == nullptr) {
		moved = &unused;
	}
	*moved = 0;
	for (;;) {
		int count = Run;
		if (count > bytes) {
			count = bytes;
		}
		if (count == 0) {
			return 1;
		}
		std::size_t const items = static_cast<std::size_t>(count);
		int const got = static_cast<int>(Which != 0 ? std::fwrite(Position, 1, items, file) // 0x7C95D3
		                                           : std::fread(Position, 1, items, file)); // 0x7C94BC
		if (got < 0) {
			Error = static_cast<int>(0x80040000u); // +0x24
		}
		if (got == 0) {
			return 2;
		}
		if (got == -1) {
			return 0;
		}
		Advance(got);
		bytes -= got;
		*moved += got;
		if (bytes == 0) {
			return 1;
		}
	}
}

// gamemd 0x4087F0 AudioBufferTag::Create() (?)
AudioBufferTag * AudioBufferTag::Create()
{
	AudioBufferTag * const buffer = new AudioBufferTag{}; // operator new(0xA4), zero-filled
	buffer->Items.InitHead();
	buffer->OpenCount = 0;
	for (int which = 0; which < 2; ++which) {
		AudioBufferCursorTag & cursor = buffer->Cursors[which];
		cursor.Owner = buffer;
		cursor.OpenCount = 0;
		cursor.Which = which;
		cursor.Error = 0;
		cursor.Hold = 0;
	}
	return buffer;
}

// gamemd 0x408A70 AudioBufferTag::Rewind() (?)
void AudioBufferTag::Rewind()
{
	// The first item, null for an empty ring; the items are walked until
	// the head comes up again.
	AudioBufferItemTag * first = nullptr;
	if (Items.Next != &Items) {
		first = static_cast<AudioBufferItemTag *>(Items.Next);
		int index = 0;
		for (AudioListNode * node = first; node != &Items; node = node->Next) {
			AudioBufferItemTag * const item = static_cast<AudioBufferItemTag *>(node);
			for (AudioBufferItemTag::Region & region : item->Regions) {
				region.Data = item->Data;
				region.Size = item->Size;
			}
			item->Index = index;
			++index;
		}
	}
	for (AudioBufferCursorTag & cursor : Cursors) {
		cursor.Start = first;
		cursor.Limit = Base;
		cursor.Done = Base;
		cursor.Offset = 0;
		cursor.Reset(); // inlined here; Destroy (0x408840) calls it
	}
	Cursors[0].Limit += TotalSize;
}

// gamemd 0x408970 AudioBufferTag::FreeItems() (?)
void AudioBufferTag::FreeItems()
{
	FreeAllItems(this);
	Rewind(); // the same instructions again, inline
}

// gamemd 0x408840 AudioBufferTag::Destroy() (?)
void AudioBufferTag::Destroy()
{
	FreeAllItems(this);
	Rewind(); // inline again, written to the block that is freed next
	delete this;
}

// gamemd 0x408B10 AudioBufferTag::AddItem(AudioBufferItemTag *) (?)
void AudioBufferTag::AddItem(AudioBufferItemTag * item)
{
	// The item arrives in EDX.
	Items.AddHead(item);
	++ItemCount;
	TotalSize += item->Size;
	item->Owner = this;
	Flags &= ~2u;
}

// gamemd 0x408B40 AudioBufferTag::AddItems(int, int, int) (?)
int AudioBufferTag::AddItems(int count, int size, int shift)
{
	// The executable counts down to exactly zero, so a negative count
	// makes items until operator new gives out; nothing is made here.
	int made = 0;
	for (int i = 0; i < count; ++i) {
		AudioBufferItemTag * const item = MakeItem(size, shift);
		if (item == nullptr) {
			break;
		}
		AddItem(item); // inlined
		++made;
	}
	return made;
}

// gamemd 0x408C30 AudioBufferTag::Open(int) (?)
AudioBufferCursorTag * AudioBufferTag::Open(int which)
{
	// The number is not checked (shl edx, 6 indexes the two cursors); one
	// outside them is refused here.
	if (which < 0 || which > 1) {
		return nullptr;
	}
	AudioBufferCursorTag * const cursor = &Cursors[which];
	if (cursor->OpenCount != 0) {
		// (A debug print, compiled out: "%s access to stream failed.
		// Access already acquired.\n" with "Read" for cursor 1 and "Write"
		// for cursor 0.)
		return nullptr;
	}
	if (OpenCount == 0) {
		Rewind(); // inline
	}
	++cursor->OpenCount;
	++OpenCount;
	return cursor;
}

// gamemd 0x408D50 AudioBufferTag::GetTotalSize() const (?)
int AudioBufferTag::GetTotalSize() const
{
	return TotalSize;
}

// gamemd 0x408D30 AudioBufferTag::Readable() const (?)
int AudioBufferTag::Readable() const
{
	return Cursors[1].Limit - Cursors[1].Done;
}

// gamemd 0x408D40 AudioBufferTag::Writable() const (?)
int AudioBufferTag::Writable() const
{
	return Cursors[0].Limit - Cursors[0].Done;
}

// gamemd 0x408EB0 AudioBufferCursorTag::SetHold(int) (?)
int AudioBufferCursorTag::SetHold(int hold)
{
	Hold = hold; // +0x18
	return 0;
}

// gamemd 0x408EC0 AudioBufferCursorTag::GetHold() const (?)
int AudioBufferCursorTag::GetHold() const
{
	return Hold; // +0x18
}

// gamemd 0x408ED0 AudioBufferCursorTag::GetWhich() const (?)
int AudioBufferCursorTag::GetWhich() const
{
	return Which; // +0x14
}

// gamemd 0x4090F0 AudioBufferCursorTag::GetError() const (?)
int AudioBufferCursorTag::GetError() const
{
	return Error; // +0x24
}

// gamemd 0x409330 AudioBufferCursorTag::GetOffset() const (?)
unsigned AudioBufferCursorTag::GetOffset() const
{
	return Offset; // +0x30
}

// gamemd 0x408D60 AudioBufferTag::IsFull() const (?)
bool AudioBufferTag::IsFull() const
{
	return Cursors[0].Limit - Cursors[0].Done == 0; // +0x4C, +0x50
}

// gamemd 0x408E50 AudioBufferItemTag::NextInRing() (?)
AudioBufferItemTag * AudioBufferItemTag::NextInRing()
{
	AudioListNode * const head = &Owner->Items; // +0x30, then +0x04
	AudioListNode * node = AudioListNode::Next;
	if (node != head) {
		return static_cast<AudioBufferItemTag *>(node);
	}
	node = node->Next;
	if (node != head) {
		return static_cast<AudioBufferItemTag *>(node);
	}
	return nullptr;
}

// gamemd 0x409340 AudioBufferCursorTag::Other() (?)
AudioBufferCursorTag * AudioBufferCursorTag::Other()
{
	int other = Which + 1; // +0x14
	if (other == 2) {
		other = 0;
	}
	return &Owner->Cursors[other]; // +0x00; +0x18, 0x40 apart
}
