// VERIFIES 0x4C37D0
// VERIFIES 0x4C3A20
//
// Wave 23b, lower range: fading tables onto the house-colour range
// (Build_Remap_Fading_Table 0x4C37D0, Build_Remap_Fading_Tables 0x4C3A20).
// Expected values by hand from the disassembly: the palette's remap range
// 0xF0 .. 0xFE is a grey ramp (k x 16 for entry 0xF0 + k); a colour moved
// half way (128) toward (200, 200, 200) goes to (x + 200) / 2 per channel
// (toward zero), and the nearest grey by 2|r| + 4|g| + 3|b| = 9 x |d|
// is the one with the smallest |d| (the first of a tie).
#include "convert/bytepalette.h"
#include "convert/fadingtable.h"

#include <cstdio>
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

BytePalette MakePalette()
{
	BytePalette palette;
	for (int k = 0; k < 15; ++k) {
		unsigned char const grey = static_cast<unsigned char>(k * 16);
		palette.Entries[0xF0 + k] = ColorStruct{grey, grey, grey};
	}
	palette.Entries[0xFF] = ColorStruct{99, 99, 99}; // never an answer
	palette.Entries[1] = ColorStruct{0, 0, 0};
	palette.Entries[2] = ColorStruct{252, 252, 252};
	palette.Entries[3] = ColorStruct{8, 8, 8};
	palette.Entries[4] = ColorStruct{255, 255, 255};
	palette.Entries[5] = ColorStruct{200, 200, 200};
	palette.Entries[0xF0] = ColorStruct{0, 0, 0};
	return palette;
}

void TestTable()
{
	BytePalette const palette = MakePalette();
	unsigned char table[256];
	std::memset(table, 0xAA, sizeof(table));
	unsigned char * const answer = Build_Remap_Fading_Table(palette, table, 5, 128);
	Check("table: answered", answer == table);
	Check("table: 0 and above 0xF0 map to themselves", table[0] == 0 && table[0xF1] == 0xF1 && table[0xFE] == 0xFE
		&& table[0xFF] == 0xFF);
	// 1: (0, 0, 0) half way to 200: 100; 96 is 4 away, 112 is 12: 0xF6.
	Check("table: black half way, grey 96", table[1] == 0xF6);
	// 2: 252 - 52 / 2 = 226: 224 (0xFE).
	Check("table: near white half way, grey 224", table[2] == 0xFE);
	// 4: 255 - 55 / 2 = 255 - 27 = 228: 224.
	Check("table: white half way, 228, grey 224", table[4] == 0xFE);
	// 5: itself, 200: 192 (0xFC) is 8 away, 208 (0xFD) 8 too: the first.
	Check("table: the target itself, a tie, the first", table[5] == 0xFC);
	// 0xF0 is not left alone (only above it): black, as index 1.
	Check("table: 0xF0 is faded too", table[0xF0] == 0xF6);
	// Every other index is black: 100, 0xF6.
	Check("table: the rest", table[6] == 0xF6 && table[0x80] == 0xF6 && table[0xEF] == 0xF6);

	// Fraction 0: the colours as they are; 3 (8, 8, 8) ties 0 and 16.
	Build_Remap_Fading_Table(palette, table, 5, 0);
	Check("fraction 0: as they are", table[1] == 0xF0 && table[2] == 0xFE && table[3] == 0xF0 && table[5] == 0xFC);
	// Only the low byte of the fraction: 0x180 is 128.
	Build_Remap_Fading_Table(palette, table, 5, 0x180);
	Check("fraction: the low byte", table[1] == 0xF6);
	// The colour by its remainder: 261 is 5.
	Build_Remap_Fading_Table(palette, table, 261, 128);
	Check("colour: modulo 256", table[1] == 0xF6 && table[2] == 0xFE);

	Check("table: null answered", Build_Remap_Fading_Table(palette, nullptr, 5, 128) == nullptr);
}

void TestTables()
{
	BytePalette const palette = MakePalette();
	RemapFadeEntry const entries[2] = {{7, 5, 128, 0}, {9, 1, 0, 0}};
	unsigned char * const made = Build_Remap_Fading_Tables(palette, entries, 2, nullptr);
	Check("tables: allocated", made != nullptr);
	if (made != nullptr) {
		bool key = true;
		for (int i = 0; i < 256; ++i) {
			key = key && made[i] == (i == 7 ? 0 : i == 9 ? 1 : 0xFF);
		}
		Check("tables: the key", key);
		Check("tables: the first table (5, 128)", made[0x100 + 1] == 0xF6 && made[0x100 + 2] == 0xFE
			&& made[0x100 + 0] == 0 && made[0x100 + 0xF5] == 0xF5);
		Check("tables: the second (1, 0)", made[0x200 + 1] == 0xF0 && made[0x200 + 3] == 0xF0
			&& made[0x200 + 5] == 0xFC);
		::operator delete(made);
	}

	// A buffer given: filled and answered; a later entry of the same
	// index wins the key.
	std::vector<unsigned char> buffer(3 * 256, 0x11);
	RemapFadeEntry const twice[2] = {{7, 5, 128, 0}, {7, 1, 0, 0}};
	unsigned char * const answer = Build_Remap_Fading_Tables(palette, twice, 2, buffer.data());
	Check("given: answered", answer == buffer.data());
	Check("given: the later entry's number", buffer[7] == 1 && buffer[8] == 0xFF);

	// No entries: the buffer untouched and answered.
	std::vector<unsigned char> untouched(256, 0x22);
	Check("count 0: untouched", Build_Remap_Fading_Tables(palette, entries, 0, untouched.data()) == untouched.data()
		&& untouched[0] == 0x22);
	Check("no entries: untouched", Build_Remap_Fading_Tables(palette, nullptr, 2, untouched.data()) == untouched.data()
		&& untouched[0] == 0x22);
	Check("count 0, no buffer: null", Build_Remap_Fading_Tables(palette, entries, 0, nullptr) == nullptr);
}

} // namespace

int main()
{
	TestTable();
	TestTables();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w23l_fadingtable: all passed\n");
	return 0;
}
