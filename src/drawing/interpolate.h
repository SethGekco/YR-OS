#pragma once

// The 8-bit picture doubler (wave 25a): hand-written assembly at 0x7E0001
// to 0x7E038D (cdecl, no source), read from the disassembly. A table of
// the colour between every two palette colours (Table) lets a row of 8-bit
// pixels be stretched to twice its width, each pixel followed by the one
// between it and the next, and two such rows be blended into the row
// between them. The game's own C code at 0x538C40 to 0x539104 (not in the
// ledger) loads or builds the table and calls the three doublers by the
// mode at 0xA9F920 with two locked surfaces; nothing else calls them.
// Names chosen by behavior (?): YRpp names none of this.
//
// Every doubler runs its loops as counters taken down before they are
// tested (the assembly's `dec` / `jne`): a count of 0 runs them about 2^32
// times (FIX InterpolateCounts, see Interpolate::Scale_Row_2X).
namespace Interpolate {

// (?) The palette the table is built from (0xA8F918: 256 RGB triples; the
// C code points it at the palette in use).
extern unsigned char const * Palette; // 0xA8F918

// (?) The colour between colours `a` and `b` is Table[b * 256 + a] (0xA8F91C,
// 64 KB; zero until loaded or built).
extern unsigned char Table[0x10000]; // 0xA8F91C

// (?) The doubler's three line buffers: two doubled source rows taken in
// turn (0x877D20 and 0x878720) and the blended row between them (0x879124;
// Scale_2X_Doubled keeps its doubled row there). Their room is the space
// to the next global: 0xA00, 0xA04 and 0xA0C bytes.
extern unsigned char RowA[0xA00];   // 0x877D20
extern unsigned char RowB[0xA04];   // 0x878720
extern unsigned char RowMid[0xA0C]; // 0x879124

// (?) The table built from Palette (0x7E02CB): entry i * 256 + j is the
// palette colour nearest (the least sum of squared differences of the
// three components) to the mean of colours i and j. Quirks kept: each
// mean is (a + b) >> 1 in a byte, so a sum over 255 wraps first; each
// difference is a byte taken as signed (a difference of 128 or more
// wraps); of equal distances the last colour wins, and a colour at
// distance 0 ends the search.
void Build_Table();

// (?) One row of `width` source pixels doubled into `dest` (0x7E0170):
// each pair of source pixels a, b with the next one c gives a, Table[a, b],
// b, Table[b, c] (Table[x, y] = Table[y * 256 + x]), (width - 2) >> 1 times;
// the last two pixels a, b then give a, Table[a, b], b and 0. Writes
// 4 * ((width - 2) >> 1) + 4 bytes and reads as many source bytes less
// two (one more for an odd width than its pairs use).
void Scale_Row_2X(unsigned char const * source, unsigned char * dest, int width);

// (?) Two rows blended (0x7E01D2): dest[i] = Table[a[i], b[i]] for
// 2 * `count` bytes.
void Blend_Rows(unsigned char const * a, unsigned char const * b, unsigned char * dest, int count);

// (?) A picture of `rows` rows of `width` pixels doubled in width, row
// after row (0x7E0001): each row as Scale_Row_2X makes it, the source
// read on without a gap (an odd width reads one byte less a row than it
// has), `dest` moved on by `pitch` bytes a row. The C code passes twice
// the surface's pitch, so every other line stays as it was.
void Scale_2X_Interlaced(unsigned char const * source, unsigned char * dest, int rows, int width, int pitch);

// (?) As Scale_2X_Interlaced, each doubled row written twice (0x7E00A6):
// at `dest`, then (from RowMid, 4 * (width >> 1) bytes) half of `pitch`
// (a logical shift) further, `dest` moving on by that half twice a row.
void Scale_2X_Doubled(unsigned char const * source, unsigned char * dest, int rows, int width, int pitch);

// (?) A picture of `rows` rows doubled both ways (0x7E01FB): each source
// row doubled (RowA and RowB in turn), and between two doubled rows their
// blend (RowMid, Blend_Rows), each written 4 * (width >> 1) bytes wide,
// `dest` moving on by half of `pitch` (a logical shift) a line. Quirk
// kept: the last line is the doubling of the row after the last (the
// source read one row past `rows`), and the last row's own doubling is
// never written.
void Scale_2X_Interpolated(unsigned char const * source, unsigned char * dest, int rows, int width, int pitch);

} // namespace Interpolate
