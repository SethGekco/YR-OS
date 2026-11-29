// The 8-bit picture doubler (drawing/interpolate.h), wave 25a: hand-written
// assembly with no source, converted from the disassembly.

#include "drawing/interpolate.h"

#include "runtime/fixes.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

unsigned char const * Interpolate::Palette = nullptr; // 0xA8F918
unsigned char Interpolate::Table[0x10000] = {};      // 0xA8F91C
unsigned char Interpolate::RowA[0xA00] = {};          // 0x877D20
unsigned char Interpolate::RowB[0xA04] = {};          // 0x878720
unsigned char Interpolate::RowMid[0xA0C] = {};        // 0x879124

namespace {

// The colour between `a` and `b` (the index b * 256 + a, a 16-bit word of
// the two pixels as the assembly reads it).
unsigned char Between(unsigned char a, unsigned char b)
{
	return Interpolate::Table[static_cast<unsigned>(a) | (static_cast<unsigned>(b) << 8)];
}

// The pair loop's count, (width - 2) >> 1 as a logical shift.
std::uint32_t Pairs(int width)
{
	return (static_cast<std::uint32_t>(width) - 2u) >> 1;
}

// One doubled row written to `dest` (and to `copy` when it is not null):
// the body 0x7E0001, 0x7E00A6 and 0x7E0170 each carry in line. The
// source pointer is moved on past what was read.
void Double_Row(unsigned char const *& source, unsigned char * dest, unsigned char * copy, int width)
{
	std::uint32_t count = Pairs(width);
	// The dword read takes the bytes a, b, c and one more (unused; read
	// within the row by the assembly). Modelling: the fourth byte is not
	// read here.
	do {
		unsigned char const a = source[0];
		unsigned char const b = source[1];
		unsigned char const c = source[2];
		source += 2;
		unsigned char const out[4] = {a, Between(a, b), b, Between(b, c)};
		std::memcpy(dest, out, 4);
		dest += 4;
		if (copy != nullptr) {
			std::memcpy(copy, out, 4);
			copy += 4;
		}
	} while (--count != 0); // `dec` / `jne`: 0 runs 2^32 - 1 more times
	unsigned char const a = source[0];
	unsigned char const b = source[1];
	source += 2;
	unsigned char const out[4] = {a, Between(a, b), b, 0};
	std::memcpy(dest, out, 4);
	if (copy != nullptr) {
		std::memcpy(copy, out, 4);
	}
}

// Whether a row of `width` may be doubled under Fixes: not for a width
// below 4 or one whose doubling does not fit the line buffers (FIX
// InterpolateCounts, see Interpolate::Scale_Row_2X).
bool Width_Allowed(int width)
{
	return width >= 4 && static_cast<std::size_t>(width) * 2 <= sizeof(Interpolate::RowA);
}

} // namespace

// gamemd 0x7E02CB Interpolate::Build_Table() (?)
void Interpolate::Build_Table()
{
	if constexpr (Fixes::Enabled) {
		// FIX InterpolateNoPalette: the executable reads the palette
		// through 0xA8F918 unchecked (a fault while none is set); this
		// builds nothing then.
		if (Palette == nullptr) {
			return;
		}
	}
	unsigned char const * const palette = Palette; // 0xA8F918, read again for each colour
	unsigned entry = 0;                              // [ebp-0x10]
	for (int i = 0; i < 256; ++i) {                  // esi, [ebp-4] counted down
		unsigned char const * const first = palette + i * 3;
		for (int j = 0; j < 256; ++j) {              // edi, ecx counted down
			unsigned char const * const second = palette + j * 3;
			// The mean in a byte: the sum wraps before the shift.
			unsigned char const red = static_cast<unsigned char>(first[0] + second[0]) >> 1;   // bl
			unsigned char const green = static_cast<unsigned char>(first[1] + second[1]) >> 1; // bh
			unsigned char const blue = static_cast<unsigned char>(first[2] + second[2]) >> 1;  // dl
			unsigned best = 0;                 // [ebp-0x18]
			std::uint32_t bestDistance = ~0u; // [ebp-0x1C]
			for (unsigned k = 0; k < 256; ++k) { // [ebp-0x14], `jb`
				unsigned char const * const colour = palette + k * 3;
				// `sub` then `imul al`: the byte difference taken as signed,
				// squared into AX.
				auto const square = [](unsigned char x, unsigned char y) -> std::uint32_t {
					int const d = static_cast<signed char>(static_cast<unsigned char>(x - y));
					return static_cast<std::uint32_t>(static_cast<std::uint16_t>(d * d));
				};
				std::uint32_t const distance = square(colour[0], red) + square(colour[1], green) + square(colour[2], blue);
				if (distance <= bestDistance) { // `ja` skips: of equal ones the last wins
					bestDistance = distance;
					best = k;
					if (distance == 0) {
						break;
					}
				}
			}
			Table[entry++] = static_cast<unsigned char>(best); // 0xA8F91C
		}
	}
}

// gamemd 0x7E0170 Interpolate::Scale_Row_2X(void const *, void *, int) (?)
void Interpolate::Scale_Row_2X(unsigned char const * source, unsigned char * dest, int width)
{
	if constexpr (Fixes::Enabled) {
		// FIX InterpolateCounts: the executable's loops take their counts
		// down before testing them, so a width below 4 (a pair count of 0,
		// or a huge one from the logical shift), no rows (the three
		// doublers), a single row (Scale_2X_Interpolated) or no bytes
		// (Blend_Rows) run about 2^32 times, writing far past the buffers;
		// and a width over 1280 writes past the line buffers. This draws
		// nothing for any of them.
		if (!Width_Allowed(width)) {
			return;
		}
	}
	Double_Row(source, dest, nullptr, width);
}

// gamemd 0x7E01D2 Interpolate::Blend_Rows(void const *, void const *, void *, int) (?)
void Interpolate::Blend_Rows(unsigned char const * a, unsigned char const * b, unsigned char * dest, int count)
{
	std::uint32_t bytes = static_cast<std::uint32_t>(count) * 2u; // `add ecx, ecx`
	if constexpr (Fixes::Enabled) {
		// (FIX InterpolateCounts, see Interpolate::Scale_Row_2X)
		if (count < 1 || static_cast<std::size_t>(bytes) > sizeof(RowMid)) {
			return;
		}
	}
	do {
		*dest++ = Between(*a++, *b++);
	} while (--bytes != 0);
}

// gamemd 0x7E0001 Interpolate::Scale_2X_Interlaced(void const *, void *, int, int, int) (?)
void Interpolate::Scale_2X_Interlaced(unsigned char const * source, unsigned char * dest, int rows, int width, int pitch)
{
	if constexpr (Fixes::Enabled) {
		// (FIX InterpolateCounts, see Interpolate::Scale_Row_2X)
		if (rows < 1 || !Width_Allowed(width)) {
			return;
		}
	}
	unsigned char * line = dest; // [ebp-4]
	std::uint32_t left = static_cast<std::uint32_t>(rows); // [ebp+0x10], `decl` / `jne`
	do {
		Double_Row(source, line, nullptr, width);
		line += pitch;
	} while (--left != 0);
}

// gamemd 0x7E00A6 Interpolate::Scale_2X_Doubled(void const *, void *, int, int, int) (?)
void Interpolate::Scale_2X_Doubled(unsigned char const * source, unsigned char * dest, int rows, int width, int pitch)
{
	if constexpr (Fixes::Enabled) {
		// (FIX InterpolateCounts, see Interpolate::Scale_Row_2X)
		if (rows < 1 || !Width_Allowed(width)) {
			return;
		}
	}
	// Half the pitch by a logical shift. Modelling: added as a positive
	// offset (a negative pitch, which no caller passes, moves the 32-bit
	// pointer by about 2 GB there).
	std::ptrdiff_t const half = static_cast<std::ptrdiff_t>(static_cast<std::uint32_t>(pitch) >> 1);
	std::size_t const copied = static_cast<std::size_t>(static_cast<std::uint32_t>(width) >> 1) * 4; // `rep movsd`
	unsigned char * line = dest; // [ebp-4]
	std::uint32_t left = static_cast<std::uint32_t>(rows); // [ebp+0x10]
	do {
		// [ebp-8] is cleared each row and never read.
		Double_Row(source, line, RowMid, width); // 0x879124
		line += half;
		std::memcpy(line, RowMid, copied);
		line += half;
	} while (--left != 0);
}

// gamemd 0x7E01FB Interpolate::Scale_2X_Interpolated(void const *, void *, int, int, int) (?)
void Interpolate::Scale_2X_Interpolated(unsigned char const * source, unsigned char * dest, int rows, int width, int pitch)
{
	if constexpr (Fixes::Enabled) {
		// (FIX InterpolateCounts, see Interpolate::Scale_Row_2X)
		if (rows < 2 || !Width_Allowed(width)) {
			return;
		}
	}
	unsigned char * line = dest;      // [ebp-4]
	unsigned char * current = RowA;   // [ebp-0xC] 0x877D20
	unsigned char * previous = RowB;  // [ebp-0x10] 0x878720
	std::size_t const copied = static_cast<std::size_t>(static_cast<std::uint32_t>(width) >> 1) * 4; // [ebp-8] dwords
	// Half the pitch, a logical shift written back over the argument.
	// Modelling: added as a positive offset (see Scale_2X_Doubled).
	std::ptrdiff_t const half = static_cast<std::ptrdiff_t>(static_cast<std::uint32_t>(pitch) >> 1);
	auto const swap = [&current, &previous]() {
		unsigned char * const was = current;
		current = previous;
		previous = was;
	};
	Scale_Row_2X(source, current, width); // 0x7E0170
	swap();
	source += width;
	std::uint32_t left = static_cast<std::uint32_t>(rows) - 1u; // `decl`, no test
	do {
		Scale_Row_2X(source, current, width);     // 0x7E0170
		Blend_Rows(previous, current, RowMid, width); // 0x7E01D2; 0x879124
		std::memcpy(line, previous, copied);
		line += half;
		std::memcpy(line, RowMid, copied);
		line += half;
		source += width;
		swap();
	} while (--left != 0);
	// The row after the last.
	if constexpr (Fixes::Enabled) {
		// FIX InterpolateLastRow: the executable doubles the source row
		// after the last (read past the picture) for the last line and
		// never writes the last row's own doubling; this writes that.
		std::memcpy(line, previous, copied);
		return;
	}
	Scale_Row_2X(source, current, width); // 0x7E0170
	std::memcpy(line, current, copied);
}
