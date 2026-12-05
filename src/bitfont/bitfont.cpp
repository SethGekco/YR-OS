#include "bitfont/bitfont.h"

#include "color/colorstruct.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "runtime/fixes.h"

namespace {

// The colour the fades move toward (YRpp RGBClass::White, the three bytes
// 0xFF at 0xA80220).
ColorStruct const White{0xFF, 0xFF, 0xFF}; // 0xA80220

// A channel of a packed colour as the fades take it apart: shifted down by
// the pixel format's left shift in 16 bits, cut to a byte, shifted up by
// its right shift in 8 bits. The x86 masks both counts to five bits; a
// 16-bit shift of 16 or more, and an 8-bit one of 8 or more, leaves 0.
unsigned char Channel(unsigned short color, int left, int right)
{
	unsigned const down = (left & 0x1F) < 16 ? static_cast<unsigned>(color) >> (left & 0x1F) : 0u;
	unsigned const low = down & 0xFFu;
	return static_cast<unsigned char>((right & 0x1F) < 8 ? low << (right & 0x1F) : 0u);
}

} // namespace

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

// gamemd 0x433C80 BitFont::SetDefaultColor2(unsigned short) (?)
unsigned short BitFont::SetDefaultColor2(unsigned short color)
{
	DefaultColor2 = color; // +0x26
	return Color;          // +0x24; quirk: not the old DefaultColor2
}

// gamemd 0x433CE0 BitFont::SetBool40(bool) (?)
bool BitFont::SetBool40(bool value)
{
	bool const old = Bool_40; // +0x40
	Bool_40 = value;
	return old;
}

// gamemd 0x434100 BitFont::SetTabWidth(int) (?)
int BitFont::SetTabWidth(int width)
{
	int const old = TabWidth; // +0x28
	TabWidth = width;
	return old;
}

// gamemd 0x434790 BitFont::ToggleColor(unsigned short *) (?)
unsigned char * BitFont::ToggleColor(unsigned short * color) const
{
	if (color != nullptr) {
		*color ^= 0x5555;
	}
	return DefaultGlyph; // +0x08
}

// gamemd 0x4347B0 BitFont::WidenSpace() (?)
void BitFont::WidenSpace()
{
	if (InternalPTR == nullptr) {
		return;
	}
	++LineHeight; // +0x1C
	unsigned char * const space = GetCharacterBitmap(u' '); // 0x4346C0 in line
	if constexpr (Fixes::Enabled) {
		// FIX BitFontWidenNoSpace: without a glyph for the space the
		// executable increments the byte at address 0 (a fault); this
		// leaves the glyphs alone.
		if (space == nullptr) {
			return;
		}
	}
	++*space;
}

// gamemd 0x4347E0 BitFont::SetWideSpace() (?)
void BitFont::SetWideSpace()
{
	InternalData const * const data = InternalPTR;
	if (data == nullptr) {
		return;
	}
	++LineHeight; // +0x1C
	unsigned char const * const space = GetCharacterBitmap(u' ');   // 0x4346C0 in line
	unsigned char * const wide = GetCharacterBitmap(0x3000);         // the ideographic space
	if (wide == nullptr) {
		return;
	}
	if (space != nullptr) {
		*wide = static_cast<unsigned char>(*space << 1);
	} else {
		*wide = static_cast<unsigned char>(data->FontWidth); // +0x00, its low byte
	}
}

// gamemd 0x4349F0 BitFont::SetDefaults() (?)
void BitFont::SetDefaults()
{
	InternalPTR = nullptr;  // +0x04
	field_20 = 0;           // +0x20
	pGraphBuffer = nullptr; // +0x0C
	DefaultGlyph = nullptr; // +0x08
	Color = 0x7FFF;         // +0x24
	DefaultColor2 = 0x3555; // +0x26
	TabWidth = 0x40;        // +0x28
	Bool_40 = true;         // +0x40
	field_41 = true;        // +0x41
	GlyphRowBytes = 1;      // +0x18
	LineHeight = 1;         // +0x1C
	Bounds = LTRBStruct{0, 0, 0, 0}; // SetRect (0x7E14B4)
	CharSpacing = 1;        // +0x2C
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
		if constexpr (Fixes::Enabled) {
			// FIX BitFontBlitTabZero: the executable divides by a tab width
			// of 0 (an integer divide fault); this leaves the pen where it is.
			if (TabWidth == 0) {
				return x;
			}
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
	// unchecked here: a default glyph without font data faults.
	if constexpr (Fixes::Enabled) {
		// FIX BitFontBlitNoData: the executable reads the font's height
		// through a null InternalPTR for a default glyph without font data
		// (a fault); this draws nothing and leaves the pen where it is.
		if (data == nullptr) {
			return x;
		}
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
	// The count runs until it is 0: a negative height runs through zero
	// the long way round, as in the executable.
	if constexpr (Fixes::Enabled) {
		// FIX BitFontBlitNegativeHeight: the executable counts a negative
		// font height down through zero the long way round (writing far
		// past the surface); this draws nothing for it.
		if (height < 0) {
			height = 0;
		}
	}
	for (; height != 0; --height) {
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

// gamemd 0x434AD0 BitText::BitText()
void BitText::Construct()
{
	BitFont::Instance = new BitFont("GAME.FNT"); // 0x7C8E17 (0x44 bytes), 0x433880; 0x89C4D0
}

// gamemd 0x435560 BitText::~BitText() (deleting)
// gamemd 0x434B10 BitText::~BitText() (?)
// (?) no caller in the executable; slot 0 of the vtable 0x7E3A80. The
// plain destructor 0x434B10 (nothing calls it either) is Destroy(0).
BitText * BitText::Destroy(unsigned flags)
{
	// The store of the vtable (0x7E3A80) has no counterpart here.
	BitFont * const font = BitFont::Instance; // 0x89C4D0
	if (font != nullptr) {
		delete font; // slot 0 with 1
	}
	if (BitFont::Instance == font) {
		BitFont::Instance = nullptr;
	}
	if ((flags & 1) != 0) {
		::operator delete(this); // 0x7C8B3D
	}
	return this;
}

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

// gamemd 0x434B40 BitText::PrintChar(BitFont *, Surface *, wchar_t, int, int) (?)
int BitText::PrintChar(BitFont * font, Surface * surface, WideChar character, int x, int y)
{
	if (font == nullptr) {
		return x;
	}
	font->Lock(surface);                          // 0x4348F0
	font->SetField20(x);                          // 0x434110
	int const end = font->Blit(character, x, y, -1); // 0x434120
	font->UnLock(surface);                        // 0x434990
	return end;
}

// gamemd 0x434BF0 BitText::PrintBold(BitFont *, Surface *, wchar_t const *, int, int, int) (?)
int BitText::PrintBold(BitFont * font, Surface * surface, WideChar const * text, int x, int y, int maxChars)
{
	if (font == nullptr) {
		return 0;
	}
	if (!font->Bool_40) {
		font->Lock(surface);
		font->SetField20(x);
		int const end = font->PrintFaded(text, x, y, maxChars, 0); // 0x434500
		font->UnLock(surface);
		return end;
	}
	font->CharSpacing = 2; // +0x2C
	font->Lock(surface);
	font->SetField20(x);
	font->PrintFaded(text, x, y, maxChars, 0);
	font->UnLock(surface);
	font->Lock(surface);
	font->SetField20(x + 1);
	int const end = font->PrintFaded(text, x + 1, y, maxChars, 0);
	font->UnLock(surface);
	font->CharSpacing = 1; // not what it held
	return end;
}

// gamemd 0x434CD0 BitText::DrawText(BitFont *, Surface *, wchar_t const *, int, int, int, int, char, int, int)
bool BitText::DrawText(BitFont * font, Surface * surface, WideChar const * text, int x, int y, int width, int height,
	char flags, int maxChars, int fade)
{
	if (font == nullptr || text == nullptr) {
		return false;
	}
	font->Lock(surface);
	font->SetField20(x);
	unsigned short const color = font->Color; // +0x24, read once

	int lineWidth = 0;    // the measured width of the line so far
	int glyphs = 0;       // characters with a glyph on the line
	int drawn = 0;        // characters drawn by the whole call
	int used = 0;         // the height of the lines finished
	WideChar const * space = nullptr; // the last space met (not reset by a line break)
	int spaceWidth = 0;   // lineWidth as it was before that space
	WideChar const * start = text;    // the first character of the line not drawn yet
	WideChar const * at = text;       // the character being measured
	WideChar previous = 0;

	// Draws the characters from `start` up to `end` (not included), the
	// line placed by `flags` against lineWidth: bit 0 centres it (a signed
	// halving), else bit 1 puts it on the right; a line as wide as the box
	// or wider starts at `x`. Every character counts toward `maxChars`
	// (when not 0): the one that reaches it is not drawn and the call ends
	// (false here). The last `fade` characters before that limit are drawn
	// moved toward white, (255 / fade) * (fade - left) / 256 of the way,
	// `left` being how many may follow before the limit.
	auto flush = [&](WideChar const * end) -> bool {
		int pen = 0;
		if (lineWidth < width) {
			if ((flags & 1) != 0) {
				pen = (width - lineWidth) / 2;
			} else if ((flags & 2) != 0) {
				pen = width - lineWidth;
			}
		}
		pen += x;
		while (start < end) {
			++drawn;
			unsigned pixel = color;
			if (maxChars != 0) {
				if (drawn >= maxChars) {
					return false;
				}
				int const left = maxChars - drawn - 1;
				if (left < fade) { // never for a fade of 0 or less: no division by 0
					// The executable builds the colour with the
					// three-byte constructor (0x4355B0) in the line-break
					// copy of this loop and inline in the other two, and
					// packs it with RGB_To_Int there and inline here; the
					// same arithmetic.
					ColorStruct mixed;
					Drawing::MakeColor(&mixed, Channel(color, Drawing::RedShiftLeft, Drawing::RedShiftRight),
						Channel(color, Drawing::GreenShiftLeft, Drawing::GreenShiftRight),
						Channel(color, Drawing::BlueShiftLeft, Drawing::BlueShiftRight)); // 0x4355B0
					AdjustColor(mixed, (0xFF / fade) * (fade - left), White); // 0x6612C0, 0xA80220
					pixel = Drawing::RGB_To_Int(mixed.R, mixed.G, mixed.B); // 0x4355D0
				}
			}
			// Quirk kept: a colour of -1 (Blit's "the font's own")
			// ends the call instead.
			if (pixel == 0xFFFFFFFFu) {
				return false;
			}
			WideChar const character = *start++;
			pen = font->Blit(character, pen, y, static_cast<int>(pixel)); // 0x434120
		}
		return true;
	};
	// A finished line: the next one starts a LineHeight lower, unless the
	// lines finished reach `height` (when not 0), which ends the call.
	auto nextLine = [&]() -> bool {
		lineWidth = 0;
		glyphs = 0;
		used += font->LineHeight; // +0x1C
		if (height != 0 && used >= height) {
			return false;
		}
		y += font->LineHeight;
		return true;
	};

	for (WideChar character = *at; character != 0; previous = character, character = *++at) {
		switch (character) {
		case 9:
			if constexpr (Fixes::Enabled) {
				// FIX BitTextDrawTabZero: the executable divides by a tab
				// width of 0 (an integer divide fault), as Blit does; this
				// leaves the width as it is.
				if (font->TabWidth == 0) { // +0x28
					continue;
				}
			}
			lineWidth += font->TabWidth; // +0x28
			lineWidth -= lineWidth % font->TabWidth;
			continue;
		case 10:
		case 13:
			// Quirk kept: any line break right after a CR is skipped, so
			// CR LF is one break and so is CR CR.
			if (previous != 13) {
				if (!flush(at) || !nextLine()) {
					font->UnLock(surface);
					return true;
				}
			}
			++start;
			continue;
		case 0x20:
			space = at;
			spaceWidth = lineWidth;
			break;
		default:
			break;
		}

		// A character the font lacks is measured as '?'; without that
		// either it takes no room and counts for nothing.
		unsigned char const * glyph = font->GetCharacterBitmap(character); // 0x4346C0
		if (glyph == nullptr) {
			glyph = font->GetCharacterBitmap(u'?');
			if (glyph == nullptr) {
				continue;
			}
		}
		++glyphs;
		int const advance = font->CharSpacing + glyph[0]; // +0x2C
		lineWidth += advance;
		if (width == 0 || lineWidth <= width) {
			continue;
		}

		// Past the box: the line ends at the last space (dropped), or,
		// without one, the character is put back. Nothing changes when it
		// is the first on the line.
		// Quirk kept: without a space the line also gives up the
		// character before this one (drawn on the next line, its width
		// not counted there).
		// Quirk kept: the last space is not forgotten at a line break,
		// so a later line without one goes back to it: nothing is drawn,
		// the line start moves one on and the text after that space is
		// measured again on the lines below.
		if (space != nullptr) {
			if (glyphs > 1) {
				lineWidth = spaceWidth;
				at = space;
			}
		} else if (glyphs > 1) {
			lineWidth -= advance;
			--at;
		}
		if (!flush(at)) {
			font->UnLock(surface);
			return true;
		}
		if (at == space) {
			space = nullptr;
			++start;
		}
		if (!nextLine()) {
			font->UnLock(surface);
			return true;
		}
	}
	// The last line, which no height stops.
	flush(at);
	font->UnLock(surface); // 0x434990
	return true;
}

// gamemd 0x4353F0 BitText::DrawTextBold(BitFont *, Surface *, wchar_t const *, int, int, int, int, char, int, int) (?)
bool BitText::DrawTextBold(BitFont * font, Surface * surface, WideChar const * text, int x, int y, int width,
	int height, char flags, int maxChars, int fade)
{
	if (font == nullptr) {
		return false;
	}
	font->SetField20(x); // 0x434110
	if (!font->Bool_40) {
		return DrawText(font, surface, text, x, y, width, height, flags, maxChars, fade); // 0x434CD0
	}
	font->CharSpacing = 2; // +0x2C
	DrawText(font, surface, text, x, y, width, height, flags, maxChars, fade);
	bool const drawn = DrawText(font, surface, text, x + 1, y, width, height, flags, maxChars, fade);
	font->CharSpacing = 1; // not what it held
	return drawn;
}

// gamemd 0x435340 BitText::DrawTextShadowed(BitFont *, Surface *, wchar_t const *, int, int, int, int, char, int, int) (?)
bool BitText::DrawTextShadowed(BitFont * font, Surface * surface, WideChar const * text, int x, int y, int width,
	int height, char flags, int maxChars, int fade)
{
	if (font == nullptr) {
		return false;
	}
	font->SetField20(x);                                           // 0x434110
	unsigned short const color = font->SetColor(font->DefaultColor2); // 0x433C70; +0x26
	DrawText(font, surface, text, x + 1, y + 1, width, height, flags, maxChars, fade); // 0x434CD0
	font->SetColor(color);
	return DrawText(font, surface, text, x, y, width, height, flags, maxChars, fade);
}

// gamemd 0x4354D0 BitText::MakeFont() (?)
void BitText::MakeFont()
{
	BitFont::Instance = new BitFont("GAME.FNT"); // 0x7C8E17 (0x44 bytes), 0x433880; 0x818B98; 0x89C4D0
}

// gamemd 0x435500 BitText::FreeFont() (?)
void BitText::FreeFont()
{
	BitFont * const font = BitFont::Instance; // 0x89C4D0
	if (font != nullptr) {
		delete font; // slot 0 with 1
	}
	if (BitFont::Instance == font) {
		BitFont::Instance = nullptr;
	}
}

// gamemd 0x435530 BitText::FreeFont(BitFont *) (?)
void BitText::FreeFont(BitFont * font)
{
	if (font != nullptr) {
		delete font; // slot 0 with 1
	}
	if (BitFont::Instance == font) {
		BitFont::Instance = nullptr;
	}
}

#include <cstdlib>

// gamemd 0x434700 BitFont::MakeDefaultGlyph() (?)
void BitFont::MakeDefaultGlyph()
{
	InternalData const * data = InternalPTR; // +0x04
	if (data == nullptr) {
		// The executable reads the sizes through the null pointer first.
		return;
	}
	unsigned char * const glyph = static_cast<unsigned char *>(std::malloc(data->FontHeight * data->Stride + 2)); // 0x7C9430
	DefaultGlyph = glyph; // +0x08
	unsigned const symbol = data->SymbolTable[0x58]; // 'X'
	if (symbol == 0) {
		return;
	}
	unsigned char const * source = data->Bitmaps + data->SymbolDataSize * static_cast<int>(symbol - 1);
	if (source == nullptr) {
		return;
	}
	if (glyph == nullptr) {
		return; // the executable writes through a failed allocation
	}
	glyph[0] = *source++; // the width
	unsigned char * target = glyph + 1;
	// The sizes are read again on every pass (unsigned compares).
	for (unsigned row = 0; row < static_cast<unsigned>(InternalPTR->FontHeight); ++row) {
		for (unsigned column = 0; column < static_cast<unsigned>(InternalPTR->Stride); ++column) {
			*target++ = static_cast<unsigned char>(~*source++);
		}
	}
}

// gamemd 0x4349B0 BitFont::GetCharacterWidth(wchar_t) const (?)
unsigned char BitFont::GetCharacterWidth(WideChar character) const
{
	// GetCharacterBitmap's walk in line, then the glyph's first byte.
	unsigned char const * const glyph = GetCharacterBitmap(character);
	return glyph == nullptr ? 0 : glyph[0];
}

#include "file/ccfileclass.h"

#include <cstring>
#include <new>

// gamemd 0x433990 BitFont::LoadInternalData(const char*)
BitFont::InternalData * BitFont::LoadInternalData(char const * fileName)
{
	// operator new(0x6C) (0x7C8E17) and the constructor (0x4739F0); the
	// executable's test of the constructor's answer cannot fail here.
	CCFileClass * const file = new (std::nothrow) CCFileClass(fileName);
	if (file == nullptr) {
		return nullptr;
	}
	InternalData * data = nullptr;
	if (file->Exists(false) && file->Open(FileAccessMode::Read)) { // slots 5 and 7
		// 0x24 bytes in the executable; the host's pointers are wider.
		data = static_cast<InternalData *>(::operator new(sizeof(InternalData), std::nothrow));
		if (data != nullptr) {
			bool loaded = false;
			std::memset(data, 0, sizeof(InternalData));
			data->SymbolTable = static_cast<unsigned short *>(::operator new(0x20000, std::nothrow)); // +0x18
			if (data->SymbolTable != nullptr) {
				std::memset(data->SymbolTable, 0, 0x20000);
				int header[7];
				bool tableRead = false;
				if (file->ReadBytes(header, 0x1C) == 0x1C) { // slot 9
					if (header[0] == 0x546E6F66) { // "fonT"
						data->FontHeight = header[3];     // +0x08
						data->Lines = header[4];          // +0x0C
						data->Stride = header[2];         // +0x04
						data->FontWidth = header[1];      // +0x00
						data->SymbolDataSize = header[6]; // +0x14
						data->Count = header[5];          // +0x10
						tableRead = file->ReadBytes(data->SymbolTable, 0x20000) == 0x20000;
					} else if (header[0] == 0x744E6F46) { // "FoNt"
						file->Seek(0, FileSeekMode::Set); // slot 10
						int full[9];
						if (file->ReadBytes(full, 0x24) == 0x24) {
							data->Lines = full[4];          // +0x0C
							data->Stride = full[2];         // +0x04
							data->SymbolDataSize = full[6]; // +0x14
							data->FontHeight = full[3];     // +0x08
							data->FontWidth = full[1];      // +0x00
							unsigned const ranges = static_cast<unsigned>(full[5]);
							// The game's malloc (0x7C9430); the products wrap
							// in 32 bits as the original's do.
							int * const range = static_cast<int *>(std::malloc(ranges * 12));
							if (range != nullptr) {
								file->Seek(full[7], FileSeekMode::Set);
								if (static_cast<unsigned>(file->ReadBytes(range, static_cast<int>(ranges * 12))) == ranges * 12) {
									data->Count = 0;
									for (unsigned i = 0; i < ranges; ++i) {
										int const * const entry = range + i * 3;
										// The glyph numbers run on in 16 bits from the
										// first one plus 1; the characters are not
										// checked against the table (signed compares).
										unsigned short glyph = static_cast<unsigned short>(entry[0]);
										for (int character = entry[1]; character <= entry[2]; ++character) {
											++glyph;
											data->SymbolTable[character] = glyph;
											++data->Count;
										}
									}
									std::free(range); // 0x7C93E8
									file->Seek(full[8], FileSeekMode::Set);
									tableRead = true;
								}
								// A short read keeps the ranges' block (a leak, as in
								// the original).
							}
						}
					}
				}
				if (tableRead) {
					int const size = data->Count * data->SymbolDataSize;
					data->ValidSymbolCount = 0; // +0x20
					for (int i = 0; i < 0x10000; ++i) {
						if (data->SymbolTable[i] != 0) {
							++data->ValidSymbolCount;
						}
					}
					data->Bitmaps = static_cast<unsigned char *>(::operator new(static_cast<unsigned>(size), std::nothrow)); // +0x1C
					loaded = data->Bitmaps != nullptr && file->ReadBytes(data->Bitmaps, size) == size;
				}
			}
			if (!loaded) {
				if (data->SymbolTable != nullptr) {
					::operator delete(data->SymbolTable); // 0x7C8B3D
				}
				if (data->Bitmaps != nullptr) {
					::operator delete(data->Bitmaps);
				}
				::operator delete(data);
				data = nullptr;
			}
		}
	}
	delete file; // slot 0, deleting
	return data;
}

// gamemd 0x433C00 BitFont::FreeInternalData(BitFont::InternalData *) (?)
void BitFont::FreeInternalData(InternalData * data)
{
	if (data->SymbolTable != nullptr) { // +0x18
		::operator delete(data->SymbolTable); // 0x7C8B3D
	}
	if (data->Bitmaps != nullptr) { // +0x1C
		::operator delete(data->Bitmaps);
	}
	::operator delete(data);
}

// gamemd 0x433C30 BitFont::LoadFont(const char*) (?)
bool BitFont::LoadFont(char const * fileName)
{
	InternalData * const data = LoadInternalData(fileName); // 0x433990
	InternalPTR = data; // +0x04
	if (data == nullptr) {
		return false;
	}
	GlyphRowBytes = data->Stride; // +0x18
	LineHeight = data->Lines;     // +0x1C
	MakeDefaultGlyph();           // 0x434700
	return true;
}

// gamemd 0x433EF0 BitFont::GetSpacedTextWidth(const wchar_t*, int) (?)
int BitFont::GetSpacedTextWidth(WideChar const * text, int maxWidth)
{
	// The width is written into the executable's own `maxWidth` slot.
	int width = maxWidth;
	if (Bool_40) { // +0x40
		CharSpacing = 2; // +0x2C
		GetTextDimension(text, &width, nullptr, maxWidth); // 0x433CF0
		CharSpacing = 1;
	} else {
		GetTextDimension(text, &width, nullptr, maxWidth);
	}
	return width;
}

// gamemd 0x4340A0 BitFont::GetSpacedTextDimension(const wchar_t*, int*, int*, int) (?)
bool BitFont::GetSpacedTextDimension(WideChar const * text, int * width, int * height, int maxWidth)
{
	if (Bool_40) { // +0x40
		CharSpacing = 2; // +0x2C
		bool const result = GetTextDimension(text, width, height, maxWidth); // 0x433CF0
		CharSpacing = 1;
		return result;
	}
	return GetTextDimension(text, width, height, maxWidth);
}

// gamemd 0x433940 BitFont::~BitFont()
// gamemd 0x434A40 BitFont::~BitFont() (deleting)
// The deleting form (0x434A40, the vtable's one slot) is the same body and
// then frees the object, as `delete` does here.
BitFont::~BitFont()
{
	if (DefaultGlyph != nullptr) { // +0x08
		std::free(DefaultGlyph); // the game's free, 0x7C93E8 (MakeDefaultGlyph mallocs it)
	}
	InternalData * const data = InternalPTR; // +0x04
	if (data != nullptr) {
		// FreeInternalData's work in line (0x7C8B3D for each).
		if (data->SymbolTable != nullptr) { // +0x18
			::operator delete(data->SymbolTable);
		}
		if (data->Bitmaps != nullptr) { // +0x1C
			::operator delete(data->Bitmaps);
		}
		::operator delete(data);
	}
}

// gamemd 0x433880 BitFont::BitFont(const char*)
BitFont::BitFont(char const * fileName)
{
	// The defaults (stored twice when there is no data; the executable
	// has SetDefaults 0x4349F0 in line); the vtable 0x7E3A78 has the
	// deleting destructor alone.
	SetDefaults();
	InternalData * const data = LoadInternalData(fileName); // 0x433990
	InternalPTR = data;
	if (data != nullptr) {
		GlyphRowBytes = data->Stride; // +0x04
		LineHeight = data->Lines;     // +0x0C
		MakeDefaultGlyph();           // 0x434700
		return;
	}
	SetDefaults();
}
