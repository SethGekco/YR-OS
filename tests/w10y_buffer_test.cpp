// The stream layer's data structures (wave 10a, audio): the sound a channel
// is handed and its fragments, the format helpers, the level-set product and
// the stream buffer with its two cursors.
// VERIFIES 0x4084E0 (AudioSoundTag::Init)
// VERIFIES 0x408500 (AudioSoundTag::AddFragment)
// VERIFIES 0x408520 (AudioSoundTag::FirstFragment)
// VERIFIES 0x4085E0 (AudioSoundFragmentTag::Init)
// VERIFIES 0x4085A0 (AudioSampleData::Clear)
// VERIFIES 0x4085B0 (AudioSampleData::UpdateByteRate)
// VERIFIES 0x408540 (AudioSampleData::BytesForTime)
// VERIFIES 0x408560 (AudioSampleData::TimeForBytes)
// VERIFIES 0x4010C0 (AudioLevelsTag::Combine)
// VERIFIES 0x408D80 (AudioBufferItemTag::Create)
// VERIFIES 0x408E00 (AudioBufferItemTag::Free)
// VERIFIES 0x408E20 (AudioBufferItemTag::Unlink)
// VERIFIES 0x4087F0 (AudioBufferTag::Create)
// VERIFIES 0x408840 (AudioBufferTag::Destroy)
// VERIFIES 0x408970 (AudioBufferTag::FreeItems)
// VERIFIES 0x408A70 (AudioBufferTag::Rewind)
// VERIFIES 0x408B10 (AudioBufferTag::AddItem)
// VERIFIES 0x408B40 (AudioBufferTag::AddItems)
// VERIFIES 0x408C30 (AudioBufferTag::Open)
// VERIFIES 0x408D50 (AudioBufferTag::GetTotalSize)
// VERIFIES 0x408D30 (AudioBufferTag::Readable)
// VERIFIES 0x408D40 (AudioBufferTag::Writable)
// VERIFIES 0x4091C0 (AudioBufferCursorTag::Advance)
// VERIFIES 0x409100 (AudioBufferCursorTag::Commit)
// VERIFIES 0x409310 (AudioBufferCursorTag::Available)
// VERIFIES 0x409320 (AudioBufferCursorTag::Left)
// VERIFIES 0x408930 (AudioBufferCursorTag::Reset)
// VERIFIES 0x408E70 (AudioBufferCursorTag::Close)
// VERIFIES 0x408F80 (AudioBufferCursorTag::Transfer)
//
// Expected values by hand from the disassembly: the walks over a ring of a
// 4-byte and an 8-byte block are traced step by step in the comments.
#include "audio/audiobuffer.h"
#include "audio/audioidxdata.h"
#include "audio/volumestruct.h"
#include "file/fileclass.h"
#include "file/ramfileclass.h"
#include "game/game.h"
#include "game/globals.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

unsigned long long now = 0;

unsigned long long Clock()
{
	return now;
}

// Frees watched through the global operators: which blocks went back.
struct FreedList
{
	void * Blocks[64] = {};
	std::size_t Count = 0;

	void clear() { Count = 0; }
	std::size_t size() const { return Count; }
	void Add(void * block)
	{
		if (Count < 64) {
			Blocks[Count] = block;
		}
		++Count;
	}
};
FreedList freed;
bool watching = false;

bool WasFreed(void * block)
{
	for (std::size_t i = 0; i < freed.Count && i < 64; ++i) {
		if (freed.Blocks[i] == block) {
			return true;
		}
	}
	return false;
}

// A file whose reads and writes answer what the test scripted.
class ScriptFile : public FileClass
{
public:
	std::vector<int> Answers;   // per call; -100 means "all that was asked for"
	std::vector<int> Asked;     // the counts asked for
	std::vector<char *> Places; // where
	int Reads = 0;
	int Writes = 0;
	unsigned char Fill = 0x40;

	int Next(void * buffer, int count, bool read)
	{
		Asked.push_back(count);
		Places.push_back(static_cast<char *>(buffer));
		int answer = Answers.empty() ? -100 : Answers.front();
		if (!Answers.empty()) {
			Answers.erase(Answers.begin());
		}
		if (answer == -100) {
			answer = count;
		}
		if (read && answer > 0) {
			std::memset(buffer, Fill, static_cast<std::size_t>(answer));
			++Fill;
		}
		return answer;
	}

	char const * GetFileName() const override { return "script"; }
	char const * SetFileName(char const *) override { return "script"; }
	bool CreateFile() override { return false; }
	bool DeleteFile() override { return false; }
	bool Exists(bool) override { return true; }
	bool HasHandle() const override { return true; }
	bool Open(FileAccessMode) override { return true; }
	bool OpenEx(char const *, FileAccessMode) override { return true; }
	int ReadBytes(void * buffer, int count) override
	{
		++Reads;
		return Next(buffer, count, true);
	}
	int Seek(int, FileSeekMode) override { return 0; }
	int GetFileSize() override { return 0; }
	int WriteBytes(void const * buffer, int count) override
	{
		++Writes;
		return Next(const_cast<void *>(buffer), count, false);
	}
	void Close() override {}
	void CDCheck(unsigned, bool, char const *) override {}
};

void TestSound()
{
	AudioSoundTag sound;
	int marker = 0;
	sound.Data = &marker;
	sound.Size = 5;
	sound.Format = reinterpret_cast<AudioSampleData *>(&marker);
	sound.unknown_18 = 7;
	sound.Init();
	Check("sound Init: no data, no format", sound.Data == nullptr && sound.Size == 0 && sound.Format == nullptr
		&& sound.unknown_18 == 0);
	Check("sound Init: an empty chain", sound.Fragments.Next == &sound.Fragments && sound.Fragments.Prev == &sound.Fragments
		&& sound.Fragments.Key == reinterpret_cast<std::uintptr_t>(&sound.Fragments));
	Check("FirstFragment: none", sound.FirstFragment() == nullptr);

	char block[10] = {};
	AudioSoundFragmentTag first;
	AudioSoundFragmentTag second;
	second.Owner = &sound;
	second.Key = 9;
	first.Init(block, 4);
	second.Init(block + 4, 6);
	Check("fragment Init: the piece", first.Data == block && first.Size == 4 && second.Data == block + 4 && second.Size == 6);
	Check("fragment Init: in no ring, no owner", first.Next == &first && first.Prev == &first && first.Key == 0
		&& second.Owner == nullptr && second.Key == 0);

	sound.AddFragment(&first);
	Check("AddFragment: the size grows, the fragment knows its sound", sound.Size == 4 && first.Owner == &sound);
	sound.AddFragment(&second);
	Check("AddFragment: at the end of the chain", sound.Size == 10 && sound.FirstFragment() == &first && first.Next == &second
		&& second.Next == &sound.Fragments && second.Owner == &sound);
	Check("AddFragment: the sound's own block is left", sound.Data == nullptr);
}

void TestFormat()
{
	AudioSampleData format;
	format.Data = 1;
	format.Format = 2;
	format.SampleRate = 3;
	format.NumChannels = 4;
	format.BytesPerSample = 5;
	format.ByteRate = 6;
	format.BlockAlign = 7;
	format.Flags = 8;
	format.Clear();
	Check("Clear: all eight words", format.Data == 0 && format.Format == 0 && format.SampleRate == 0 && format.NumChannels == 0
		&& format.BytesPerSample == 0 && format.ByteRate == 0 && format.BlockAlign == 0 && format.Flags == 0);

	format.BytesPerSample = 2;
	format.NumChannels = 2;
	format.SampleRate = 22050;
	format.UpdateByteRate();
	Check("UpdateByteRate: PCM", format.ByteRate == 88200);
	format.Format = 1;
	format.UpdateByteRate();
	Check("UpdateByteRate: a quarter for format 1", format.ByteRate == 22050);
	format.Format = 2;
	format.UpdateByteRate();
	Check("UpdateByteRate: a quarter for format 2", format.ByteRate == 22050);
	format.Format = 3;
	format.UpdateByteRate();
	Check("UpdateByteRate: whole for format 3", format.ByteRate == 88200);
	// 0x10000 x 0x8000 x 1 = 0x80000000; the shift is arithmetic.
	format.Format = 1;
	format.BytesPerSample = 0x10000;
	format.NumChannels = 0x8000;
	format.SampleRate = 1;
	format.UpdateByteRate();
	Check("UpdateByteRate: an arithmetic shift", format.ByteRate == 0xE0000000u);

	format.ByteRate = 88200;
	Check("BytesForTime: 7 seconds", format.BytesForTime(7000) == 617400);
	Check("BytesForTime: 3 seconds", format.BytesForTime(3000) == 264600);
	Check("BytesForTime: truncated", format.BytesForTime(1) == 88);
	// 88200 x 50000 = 4,410,000,000 wraps to 115,032,704.
	Check("BytesForTime: the product wraps", format.BytesForTime(50000) == 115032);
	// 88200 x 30000 = 2,646,000,000 is -1,648,967,296 as a signed word.
	Check("BytesForTime: a signed division toward zero", format.BytesForTime(30000) == -1648967);
	Check("BytesForTime: only the low half of the time", format.BytesForTime((1LL << 32) + 1000) == 88200);

	Check("TimeForBytes: one second", format.TimeForBytes(88200) == 1000);
	Check("TimeForBytes: half a second", format.TimeForBytes(44100) == 500);
	Check("TimeForBytes: truncated", format.TimeForBytes(1) == 0 && format.TimeForBytes(89) == 1);
	// -1000 as an unsigned 64-bit number over 88200.
	Check("TimeForBytes: an unsigned division of a signed product", format.TimeForBytes(-1) == 209146758205323ull);
	format.ByteRate = 0;
	Check("TimeForBytes: no rate, no time", format.TimeForBytes(1000) == 0);
}

void TestCombine()
{
	constexpr int Full = 0x4000 << 16;
	AudioLevelsTag mine;
	AudioLevelsTag other;
	mine.Volume.Current = Full + 0xFFFF; // the fraction is dropped
	mine.Volume.Target = mine.Volume.Current;
	other.Volume.Current = 0x2000 << 16;
	mine.unknown_28.Current = 100 << 16;
	mine.unknown_28.Target = mine.unknown_28.Current;
	other.unknown_28.Current = 50 << 16;
	mine.Pan.Current = 0x2000 << 16;
	mine.Pan.Target = mine.Pan.Current;
	other.Pan.Current = 0x2000 << 16;
	mine.Combine(other);
	// 0x4000 x 0x2000 >> 14 = 0x2000; 100 x 50 / 100 = 50.
	Check("Combine: the volumes multiply", mine.Volume.Target == (0x2000 << 16) && mine.Volume.Current == (0x2000 << 16)
		&& mine.Volume.Flags == (VolumeStruct::Immediate | VolumeStruct::Changed));
	Check("Combine: the middle levels multiply over 100", mine.unknown_28.Current == (50 << 16)
		&& mine.unknown_28.Flags == (VolumeStruct::Immediate | VolumeStruct::Changed));
	Check("Combine: a centred panning changes nothing", mine.Pan.Current == (0x2000 << 16) && mine.Pan.Flags == 0);
	Check("Combine: the other set is only read", other.Volume.Current == (0x2000 << 16) && other.Volume.Flags == 0);

	other.Pan.Current = 0x3000 << 16;
	mine.Combine(other);
	Check("Combine: the panning moves by the other's distance from the centre", mine.Pan.Current == (0x3000 << 16)
		&& mine.Pan.Flags == (VolumeStruct::Immediate | VolumeStruct::Changed));
	other.Pan.Current = 0x4000 << 16;
	mine.Combine(other);
	Check("Combine: held at 0x4000", mine.Pan.Current == Full);
	other.Pan.Current = 0;
	mine.Pan.Current = 0x1000 << 16;
	mine.Pan.Target = mine.Pan.Current;
	mine.Combine(other);
	Check("Combine: held at 0", mine.Pan.Current == 0 && mine.Pan.Target == 0);
	mine.Pan.Current = 0x2000 << 16;
	mine.Combine(other);
	Check("Combine: exactly 0", mine.Pan.Current == 0);

	// 0xFFFF x 0xFFFF = 0xFFFE0001 is -131071 as a signed word; over 100
	// that is -1310, whose low word shifted up is 0xFAE20000.
	mine.unknown_28.Current = static_cast<int>(0xFFFF0000u);
	other.unknown_28.Current = static_cast<int>(0xFFFF0000u);
	mine.Combine(other);
	Check("Combine: a signed division of the middle product", static_cast<unsigned>(mine.unknown_28.Target) == 0xFAE20000u);
	// The volume product is unsigned: 0xFFFF x 0xFFFF >> 14 = 0x3FFF8.
	mine.Volume.Current = static_cast<int>(0xFFFF0000u);
	other.Volume.Current = static_cast<int>(0xFFFF0000u);
	mine.Combine(other);
	Check("Combine: an unsigned volume product", static_cast<unsigned>(mine.Volume.Target) == (0x3FFF8u << 16));
}

void TestItems()
{
	AudioBufferItemTag * const item = AudioBufferItemTag::Create(100, 4);
	Check("item Create: made", item != nullptr);
	if (item == nullptr) {
		return;
	}
	std::uintptr_t const block = reinterpret_cast<std::uintptr_t>(item->Block);
	std::uintptr_t const data = reinterpret_cast<std::uintptr_t>(item->Data);
	Check("item Create: size and shift", item->Size == 100 && item->Shift == 4);
	Check("item Create: the data is aligned inside the block", (data & 15) == 0 && data >= block && data - block < 16);
	Check("item Create: in no ring, in no buffer", item->Next == item && item->Prev == item && item->Key == 0
		&& item->Owner == nullptr && item->Index == 0);
	Check("item Create: the regions are not set", item->Regions[0].Data == nullptr && item->Regions[0].Size == 0
		&& item->Regions[1].Data == nullptr && item->Regions[1].Size == 0);
	// The whole block can be written.
	std::memset(item->Data, 0x55, 100);
	void * const itemBlock = item->Block;
	freed.clear();
	watching = true;
	item->Free();
	watching = false;
	Check("item Free: the block and the item", WasFreed(itemBlock) && WasFreed(item));

	AudioBufferItemTag * const plain = AudioBufferItemTag::Create(10, 0);
	Check("item Create: no alignment", plain != nullptr && plain->Data == plain->Block && plain->Size == 10);
	// A size the heap cannot give: nothing is kept.
	freed.clear();
	watching = true;
	AudioBufferItemTag * const none = AudioBufferItemTag::Create(0x7FFFFFF0, 0);
	watching = false;
	Check("item Create: null when the block cannot be had", none == nullptr && freed.size() == 1);

	// Unlink.
	AudioBufferTag * const buffer = AudioBufferTag::Create();
	AudioBufferItemTag * const other = AudioBufferItemTag::Create(6, 0);
	buffer->AddItem(plain);
	buffer->AddItem(other);
	buffer->Flags = 0xF;
	plain->Unlink();
	Check("Unlink: the buffer has one item and its bytes less", buffer->ItemCount == 1 && buffer->TotalSize == 6
		&& buffer->Flags == 0xD && buffer->Items.Next == other && other->Next == &buffer->Items);
	Check("Unlink: the item is on its own", plain->Owner == nullptr && plain->Next == plain && plain->Prev == plain);
	plain->Unlink();
	Check("Unlink: an item in no buffer", buffer->ItemCount == 1 && buffer->TotalSize == 6);
	plain->Free();
	buffer->Destroy();
}

void TestBuffer()
{
	AudioBufferTag * const buffer = AudioBufferTag::Create();
	Check("buffer Create: empty", buffer->ItemCount == 0 && buffer->TotalSize == 0 && buffer->Flags == 0 && buffer->OpenCount == 0
		&& buffer->Items.Next == &buffer->Items && buffer->Items.Prev == &buffer->Items
		&& buffer->Items.Key == reinterpret_cast<std::uintptr_t>(&buffer->Items));
	Check("buffer Create: the cursors are numbered and point back", buffer->Cursors[0].Owner == buffer
		&& buffer->Cursors[1].Owner == buffer && buffer->Cursors[0].Which == 0 && buffer->Cursors[1].Which == 1
		&& buffer->Cursors[0].OpenCount == 0 && buffer->Cursors[1].OpenCount == 0);
	Check("GetTotalSize: empty", buffer->GetTotalSize() == 0);

	// A ring of a 4-byte block b and an 8-byte block a, b first.
	AudioBufferItemTag * const a = AudioBufferItemTag::Create(8, 0);
	AudioBufferItemTag * const b = AudioBufferItemTag::Create(4, 0);
	buffer->Flags = 0xF;
	buffer->AddItem(a);
	Check("AddItem: one item", buffer->ItemCount == 1 && buffer->TotalSize == 8 && a->Owner == buffer && buffer->Flags == 0xD);
	buffer->AddItem(b);
	Check("AddItem: at the front", buffer->ItemCount == 2 && buffer->TotalSize == 12 && buffer->Items.Next == b && b->Next == a
		&& a->Next == &buffer->Items && buffer->GetTotalSize() == 12);

	AudioBufferCursorTag & in = buffer->Cursors[0];
	AudioBufferCursorTag & out = buffer->Cursors[1];
	in.Done = 5;
	in.Pending = 2;
	in.Offset = 9;
	in.Flags = 0x11;
	in.Run = 3;
	buffer->Rewind();
	Check("Rewind: the items are whole and numbered", b->Index == 0 && a->Index == 1 && b->Regions[0].Data == b->Data
		&& b->Regions[0].Size == 4 && b->Regions[1].Data == b->Data && b->Regions[1].Size == 4 && a->Regions[0].Data == a->Data
		&& a->Regions[0].Size == 8 && a->Regions[1].Data == a->Data && a->Regions[1].Size == 8);
	Check("Rewind: cursor 0 may move over everything", in.Start == b && in.Current == b && in.Position == b->Data
		&& in.Limit == AudioBufferTag::Base + 12 && in.Done == AudioBufferTag::Base && in.Pending == 0 && in.Offset == 0
		&& in.Run == 0 && in.Flags == 0x10);
	Check("Rewind: cursor 1 over nothing", out.Start == b && out.Current == b && out.Position == b->Data
		&& out.Limit == AudioBufferTag::Base && out.Done == AudioBufferTag::Base);
	Check("Writable / Readable: after a rewind", buffer->Writable() == 12 && buffer->Readable() == 0);
	Check("Left", in.Left() == 12 && out.Left() == 0);
	in.Flags = 0;

	// Open and Close.
	in.Done = 5; // the first cursor handed out rewinds
	AudioBufferCursorTag * const opened = buffer->Open(0);
	Check("Open: cursor 0", opened == &in && in.OpenCount == 1 && buffer->OpenCount == 1 && in.Done == AudioBufferTag::Base);
	Check("Open: handed out already", buffer->Open(0) == nullptr && in.OpenCount == 1 && buffer->OpenCount == 1);
	in.Hold = 1;
	in.Pending = 3; // a second cursor does not rewind
	Check("Open: cursor 1", buffer->Open(1) == &out && out.OpenCount == 1 && buffer->OpenCount == 2 && in.Pending == 3);
	in.Pending = 0;
	in.Hold = 0;
	Check("Open: a number outside the two cursors", buffer->Open(2) == nullptr && buffer->Open(-1) == nullptr
		&& buffer->OpenCount == 2);
	out.Close();
	Check("Close: one user less", out.OpenCount == 0 && buffer->OpenCount == 1);
	out.Close();
	Check("Close: the cursor's count does not go below none", out.OpenCount == 0 && buffer->OpenCount == 0);
	in.Close();
	Check("Close: nor the buffer's", in.OpenCount == 0 && buffer->OpenCount == 0);

	// Available: 4 bytes lie in one piece (block b), nothing for cursor 1.
	Check("Available: the first block", in.Available() == 4 && in.Run == 4 && in.Position == b->Data);
	Check("Available: nothing to take out", out.Available() == 0 && out.Run == 0);

	// Advance(3): inside b. Committed at once: Done and the other
	// cursor's Limit gain 3, b's region for cursor 0 is its last byte.
	Check("Advance: inside a block", in.Advance(3) == 3);
	Check("Advance: committed", in.Pending == 0 && in.Done == AudioBufferTag::Base + 3 && out.Limit == AudioBufferTag::Base + 3
		&& in.Position == b->Data + 3 && in.Run == 1 && in.Offset == 3 && in.Start == b && in.Current == b);
	Check("Advance: the item's region for that cursor shrank", b->Regions[0].Data == b->Data + 3 && b->Regions[0].Size == 1
		&& b->Regions[1].Data == b->Data && b->Regions[1].Size == 4);
	Check("Available: what was put in", out.Available() == 3 && buffer->Readable() == 3 && buffer->Writable() == 9);

	// Advance(4): 1 byte ends b, 3 go into a. b's region starts over, a's
	// loses 3 bytes, and a is where the uncommitted stretch starts.
	Check("Advance: across two blocks", in.Advance(4) == 4);
	Check("Advance: stands in the second block", in.Start == a && in.Current == a && in.Position == a->Data + 3 && in.Run == 5
		&& in.Offset == 7 && in.Done == AudioBufferTag::Base + 7 && out.Limit == AudioBufferTag::Base + 7);
	Check("Advance: the first block's region starts over", b->Regions[0].Data == b->Data && b->Regions[0].Size == 4
		&& a->Regions[0].Data == a->Data + 3 && a->Regions[0].Size == 5);

	// Advance(100): only 5 are left; the cursor comes round to b and the
	// offset wraps to 0.
	Check("Advance: no more than is left", in.Advance(100) == 5);
	Check("Advance: round to the first block", in.Start == b && in.Current == b && in.Position == b->Data && in.Run == 0
		&& in.Offset == 0 && in.Left() == 0 && out.Left() == 12 && a->Regions[0].Data == a->Data && a->Regions[0].Size == 8);
	Check("Advance: nothing left", in.Advance(1) == 0 && in.Run == 0);

	// Cursor 1 takes all 12 out in one move: 4 of b, 8 of a, and it wraps
	// to the block it started in. Cursor 0 may then move 12 again.
	Check("Advance: cursor 1 over the whole ring", out.Advance(12) == 12);
	Check("Advance: wrapped and committed", out.Start == b && out.Position == b->Data && (out.Flags & 1) == 0 && out.Run == 0
		&& out.Offset == 0 && out.Left() == 0 && in.Left() == 12 && in.Limit == AudioBufferTag::Base + 24);

	// Hold: the bytes stay pending until Commit.
	in.Hold = 1;
	Check("Advance: held", in.Advance(2) == 2 && in.Pending == 2 && in.Done == AudioBufferTag::Base + 12
		&& out.Limit == AudioBufferTag::Base + 12 && in.Position == b->Data + 2 && in.Run == 2 && b->Regions[0].Size == 4);
	in.Reset();
	Check("Reset: back to the start of the uncommitted stretch", in.Pending == 0 && in.Position == b->Data && in.Current == b
		&& in.Run == 0);
	Check("Commit: nothing pending", in.Commit() == 0 && in.Done == AudioBufferTag::Base + 12);
	in.Advance(2);
	Check("Commit: the pending bytes", in.Commit() == 2 && in.Pending == 0 && in.Done == AudioBufferTag::Base + 14
		&& out.Limit == AudioBufferTag::Base + 14 && b->Regions[0].Data == b->Data + 2 && b->Regions[0].Size == 2
		&& in.Position == b->Data + 2 && in.Run == 2);
	// Held across the whole rest (2 of b, 8 of a): the cursor comes round
	// to the block the stretch starts in and is flagged as wrapped; from
	// then on Run is simply what is left.
	Check("Advance: held, round to the start block", in.Advance(10) == 10 && in.Pending == 10 && (in.Flags & 1) != 0
		&& in.Current == b && in.Position == b->Data && in.Run == 0);
	// Two whole laps are committed now: the cursor stands at b's start.
	Check("Commit: the flag goes", in.Commit() == 10 && (in.Flags & 1) == 0 && in.Start == b && in.Position == b->Data
		&& in.Left() == 0 && b->Regions[0].Size == 4);
	in.Hold = 0;

	// FreeItems.
	void * const blockOfA = a->Block;
	freed.clear();
	watching = true;
	buffer->FreeItems();
	watching = false;
	Check("FreeItems: both items and their blocks", WasFreed(a) && WasFreed(b) && WasFreed(blockOfA) && freed.size() == 4);
	Check("FreeItems: an empty buffer, rewound", buffer->ItemCount == 0 && buffer->TotalSize == 0
		&& buffer->Items.Next == &buffer->Items && in.Start == nullptr && in.Current == nullptr && in.Position == nullptr
		&& in.Limit == AudioBufferTag::Base && in.Done == AudioBufferTag::Base && out.Start == nullptr);
	Check("Advance: an empty buffer", in.Advance(5) == 0 && in.Available() == 0);

	// AddItems.
	Check("AddItems: none", buffer->AddItems(0, 16, 0) == 0 && buffer->AddItems(-3, 16, 0) == 0 && buffer->ItemCount == 0);
	buffer->Flags = 2;
	Check("AddItems: three", buffer->AddItems(3, 16, 3) == 3 && buffer->ItemCount == 3 && buffer->TotalSize == 48
		&& buffer->Flags == 0);
	AudioBufferItemTag * const firstItem = static_cast<AudioBufferItemTag *>(buffer->Items.Next);
	Check("AddItems: aligned items of the buffer", firstItem->Owner == buffer && firstItem->Size == 16 && firstItem->Shift == 3
		&& (reinterpret_cast<std::uintptr_t>(firstItem->Data) & 7) == 0);

	// Destroy.
	freed.clear();
	watching = true;
	buffer->Destroy();
	watching = false;
	Check("Destroy: the items, their blocks and the buffer", freed.size() == 7 && WasFreed(buffer) && WasFreed(firstItem));
}

void TestTransfer()
{
	AudioBufferTag * const buffer = AudioBufferTag::Create();
	buffer->AddItems(1, 8, 0);
	buffer->AddItems(1, 4, 0); // the ring: 4 bytes, then 8
	AudioBufferItemTag * const b = static_cast<AudioBufferItemTag *>(buffer->Items.Next);
	AudioBufferItemTag * const a = static_cast<AudioBufferItemTag *>(b->Next);
	AudioBufferCursorTag * const in = buffer->Open(0);
	AudioBufferCursorTag * const out = buffer->Open(1);

	// Cursor 0 reads from the file, a piece at a time: 4 bytes into b,
	// then 6 of the 8 of a.
	ScriptFile file;
	int moved = -1;
	Check("Transfer: all that was asked for", in->Transfer(&file, 10, &moved) == 1 && moved == 10 && file.Reads == 2
		&& file.Writes == 0);
	Check("Transfer: one read per piece", file.Asked.size() == 2 && file.Asked[0] == 4 && file.Asked[1] == 6
		&& file.Places[0] == b->Data && file.Places[1] == a->Data);
	Check("Transfer: the bytes are in the blocks", b->Data[0] == 0x40 && b->Data[3] == 0x40 && a->Data[0] == 0x41
		&& a->Data[5] == 0x41);
	Check("Transfer: committed", in->Left() == 2 && out->Left() == 10);

	// The buffer has room for 2 more only: 1 is still the answer.
	file.Asked.clear();
	file.Places.clear();
	Check("Transfer: no more room", in->Transfer(&file, 10, &moved) == 1 && moved == 2 && file.Asked.size() == 1
		&& file.Asked[0] == 2 && file.Places[0] == a->Data + 6);
	Check("Transfer: a full buffer moves nothing", in->Transfer(&file, 10, &moved) == 1 && moved == 0 && file.Reads == 3);

	// Cursor 1 writes the buffer's bytes to the file; without a place for
	// the count nothing is reported.
	file.Asked.clear();
	file.Places.clear();
	Check("Transfer: cursor 1 writes", out->Transfer(&file, 5, nullptr) == 1 && file.Writes == 2 && file.Asked.size() == 2
		&& file.Asked[0] == 4 && file.Asked[1] == 1 && file.Places[0] == b->Data && file.Places[1] == a->Data);
	Check("Transfer: taken out", out->Left() == 7 && in->Left() == 5);

	// A short answer is followed by another call; an answer of 0 is the
	// end of the file (2), with what moved before it counted.
	file.Asked.clear();
	file.Answers = {3, 0};
	Check("Transfer: the end of the file", out->Transfer(&file, 7, &moved) == 2 && moved == 3 && file.Asked.size() == 2
		&& file.Asked[0] == 7 && file.Asked[1] == 4 && out->Left() == 4);
	// -1 is an error (0); the cursor remembers it.
	file.Answers = {-1};
	out->Error = 0;
	Check("Transfer: an error", out->Transfer(&file, 4, &moved) == 0 && moved == 0
		&& static_cast<unsigned>(out->Error) == 0x80040000u && out->Left() == 4);
	// Nothing asked for: the file is not called.
	file.Asked.clear();
	Check("Transfer: nothing asked for", out->Transfer(&file, 0, &moved) == 1 && moved == 0 && file.Asked.empty());

	// A real file: a memory file of 6 bytes read into the 8 bytes that
	// are free again (cursor 1 took 8 out): 4 go into b, 2 into a.
	char bytes[6] = {'a', 'b', 'c', 'd', 'e', 'f'};
	RAMFileClass memory(bytes, 6);
	memory.Open(FileAccessMode::Read);
	Check("Transfer: room again", in->Left() == 8 && in->Position == b->Data);
	Check("Transfer: from a memory file", in->Transfer(&memory, 6, &moved) == 1 && moved == 6 && in->Left() == 2);
	Check("Transfer: the file's bytes", b->Data[0] == 'a' && b->Data[3] == 'd' && a->Data[0] == 'e' && a->Data[1] == 'f');

	in->Close();
	out->Close();
	buffer->Destroy();
}

} // namespace

void operator delete(void * block) noexcept
{
	if (watching) {
		freed.Add(block);
	}
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	if (watching) {
		freed.Add(block);
	}
	std::free(block);
}

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size == 0 ? 1 : size);
	if (block == nullptr) {
		throw std::bad_alloc();
	}
	return block;
}

void * operator new(std::size_t size, std::nothrow_t const &) noexcept
{
	// A 32-bit process never gets 2 GB in one block.
	if (size >= 0x7FFFFFF0u) {
		return nullptr;
	}
	return std::malloc(size == 0 ? 1 : size);
}

int main()
{
	Game::AudioGetTimeCallback = &Clock;
	TestSound();
	TestFormat();
	TestCombine();
	TestItems();
	TestBuffer();
	TestTransfer();
	Game::AudioGetTimeCallback = nullptr;

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
