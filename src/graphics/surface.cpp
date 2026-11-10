#include "graphics/surface.h"

#include "game/initialvalues.h"

// The four words the initializer 0x40DA20 stores: {0, 0, 640, 400}.
RectangleStruct DSurface::ViewBounds = {InitialValues::DSurface_ViewBounds, InitialValues::g_886fa4,
	InitialValues::g_886fa8, InitialValues::g_886fac};
