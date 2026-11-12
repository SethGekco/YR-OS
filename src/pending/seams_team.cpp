#include "pending/seams_team.h"

#include "house/houseclass.h"

namespace Seam {

// HouseClass::Power_Output() const (0x4F6A00, converted)
long HouseClass_Power_Output(HouseClass * self)
{
	return self->Power_Output();
}

// HouseClass::Power_Drain() const (0x4F6A10, converted)
long HouseClass_Power_Drain(HouseClass * self)
{
	return self->Power_Drain();
}

// HouseClass::CanFillTaskForce(TeamTypeClass *) (0x509610, converted)
bool HouseClass_sub_509610(HouseClass * self, TeamTypeClass * type)
{
	return self->CanFillTaskForce(type);
}

} // namespace Seam
