// BuildingClass: a weapons factory clearing its bib (wave 17b, lower
// range).

#include "building/buildingclass.h"

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "map/mapclass.h"
#include "runtime/debuglog.h"
#include "types/technotypeclass.h"

// gamemd 0x449540 BuildingClass::ClearFactoryBib() (?)
bool BuildingClass::ClearFactoryBib()
{
	if (!Type->WeaponsFactory) { // +0x520; +0x16BD
		return false;
	}
	CellStruct const offset = Type->FoundationOutside[10]; // +0xED4, +0x28
	CellStruct here;
	GetMapCoords(&here); // slot 110
	// 16-bit sums.
	CellStruct const bib{static_cast<short>(here.X + offset.X - 1), static_cast<short>(here.Y + offset.Y)};
	CoordStruct const centre{bib.X * 256 + 128, bib.Y * 256 + 128, 0};
	CellClass * const cell = MapClass::Instance.GetCellAt(bib); // 0x5657A0
	Point2D const corner{0, 0};
	ObjectClass * found = cell->FindTechnoNearestTo(corner, false, this); // 0x47C3D0
	if (found == nullptr) {
		return false;
	}
	Debug::Log("Weapons factory clearing %s from bib\n",
		static_cast<TechnoClass *>(found)->GetTechnoType()->ID); // 0x4068E0; slot 33, +0x24
	CoordStruct const nowhere{InitialValues::g_89c848, InitialValues::g_89c84c, InitialValues::g_89c850}; // 0x89C848
	cell->ScatterContent(nowhere, true, true, false); // 0x481670
	for (int i = 0; i < 8; ++i) {
		CellClass * const next = cell->GetNeighbourCell(static_cast<FacingType>(i)); // 0x481810
		found = next->FindTechnoNearestTo(corner, false, this);
		if (found != nullptr) {
			Debug::Log("Weapons factory clearing %s from bib area\n",
				static_cast<TechnoClass *>(found)->GetTechnoType()->ID);
			next->ScatterContent(centre, true, true, false);
		}
	}
	return true;
}
