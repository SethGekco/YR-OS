// The PCX writer (wave 23b, upper range): Write_PCX_File and its line
// packer PCX_Pack_Line. The pictures are written into the test's own
// directory (w23u_pcxwrite.d) and read back byte by byte. Expected bytes
// by hand from the disassembly (the header's fields, the run-length
// packing with its 47-byte runs and the palette mark).
#include "convert/bytepalette.h"
#include "drawing/drawing.h"
#include "file/ccfileclass.h"
#include "graphics/readpcx.h"
#include "graphics/surface.h"
#include "runtime/fixes.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdint>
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

using Bytes = std::vector<unsigned char>;

Bytes Pack(Bytes const & line)
{
	unsigned char target[0x200] = {};
	int const length = PCX_Pack_Line(static_cast<int>(line.size()), line.data(), target);
	return Bytes(target, target + length);
}

Bytes Read_All(char const * name)
{
	Bytes bytes;
	if (FILE * const file = std::fopen(name, "rb")) {
		int c;
		while ((c = std::fgetc(file)) != EOF) {
			bytes.push_back(static_cast<unsigned char>(c));
		}
		std::fclose(file);
	}
	return bytes;
}

int Word(Bytes const & bytes, int offset)
{
	return bytes[offset] | bytes[offset + 1] << 8;
}

// The header's fields for a picture of `width` by `height` in `planes`.
bool Header_Is(Bytes const & bytes, int width, int height, int planes)
{
	if (bytes.size() < 0x80) {
		return false;
	}
	bool zero = true;
	for (int i = 0x10; i < 0x41; ++i) {
		zero = zero && bytes[i] == 0;
	}
	for (int i = 0x4A; i < 0x80; ++i) {
		zero = zero && bytes[i] == 0;
	}
	return bytes[0] == 10 && bytes[1] == 5 && bytes[2] == 1 && bytes[3] == 8 && Word(bytes, 4) == 0
		&& Word(bytes, 6) == 0 && Word(bytes, 8) == width - 1 && Word(bytes, 0x0A) == height - 1
		&& Word(bytes, 0x0C) == width && Word(bytes, 0x0E) == height && bytes[0x41] == planes
		&& Word(bytes, 0x42) == width && Word(bytes, 0x44) == 1 && Word(bytes, 0x46) == width
		&& Word(bytes, 0x48) == height && zero;
}

Bytes After_Header(Bytes const & bytes)
{
	return bytes.size() < 0x80 ? Bytes() : Bytes(bytes.begin() + 0x80, bytes.end());
}

// VERIFIES 0x7B0B00
void TestPack()
{
	Check("pack: one byte", Pack({5}) == Bytes({5}));
	Check("pack: one byte that reads as a count", Pack({0xC5}) == Bytes({0xC1, 0xC5}));
	Check("pack: a run, then a single", Pack({1, 1, 1, 2}) == Bytes({0xC3, 1, 2}));
	Check("pack: singles", Pack({1, 2, 3}) == Bytes({1, 2, 3}));
	Check("pack: a run of a count-like byte", Pack({0xC0, 0xC0}) == Bytes({0xC2, 0xC0}));
	Check("pack: a single count-like byte, then another", Pack({0xC0, 1}) == Bytes({0xC1, 0xC0, 1}));
	Check("pack: 47 of a kind", Pack(Bytes(47, 7)) == Bytes({0xEF, 7}));
	Check("pack: 48 of a kind (the run counts from 0 again)", Pack(Bytes(48, 7)) == Bytes({0xEF, 7, 7}));
	Bytes fifty(50, 9);
	fifty.push_back(3);
	Check("pack: 50 of a kind, then another", Pack(fifty) == Bytes({0xEF, 9, 0xC3, 9, 3}));
	Check("pack: 94 of a kind", Pack(Bytes(94, 4)) == Bytes({0xEF, 4, 0xEF, 4}));
}

struct NoLock : BSurface
{
	NoLock(int width, int height, int bytesPerPixel) : BSurface(width, height, bytesPerPixel, nullptr) {}
	void * Lock(int, int) override
	{
		++LockLevel;
		return nullptr;
	}
};

// VERIFIES 0x7B05C0
void TestWrite()
{
	// An 8-bit picture of 4 by 2, the file not open: opened, written,
	// closed; the lines packed straight to the file, the mark and the
	// palette after them.
	BSurface eight(4, 2, 1, nullptr);
	unsigned char * const pixels = static_cast<unsigned char *>(eight.Lock(0, 0));
	unsigned char const lines[8] = {1, 1, 1, 0xC9, 2, 3, 3, 3};
	std::memcpy(pixels, lines, sizeof(lines));
	eight.Unlock();
	BytePalette palette{};
	for (int i = 0; i < 0x100; ++i) {
		palette.Entries[i].R = static_cast<unsigned char>(i);
		palette.Entries[i].G = static_cast<unsigned char>(i + 1);
		palette.Entries[i].B = static_cast<unsigned char>(i + 2);
	}
	{
		CCFileClass file("EIGHT.PCX");
		Check("8-bit: 0", Write_PCX_File(&file, &eight, &palette) == 0);
		Check("8-bit: the file closed again", !file.HasHandle());
	}
	Bytes const eightBytes = Read_All("EIGHT.PCX");
	Check("8-bit: the header", Header_Is(eightBytes, 4, 2, 1));
	Bytes expected = {0xC3, 1, 0xC1, 0xC9, 2, 0xC3, 3, 0x0C};
	unsigned char const * const colours = reinterpret_cast<unsigned char const *>(&palette);
	expected.insert(expected.end(), colours, colours + 0x300);
	Check("8-bit: the lines, the mark, the palette", After_Header(eightBytes) == expected);
	Check("8-bit: unlocked", eight.LockLevel == 0);

	// A 16-bit picture of 2 by 1 in a 5-6-5 layout, the file open
	// already (so left open): three planes of bytes, each packed; the
	// mark (quirk kept), no palette.
	int const saved[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	BSurface sixteen(2, 1);
	std::uint16_t * const words = static_cast<std::uint16_t *>(sixteen.Lock(0, 0));
	words[0] = 0xFFFF;
	words[1] = 0x0841; // red 1, green 2, blue 1
	sixteen.Unlock();
	{
		CCFileClass file("SIXTEEN.PCX");
		file.Open(FileAccessMode::Write);
		Check("16-bit: 0", Write_PCX_File(&file, &sixteen, &palette) == 0);
		Check("16-bit: the file left open", file.HasHandle());
		file.Close();
	}
	Bytes const sixteenBytes = Read_All("SIXTEEN.PCX");
	Check("16-bit: the header, three planes", Header_Is(sixteenBytes, 2, 1, 3));
	// Red F8, 08; green FC, 08; blue F8, 08 (each top byte reads as a
	// count, so 0xC1 before it).
	Check("16-bit: the planes, the mark", After_Header(sixteenBytes)
		== Bytes({0xC1, 0xF8, 0x08, 0xC1, 0xFC, 0x08, 0xC1, 0xF8, 0x08, 0x0C}));

	// A 16-bit line that cannot be locked: 1, nothing after the header,
	// the file left open (quirk kept).
	NoLock broken(3, 2, 2);
	{
		CCFileClass file("BROKEN.PCX");
		Check("no line: 1", Write_PCX_File(&file, &broken, &palette) == 1);
		Check("no line: left open", file.HasHandle());
		file.Close();
	}
	Bytes const brokenBytes = Read_All("BROKEN.PCX");
	Check("no line: the header only", brokenBytes.size() == 0x80 && Header_Is(brokenBytes, 3, 2, 3));
	for (int i = 0; i < 6; ++i) {
		int * const shifts[6] = {&Drawing::RedShiftLeft, &Drawing::RedShiftRight, &Drawing::GreenShiftLeft,
			&Drawing::GreenShiftRight, &Drawing::BlueShiftLeft, &Drawing::BlueShiftRight};
		*shifts[i] = saved[i];
	}

	// An 8-bit line that cannot be locked and a null palette: the
	// executable reads both unchecked (a fault), so only the fixes
	// (FIX PcxNullLine, PcxNullPalette) are run: the line skipped, still
	// unlocked, and no colours written.
	if constexpr (Fixes::Enabled) {
		NoLock blank(2, 2, 1);
		{
			CCFileClass file("BLANK.PCX");
			Check("8-bit no line: 0", Write_PCX_File(&file, &blank, nullptr) == 0);
		}
		Bytes const blankBytes = Read_All("BLANK.PCX");
		Check("8-bit no line: the header and the mark", Header_Is(blankBytes, 2, 2, 1)
			&& After_Header(blankBytes) == Bytes({0x0C}));
		Check("8-bit no line: unlocked each line", blank.LockLevel == 0);
	}
}

} // namespace

int main()
{
	mkdir("w23u_pcxwrite.d", 0755);
	if (chdir("w23u_pcxwrite.d") != 0) {
		std::printf("FAIL own directory\n");
		return 1;
	}
	TestPack();
	TestWrite();
	if (chdir("..") != 0) {
		++failures;
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w23u_pcxwrite: all passed\n");
	return 0;
}
