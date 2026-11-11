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

BitFont * BitFont::Instance = nullptr; // 0x89C4D0

// gamemd 0x433ED0 BitFont::GetTextWidth(wchar_t const *, int) const (?)
int BitFont::GetTextWidth(WideChar const * text, int maxWidth) const
{
	// The executable passes the address of its own `maxWidth` argument as
	// the width to fill in and returns it.
	int width = maxWidth;
	GetTextDimension(text, &width, nullptr, maxWidth);
	return width;
}

// gamemd 0x433F50 BitFont::FitTextLength(wchar_t const *, int, int, int) const (?)
int BitFont::FitTextLength(WideChar const * text, int maxWidth, int maxChars, int wholeWords) const
{
	InternalData const * const data = InternalPTR;
	if (data == nullptr || text == nullptr) {
		return 0;
	}
	int x = 0;
	int count = 0;
	WideChar const * at = text;
	WideChar c = *at;
	if (c == 0) {
		return 0;
	}
	for (;;) {
		if (c == 9) {
			x += TabWidth;
			x -= x % TabWidth;
		} else if (c != 10 && c != 13) {
			unsigned char const * glyph = nullptr;
			unsigned const number = data->SymbolTable[c];
			if (number != 0) {
				glyph = data->Bitmaps + data->SymbolDataSize * (number - 1);
			}
			if (glyph == nullptr) {
				glyph = DefaultGlyph;
			}
			if (glyph != nullptr) {
				x += CharSpacing + *glyph;
			}
		}
		int const next = count + 1;
		if (maxWidth < x) {
			break;
		}
		if (maxChars != 0 && next == maxChars) {
			return next;
		}
		if (wholeWords != 0 && (c == 13 || c == 10)) {
			return next;
		}
		++at;
		c = *at;
		count = next;
		if (c == 0) {
			return next;
		}
	}
	// The character at `at` did not fit; `count` characters before it did.
	if (wholeWords != 0 && c > 0x20 && count != 0) {
		int back = count;
		for (;;) {
			--at;
			if (*at <= 0x20) {
				break;
			}
			--back;
			if (back == 0) {
				return count; // no break on the line: cut inside the word
			}
		}
		if (back != 0) {
			count = back;
		}
	}
	return count;
}

// gamemd 0x434110 BitFont::SetField20(int)
void BitFont::SetField20(int value)
{
	field_20 = value;
}

// gamemd 0x433C90 BitFont::SetField41(bool) (?)
bool BitFont::SetField41(bool value)
{
	bool const old = field_41;
	field_41 = value;
	return old;
}

#include "color/colorstruct.h"
#include "drawing/drawing.h"

// gamemd 0x434840 BitFont::ClipBounds(LTRBStruct *, LTRBStruct const *, LTRBStruct const *) (?)
bool BitFont::ClipBounds(LTRBStruct * result, LTRBStruct const * a, LTRBStruct const * b)
{
	if (a->Top <= b->Bottom && b->Top <= a->Bottom && a->Left <= b->Right && b->Left <= a->Right) {
		*result = *a;
		if (result->Top < b->Top) {
			result->Top = b->Top;
		}
		if (result->Left < b->Left) {
			result->Left = b->Left;
		}
		if (b->Bottom < result->Bottom) {
			result->Bottom = b->Bottom;
		}
		if (b->Right < result->Right) {
			result->Right = b->Right;
		}
		return true;
	}
	*result = LTRBStruct{0, 0, -1, -1};
	return false;
}

// gamemd 0x4348F0 BitFont::Lock(Surface *)
void BitFont::Lock(Surface * surface)
{
	pGraphBuffer = static_cast<short *>(surface->Lock(0, 0));              // slot 23
	PitchDiv2 = static_cast<int>(static_cast<unsigned>(surface->GetPitch()) >> 1); // slot 29
	LTRBStruct whole{0, 0, 0, 0};
	whole.Right = surface->GetWidth() - 1;   // slot 31
	whole.Bottom = surface->GetHeight() - 1; // slot 32
	if (Bounds.Left == 0 && Bounds.Top == 0 && Bounds.Right == 0 && Bounds.Bottom == 0) {
		Bounds = whole;
		return;
	}
	ClipBounds(&Bounds, &Bounds, &whole);
}

// gamemd 0x434120 BitFont::Blit(wchar_t, int, int, int)
int BitFont::Blit(WideChar character, int x, int y, int color)
{
	if (character == 9) {
		// Deliberate: a tab width of 0 leaves the pen where it is (the
		// original divides by zero).
		if (TabWidth == 0) {
			return x;
		}
		x += TabWidth;
		return x - (x - field_20) % TabWidth;
	}
	unsigned short ink = Color;
	if (color != -1) {
		ink = static_cast<unsigned short>(color);
	}
	InternalData const * const data = InternalPTR;
	unsigned char const * glyph = nullptr;
	if (data != nullptr) {
		unsigned const number = data->SymbolTable[character];
		if (number != 0) {
			glyph = data->Bitmaps + data->SymbolDataSize * static_cast<int>(number - 1);
		}
	}
	if (glyph == nullptr) {
		ink ^= 0x5555;
		glyph = DefaultGlyph;
		if (glyph == nullptr) {
			return x;
		}
	}
	if (pGraphBuffer == nullptr) {
		return x;
	}
	// The executable reads the font's height through InternalPTR
	// unchecked here: a default glyph without font data faults. Nothing
	// is drawn then and the pen stays.
	if (data == nullptr) {
		return x;
	}
	unsigned char const * rows = glyph + 1;
	int height = data->FontHeight; // +0x08
	int const width = glyph[0];
	unsigned short * const pixels = reinterpret_cast<unsigned short *>(pGraphBuffer);

	// One row: bit 7 of each byte is the leftmost of its eight pixels; a
	// zero byte is skipped whole. The first pixel of a byte is drawn
	// before the remaining width is looked at.
	auto const row = [ink, width](unsigned short * to, unsigned char const * from, int px, LTRBStruct const * clip) {
		int left = width;
		do {
			unsigned const bits = *from;
			if (bits != 0) {
				for (int k = 0; k < 8; ++k) {
					if (k != 0 && left - k < 1) {
						break;
					}
					if ((bits & (0x80u >> k)) != 0 && (clip == nullptr || (clip->Left <= px + k && px + k <= clip->Right))) {
						to[k] = ink;
					}
				}
			}
			left -= 8;
			px += 8;
			to += 8;
			++from;
		} while (left > 0);
	};

	if (field_41) {
		LTRBStruct const box{x, y, x + width - 1, y + height - 1};
		LTRBStruct clip;
		if (!ClipBounds(&clip, &box, &Bounds)) {
			return x + width + CharSpacing;
		}
		if (box.Left < clip.Left || clip.Right < box.Right || box.Top < clip.Top || clip.Bottom < box.Bottom) {
			int const skipped = clip.Top - box.Top;
			rows += GlyphRowBytes * skipped;
			unsigned short * to = pixels + (PitchDiv2 * (y + skipped) + x);
			for (int n = clip.Bottom - clip.Top + 1; n != 0; --n) {
				row(to, rows, x, &clip);
				rows += GlyphRowBytes;
				to += PitchDiv2;
			}
			return x + width + CharSpacing;
		}
	}
	unsigned short * to = pixels + (PitchDiv2 * y + x);
	// Deliberate: a negative height draws nothing (the original's count
	// runs through zero the long way round).
	for (; height > 0; --height) {
		row(to, rows, x, nullptr);
		rows += GlyphRowBytes;
		to += PitchDiv2;
	}
	return x + width + CharSpacing;
}

// gamemd 0x434500 BitFont::PrintFaded(wchar_t const *, int, int, int, int) (?)
int BitFont::PrintFaded(WideChar const * text, int x, int y, int maxChars, int fade)
{
	unsigned short const saved = Color;
	int count = 0;
	WideChar character = *text++;
	if (character != 0) {
		int remaining = fade - 1;
		int ratio = (9 - fade) * 31;
		do {
			if (fade != 0) {
				if (count >= fade) {
					Color = saved;
					int rest = 0;
					GetTextDimension(text, &rest, nullptr, 0);
					return rest + x;
				}
				if (remaining < 8) {
					// The colour's channels, taken apart with the pixel
					// format's shifts (in 16 bits, then cut to a byte),
					// are moved toward white and packed again.
					auto const channel = [saved](int left, int right) {
						unsigned const down = (left & 0x1F) < 16 ? static_cast<unsigned>(saved) >> (left & 0x1F) : 0u;
						unsigned const low = down & 0xFFu;
						return static_cast<unsigned char>((right & 0x1F) < 8 ? low << (right & 0x1F) : 0u);
					};
					ColorStruct mixed{channel(Drawing::RedShiftLeft, Drawing::RedShiftRight),
						channel(Drawing::GreenShiftLeft, Drawing::GreenShiftRight),
						channel(Drawing::BlueShiftLeft, Drawing::BlueShiftRight)};
					static ColorStruct const White{0xFF, 0xFF, 0xFF}; // 0xA80220
					AdjustColor(mixed, ratio, White);
					auto const pack = [](unsigned char value, int right, int left) {
						unsigned const down = (right & 0x1F) < 8 ? static_cast<unsigned>(value) >> (right & 0x1F) : 0u;
						return down << (left & 0x1F);
					};
					Color = static_cast<unsigned short>(pack(mixed.G, Drawing::GreenShiftRight, Drawing::GreenShiftLeft)
						| pack(mixed.B, Drawing::BlueShiftRight, Drawing::BlueShiftLeft)
						| pack(mixed.R, Drawing::RedShiftRight, Drawing::RedShiftLeft));
				}
				ratio += 31;
				++count;
				--remaining;
			}
			if (character != 13 && character != 10) {
				x = Blit(character, x, y, -1);
			}
			if (maxChars != 0 && --maxChars == 0) {
				break;
			}
			character = *text++;
		} while (character != 0);
	}
	Color = saved;
	return x;
}

BitText BitText::Instance; // 0x89C4B8

// gamemd 0x434B90 BitText::Print(BitFont *, Surface *, wchar_t const *, int, int, int, int)
int BitText::Print(BitFont * font, Surface * surface, WideChar const * text, int x, int y, int maxChars, int fade)
{
	if (font == nullptr) {
		return x;
	}
	font->Lock(surface);
	font->SetField20(x);
	int const end = font->PrintFaded(text, x, y, maxChars, fade);
	font->UnLock(surface);
	return end;
}
