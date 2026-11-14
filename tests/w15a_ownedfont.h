#pragma once

// Font data a test's BitFont owns. The font's destructor (0x433940) frees
// its default glyph with the game's free and its data, the symbol table, the
// glyphs and the block, with operator delete each, as LoadInternalData
// allocates them; a font must not point at a test's static or stack arrays
// when it dies. Own copies a test's font data into blocks made that way and
// Glyph copies a default glyph into a malloc'd block (MakeDefaultGlyph's
// kind). Drop frees what a font holds as the destructor would and leaves it
// without either, for a test that goes on with a font that has no data.

#include "bitfont/bitfont.h"

#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <new>

namespace W15aFont {

// Frees `font`'s default glyph and data as its destructor does; both are
// null afterwards.
inline void Drop(BitFont & font)
{
	std::free(font.DefaultGlyph);
	font.DefaultGlyph = nullptr;
	BitFont::InternalData * const data = font.InternalPTR;
	font.InternalPTR = nullptr;
	if (data != nullptr) {
		::operator delete(data->SymbolTable);
		::operator delete(data->Bitmaps);
		::operator delete(data);
	}
}

// Gives `font` font data of its own, a copy of `shape`: the block, a symbol
// table of 0x10000 words holding the first `symbolWords` words of shape's
// (the rest 0), and the first `glyphBytes` bytes of shape's glyphs. What the
// font held before is dropped first, its default glyph too. The answer is
// the font's own data: a test that changes the table or the glyphs after
// this changes them there.
inline BitFont::InternalData * Own(BitFont & font, BitFont::InternalData const & shape, std::size_t glyphBytes,
	std::size_t symbolWords = 0x10000)
{
	Drop(font);
	BitFont::InternalData * const data = static_cast<BitFont::InternalData *>(::operator new(sizeof(BitFont::InternalData)));
	*data = shape;
	data->SymbolTable = static_cast<unsigned short *>(::operator new(0x10000 * sizeof(unsigned short)));
	std::memset(data->SymbolTable, 0, 0x10000 * sizeof(unsigned short));
	if (shape.SymbolTable != nullptr) {
		std::memcpy(data->SymbolTable, shape.SymbolTable,
			(symbolWords < 0x10000 ? symbolWords : 0x10000) * sizeof(unsigned short));
	}
	data->Bitmaps = static_cast<unsigned char *>(::operator new(glyphBytes != 0 ? glyphBytes : 1));
	if (shape.Bitmaps != nullptr && glyphBytes != 0) {
		std::memcpy(data->Bitmaps, shape.Bitmaps, glyphBytes);
	}
	font.InternalPTR = data;
	return data;
}

// Gives `font` a default glyph of its own, a malloc'd copy of the `count`
// bytes at `bytes`, freeing the one it had; with null `bytes` the font is
// left without one.
inline void Glyph(BitFont & font, unsigned char const * bytes, std::size_t count)
{
	std::free(font.DefaultGlyph);
	font.DefaultGlyph = nullptr;
	if (bytes != nullptr) {
		font.DefaultGlyph = static_cast<unsigned char *>(std::malloc(count != 0 ? count : 1));
		std::memcpy(font.DefaultGlyph, bytes, count);
	}
}

} // namespace W15aFont
