#pragma once

// Reading printed text back off the pixels (wave 15a). A surface over
// memory (16-bit pixels, Blank where nothing was drawn; fills are recorded,
// not drawn) and a font whose glyph for each character from ' ' to '~' is
// one column wide and eight rows high with the character's code in its
// rows (bit r in row r), no spacing: a text printed at (x, y) is read
// back column by column from x, rows y to y + 7, until a column without
// ink. Lines printed fewer than eight rows apart overlap and cannot be
// read. The font is installed as BitFont::Instance for the fixture's
// life; its data is its own (w15a_ownedfont.h).
#include "bitfont/bitfont.h"
#include "core/basicstructures.h"
#include "graphics/surface.h"
#include "runtime/structures.h"
#include "w15a_ownedfont.h"

#include <cstddef>
#include <string>
#include <vector>

namespace W15aText {

struct Page : Surface
{
	static constexpr unsigned short Blank = 0xBEEF;

	struct Fill
	{
		RectangleStruct Rect;
		unsigned Color;
	};

	Page(int width, int height)
		: Surface(width, height), Pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), Blank)
	{
	}

	void * Lock(int, int) override { return Pixels.data(); }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
	int GetPitch() const override { return Width * 2; }
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		Fills.push_back(Fill{rect, color});
		return true;
	}

	unsigned short At(int x, int y) const
	{
		return Pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(Width) + static_cast<std::size_t>(x)];
	}

	// The code drawn in column `x` from row `y` (0 for none).
	unsigned Column(int x, int y) const
	{
		unsigned code = 0;
		for (int row = 0; row < 8 && y + row < Height; ++row) {
			if (At(x, y + row) != Blank) {
				code |= 1u << row;
			}
		}
		return code;
	}

	// The text whose first column is at (x, y).
	std::u16string Text(int x, int y) const
	{
		std::u16string text;
		for (; x < Width; ++x) {
			unsigned const code = Column(x, y);
			if (code == 0) {
				break;
			}
			text.push_back(static_cast<char16_t>(code));
		}
		return text;
	}

	// The colour of the first drawn pixel of column `x` from row `y`;
	// Blank for none.
	unsigned short Ink(int x, int y) const
	{
		for (int row = 0; row < 8 && y + row < Height; ++row) {
			if (At(x, y + row) != Blank) {
				return At(x, y + row);
			}
		}
		return Blank;
	}

	// Whether nothing at all was drawn.
	bool Empty() const
	{
		for (unsigned short const pixel : Pixels) {
			if (pixel != Blank) {
				return false;
			}
		}
		return true;
	}

	void Clear()
	{
		Pixels.assign(Pixels.size(), Blank);
		Fills.clear();
	}

	std::vector<unsigned short> Pixels;
	std::vector<Fill> Fills;
};

struct Font
{
	Font()
		: Symbols(0x10000, 0), Bitmaps(static_cast<std::size_t>(Glyphs) * GlyphBytes, 0)
	{
		for (int c = First; c < First + Glyphs; ++c) {
			std::size_t const glyph = static_cast<std::size_t>(c - First);
			Symbols[static_cast<std::size_t>(c)] = static_cast<unsigned short>(glyph + 1);
			unsigned char * const bytes = &Bitmaps[glyph * GlyphBytes];
			bytes[0] = 1; // one column wide
			for (int row = 0; row < 8; ++row) {
				bytes[1 + row] = (c >> row & 1) != 0 ? 0x80 : 0;
			}
		}
		Data.FontHeight = 8;
		Data.SymbolDataSize = GlyphBytes;
		Data.SymbolTable = Symbols.data();
		Data.Bitmaps = Bitmaps.data();
		W15aFont::Own(Instance, Data, Bitmaps.size());
		Instance.GlyphRowBytes = 1;
		Instance.LineHeight = 8;
		Instance.TabWidth = 8;
		Instance.CharSpacing = 0;
		Saved = BitFont::Instance;
		BitFont::Instance = &Instance;
	}

	~Font()
	{
		BitFont::Instance = Saved;
	}

	Font(Font const &) = delete;
	Font & operator=(Font const &) = delete;

	static constexpr int First = 0x20;
	static constexpr int Glyphs = 0x7F - 0x20;
	static constexpr int GlyphBytes = 9;

	std::vector<unsigned short> Symbols;
	std::vector<unsigned char> Bitmaps;
	BitFont::InternalData Data{};
	BitFont Instance;
	BitFont * Saved = nullptr;
};

} // namespace W15aText
