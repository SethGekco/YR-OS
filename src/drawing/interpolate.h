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
class Surface;
struct BytePalette;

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

// (?) Set while Table must be loaded or built before it is used
// (0xA9F91C, the byte after Table; zero in the image, so the C code below
// neither loads nor builds it until something sets it). Named by behavior.
extern bool TableStale; // 0xA9F91C

// (?) Which doubler Scale_Surface uses (0xA9F920, zero in the image): 0
// Scale_2X_Interlaced, 1 Scale_2X_Doubled, 2 Scale_2X_Interpolated, any
// other none. Named by behavior.
extern int Mode; // 0xA9F920

// (?) The table read from the file `name` (CCFileClass): when it exists,
// opened for reading, 0x10000 bytes read into Table, closed, and
// TableStale cleared. A __fastcall (`name` in ECX). No caller in the
// executable reaches it. Named by behavior.
void Load_Table(char const * name);

// (?) Table written to the file `name` (0x10000 bytes) when no such file
// exists yet: opened for writing, written, closed. A __fastcall. No
// caller in the executable reaches it. Named by behavior.
void Save_Table(char const * name);

// (?) The C code's own build of Table from Palette (0x538D40): entry
// i * 256 + j is the palette colour nearest (the least sum of squared
// differences, in ints) to the mean of colours i and j, each component
// (P[i] + P[j]) >> 1 without wrapping; of equal distances the first
// colour wins, and none at a distance of 500000 or more (colour 0 then).
// TableStale is cleared. Named by behavior.
void Build_Table_C();

// (?) The 8-bit `source` surface doubled onto `dest` (a __fastcall:
// `source` in ECX, `dest` in EDX, `tableFile` on the stack). While
// TableStale is set the table is first loaded from `tableFile` (when one
// is given: Load_Table's steps in line) and, when that leaves it stale,
// built (Build_Table_C); then with a `tableFile` the table is saved to it
// unless the file exists (Save_Table's steps in line). After Wait_Blit
// both surfaces are locked at (0, 0) (slot 23); with both, the doubler of
// Mode runs from the source's pixels into the destination's for the
// source's height (slot 32) rows of its width (slot 31), at twice the
// destination's pitch (slot 29). Each surface locked is unlocked (slot
// 24), the source first. No caller in the executable reaches it. Named
// by behavior.
void Scale_Surface(Surface * source, Surface * dest, char const * tableFile);

// (?) Every entry of `palette` made brighter or darker: its value (HSV,
// ColorToHSV 0x6613A0) times `factor` (the byte times the double, _ftol),
// held to 0..255, and the entry made again from the hue, saturation and
// new value (HsvColor::ToRgb, 0x517440). A __thiscall on the palette with
// the double on the stack (ret 8); it lies among this module's functions.
// No caller in the executable reaches it. Named by behavior.
void Scale_Palette_Value(BytePalette & palette, double factor);

} // namespace Interpolate
