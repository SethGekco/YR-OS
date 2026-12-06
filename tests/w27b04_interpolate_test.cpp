// Interpolate::Scale_Surface (0x538F20). Expected values by hand from the
// disassembly: a __fastcall (source in ECX, dest in EDX, the file name on
// the stack, `ret 4`).
// - With the table stale (0xA9F91C) and a name: a CCFileClass on it; when
//   it is available, opened for reading (1), 0x10000 bytes read into the
//   table (0xA8F91C), closed, and the stale flag cleared whatever was read;
//   the file destroyed. Still stale: Build_Table_C (0x538D40).
// - With a name (stale or not): a CCFileClass on it; when it is NOT
//   available, opened for writing (2), the table written, closed.
// - Wait_Blit (0x4A4830); the source's Lock(0, 0) (slot 23), then the
//   destination's. Both locked: the source's GetWidth (slot 31), the
//   destination's GetPitch (slot 29) doubled, then for Mode (0xA9F920)
//   0, 1, 2 the source's GetHeight (slot 32) and the doubler 0x7E0001,
//   0x7E00A6, 0x7E01FB (cdecl: source pixels, dest pixels, height, width,
//   2 x pitch); any other mode: nothing. Then Unlock (slot 24) the source
//   if it was locked, the destination if it was.
#include "w10a_world.h"

#include "drawing/interpolate.h"
#include "graphics/surface.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

using namespace W10a;

namespace {

std::string Log; // the surfaces' slots in the order asked

class Pic : public Surface
{
public:
	Pic(char name, int width, int height, int pitch, unsigned char * block)
		: Surface(width, height), Name(name), Pitch(pitch), Block(block) {}
	void * Lock(int x, int y) override
	{
		Log += Name;
		Log += 'L';
		if (x != 0 || y != 0) {
			Log += '?';
		}
		return Block;
	}
	bool Unlock() override
	{
		Log += Name;
		Log += 'U';
		return true;
	}
	int GetPitch() const override
	{
		Log += Name;
		Log += 'P';
		return Pitch;
	}
	int GetWidth() const override
	{
		Log += Name;
		Log += 'W';
		return Width;
	}
	int GetHeight() const override
	{
		Log += Name;
		Log += 'H';
		return Height;
	}
	char Name;
	int Pitch;
	unsigned char * Block;
};

char const * const Name = "W27B04.TBL";

void Pattern(int seed)
{
	for (int i = 0; i < 0x10000; ++i) {
		Interpolate::Table[i] = static_cast<unsigned char>(i * 31 + seed);
	}
}

bool TableIs(int seed)
{
	for (int i = 0; i < 0x10000; ++i) {
		if (Interpolate::Table[i] != static_cast<unsigned char>(i * 31 + seed)) {
			return false;
		}
	}
	return true;
}

bool TableAll(unsigned char value)
{
	for (int i = 0; i < 0x10000; ++i) {
		if (Interpolate::Table[i] != value) {
			return false;
		}
	}
	return true;
}

void WriteFile(std::vector<unsigned char> const & bytes)
{
	std::FILE * f = std::fopen(Name, "wb");
	if (f != nullptr) {
		std::fwrite(bytes.data(), 1, bytes.size(), f);
		std::fclose(f);
	}
}

std::vector<unsigned char> ReadFile()
{
	std::vector<unsigned char> bytes;
	std::FILE * f = std::fopen(Name, "rb");
	if (f != nullptr) {
		int c;
		while ((c = std::fgetc(f)) != EOF) {
			bytes.push_back(static_cast<unsigned char>(c));
		}
		std::fclose(f);
	}
	return bytes;
}

std::vector<unsigned char> Bytes(int seed, int count)
{
	std::vector<unsigned char> bytes(static_cast<std::size_t>(count));
	for (int i = 0; i < count; ++i) {
		bytes[static_cast<std::size_t>(i)] = static_cast<unsigned char>(i * 31 + seed);
	}
	return bytes;
}

void TestTableFile()
{
	unsigned char black[768] = {};
	unsigned char const * const savedPalette = Interpolate::Palette;
	Interpolate::Palette = black; // Build_Table_C makes every entry 0
	Pic source('s', 6, 4, 6, nullptr);
	Pic dest('d', 12, 8, 16, nullptr);

	// Stale, the file there: read, not built, not written.
	WriteFile(Bytes(7, 0x10000));
	std::memset(Interpolate::Table, 0x55, sizeof Interpolate::Table);
	Interpolate::TableStale = true;
	Log.clear();
	Interpolate::Scale_Surface(&source, &dest, Name);
	Check("file: read when stale", TableIs(7) && !Interpolate::TableStale);
	Check("file: the file left", ReadFile() == Bytes(7, 0x10000));
	Check("file: neither surface locked, nothing else asked", Log == "sLdL");

	// Stale, a short file: what is there read, the flag cleared all the same.
	WriteFile(Bytes(9, 10));
	std::memset(Interpolate::Table, 0x55, sizeof Interpolate::Table);
	Interpolate::TableStale = true;
	Interpolate::Scale_Surface(&source, &dest, Name);
	bool rest = true;
	for (int i = 10; i < 0x10000; ++i) {
		rest = rest && Interpolate::Table[i] == 0x55;
	}
	Check("file: a short read clears the flag, no build", !Interpolate::TableStale && rest
		&& std::memcmp(Interpolate::Table, Bytes(9, 10).data(), 10) == 0);

	// Stale, no file: built, then saved.
	std::remove(Name);
	std::memset(Interpolate::Table, 0x55, sizeof Interpolate::Table);
	Interpolate::TableStale = true;
	Interpolate::Scale_Surface(&source, &dest, Name);
	Check("file: built when nothing was read", TableAll(0) && !Interpolate::TableStale);
	Check("file: the built table saved", ReadFile() == std::vector<unsigned char>(0x10000, 0));

	// Not stale, no file: neither read nor built, saved as it is.
	std::remove(Name);
	Pattern(3);
	Interpolate::Scale_Surface(&source, &dest, Name);
	Check("file: not stale, saved as it is", TableIs(3) && ReadFile() == Bytes(3, 0x10000));

	// Not stale, the file there: nothing read or written.
	WriteFile(Bytes(5, 0x10000));
	Pattern(3);
	Interpolate::Scale_Surface(&source, &dest, Name);
	Check("file: not stale, the file there: both left", TableIs(3) && ReadFile() == Bytes(5, 0x10000));

	// Stale, no name: built, no file.
	std::remove(Name);
	std::memset(Interpolate::Table, 0x55, sizeof Interpolate::Table);
	Interpolate::TableStale = true;
	Interpolate::Scale_Surface(&source, &dest, nullptr);
	Check("file: no name, built", TableAll(0) && !Interpolate::TableStale && ReadFile().empty());
	Interpolate::Palette = savedPalette;
}

void TestLocks()
{
	unsigned char pixels[64] = {};
	unsigned char out[64] = {};
	Pattern(1);
	Interpolate::TableStale = false;
	int const savedMode = Interpolate::Mode;
	Interpolate::Mode = 0;

	Pic none('s', 6, 4, 6, nullptr);
	Pic dest('d', 12, 8, 16, out);
	Log.clear();
	Interpolate::Scale_Surface(&none, &dest, nullptr);
	Check("locks: no source, the destination unlocked", Log == "sLdLdU");

	Pic source('s', 6, 4, 6, pixels);
	Pic noDest('d', 12, 8, 16, nullptr);
	Log.clear();
	Interpolate::Scale_Surface(&source, &noDest, nullptr);
	Check("locks: no destination, the source unlocked", Log == "sLdLsU");

	Log.clear();
	Interpolate::Scale_Surface(&none, &noDest, nullptr);
	Check("locks: neither", Log == "sLdL");

	Interpolate::Mode = 3;
	Log.clear();
	Interpolate::Scale_Surface(&source, &dest, nullptr);
	Check("locks: mode 3, the width and the pitch asked, no height, nothing drawn", Log == "sLdLsWdPsUdU"
		&& std::memcmp(out, std::vector<unsigned char>(64, 0).data(), 64) == 0);
	Interpolate::Mode = savedMode;
}

// The doubler of each mode, as the direct call with the argument list read
// above: (source pixels, dest pixels, height 4, width 6, pitch 16 x 2).
void TestModes()
{
	Pattern(1);
	Interpolate::TableStale = false;
	int const savedMode = Interpolate::Mode;
	unsigned char pixels[64];
	for (int i = 0; i < 64; ++i) {
		pixels[i] = static_cast<unsigned char>(i * 11 + 3);
	}
	using Doubler = void (*)(unsigned char const *, unsigned char *, int, int, int);
	Doubler const doublers[3] = {Interpolate::Scale_2X_Interlaced, Interpolate::Scale_2X_Doubled,
		Interpolate::Scale_2X_Interpolated};
	std::vector<std::vector<unsigned char>> outputs;
	for (int mode = 0; mode < 3; ++mode) {
		std::vector<unsigned char> out(4096, 0xEE);
		std::vector<unsigned char> expected(4096, 0xEE);
		Pic source('s', 6, 4, 6, pixels);
		Pic dest('d', 12, 8, 16, out.data());
		Interpolate::Mode = mode;
		Log.clear();
		Interpolate::Scale_Surface(&source, &dest, nullptr);
		doublers[mode](pixels, expected.data(), 4, 6, 32);
		char what[80];
		std::snprintf(what, sizeof what, "mode %d: the slots in order", mode);
		Check(what, Log == "sLdLsWdPsHsUdU");
		std::snprintf(what, sizeof what, "mode %d: its doubler's picture", mode);
		Check(what, out == expected);
		outputs.push_back(out);
	}
	Check("modes: the three pictures differ", outputs[0] != outputs[1] && outputs[1] != outputs[2]
		&& outputs[0] != outputs[2]);
	// (Sensitivity: the width and the height swapped give another picture.)
	std::vector<unsigned char> swapped(4096, 0xEE);
	Interpolate::Scale_2X_Interlaced(pixels, swapped.data(), 6, 4, 32);
	Check("modes: (height and width swapped would differ)", swapped != outputs[0]);
	Interpolate::Mode = savedMode;
}

} // namespace

int main()
{
	mkdir("w27b04_interpolate.d", 0755);
	if (chdir("w27b04_interpolate.d") != 0) {
		std::printf("FAIL cannot enter w27b04_interpolate.d\n");
		return 1;
	}
	// VERIFIES 0x538F20
	TestTableFile();
	TestLocks();
	TestModes();
	std::remove(Name);
	if (chdir("..") != 0) {
		std::printf("FAIL cannot leave w27b04_interpolate.d\n");
		return 1;
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
