#include "pending/seams_lower.h"

// (0x7B84D0 WWMouseClass::UpdateActive had a forwarder here; converted in
// wave 20a.)

#include "runtime/pending.h"

namespace Seam {

// pending 0x500300 HouseClass::Nearest_Enemy_Unit(CoordStruct const &) (?)
UnitClass * HouseClass_Nearest_Enemy_Unit(HouseClass * self, CoordStruct const & coords)
{
	return Pending::Call<UnitClass *>(0x500300, self, &coords);
}

} // namespace Seam
