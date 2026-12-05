// The device context state shim (platform/gdistate.h).

#include "platform/gdistate.h"

namespace Platform {

int (*SaveDCHandler)(void * dc) = nullptr;
int (*RestoreDCHandler)(void * dc, int level) = nullptr;
int (*GraphicsModeHandler)(void * dc, int mode) = nullptr;
int (*WorldTransformHandler)(void * dc, void const * xform, unsigned mode) = nullptr;
int (*ViewportOrgHandler)(void * dc, int x, int y, Point2D * old) = nullptr;
int (*WindowOrgHandler)(void * dc, int x, int y, Point2D * old) = nullptr;
int (*DPToLPHandler)(void * dc, Point2D * points, int count) = nullptr;

int Save_DC(void * dc)
{
	return SaveDCHandler != nullptr ? SaveDCHandler(dc) : 0;
}

int Restore_DC(void * dc, int level)
{
	return RestoreDCHandler != nullptr ? RestoreDCHandler(dc, level) : 0;
}

int Set_Graphics_Mode(void * dc, int mode)
{
	return GraphicsModeHandler != nullptr ? GraphicsModeHandler(dc, mode) : 0;
}

int Modify_World_Transform(void * dc, void const * xform, unsigned mode)
{
	return WorldTransformHandler != nullptr ? WorldTransformHandler(dc, xform, mode) : 0;
}

int Set_Viewport_Org(void * dc, int x, int y, Point2D * old)
{
	return ViewportOrgHandler != nullptr ? ViewportOrgHandler(dc, x, y, old) : 0;
}

int Set_Window_Org(void * dc, int x, int y, Point2D * old)
{
	return WindowOrgHandler != nullptr ? WindowOrgHandler(dc, x, y, old) : 0;
}

int DP_To_LP(void * dc, Point2D * points, int count)
{
	return DPToLPHandler != nullptr ? DPToLPHandler(dc, points, count) : 0;
}

} // namespace Platform
