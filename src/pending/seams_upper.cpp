#include "pending/seams_upper.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x5BDF70 MouseClass::Load(IStream *)
long MouseClass_Load(DisplayClass * self, IStream * stream)
{
	return Pending::Call<long>(0x5BDF70, self, stream);
}

} // namespace Seam
