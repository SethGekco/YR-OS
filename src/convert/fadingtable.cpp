// Fading tables onto the house-colour range (wave 23b, lower range). See
// convert/fadingtable.h.
#include "convert/fadingtable.h"

#include "color/colorstruct.h"
#include "convert/bytepalette.h"
#include "runtime/fixes.h"

#include <cstring>
#include <new>

// gamemd 0x4C37D0 Build_Remap_Fading_Table(BytePalette const &, unsigned char *, int, int) (?)
unsigned char * Build_Remap_Fading_Table(BytePalette const & palette, unsigned char * table, int color, int fraction)
{
	if (table == nullptr) {
		return table;
	}
	for (int index = 0; index < 0x100; ++index) {
		if (index > 0xF0 || index == 0) {
			table[index] = static_cast<unsigned char>(index);
			continue;
		}
		ColorStruct faded = palette.Entries[index];
		// The executable takes C's remainder (`and 0x800000FF`): a negative
		// `color` reads before the palette (the table builder below passes
		// bytes only).
		int toward = color % 256;
		if constexpr (Fixes::Enabled) {
			// FIX RemapFadeNegativeColor: the executable reads the palette
			// entry at C's remainder of a negative `color` (before the
			// palette); this takes the colour's low byte.
			if (toward < 0) {
				toward = color & 0xFF;
			}
		}
		AdjustColor(faded, fraction, palette.Entries[toward]); // 0x6612C0
		int best = -1;
		int bestDistance = 0;
		for (int candidate = 0xF0; candidate < 0xFF; ++candidate) {
			int const distance = ColorDistance(palette.Entries[candidate], faded); // 0x661350
			if (best == -1 || distance < bestDistance) {
				best = candidate;
				bestDistance = distance;
			}
		}
		table[index] = static_cast<unsigned char>(best);
	}
	return table;
}

// gamemd 0x4C3A20 Build_Remap_Fading_Tables(BytePalette const &, RemapFadeEntry const *, int, unsigned char *) (?)
unsigned char * Build_Remap_Fading_Tables(BytePalette const & palette, RemapFadeEntry const * entries, int count,
	unsigned char * buffer)
{
	if (count == 0 || entries == nullptr) {
		return buffer;
	}
	if (buffer == nullptr) {
		buffer = static_cast<unsigned char *>(::operator new(static_cast<std::size_t>((count + 1) << 8), std::nothrow));
		if (buffer == nullptr) {
			return buffer;
		}
	}
	std::memset(buffer, 0xFF, 0x100); // rep stos of 0x40 words
	for (int k = 0; k < count; ++k) {
		buffer[entries[k].Index] = static_cast<unsigned char>(k);
		Build_Remap_Fading_Table(palette, buffer + 0x100 * (k + 1), entries[k].Color, entries[k].Fraction);
	}
	return buffer;
}

// gamemd 0x4C38D0 Remap_Fading_Tables_Size(int) (?)
int Remap_Fading_Tables_Size(int count)
{
	return (count + 1) << 8; // lea, shl
}

namespace {

// The palette entry C's remainder of `color` picks; a negative `color`
// gives a negative remainder and reads before the palette, as in the
// executable (FIX RemapFadeNegativeColor takes the low byte instead).
ColorStruct const & Fade_Toward(BytePalette const & palette, int color)
{
	int toward = color % 256;
	if constexpr (Fixes::Enabled) {
		// FIX RemapFadeNegativeColor: as in Build_Remap_Fading_Table.
		if (toward < 0) {
			toward = color & 0xFF;
		}
	}
	return palette.Entries[toward];
}

} // namespace

// gamemd 0x4C3AD0 Build_Fading_Table(BytePalette const &, unsigned char *, int, int) (?)
unsigned char * Build_Fading_Table(BytePalette const & palette, unsigned char * table, int color, int fraction)
{
	if (table == nullptr) {
		return table;
	}
	ColorStruct const & toward = Fade_Toward(palette, color);
	for (int index = 0; index < 0x100; ++index) {
		ColorStruct faded = palette.Entries[index]; // index % 256 in the executable
		AdjustColor(faded, fraction, toward); // 0x6612C0
		table[index] = static_cast<unsigned char>(ClosestPaletteIndex(palette.Entries, faded)); // 0x626200
	}
	return table;
}

// gamemd 0x4C3B60 Build_Fading_Table_Keep_Zero(BytePalette const &, unsigned char *, int, int) (?)
unsigned char * Build_Fading_Table_Keep_Zero(BytePalette const & palette, unsigned char * table, int color,
	int fraction)
{
	ColorStruct const toward = Fade_Toward(palette, color); // a copy
	table[0] = 0; // unchecked
	for (int index = 1; index < 0x100; ++index) {
		ColorStruct faded = palette.Entries[index];
		AdjustColor(faded, fraction, toward); // 0x6612C0
		table[index] = static_cast<unsigned char>(ClosestPaletteIndex(palette.Entries, faded)); // 0x626200
	}
	return table;
}

// gamemd 0x4C38E0 Build_Fading_Tables(BytePalette const &, RemapFadeEntry const *, int, unsigned char *) (?)
unsigned char * Build_Fading_Tables(BytePalette const & palette, RemapFadeEntry const * entries, int count,
	unsigned char * buffer)
{
	if (count == 0 || entries == nullptr) {
		return buffer;
	}
	if (buffer == nullptr) {
		buffer = static_cast<unsigned char *>(::operator new(static_cast<std::size_t>((count + 1) << 8), std::nothrow)); // 0x7C8E17
		if (buffer == nullptr) {
			return buffer;
		}
	}
	std::memset(buffer, 0xFF, 0x100); // rep stos of 0x40 words
	for (int k = 0; k < count; ++k) {
		buffer[entries[k].Index] = static_cast<unsigned char>(k);
		// 0x4C3B60 in line; the colour is a byte, so its remainder is too.
		Build_Fading_Table_Keep_Zero(palette, buffer + 0x100 * (k + 1), entries[k].Color, entries[k].Fraction);
	}
	return buffer;
}
