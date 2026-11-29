#include "ui/pcx.h"

#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "runtime/fixes.h"

#include <cstdint>
#include <cstring>
#include <new>

namespace {

// The little-endian words of the BMP held in memory (the executable reads
// them in place, unaligned).
unsigned Read32(unsigned char const * at)
{
	return static_cast<unsigned>(at[0]) | static_cast<unsigned>(at[1]) << 8 | static_cast<unsigned>(at[2]) << 16
		| static_cast<unsigned>(at[3]) << 24;
}

unsigned short Read16(unsigned char const * at)
{
	return static_cast<unsigned short>(at[0] | at[1] << 8);
}

} // namespace

// gamemd 0x6B9740 PCX::Load_Bitmap(char const *, unsigned char *, int, int) (?)
bool PCX::Load_Bitmap(char const * name, unsigned char const * bitmap, int size, int mode)
{
	(void)size; // never read
	// The BITMAPFILEHEADER's bfSize (+0x02) and bfOffBits (+0x0A), and the
	// BITMAPINFOHEADER at +0x0E copied to the stack (rep movsd, 10 words).
	unsigned const fileSize = Read32(bitmap + 0x02);
	unsigned const offBits = Read32(bitmap + 0x0A);
	unsigned char header[0x28];
	std::memcpy(header, bitmap + 0x0E, sizeof(header));
	int const width = static_cast<int>(Read32(header + 0x04));    // biWidth
	int const height = static_cast<int>(Read32(header + 0x08));   // biHeight
	unsigned short const bitCount = Read16(header + 0x0E);        // biBitCount
	unsigned const colorsUsed = Read32(header + 0x20);            // biClrUsed

	// The BITMAPINFO block (0x7C8E17): room for 1 << biBitCount colours
	// (the shift count masked to five bits by shl), the header copied into
	// it field by field.
	unsigned const room = (1u << (bitCount & 31)) * 4 + 0x28;
	auto * const info = static_cast<unsigned char *>(::operator new(room));
	std::memcpy(info, header, sizeof(header));
	unsigned char * const colors = info + 0x28;
	unsigned char const * const table = bitmap + 0x36;
	// FIX PcxBitmapColourTable: the executable copies biClrUsed colours
	// unbounded into room for 1 << biBitCount (past the block when the file
	// says more) and then packs 256 colours from that room whatever was
	// copied (colours it never copied, heap garbage, and past the block
	// below 8 bits a pixel); this copies at most the room's colours and
	// packs only those copied (the rest black).
	unsigned copied = colorsUsed;
	if constexpr (Fixes::Enabled) {
		unsigned const roomColors = 1u << (bitCount & 31);
		if (copied > roomColors) {
			copied = roomColors;
		}
	}
	std::memcpy(colors, table, static_cast<std::size_t>(copied * 4u)); // rep movsd, then the 0 bytes left
	// The pixels follow the colour table (bfOffBits is not read for it).
	unsigned char const * const pixelsInFile = table + colorsUsed * 4u;

	// Each colour packed: blue, green (each shifted right, the count masked
	// to five bits, then left into place) and red (shifted right as a byte)
	// or-ed; the low word kept.
	unsigned short packed[0x100];
	for (int i = 0; i < 0x100; ++i) {
		unsigned blue = 0;
		unsigned green = 0;
		unsigned red = 0;
		if (!Fixes::Enabled || static_cast<unsigned>(i) < copied) {
			blue = colors[i * 4];
			green = colors[i * 4 + 1];
			red = colors[i * 4 + 2];
		}
		unsigned const value = ((blue >> (Drawing::BlueShiftRight & 31)) << (Drawing::BlueShiftLeft & 31)) // 0x8A0DDC, 0x8A0DD8
			| ((green >> (Drawing::GreenShiftRight & 31)) << (Drawing::GreenShiftLeft & 31))             // 0x8A0DE4, 0x8A0DE0
			| ((red >> (Drawing::RedShiftRight & 31)) << (Drawing::RedShiftLeft & 31));                  // 0x8A0DD4, 0x8A0DD0
		packed[i] = static_cast<unsigned short>(value);
	}

	// The pixels copied out (operator new of bfSize - bfOffBits bytes,
	// rep movsd and movsb).
	unsigned const pixelBytes = fileSize - offBits;
	auto * const pixels = static_cast<unsigned char *>(::operator new(pixelBytes));
	std::memcpy(pixels, pixelsInFile, pixelBytes);

	// The surface inline (operator new 0x20, XSurface's vtable, `mode`
	// bytes a pixel, Buffer 0x43AD00 of width * height * mode bytes, then
	// BSurface's vtable). Modelling: the executable calls through a null
	// surface when the allocation fails; `new` throws here.
	auto * const surface = new BSurface(width, height, mode, nullptr);
	auto * const to = static_cast<unsigned short *>(surface->Lock(0, 0)); // slot 23
	int const pitch = surface->GetPitch() / 2;                           // slot 29; cdq, sub, sar
	// FIX PcxBitmapStride: the executable steps the file's rows (width &
	// ~3) + 4 bytes apart, 4 more than the file's own rows for a width that
	// is a multiple of 4 (the picture shears and its top rows are read past
	// the pixels copied out); this steps them by the file's (width + 3) &
	// ~3 and reads a pixel past the copied bytes as index 0.
	int stride = (width - (width & 3)) + 4;
	if constexpr (Fixes::Enabled) {
		stride = (width + 3) & ~3;
	}
	// FIX PcxBitmapNarrowSurface: the executable writes two bytes a pixel
	// along half the pitch whatever `mode` made the surface, past a
	// surface of fewer than two bytes a pixel (mode 1 writes about a row
	// beyond its buffer); this writes each index as one byte along the
	// pitch for mode 1, and nothing for a mode below 1.
	int const bytesPerPixel = mode;
	if (height > 0) {
		int from = (height - 1) * stride; // the bottom row of the file is the picture's top
		int row = 0;
		for (int left = height; left != 0; --left) {
			int const line = height - left;
			for (int x = 0; x < width; ++x) {
				unsigned const at = static_cast<unsigned>(from + x);
				unsigned char index = 0;
				if constexpr (Fixes::Enabled) {
					index = at < pixelBytes ? pixels[at] : 0;
				} else {
					index = pixels[at];
				}
				if constexpr (Fixes::Enabled) {
					if (bytesPerPixel < 2) {
						if (bytesPerPixel == 1) {
							reinterpret_cast<unsigned char *>(to)[line * surface->GetPitch() + x] = index;
						}
						continue;
					}
				}
				if (mode == 2) {
					to[row + x] = packed[index];
				} else {
					to[row + x] = index; // movzx
				}
			}
			from -= stride;
			row += pitch;
		}
	}

	Entry entry;
	if (mode == 1) {
		// Quirk kept: the colour table's first 0x300 bytes (rep movsd, 0xC0
		// words: B, G, R, 0 quads) as the palette.
		std::memcpy(static_cast<void *>(&entry.Palette), colors, sizeof(entry.Palette));
	} else {
		// FIX PcxBitmapPaletteZeroed: the executable leaves the entry's
		// palette as the stack held it for any mode but 1; this leaves it
		// black.
		if constexpr (!Fixes::Enabled) {
			unsigned char held[sizeof(BytePalette)]; // what the stack held
			std::memcpy(static_cast<void *>(&entry.Palette), held, sizeof(held));
		}
	}
	entry.Surface = surface;
	surface->Unlock();           // slot 24
	::operator delete(info);     // 0x7C8B3D
	::operator delete(pixels);

	Wstring key(name); // 0x7B4630
	key.ToLower();     // 0x7B5B30
	if (Pictures.Count != 0) {
		// The bucket walk inline (keys compared with 0x7B4780); the entry
		// found copied out (rep movsd, 0xC1 words, over the packed colours'
		// stack).
		Entry * const found = Pictures.Find(key);
		if (found != nullptr) {
			Entry const old = *found;
			// Remove inline: the same steps as 0x6BAC40 (the load taken
			// before, the node unlinked and freed, Count one less, the
			// table halved through Shrink_Pictures 0x6BAEF0 when the load
			// was at most ShrinkThreshold), the value not copied out again.
			Entry ignored;
			Pictures.Remove(key, &ignored);
			delete old.Surface; // slot 0 with 1, when there is one
		}
	}
	// Insert inline: the node (operator new 0x30C, 0x7B4620, its value's
	// surface word 0), the key (0x7B4940), the entry, the head of its
	// bucket, the table doubled when Count / TableSize reaches
	// ExpandThreshold and KeepSize is clear.
	Pictures.Insert(key, entry);
	return true; // ~Wstring 0x7B46F0
}

// gamemd 0x6BA3E0 PCX::TileToSurface(RectangleStruct const *, Surface *, Surface *, int, int) (?)
bool PCX::TileToSurface(RectangleStruct const * rect, Surface * dest, Surface * source, int x, int y)
{
	auto * const to = static_cast<unsigned short *>(dest->Lock(0, 0)); // slot 23
	if (to == nullptr) {
		return false;
	}
	auto const * const from = static_cast<unsigned short const *>(source->Lock(0, 0));
	if (from == nullptr) {
		dest->Unlock(); // slot 24
		return false;
	}
	int const toStride = dest->GetPitch() / 2;     // slot 29; cdq, sub, sar
	int const fromStride = source->GetPitch() / 2;
	RectangleStruct sourceRect;
	sourceRect = *source->GetRect(&sourceRect); // slot 30
	RectangleStruct destRect;
	dest->GetRect(&destRect); // slot 30; not used
	int const sourceWidth = sourceRect.Width;
	int const sourceHeight = sourceRect.Height;
	// Half the difference toward zero, 0 when it is not positive (setle,
	// dec, and).
	int offsetX = (sourceWidth - rect->Width) / 2;
	offsetX = offsetX > 0 ? offsetX : 0;
	int offsetY = (sourceHeight - rect->Height) / 2;
	offsetY = offsetY > 0 ? offsetY : 0;
	// FIX PcxTileBounds: the executable divides by the source's width and
	// height unchecked (an integer divide fault for an empty source), takes
	// C's remainder of a negative column or row (reading before the
	// source's pixels) and writes the rectangle along `dest`'s pitch
	// unchecked (past `dest` for a rectangle outside it); this draws
	// nothing from an empty source, wraps into the source and writes only
	// the pixels inside `dest` (its size asked through slots 31 and 32).
	int destWidth = 0;
	int destHeight = 0;
	if constexpr (Fixes::Enabled) {
		if (sourceWidth <= 0 || sourceHeight <= 0) {
			source->Unlock();
			dest->Unlock();
			return true;
		}
		destWidth = dest->GetWidth();
		destHeight = dest->GetHeight();
	}
	int sourceRow = y + offsetY;
	for (int row = 0; row < rect->Height; ++row, ++sourceRow) {
		int sourceColumn = x + offsetX;
		int wrappedRow = sourceRow % sourceHeight; // idiv
		if constexpr (Fixes::Enabled) {
			if (wrappedRow < 0) {
				wrappedRow += sourceHeight;
			}
		}
		int const fromRow = wrappedRow * fromStride;
		int const toRow = (row + rect->Y) * toStride + rect->X;
		for (int column = 0; column < rect->Width; ++column, ++sourceColumn) {
			int wrappedColumn = sourceColumn % sourceWidth; // idiv
			if constexpr (Fixes::Enabled) {
				if (wrappedColumn < 0) {
					wrappedColumn += sourceWidth;
				}
				int const toX = rect->X + column;
				int const toY = rect->Y + row;
				if (toX < 0 || toX >= destWidth || toY < 0 || toY >= destHeight) {
					continue;
				}
			}
			to[toRow + column] = from[fromRow + wrappedColumn];
		}
	}
	source->Unlock(); // the source first
	dest->Unlock();
	return true;
}
