#include "pending/seams_upper.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x4A42F0 Set_Video_Mode(HWND, int, int, int)
bool Set_Video_Mode(void * window, int width, int height, int bits)
{
	return Pending::Call<bool>(0x4A42F0, window, width, height, bits);
}

// pending 0x533FD0 Allocate_Surfaces(RectangleStruct *, RectangleStruct *, RectangleStruct *, RectangleStruct *, bool)
void Allocate_Surfaces(RectangleStruct * hidden, RectangleStruct * composite, RectangleStruct * tile,
	RectangleStruct * sidebar, bool flag)
{
	Pending::Call<void>(0x533FD0, hidden, composite, tile, sidebar, flag);
}

// pending 0x7B8730 WWMouseClass::WWMouseClass(Surface *, HWND)
WWMouseClass * WWMouseClass_Create(Surface * surface, void * window)
{
	return Pending::Call<WWMouseClass *>(0x7B8730, surface, window);
}

// pending 0x4A8960 DisplayClass::Set_View_Dimensions(RectangleStruct *)
void DisplayClass_Set_View_Dimensions(DisplayClass * self, RectangleStruct * view)
{
	Pending::Call<void>(0x4A8960, self, view);
}

// pending 0x60C4A0 OwnerDraw::UpdateControlPosition(HWND, OwnerDrawLayoutSize *)
void OwnerDraw_UpdateControlPosition(void * window, OwnerDrawLayoutSize * baseSize)
{
	Pending::Call<void>(0x60C4A0, window, baseSize);
}

} // namespace Seam
