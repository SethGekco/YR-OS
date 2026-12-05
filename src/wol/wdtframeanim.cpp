// The tour screens' frame animation (wol/wdtframeanim.h), wave 24w.

#include "wol/wdtframeanim.h"

#include "graphics/surface.h"
#include "runtime/systemtimer.h"
#include "ui/ownerdraw.h"

bool MSFrameAnim::DrawOnUpdate = true; // 0x8487BC
bool MSFrameAnim::DrawOnDraw = true;   // 0x8487BD

// gamemd 0x767E90 MSFrameAnim::MSFrameAnim() (?)
MSFrameAnim::MSFrameAnim()
{
	X = 0;           // +0x04
	Y = 0;           // +0x08
	Visible = false; // +0x0C
	Timer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40, asked with +0x14
	Timer.TimeLeft = 0; // +0x18
}

// gamemd 0x767EC0 MSFrameAnim::~MSFrameAnim()
// gamemd 0x769BD0 MSFrameAnim::~MSFrameAnim() (deleting)
MSFrameAnim::~MSFrameAnim()
{
	// The vtable store (0x7F7104), then MSAnim's destructor (0x5CB6C0).
}

// gamemd 0x767ED0 MSFrameAnim::Update(Surface *, RectangleStruct *)
bool MSFrameAnim::Update(Surface * surface, RectangleStruct * dirty)
{
	if (DrawOnUpdate) { // 0x8487BC
		OwnerDraw::DrawFrame(surface, dirty, true); // 0x72E450
	}
	return false;
}

// gamemd 0x767EF0 MSFrameAnim::Draw(Surface *, RectangleStruct const *)
void MSFrameAnim::Draw(Surface * surface, RectangleStruct const * clip)
{
	if (!DrawOnDraw) { // 0x8487BD
		return;
	}
	int const width = surface->GetWidth();   // slot 31
	int const height = surface->GetHeight(); // slot 32
	RectangleStruct bounds;
	if (clip != nullptr) {
		bounds = *clip;
	} else {
		bounds = RectangleStruct{0, 0, width, height};
	}
	OwnerDraw::DrawFrame(surface, &bounds, true); // 0x72E450
}

// gamemd 0x767F80 MSFrameAnim::GetRect(RectangleStruct *)
RectangleStruct * MSFrameAnim::GetRect(RectangleStruct * result)
{
	*result = RectangleStruct{0, 0, 0x280, 0x1E0};
	return result;
}
