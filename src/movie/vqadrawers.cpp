// The VQA library's frame drawers (see movie/vqalibrary.h): the codebook
// entries the frame's pointers name, copied block by block into the draw
// buffer. Wave 16b, middle range.

#include "movie/vqalibrary.h"

#include "runtime/fixes.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

using namespace VQA;

namespace {

// The executable's loop over a byte-table frame: rows of `across` blocks,
// each block's code the low byte from the first table and the high byte
// from the second (`across` x `down` bytes after the first). `block` gets
// the block row, the block column and the code. Both loops test their
// counts at the end: one row is drawn even when `down` is 0, and `across`
// is counted down from 0 (four billion blocks) when it is 0.
template<typename Block>
void EachCode(void const * pointers, int across, int down, Block block)
{
	if constexpr (Fixes::Enabled) {
		// FIX VqaNoBlocks: the executable draws one row for no rows and
		// four billion blocks for none across; this draws no blocks.
		if (across <= 0 || down <= 0) {
			return;
		}
	}
	auto const * low = static_cast<unsigned char const *>(pointers);
	std::ptrdiff_t const count = static_cast<std::ptrdiff_t>(across) * static_cast<std::ptrdiff_t>(down);
	unsigned char const * high = low + count;
	std::size_t index = 0;
	int row = 0;
	do {
		unsigned columns = static_cast<unsigned>(across);
		int column = 0;
		do {
			block(row, column, static_cast<unsigned>(low[index]) | (static_cast<unsigned>(high[index]) << 8));
			++column;
			++index;
		} while (--columns != 0);
	} while (++row < down);
}

// `rows` rows of `bytes` bytes from `source` (rows `step` bytes apart) to
// `at` (rows `pitch` bytes apart).
void CopyRows(unsigned char * at, std::size_t pitch, unsigned char const * source, std::size_t step, int rows, std::size_t bytes)
{
	for (int row = 0; row < rows; ++row) {
		std::memcpy(at + row * pitch, source + row * step, bytes);
	}
}

// `rows` rows of `bytes` bytes of the color `color`.
void FillRows(unsigned char * at, std::size_t pitch, unsigned char color, int rows, std::size_t bytes)
{
	for (int row = 0; row < rows; ++row) {
		std::memset(at + row * pitch, color, bytes);
	}
}

// The same with 16-bit pixels (`pixels` per row).
void FillRows16(unsigned char * at, std::size_t pitch, unsigned short color, int rows, int pixels)
{
	for (int row = 0; row < rows; ++row) {
		for (int pixel = 0; pixel < pixels; ++pixel) {
			std::memcpy(at + row * pitch + pixel * 2, &color, 2);
		}
	}
}

// An 8-bit drawer of whole `Width` x `Height` blocks: codebook entries of
// `Width` x `Height` bytes, row by row; a code with the high byte 0xFF is
// the low byte's color.
template<int Width, int Height>
void DrawBytes(void const * codebook, void const * pointers, void * buffer, int across, int down, int width)
{
	auto * const out = static_cast<unsigned char *>(buffer);
	auto const * const book = static_cast<unsigned char const *>(codebook);
	std::size_t const pitch = static_cast<std::size_t>(width);
	EachCode(pointers, across, down, [&](int row, int column, unsigned code) {
		unsigned char * const at = out + static_cast<std::size_t>(row) * Height * pitch + static_cast<std::size_t>(column) * Width;
		if ((code >> 8) == 0xFF) {
			FillRows(at, pitch, static_cast<unsigned char>(code), Height, Width);
		} else {
			CopyRows(at, pitch, book + static_cast<std::size_t>(code) * (Width * Height), Width, Height, Width);
		}
	});
}

// The 4x4 entries drawn at half size: of each entry the bytes 0 and 2 of
// its rows 0 and 2 make a 2x2 block. `Entry` is the entry size the
// executable steps by (16; 0x7C6F2E steps by 8, so its blocks read into
// the next entry, as kept).
template<int Entry>
void DrawHalf(void const * codebook, void const * pointers, void * buffer, int across, int down, int width)
{
	auto * const out = static_cast<unsigned char *>(buffer);
	auto const * const book = static_cast<unsigned char const *>(codebook);
	std::size_t const pitch = static_cast<std::size_t>(width);
	EachCode(pointers, across, down, [&](int row, int column, unsigned code) {
		unsigned char * const at = out + static_cast<std::size_t>(row) * 2 * pitch + static_cast<std::size_t>(column) * 2;
		if ((code >> 8) == 0xFF) {
			FillRows(at, pitch, static_cast<unsigned char>(code), 2, 2);
		} else {
			unsigned char const * const entry = book + static_cast<std::size_t>(code) * Entry;
			at[0] = entry[0];
			at[1] = entry[2];
			at[pitch] = entry[8];
			at[pitch + 1] = entry[0xA];
		}
	});
}

// How a 16-bit drawer colors a solid block (a code with bit 15): through
// the color table (0xB1D14C) or the code's low 15 bits themselves.
enum class Solid { Table, Raw };

unsigned short SolidColor(Solid solid, unsigned code)
{
	unsigned const color = code & 0x7FFF;
	if (solid == Solid::Raw) {
		return static_cast<unsigned short>(color);
	}
	return ColorTable[color];
}

// A 16-bit drawer of whole 4 x `Height` blocks: entries of 4 x `Height`
// pixels row by row. `Rows` of the block's rows are drawn, `Gap` rows
// apart, from the entry's rows `Gap` apart (1 and 1 draw the whole block;
// 0x7C6C79 draws its rows 0 and 2 only).
template<int Height, int Rows, int Gap, Solid Kind>
void DrawWords(void const * codebook, void const * pointers, void * buffer, int across, int down, int width)
{
	auto * const out = static_cast<unsigned char *>(buffer);
	auto const * const book = static_cast<unsigned char const *>(codebook);
	std::size_t const pitch = static_cast<std::size_t>(width) * 2;
	EachCode(pointers, across, down, [&](int row, int column, unsigned code) {
		unsigned char * const at = out + static_cast<std::size_t>(row) * Height * pitch + static_cast<std::size_t>(column) * 8;
		if ((code & 0x8000) != 0) {
			if constexpr (Fixes::Enabled) {
				// FIX VqaNoColorTable: without a color table
				// (BuildColorTable never ran) the executable reads through
				// a null pointer; this leaves the block as it was.
				if (Kind == Solid::Table && ColorTable == nullptr) {
					return;
				}
			}
			FillRows16(at, pitch * Gap, SolidColor(Kind, code), Rows, 4);
		} else {
			CopyRows(at, pitch * Gap, book + static_cast<std::size_t>(code) * (8 * Height), 8 * Gap, Rows, 8);
		}
	});
}

// How a word-stream drawer finds the pixels to leave: 0x8000 exactly
// (0x7C3D60, 0x7C4260) or any with bit 15 (0x748AF0).
enum class Clear { Exact, HighBit };

// The word-stream drawers: 16-bit 4 x `Height` blocks, one word per block
// (see DrawWords4x4 in the header), `Rows` of the block's rows drawn `Gap`
// rows apart from the entry's rows `Gap` apart. The blocks are drawn row
// by row until the drawing place reaches the end of the buffer's `down`
// block rows.
// With no blocks across a row's end is never found and the drawing runs
// on along the buffer. The drawer trusts the stream to hold a word for
// every block (words of other kinds move nothing).
template<int Height, int Rows, int Gap, Clear Kind>
void DrawStream(void const * codebook, void const * pointers, void * buffer, int across, int down, int width)
{
	if constexpr (Fixes::Enabled) {
		// FIX VqaNoBlocks: with no blocks across the executable runs on
		// along the buffer; this draws nothing.
		if (across <= 0 || down <= 0) {
			return;
		}
	}
	auto * const out = static_cast<unsigned char *>(buffer);
	auto const * const book = static_cast<unsigned char const *>(codebook);
	auto const * words = static_cast<unsigned char const *>(pointers);
	std::size_t const pitch = static_cast<std::size_t>(width) * 2;
	std::size_t const blockRow = pitch * Height;
	unsigned char * const end = out + blockRow * static_cast<std::size_t>(down);
	unsigned char * rowStart = out;
	unsigned char * rowEnd = rowStart + static_cast<std::size_t>(across) * 8;
	unsigned char * at = out;
	while (at < end) {
		unsigned short word;
		std::memcpy(&word, words, 2);
		words += 2;
		unsigned const kind = word & 0xE000u;
		unsigned char const * const entry = book + static_cast<std::size_t>(word & 0x1FFFu) * (8 * Height);
		if (kind == 0) {
			CopyRows(at, pitch * Gap, entry, 8 * Gap, Rows, 8);
			at += 8;
		} else if (kind == 0x2000) {
			for (int row = 0; row < Rows; ++row) {
				for (int pixel = 0; pixel < 4; ++pixel) {
					unsigned short color;
					std::memcpy(&color, entry + row * Gap * 8 + pixel * 2, 2);
					bool const clear = Kind == Clear::Exact ? color == 0x8000 : (color & 0x8000) != 0;
					if (!clear) {
						std::memcpy(at + row * Gap * pitch + pixel * 2, &color, 2);
					}
				}
			}
			at += 8;
		} else if (kind == 0x4000) {
			at += 8;
		}
		if (at == rowEnd) {
			rowStart += blockRow;
			rowEnd = rowStart + static_cast<std::size_t>(across) * 8;
			at = rowStart;
		}
	}
}

} // namespace

// gamemd 0x7C6D40 VQA::DrawBlocks4x2(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawBlocks4x2(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawBytes<4, 2>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x7C6DD6 VQA::DrawBlocks4x4(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawBlocks4x4(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawBytes<4, 4>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x7C7174 VQA::DrawBlocks4x8(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawBlocks4x8(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawBytes<4, 8>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x7C726A VQA::DrawBlocks8x4(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawBlocks8x4(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawBytes<8, 4>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x7C6E94 VQA::DrawBlocks4x4Half(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawBlocks4x4Half(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawHalf<16>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x7C6F2E VQA::DrawBlocks4x4HalfOdd(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawBlocks4x4HalfOdd(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawHalf<8>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x7C6B70 VQA::DrawBlocks4x4Table(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawBlocks4x4Table(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawWords<4, 4, 1, Solid::Table>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x7C6C79 VQA::DrawBlocks4x4TableInterlaced(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawBlocks4x4TableInterlaced(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawWords<4, 2, 2, Solid::Table>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x7C6FC8 VQA::DrawBlocks4x4Raw(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawBlocks4x4Raw(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawWords<4, 4, 1, Solid::Raw>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x7C70C4 VQA::DrawBlocks4x2Raw(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawBlocks4x2Raw(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawWords<2, 2, 1, Solid::Raw>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x7C3D60 VQA::DrawWords4x4(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawWords4x4(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawStream<4, 4, 1, Clear::Exact>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x7C4260 VQA::DrawWords4x2(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawWords4x2(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawStream<2, 2, 1, Clear::Exact>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x748AF0 VQA::DrawWords4x4Interlaced(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawWords4x4Interlaced(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawStream<4, 2, 2, Clear::HighBit>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// The partial-frame drawers (the second drawer, SetupBlocks and
// VQAClass): a stream of words that each say what the next blocks are.
// Quirks of every one are kept: a code no case names moves nothing, and
// the drawing place changes block rows only when it lands exactly on the
// row's end (or, for the 8-bit ones, when the block count is a multiple of
// the blocks across).

namespace {

unsigned Get16(unsigned char const * at)
{
	std::uint16_t value;
	std::memcpy(&value, at, 2);
	return value;
}

std::uint32_t Get32(unsigned char const * at)
{
	std::uint32_t value;
	std::memcpy(&value, at, 4);
	return value;
}

void Put16(unsigned char * at, unsigned value)
{
	std::uint16_t const word = static_cast<std::uint16_t>(value);
	std::memcpy(at, &word, 2);
}

void Put32(unsigned char * at, std::uint32_t value)
{
	std::memcpy(at, &value, 4);
}

// The color of a solid run: the word itself, or the color table's entry
// for it (0xB1D14C, read for the whole word: 0xFFFE and 0xFFFF read past
// the table's 0x1FFFC bytes, as in the executable).
template<Solid Kind>
std::uint32_t RunColor(unsigned word)
{
	unsigned color = word;
	if constexpr (Kind == Solid::Table) {
		color = ColorTable[word];
	}
	return static_cast<std::uint32_t>(color) | (static_cast<std::uint32_t>(color) << 16);
}

// The 16-bit run drawers 0x7C39C0, 0x7483B0 and 0x748750: 4x4 blocks of
// 0x20-byte entries; per word the top nibble says what follows and the
// low 12 bits are a count of blocks: 0 a solid run (one color word), 1
// blocks skipped, 2 one entry repeated, 3 the same leaving the pixels with
// bit 15, 5 blocks each of its own color word, 6 blocks each of its own
// entry, 7 the same leaving the pixels with bit 15; any other nibble moves
// nothing. Interlaced (0x748750) draws the block's rows 0 and 2 only, from
// the entry's rows 0 and 2, except that kind 7 reads the entry's rows 0
// and 1. The blocks of kinds 5 and 6 step their rows by the row's bytes
// rounded down to four (the width odd: a byte short) unless interlaced.
template<Solid Color, bool Interlaced>
void DrawRuns(void const * codebook, void const * pointers, void * buffer, int across, int down, int width)
{
	auto const * const book = static_cast<unsigned char const *>(codebook);
	auto const * words = static_cast<unsigned char const *>(pointers);
	auto * rowStart = static_cast<unsigned char *>(buffer);
	std::ptrdiff_t const pitch = static_cast<std::ptrdiff_t>(width) * 2;
	int const rows = Interlaced ? 2 : 4;
	std::ptrdiff_t const rowStep = Interlaced ? pitch * 2 : pitch;
	std::ptrdiff_t const blockStep = Interlaced ? pitch * 2 : (pitch & ~static_cast<std::ptrdiff_t>(3));
	std::ptrdiff_t const entryRow = Interlaced ? 16 : 8;
	unsigned char * const end = rowStart + static_cast<std::ptrdiff_t>(down) * pitch * 4;
	unsigned char * rowEnd = rowStart + static_cast<std::ptrdiff_t>(across) * 8;
	unsigned char * at = rowStart;
	while (at < end) {
		unsigned const code = Get16(words);
		words += 2;
		unsigned const count = code & 0x0FFF;
		switch (code & 0xF000) {
		case 0x0000: {
			std::uint32_t const color = RunColor<Color>(Get16(words));
			words += 2;
			for (int row = 0; row < rows; ++row) {
				for (unsigned pair = 0; pair < count * 2; ++pair) {
					Put32(at + row * rowStep + pair * 4, color);
				}
			}
			at += count * 8;
			break;
		}
		case 0x1000:
			at += count * 8;
			break;
		case 0x2000:
		case 0x3000: {
			unsigned char const * const entry = book + Get16(words) * 0x20;
			words += 2;
			for (int row = 0; row < rows; ++row) {
				for (int pixel = 0; pixel < 4; ++pixel) {
					unsigned const color = Get16(entry + row * entryRow + pixel * 2);
					if ((code & 0xF000) == 0x3000 && (color & 0x8000) != 0) {
						continue;
					}
					for (unsigned block = 0; block < count; ++block) {
						Put16(at + row * rowStep + pixel * 2 + block * 8, color);
					}
				}
			}
			at += count * 8;
			break;
		}
		case 0x5000:
			for (unsigned block = 0; block < count; ++block) {
				std::uint32_t const color = RunColor<Color>(Get16(words));
				words += 2;
				for (int row = 0; row < rows; ++row) {
					Put32(at + row * blockStep, color);
					Put32(at + row * blockStep + 4, color);
				}
				at += 8;
			}
			break;
		case 0x6000:
			for (unsigned block = 0; block < count; ++block) {
				unsigned char const * const entry = book + Get16(words) * 0x20;
				words += 2;
				for (int row = 0; row < rows; ++row) {
					Put32(at + row * blockStep, Get32(entry + row * entryRow));
					Put32(at + row * blockStep + 4, Get32(entry + row * entryRow + 4));
				}
				at += 8;
			}
			break;
		case 0x7000:
			for (unsigned block = 0; block < count; ++block) {
				unsigned char const * const entry = book + Get16(words) * 0x20;
				words += 2;
				for (int row = 0; row < rows; ++row) {
					for (int pixel = 0; pixel < 4; ++pixel) {
						unsigned const color = Get16(entry + (row * 4 + pixel) * 2);
						if ((color & 0x8000) == 0) {
							Put16(at + row * rowStep + pixel * 2, color);
						}
					}
				}
				at += 8;
			}
			break;
		default:
			break;
		}
		if (at == rowEnd) {
			rowStart += pitch * 4;
			rowEnd = rowStart + static_cast<std::ptrdiff_t>(across) * 8;
			at = rowStart;
		}
	}
}

// A 16-bit entry's two dwords per row repeated `count` blocks across, for
// `rows` rows `step` bytes apart, from entry rows `entryRow` bytes apart.
void RepeatEntry(unsigned char * at, unsigned char const * entry, unsigned count, int rows, std::ptrdiff_t step, std::ptrdiff_t entryRow)
{
	for (int row = 0; row < rows; ++row) {
		std::uint32_t const left = Get32(entry + row * entryRow);
		std::uint32_t const right = Get32(entry + row * entryRow + 4);
		for (unsigned block = 0; block < count; ++block) {
			Put32(at + row * step + block * 8, left);
		}
		for (unsigned block = 0; block < count; ++block) {
			Put32(at + row * step + block * 8 + 4, right);
		}
	}
}

// One 16-bit block's two dwords per row, `rows` rows.
void CopyEntry(unsigned char * at, unsigned char const * entry, int rows, std::ptrdiff_t step, std::ptrdiff_t entryRow)
{
	for (int row = 0; row < rows; ++row) {
		Put32(at + row * step, Get32(entry + row * entryRow));
		Put32(at + row * step + 4, Get32(entry + row * entryRow + 4));
	}
}

// The 16-bit code drawers 0x7C3EB0 (4x4 blocks, 0x20-byte entries) and
// 0x7C43A0 (4x2, 0x10): per word the top three bits say what the block
// is, the low 13 bits the entry: 0 blocks skipped (the low byte's
// count), 0x2000 the entry of the low byte repeated 2 + 2 x bits 8-12
// blocks, 0x4000 the low byte's entry and then as many entries as that
// count, one per byte after the word (rows stepped by the row's bytes
// rounded down to four), 0x6000 one entry, 0x8000 one entry leaving its
// pixels of 0x8000 exactly, 0xA000 one entry repeated the count of the
// byte after the word, 0xC000 the same leaving the pixels of 0x8000;
// 0xE000 moves nothing.
template<int Height>
void DrawCodes(void const * codebook, void const * pointers, void * buffer, int across, int down, int width)
{
	constexpr std::ptrdiff_t Entry = 8 * Height;
	auto const * const book = static_cast<unsigned char const *>(codebook);
	auto const * words = static_cast<unsigned char const *>(pointers);
	auto * rowStart = static_cast<unsigned char *>(buffer);
	std::ptrdiff_t const pitch = static_cast<std::ptrdiff_t>(width) * 2;
	std::ptrdiff_t const quad = pitch & ~static_cast<std::ptrdiff_t>(3);
	unsigned char * const end = rowStart + static_cast<std::ptrdiff_t>(down) * pitch * Height;
	unsigned char * rowEnd = rowStart + static_cast<std::ptrdiff_t>(across) * 8;
	unsigned char * at = rowStart;
	while (at < end) {
		unsigned const code = Get16(words);
		unsigned char const * next = words + 2;
		unsigned const index = code & 0x1FFF;
		switch (code & 0xE000) {
		case 0x0000:
			at += (code & 0xFF) * 8;
			break;
		case 0x2000: {
			unsigned const count = ((index >> 7) & 0x3E) + 2;
			RepeatEntry(at, book + (code & 0xFF) * Entry, count, Height, pitch, 8);
			at += count * 8;
			break;
		}
		case 0x4000: {
			unsigned count = ((index >> 7) & 0x3E) + 2;
			CopyEntry(at, book + (code & 0xFF) * Entry, Height, quad, 8);
			for (; at += 8, count != 0; --count) {
				unsigned const byte = *next;
				next += 1;
				CopyEntry(at, book + byte * Entry, Height, quad, 8);
			}
			break;
		}
		case 0x6000:
			CopyEntry(at, book + index * Entry, Height, pitch, 8);
			at += 8;
			break;
		case 0x8000: {
			unsigned char const * const entry = book + index * Entry;
			for (int row = 0; row < Height; ++row) {
				for (int pixel = 0; pixel < 4; ++pixel) {
					unsigned const color = Get16(entry + row * 8 + pixel * 2);
					if (color != 0x8000) {
						Put16(at + row * pitch + pixel * 2, color);
					}
				}
			}
			at += 8;
			break;
		}
		case 0xA000: {
			unsigned const count = *next;
			next = words + 3;
			RepeatEntry(at, book + index * Entry, count, Height, pitch, 8);
			at += count * 8;
			break;
		}
		case 0xC000: {
			unsigned const count = *next;
			next = words + 3;
			unsigned char const * const entry = book + index * Entry;
			for (int row = 0; row < Height; ++row) {
				for (int pixel = 0; pixel < 4; ++pixel) {
					unsigned const color = Get16(entry + row * 8 + pixel * 2);
					if (color == 0x8000) {
						continue;
					}
					for (unsigned block = 0; block < count; ++block) {
						Put16(at + row * pitch + pixel * 2 + block * 8, color);
					}
				}
			}
			at += count * 8;
			break;
		}
		default:
			break;
		}
		words = next;
		if (at == rowEnd) {
			rowStart += pitch * Height;
			rowEnd = rowStart + static_cast<std::ptrdiff_t>(across) * 8;
			at = rowStart;
		}
	}
}

// The 8-bit partial drawers 0x7C4730, 0x7C4B80, 0x7C4F90, 0x7C53A0 and
// 0x7C57D0: blocks of `Width` x `Height` bytes from entries of `Entry`
// bytes (rows 4 bytes apart, pixels `Step` apart: the half-size drawer
// takes the bytes 0 and 2 of the entry's rows 0 and 1). A word without
// bit 15 is an entry; with it the top nibble says: 0xE000 the entry of
// the low 12 bits, 0xF000 a block of the low byte's color, 0xC000 a run
// of the low 12 bits' blocks colored by the bytes of the words after it
// (high byte first, two a word: an odd count draws one block less but
// counts it), 0xA000 the low 12 bits' blocks of the next word's entry
// (without bit 15), color (0x8000 with its low byte) or entry (0xC000
// with its low 12 bits), 0xB000 bits 8-11 blocks of the low byte's color.
// `Clear`: color 0 is left as it was (the entries' pixels of 0 in 0xE000
// and the next word's 0xC000 entries, the colors 0). The blocks are
// counted, and when the count is a multiple of the blocks across the
// drawing place goes to the next block row's start.
template<int Width, int Height, int Entry, int Step, bool Clear>
void DrawPartial(void const * codebook, void const * pointers, void * buffer, unsigned across, unsigned down, int width)
{
	auto const * const book = static_cast<unsigned char const *>(codebook);
	auto const * words = static_cast<unsigned char const *>(pointers);
	auto * rowStart = static_cast<unsigned char *>(buffer);
	unsigned char * at = rowStart;
	std::ptrdiff_t const pitch = width;
	unsigned const total = across * down;
	unsigned done = 0;
	// One block of the entry's bytes; `clear` leaves its bytes of 0.
	auto copy = [&](unsigned char * to, unsigned char const * entry, bool clear) {
		for (int row = 0; row < Height; ++row) {
			for (int pixel = 0; pixel < Width; ++pixel) {
				unsigned char const color = entry[row * 4 + pixel * Step];
				if (!clear || color != 0) {
					to[row * pitch + pixel] = color;
				}
			}
		}
	};
	// `count` blocks of the color across (none when it is 0 and `Clear`).
	auto fill = [&](unsigned char * to, unsigned char color, unsigned count) {
		if (Clear && color == 0) {
			return;
		}
		for (int row = 0; row < Height; ++row) {
			std::memset(to + row * pitch, color, count * Width);
		}
	};
	if (total == 0) {
		return;
	}
	do {
		unsigned const code = Get16(words);
		if ((code & 0x8000) == 0) {
			copy(at, book + code * Entry, false);
			at += Width;
			words += 2;
			done += 1;
		} else {
			unsigned const kind = code & 0xF000;
			unsigned char const color = static_cast<unsigned char>(code);
			if (kind == 0xE000 || kind == 0xF000) {
				if (kind == 0xE000) {
					copy(at, book + (code & 0xFFF) * Entry, Clear);
				} else {
					fill(at, color, 1);
				}
				at += Width;
				words += 2;
				done += 1;
			} else if (kind == 0xC000) {
				unsigned pairs = (code & 0xFFF) >> 1;
				for (; words += 2, pairs != 0; --pairs) {
					unsigned const two = Get16(words);
					fill(at, static_cast<unsigned char>(two >> 8), 1);
					at += Width;
					fill(at, static_cast<unsigned char>(two), 1);
					at += Width;
				}
				done += code & 0xFFF;
			} else if (kind == 0xA000) {
				unsigned const what = Get16(words + 2);
				unsigned const count = code & 0xFFF;
				if ((what & 0x8000) == 0 || (what & 0xC000) == 0xC000) {
					unsigned char const * const entry = book + ((what & 0x8000) == 0 ? what : what & 0xFFF) * Entry;
					bool const clear = Clear && (what & 0x8000) != 0;
					for (unsigned block = 0; block < count; ++block) {
						copy(at + block * Width, entry, clear);
					}
				} else {
					fill(at, static_cast<unsigned char>(what), count);
				}
				at += count * Width;
				done += count;
				words += 4;
			} else if (kind == 0xB000) {
				unsigned const count = (code >> 8) & 0xF;
				fill(at, color, count);
				at += count * Width;
				done += count;
				words += 2;
			} else {
				// 0x8000, 0x9000 and 0xD000 take no word and no block:
				// the executable reads the same word forever.
				if constexpr (Fixes::Enabled) {
					// FIX VQAPartialStuckCode: the executable hangs on
					// such a word; this stops drawing the frame.
					return;
				}
			}
		}
		if (done % across == 0) {
			rowStart += pitch * Height;
			at = rowStart;
		}
	} while (done < total);
}

} // namespace

// gamemd 0x7C39C0 VQA::DrawRuns4x4(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawRuns4x4(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawRuns<Solid::Raw, false>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x7483B0 VQA::DrawRuns4x4Table(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawRuns4x4Table(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawRuns<Solid::Table, false>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x748750 VQA::DrawRuns4x4TableInterlaced(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawRuns4x4TableInterlaced(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawRuns<Solid::Table, true>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x7C3EB0 VQA::DrawCodes4x4(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawCodes4x4(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawCodes<4>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x7C43A0 VQA::DrawCodes4x2(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawCodes4x2(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawCodes<2>(codebook, pointers, buffer, blocksAcross, blocksDown, width);
}

// gamemd 0x748C30 VQA::DrawCodes4x4Interlaced(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawCodes4x4Interlaced(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	// DrawCodes<4> drawing the block's rows 0 and 2 from the entry's rows
	// 0 and 2, with its own quirks: kinds 0x6000 and 0x8000 draw four
	// rows two apart (rows 0, 2, 4 and 6, the last two in the block row
	// below, from the entry's rows 0, 2 and the next entry's rows 0 and
	// 2) and leave the drawing place a block row down; kind 0x4000 draws
	// its first block's rows 0 and 1 (the row's bytes rounded down to
	// four apart); 0x8000 and 0xC000 leave every pixel with bit 15.
	auto const * const book = static_cast<unsigned char const *>(codebook);
	auto const * words = static_cast<unsigned char const *>(pointers);
	auto * rowStart = static_cast<unsigned char *>(buffer);
	std::uint32_t const bytes = static_cast<std::uint32_t>(width) * 2; // EBX
	std::ptrdiff_t const pitch = static_cast<std::ptrdiff_t>(width) * 2;
	unsigned char * const end = rowStart + static_cast<std::ptrdiff_t>(blocksDown) * pitch * 4;
	unsigned char * rowEnd = rowStart + static_cast<std::ptrdiff_t>(blocksAcross) * 8;
	unsigned char * at = rowStart;
	while (at < end) {
		unsigned const code = Get16(words);
		unsigned char const * next = words + 2;
		unsigned const index = code & 0x1FFF;
		switch (code & 0xE000) {
		case 0x0000:
			at += (code & 0xFF) * 8;
			break;
		case 0x2000: {
			unsigned const count = ((index >> 7) & 0x3E) + 2;
			RepeatEntry(at, book + (code & 0xFF) * 0x20, count, 2, pitch * 2, 16);
			at += count * 8;
			break;
		}
		case 0x4000: {
			unsigned count = ((index >> 7) & 0x3E) + 2;
			CopyEntry(at, book + (code & 0xFF) * 0x20, 2, static_cast<std::ptrdiff_t>((bytes >> 2) * 4), 16);
			at += 8;
			for (; count != 0; --count) {
				unsigned const byte = *next;
				next += 1;
				CopyEntry(at, book + byte * 0x20, 2, static_cast<std::ptrdiff_t>((bytes >> 2) << 3), 16);
				at += 8;
			}
			break;
		}
		case 0x6000:
			CopyEntry(at, book + index * 0x20, 4, pitch * 2, 16);
			at += pitch * 4 + 8;
			break;
		case 0x8000: {
			unsigned char const * const entry = book + index * 0x20;
			for (int row = 0; row < 4; ++row) {
				for (int pixel = 0; pixel < 4; ++pixel) {
					unsigned const color = Get16(entry + row * 16 + pixel * 2);
					if ((color & 0x8000) == 0) {
						Put16(at + row * pitch * 2 + pixel * 2, color);
					}
				}
			}
			at += pitch * 4 + 8;
			break;
		}
		case 0xA000: {
			unsigned const count = *next;
			next = words + 3;
			RepeatEntry(at, book + index * 0x20, count, 2, pitch * 2, 16);
			at += count * 8;
			break;
		}
		case 0xC000: {
			unsigned const count = *next;
			next = words + 3;
			unsigned char const * const entry = book + index * 0x20;
			for (int row = 0; row < 2; ++row) {
				for (int pixel = 0; pixel < 4; ++pixel) {
					unsigned const color = Get16(entry + row * 16 + pixel * 2);
					if ((color & 0x8000) != 0) {
						continue;
					}
					for (unsigned block = 0; block < count; ++block) {
						Put16(at + row * pitch * 2 + pixel * 2 + block * 8, color);
					}
				}
			}
			at += count * 8;
			break;
		}
		default:
			break;
		}
		words = next;
		if (at == rowEnd) {
			rowStart += pitch * 4;
			rowEnd = rowStart + static_cast<std::ptrdiff_t>(blocksAcross) * 8;
			at = rowStart;
		}
	}
}

// gamemd 0x7C4730 VQA::DrawPartial4x4(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawPartial4x4(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawPartial<4, 4, 0x10, 1, true>(codebook, pointers, buffer, static_cast<unsigned>(blocksAcross), static_cast<unsigned>(blocksDown), width);
}

// gamemd 0x7C4B80 VQA::DrawPartial4x4Opaque(const void *, const void *, void *, int, int, int) (?)
// gamemd 0x7C4F30 VQA::DrawPartial4x4Opaque(const void *, const void *, void *, int, int, int) (?) (no function starts there: part of 0x7C4B80)
// 0x7C4F30 .. 0x7C4F89 is the drawer's tail (the copy's row loop ended,
// the word and the block counted, the next row of blocks at the end of
// a row, the loop back to 0x7C4BBA); a word of the table at 0x874968
// (values rising about 0x208 at a time) happens to equal its address.
void VQA::DrawPartial4x4Opaque(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawPartial<4, 4, 0x10, 1, false>(codebook, pointers, buffer, static_cast<unsigned>(blocksAcross), static_cast<unsigned>(blocksDown), width);
}

// gamemd 0x7C4F90 VQA::DrawPartial4x4Half(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawPartial4x4Half(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawPartial<2, 2, 0x10, 2, true>(codebook, pointers, buffer, static_cast<unsigned>(blocksAcross), static_cast<unsigned>(blocksDown), width);
}

// gamemd 0x7C53A0 VQA::DrawPartial4x2(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawPartial4x2(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawPartial<4, 2, 8, 1, true>(codebook, pointers, buffer, static_cast<unsigned>(blocksAcross), static_cast<unsigned>(blocksDown), width);
}

// gamemd 0x7C57D0 VQA::DrawPartial4x2Opaque(const void *, const void *, void *, int, int, int) (?)
void VQA::DrawPartial4x2Opaque(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width)
{
	DrawPartial<4, 2, 8, 1, false>(codebook, pointers, buffer, static_cast<unsigned>(blocksAcross), static_cast<unsigned>(blocksDown), width);
}
