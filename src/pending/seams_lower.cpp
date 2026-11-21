#include "pending/seams_lower.h"

#include "runtime/pending.h"

// (0x7B84D0 WWMouseClass::UpdateActive had a forwarder here; converted in
// wave 20a.)

// (0x500300 HouseClass::Nearest_Enemy_Unit had a forwarder here; converted
// in wave 21a.)

// pending 0x623CD0 FUN_00623cd0()
bool Seam::UI_InsertCDDialog(WideChar const * text)
{
	return Pending::Call<bool>(0x623CD0, text);
}

// pending 0x6B0DB0 FUN_006b0db0()
void Seam::SlaveManagerClass_Relocate(SlaveManagerClass * self)
{
	Pending::Call<void>(0x6B0DB0, self);
}
