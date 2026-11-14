#include "pending/seams_flight.h"

#include "foot/footclass.h"
#include "techno/technoclass.h"

namespace Seam {

bool FootClass_IsLandZoneClear(FootClass * self, AbstractClass * destination)
{
	return self->IsLandZoneClear(destination); // slot 340
}

bool TechnoClass_Look_For_Target(TechnoClass * self)
{
	return self->Look_For_Target(); // 0x709480
}

} // namespace Seam
