#include "scenario/scenarioclass.h"

#include "cell/cellclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "object/objectclass.h"

namespace {

// One cell tried: free of technos (or infantry for infantry), the object
// is unlimboed at the cell's centre on the ground there.
bool TryAt(ObjectClass * object, CellStruct const & at)
{
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): a ship on water only.
		if (Library::Delta4::Wrong_Ground(object, at)) {
			return false;
		}
	}
	Point2D const centre{0, 0};
	ObjectClass * const techno = MapClass::Instance.GetCellAt(at)->FindTechnoNearestTo(centre, false, nullptr); // 0x5657A0; 0x47C3D0
	if (techno != nullptr
		&& (techno->WhatAmI() != AbstractType::Infantry || object->WhatAmI() != AbstractType::Infantry)) { // slot 11
		return false;
	}
	int const x = at.X * 256 + 128;
	int const y = at.Y * 256 + 128;
	CoordStruct const ground{x, y, 0};
	int const z = MapClass::Instance.GetZPos(ground); // 0x578080
	CoordStruct const coords{x, y, z};
	return object->Unlimbo(coords, static_cast<DirType>(0)); // slot 54
}

} // namespace

// gamemd 0x688ED0 ScenarioClass::PlaceNear(ObjectClass *, CellStruct const &, int) (?)
bool ScenarioClass::PlaceNear(ObjectClass * object, CellStruct const & cell, int distance)
{
	if (MapClass::Instance.IsWithinUsableArea(cell, true) && TryAt(object, cell)) { // 0x578460
		return true;
	}
	Randomizer & random = Instance->Random; // +0x218
	for (; distance < 32; ++distance) {
		int direction = random.RandomRanged(0, 7);
		for (int pass = 0; pass < 2; ++pass) {
			for (int step = 0; step < 8; ++step) {
				// MapCoordBounds is read as a rectangle here: its third and
				// fourth words are the width and height (0x87F90C..0x87F918).
				LTRBStruct const & bounds = MapClass::Instance.MapCoordBounds;
				int const left = bounds.Left;
				int const top = bounds.Top;
				int const right = left + bounds.Right - 1;
				int const bottom = top + bounds.Bottom - 1;
				int x = cell.X;
				int y = cell.Y;
				switch (direction) {
				case 0: y -= distance; break;
				case 1: x += distance; y -= distance; break;
				case 2: x += distance; break;
				case 3: x += distance; y += distance; break;
				case 4: y += distance; break;
				case 5: x -= distance; y += distance; break;
				case 6: x -= distance; break;
				case 7: x -= distance; y -= distance; break;
				default: break;
				}
				if (x > right) {
					x = right;
				}
				if (x < left) {
					x = left;
				}
				if (y > bottom) {
					y = bottom;
				}
				if (y < top) {
					y = top;
				}
				CellStruct at{static_cast<short>(x), static_cast<short>(y)};
				if (pass > 0) {
					// The second round: each coordinate moved by 0 or 1, up
					// or down on a roll of 100, kept inside the bounds.
					int movedX = at.X;
					int const stepX = random.RandomRanged(0, 1);
					if (random.RandomRanged(0, 99) < 50) {
						movedX += stepX;
						if (movedX > right) {
							movedX = right;
						}
					} else {
						movedX -= stepX;
						if (movedX < left) {
							movedX = left;
						}
					}
					int movedY = at.Y;
					int const stepY = random.RandomRanged(0, 1);
					if (random.RandomRanged(0, 99) < 50) {
						movedY += stepY;
						if (movedY > bottom) {
							movedY = bottom;
						}
					} else {
						movedY -= stepY;
						if (movedY < top) {
							movedY = top;
						}
					}
					at = CellStruct{static_cast<short>(movedX), static_cast<short>(movedY)};
				}
				bool const same = at.X == cell.X && at.Y == cell.Y;
				if (MapClass::Instance.IsWithinUsableArea(at, true) && !same && TryAt(object, at)) {
					return true;
				}
				if (++direction > 7) {
					direction = 0;
				}
			}
		}
	}
	return false;
}
