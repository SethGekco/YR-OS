// TacticalClass: the cells' occupation drawn for debugging (wave 26,
// w26c08). Nothing in the executable calls it; the ledger's 0x6DB6D0 is a
// point inside its body (in the middle of the `mov [esp+0xe0], edx` at
// 0x6DB6CD), not a function.
#include "tactical/tacticalclass.h"

#include "cell/cellclass.h"
#include "core/basicstructures.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "object/pointerexpirednotification.h"

// gamemd 0x6DB210 TacticalClass::DrawOccupierLinks() (?)
void TacticalClass::DrawOccupierLinks()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	CellClass * cell = map.CellIteratorNext(); // 0x578290
	// RGB_To_Int (0x4355D0) in line, three times.
	unsigned const yellow = Drawing::RGB_To_Int(0xFF, 0xFF, 0);  // 0x8A0DD0 .. 0x8A0DE4
	unsigned const magenta = Drawing::RGB_To_Int(0xFF, 0, 0xFF);
	unsigned const cyan = Drawing::RGB_To_Int(0, 0xFF, 0xFF);
	while (cell != nullptr) {
		if (ObjectClass * const first = cell->FirstObject) { // +0xE4
			CoordStruct centre;
			cell->GetCellCoords(&centre); // 0x480A30
			Point2D screen;
			CoordsToScreen(&screen, &centre); // 0x6D1F10
			Point2D const at{screen.X - TacticalPos.X, screen.Y - TacticalPos.Y}; // +0xB0, +0xB4
			CoordStruct where;
			first->GetCoords(&where); // slot 18
			Point2D objectScreen;
			CoordsToScreen(&objectScreen, &where);
			Point2D const object{objectScreen.X - TacticalPos.X, objectScreen.Y - TacticalPos.Y};
			RectangleStruct const square{at.X - 1, at.Y - 1, 3, 3};
			DSurface::Temp->FillRectEx(DSurface::ViewBounds, square, yellow); // 0x887314 slot 4; 0x886FA0
			DSurface::Temp->DrawLineEx(&DSurface::ViewBounds, &at, &object, yellow); // slot 11
		}
		if (ObjectClass * const alt = cell->AltObject) { // +0xE8
			CoordStruct centre;
			cell->GetCellCoords(&centre);
			Point2D screen;
			CoordsToScreen(&screen, &centre);
			// The bridge's point: 60 pixels up.
			Point2D const at{screen.X - TacticalPos.X, screen.Y - TacticalPos.Y - 60};
			CoordStruct where;
			alt->GetCoords(&where);
			Point2D object;
			CoordsToScreen(&object, &where);
			object -= TacticalPos; // 0x6DC4C0
			RectangleStruct const square{at.X - 1, at.Y - 1, 3, 3};
			DSurface::Temp->FillRectEx(DSurface::ViewBounds, square, cyan);
			DSurface::Temp->DrawLineEx(&DSurface::ViewBounds, &at, &object, cyan);
		}
		cell = map.CellIteratorNext();
	}
	// Every object's link to the next one on its cell, the list's count
	// read once and its items each round, from the last.
	DynamicVectorClass<AbstractClass *> const & objects = PointerExpiredNotification::NotifyInvalid_A8E360.Array; // 0xA8E360
	for (int i = objects.Count - 1; i >= 0; --i) { // 0xA8E370
		ObjectClass * const object = static_cast<ObjectClass *>(objects.Items[i]); // 0xA8E364
		if (object->NextObject == nullptr) { // +0x30
			continue;
		}
		CoordStruct where;
		object->GetCoords(&where);
		Point2D at;
		CoordsToScreen(&at, &where);
		at -= TacticalPos;
		CoordStruct nextWhere;
		object->NextObject->GetCoords(&nextWhere);
		Point2D next;
		CoordsToClient(&nextWhere, &next); // 0x6D2140, its answer dropped
		DSurface::Temp->DrawLineEx(&DSurface::ViewBounds, &at, &next, magenta);
	}
}

// gamemd 0x6DB620 TacticalClass::DrawOccupationFlags() (?)
// gamemd 0x6DB6D0 TacticalClass::DrawOccupationFlags() (?) (no function starts there: part of 0x6DB620)
void TacticalClass::DrawOccupationFlags()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	CellClass * cell = map.CellIteratorNext(); // 0x578290
	// Yellow: RGB_To_Int (0x4355D0) of 255, 255, 0 in line.
	unsigned const yellow = Drawing::RGB_To_Int(0xFF, 0xFF, 0); // 0x8A0DD0 .. 0x8A0DE4
	while (cell != nullptr) {
		RectangleStruct tile;
		cell->GetTileRect(&tile); // 0x47FF80
		RectangleStruct seen;
		Drawing::Intersect(&seen, tile, DSurface::ViewBounds, nullptr, nullptr); // 0x421B60; 0x886FA0
		if (seen.Width > 0 && seen.Height > 0) {
			CoordStruct centre;
			cell->GetCellCoords(&centre); // 0x480A30
			Point2D screen;
			CoordsToScreen(&screen, &centre); // 0x6D1F10
			// The point: 2 up and left of the centre on the view (only Y
			// moved by the view's corner).
			RectangleStruct const mark{screen.X - TacticalPos.X - 2,
				DSurface::ViewBounds.Y + (screen.Y - TacticalPos.Y) - 2, 4, 4}; // +0xB0, +0xB4; 0x886FA4
			Point2D const at{mark.X, mark.Y};
			// A square at the point moved by `offset` (Point2D::operator+
			// 0x437F10, RectangleStruct's constructor 0x45A130), filled
			// (slot 5) on Temp.
			auto const square = [&](Point2D const & offset) {
				RectangleStruct const place(at + offset, mark.Width, mark.Height);
				DSurface::Temp->FillRect(place, yellow); // 0x887314
			};
			if ((cell->OccupationFlags & 0x4) != 0) {
				square(Point2D{10, 0});
			}
			if ((cell->OccupationFlags & 0x10) != 0) {
				square(Point2D{0, 6});
			}
			if ((cell->OccupationFlags & 0x8) != 0) {
				square(Point2D{-10, 0});
			}
			if ((cell->OccupationFlags & 0xE0) != 0) {
				DSurface::Temp->FillRect(mark, yellow);
			}
			// The bridge's, 60 higher.
			if ((cell->AltOccupationFlags & 0x4) != 0) {
				square(Point2D{10, -60});
			}
			if ((cell->AltOccupationFlags & 0x10) != 0) {
				square(Point2D{0, -66}); // quirk kept: 6 up where the ground's is 6 down
			}
			if ((cell->AltOccupationFlags & 0x8) != 0) {
				// The point worked out in line here (no operator+).
				RectangleStruct const place(Point2D{at.X - 10, at.Y - 60}, mark.Width, mark.Height);
				DSurface::Temp->FillRect(place, yellow);
			}
			if ((cell->AltOccupationFlags & 0xE0) != 0) {
				RectangleStruct const place{mark.X, mark.Y - 60, mark.Width, mark.Height};
				DSurface::Temp->FillRect(place, yellow);
			}
		}
		cell = map.CellIteratorNext();
	}
}
