#pragma once

#include "platform/systemcall.h"
#include "audio/audiolist.h"

#include <cstdio>

class FileClass;
struct AudioSampleData;
struct AudioSoundTag;
struct AudioBufferTag;

// (?) One stretch of a sound that lies in several pieces of memory, 0x18
// bytes: the sound system's list node, where the piece is and how long.
// Named by behavior; YRpp does not declare it.
struct AudioSoundFragmentTag : AudioListNode // +0x00
{
	// A piece of `size` bytes at `data` that is in no sound yet (the data
	// arrives in EDX, the size on the stack).
	void OPENYR_FASTCALL Init(void * data, int size);

	// (?) Forgets the sound the piece was put in (Owner null). Named by
	// behavior.
	void ClearOwner();

	void * Data = nullptr;         // +0x0C
	int Size = 0;                  // +0x10
	AudioSoundTag * Owner = nullptr; // +0x14  the sound AddFragment put it in
};

// (?) What a mixer channel is handed to play (AudioChannelTag::SetSound):
// one block of sample data, or a chain of fragments, and the format the
// data is in; 0x1C bytes are known, the stream leaves room for 0x20. A
// stream carries one at +0x3C and a cached sample one at +0x1C. Named by
// behavior; YRpp does not declare it.
struct AudioSoundTag
{
	// No data, no format, an empty chain of fragments.
	void Init();

	// Adds `fragment` at the end of the chain: Size grows by the
	// fragment's and the fragment remembers this sound.
	void OPENYR_FASTCALL AddFragment(AudioSoundFragmentTag * fragment);

	// The first fragment, null when the chain is empty.
	AudioSoundFragmentTag * FirstFragment();

	// (?) A new sound (0x20 bytes from operator new, zero-filled; the
	// format, Data, Size and the word at +0x18 cleared, the chain made a
	// head) with a block of `size` bytes of its own (operator new; `size`
	// arrives in ECX) as Data, Size `size`. Null when the block cannot be
	// had (the sound is freed again). Named by behavior.
	static AudioSoundTag * Create(int size);

	// (?) Frees Data (when there is one) and the sound itself. Named by
	// behavior.
	void Destroy();

	// (?) The sound cache calls it before it gives a cached sample's
	// memory back (0x401B00, 0x4019E0, 0x401FC0); it does nothing (a lone
	// ret). Named by behavior.
	void Forget();

	void * Data = nullptr;                // +0x00  a sound without fragments: its one block
	int Size = 0;                         // +0x04  and how many bytes that is
	AudioListNode Fragments;              // +0x08  a ring head (Init makes it one)
	AudioSampleData * Format = nullptr;   // +0x14
	int unknown_18 = 0;                   // +0x18
	int unknown_1C = 0;                   // +0x1C  (?) Create's zero fill; nothing converted reads it
};

// (?) One block of memory of a stream's buffer, 0x3C bytes from the heap:
// the sound system's list node, the block, and for each of the buffer's two
// cursors how much of the block that cursor still has before it. Named by
// behavior; YRpp does not declare it.
struct AudioBufferItemTag : AudioListNode // +0x00
{
	// What one cursor still has before it in this block.
	struct Region
	{
		char * Data = nullptr; // +0x00
		int Size = 0;          // +0x04
	};

	// A new item with `size` bytes whose start is aligned to 1 << `shift`
	// bytes (the size arrives in ECX, the shift in EDX): the block is
	// `size` plus 1 << `shift` bytes from operator new. Null, with nothing
	// kept, when the block cannot be had. The two regions are not set (the
	// buffer's Rewind does that).
	static AudioBufferItemTag * Create(int size, int shift);

	// Frees the block and the item.
	void Free();

	// Takes the item out of its buffer's ring: the buffer has one item
	// and Size bytes less and loses flag 2; the item forgets the buffer
	// (which is read without a null check in the executable; an item in
	// no buffer only leaves its ring here).
	void Unlink();

	// (?) The item after this one in its buffer's ring, the buffer's head
	// passed over; null when the ring has no other entry than the head
	// after it. Owner and the links are read unchecked. Nothing calls it
	// (0x408E50). Named by behavior.
	AudioBufferItemTag * NextInRing();

	int unknown_0C = 0;               // +0x0C  (?) nothing converted reads it
	void * Block = nullptr;           // +0x10  what operator new gave
	int Shift = 0;                    // +0x14
	char * Data = nullptr;            // +0x18  the aligned start inside Block
	int Size = 0;                     // +0x1C
	Region Regions[2];                // +0x20  by cursor number
	AudioBufferTag * Owner = nullptr; // +0x30  the buffer AddItem put it in
	int Index = 0;                    // +0x34  its place in the ring, counted by Rewind
	int unknown_38 = 0;               // +0x38
};

// (?) One of the two ends of a stream's buffer, 0x40 bytes inside the
// buffer: cursor 0 is the end data is put in at (the executable's debug
// text calls it "Write"), cursor 1 the end it is taken out at ("Read").
// A cursor may move over Limit - Done bytes; what one end commits, the
// other end's Limit gains. Named by behavior; YRpp does not declare it.
struct AudioBufferCursorTag
{
	enum : unsigned
	{
		Wrapped = 0x1, // Current came round to the item the uncommitted stretch starts in
	};

	// Moves `bytes` on (fewer when not that many are left) and answers how
	// many it was; the bytes arrive in EDX. Run is then the number of
	// bytes that lie in one piece at Position (0 when nothing is left;
	// Advance(0) only works that out). The bytes moved count as Pending
	// and are committed at once unless Hold is set. A cursor without a
	// current item, or one that would have to go on into a ring with no
	// item, reads through a null pointer (FIX AudioCursorNoItem and
	// AudioCursorNoNextItem move no further).
	int Advance(int bytes);

	// Commits the pending bytes and answers how many there were (0 for
	// none, with nothing done): Done and the other cursor's Limit grow by
	// them, the regions of the items passed start over, and the cursor
	// stands at the new start with Run worked out afresh.
	int Commit();

	// Advance(0), then Run: how many bytes lie in one piece at Position.
	int Available();

	// (?) Advance(0), then on over the piece at Position when there is
	// one (Advance(Run)); answers 0x80040000 always. Named by behavior.
	int SkipPiece();

	// Limit - Done: how many bytes the cursor may still move over, the
	// pending ones included.
	int Left() const;

	// Back to the start of the uncommitted stretch: nothing pending,
	// Position at the start item's region (null without an item), Run 0,
	// not wrapped.
	void Reset();

	// (?) Reset, then Advance(0) (a tail jump): Run is the bytes in one
	// piece at the start of the uncommitted stretch; the answer is
	// Advance's. Nothing calls it (0x4092B0, after Advance). Named by
	// behavior.
	int Restart();

	// One user less of this cursor and of its buffer's cursors (neither
	// count goes below 0).
	void Close();

	// Moves up to `bytes` between `file` and the buffer (the file arrives
	// in EDX): cursor 0 reads from the file into the buffer
	// (FileClass::ReadBytes), any other cursor writes the buffer's bytes
	// to the file (WriteBytes), one piece at a time. `*moved`, when given,
	// gets the number of bytes moved. 1 when all of `bytes` moved or the
	// buffer has no room (or nothing) left, 2 when the file gave or took 0
	// bytes, 0 when it answered -1; any negative answer also stores
	// 0x80040000 in Error (and, when it is not -1, moves the cursor back by
	// that many bytes, as the executable does).
	int OPENYR_FASTCALL Transfer(FileClass * file, int bytes, int * moved);

	// Copies up to `bytes` between `data` (it arrives in EDX) and the
	// buffer, one piece at a time, each piece followed by Advance: cursor 0
	// copies from `data` into the buffer, any other cursor copies the
	// buffer's bytes into `data`. Ends early when the cursor has no room
	// (or nothing) left. Answers how many bytes were copied.
	int OPENYR_FASTCALL CopyBytes(void * data, int bytes);

	// Transfer for a C library stream (the file arrives in EDX): cursor 0
	// reads with fread, any other cursor writes with fwrite, items of 1
	// byte, one piece at a time. The answers are Transfer's: 1 when all of
	// `bytes` moved or the cursor has no room (or nothing) left, 2 when the
	// stream moved 0 bytes. (The executable's checks for a negative count,
	// 0 for -1 and Error 0x80040000, are kept; fread and fwrite answer no
	// negative count.)
	int OPENYR_FASTCALL TransferFile(std::FILE * file, int bytes, int * moved);

	// (?) Hold set to `hold` (it arrives in EDX); answers 0. Nothing calls
	// it (0x408EB0).
	int OPENYR_FASTCALL SetHold(int hold);
	// (?) Hold, Which, Error and Offset read. Nothing calls them (0x408EC0,
	// 0x408ED0, 0x4090F0, 0x409330). Named by behavior.
	int GetHold() const;
	int GetWhich() const;
	int GetError() const;
	unsigned GetOffset() const;
	// (?) The buffer's other cursor (Which + 1, 2 taken as 0). Owner is
	// read unchecked. Nothing calls it (0x409340). Named by behavior.
	AudioBufferCursorTag * Other();

	AudioBufferTag * Owner = nullptr;       // +0x00
	char * Position = nullptr;              // +0x04
	int Run = 0;                            // +0x08  bytes in one piece at Position
	AudioBufferItemTag * Current = nullptr; // +0x0C  the item Position is in
	unsigned Flags = 0;                     // +0x10
	int Which = 0;                          // +0x14  0 or 1: which of the buffer's cursors this is
	int Hold = 0;                           // +0x18  not 0: Advance leaves the bytes pending
	int OpenCount = 0;                      // +0x1C
	int unknown_20 = 0;                     // +0x20
	int Error = 0;                          // +0x24
	AudioBufferItemTag * Start = nullptr;   // +0x28  the item the uncommitted stretch starts in
	int Pending = 0;                        // +0x2C
	unsigned Offset = 0;                    // +0x30  bytes moved in all, modulo the buffer's size
	int Limit = 0;                          // +0x34
	int Done = 0;                           // +0x38
	int unknown_3C = 0;                     // +0x3C
};

// (?) A stream's buffer, 0xA4 bytes from the heap: a ring of memory blocks
// (AudioBufferItemTag) used as one circular buffer with a cursor at each
// end. Named by behavior; YRpp does not declare it.
struct AudioBufferTag
{
	// The value both cursors' Limit and Done start from (0xFFFFFC17); only
	// their difference counts.
	static constexpr int Base = -1001;

	// A new buffer with no items: zero-filled, an empty ring, the two
	// cursors numbered and pointed at it. (operator new is not checked in
	// the executable.)
	static AudioBufferTag * Create();

	// Frees every item, then the buffer itself.
	void Destroy();

	// Takes every item out and frees it (block and item), then Rewind.
	void FreeItems();

	// Starts the buffer over, empty: every item's two regions are the
	// whole block again and the items are numbered from 0; both cursors
	// stand at the first item with nothing done (Limit and Done at Base),
	// and cursor 0 may then move over the whole size.
	void Rewind();

	// Puts `item` at the front of the ring: one item and its Size more,
	// the item remembers the buffer, flag 2 is cleared.
	void OPENYR_FASTCALL AddItem(AudioBufferItemTag * item);

	// Makes `count` items of `size` bytes aligned to 1 << `shift` and adds
	// each at the front (the count arrives in EDX); stops at the first
	// block that cannot be had. Answers how many were added.
	int AddItems(int count, int size, int shift);

	// Hands out cursor `which` (0 or 1; it arrives in EDX): null when that
	// cursor is handed out already (the executable prints "... access to
	// stream failed. Access already acquired." through a compiled-out
	// print). The first cursor handed out rewinds the buffer.
	AudioBufferCursorTag * OPENYR_FASTCALL Open(int which);

	// TotalSize.
	int GetTotalSize() const;

	// (?) Whether cursor 0 may move over nothing more (its Limit equals its
	// Done: Writable() is 0). Nothing calls it (0x408D60). Named by
	// behavior.
	bool IsFull() const;

	// How many bytes cursor 1 (taking out) and cursor 0 (putting in) may
	// still move over.
	int Readable() const;
	int Writable() const;

	int ItemCount = 0;               // +0x00
	AudioListNode Items;             // +0x04  a ring head (Create makes it one)
	unsigned Flags = 0;              // +0x10  (?) bit 2 is cleared whenever the items change
	int TotalSize = 0;               // +0x14  the Sizes of the items together
	AudioBufferCursorTag Cursors[2]; // +0x18
	int OpenCount = 0;               // +0x98  cursors handed out
	int unknown_9C = 0;              // +0x9C
	int unknown_A0 = 0;              // +0xA0
};
