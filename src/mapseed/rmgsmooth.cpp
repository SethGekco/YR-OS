// The hills' corner smoothing (mapseed/rmgsmooth.h), wave 25a: converted
// from the disassembly.

#include "mapseed/rmgsmooth.h"

#include "mapseed/rmgcells.h"
#include "runtime/fixes.h"

#include <cstdint>
#include <cstring>

namespace {

// The byte at +0x04 (Locked) as the assembly tests and ors it. Modelling:
// read and written through its bytes, since the move stores 2 or 3 there
// (not a bool's value).
unsigned char Flags(RMGCornerStruct const & corner)
{
	unsigned char flags;
	std::memcpy(&flags, &corner.Locked, 1);
	return flags;
}

void Mark_Moved(RMGCornerStruct & corner)
{
	unsigned char const flags = static_cast<unsigned char>(Flags(corner) | 2u); // `orl $2, 0x4(%esi)`
	std::memcpy(&corner.Locked, &flags, 1);
}

} // namespace

// gamemd 0x7C6620 RMG::Smooth_Corners(int, int, int, int) (?)
int RMG::Smooth_Corners(int x, int y, int direction, int mode)
{
	// 0xB0B6EC, 0x8759A4: no bounds check on (x, y) or its neighbours.
	std::uint32_t const height = static_cast<std::uint32_t>(Corners[y * CornerColumns + x].Height); // [ebp-4]
	for (int dy = -1; dy < 2; ++dy) {     // EDI
		for (int dx = -1; dx < 2; ++dx) { // ECX
			if ((dy | dx) == 0) {
				continue;
			}
			int const nx = x + dx; // [ebp-8]
			int const ny = y + dy; // [ebp-0xC]
			if constexpr (Fixes::Enabled) {
				// FIX RMGSmoothBounds: the executable reads (and may move) the
				// corners round (x, y) with no bounds check: at the grid's
				// edges it reaches the row before or after (the left and
				// right edges) and memory before or past the grid (the top
				// and bottom, a fault); this passes over neighbours outside
				// the grid.
				if (nx < 0 || nx >= CornerColumns || ny < 0 || ny >= CornerRows) {
					continue;
				}
			}
			RMGCornerStruct & corner = Corners[ny * CornerColumns + nx]; // Corners read again
			std::uint32_t difference = static_cast<std::uint32_t>(corner.Height) - height;
			if ((difference & 0x80000000u) != 0) { // `cltd` / `xor` / `sub`
				difference = 0u - difference;
			}
			if ((Flags(corner) & 1u) != 0) { // `testl $1, 0x4(%esi)`
				if (mode != 0) {
					continue;
				}
				if (difference <= 12) { // `jbe`
					continue;
				}
				return 0;
			}
			if (difference <= 12) {
				continue;
			}
			std::uint32_t const at = static_cast<std::uint32_t>(corner.Height);
			if (direction == 1) {
				if (at < height) { // `jae` skips
					corner.Height = static_cast<int>(height - 12u);
					Mark_Moved(corner);
				}
			} else if (at > height) { // `jbe` skips
				corner.Height = static_cast<int>(height + 12u);
				Mark_Moved(corner);
			}
			if (Smooth_Corners(nx, ny, direction, mode) == 0 && mode == 0) {
				return 0;
			}
		}
	}
	return 1;
}
