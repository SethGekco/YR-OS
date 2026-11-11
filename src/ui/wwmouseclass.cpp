#include "ui/wwmouseclass.h"

#include "graphics/surface.h"
#include "platform/mouse.h"
#include "runtime/pending.h"

// gamemd 0x7BA320 WWMouseClass::IsRefCountNegative()
bool WWMouseClass::IsRefCountNegative() const
{
	return RefCount < 0;
}

// gamemd 0x7BA330 WWMouseClass::IsCaptured()
bool WWMouseClass::IsCaptured() const
{
	return Captured;
}

// gamemd 0x7B89F0 WWMouseClass::GetRefCount()
int WWMouseClass::GetRefCount() const
{
	return RefCount;
}

// gamemd 0x7BA340 WWMouseClass::GetX()
int WWMouseClass::GetX() const
{
	return XY1.X;
}

// gamemd 0x7BA350 WWMouseClass::GetY()
int WWMouseClass::GetY() const
{
	return XY1.Y;
}

// gamemd 0x7BA360 WWMouseClass::GetCoords(Point2D*)
void WWMouseClass::GetCoords(Point2D * buffer) const
{
	buffer->X = XY1.X;
	buffer->Y = XY1.Y;
}

// gamemd 0x7BA380 WWMouseClass::SetCoords(Point2D)
void WWMouseClass::SetCoords(Point2D coords)
{
	XY1.X = coords.X;
	XY1.Y = coords.Y;
}

WWMouseClass * WWMouseClass::Instance = nullptr; // 0x887640

bool WWMouseClass::unknown_B78160 = false; // 0xB78160

// Not a game function: the block 0x7B9930 and 0x7B9C30 carry inlined.
void WWMouseClass::EraseCursor()
{
	Platform::Mouse_Lock(); // WaitForSingleObject(0xB78168, 10000); a timeout only prints a warning
	if (SavedRect.Width > 0 && SavedRect.Height > 0 && DrawSurface != nullptr && SavedBackground != nullptr) { // +0x50, +0x54, +0x24, +0x44
		RectangleStruct const to{SavedRect.X + ConfiningRect.X, SavedRect.Y + ConfiningRect.Y, SavedRect.Width, SavedRect.Height};
		RectangleStruct const from{0, 0, SavedRect.Width, SavedRect.Height};
		DrawSurface->CopyFromPart(&to, SavedBackground, &from, false, true); // slot 2
	}
	Platform::Mouse_Unlock(); // ReleaseMutex
}

// gamemd 0x7B9930 WWMouseClass::HideCursor()
void WWMouseClass::HideCursor()
{
	Platform::Mouse_Lock();
	if (RefCount == 0) { // +0x0C
		if (!IsCaptured()) { // slot 7
			// The system's cursor: hidden until its display count is
			// below zero.
			int count = Platform::Mouse_ShowCursor(false);
			while (count >= 0) {
				count = Platform::Mouse_ShowCursor(false);
			}
		} else {
			EraseCursor();
		}
	}
	--RefCount;
	Platform::Mouse_Unlock();
}

// pending 0x7B9750 WWMouseClass::ShowCursor()
void WWMouseClass::ShowCursor()
{
	Pending::Call<void>(0x7B9750, this);
}

// gamemd 0x7B9C30 WWMouseClass::ReleaseMouse()
void WWMouseClass::ReleaseMouse()
{
	// (The original tests `this` for null first.)
	if (!IsCaptured()) { // slot 7
		return;
	}
	Platform::Mouse_Lock();
	Captured = false; // +0x10
	if (!IsRefCountNegative()) { // slot 2
		EraseCursor();
		int count = Platform::Mouse_ShowCursor(true);
		while (count < 0) {
			count = Platform::Mouse_ShowCursor(true);
		}
	}
	Platform::Mouse_Unlock();
}

// gamemd 0x7B9D70 WWMouseClass::func_20(RectangleStruct)
void WWMouseClass::func_20(RectangleStruct unused)
{
	(void)unused;
	HideCursor(); // slot 3
}

// gamemd 0x7B9D80 WWMouseClass::CallFunc10()
void WWMouseClass::CallFunc10()
{
	ShowCursor(); // slot 4
}

// gamemd 0x7B92D0 WWMouseClass::func_40(DSurface*, bool)
void WWMouseClass::func_40(Surface * surface, bool alternate)
{
	if (IsRefCountNegative()) { // slot 2
		return;
	}
	if (!IsCaptured() || surface == nullptr || surface == DrawSurface || Buffer58 == nullptr || Buffer6C == nullptr) { // slot 7; +0x24, +0x58, +0x6C
		return;
	}
	RectangleStruct rect;
	Surface * source;
	if (!alternate) {
		rect = Rect2; // +0x5C
		source = Buffer58;
	} else {
		rect = Rect3; // +0x70
		source = Buffer6C;
	}
	// (Both buffers were tested above, so the original's second test of
	// the source never fails.)
	if (source != nullptr) {
		Platform::Mouse_Lock();
		RectangleStruct const from{0, 0, rect.Width, rect.Height};
		surface->CopyFromPart(&rect, source, &from, false, true); // slot 2
		Platform::Mouse_Unlock();
	}
}

// gamemd 0x7B9D90 WWMouseClass::func_44(int*, int*)
void WWMouseClass::func_44(int * x, int * y)
{
	*x -= ConfiningRect.X; // +0x2C
	*y -= ConfiningRect.Y; // +0x30
	if (*x < 0) {
		*x = 0;
	}
	if (*y < 0 && !unknown_B78160) {
		*y = 0;
	}
	if (ConfiningRect.Width <= *x) { // +0x34
		*x = ConfiningRect.Width - 1;
	}
	if (ConfiningRect.Height <= *y) { // +0x38
		*y = ConfiningRect.Height - 1;
	}
}
