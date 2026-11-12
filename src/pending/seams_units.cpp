#include "pending/seams_units.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x6FDD50 TechnoClass::Fire(AbstractClass *, int)
BulletClass * TechnoClass_Fire(TechnoClass * self, AbstractClass * target, int weaponIndex)
{
	return Pending::Call<BulletClass *>(0x6FDD50, self, target, weaponIndex);
}

} // namespace Seam
