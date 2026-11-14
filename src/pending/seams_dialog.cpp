#include "pending/seams_dialog.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x4F4780 GScreenClass::UpdatePrimarySurface(bool, Surface *, RectangleStruct *)
void GScreenClass_UpdatePrimarySurface(bool mouseCaptured, Surface * surface, RectangleStruct * rect)
{
	Pending::Call<void>(0x4F4780, mouseCaptured, surface, rect);
}

} // namespace Seam
