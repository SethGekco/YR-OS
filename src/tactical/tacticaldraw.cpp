// Render's helper passes that draw over the view (wave 18g).
#include "tactical/tacticalclass.h"

#include "building/buildingclass.h"
#include "cell/cellclass.h"
#include "drawing/clip.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "object/objectclass.h"

namespace {

// The dash pattern at 0x842930: five on, three off.
bool const RallyPattern[16] = {true, true, true, true, true, false, false, false,
	true, true, true, true, true, false, false, false};

// A colour packed for the display (RGB_To_Int in line, the components
// unsigned bytes, the shift counts masked as the x86 does).
unsigned Pack(unsigned red, unsigned green, unsigned blue)
{
	return (blue >> (Drawing::BlueShiftRight & 0x1F)) << (Drawing::BlueShiftLeft & 0x1F)
		| (green >> (Drawing::GreenShiftRight & 0x1F)) << (Drawing::GreenShiftLeft & 0x1F)
		| (red >> (Drawing::RedShiftRight & 0x1F)) << (Drawing::RedShiftLeft & 0x1F);
}

// x / 256 toward zero (cdq; and edx, 0xFF; add; sar 8).
int Div256(int x)
{
	return x / 256;
}

} // namespace

// gamemd 0x6DA9D0 TacticalClass::DrawRallyPoints(bool) (?)
void TacticalClass::DrawRallyPoints(bool alphaZero)
{
	int const phase = static_cast<int>(0x7FFFFFFFu - static_cast<unsigned>(Unsorted::CurrentFrame)) % 15; // 0xA8ED84
	// The black at 0xA83CD9 (the generated constants).
	unsigned const shadow = Pack(InitialValues::g_a83cd9, InitialValues::g_a83cda, InitialValues::g_a83cdb);
	for (int i = ObjectClass::CurrentObjects.Count - 1; i >= 0; --i) { // 0xA8ECC8
		ObjectClass * const object = ObjectClass::CurrentObjects.Items[i]; // 0xA8ECBC
		if (object->WhatAmI() != AbstractType::Building || !object->IsAlive || !object->IsSelected) { // slot 11; +0x90, +0x83
			continue;
		}
		BuildingClass * const building = static_cast<BuildingClass *>(object);
		// LIBRARY Delta4 (Phobos 0.4): none for a factory packing up.
		if (building->Owner != HouseClass::CurrentPlayer || !building->IsUnitFactory() // +0x21C; 0xA83D4C; slot 161
			|| building->ArchiveTarget == nullptr // +0x218
			|| (Library::Points && Library::Delta4::Hide_Rally_Line(building))) {
			continue;
		}
		CoordStruct from;
		building->GetCoords(&from); // slot 18
		Point2D screen;
		CoordsToScreen(&screen, &from); // 0x6D1F10
		Point2D start{screen.X - TacticalPos.X + DSurface::ViewBounds.X, screen.Y - TacticalPos.Y + DSurface::ViewBounds.Y};

		CoordStruct to;
		building->ArchiveTarget->GetCoords(&to); // slot 18
		to.Z = MapClass::Instance.GetZPos(to); // 0x578080 on 0x87F7E8
		if ((MapClass::Instance.GetTargetCell(Point2D{to.X, to.Y})->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) { // 0x565730; +0x140
			to.Z += InitialValues::g_b0ceb4; // the bridge height (0xB0CEB4)
		}
		Point2D projected;
		ProjectLeptons(&projected, to.X, to.Y); // 0x6D1EB0
		int const x = Div256(projected.X);
		Point2D end{x, Div256(projected.Y) - AdjustForZ(to.Z)}; // 0x6D20E0
		end -= TacticalPos; // 0x6DC4C0
		end.X += DSurface::ViewBounds.X;
		end.Y += DSurface::ViewBounds.Y + 2;
		start.Y += 2;
		if (Line_In_Bounds(&start, &end, &DSurface::ViewBounds)) { // 0x7BC2B0
			DSurface::Temp->DrawDashedLine_(&start, &end, static_cast<int>(shadow), RallyPattern, phase, alphaZero); // 0x887314; slot 19
		}
		ColorStruct const & own = building->Owner->Color; // +0x56F9
		unsigned const color = Pack(own.R, own.G, own.B);
		--start.Y;
		--end.Y;
		if (Line_In_Bounds(&start, &end, &DSurface::ViewBounds)) {
			DSurface::Temp->DrawDashedLine_(&start, &end, static_cast<int>(color), RallyPattern, phase, alphaZero);
		}
		--start.Y;
		--end.Y;
		if (Line_In_Bounds(&start, &end, &DSurface::ViewBounds)) {
			DSurface::Temp->DrawDashedLine_(&start, &end, static_cast<int>(color), RallyPattern, phase, alphaZero);
		}
	}
}
