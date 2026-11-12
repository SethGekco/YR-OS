#include "pending/seams_middle.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x6CB920 SuperClass::ClickFire(bool, const CellStruct&)
bool SuperClass_ClickFire(SuperClass * self, bool isPlayer, CellStruct const & cell)
{
	return Pending::Call<bool>(0x6CB920, self, isPlayer, &cell);
}

// pending 0x4AA050 DisplayClass::MapCellVisibility(CellStruct *, HouseClass *)
bool DisplayClass_MapCellVisibility(DisplayClass * self, CellStruct const * cell, HouseClass * house)
{
	return Pending::Call<bool>(0x4AA050, self, cell, house);
}

// pending 0x4CB150 Math::sin(float) (?)
float Math_SinF(float radians)
{
	return Pending::Call<float>(0x4CB150, radians);
}

// pending 0x4CB1A0 Math::cos(float) (?)
float Math_CosF(float radians)
{
	return Pending::Call<float>(0x4CB1A0, radians);
}

// pending 0x481A00 CellClass::CollectCrate(FootClass *)
bool CellClass_CollectCrate(CellClass * self, FootClass * foot)
{
	return Pending::Call<bool>(0x481A00, self, foot);
}

// pending 0x485080 CellClass::GetContentTopHeight() const (?)
int CellClass_GetContentTopHeight(CellClass const * self)
{
	return Pending::Call<int>(0x485080, self);
}

// pending 0x4C9530 FacingClass::Remaining() const (?)
DirStruct * FacingClass_Remaining(FacingClass const * self, DirStruct * result)
{
	return Pending::Call<DirStruct *>(0x4C9530, self, result);
}

// pending 0x481130 CellClass::IsSpotFree(int, bool) const (?)
bool CellClass_IsSpotFree(CellClass const * self, int spot, bool alt)
{
	return Pending::Call<bool>(0x481130, self, spot, alt);
}

} // namespace Seam
