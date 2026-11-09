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

DynamicVectorClass<BulletClass *> BulletClass::ScalableBullets;

// gamemd 0x468B90 BulletClass::InWhichLayer() const
Layer BulletClass::InWhichLayer() const
{
	return Type->Flat ? Layer::Surface : Layer::Air;
}

// gamemd 0x466660 BulletClass::GetFoundationData(bool) const
CellStruct * BulletClass::GetFoundationData(bool includeBib) const
{
	(void)includeBib;
	// A function-local static of the executable at 0x89DDF4, set to the
	// terminator on the first call.
	static CellStruct terminator[1] = {{0x7FFF, 0x7FFF}};
	return terminator;
}

// gamemd 0x46B280 BulletClass::InitScalable()
void BulletClass::InitScalable()
{
	ScalableBullets.AddItem(this); // inlined in the original
	int extra = ScalableBullets.Count - 5;
	if (extra < 0) {
		extra = 0;
	}
	Type->SetScaledSpawnDelay(Type->SpawnDelay + extra / 3);
}

// gamemd 0x4666C0 BulletClass::Mark(MarkType)
bool BulletClass::Mark(MarkType mark)
{
	return ObjectClass::Mark(mark);
}
