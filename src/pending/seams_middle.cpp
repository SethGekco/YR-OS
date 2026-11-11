#include "pending/seams_middle.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x6A6300 SidebarClass::AddCameo(AbstractType, int)
bool SidebarClass_AddCameo(SidebarClass * self, AbstractType kind, int index)
{
	return Pending::Call<bool>(0x6A6300, self, kind, index);
}

} // namespace Seam
