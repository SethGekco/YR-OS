// A rectangle of a surface kept in a buffer and put back (wave 18, lower
// range).

#include "drawing/drawing.h"

#include "graphics/surface.h"
#include "runtime/buffer.h"

// gamemd 0x4371D0 Drawing::SaveRect(Surface *, RectangleStruct const &, Buffer const &) (?)
bool Drawing::SaveRect(Surface * surface, RectangleStruct const & rect, Buffer const & buffer)
{
	if (rect.Width <= 0 || rect.Height <= 0) { // +0x08, +0x0C
		return false;
	}
	// The surface over the block, built in line on the stack (Buffer
	// 0x43AD00 with width x height x the pixel size, slot 28).
	BSurface held(rect.Width, rect.Height, surface->GetBytesPerPixel(), buffer.Block);
	RectangleStruct const whole{0, 0, rect.Width, rect.Height};
	return held.XSurface::CopyFromPart(&whole, surface, &rect, false, true); // 0x7BBB90; Buffer's destructor 0x43AE50
}

// gamemd 0x437290 Drawing::RestoreRect(Surface *, RectangleStruct const &, Buffer const &) (?)
bool Drawing::RestoreRect(Surface * surface, RectangleStruct const & rect, Buffer const & buffer)
{
	if (rect.Width <= 0 || rect.Height <= 0) {
		return false;
	}
	BSurface held(rect.Width, rect.Height, surface->GetBytesPerPixel(), buffer.Block);
	RectangleStruct const whole{0, 0, rect.Width, rect.Height};
	return surface->CopyFromPart(&rect, &held, &whole, false, true); // slot 2
}
