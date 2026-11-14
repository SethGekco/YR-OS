#include "pending/seams_foundation.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x4BA770 DSurface::Create_Primary(DSurface * *)
Surface * DSurface_Create_Primary(Surface ** backBuffer)
{
	return Pending::Call<Surface *>(0x4BA770, backBuffer);
}

// pending 0x608070 OwnerDraw::FadeDialog(HWND) (?)
bool OwnerDraw_FadeDialog(void * window)
{
	return Pending::Call<bool>(0x608070, window);
}

} // namespace Seam
