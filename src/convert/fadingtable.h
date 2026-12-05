#pragma once

struct BytePalette;

// (?) A colour table that fades the palette toward one of its colours,
// with the shades of the house-colour range as the only answers
// (convert/fadingtable.cpp; nothing in the executable calls either
// function of this file but the second's use of the first). Index 0 and
// the indices above 0xF0 map to themselves; every other index i takes
// the colour palette[i] moved `fraction`/256 of the way toward
// palette[color % 256] (AdjustColor; only the low byte of `fraction`
// counts) and maps to the nearest (ColorDistance) of the entries 0xF0 ..
// 0xFE, the first of equally near ones. Writes the 256 bytes of `table`
// and answers it; a null `table` is answered at once. A __fastcall
// (palette in ECX, table in EDX). Named by behavior.
unsigned char * Build_Remap_Fading_Table(BytePalette const & palette, unsigned char * table, int color, int fraction);

// (?) The bytes Build_Remap_Fading_Tables needs for `count` entries: the
// key and a table each, (count + 1) x 256 (a __fastcall, the count in
// ECX). Nothing calls it (0x4C38D0). Named by behavior.
int Remap_Fading_Tables_Size(int count);

// (?) One entry of the table of tables below: the index the table is
// for, the colour to fade toward and how far (/256). Four bytes; the
// fourth is not read. Named by behavior.
struct RemapFadeEntry
{
	unsigned char Index;     // +0x00
	unsigned char Color;     // +0x01
	unsigned char Fraction;  // +0x02
	unsigned char Unused;    // +0x03
};

// (?) A key of 256 bytes followed by one fading table per entry: the key
// is 0xFF throughout but at each entry's Index, which holds the entry's
// number (its low byte; a later entry with the same index wins); table
// k + 1 is Build_Remap_Fading_Table(palette, Color, Fraction) of entry k.
// Without entries (null or a count of 0) `buffer` is answered untouched.
// A null `buffer` is allocated ((count + 1) x 256 bytes, operator new
// 0x7C8E17; null when that fails, answered as such). A __fastcall
// (palette in ECX, entries in EDX). Named by behavior.
unsigned char * Build_Remap_Fading_Tables(BytePalette const & palette, RemapFadeEntry const * entries, int count,
	unsigned char * buffer);

// (?) 0x4C3AD0: a colour table that fades the whole palette toward one of
// its colours: every index i (0 included) takes palette[i] moved
// `fraction`/256 of the way toward palette[color % 256] (C's remainder;
// ColorStruct::Adjust) and maps to the nearest entry of the whole palette
// (ClosestPaletteIndex, 0x626200). Writes the 256 bytes of `table` and
// answers it; a null `table` is answered at once. A __fastcall (palette
// in ECX, table in EDX). Nothing calls it. Named by behavior.
unsigned char * Build_Fading_Table(BytePalette const & palette, unsigned char * table, int color, int fraction);

// (?) 0x4C3B60: Build_Fading_Table with index 0 kept transparent: 0 maps
// to 0 and the fade runs over indices 1 .. 255. `table` is not checked.
// Answers it. A __fastcall (palette in ECX, table in EDX). Nothing calls
// it. Named by behavior.
unsigned char * Build_Fading_Table_Keep_Zero(BytePalette const & palette, unsigned char * table, int color,
	int fraction);

// (?) 0x4C38E0: Build_Remap_Fading_Tables over the whole palette: the same
// key and allocation, each table Build_Fading_Table_Keep_Zero's (in line)
// for the entry's Color and Fraction. A __fastcall (palette in ECX,
// entries in EDX). Nothing calls it. Named by behavior.
unsigned char * Build_Fading_Tables(BytePalette const & palette, RemapFadeEntry const * entries, int count,
	unsigned char * buffer);
