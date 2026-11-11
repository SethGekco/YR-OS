#include "pending/seams_lower.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x5F4160 ObjectClass::DropAsBomb()
void ObjectClass_DropAsBomb(ObjectClass * self)
{
	Pending::Call<void>(0x5F4160, self);
}

} // namespace Seam
