#include "pending/seams_middle.h"

#include "cell/cellclass.h"
#include "facing/facingclass.h"
#include "runtime/pending.h"

namespace Seam {

// pending 0x6CB920 SuperClass::ClickFire(bool, const CellStruct&)
bool SuperClass_ClickFire(SuperClass * self, bool isPlayer, CellStruct const & cell)
{
	return Pending::Call<bool>(0x6CB920, self, isPlayer, &cell);
}

// pending 0x481A00 CellClass::CollectCrate(FootClass *)
bool CellClass_CollectCrate(CellClass * self, FootClass * foot)
{
	return Pending::Call<bool>(0x481A00, self, foot);
}

// Converted in wave 13a (CellClass::GetContentTopHeight 0x485080,
// FacingClass::Remaining 0x4C9530, CellClass::IsSpotFree 0x481130): the
// forwarders call the members until their callers (the flight range's
// JumpjetLocomotionClass) call them directly.
int CellClass_GetContentTopHeight(CellClass const * self)
{
	return self->GetContentTopHeight();
}

DirStruct * FacingClass_Remaining(FacingClass const * self, DirStruct * result)
{
	return self->Remaining(result);
}

bool CellClass_IsSpotFree(CellClass const * self, int spot, bool alt)
{
	return self->IsSpotFree(spot, alt);
}

} // namespace Seam
