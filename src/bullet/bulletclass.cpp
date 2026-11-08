#include "bullet/bulletclass.h"

#include "game/globals.h"
#include "map/mapclass.h"

// gamemd 0x468430 BulletClass::LoseTarget()
void BulletClass::LoseTarget()
{
	// GetCoords (slot 18) and IsInAir (slot 21) through the target's vtable.
	CoordStruct coords;
	Target->GetCoords(&coords);
	if (Unsorted::ScenarioInit == 0 && !Target->IsInAir()) {
		// Leptons to cells: a signed division by 256 (the shift with the
		// sign fix-up), kept as 16-bit cell coordinates. The zero cell is
		// the CellStruct at 0x89DDF0, storage nothing initializes.
		CellStruct const cell{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
		if (cell.X != 0 || cell.Y != 0) {
			Target = MapClass::Instance.GetCellAt(cell);
			return;
		}
	}
	Target = nullptr;
}
