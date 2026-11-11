#include "pending/seams_middle.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x4C9EA0 FactoryClass::Unsuspend(bool)
bool FactoryClass_Unsuspend(FactoryClass * self, bool manual)
{
	return Pending::Call<bool>(0x4C9EA0, self, manual);
}

// pending 0x4CA5A0 FactoryClass::StartProduction()
void FactoryClass_StartProduction(FactoryClass * self)
{
	Pending::Call<void>(0x4CA5A0, self);
}

// pending 0x6A6300 SidebarClass::AddCameo(AbstractType, int)
bool SidebarClass_AddCameo(SidebarClass * self, AbstractType kind, int index)
{
	return Pending::Call<bool>(0x6A6300, self, kind, index);
}

} // namespace Seam
