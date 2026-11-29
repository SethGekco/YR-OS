// Two 16-bit tile span drawers (isotiletype/tilespans.h), wave 25a:
// hand-written assembly with no source, converted from the disassembly.

#include "isotiletype/tilespans.h"

#include <cstdint>
#include <cstring>

namespace {

// The depth test and the drawn pixel: z (DepthBase plus the depth source's
// byte, compared and kept in 16 bits) below the depth word wins.
void Draw_Pixel(TileSpanTag * block, unsigned char pixel)
{
	std::uint32_t const z = static_cast<std::uint32_t>(*block->DepthSource) + static_cast<std::uint32_t>(block->DepthBase);
	if (static_cast<std::uint16_t>(z) >= *block->Depth) { // `jae` skips
		return;
	}
	*block->Depth = static_cast<std::uint16_t>(z);
	unsigned const shade = block->Shades[*block->Alpha] & 0xFF00u; // the low byte replaced by the pixel
	std::uint16_t const color = block->Palette[shade | pixel];
	std::memcpy(block->Dest, &color, sizeof color);
}

// A pixel's step on: the destination, depth and alpha a word each.
void Next_Pixel(TileSpanTag * block)
{
	block->Dest += 2;
	block->Depth += 1;
	block->Alpha += 1;
}

// A row's skips: the destination by bytes, the depth and alpha by words.
void Next_Row(TileSpanTag * block)
{
	block->Dest += block->DestSkip;
	block->Depth += block->DepthSkip;
	block->Alpha += block->AlphaSkip;
}

} // namespace

// gamemd 0x7C60C0 TileSpans::Draw_Masked(TileSpanTag *) (?)
void TileSpans::Draw_Masked(TileSpanTag * block)
{
	block->Clipped = block->LeftClip | block->RightClip; // +0x74 = +0x8C | +0x88
	signed char row = 0;                                 // CH
	block->MaskRow = block->Mask;                        // +0x6C = +0x54
	do {
		signed char column = 0; // CL
		unsigned char const * mask = block->Mask; // ESI
		do {
			if (*mask++ != 0) {
				Draw_Pixel(block, *block->Pixels);
				++block->DepthSource; // +0x50
				++block->Pixels;      // +0x4C
			}
			++column;
			Next_Pixel(block);
		} while (column < static_cast<signed char>(block->Width)); // `cmp 0x0(%ebp), %cl` / `jl`
		Next_Row(block);
		// The mask row moves on by the whole dword Width.
		block->MaskRow += block->Width;
		block->Mask = block->MaskRow;
		if (block->Clipped != 0) {
			int const at = (static_cast<int>(static_cast<unsigned char>(row)) + block->SkipRow) * 48 + block->SkipColumn
				+ block->Width;
			if (block->LeftClip != 0) {
				int const skip = block->LeftSkips[at]; // +0x60
				block->Pixels += skip;
				block->DepthSource += skip;
			}
			if (block->RightClip != 0) {
				int const skip = block->RightSkips[at]; // +0x5C
				block->Pixels += skip;
				block->DepthSource += skip;
			}
		}
		++row;
	} while (row < static_cast<signed char>(block->Height)); // `cmp 0x4(%ebp), %ch` / `jl`
}

// gamemd 0x7C61CF TileSpans::Draw_Keyed(TileSpanTag *) (?)
void TileSpans::Draw_Keyed(TileSpanTag * block)
{
	signed char row = 0;                              // CH
	unsigned char const * pixels = block->Pixels;      // ESI, never written back
	do {
		signed char column = 0; // CL
		do {
			unsigned char const pixel = *pixels++;
			if (pixel != 0) {
				Draw_Pixel(block, pixel);
			}
			++column;
			++block->DepthSource; // +0x50
			Next_Pixel(block);
		} while (column < static_cast<signed char>(block->Width));
		Next_Row(block);
		pixels += block->SourceSkip;            // +0x20
		block->DepthSource += block->SourceSkip;
		++row;
	} while (row < static_cast<signed char>(block->Height));
}
