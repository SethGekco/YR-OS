// The PCX picture cache (wave 19a): its start-up constructor and the
// dictionary sizing, the name hash, the dictionary's removal (with its
// shrinking, also on a miss) and growth for the pictures' keys,
// ForceLoadFile's three modes (16-bit packing with the Drawing shifts, the
// palette kept, the red-byte remap), a missing file, a reload, and
// LoadPCXFiles over a few of its pictures. The pictures are written as
// files into this test's own directory. Expected values by hand.
// VERIFIES 0x600530
// VERIFIES 0x6B9450
// VERIFIES 0x6B94E0
// VERIFIES 0x6BAC40
// VERIFIES 0x6BAFA0
// VERIFIES 0x6B9D00
// VERIFIES 0x6BA120
// VERIFIES 0x61F210
#include "convert/bytepalette.h"
#include "drawing/drawing.h"
#include "file/rawfileclass.h"
#include "graphics/surface.h"
#include "runtime/wstring.h"
#include "ui/pcx.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int failures = 0;

void Check(bool ok, char const * what)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

using PictureDict = Dictionary<Wstring, PCX::Entry>;

// The palette of every test picture: colour i as (R, G, B).
unsigned char const Colors[8][3] = {
	{0x00, 0x00, 0x00},
	{0xFF, 0xFF, 0xFF},
	{0xF8, 0x00, 0x00},
	{0x00, 0xFC, 0x00},
	{0x00, 0x00, 0xF8},
	{0x08, 0x04, 0x08},
	{0x80, 0x40, 0x20},
	{0x07, 0x03, 0x07},
};

// The pixels of every test picture (4 x 2).
unsigned char const Pixels[8] = {1, 2, 3, 4, 5, 6, 7, 0};

// A one-plane 4 x 2 PCX (lines of 4 bytes, every pixel a literal) with
// the palette block at its end.
void WritePicture(char const * name)
{
	std::vector<unsigned char> bytes(128, 0);
	bytes[0] = 10;
	bytes[1] = 5;
	bytes[2] = 1;
	bytes[3] = 8;
	bytes[8] = 3;    // right corner 3
	bytes[10] = 1;   // bottom corner 1
	bytes[0x41] = 1; // one plane
	bytes[0x42] = 4; // 4 bytes a line
	bytes.insert(bytes.end(), Pixels, Pixels + 8);
	bytes.push_back(12);
	for (int i = 0; i < 256; ++i) {
		for (int c = 0; c < 3; ++c) {
			bytes.push_back(i < 8 ? Colors[i][c] : 0x11);
		}
	}
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(bytes.data(), static_cast<int>(bytes.size()));
	file.Close();
}

void RemovePicture(char const * name)
{
	RawFileClass file(name);
	file.DeleteFile();
}

struct Shifts
{
	int RedLeft, RedRight, GreenLeft, GreenRight, BlueLeft, BlueRight;
};

void SetShifts(Shifts const & shifts)
{
	Drawing::RedShiftLeft = shifts.RedLeft;
	Drawing::RedShiftRight = shifts.RedRight;
	Drawing::GreenShiftLeft = shifts.GreenLeft;
	Drawing::GreenShiftRight = shifts.GreenRight;
	Drawing::BlueShiftLeft = shifts.BlueLeft;
	Drawing::BlueShiftRight = shifts.BlueRight;
}

Shifts const RGB565 = {11, 3, 5, 2, 0, 3};

unsigned Pixel(Surface * surface, int index)
{
	auto const * const base = static_cast<unsigned char const *>(surface->Lock(0, 0));
	int const x = index % 4;
	int const y = index / 4;
	unsigned value = 0;
	if (surface->GetBytesPerPixel() == 2) {
		unsigned short word;
		std::memcpy(&word, base + y * surface->GetPitch() + x * 2, 2);
		value = word;
	} else {
		value = base[y * surface->GetPitch() + x];
	}
	surface->Unlock();
	return value;
}

bool PixelsAre(Surface * surface, unsigned const (&expected)[8])
{
	if (surface == nullptr || surface->GetWidth() != 4 || surface->GetHeight() != 2) {
		return false;
	}
	for (int i = 0; i < 8; ++i) {
		if (Pixel(surface, i) != expected[i]) {
			return false;
		}
	}
	return true;
}

bool PaletteIsFiles(BytePalette const & palette)
{
	for (int i = 0; i < 256; ++i) {
		ColorStruct const & color = palette[i];
		unsigned char const r = i < 8 ? Colors[i][0] : 0x11;
		unsigned char const g = i < 8 ? Colors[i][1] : 0x11;
		unsigned char const b = i < 8 ? Colors[i][2] : 0x11;
		if (color.R != r || color.G != g || color.B != b) {
			return false;
		}
	}
	return true;
}

bool PaletteIsBlack(BytePalette const & palette)
{
	for (int i = 0; i < 256; ++i) {
		if (palette[i].R != 0 || palette[i].G != 0 || palette[i].B != 0) {
			return false;
		}
	}
	return true;
}

PCX::Entry * EntryOf(PCX & cache, char const * name)
{
	return cache.Pictures.Find(Wstring(name));
}

void TestConstruct()
{
	// The start-up constructor (0x600530 → 0x6B9450): 128 buckets.
	PictureDict const & pictures = PCX::Instance.Pictures;
	Check(pictures.Table != nullptr && pictures.TableSize == 0x80 && pictures.TableBits == 7 && pictures.Count == 0
			&& pictures.Log2Size == 0 && !pictures.KeepSize && pictures.MinTableSize == 0x80
			&& pictures.ShrinkThreshold == 0.2 && pictures.ExpandThreshold == 0.8 && pictures.HashFunction == &PCX::HashName,
		"instance: 128 buckets, the thresholds, HashName");
	bool empty = true;
	for (unsigned i = 0; i < pictures.TableSize; ++i) {
		empty = empty && pictures.Table[i] == nullptr;
	}
	Check(empty, "instance: the buckets zeroed");
	Check(std::strcmp(DialogBackgroundPicture, "dbak6440.pcx") == 0, "the background's name");

	// The sizing: TableBits one less than the halvings to 0.
	PictureDict const zero(0, &PCX::HashName);
	PictureDict const one(1, &PCX::HashName);
	PictureDict const five(5, &PCX::HashName);
	Check(zero.TableSize == 1 && zero.TableBits == 0 && zero.MinTableSize == 0, "sizing: 0 gives one bucket");
	Check(one.TableSize == 1 && one.TableBits == 0 && one.MinTableSize == 1, "sizing: 1 gives one bucket");
	Check(five.TableSize == 4 && five.TableBits == 2 && five.MinTableSize == 5, "sizing: 5 rounds down to 4");
}

void TestHash()
{
	// "ab": 2; + 'a' (97) + 0 = 99, rotated: 0x6300; + 'b' (98) + 1 =
	// 0x6363, rotated: 0x636300.
	Check(PCX::HashName(Wstring("ab")) == 0x636300u, "hash: ab");
	// "\xC8": 1; + (signed) -56 = 0xFFFFFFC9, rotated: 0xFFFFC9FF.
	Check(PCX::HashName(Wstring("\xC8")) == 0xFFFFC9FFu, "hash: a signed character, the top byte rotated in");
	Check(PCX::HashName(Wstring("")) == 0u, "hash: empty");
}

// A test hash: the first character's digit.
unsigned FirstDigit(Wstring const & key)
{
	return static_cast<unsigned>(key.PeekBuffer()[0] - '0');
}

PCX::Entry Marked(int mark)
{
	PCX::Entry entry;
	entry.Palette[0].R = static_cast<unsigned char>(mark);
	return entry;
}

void TestRemove()
{
	PictureDict pictures(2, &FirstDigit);
	PCX::Entry out = Marked(0);
	Check(!pictures.Remove(Wstring("0"), &out), "remove: nothing while empty");

	// Growth: 2 / 2 reaches 0.8 (4 buckets), 4 / 4 (8 buckets).
	pictures.Insert(Wstring("0"), Marked(10));
	pictures.Insert(Wstring("1"), Marked(11));
	Check(pictures.TableSize == 4 && pictures.TableBits == 2, "expand: the second key doubles the table");
	pictures.Insert(Wstring("2"), Marked(12));
	Check(pictures.TableSize == 4, "expand: 3 / 4 stays");
	pictures.Insert(Wstring("3"), Marked(13));
	Check(pictures.TableSize == 8 && pictures.TableBits == 3 && pictures.Count == 4, "expand: 4 / 4 doubles again");
	bool all = true;
	for (char const * key : {"0", "1", "2", "3"}) {
		PCX::Entry const * const found = pictures.Find(Wstring(key));
		all = all && found != nullptr && found->Palette[0].R == 10 + (key[0] - '0');
	}
	Check(all, "expand: every key found again");

	// Two keys in bucket 5: the newer at the head.
	pictures.Insert(Wstring("5x"), Marked(50));
	pictures.Insert(Wstring("5y"), Marked(51));
	Check(pictures.Table[5] != nullptr && pictures.Table[5]->Key == "5y" && pictures.Table[5]->Next != nullptr
			&& pictures.Table[5]->Next->Key == "5x",
		"bucket 5: 5y then 5x");

	// Behind the head: unlinked, its value copied out; 5 / 8 does not
	// shrink.
	Check(pictures.Remove(Wstring("5x"), &out) && out.Palette[0].R == 50, "remove: a key behind the head, its value");
	Check(pictures.Count == 5 && pictures.TableSize == 8 && pictures.Table[5]->Key == "5y"
			&& pictures.Table[5]->Next == nullptr && pictures.Find(Wstring("5x")) == nullptr,
		"remove: unlinked, Count one less");
	out = Marked(0);
	Check(!pictures.Remove(Wstring("5z"), &out) && out.Palette[0].R == 0 && pictures.Count == 5,
		"remove: a key not in its bucket");
	Check(!pictures.Remove(Wstring("7"), &out) && pictures.Count == 5, "remove: an empty bucket");

	// At the head; loads 4 / 8, 3 / 8 and 2 / 8 do not shrink.
	Check(pictures.Remove(Wstring("0"), &out) && out.Palette[0].R == 10 && pictures.Table[0] == nullptr,
		"remove: the head, its value");
	Check(pictures.Remove(Wstring("1"), &out) && pictures.Remove(Wstring("2"), &out) && pictures.Count == 2
			&& pictures.TableSize == 8,
		"remove: 3 / 8 and 2 / 8 keep the table");

	// Quirk: a key that is not there (its bucket not empty) at a load of
	// 1 / 8 still halves the table.
	Check(!pictures.Remove(Wstring("5q"), &out), "quirk: the missing key is not removed");
	Check(pictures.TableSize == 4 && pictures.TableBits == 2 && pictures.Count == 2, "quirk: the table halved all the same");
	Check(pictures.Find(Wstring("3")) != nullptr && pictures.Find(Wstring("5y")) != nullptr
			&& pictures.Table[3] != nullptr && pictures.Table[1] != nullptr,
		"shrink: the keys rehashed (3 to bucket 3, 5y to bucket 1)");

	// 1 / 4 does not shrink; 0 / 4 would, but KeepSize holds it.
	Check(pictures.Remove(Wstring("3"), &out) && pictures.TableSize == 4, "remove: 1 / 4 keeps the table");
	pictures.KeepSize = true;
	Check(pictures.Remove(Wstring("5y"), &out) && out.Palette[0].R == 51 && pictures.Count == 0
			&& pictures.TableSize == 4,
		"keep size: no shrinking");
	// KeepSize stops growth too: 4 / 4 stays.
	for (char const * key : {"0", "1", "2", "3"}) {
		pictures.Insert(Wstring(key), Marked(1));
	}
	Check(pictures.TableSize == 4 && pictures.Count == 4, "keep size: no growing");
	pictures.KeepSize = false;
	for (char const * key : {"0", "1", "2"}) {
		pictures.Remove(Wstring(key), &out);
	}
	Check(pictures.TableSize == 4 && pictures.Count == 1, "remove: down to one key");
	// 0 / 4: halved to 2; then MinTableSize (2) holds it.
	Check(pictures.Remove(Wstring("3"), &out) && pictures.TableSize == 2 && pictures.TableBits == 1,
		"shrink: 0 / 4 halves");
	pictures.Insert(Wstring("1"), Marked(1));
	Check(pictures.Remove(Wstring("1"), &out) && pictures.TableSize == 2, "shrink: not below MinTableSize");
}

void TestLoad()
{
	SetShifts(RGB565);
	WritePicture("Pic.PCX");
	WritePicture("flat.pcx");
	PCX cache;

	// Mode 2: 16-bit, each pixel its colour packed (5-6-5), no palette.
	Check(cache.ForceLoadFile("Pic.PCX", 2, 0), "mode 2: read");
	unsigned const packed[8] = {0xFFFF, 0xF800, 0x07E0, 0x001F, 0x0821, 0x8204, 0x0000, 0x0000};
	PCX::Entry * entry = EntryOf(cache, "pic.pcx");
	Check(cache.Pictures.Count == 1 && entry != nullptr && entry->Surface != nullptr
			&& entry->Surface->GetBytesPerPixel() == 2 && PixelsAre(entry->Surface, packed),
		"mode 2: 16-bit pixels packed, keyed in lower case");
	Check(entry != nullptr && PaletteIsBlack(entry->Palette), "mode 2: no palette");
	Check(EntryOf(cache, "Pic.PCX") == nullptr, "mode 2: not under the name as given");

	// Reloaded as mode 1: the old entry taken out, one entry; 8-bit, the
	// file's palette.
	BSurface * const before = entry != nullptr ? entry->Surface : nullptr;
	Check(cache.ForceLoadFile("Pic.PCX", 1, 0), "mode 1: read");
	entry = EntryOf(cache, "pic.pcx");
	unsigned const plain[8] = {1, 2, 3, 4, 5, 6, 7, 0};
	Check(cache.Pictures.Count == 1 && entry != nullptr && entry->Surface != before
			&& entry->Surface->GetBytesPerPixel() == 1 && PixelsAre(entry->Surface, plain),
		"mode 1: the old entry replaced, 8-bit pixels as read");
	Check(entry != nullptr && PaletteIsFiles(entry->Palette), "mode 1: the file's palette");

	// Remapped (mode 1, remap): each pixel its colour's red byte.
	Check(cache.LoadRemappedFile("flat.pcx"), "remapped: read");
	entry = EntryOf(cache, "flat.pcx");
	unsigned const reds[8] = {0xFF, 0xF8, 0x00, 0x00, 0x08, 0x80, 0x07, 0x00};
	Check(cache.Pictures.Count == 2 && entry != nullptr && entry->Surface->GetBytesPerPixel() == 1
			&& PixelsAre(entry->Surface, reds) && PaletteIsFiles(entry->Palette),
		"remapped: the red bytes, the palette");

	// The remap only with mode 1.
	Check(cache.ForceLoadFile("flat.pcx", 0, 1), "mode 0: read");
	entry = EntryOf(cache, "flat.pcx");
	Check(entry != nullptr && entry->Surface->GetBytesPerPixel() == 1 && PixelsAre(entry->Surface, plain)
			&& PaletteIsBlack(entry->Palette),
		"mode 0: as read, no remap, no palette");
	Check(cache.ForceLoadFile("flat.pcx", 2, 1), "mode 2 with remap: read");
	entry = EntryOf(cache, "flat.pcx");
	Check(cache.Pictures.Count == 2 && entry != nullptr && PixelsAre(entry->Surface, packed),
		"mode 2 with remap: packed, not remapped");

	// A missing file: false, the cache as it was.
	Check(!cache.ForceLoadFile("none.pcx", 2, 0) && cache.Pictures.Count == 2 && EntryOf(cache, "none.pcx") == nullptr,
		"missing: false, nothing cached");

	// The packing's shifts: the right ones 8-bit (8 or more gives 0), the
	// left ones' bits past 16 dropped. Red 12 left: 31 << 12 = 0x1F000,
	// 0xF000 kept; blue 8 right: nothing.
	SetShifts({12, 3, 5, 2, 0, 8});
	Check(cache.ForceLoadFile("flat.pcx", 2, 0), "shifts: read");
	entry = EntryOf(cache, "flat.pcx");
	Check(entry != nullptr && Pixel(entry->Surface, 0) == 0xF7E0 && Pixel(entry->Surface, 5) == 0x0200
			&& Pixel(entry->Surface, 3) == 0x0000,
		"shifts: 8-bit right shifts, 16-bit result");
	SetShifts(RGB565);

	// The cached surface is what GetSurface answers.
	BytePalette palette;
	Check(cache.GetSurface("pic.pcx", &palette) == EntryOf(cache, "pic.pcx")->Surface && PaletteIsFiles(palette),
		"get surface: the cached picture");

	RemovePicture("Pic.PCX");
	RemovePicture("flat.pcx");
}

void TestLoadFiles()
{
	SetShifts(RGB565);
	// Five of the 192: the background (its name from the pointer), the
	// first and the last of the list, the mode 1 one and the remapped one.
	char const * const names[] = {"dbak6440.pcx", "gdii.pcx", "dlgsysi.pcx", "dlgsysa.pcx", "mpyscrnlbar10.pcx"};
	for (char const * name : names) {
		WritePicture(name);
	}
	LoadPCXFiles();
	unsigned const packed[8] = {0xFFFF, 0xF800, 0x07E0, 0x001F, 0x0821, 0x8204, 0x0000, 0x0000};
	unsigned const plain[8] = {1, 2, 3, 4, 5, 6, 7, 0};
	unsigned const reds[8] = {0xFF, 0xF8, 0x00, 0x00, 0x08, 0x80, 0x07, 0x00};
	PCX & cache = PCX::Instance;
	Check(cache.Pictures.Count == 5, "load files: the five pictures there are");
	PCX::Entry * entry = EntryOf(cache, "dbak6440.pcx");
	Check(entry != nullptr && PixelsAre(entry->Surface, packed), "load files: the background, 16-bit");
	entry = EntryOf(cache, "gdii.pcx");
	Check(entry != nullptr && PixelsAre(entry->Surface, packed), "load files: gdii, 16-bit");
	entry = EntryOf(cache, "mpyscrnlbar10.pcx");
	Check(entry != nullptr && PixelsAre(entry->Surface, packed), "load files: the last, 16-bit");
	entry = EntryOf(cache, "dlgsysi.pcx");
	Check(entry != nullptr && PixelsAre(entry->Surface, plain) && PaletteIsFiles(entry->Palette),
		"load files: dlgsysi, mode 1");
	entry = EntryOf(cache, "dlgsysa.pcx");
	Check(entry != nullptr && PixelsAre(entry->Surface, reds) && PaletteIsFiles(entry->Palette),
		"load files: dlgsysa, remapped");

	// Again: each reloaded in place; 4 / 128 is under ShrinkThreshold but
	// the table is at MinTableSize.
	LoadPCXFiles();
	Check(cache.Pictures.Count == 5 && cache.Pictures.TableSize == 0x80, "load files again: replaced, the table kept");

	for (char const * name : names) {
		RemovePicture(name);
	}
}

} // namespace

int main()
{
	Shifts const saved = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	mkdir("w19a_pcx.d", 0755);
	if (chdir("w19a_pcx.d") != 0) {
		std::printf("FAIL cannot enter w19a_pcx.d\n");
		return 1;
	}
	TestConstruct();
	TestHash();
	TestRemove();
	TestLoad();
	TestLoadFiles();
	SetShifts(saved);
	if (chdir("..") == 0) {
		rmdir("w19a_pcx.d");
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w19a_pcx: ok\n");
	return 0;
}
