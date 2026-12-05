// AnimFile: the Deluxe Paint animation reader (wave 17b, lower range).
// Unreachable in gamemd (see movie/animfile.h).

#include "movie/animfile.h"

#include "file/fileclass.h"
#include "graphics/surface.h"
#include "runtime/fixes.h"

#include <cstddef>
#include <cstring>

static_assert(sizeof(AnimFile::FileHeader) == 0x80, "the header is read whole");
static_assert(sizeof(AnimFile::PageEntry) == 6, "the page table is read whole");

namespace {

// The page buffer's size, and the file offset of page 0.
constexpr int PageBufferSize = 0x10000;
constexpr int FirstPageOffset = 0xB00;

unsigned short Read16(unsigned char const * at)
{
	return static_cast<unsigned short>(at[0] | at[1] << 8);
}

} // namespace

// gamemd 0x426670 AnimFile::AnimFile()
AnimFile::AnimFile()
	: File(nullptr)
	, IsLoaded(false)
	, OpenedFile(false)
	, Surface(nullptr)
	, PageBuffer(nullptr)
	, CurrentFrame(-1)
	, CurrentPage(-1)
{
	// Only the palette (+0x50C) is cleared; here the other arrays too.
	std::memset(ColorCycles, 0, sizeof ColorCycles);
	std::memset(&Header, 0, sizeof Header);
	std::memset(FilePalette, 0, sizeof FilePalette);
	std::memset(Palette, 0, sizeof Palette);
	std::memset(Pages, 0, sizeof Pages);
}

// gamemd 0x4266D0 AnimFile::~AnimFile()
// gamemd 0x4272A0 AnimFile::~AnimFile() (deleting)
AnimFile::~AnimFile()
{
	// Close's body, inline (the slot is not called).
	AnimFile::Close();
}

// gamemd 0x426740 AnimFile::FirstPage() (?)
int AnimFile::FirstPage()
{
	return FirstPageOffset; // 0xB00
}

// gamemd 0x426750 AnimFile::Open(FileClass *) (?)
bool AnimFile::Open(FileClass * file)
{
	File = file; // +0x84
	if (file == nullptr) {
		return false;
	}
	if (!file->HasHandle()) { // slot 6
		file->Open(FileAccessMode::Read); // slot 7
		// Set whether or not the open worked.
		OpenedFile = true; // +0x89
	}
	return Load(); // 0x4267F0
}

// gamemd 0x426790 AnimFile::Close() (?)
void AnimFile::Close()
{
	if (OpenedFile) { // +0x89
		File->Close(); // slot 13
		OpenedFile = false;
	}
	File = nullptr; // +0x84
	delete Surface; // +0xE0C; slot 0 with 1
	Surface = nullptr;
	delete[] PageBuffer; // +0xE10; 0x7C8B3D
	PageBuffer = nullptr;
	IsLoaded = false; // +0x88
	// CurrentFrame and CurrentPage are kept: a file opened next starts
	// from the old frame, and a page read before with the same number is
	// taken as read already.
}

// gamemd 0x4267F0 AnimFile::Load() (?)
bool AnimFile::Load()
{
	if (IsLoaded || File == nullptr) {
		return IsLoaded;
	}
	IsLoaded = true;
	std::memset(&Header, 0, sizeof Header);
	File->ReadBytes(&Header, sizeof Header); // +0x8C; slot 9
	std::memset(ColorCycles, 0, sizeof ColorCycles);
	File->ReadBytes(ColorCycles, sizeof ColorCycles); // +0x04
	File->Seek(0, FileSeekMode::Current); // slot 10: stays put
	File->ReadBytes(FilePalette, sizeof FilePalette); // +0x10C (not cleared first)
	// Blue, green, red, unused in the file; red, green, blue here.
	for (int i = 0; i < 256; ++i) {
		Palette[i * 3] = FilePalette[i * 4 + 2];
		Palette[i * 3 + 1] = FilePalette[i * 4 + 1];
		Palette[i * 3 + 2] = FilePalette[i * 4];
	}
	std::memset(Pages, 0, sizeof Pages);
	File->ReadBytes(Pages, sizeof Pages); // +0x80C
	if (!IsValid()) { // 0x426990
		Close(); // slot 2
		return false;
	}
	// operator new (0x20 bytes): the BSurface constructor inline (vtable
	// 0x7E2070; the buffer by 0x43AD00).
	Surface = new BSurface(Header.Width, Header.Height, 1, nullptr);
	PageBuffer = new unsigned char[PageBufferSize](); // zeroed
	return IsLoaded;
}

// gamemd 0x426990 AnimFile::IsValid() const (?)
bool AnimFile::IsValid() const
{
	if (Header.Id != 0x2046504Cu // "LPF "
		|| Header.ContentType != 0x4D494E41u // "ANIM"
		|| Header.MaxPages != 0x100
		|| Header.RecordCount > 0xFFFFu
		|| Header.MaxRecordsPerPage > 0x100
		|| Header.PageTableOffset != 0x500
		|| Header.Width != 320
		|| Header.Height != 200
		|| Header.Compression > 1
		|| Header.BitmapType != 1
		|| Header.OtherRecordsPerFrame != 0
		|| Header.PixelType != 0) {
		return false;
	}
	if constexpr (Fixes::Enabled) {
		// FIX AnimPageCountBound: the executable walks PageCount entries
		// (up to 0xFFFF) and so reads past the 256 of the table (C++
		// cannot reproduce what follows it); this refuses more than 256.
		if (Header.PageCount > 256) {
			return false;
		}
	}
	for (int i = 0; i < Header.PageCount; ++i) { // unbounded
		if (Pages[i].RecordCount > 0x100) {
			return false;
		}
	}
	return true;
}

// gamemd 0x426A50 AnimFile::FrameCount() const (?)
int AnimFile::FrameCount() const
{
	int count = Header.FrameCount; // +0xCC
	if (Header.HasLastDelta != 0) { // +0xA6
		--count;
	}
	return count;
}

// gamemd 0x426A70 AnimFile::Width() const (?)
unsigned short AnimFile::Width() const
{
	return Header.Width; // +0xA0
}

// gamemd 0x426A80 AnimFile::Height() const (?)
unsigned short AnimFile::Height() const
{
	return Header.Height; // +0xA2
}

// gamemd 0x427290 AnimFile::GetPalette() (?)
unsigned char * AnimFile::GetPalette()
{
	return Palette; // +0x50C
}

// gamemd 0x426DD0 AnimFile::PageSize(int) const (?)
int AnimFile::PageSize(int page) const
{
	if constexpr (Fixes::Enabled) {
		// FIX AnimPageSizeBound: the executable reads a page outside the
		// table unchecked (C++ cannot reproduce what lies around it); this
		// answers 0 for it.
		if (page < 0 || page >= 256) {
			return 0;
		}
	}
	return Pages[page].ByteCount + 8 + Pages[page].RecordCount * 2;
}

// gamemd 0x426E00 AnimFile::LoadPage(int) (?)
bool AnimFile::LoadPage(int page)
{
	if (!IsLoaded) { // +0x88
		return false;
	}
	if (CurrentPage != page) { // +0xE18
		if constexpr (Fixes::Enabled) {
			// FIX AnimLoadPageBound: the executable takes a page outside
			// the table's size unchecked (C++ cannot reproduce what lies
			// around the table); this reads no such page.
			if (page < 0 || page >= 256) {
				return false;
			}
		}
		CurrentPage = page;
		File->Seek(page * 0x10000 + FirstPageOffset, FileSeekMode::Set); // slot 10
		int const size = PageSize(page); // inline
		int fits = size;
		if constexpr (Fixes::Enabled) {
			// FIX AnimPageBufferBound: the executable reads a page larger
			// than the buffer (up to 0x10206 bytes) whole, past the
			// buffer's end; this reads to the buffer's end, so the read
			// comes up short.
			fits = size < PageBufferSize ? size : PageBufferSize;
		}
		if (File->ReadBytes(PageBuffer, fits) != size) { // slot 9
			return false;
		}
	}
	return true;
}

namespace {

// Not a game function: LoadPage in line (defined after RecordData).
void ReadPageQuietly(AnimFile & anim, int page);

} // namespace

// gamemd 0x426E80 AnimFile::PageOfRecord(int) const (?)
int AnimFile::PageOfRecord(int record) const
{
	if (record < Header.FrameCount) { // +0xCC
		for (int i = 0; i < Header.PageCount; ++i) { // +0x92
			int const first = Pages[i].FirstRecord; // +0x80C
			if (first <= record && record < first + Pages[i].RecordCount) {
				return i;
			}
		}
	}
	return -1;
}

// gamemd 0x426ED0 AnimFile::RecordData(int) (?)
unsigned char * AnimFile::RecordData(int record)
{
	int const page = PageOfRecord(record); // in line
	// (The original's test of the page against -1 after the search never
	// fails.)
	if (page == -1) {
		return nullptr;
	}
	ReadPageQuietly(*this, page);
	unsigned char const * const sizes = PageBuffer + 8; // +0xE10
	int const index = record - Pages[page].FirstRecord;
	std::size_t offset = Pages[page].RecordCount * 2 + 8;
	for (int i = 0; i < index; ++i) {
		offset += Read16(sizes + i * 2);
	}
	return PageBuffer + offset + 2;
}

namespace {

// Not a game function: LoadPage in line as RecordData and RecordSize have
// it (the loaded flag asked, the read's answer not).
void ReadPageQuietly(AnimFile & anim, int page)
{
	if (anim.IsLoaded && anim.CurrentPage != page) { // +0x88, +0xE18
		anim.CurrentPage = page;
		anim.File->Seek(page * 0x10000 + FirstPageOffset, FileSeekMode::Set); // slot 10
		int const size = anim.PageSize(page);
		int fits = size;
		if constexpr (Fixes::Enabled) {
			// FIX AnimRecordPageBound: the executable reads a page larger
			// than the buffer whole, past the buffer's end (as LoadPage);
			// this reads to the buffer's end.
			fits = size < PageBufferSize ? size : PageBufferSize;
		}
		anim.File->ReadBytes(anim.PageBuffer, fits); // slot 9
	}
}

} // namespace

// gamemd 0x426FD0 AnimFile::RecordSize(int) (?)
unsigned AnimFile::RecordSize(int record)
{
	int const page = PageOfRecord(record); // in line
	if (page == -1) {
		return 0;
	}
	ReadPageQuietly(*this, page);
	int const index = record - Pages[page].FirstRecord;
	// (Negative never: the search took the record in. The original reads
	// the sizes up to the record's and keeps the last.)
	if (index < 0) {
		return 0;
	}
	unsigned size = Read16(PageBuffer + 8 + index * 2);
	if (size >= 2) {
		size -= 2;
	}
	return size;
}

// gamemd 0x426A90 AnimFile::GetFrame(int) (?)
BSurface * AnimFile::GetFrame(int frame)
{
	if (!IsLoaded) { // +0x88
		return nullptr;
	}
	if (CurrentFrame > frame) { // +0xE14
		// Going back starts over from a black picture, except from the
		// record after the last (RecordCount) to frame 0 when the file
		// has a valid last delta: that delta has made frame 0 already.
		bool const wraps = Header.HasLastDelta != 0 && Header.LastDeltaValid != 0
			&& static_cast<unsigned>(CurrentFrame) == Header.RecordCount && frame == 0;
		if (!wraps) {
			Surface->Fill(0); // slot 6
			CurrentFrame = -1;
		}
	}
	if (CurrentFrame == frame) {
		return Surface;
	}
	// The walk below steps one frame at a time, wrapping past FrameCount to
	// 0, so it reaches only 0 to FrameCount (or 0 alone when that is
	// below 0): for any other frame it walks forever.
	if constexpr (Fixes::Enabled) {
		// FIX AnimFrameUnreachable: the executable walks forever (the
		// game hangs) for a frame the walk never reaches; this answers the
		// surface as it is then.
		int const last = Header.FrameCount > 0 ? Header.FrameCount : 0;
		if (frame < 0 || frame > last) {
			return Surface;
		}
	}
	unsigned char * const pixels = static_cast<unsigned char *>(Surface->Lock(0, 0)); // slot 23
	int const height = Surface->GetHeight(); // slot 32
	int const width = Surface->GetWidth(); // slot 31
	int const bytes = height * width * Surface->GetBytesPerPixel(); // slot 28
	// The page holding record `record`, or -1.
	auto const findPage = [this](int record) {
		for (int i = 0; i < Header.PageCount; ++i) { // +0x92
			int const first = Pages[i].FirstRecord; // +0x80C
			if (first <= record && record < first + Pages[i].RecordCount) {
				return i;
			}
		}
		return -1;
	};
	do {
		int const next = ++CurrentFrame;
		if (next < Header.FrameCount) {
			int const page = findPage(next);
			if (page != -1) {
				// LoadPage inline, its answer not asked.
				if (IsLoaded && CurrentPage != page) {
					CurrentPage = page;
					File->Seek(page * 0x10000 + FirstPageOffset, FileSeekMode::Set); // slot 10
					int const size = PageSize(page);
					int fits = size;
					if constexpr (Fixes::Enabled) {
						// FIX AnimFramePageBound: the executable reads a page
						// larger than the buffer whole, past the buffer's end
						// (as LoadPage); this reads to the buffer's end.
						fits = size < PageBufferSize ? size : PageBufferSize;
					}
					File->ReadBytes(PageBuffer, fits); // slot 9
				}
				// The record: past the 8 bytes, the sizes and the records
				// before it, and its own first 2 bytes.
				unsigned char const * const sizes = PageBuffer + 8;
				int const index = next - Pages[page].FirstRecord;
				std::size_t offset = Pages[page].RecordCount * 2 + 8;
				for (int i = 0; i < index; ++i) {
					offset += Read16(sizes + i * 2);
				}
				offset += 2;
				// The original searches again for the page of CurrentFrame
				// (the same frame, so the same page, read already: its
				// reload and its PageSize call, 0x426DD0, never run) for the
				// record's size, less 2 when 2 or more.
				int size = Read16(sizes + index * 2);
				if (size >= 2) {
					size -= 2;
				}
				// (The original's null test of the record's address never
				// fails.)
				bool decode = true;
				if constexpr (Fixes::Enabled) {
					// FIX AnimRecordPastBuffer: the executable decodes a
					// record that runs past the page buffer (read unchecked);
					// this decodes no such record.
					decode = offset + size <= static_cast<std::size_t>(PageBufferSize);
				}
				if (decode) {
					DecodeFrame(PageBuffer + offset, size, pixels, bytes); // 0x4270D0
				}
			}
		}
		if (CurrentFrame > Header.FrameCount) { // +0xCC
			CurrentFrame = 0;
		}
		// Read as volatile: for a frame the walk never reaches the
		// executable spins here forever, with or without work in the laps.
	} while (*static_cast<int volatile *>(&CurrentFrame) != frame);
	Surface->Unlock(); // slot 24
	return Surface; // +0xE0C
}

// gamemd 0x4270D0 AnimFile::DecodeFrame(unsigned char const *, int, unsigned char *, unsigned) (?)
bool AnimFile::DecodeFrame(unsigned char const * data, int size, unsigned char * dest, unsigned destSize)
{
	if (size == 0) {
		return true;
	}
	int const length = size - 2;
	short const format = static_cast<short>(Read16(data));
	unsigned char const * const in = data + 2;
	if (length == 0) {
		return true;
	}
	if (format == 0) {
		// The whole picture, which must be exactly the surface's size.
		if (static_cast<unsigned>(length) != destSize) {
			return false;
		}
		std::memcpy(dest, in, destSize);
		return true;
	}
	if (format != 1 || length < 3 || in[length - 3] != 0x80 || in[length - 2] != 0 || in[length - 1] != 0) {
		return false;
	}
	// The executable reads the record and writes the picture unchecked,
	// until the end word (the trailer checked above ends a well-formed
	// stream).
	bool bounded = false;
	if constexpr (Fixes::Enabled) {
		// FIX AnimDecodeBound: the executable reads past the record and
		// writes past the picture when the stream says so (C++ cannot
		// reproduce what lies there); this stops the decode with false at
		// such an operation (what came before it stays).
		bounded = true;
	}
	std::size_t const end = static_cast<std::size_t>(length);
	std::size_t at = 0;
	std::size_t out = 0; // may pass destSize through skips
	auto const fits = [&](std::size_t count) { return !bounded || (out <= destSize && count <= destSize - out); };
	auto const readable = [&](std::size_t count) { return !bounded || (at <= end && count <= end - at); };
	for (;;) {
		if (!readable(1)) {
			return false;
		}
		signed char const op = static_cast<signed char>(in[at++]);
		if (op > 0) {
			// 1 to 0x7F: that many bytes from the record.
			std::size_t const count = static_cast<std::size_t>(op);
			if (!readable(count) || !fits(count)) {
				return false;
			}
			std::memcpy(dest + out, in + at, count);
			at += count;
			out += count;
		} else if (op == 0) {
			// 0, count, value: a run.
			if (!readable(2)) {
				return false;
			}
			std::size_t const count = in[at];
			unsigned char const value = in[at + 1];
			at += 2;
			if (!fits(count)) {
				return false;
			}
			std::memset(dest + out, value, count);
			out += count;
		} else if (static_cast<unsigned char>(op) != 0x80) {
			// 0x81 to 0xFF: skip op - 0x80 bytes.
			out += static_cast<unsigned char>(op) - 0x80u;
		} else {
			// 0x80, then a 16-bit word.
			if (!readable(2)) {
				return false;
			}
			unsigned const word = Read16(in + at);
			at += 2;
			if (static_cast<short>(word) > 0) {
				// 1 to 0x7FFF: skip.
				out += word;
			} else if (word == 0) {
				// The end.
				return true;
			} else if (word - 0x8000u >= 0x4000u) {
				// 0xC000 to 0xFFFF: a run of word - 0xC000, then the value.
				std::size_t const count = word - 0xC000u;
				if (!readable(1) || !fits(count)) {
					return false;
				}
				std::memset(dest + out, in[at++], count);
				out += count;
			} else {
				// 0x8000 to 0xBFFF: word - 0x8000 bytes from the record.
				std::size_t const count = word - 0x8000u;
				if (!readable(count) || !fits(count)) {
					return false;
				}
				std::memcpy(dest + out, in + at, count);
				at += count;
				out += count;
			}
		}
	}
}
