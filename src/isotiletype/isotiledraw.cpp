// Drawing the tiles' pictures (IsometricTileTypeClass, wave 19b).

#include "isotiletype/isometrictiletypeclass.h"

#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "game/initialvalues.h"
#include "graphics/abuffer.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "lighting/alphalightingremapclass.h"
#include "lighting/lightconvertclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"

#include <cstdint>

namespace {

// One cliff shadow: the frame of ShadowShape plus 1 (0 for none), the cell
// of the tile it goes with and its offset from the cell's corner.
struct CliffShadow
{
	int Frame;
	int SubTile;
	int X;
	int Y;
};

// The slope sets' ten (0xABC210, 16 bytes each): only their initializer
// (0x544690) writes them, so the table is a constant here, bound to the
// initial values.
CliffShadow const SlopeShadows[10] = {
	{InitialValues::g_abc210, InitialValues::g_abc214, InitialValues::g_abc218, InitialValues::g_abc21c},
	{InitialValues::g_abc220, InitialValues::g_abc224, InitialValues::g_abc228, InitialValues::g_abc22c},
	{InitialValues::g_abc230, InitialValues::g_abc234, InitialValues::g_abc238, InitialValues::g_abc23c},
	{InitialValues::g_abc240, InitialValues::g_abc244, InitialValues::g_abc248, InitialValues::g_abc24c},
	{InitialValues::g_abc250, InitialValues::g_abc254, InitialValues::g_abc258, InitialValues::g_abc25c},
	{InitialValues::g_abc260, InitialValues::g_abc264, InitialValues::g_abc268, InitialValues::g_abc26c},
	{InitialValues::g_abc270, InitialValues::g_abc274, InitialValues::g_abc278, InitialValues::g_abc27c},
	{InitialValues::g_abc280, InitialValues::g_abc284, InitialValues::g_abc288, InitialValues::g_abc28c},
	{InitialValues::g_abc290, InitialValues::g_abc294, InitialValues::g_abc298, InitialValues::g_abc29c},
	{InitialValues::g_abc2a0, InitialValues::g_abc2a4, InitialValues::g_abc2a8, InitialValues::g_abc2ac},
};

// The shadow sets' forty (0xABC2D0 to 0xABC54F, 16 bytes each): their
// initializer (0x543F10: the first three stored as zeros, the rest through
// RectangleStruct(int, int, int, int), 0x54A120, in the field order) is
// the only writer, so the table is a constant here. Wave 24a: entries 17
// to 32 hold shadows (wave 19b had taken every entry for empty).
// gamemd 0x543F10 IsometricTileTypeClass shadow caster table initializer (?)
CliffShadow const CasterShadows[40] = {
	{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0},                // 0xABC2D0 .. 0xABC2FF
	{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0},  // 3 .. 6
	{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0},  // 7 .. 10
	{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0},  // 11 .. 14
	{0, 0, 0, 0}, {0, 0, 0, 0},                              // 15, 16
	{0, 0, 30, 30}, {0, 0, 30, 30}, {0, 0, 30, 30},          // 17 .. 19 (frame 0: none)
	{1, 0, 30, 30}, {1, 0, 30, 30},                          // 20, 21 (0xABC410)
	{2, 1, 60, 15}, {3, 1, 60, 15}, {4, 1, 60, 15},          // 22 .. 24
	{5, 0, 90, 30}, {6, 0, 60, 15}, {7, 1, 30, 0},           // 25 .. 27
	{8, 0, 60, 15}, {9, 0, 60, 15},                          // 28, 29
	{10, 1, 0, -15}, {11, 1, 0, -15}, {12, 0, 60, 15},       // 30 .. 32 (0xABC4D0)
	{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0},  // 33 .. 36
	{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0},                // 37 .. 39 (to 0xABC54F)
};

} // namespace

bool IsometricTileTypeClass::CellTablesMade = false;
unsigned char IsometricTileTypeClass::CellColumnSkip[29 * 60] = {};
unsigned short IsometricTileTypeClass::CellPixelOffset[29 * 60] = {};
unsigned char IsometricTileTypeClass::CellRuns[60][29 * 60] = {};

namespace {

// The diamond of a cell (0x7EC4C8): 29 rows of 60 characters, 0xDB where
// the picture has a pixel and a space where it has none (compared with
// the executable's bytes once, 2026-11-15). The table maker only tells
// spaces from the rest, so '#' stands for 0xDB here.
char const CellMask[29][61] = {
	"                            ####                            ",
	"                          ########                          ",
	"                        ############                        ",
	"                      ################                      ",
	"                    ####################                    ",
	"                  ########################                  ",
	"                ############################                ",
	"              ################################              ",
	"            ####################################            ",
	"          ########################################          ",
	"        ############################################        ",
	"      ################################################      ",
	"    ####################################################    ",
	"  ########################################################  ",
	"############################################################",
	"  ########################################################  ",
	"    ####################################################    ",
	"      ################################################      ",
	"        ############################################        ",
	"          ########################################          ",
	"            ####################################            ",
	"              ################################              ",
	"                ############################                ",
	"                  ########################                  ",
	"                    ####################                    ",
	"                      ################                      ",
	"                        ############                        ",
	"                          ########                          ",
	"                            ####                            ",
};

// The rows' first pixels in the picture (0x7EC450, 30 ints; the maker
// reads the first 29).
int const CellRowOffsets[30] = {0, 4, 12, 24, 40, 60, 84, 112, 144, 180, 220, 264, 312, 364, 420, 480, 536, 588,
	636, 680, 720, 756, 788, 816, 840, 860, 876, 888, 896, 900};

// The mask tables of DrawCell's first call (inline there).
void MakeCellTables()
{
	for (int row = 0; row < 29; ++row) {
		// The row's first pixel and the run of pixels from it, up to the
		// next space or the row's end; a row without one counts as 0, 0.
		char const * const mask = CellMask[row];
		int start = 0;
		while (start < 60 && mask[start] == ' ') {
			++start;
		}
		int count = 0;
		if (start < 60) {
			while (start + count < 60 && mask[start + count] != ' ') {
				++count;
			}
		} else {
			start = 0;
		}
		for (int column = 0; column < 60; ++column) {
			int const skip = start - column;
			int const into = column - start;
			IsometricTileTypeClass::CellColumnSkip[row * 60 + column] = static_cast<unsigned char>(skip < 0 ? 0 : skip);
			IsometricTileTypeClass::CellPixelOffset[row * 60 + column] =
				static_cast<unsigned short>((into < 0 ? 0 : into) + CellRowOffsets[row]);
		}
		// From the last column 59 down to 0 (the maker walks the planes
		// backwards from 0xABA650).
		for (int last = 59; last >= 0; --last) {
			int const over = count + start - 1 - last;
			for (int first = 0; first < 60; ++first) {
				int const into = first - start;
				int const run = count - (over < 0 ? 0 : over) - (into < 0 ? 0 : into);
				IsometricTileTypeClass::CellRuns[last][row * 60 + first] = static_cast<unsigned char>(run < 0 ? 0 : run);
			}
		}
	}
	IsometricTileTypeClass::CellTablesMade = true; // 0xABC55D
}

// The pointer `count` words on from `word` (the drawers' pointer steps;
// the executable's are 32-bit, so they cannot run past the address range
// either).
inline unsigned short * Words(unsigned short * word, int count)
{
	return word + count;
}

// The pointer `bytes` bytes on from `word`.
inline unsigned short * Bytes(unsigned short * word, int bytes)
{
	return reinterpret_cast<unsigned short *>(reinterpret_cast<char *>(word) + bytes);
}

// Whether the area of `rows` rows of `width` words plus `columns` and two
// from `word` ends before `tail` (the drawers' test for walking a ring
// buffer without wrapping).
inline bool EndsBefore(unsigned short const * word, int rows, int width, int columns, void const * tail)
{
	std::intptr_t const words = static_cast<std::intptr_t>(rows) * width + columns + 2;
	return reinterpret_cast<std::intptr_t>(word) + words * 2 < reinterpret_cast<std::intptr_t>(tail);
}

} // namespace

// gamemd 0x547CF0 IsometricTileTypeClass::DrawCell(LightConvertClass *, int, Surface *, int, int, RectangleStruct, int, int, bool, int, bool, bool, bool, int) (?)
void IsometricTileTypeClass::DrawCell(LightConvertClass * convert, int subTile, Surface * surface, int x, int y,
	RectangleStruct clip, int level, int intensity, bool depth, int variant, bool fill, bool blank, bool shroud,
	int color)
{
	// The executable's answer (EAX) is whatever was left there: 0 here,
	// the quotient of the cell index below, or Release's. No caller reads
	// it.
	if (convert == nullptr) {
		return;
	}
	// GetVariant (0x544E00) inlined, the same steps: VariantCount +0x2F0,
	// NextVariant +0x2BC (with VariantCount 0 a divide by zero, as in
	// GetVariant: FIX IsoTileVariantNoCount there).
	IsometricTileTypeClass * const tile = GetVariant(variant);
	unsigned short const halfMask = Drawing::HalfbrightMask; // 0x8A0DE8, copied to 0xAA1120
	AlphaLightingRemapClass * const remap = AlphaLightingRemapClass::FindOrAllocate(convert->ShadeCount); // +0x16C; 0x420140
	// The light's row: the intensity (none below 1) times 261, shifted
	// right by 11 as a signed int, at most 254.
	int shade = static_cast<int>(static_cast<unsigned>(intensity < 1 ? 0 : intensity) * 0x105u) >> 11;
	if (shade > 0xFE) {
		shade = 0xFE;
	}
	if (!CellTablesMade) { // 0xABC55D
		MakeCellTables();
	}
	// The executable also reads a byte at 0xABC55C, which nothing writes:
	// it stays 0, and the branches it would choose (one calls the routine
	// at 0x7C61CF) are never taken. They are left out.
	if constexpr (Fixes::Enabled) {
		// FIX IsoTileDrawNoRemap: without the alpha table (an allocation
		// failure) the executable reads its rows through the null (a
		// fault); this draws nothing.
		if (remap == nullptr) {
			return;
		}
	}
	// The table's row, read flat: an alpha word past 255 reads into the
	// next rows, as in the original (the words the game writes stay below
	// 256).
	unsigned short const * const shades = &remap->Table[0][0] + shade * 256; // 0xAA10D0
	unsigned short const * const colors = static_cast<unsigned short const *>(convert->FullColorData); // +0x170; 0xAA10C0
	unsigned short const fillColor = static_cast<unsigned short>((color >> 1) & halfMask); // 0xAA111C
	auto const pixel = [&](unsigned short const * alpha, unsigned char value) {
		return colors[shades[*alpha] | value];
	};

	if (surface->GetBytesPerPixel() != 2) { // slot 28
		AlphaLightingRemapClass::Release(remap); // 0x420270
		return;
	}
	IsoTileFile const * const file = reinterpret_cast<IsoTileFile const *>(tile->GetImage()); // slot 39
	if (file == nullptr) {
		AlphaLightingRemapClass::Release(remap);
		return;
	}
	// The depth of the picture's bytes: from the depth buffer's top (its
	// +0x24 word plus its rectangle's Y, less `y` and the cell height,
	// kept to 16 bits), less half the cell height per level (toward zero).
	unsigned short depthAdjust = 0; // 0xAA1104
	if (depth) {
		ZBuffer const * const zbuffer = ZBuffer::Instance; // 0x887644
		unsigned const top = (static_cast<unsigned>(zbuffer->Unknown24) + static_cast<unsigned>(zbuffer->Bounds.Y)
								 - static_cast<unsigned>(y) - static_cast<unsigned>(file->CellHeight))
			& 0xFFFFu; // +0x24, +0x04, +0x0C
		depthAdjust = static_cast<unsigned short>(top - static_cast<unsigned>((file->CellHeight * level) / 2));
	}
	int const cellCount = file->CellsAcross * file->CellsDown; // +0x00, +0x04
	if constexpr (Fixes::Enabled) {
		// FIX IsoTileDrawNoCells: for a file without cells the executable
		// divides by the count of 0 (a fault); this draws nothing.
		if (cellCount == 0) {
			AlphaLightingRemapClass::Release(remap);
			return;
		}
	}
	IsoTileCellImage const * const cell = file->Cell(subTile % cellCount); // a signed remainder
	if (cell == nullptr) {
		// Quirk kept: this way out skips the release, so the alpha table
		// keeps the reference FindOrAllocate gave it.
		return;
	}

	// The diamond, 60 x 29, clipped to `clip`.
	int columns = 60;     // 0xAA10F4
	int rows = 29;        // 0xAA10F8
	int skipColumns = 0;  // 0xAA10FC
	int skipRows = 0;     // 0xAA1100
	int drawX = x;
	int drawY = y;
	bool clippedOut = false;
	if (x < clip.X) {
		skipColumns = clip.X - x;
		columns = x - clip.X + 60;
		drawX = clip.X;
		if (columns < 1) {
			clippedOut = true;
		}
	}
	if (y < clip.Y) {
		rows = y - clip.Y + 29;
		skipRows = clip.Y - y;
		drawY = clip.Y;
		if (rows < 1) {
			clippedOut = true;
		}
	}
	int lastColumn = 59;
	if (clip.Width + clip.X < drawX + columns) {
		int const over = columns - clip.Width - clip.X + drawX;
		columns -= over;
		lastColumn = 59 - over;
		if (columns < 1) {
			clippedOut = true;
		}
	}
	bool rowsFit = rows + drawY <= clip.Y + clip.Height;
	if (!rowsFit) {
		rows = clip.Height - drawY + clip.Y;
		rowsFit = rows > 0;
	}
	if (rowsFit && !clippedOut) {
		if (skipColumns > 59) {
			skipColumns = 59;
		}
		if (skipRows > 28) {
			skipRows = 28;
		}
		int const at = skipRows * 60 + skipColumns;
		unsigned short const * offsets = &CellPixelOffset[at];                       // 0xAA10D4
		unsigned char const * skips = &CellColumnSkip[at];                           // 0xAA10D8
		unsigned char const * runs = &CellRuns[lastColumn < 0 ? 0 : lastColumn][at]; // 0xAA10DC
		int const pitch = surface->GetPitch(); // slot 29; 0xAA1110
		unsigned short * dest = static_cast<unsigned short *>(surface->Lock(drawX, drawY)); // slot 23; 0xAA10CC
		if (dest == nullptr) {
			AlphaLightingRemapClass::Release(remap);
			return;
		}
		unsigned short * zword = nullptr; // 0xAA10C4
		int zPitch = 0;                   // 0xAA1108
		if ((cell->Flags & 2) == 0) { // +0x24
			depth = false; // also for the extra picture below
		} else if (depth) {
			zword = static_cast<unsigned short *>(
				ZBuffer::Instance->GetBuffer(drawX, drawY - DSurface::ViewBounds.Y)); // 0x7BD130; 0x886FA4
			zPitch = ZBuffer::Instance->Width; // +0x28
		}
		unsigned short * aword = static_cast<unsigned short *>(
			ABuffer::Instance->GetBuffer(drawX, drawY - DSurface::ViewBounds.Y)); // 0x87E8A4; 0x4114B0; 0xAA10C8
		int const aPitch = ABuffer::Instance->Width; // +0x28; 0xAA110C
		unsigned char const * const pixels = reinterpret_cast<unsigned char const *>(cell) + 0x34; // 0xAA10E0
		unsigned short const zFill = (fill || shroud) ? 0 : 0xFFFF; // 0xAA1118
		unsigned char const * const depths = depth
			? reinterpret_cast<unsigned char const *>(cell) + cell->DepthOffset // +0x0C; 0xAA10E4
			: nullptr;
		if (!depth) {
			// The picture's pixels through the alpha buffer, which is
			// walked as a ring when the area reaches its end.
			bool const wrap = !EndsBefore(aword, rows, ABuffer::Instance->Width, columns, ABuffer::Instance->BufferTail);
			for (int row = 0; row < rows; ++row) {
				unsigned char const * source = pixels + *offsets;
				unsigned short * a = Words(aword, *skips);
				if (wrap) {
					a = ABuffer::Instance->AdjustPointer(a);
				}
				unsigned short * d = Words(dest, *skips);
				for (int count = *runs; count != 0; --count) {
					*d++ = pixel(a, *source++);
					a = Words(a, 1);
					if (wrap) {
						a = ABuffer::Instance->AdjustPointer(a);
					}
				}
				dest = Bytes(dest, pitch);
				aword = Words(aword, aPitch);
				offsets += 60;
				skips += 60;
				runs += 60;
			}
		} else {
			// With depth: the depth buffer decides the ring walk (both
			// buffers are walked as rings then; as one area otherwise).
			bool const wrap = !EndsBefore(zword, rows, zPitch, columns, ZBuffer::Instance->BufferTail);
			auto const stepZ = [&](unsigned short * z) {
				return wrap ? ZBuffer::Instance->AdjustPointer(z) : z;
			};
			if (fill) {
				// Depth 0 and the colour over the whole diamond.
				for (int row = 0; row < rows; ++row) {
					unsigned short * z = stepZ(Words(zword, *skips));
					unsigned short * d = Words(dest, *skips);
					for (int count = *runs; count != 0; --count) {
						*z = zFill;
						*d++ = fillColor;
						z = stepZ(Words(z, 1));
					}
					dest = Bytes(dest, pitch);
					zword = Words(zword, zPitch);
					skips += 60;
					runs += 60;
				}
			} else if (blank) {
				// Only the depth, 0xFFFF; the surface is not touched.
				for (int row = 0; row < rows; ++row) {
					unsigned short * z = stepZ(Words(zword, *skips));
					for (int count = *runs; count != 0; --count) {
						*z = zFill;
						z = stepZ(Words(z, 1));
					}
					zword = Words(zword, zPitch);
					skips += 60;
					runs += 60;
				}
			} else if (shroud && !RulesClass::Instance->BlendedFog) { // 0x8871E0; +0x17E2
				// Every other pixel the colour, starting from the parity
				// of the first row's pixel offset (quirk kept: the offsets
				// are not stepped here, so every row starts from the first
				// row's) plus the rows skipped and the row; depth 0.
				for (int row = 0; row < rows; ++row) {
					unsigned odd = static_cast<unsigned>(*offsets + skipRows + row) & 1u;
					unsigned short * z = stepZ(Words(zword, *skips));
					unsigned short * d = Words(dest, *skips);
					for (int count = *runs; count != 0; --count) {
						if (odd != 0) {
							*d = fillColor;
						}
						*z = 0;
						odd = odd == 0 ? 1u : 0u;
						++d;
						z = stepZ(Words(z, 1));
					}
					dest = Bytes(dest, pitch);
					zword = Words(zword, zPitch);
					skips += 60;
					runs += 60;
				}
			} else if (shroud) {
				// Each pixel nearer than zFill (0) halved and the colour
				// added; depth 0.
				for (int row = 0; row < rows; ++row) {
					unsigned short * z = stepZ(Words(zword, *skips));
					unsigned short * d = Words(dest, *skips);
					for (int count = *runs; count != 0; --count) {
						if (static_cast<int>(zFill) < static_cast<int>(*z)) {
							*d = static_cast<unsigned short>(((*d >> 1) & halfMask) + fillColor);
						}
						*z = 0;
						++d;
						z = stepZ(Words(z, 1));
					}
					dest = Bytes(dest, pitch);
					zword = Words(zword, zPitch);
					skips += 60;
					runs += 60;
				}
			} else {
				// The picture where its depth is not greater than the
				// buffer's, which takes it.
				for (int row = 0; row < rows; ++row) {
					unsigned char const * source = pixels + *offsets;
					unsigned char const * near = depths + *offsets;
					unsigned short * z = stepZ(Words(zword, *skips));
					unsigned short * a = Words(aword, *skips);
					if (wrap) {
						a = ABuffer::Instance->AdjustPointer(a);
					}
					unsigned short * d = Words(dest, *skips);
					for (int count = *runs; count != 0; --count) {
						unsigned short const value = static_cast<unsigned short>(*near + depthAdjust);
						if (value <= *z) {
							*z = value;
							*d = pixel(a, *source);
						}
						++near;
						++source;
						++d;
						z = stepZ(Words(z, 1));
						a = Words(a, 1);
						if (wrap) {
							a = ABuffer::Instance->AdjustPointer(a);
						}
					}
					dest = Bytes(dest, pitch);
					zword = Words(zword, zPitch);
					aword = Words(aword, aPitch);
					offsets += 60;
					skips += 60;
					runs += 60;
				}
			}
		}
		surface->Unlock(); // slot 24
	}

	// The extra picture (what rises above the diamond), only for a plain
	// draw: its pixels that are not 0, at its place relative to the
	// cell's picture, clipped to `clip`.
	if ((cell->Flags & 1) != 0 && !fill && !blank && !shroud) {
		int extraX = cell->ExtraX - cell->X + x; // +0x14, +0x00
		int extraY = cell->ExtraY - cell->Y + y; // +0x18, +0x04
		int width = cell->ExtraWidth;            // +0x1C
		int height = cell->ExtraHeight;          // +0x20
		int skipX = 0;
		int skipY = 0;
		if (extraX < clip.X) {
			width += extraX - clip.X;
			skipX = clip.X - extraX;
			extraX = clip.X;
			if (width < 1) {
				AlphaLightingRemapClass::Release(remap);
				return;
			}
		}
		if (extraY < clip.Y) {
			height += extraY - clip.Y;
			skipY = clip.Y - extraY;
			extraY = clip.Y;
			if (height < 1) {
				AlphaLightingRemapClass::Release(remap);
				return;
			}
		}
		bool fits = width + extraX <= clip.Width + clip.X;
		if (!fits) {
			width = clip.Width - extraX + clip.X;
			fits = width > 0;
		}
		if (fits) {
			fits = height + extraY <= clip.Y + clip.Height;
			if (!fits) {
				height = clip.Height - extraY + clip.Y;
				fits = height > 0;
			}
		}
		if (fits) {
			int const sourceSkip = cell->ExtraWidth - width; // 0xAA1114
			int const drawn = surface->GetBytesPerPixel() * width; // slot 28
			int const rowStep = surface->GetPitch() - drawn;     // slot 29; 0xAA1110
			unsigned short * zword = nullptr;
			int zStep = 0;
			if (depth) {
				zword = static_cast<unsigned short *>(
					ZBuffer::Instance->GetBuffer(extraX, extraY - DSurface::ViewBounds.Y));
				zStep = ZBuffer::Instance->Width - width;
			}
			unsigned short * a = static_cast<unsigned short *>(
				ABuffer::Instance->GetBuffer(extraX, extraY - DSurface::ViewBounds.Y));
			int const aStep = ABuffer::Instance->Width - width;
			unsigned short * d = static_cast<unsigned short *>(surface->Lock(extraX, extraY));
			if (d != nullptr) {
				unsigned char const * source = reinterpret_cast<unsigned char const *>(cell)
					+ cell->ExtraWidth * skipY + skipX + cell->ExtraOffset; // +0x08
				if (!depth) {
					bool const wrap =
						!EndsBefore(a, height, ABuffer::Instance->Width, width, ABuffer::Instance->BufferTail);
					for (int row = 0; row < height; ++row) {
						for (int column = 0; column < width; ++column) {
							if (*source != 0) {
								*d = pixel(a, *source);
							}
							++d;
							++source;
							a = Words(a, 1);
							if (wrap) {
								a = ABuffer::Instance->AdjustPointer(a);
							}
						}
						d = Bytes(d, rowStep);
						a = Words(a, aStep);
						if (wrap) {
							a = ABuffer::Instance->AdjustPointer(a);
						}
						source += sourceSkip;
					}
				} else {
					unsigned char const * near = reinterpret_cast<unsigned char const *>(cell)
						+ cell->ExtraWidth * skipY + skipX + cell->ExtraDepthOffset; // +0x10
					// The depth buffer decides the ring walk of both.
					bool const wrap =
						!EndsBefore(zword, height, ZBuffer::Instance->Width, width, ZBuffer::Instance->BufferTail);
					for (int row = 0; row < height; ++row) {
						for (int column = 0; column < width; ++column) {
							unsigned short const value = static_cast<unsigned short>(*near + depthAdjust);
							if (*source != 0 && value <= *zword) {
								*d = pixel(a, *source);
								*zword = value;
							}
							++d;
							++source;
							++near;
							zword = Words(zword, 1);
							a = Words(a, 1);
							if (wrap) {
								zword = ZBuffer::Instance->AdjustPointer(zword);
								a = ABuffer::Instance->AdjustPointer(a);
							}
						}
						d = Bytes(d, rowStep);
						source += sourceSkip;
						near += sourceSkip;
						zword = Words(zword, zStep);
						a = Words(a, aStep);
						if (wrap) {
							zword = ZBuffer::Instance->AdjustPointer(zword);
							a = ABuffer::Instance->AdjustPointer(a);
						}
					}
				}
				surface->Unlock();
			}
		}
	}
	AlphaLightingRemapClass::Release(remap); // 0x420270
}

// gamemd 0x547230 IsometricTileTypeClass::DrawCliffShadow(int, Surface *, int, int, RectangleStruct, int) const (?)
void IsometricTileTypeClass::DrawCliffShadow(int subTile, Surface * surface, int x, int y, RectangleStruct clip,
	int zAdjust) const
{
	int const index = ArrayIndex; // +0x294
	CliffShadow const * entry = nullptr;
	int const first = SlopeSetPieces;   // 0xABC1F8
	int const second = SlopeSetPieces2; // 0xAA1098
	int slope = -1;
	if (index >= first && index < first + 10) {
		slope = index - first;
	} else if (index >= second && index < second + 10) {
		slope = index - second;
	}
	// The executable compares the slope index with -1 (never true for a
	// tile in either set).
	if (slope != -1) {
		entry = &SlopeShadows[slope];
	} else {
		if (!ShadowCaster) { // +0x2E1
			return;
		}
		for (int const set : ShadowCasterSets) { // 0xAA102C .. 0xAA103C
			int const at = index - set;
			if (at >= 0 && at < 40) {
				entry = &CasterShadows[at];
				break;
			}
		}
		if (entry == nullptr) {
			return;
		}
	}
	if (subTile != entry->SubTile || entry->Frame == 0) {
		return;
	}
	if constexpr (Fixes::Enabled) {
		// FIX IsoTileShadowNoConvert: with no LightConvertClass at all the
		// executable draws through the first place of the empty vector (a
		// read through its null or stale storage); this draws nothing.
		if (LightConvertClass::Array.Count <= 0) {
			return;
		}
	}
	Point2D const where{x + entry->X + 30 + DSurface::ViewBounds.X - clip.X,
		y + entry->Y + 15 + DSurface::ViewBounds.Y - clip.Y}; // 0x886FA0, 0x886FA4
	CC_Draw_Shape(surface, LightConvertClass::Array.Items[0], ShadowShape, entry->Frame - 1, &where, &clip, 0x4601,
		nullptr, zAdjust, 0, 1000, 0, nullptr, 0, 0, 0); // 0x87F69C, 0xABC554; 0x4AED70
}
