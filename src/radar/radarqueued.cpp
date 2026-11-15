// The radar's queued cells drawn into its pixel buffer and picture
// (wave 18g).

#include "radar/radarclass.h"

#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "map/mapclass.h"

#include <cstring>

// gamemd 0x655250 RadarClass::DrawQueuedCells() (?)
// From the disassembly (the pseudocode is complete, but the stack places
// of the two colours and of sub_6547C0's arguments are read from it).
void RadarClass::DrawQueuedCells()
{
	RectangleStruct drawn{0, 0, 0, 0};
	for (int i = unknown_cells_1224.Count - 1; i >= 0; --i) { // +0x1234
		CellStruct const cell = unknown_cells_1224.Items[i]; // +0x1228
		// MERGE: called on `this` in the executable, the map object.
		if (!MapClass::Instance.IsWithinUsableArea(cell, true)) { // 0x578460
			continue;
		}
		int column = unknown_1490 - cell.Y + cell.X; // +0x1490
		int const row = cell.Y - unknown_1498 + cell.X; // +0x1498
		int width = 2;
		if (column == -1) {
			column = 0;
			width = 1;
		} else if (column == MapClass::Instance.VisibleRect.Width * 2 - 1) { // +0x104 on the map object
			width = 1;
		}
		RectangleStruct const place{column, row, width, 1};
		RectangleStruct const buffer{0, 0, unknown_1240, unknown_1244}; // +0x1240, +0x1244
		RectangleStruct clipped{};
		Drawing::Intersect(&clipped, place, buffer, nullptr, nullptr); // 0x421B60
		if (clipped.Width <= 0 || clipped.Height <= 0) {
			continue;
		}

		ColorStruct first{0, 0, 0};
		ColorStruct second{0, 0, 0};
		CellClass * const found = MapClass::Instance.GetCellAt(cell); // 0x5657A0 on 0x87F7E8
		int const index = unknown_1240 * clipped.Y + clipped.X;
		found->GetRadarColors(&first, &second); // 0x47C060
		// Three bytes a pixel. The original writes through a null buffer
		// (and, for a buffer one pixel wide, one pixel past its end); those
		// writes are left out here.
		int const total = unknown_1240 * unknown_1244;
		unsigned char * const pixels = unknown_123C; // +0x123C
		auto put = [pixels, total](int at, ColorStruct const & color) {
			if (pixels != nullptr && at >= 0 && at < total) {
				std::memcpy(pixels + at * 3, &color, 3);
			}
		};
		// The test is on the column as moved (0 for -1) and the width as
		// cut to the buffer.
		if (column == 0 && clipped.Width == 1) {
			put(index + 1, second); // quirk kept: one pixel right of the cell's place
		} else if (column != 0 && clipped.Width == 1) {
			put(index, first);
		} else {
			put(index, first);
			put(index + 1, second);
		}

		RectangleStruct whole{0, 0, unknown_1240, unknown_1244};
		RectangleStruct answer{};
		sub_6547C0(&answer, &whole, &clipped, false); // 0x6547C0
		// Inlined in the original: Drawing::Union's arithmetic, its extra
		// pixel to the right and below included.
		Drawing::Union(&drawn, drawn, answer);
	}
	unknown_cells_1224.Clear(); // slot 3 (+0x0C)
	unknown_rect_1248 = drawn; // +0x1248
}
