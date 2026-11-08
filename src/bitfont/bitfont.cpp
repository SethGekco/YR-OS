#include "bitfont/bitfont.h"

#include "graphics/surface.h"

// gamemd 0x433CF0 BitFont::GetTextDimension(wchar_t const *, int *, int *, int) const
bool BitFont::GetTextDimension(WideChar const * text, int * width, int * height, int maxWidth) const
{
	InternalData const * const data = InternalPTR;
	if (data == nullptr || text == nullptr) {
		if (height != nullptr) {
			*height = 0;
		}
		if (width != nullptr) {
			*width = 0;
		}
		return false;
	}

	int const lineHeight = LineHeight;
	int x = 0;              // pen position on the current line
	int charsOnLine = 0;    // glyphs placed on the current line
	int widest = 0;         // the result width so far
	int totalHeight = lineHeight;
	WideChar const * lastSpace = nullptr; // just past the last space on this line, for wrapping
	int widestAtSpace = 0;  // `widest` as it was at that space
	WideChar previous = 0;

	WideChar const * at = text;
	for (;;) {
		WideChar const c = *at;
		if (c == 0) {
			if (width != nullptr) {
				*width = widest;
			}
			if (height != nullptr) {
				*height = totalHeight;
			}
			return true;
		}
		WideChar const * next = at + 1;

		switch (c) {
		case 9: // tab: to the next multiple of TabWidth
			x += TabWidth;
			x -= x % TabWidth;
			break;

		case 10:
		case 13:
			// A line feed right after a carriage return is part of the same
			// break. (The test is only against the previous character.)
			if (previous != 13) {
				x = 0;
				charsOnLine = 0;
				totalHeight += lineHeight;
			}
			break;

		case 0x20:
			lastSpace = next;
			widestAtSpace = widest;
			[[fallthrough]]; // a space is measured like any glyph

		default: {
			// The symbol table is indexed by the full 16-bit character
			// without a range check, as in the original.
			unsigned char const * glyph = nullptr;
			unsigned const symbol = data->SymbolTable[c];
			if (symbol != 0) {
				glyph = data->Bitmaps + data->SymbolDataSize * (symbol - 1);
			}
			if (glyph == nullptr) {
				glyph = DefaultGlyph;
			}
			if (glyph != nullptr) {
				++charsOnLine;
				x += CharSpacing + glyph[0];
				if (maxWidth == 0 || x <= maxWidth) {
					if (widest < x) {
						widest = x;
					}
				} else {
					// Past the limit: wrap. Back at the last space when there
					// is one, otherwise before this glyph; a glyph that is
					// alone on its line and still too wide stays.
					if (lastSpace == nullptr) {
						if (charsOnLine > 1) {
							x -= CharSpacing + glyph[0];
							next = at; // measure this glyph again on the new line
						}
						if (widest < x) {
							widest = x;
						}
					} else if (charsOnLine > 1) {
						// Quirk: the result width falls back to what it was
						// at the space, even if this line had grown wider.
						widest = widestAtSpace;
						next = lastSpace;
					}
					x = 0;
					charsOnLine = 0;
					totalHeight += lineHeight;
					lastSpace = nullptr;
				}
			}
			break;
		}
		}

		at = next;
		previous = c;
	}
}

// gamemd 0x4346C0 BitFont::GetCharacterBitmap(wchar_t)
unsigned char * BitFont::GetCharacterBitmap(WideChar character) const
{
	InternalData const * const data = InternalPTR;
	if (data == nullptr) {
		return nullptr;
	}
	// The symbol table is indexed by the 16-bit character; 0 means no glyph.
	unsigned const symbol = data->SymbolTable[character & 0xFFFF];
	if (symbol == 0) {
		return nullptr;
	}
	return data->Bitmaps + data->SymbolDataSize * (symbol - 1);
}

// gamemd 0x433CA0 BitFont::SetBounds(LTRBStruct const *) (?)
void BitFont::SetBounds(LTRBStruct const * bounds)
{
	if (bounds != nullptr) {
		Bounds = *bounds;
	} else {
		Bounds = LTRBStruct{0, 0, 0, 0};
	}
}

// gamemd 0x434990 BitFont::UnLock(Surface *)
bool BitFont::UnLock(Surface * surface)
{
	// The surface's Unlock is vtable slot 0x60/4; the pseudocode shows no
	// return value, but its result is still in the register when the
	// function returns, and YRpp declares a bool.
	bool const unlocked = surface->Unlock();
	pGraphBuffer = nullptr;
	PitchDiv2 = 0;
	return unlocked;
}

// gamemd 0x433C70 BitFont::SetColor(unsigned short)
unsigned short BitFont::SetColor(unsigned short color)
{
	unsigned short const previous = Color;
	Color = color;
	return previous;
}
