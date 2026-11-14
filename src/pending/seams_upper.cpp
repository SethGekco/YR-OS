#include "pending/seams_upper.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x60C4A0 OwnerDraw::UpdateControlPosition(HWND, OwnerDrawLayoutSize *)
void OwnerDraw_UpdateControlPosition(void * window, OwnerDrawLayoutSize * baseSize)
{
	Pending::Call<void>(0x60C4A0, window, baseSize);
}

} // namespace Seam
