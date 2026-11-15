// The interface pass's forwarding seams (pending/seams_interface.h).

#include "pending/seams_interface.h"

#include "runtime/pending.h"

// pending 0x47EC90 CellClass::DrawPlacement(Point2D const *, RectangleStruct const *, bool) (?)
bool Seam::CellClass_DrawPlacement(CellClass * self, Point2D const * where, RectangleStruct const * bounds, bool alpha)
{
	return Pending::Call<bool>(0x47EC90, self, where, bounds, alpha);
}

// pending 0x5FBF70 GameOptionsClass::GetScrollMethod() (?)
int Seam::GameOptionsClass_GetScrollMethod(GameOptionsClass * self)
{
	return Pending::Call<int>(0x5FBF70, self);
}

// pending 0x732950 Game::TypeSelect() (?)
void Seam::Game_TypeSelect()
{
	Pending::Call<void>(0x732950);
}

// pending 0x4C9C50 FactoryClass::IsOnHold() (?)
bool Seam::FactoryClass_IsOnHold(FactoryClass * self)
{
	return Pending::Call<bool>(0x4C9C50, self);
}

// pending 0x734250 BuildingClass::SetSidebarTabObject() (?)
void Seam::BuildingClass_SetSidebarTabObject(BuildingClass * self)
{
	Pending::Call<void>(0x734250, self);
}

// pending 0x431700 BeaconManagerClass::DrawRadar(Surface *, RectangleStruct)
void Seam::BeaconManagerClass_DrawRadar(BeaconManagerClass * self, Surface * surface, RectangleStruct bounds)
{
	Pending::Call<void>(0x431700, self, surface, bounds);
}

// pending 0x431800 BeaconManagerClass::IsRadarBeaconShown() (?)
bool Seam::BeaconManagerClass_IsRadarBeaconShown(BeaconManagerClass * self)
{
	return Pending::Call<bool>(0x431800, self);
}
