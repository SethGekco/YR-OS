#include "pending/seams_lower.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x7B84D0 WWMouseClass::UpdateActive() (?)
void WWMouseClass_UpdateActive()
{
	Pending::Call<void>(0x7B84D0);
}

} // namespace Seam
