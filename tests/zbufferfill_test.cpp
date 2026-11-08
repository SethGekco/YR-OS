// VERIFIES 0x7BCF50 (ZBuffer::Fill) and VERIFIES 0x7BCF90 (ZBuffer::FillRect):
// both go through the surface's FillRect slot with the depth word as the
// color. Expected values read off the pseudocode.
#include "graphics/zbuffer.h"

#include "graphics/surface.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

class RecordingSurface : public Surface
{
public:
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		++Fills;
		LastRect = rect;
		LastColor = color;
		return true;
	}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }

	int Fills = 0;
	RectangleStruct LastRect{};
	unsigned LastColor = 0;
};

} // namespace

int main()
{
	RecordingSurface surface;
	ZBuffer buffer{};
	buffer.Surface = &surface;
	buffer.Width = 640;
	buffer.Height = 400;

	buffer.Fill(0xFFFF);
	Check("Fill covers the whole surface", surface.Fills == 1 && surface.LastRect.X == 0 && surface.LastRect.Y == 0
		&& surface.LastRect.Width == 640 && surface.LastRect.Height == 400 && surface.LastColor == 0xFFFF);
	buffer.FillRect(7, RectangleStruct{1, 2, 3, 4});
	Check("FillRect passes the rectangle on", surface.Fills == 2 && surface.LastRect.X == 1 && surface.LastRect.Y == 2
		&& surface.LastRect.Width == 3 && surface.LastRect.Height == 4 && surface.LastColor == 7);
	Check("Surface's own FillRect fills nothing", !surface.Surface::FillRect(RectangleStruct{0, 0, 1, 1}, 1));

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
