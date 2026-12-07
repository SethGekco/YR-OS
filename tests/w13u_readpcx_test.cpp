// Read_PCX_File (wave 13b, upper range): the header gate, the three
// unpacking ways (three planes into 16-bit pixels, a picture whose line is
// the width at once, any other line by line), the run counts, the bounds
// the original lacks, the read-ahead's refills (and the extra look past a
// line that ended at the width), a caller's buffer, the palette and what
// is done to the file. The file is a test subclass of CCFileClass that
// serves bytes from memory and records the calls. Expected values by hand
// from the disassembly.
// VERIFIES 0x630310
#include "drawing/drawing.h"
#include "file/ccfileclass.h"
#include "graphics/readpcx.h"
#include "graphics/surface.h"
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

struct MemFile : CCFileClass
{
	bool Exists(bool) override { return Present; }
	bool Open(FileAccessMode access) override
	{
		++Opens;
		OpenedFor = access;
		IsOpen = true;
		return true;
	}
	int ReadBytes(void * buffer, int count) override
	{
		++Reads;
		int const left = static_cast<int>(Bytes.size()) - Position;
		int const n = count < left ? count : (left > 0 ? left : 0);
		if (n > 0) {
			std::memcpy(buffer, Bytes.data() + Position, static_cast<std::size_t>(n));
		}
		Position += n;
		return n;
	}
	int Seek(int offset, FileSeekMode mode) override
	{
		++Seeks;
		LastSeekOffset = offset;
		LastSeekMode = mode;
		Position = (mode == FileSeekMode::End ? static_cast<int>(Bytes.size()) : mode == FileSeekMode::Current ? Position : 0)
			+ offset;
		return Position;
	}
	void Close() override
	{
		++Closes;
		IsOpen = false;
	}

	std::vector<unsigned char> Bytes;
	int Position = 0;
	bool Present = true;
	bool IsOpen = false;
	int Opens = 0;
	FileAccessMode OpenedFor = FileAccessMode::None;
	int Reads = 0;
	int Seeks = 0;
	int LastSeekOffset = 0;
	FileSeekMode LastSeekMode = FileSeekMode::Set;
	int Closes = 0;
};

// A header of `width` x `height` with `planes` planes of `bytesPerLine`
// bytes, its corners from (1, 2); maker 10, version 5, 8 bits.
std::vector<unsigned char> Header(int width, int height, int planes, int bytesPerLine)
{
	std::vector<unsigned char> header(128, 0);
	header[0] = 10;
	header[1] = 5;
	header[2] = 1;
	header[3] = 8;
	auto put16 = [&](int at, int value) {
		header[static_cast<std::size_t>(at)] = static_cast<unsigned char>(value & 0xFF);
		header[static_cast<std::size_t>(at + 1)] = static_cast<unsigned char>((value >> 8) & 0xFF);
	};
	put16(4, 1);
	put16(6, 2);
	put16(8, 1 + width - 1);
	put16(10, 2 + height - 1);
	header[0x41] = static_cast<unsigned char>(planes);
	put16(0x42, bytesPerLine);
	return header;
}

void Append(std::vector<unsigned char> & to, std::vector<unsigned char> const & bytes)
{
	to.insert(to.end(), bytes.begin(), bytes.end());
}

unsigned char PixelAt(Surface * surface, int x, int y)
{
	unsigned char const * const base = static_cast<unsigned char const *>(surface->Lock(0, 0));
	unsigned char const value = base[y * surface->GetPitch() + x];
	surface->Unlock();
	return value;
}

void TestGate()
{
	// No file: null, not opened.
	MemFile missing;
	missing.Present = false;
	Check("missing: null, not opened", Read_PCX_File(&missing, nullptr, nullptr, 0) == nullptr && missing.Opens == 0);

	// Not a PCX header: null, opened for reading and left open, only the
	// header read.
	MemFile bad;
	bad.Bytes.assign(200, 0);
	Check("bad header: null", Read_PCX_File(&bad, nullptr, nullptr, 0) == nullptr);
	Check("bad header: opened, header read, left open", bad.Opens == 1 && bad.OpenedFor == FileAccessMode::Read
		&& bad.Reads == 1 && bad.Position == 128 && bad.Closes == 0 && bad.IsOpen);

	// Any one of the three marks is enough.
	for (int mark = 0; mark < 3; ++mark) {
		MemFile file;
		file.Bytes = Header(2, 1, 1, 2);
		file.Bytes[0] = mark == 0 ? 10 : 0;
		file.Bytes[1] = mark == 1 ? 5 : 0;
		file.Bytes[3] = mark == 2 ? 8 : 0;
		Append(file.Bytes, {1, 2});
		Surface * const surface = Read_PCX_File(&file, nullptr, nullptr, 0);
		Check("one mark: taken", surface != nullptr && file.Closes == 1);
		delete surface;
	}
}

void TestWhole()
{
	// 4 x 3, one plane, lines of 4 bytes: unpacked as one run of 12
	// pixels. A run of 0 writes nothing. With the fixes the last run is
	// cut at the end (FIX PCXUnpackBound); the executable writes its three
	// bytes past the block, so the default build's run ends at the end.
	MemFile file;
	file.Bytes = Header(4, 3, 1, 4);
	unsigned char const last = Fixes::Enabled ? 0xC5 : 0xC2;
	Append(file.Bytes, {7, 0xC3, 9, 0xC0, 0x55, 1, 2, 3, 0xC2, 0x30, 4, last, 0x66});
	// The 769-byte palette block at the end: the last 768 bytes.
	std::vector<unsigned char> tail(769, 0);
	tail[0] = 12;
	for (int i = 0; i < 768; ++i) {
		tail[static_cast<std::size_t>(1 + i)] = static_cast<unsigned char>(i % 251);
	}
	Append(file.Bytes, tail);
	unsigned char palette[768] = {};
	Surface * const surface = Read_PCX_File(&file, palette, nullptr, 0);
	Check("whole: a surface", surface != nullptr && dynamic_cast<BSurface *>(surface) != nullptr);
	if (surface == nullptr) {
		return;
	}
	Check("whole: 4 x 3, 1 byte a pixel", surface->GetWidth() == 4 && surface->GetHeight() == 3
		&& surface->GetBytesPerPixel() == 1);
	unsigned char const expected[12] = {7, 9, 9, 9, 1, 2, 3, 0x30, 0x30, 4, 0x66, 0x66};
	bool same = true;
	for (int i = 0; i < 12; ++i) {
		same = same && PixelAt(surface, i % 4, i / 4) == expected[i];
	}
	Check("whole: the pixels", same);
	Check("whole: the palette from the end", file.Seeks == 1 && file.LastSeekOffset == -0x300
		&& file.LastSeekMode == FileSeekMode::End && palette[0] == 0 && palette[1] == 1 && palette[767] == 767 % 251);
	// Header, the read-ahead's first block, the palette.
	Check("whole: three reads, closed", file.Reads == 3 && file.Closes == 1 && !file.IsOpen);
	delete surface;
}

void TestLines()
{
	// 3 wide, lines of 4 bytes: the fourth byte of a line is dropped; a
	// literal past the width does not count (the second line goes on to
	// its run).
	MemFile file;
	file.Bytes = Header(3, 2, 1, 4);
	Append(file.Bytes, {1, 2, 3, 0xC1, 0x77, 4, 5, 6, 9, 0xC1, 0x10});
	Surface * const surface = Read_PCX_File(&file, nullptr, nullptr, 0);
	Check("lines: a surface of 3 x 2", surface != nullptr && surface->GetWidth() == 3 && surface->GetHeight() == 2);
	if (surface != nullptr) {
		Check("lines: the pixels", PixelAt(surface, 0, 0) == 1 && PixelAt(surface, 1, 0) == 2 && PixelAt(surface, 2, 0) == 3
			&& PixelAt(surface, 0, 1) == 4 && PixelAt(surface, 1, 1) == 5 && PixelAt(surface, 2, 1) == 6);
		Check("lines: no palette for a null one, closed", file.Seeks == 0 && file.Closes == 1 && file.Reads == 2);
		delete surface;
	}

	// 4 wide, lines of 2 bytes; each line one run reaching the width (the
	// first a literal then a run of 3). 2,047 bytes of data: the line that
	// ends at the width makes the reader look at one byte more, the
	// 2,048th, which takes the next block from the file: a third read.
	MemFile wide;
	wide.Bytes = Header(4, 1023, 1, 2);
	Append(wide.Bytes, {0x11, 0xC3, 0x22});
	for (int row = 1; row < 1023; ++row) {
		Append(wide.Bytes, {0xC4, static_cast<unsigned char>(row & 0x3F)});
	}
	Append(wide.Bytes, {0xC1});
	Surface * const big = Read_PCX_File(&wide, nullptr, nullptr, 0);
	Check("lines, at the width: a surface", big != nullptr && big->GetHeight() == 1023);
	if (big != nullptr) {
		Check("lines, at the width: the first rows", PixelAt(big, 0, 0) == 0x11 && PixelAt(big, 1, 0) == 0x22
			&& PixelAt(big, 3, 0) == 0x22 && PixelAt(big, 0, 1) == 1 && PixelAt(big, 3, 1) == 1
			&& PixelAt(big, 2, 1022) == (1022 & 0x3F));
		Check("lines, at the width: the extra look reads the next block", wide.Reads == 3);
		delete big;
	}
}

void TestPlanes()
{
	// Three planes, 2 wide, 2 lines of 2 bytes a plane, 5:6:5 shifts. The
	// first line: red 0xF8 0xF8, green 0x40 0x80, blue 0x18 0x18. The
	// second: with the fixes a run of 0 (256 bytes of 8, cut at the line's
	// 6 by FIX PCXUnpackBound; the executable writes them past the line's
	// block), in the default build a run of 6.
	int const savedShifts[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	MemFile file;
	file.Bytes = Header(2, 2, 3, 2);
	unsigned char const fill = Fixes::Enabled ? 0xC0 : 0xC6;
	Append(file.Bytes, {0xC2, 0xF8, 0x40, 0x80, 0xC2, 0x18, fill, 0x08});
	unsigned char palette[768] = {};
	palette[0] = 0xAB;
	Surface * const surface = Read_PCX_File(&file, palette, nullptr, 0);
	Check("planes: 2 x 2, 2 bytes a pixel", surface != nullptr && surface->GetWidth() == 2 && surface->GetHeight() == 2
		&& surface->GetBytesPerPixel() == 2);
	if (surface != nullptr) {
		unsigned short const * const pixels = static_cast<unsigned short const *>(surface->Lock(0, 0));
		// (0x18 >> 3) | (0x40 >> 2) << 5 | (0xF8 >> 3) << 11 = 0xFA03, and
		// green 0x80: 0xFC03; all 8: 1 | 2 << 5 | 1 << 11 = 0x0841.
		Check("planes: the pixels", pixels[0] == 0xFA03 && pixels[1] == 0xFC03 && pixels[2] == 0x0841
			&& pixels[3] == 0x0841);
		surface->Unlock();
		Check("planes: no palette for three planes", file.Seeks == 0 && palette[0] == 0xAB && file.Closes == 1);
		delete surface;
	}
	Drawing::RedShiftLeft = savedShifts[0];
	Drawing::RedShiftRight = savedShifts[1];
	Drawing::GreenShiftLeft = savedShifts[2];
	Drawing::GreenShiftRight = savedShifts[3];
	Drawing::BlueShiftLeft = savedShifts[4];
	Drawing::BlueShiftRight = savedShifts[5];
}

void TestBuffer()
{
	// A caller's 9 bytes for a 4 x 3 picture: 9 / 4 - 1 = 1 row.
	MemFile file;
	file.Bytes = Header(4, 3, 1, 4);
	Append(file.Bytes, {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12});
	unsigned char block[9];
	std::memset(block, 0xEE, sizeof(block));
	Surface * const surface = Read_PCX_File(&file, nullptr, block, sizeof(block));
	Check("buffer: one row in the caller's block", surface != nullptr && surface->GetWidth() == 4
		&& surface->GetHeight() == 1 && block[0] == 1 && block[3] == 4 && block[4] == 0xEE);
	delete surface;
	Check("buffer: not freed with the surface", block[0] == 1);

	// Room for more rows than the picture has: its own height.
	MemFile tall;
	tall.Bytes = Header(4, 3, 1, 4);
	Append(tall.Bytes, {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12});
	unsigned char room[40];
	Surface * const kept = Read_PCX_File(&tall, nullptr, room, sizeof(room));
	Check("buffer: the picture's height", kept != nullptr && kept->GetHeight() == 3 && room[11] == 12);
	delete kept;
}

void TestEmpty()
{
	// No pixels (a width of 0): no block, the lock fails, nothing
	// unpacked; the palette is still read and the file closed.
	MemFile file;
	file.Bytes = Header(0, 3, 1, 0);
	std::vector<unsigned char> tail(800, 3);
	Append(file.Bytes, tail);
	unsigned char palette[768] = {};
	Surface * const surface = Read_PCX_File(&file, palette, nullptr, 0);
	Check("empty: a surface", surface != nullptr && surface->GetWidth() == 0);
	Check("empty: header and palette read only", file.Reads == 2 && file.Seeks == 1 && palette[0] == 3 && file.Closes == 1);
	delete surface;
}

} // namespace

int main()
{
	TestGate();
	TestWhole();
	TestLines();
	TestPlanes();
	TestBuffer();
	TestEmpty();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
