// The VQA library's codebook and palette readers that ReadFrame and
// ReadFrameChunks call for the CBFZ / CBP0 / CBPZ / CPLZ chunks (wave 27,
// w27b24), on a handle made here with a recorder stream handler (command
// 5 reads; the answer 0 means the read worked). Expected values by hand
// from the disassembly:
// - 0x7C1D90 a compressed codebook is read to the end of the codebook
//   buffer (CodebookSize - the even size), the node marked 0xA with that
//   offset, made current and the load moved to Next, the parts counter
//   zeroed; header versions below 3 get 0x80 after the chunk (at the
//   offset + size + 1). A failed read answers -4 and changes nothing.
// - 0x7C1E10 a codebook in parts: the expected size is taken from the CINF
//   table (the first entry whose frame word, zero-extended, is above
//   LoadFrame, signed; 0 past the last) only when CodebookParts is 0 and
//   nothing was read yet; each part is read (its even size) at Data +
//   the bytes read so far, which grow by the odd size; with CodebookParts
//   the codebook is whole at that many parts, without it when the bytes
//   equal the expected size (fewer -1, more -4, the counters already
//   moved); whole: Size the bytes, Offset 0, Flags 8, counters 0, current,
//   load moved on.
// - 0x7C1F30 a compressed codebook in parts: on the first part the
//   expected size (parts * the even size + the even parts, or CINF's)
//   and the node's Offset (CodebookSize - expected, 0 with AllocFlags bit
//   1) are set; each part read at Data + Offset + the bytes so far;
//   whole: Flags 0xA, counters 0, current, load moved on, Offset kept,
//   0x80 at Data[expected + Offset + 1] below header version 3.
// - 0x7C20B0 a compressed palette is read to the end of FrameLoad's
//   palette room (PaletteRoom - the even size), Flags | 8, PaletteOffset
//   and PaletteSize (the odd size) set, 0x80 after it below version 3;
//   with GroupCount 1 it is unpacked at once (LCW from Palette + offset to
//   Palette, at most PaletteRoom), Flags & ~8, PaletteSize the unpacked
//   count, and the handle takes it (Palette bytes, PaletteSize,
//   DrawFlags2 | 1). A failed read answers -4.
// VERIFIES 0x7C1D90
// VERIFIES 0x7C1E10
// VERIFIES 0x7C1F30
// VERIFIES 0x7C20B0
#include "movie/vqalibrary.h"

#include <cstdio>
#include <cstring>
#include <memory>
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

struct StreamCall
{
	VQAHandle * Handle;
	int Command;
	void * Buffer;
	int Size;
};
std::vector<StreamCall> Calls;
int StreamAnswer = 0;
// Bytes a read puts in its buffer (when not empty).
std::vector<unsigned char> ReadBytes;

int RecordStream(VQAHandle * handle, int command, void * buffer, int size)
{
	Calls.push_back(StreamCall{handle, command, buffer, size});
	if (StreamAnswer == 0 && command == 5 && !ReadBytes.empty()) {
		std::memcpy(buffer, ReadBytes.data(), ReadBytes.size() < static_cast<std::size_t>(size) ? ReadBytes.size() : static_cast<std::size_t>(size));
	}
	return StreamAnswer;
}

bool IsRead(std::size_t at, VQAHandle * handle, void const * buffer, int size)
{
	return Calls.size() > at && Calls[at].Handle == handle && Calls[at].Command == 5 && Calls[at].Buffer == buffer
		&& Calls[at].Size == size;
}

// The CINF table: 6-byte entries (frame word, size dword).
std::vector<unsigned char> CodebookInfo(std::vector<std::pair<unsigned, int>> const & entries)
{
	std::vector<unsigned char> bytes;
	for (auto const & [frame, size] : entries) {
		unsigned short const word = static_cast<unsigned short>(frame);
		unsigned char raw[6];
		std::memcpy(raw, &word, 2);
		std::memcpy(raw + 2, &size, 4);
		bytes.insert(bytes.end(), raw, raw + 6);
	}
	return bytes;
}

// A handle with two codebook nodes A -> B, a 100-byte codebook buffer
// (and the 4 bytes the allocator adds) and a recorder stream.
struct Stage
{
	std::unique_ptr<VQAHandle> Owned = std::make_unique<VQAHandle>();
	VQAHandle & H = *Owned;
	unsigned char DataA[128] = {};
	unsigned char DataB[128] = {};
	VQACodebookNode A;
	VQACodebookNode B;
	std::vector<unsigned char> Info;

	Stage()
	{
		Calls.clear();
		StreamAnswer = 0;
		ReadBytes.clear();
		A.Data = DataA;
		A.Next = &B;
		A.Flags = 0x40;
		A.Offset = -5;
		A.Size = -6;
		B.Data = DataB;
		B.Next = &A;
		H.Config.StreamHandler = RecordStream;
		H.CodebookSize = 100;
		H.CodebookLoad = &A;
		H.CodebookCurrent = &B;
		H.HeaderVersion = 2;
		Info = CodebookInfo({{0, 50}, {5, 30}, {9, 77}, {0x8000, 61}});
		H.CodebookInfo = Info.data();
		H.CodebookInfoCount = 4;
		H.LoadFrame = 5;
	}
	bool Moved() const
	{
		return H.CodebookCurrent == &A && H.CodebookLoad == &B;
	}
	bool Unmoved() const
	{
		return H.CodebookCurrent == &B && H.CodebookLoad == &A;
	}
};

void TestCodebookCompressed()
{
	{
		Stage s;
		s.H.CodebookPartsRead = 7;
		std::memset(s.DataA, 0x11, sizeof s.DataA);
		Check("CBFZ: -1", VQA::ReadCodebookCompressed(&s.H, 11) == -1);
		Check("CBFZ: one read of the even size at the buffer's end", Calls.size() == 1 && IsRead(0, &s.H, s.DataA + 88, 12));
		Check("CBFZ: node 0xA at offset 88", s.A.Flags == 0xA && s.A.Offset == 88 && s.A.Size == -6);
		Check("CBFZ: current, load moved on, parts counter 0", s.Moved() && s.H.CodebookPartsRead == 0);
		Check("CBFZ: version 2 marks offset + size + 1", s.DataA[100] == 0x80 && s.DataA[99] == 0x11 && s.DataA[101] == 0x11);
	}
	{
		Stage s;
		std::memset(s.DataA, 0x11, sizeof s.DataA);
		Check("CBFZ even: -1", VQA::ReadCodebookCompressed(&s.H, 20) == -1);
		Check("CBFZ even: read at 80", IsRead(0, &s.H, s.DataA + 80, 20) && s.A.Offset == 80);
		Check("CBFZ even: the mark after the padding byte", s.DataA[101] == 0x80 && s.DataA[100] == 0x11);
	}
	{
		Stage s;
		s.H.HeaderVersion = 3;
		std::memset(s.DataA, 0x11, sizeof s.DataA);
		Check("CBFZ v3: -1", VQA::ReadCodebookCompressed(&s.H, 11) == -1);
		bool clean = true;
		for (unsigned char const byte : s.DataA) {
			clean = clean && byte == 0x11;
		}
		Check("CBFZ v3: no mark", clean && s.Moved());
	}
	{
		Stage s;
		s.H.CodebookPartsRead = 7;
		StreamAnswer = 1;
		Check("CBFZ failed read: -4", VQA::ReadCodebookCompressed(&s.H, 11) == -4);
		Check("CBFZ failed read: nothing changed", IsRead(0, &s.H, s.DataA + 88, 12) && s.A.Flags == 0x40 && s.A.Offset == -5
			&& s.Unmoved() && s.H.CodebookPartsRead == 7 && s.DataA[100] == 0);
	}
}

void TestCodebookPart()
{
	{
		// CINF: LoadFrame 5 takes the entry of frame 9 (77 bytes).
		Stage s;
		Check("CBP0 1: -1", VQA::ReadCodebookPart(&s.H, 41) == -1);
		Check("CBP0 1: expected from CINF", s.H.CodebookExpected == 77);
		Check("CBP0 1: read the even size at Data", IsRead(0, &s.H, s.DataA, 42));
		Check("CBP0 1: counters", s.H.CodebookBytesRead == 41 && s.H.CodebookPartsRead == 1 && s.Unmoved());
		s.H.LoadFrame = -1; // not looked at again
		Check("CBP0 2: -1", VQA::ReadCodebookPart(&s.H, 36) == -1);
		Check("CBP0 2: read at the odd byte count", IsRead(1, &s.H, s.DataA + 41, 36));
		Check("CBP0 2: expected kept", s.H.CodebookExpected == 77);
		Check("CBP0 2: whole", s.A.Size == 77 && s.A.Offset == 0 && s.A.Flags == 8 && s.Moved()
			&& s.H.CodebookBytesRead == 0 && s.H.CodebookPartsRead == 0);
	}
	{
		// LoadFrame -1: the first entry (frame 0 > -1, signed).
		Stage s;
		s.H.LoadFrame = -1;
		Check("CBP0 frame -1: first entry", VQA::ReadCodebookPart(&s.H, 10) == -1 && s.H.CodebookExpected == 50);
	}
	{
		// The frame word is zero-extended: 0x8000 is above 100.
		Stage s;
		s.H.LoadFrame = 100;
		Check("CBP0 word 0x8000: above 100", VQA::ReadCodebookPart(&s.H, 10) == -1 && s.H.CodebookExpected == 61);
	}
	{
		// Past the last entry: 0 expected, any part is too much.
		Stage s;
		s.H.LoadFrame = 0x8000;
		Check("CBP0 past the last: -4", VQA::ReadCodebookPart(&s.H, 4) == -4);
		Check("CBP0 past the last: expected 0, counters moved", s.H.CodebookExpected == 0 && s.H.CodebookBytesRead == 4
			&& s.H.CodebookPartsRead == 1 && s.Unmoved() && s.A.Flags == 0x40);
	}
	{
		// Too much: -4 with the counters moved (the stale expected size
		// taken from CINF again: nothing read yet).
		Stage s;
		s.H.CodebookExpected = 999;
		Check("CBP0 overshoot: -4", VQA::ReadCodebookPart(&s.H, 78) == -4);
		Check("CBP0 overshoot: counters moved", s.H.CodebookExpected == 77 && s.H.CodebookBytesRead == 78 && s.H.CodebookPartsRead == 1 && s.Unmoved());
	}
	{
		// A failed read: -4, the expected size already taken.
		Stage s;
		StreamAnswer = 1;
		Check("CBP0 failed read: -4", VQA::ReadCodebookPart(&s.H, 41) == -4);
		Check("CBP0 failed read: expected set, counters not", s.H.CodebookExpected == 77 && s.H.CodebookBytesRead == 0
			&& s.H.CodebookPartsRead == 0);
	}
	{
		// CodebookParts 3: three parts, the sizes not compared, CINF not read.
		Stage s;
		s.H.CodebookParts = 3;
		s.H.CodebookExpected = -9;
		Check("CBP0 parts 1", VQA::ReadCodebookPart(&s.H, 9) == -1 && IsRead(0, &s.H, s.DataA, 10));
		Check("CBP0 parts 2", VQA::ReadCodebookPart(&s.H, 9) == -1 && IsRead(1, &s.H, s.DataA + 9, 10) && s.Unmoved());
		Check("CBP0 parts 3", VQA::ReadCodebookPart(&s.H, 30) == -1 && IsRead(2, &s.H, s.DataA + 18, 30));
		Check("CBP0 parts: whole at 3", s.H.CodebookExpected == -9 && s.A.Size == 48 && s.A.Flags == 8 && s.A.Offset == 0
			&& s.Moved() && s.H.CodebookPartsRead == 0 && s.H.CodebookBytesRead == 0);
	}
	{
		// Bytes already read, CodebookParts 0: CINF not read again.
		Stage s;
		s.H.CodebookBytesRead = 10;
		s.H.CodebookExpected = 30;
		Check("CBP0 later part: -1", VQA::ReadCodebookPart(&s.H, 6) == -1 && s.H.CodebookExpected == 30
			&& IsRead(0, &s.H, s.DataA + 10, 6) && s.H.CodebookBytesRead == 16);
	}
}

void TestCodebookPartCompressed()
{
	{
		// CINF: 77 bytes expected (LoadFrame 5), unpacked in place (AllocFlags 2: bit 1 clear).
		Stage s;
		s.H.AllocFlags = 2;
		std::memset(s.DataA, 0x11, sizeof s.DataA);
		Check("CBPZ 1: -1", VQA::ReadCodebookPartCompressed(&s.H, 41) == -1);
		Check("CBPZ 1: expected and offset", s.H.CodebookExpected == 77 && s.A.Offset == 23);
		Check("CBPZ 1: read at Data + offset", IsRead(0, &s.H, s.DataA + 23, 42));
		Check("CBPZ 1: counters", s.H.CodebookBytesRead == 41 && s.H.CodebookPartsRead == 1 && s.Unmoved() && s.A.Flags == 0x40);
		Check("CBPZ 2: -1", VQA::ReadCodebookPartCompressed(&s.H, 36) == -1);
		Check("CBPZ 2: read at Data + offset + 41", IsRead(1, &s.H, s.DataA + 64, 36) && s.A.Offset == 23);
		Check("CBPZ 2: whole", s.A.Flags == 0xA && s.A.Size == -6 && s.Moved() && s.H.CodebookBytesRead == 0
			&& s.H.CodebookPartsRead == 0 && s.H.CodebookExpected == 77);
		Check("CBPZ 2: 0x80 at expected + offset + 1", s.DataA[101] == 0x80 && s.DataA[100] == 0x11 && s.DataA[102] == 0x11);
	}
	{
		// CodebookParts 3: expected 3 * 16 + 4 (the parts made even), the
		// shared codebook (AllocFlags 1): offset 0.
		Stage s;
		s.H.CodebookParts = 3;
		s.H.AllocFlags = 3;
		std::memset(s.DataA, 0x11, sizeof s.DataA);
		Check("CBPZ parts 1", VQA::ReadCodebookPartCompressed(&s.H, 15) == -1 && IsRead(0, &s.H, s.DataA, 16));
		Check("CBPZ parts 1: expected 52, offset 0", s.H.CodebookExpected == 52 && s.A.Offset == 0);
		Check("CBPZ parts 2", VQA::ReadCodebookPartCompressed(&s.H, 9) == -1 && IsRead(1, &s.H, s.DataA + 15, 10)
			&& s.H.CodebookExpected == 52 && s.Unmoved());
		Check("CBPZ parts 3: whole at 3, sizes not compared", VQA::ReadCodebookPartCompressed(&s.H, 1) == -1
			&& IsRead(2, &s.H, s.DataA + 24, 2) && s.Moved() && s.A.Flags == 0xA && s.H.CodebookPartsRead == 0
			&& s.H.CodebookBytesRead == 0);
		Check("CBPZ parts: 0x80 at 53", s.DataA[53] == 0x80 && s.DataA[52] == 0x11 && s.DataA[54] == 0x11);
	}
	{
		// Version 3: no mark; parts 2 makes 2 * 12 + 2.
		Stage s;
		s.H.CodebookParts = 2;
		s.H.HeaderVersion = 3;
		std::memset(s.DataA, 0x11, sizeof s.DataA);
		Check("CBPZ v3 1", VQA::ReadCodebookPartCompressed(&s.H, 12) == -1 && s.H.CodebookExpected == 26 && s.A.Offset == 74
			&& IsRead(0, &s.H, s.DataA + 74, 12));
		Check("CBPZ v3 2", VQA::ReadCodebookPartCompressed(&s.H, 12) == -1 && IsRead(1, &s.H, s.DataA + 86, 12) && s.Moved());
		bool clean = true;
		for (unsigned char const byte : s.DataA) {
			clean = clean && byte == 0x11;
		}
		Check("CBPZ v3: no mark", clean);
	}
	{
		// Too much: -4 with the counters moved; too little: -1.
		Stage s;
		s.H.LoadFrame = 0; // the entry of frame 5: 30 bytes
		Check("CBPZ short: -1", VQA::ReadCodebookPartCompressed(&s.H, 20) == -1 && s.H.CodebookExpected == 30 && s.A.Offset == 70);
		Check("CBPZ overshoot: -4", VQA::ReadCodebookPartCompressed(&s.H, 11) == -4);
		Check("CBPZ overshoot: counters moved", s.H.CodebookBytesRead == 31 && s.H.CodebookPartsRead == 2 && s.Unmoved()
			&& s.A.Flags == 0x40);
	}
	{
		// A failed read: -4, expected and offset already set.
		Stage s;
		StreamAnswer = 1;
		Check("CBPZ failed read: -4", VQA::ReadCodebookPartCompressed(&s.H, 41) == -4);
		Check("CBPZ failed read: expected and offset set, counters not", s.H.CodebookExpected == 77 && s.A.Offset == 23
			&& s.H.CodebookBytesRead == 0 && s.H.CodebookPartsRead == 0 && s.Unmoved());
	}
	{
		// Bytes already read: neither expected nor offset taken again.
		Stage s;
		s.H.CodebookBytesRead = 4;
		s.H.CodebookExpected = 10;
		s.A.Offset = 7;
		Check("CBPZ later part: -1", VQA::ReadCodebookPartCompressed(&s.H, 6) == -1 && s.H.CodebookExpected == 10
			&& s.A.Offset == 7 && IsRead(0, &s.H, s.DataA + 11, 6) && s.Moved());
	}
}

struct PaletteStage
{
	std::unique_ptr<VQAHandle> Owned = std::make_unique<VQAHandle>();
	VQAHandle & H = *Owned;
	unsigned char Palette[0x304] = {};
	VQAFrameNode Node;

	PaletteStage()
	{
		Calls.clear();
		StreamAnswer = 0;
		ReadBytes.clear();
		std::memset(Palette, 0x11, sizeof Palette);
		Node.Palette = Palette;
		Node.Flags = 0x41;
		Node.PaletteOffset = -3;
		Node.PaletteSize = -4;
		H.Config.StreamHandler = RecordStream;
		H.FrameLoad = &Node;
		H.PaletteRoom = 0x300;
		H.HeaderVersion = 2;
		H.GroupCount = 2;
		H.DrawFlags2 = 0x10;
		H.PaletteSize = 55;
		std::memset(H.Palette, 0xEE, sizeof H.Palette);
	}
};

void TestPaletteCompressed()
{
	{
		PaletteStage s;
		Check("CPLZ: -1", VQA::ReadPaletteCompressed(&s.H, 7) == -1);
		Check("CPLZ: read the even size at the room's end", Calls.size() == 1 && IsRead(0, &s.H, s.Palette + 0x2F8, 8));
		Check("CPLZ: flags | 8, offset, the odd size", s.Node.Flags == 0x49 && s.Node.PaletteOffset == 0x2F8 && s.Node.PaletteSize == 7);
		Check("CPLZ: version 2 marks offset + size + 1", s.Palette[0x300] == 0x80 && s.Palette[0x2FF] == 0x11 && s.Palette[0x301] == 0x11);
		Check("CPLZ: GroupCount 2, the handle untouched", s.H.PaletteSize == 55 && s.H.DrawFlags2 == 0x10 && s.H.Palette[0] == 0xEE);
	}
	{
		PaletteStage s;
		s.H.HeaderVersion = 3;
		s.H.PaletteRoom = 0x200;
		Check("CPLZ v3: -1", VQA::ReadPaletteCompressed(&s.H, 10) == -1 && IsRead(0, &s.H, s.Palette + 0x1F6, 10));
		Check("CPLZ v3: no mark", s.Palette[0x201] == 0x11 && s.Palette[0x200] == 0x11 && s.Node.PaletteSize == 10);
	}
	{
		PaletteStage s;
		StreamAnswer = 1;
		Check("CPLZ failed read: -4", VQA::ReadPaletteCompressed(&s.H, 7) == -4);
		Check("CPLZ failed read: nothing changed", s.Node.Flags == 0x41 && s.Node.PaletteOffset == -3 && s.Node.PaletteSize == -4
			&& s.Palette[0x300] == 0x11);
	}
	{
		// GroupCount 1: unpacked at once. The chunk (7 bytes, read as 8):
		// four literal bytes, a fill of 5 (0xFE count 5 of 0x2A) and the
		// end: 9 bytes unpacked into the room's start.
		PaletteStage s;
		s.H.GroupCount = 1;
		s.Node.Flags = 0x4;
		ReadBytes = {0x84, 1, 2, 3, 4, 0xFE, 5, 0, 0x2A, 0x80};
		Check("CPLZ unpacked: -1", VQA::ReadPaletteCompressed(&s.H, 10) == -1 && IsRead(0, &s.H, s.Palette + 0x2F6, 10));
		unsigned char const unpacked[9] = {1, 2, 3, 4, 0x2A, 0x2A, 0x2A, 0x2A, 0x2A};
		Check("CPLZ unpacked: version 2 mark", s.Palette[0x301] == 0x80);
		Check("CPLZ unpacked: into the room's start", std::memcmp(s.Palette, unpacked, 9) == 0 && s.Palette[9] == 0x11);
		Check("CPLZ unpacked: flags & ~8, the unpacked size, offset kept", s.Node.Flags == 0x4 && s.Node.PaletteSize == 9
			&& s.Node.PaletteOffset == 0x2F6);
		Check("CPLZ unpacked: the handle takes it", std::memcmp(s.H.Palette, unpacked, 9) == 0 && s.H.Palette[9] == 0xEE
			&& s.H.PaletteSize == 9 && s.H.DrawFlags2 == 0x11);
	}
}

} // namespace

int main()
{
	TestCodebookCompressed();
	TestCodebookPart();
	TestCodebookPartCompressed();
	TestPaletteCompressed();
	if (failures == 0) {
		std::printf("w27b24 vqaload: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
