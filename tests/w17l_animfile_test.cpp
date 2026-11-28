// VERIFIES 0x426670
// VERIFIES 0x427270
// VERIFIES 0x4266D0
// VERIFIES 0x4272A0
// VERIFIES 0x426750
// VERIFIES 0x426790
// VERIFIES 0x4267F0
// VERIFIES 0x426990
// VERIFIES 0x426A50
// VERIFIES 0x426A70
// VERIFIES 0x426A80
// VERIFIES 0x427290
// VERIFIES 0x426DD0
// VERIFIES 0x426E00
// VERIFIES 0x426A90
// VERIFIES 0x4270D0
// The Deluxe Paint animation reader (wave 17b, lower range; unreachable in
// gamemd) over a small file built here in memory: two pages, a raw first
// frame, a delta with every kind of operation, and a last delta on the
// second page. Expected values by hand from the disassembly.
#include "file/ramfileclass.h"
#include "graphics/surface.h"
#include "movie/animfile.h"
#include "runtime/fixes.h"

#include <cstdio>
#include <cstring>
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

void CheckIs(char const * what, long long got, long long want)
{
	if (got != want) {
		std::printf("FAIL %s: %lld, want %lld\n", what, got, want);
		++failures;
	}
}

constexpr int Pixels = 320 * 200;

void Put16(std::vector<unsigned char> & file, std::size_t at, unsigned value)
{
	file[at] = static_cast<unsigned char>(value);
	file[at + 1] = static_cast<unsigned char>(value >> 8);
}

void Put32(std::vector<unsigned char> & file, std::size_t at, unsigned value)
{
	Put16(file, at, value & 0xFFFF);
	Put16(file, at + 2, value >> 16);
}

// Frame 0's picture.
unsigned char Pattern(int i)
{
	return static_cast<unsigned char>(i * 7);
}

// Record 1: skip 3, dump A1 A2, run 4 x B0, long skip 16, long dump C1 C2
// C3, long run 5 x D0, end.
std::vector<unsigned char> const Delta = {0x83, 0x02, 0xA1, 0xA2, 0x00, 0x04, 0xB0, 0x80, 0x10, 0x00, 0x80, 0x03,
	0x80, 0xC1, 0xC2, 0xC3, 0x80, 0x05, 0xC0, 0xD0, 0x80, 0x00, 0x00};
// Record 2 (the last delta, on page 1): pixels 0 to 9 to EE.
std::vector<unsigned char> const LastDelta = {0x00, 0x0A, 0xEE, 0x80, 0x00, 0x00};

// Writes a record (2 skipped bytes, the format, the data) at `at`; its size.
unsigned PutRecord(std::vector<unsigned char> & file, std::size_t at, unsigned format,
	std::vector<unsigned char> const & data)
{
	file[at] = 0x42;
	file[at + 1] = 0x00;
	Put16(file, at + 2, format);
	std::memcpy(file.data() + at + 4, data.data(), data.size());
	return static_cast<unsigned>(data.size() + 4);
}

std::vector<unsigned char> BuildFile()
{
	std::vector<unsigned char> file(0xB00 + 0x10000 + 0x40, 0);
	// The header.
	Put32(file, 0x00, 0x2046504C); // "LPF "
	Put16(file, 0x04, 0x100);
	Put16(file, 0x06, 2); // pages
	Put32(file, 0x08, 3); // records
	Put16(file, 0x0C, 0x100);
	Put16(file, 0x0E, 0x500);
	Put32(file, 0x10, 0x4D494E41); // "ANIM"
	Put16(file, 0x14, 320);
	Put16(file, 0x16, 200);
	file[0x1A] = 1; // a last delta
	file[0x1B] = 1; // valid
	file[0x1D] = 1;
	file[0x1F] = 1;
	Put32(file, 0x40, 3); // frames
	// The colour cycles.
	file[0x80] = 0x5A;
	// The palette: colour 5 is blue 1, green 2, red 3.
	file[0x100 + 5 * 4] = 1;
	file[0x100 + 5 * 4 + 1] = 2;
	file[0x100 + 5 * 4 + 2] = 3;
	file[0x100 + 5 * 4 + 3] = 9;
	// Page 0: records 0 (raw) and 1 (the delta).
	std::vector<unsigned char> raw(Pixels);
	for (int i = 0; i < Pixels; ++i) {
		raw[i] = Pattern(i);
	}
	std::size_t at = 0xB00 + 8 + 2 * 2;
	unsigned const size0 = PutRecord(file, at, 0, raw);
	unsigned const size1 = PutRecord(file, at + size0, 1, Delta);
	Put16(file, 0xB00 + 8, size0);
	Put16(file, 0xB00 + 10, size1);
	Put16(file, 0x500, 0);
	Put16(file, 0x502, 2);
	Put16(file, 0x504, size0 + size1);
	// Page 1: record 2.
	unsigned const size2 = PutRecord(file, 0x10B00 + 8 + 2, 1, LastDelta);
	Put16(file, 0x10B00 + 8, size2);
	Put16(file, 0x506, 2);
	Put16(file, 0x508, 1);
	Put16(file, 0x50A, size2);
	return file;
}

unsigned char const * PixelsOf(AnimFile & anim)
{
	return static_cast<unsigned char const *>(anim.Surface->Buffer.Block);
}

// Frame 1 drawn over `base`.
std::vector<unsigned char> WithDelta(std::vector<unsigned char> base)
{
	base[3] = 0xA1;
	base[4] = 0xA2;
	for (int i = 5; i < 9; ++i) {
		base[i] = 0xB0;
	}
	base[25] = 0xC1;
	base[26] = 0xC2;
	base[27] = 0xC3;
	for (int i = 28; i < 33; ++i) {
		base[i] = 0xD0;
	}
	return base;
}

bool Shows(AnimFile & anim, std::vector<unsigned char> const & picture)
{
	return std::memcmp(PixelsOf(anim), picture.data(), Pixels) == 0;
}

void Frames()
{
	std::vector<unsigned char> bytes = BuildFile();
	RAMFileClass file(bytes.data(), static_cast<int>(bytes.size()));
	AnimFile anim;
	Check("new: nothing", anim.File == nullptr && !anim.IsLoaded && !anim.OpenedFile && anim.Surface == nullptr
		&& anim.PageBuffer == nullptr && anim.CurrentFrame == -1 && anim.CurrentPage == -1);
	Check("new: no frame while nothing is loaded", anim.GetFrame(0) == nullptr && !anim.LoadPage(0));

	Check("open: read", anim.Open(&file));
	Check("open: the reader opened the file", file.HasHandle() && anim.OpenedFile && anim.IsLoaded && anim.File == &file);
	Check("open: a 320 x 200 surface, one byte a pixel", anim.Surface != nullptr && anim.Surface->GetWidth() == 320
		&& anim.Surface->GetHeight() == 200 && anim.Surface->GetBytesPerPixel() == 1 && anim.PageBuffer != nullptr);
	Check("open: the palette as red, green, blue", anim.Palette[15] == 3 && anim.Palette[16] == 2 && anim.Palette[17] == 1
		&& anim.GetPalette() == anim.Palette);
	Check("open: the colour cycles read", anim.ColorCycles[0] == 0x5A);
	CheckIs("frames: less the last delta", anim.FrameCount(), 2);
	Check("width and height", anim.Width() == 320 && anim.Height() == 200);
	CheckIs("page 0's size", anim.PageSize(0), Pixels + 4 + static_cast<int>(Delta.size()) + 4 + 8 + 4);
	CheckIs("page 1's size", anim.PageSize(1), static_cast<int>(LastDelta.size()) + 4 + 8 + 2);
	int const offset = file.Offset;
	Check("load again: loaded, nothing read", anim.Load() && file.Offset == offset);

	std::vector<unsigned char> frame0(Pixels);
	for (int i = 0; i < Pixels; ++i) {
		frame0[i] = Pattern(i);
	}
	std::vector<unsigned char> const frame1 = WithDelta(frame0);
	std::vector<unsigned char> frame2 = frame1;
	for (int i = 0; i < 10; ++i) {
		frame2[i] = 0xEE;
	}

	Check("frame 0: the raw picture", anim.GetFrame(0) == anim.Surface && Shows(anim, frame0));
	Check("frame 0: page 0, unlocked", anim.CurrentFrame == 0 && anim.CurrentPage == 0 && anim.Surface->LockLevel == 0);
	Check("frame 1: the delta over it", anim.GetFrame(1) == anim.Surface && Shows(anim, frame1) && anim.CurrentFrame == 1);
	Check("frame 2: the last delta, page 1", anim.GetFrame(2) == anim.Surface && Shows(anim, frame2)
		&& anim.CurrentFrame == 2 && anim.CurrentPage == 1);
	// Frame 3 is the header's count: reached, nothing decoded.
	Check("frame 3: nothing decoded", anim.GetFrame(3) == anim.Surface && Shows(anim, frame2) && anim.CurrentFrame == 3);
	// From the record count (3) back to 0 with a valid last delta: no
	// clearing, the walk wraps past 3 to 0 and decodes nothing.
	Check("back to 0 from the last delta: kept", anim.GetFrame(0) == anim.Surface && Shows(anim, frame2)
		&& anim.CurrentFrame == 0);
	Check("frame 1 over it: page 0 read again", anim.GetFrame(1) == anim.Surface && Shows(anim, WithDelta(frame2))
		&& anim.CurrentPage == 0);
	Check("back to 0 otherwise: cleared and decoded again", anim.GetFrame(0) == anim.Surface && Shows(anim, frame0)
		&& anim.CurrentFrame == 0);
	// The same frame: nothing.
	Check("the same frame", anim.GetFrame(0) == anim.Surface && anim.CurrentFrame == 0);
	// Frames the walk never reaches: the executable walks forever.
	if constexpr (Fixes::Enabled) {
		// FIX AnimFrameUnreachable
		Check("frame 7: left as it is", anim.GetFrame(7) == anim.Surface && Shows(anim, frame0)
			&& anim.CurrentFrame == 0 && anim.Surface->LockLevel == 0);
		std::vector<unsigned char> const black(Pixels, 0);
		Check("frame -5: cleared first, then left", anim.GetFrame(-5) == anim.Surface && Shows(anim, black)
			&& anim.CurrentFrame == -1);
	}

	// Without a valid last delta, back from 3 to 0 clears and decodes.
	anim.GetFrame(3);
	anim.Header.LastDeltaValid = 0;
	Check("no valid last delta: cleared, frame 0 again", anim.GetFrame(0) == anim.Surface && Shows(anim, frame0));
	anim.Header.LastDeltaValid = 1;

	// LoadPage.
	Check("load page 1", anim.LoadPage(1) && anim.CurrentPage == 1 && anim.PageBuffer[8] == static_cast<int>(LastDelta.size()) + 4);
	int const at = file.Offset;
	Check("load page 1 again: nothing read", anim.LoadPage(1) && file.Offset == at);
	anim.Pages[2] = AnimFile::PageEntry{3, 0, 100};
	Check("page 2: past the file's end, short", !anim.LoadPage(2) && anim.CurrentPage == 2);
	// A page outside the table: the executable reads around the table.
	if constexpr (Fixes::Enabled) {
		// FIX AnimLoadPageBound, FIX AnimPageSizeBound
		Check("page 300: outside the table", !anim.LoadPage(300) && anim.PageSize(300) == 0 && anim.CurrentPage == 2);
	}
	anim.Pages[2] = AnimFile::PageEntry{0, 0, 0};

	anim.Close();
	Check("close: the file it opened closed", !file.HasHandle() && !anim.OpenedFile && anim.File == nullptr);
	Check("close: surface and buffer freed", anim.Surface == nullptr && anim.PageBuffer == nullptr && !anim.IsLoaded);
	Check("close: frame and page kept", anim.CurrentFrame == 0 && anim.CurrentPage == 2);

	// A file open already stays open.
	file.Open(FileAccessMode::Read);
	Check("open file: read", anim.Open(&file) && !anim.OpenedFile);
	anim.Close();
	Check("open file: left open", file.HasHandle());
	file.Close();

	// The destructor closes what it opened.
	{
		AnimFile * dying = new AnimFile;
		dying->Open(&file);
		Check("before delete: open", file.HasHandle());
		delete dying;
		Check("after delete: closed", !file.HasHandle());
	}

	// A file the reader refuses: closed again.
	bytes[0] = 'X';
	AnimFile refused;
	Check("refused: false", !refused.Open(&file));
	Check("refused: closed again", !file.HasHandle() && refused.File == nullptr && refused.Surface == nullptr
		&& !refused.IsLoaded && !refused.OpenedFile);
	Check("no file: false", !refused.Open(nullptr) && refused.File == nullptr);
}

void Validity()
{
	std::vector<unsigned char> bytes = BuildFile();
	RAMFileClass file(bytes.data(), static_cast<int>(bytes.size()));
	AnimFile anim;
	Check("valid file", anim.Open(&file) && anim.IsValid());
	AnimFile::FileHeader const good = anim.Header;
	auto refused = [&](char const * what, auto change) {
		anim.Header = good;
		change(anim.Header);
		Check(what, !anim.IsValid());
	};
	refused("id", [](AnimFile::FileHeader & h) { h.Id = 0x2046504D; });
	refused("content", [](AnimFile::FileHeader & h) { h.ContentType = 0; });
	refused("max pages", [](AnimFile::FileHeader & h) { h.MaxPages = 0xFF; });
	refused("records", [](AnimFile::FileHeader & h) { h.RecordCount = 0x10000; });
	refused("records per page", [](AnimFile::FileHeader & h) { h.MaxRecordsPerPage = 0x101; });
	refused("table offset", [](AnimFile::FileHeader & h) { h.PageTableOffset = 0x501; });
	refused("width", [](AnimFile::FileHeader & h) { h.Width = 640; });
	refused("height", [](AnimFile::FileHeader & h) { h.Height = 480; });
	refused("compression", [](AnimFile::FileHeader & h) { h.Compression = 2; });
	refused("bitmap type", [](AnimFile::FileHeader & h) { h.BitmapType = 0; });
	refused("other records", [](AnimFile::FileHeader & h) { h.OtherRecordsPerFrame = 1; });
	refused("pixel type", [](AnimFile::FileHeader & h) { h.PixelType = 1; });
	// More pages than the table: the executable walks past it.
	if constexpr (Fixes::Enabled) {
		// FIX AnimPageCountBound
		refused("more pages than the table", [](AnimFile::FileHeader & h) { h.PageCount = 257; });
	}
	anim.Header = good;
	anim.Header.RecordCount = 0xFFFF;
	anim.Header.MaxRecordsPerPage = 0x100;
	anim.Header.Compression = 0;
	Check("limits taken", anim.IsValid());
	anim.Header = good;
	anim.Pages[1].RecordCount = 0x101;
	Check("a page of 0x101 records", !anim.IsValid());
	anim.Pages[1].RecordCount = 0x100;
	Check("a page of 0x100 records", anim.IsValid());
	anim.Header.PageCount = 0;
	anim.Pages[1].RecordCount = 0x101;
	Check("no pages: the table not read", anim.IsValid());
	anim.Header.HasLastDelta = 0;
	CheckIs("no last delta: the header's count", anim.FrameCount(), 3);
	anim.Close();
}

void Decoding()
{
	AnimFile anim;
	unsigned char dest[16];
	auto reset = [&]() { std::memset(dest, 0x11, sizeof dest); };
	std::vector<unsigned char> data;
	auto run = [&](std::vector<unsigned char> const & record, int size = -1) {
		data = record;
		return anim.DecodeFrame(data.data(), size < 0 ? static_cast<int>(data.size()) : size, dest, sizeof dest);
	};

	reset();
	Check("size 0: nothing to do", run({0x05, 0x00}, 0) && dest[0] == 0x11);
	Check("size 2: nothing to do", run({0x05, 0x00}) && dest[0] == 0x11);
	std::vector<unsigned char> raw = {0x00, 0x00};
	for (int i = 0; i < 16; ++i) {
		raw.push_back(static_cast<unsigned char>(0x40 + i));
	}
	Check("raw: the whole picture", run(raw) && dest[0] == 0x40 && dest[15] == 0x4F);
	reset();
	raw.pop_back();
	Check("raw: a size not the picture's", !run(raw) && dest[0] == 0x11);
	Check("format 2: refused", !run({0x02, 0x00, 0x01, 0x55, 0x80, 0x00, 0x00}) && dest[0] == 0x11);
	Check("no end mark: refused", !run({0x01, 0x00, 0x01, 0x55, 0x80, 0x00, 0x01}) && dest[0] == 0x11);
	Check("shorter than the end mark: refused", !run({0x01, 0x00, 0x00, 0x00}));
	Check("the end mark alone", run({0x01, 0x00, 0x80, 0x00, 0x00}) && dest[0] == 0x11);

	// Every operation.
	reset();
	Check("operations", run({0x01, 0x00, 0x82, 0x01, 0x21, 0x00, 0x02, 0x22, 0x80, 0x01, 0x00, 0x80, 0x02, 0x80, 0x23,
		0x24, 0x80, 0x03, 0xC0, 0x25, 0x80, 0x00, 0x00, 0x99}, 23));
	unsigned char const want[16] = {0x11, 0x11, 0x21, 0x22, 0x22, 0x11, 0x23, 0x24, 0x25, 0x25, 0x25, 0x11, 0x11, 0x11,
		0x11, 0x11};
	Check("operations: skip, dump, run, long skip, long dump, long run", std::memcmp(dest, want, 16) == 0);
	// The end mark checked at the record's end, the stream may stop before.
	reset();
	Check("stops at the first end", run({0x01, 0x00, 0x80, 0x00, 0x00, 0x01, 0x77, 0x80, 0x00, 0x00}) && dest[0] == 0x11);

	// Writes past the picture and reads past the record: the executable
	// writes and reads on.
	if constexpr (Fixes::Enabled) {
		// FIX AnimDecodeBound
		reset();
		Check("a run past the end: refused", !run({0x01, 0x00, 0x8F, 0x00, 0x02, 0x33, 0x80, 0x00, 0x00}));
		Check("a run past the end: nothing written", dest[15] == 0x11);
		reset();
		Check("a dump that fits, then one past the end", !run({0x01, 0x00, 0x01, 0x44, 0x80, 0x10, 0x00, 0x01, 0x45,
			0x80, 0x00, 0x00}) && dest[0] == 0x44);
		reset();
		Check("a long run past the end", !run({0x01, 0x00, 0x80, 0x11, 0xC0, 0x55, 0x80, 0x00, 0x00})
			&& dest[0] == 0x11);
		// A dump longer than the record: refused.
		Check("a dump past the record", !run({0x01, 0x00, 0x05, 0x01, 0x80, 0x00, 0x00}));
	}
}

void Base()
{
	Animate * bare = new Animate;
	Check("Animate: 0 everywhere", !bare->Open(nullptr) && bare->GetFrame(3) == nullptr && bare->GetPalette() == nullptr
		&& bare->FrameCount() == 0 && bare->Width() == 0 && bare->Height() == 0);
	bare->Close();
	delete bare;
	Animate * derived = new AnimFile;
	Check("through the base: AnimFile's slots", derived->Width() == 0 && derived->GetFrame(0) == nullptr);
	delete derived;
}

} // namespace

int main()
{
	Frames();
	Validity();
	Decoding();
	Base();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
