#include "platform/systemcall.h"
#include "ui/wwmouseclass.h"

#include "game/gameoptionsclass.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "graphics/shpstruct.h"
#include "library/delta6.h"
#include "library/library.h"
#include "drawing/shapedraw.h"
#include "platform/crashprobe.h"
#include "platform/mouse.h"
#include "runtime/debuglog.h"
#include "platform/sleep.h"
#include "platform/thread.h"
#include "platform/window.h"
#include "platform/wintimer.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "platform/windowops.h"
#include "ui/mousethreadclass.h"
#include "ui/sessionipb.h"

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

int MouseHolds = 0; // 0xAC48EC

// gamemd 0x6225E0 Mouse_Take_Hold() (?)
int Mouse_Take_Hold()
{
	if (WWMouseClass::Instance != nullptr && WWMouseClass::Instance->IsCaptured()) { // 0x887640; slot 7
		WWMouseClass::Instance->ReleaseMouse(); // slot 5, the mouse read again
	}
	return ++MouseHolds; // the count left in EAX
}

// gamemd 0x622610 Mouse_Release_Hold() (?)
int Mouse_Release_Hold()
{
	if (MouseHolds > 0) {
		--MouseHolds;
	}
	if (MouseHolds == 0 && WWMouseClass::Instance != nullptr && !WWMouseClass::Instance->IsCaptured()) { // slot 7
		WWMouseClass::Instance->CaptureMouse(); // slot 6
	}
	return MouseHolds;
}

bool WWMouseClass::unknown_B78160 = false; // 0xB78160

// gamemd 0x7B9690 WWMouseClass::EraseCursor() (?)
// The block 0x7B9930 and 0x7B9C30 also carry in line (RestoreUnderCursor's
// body under the mutex); 0x7B9690 is the same body as a function of its
// own, which no call in the executable reaches.
void WWMouseClass::EraseCursor()
{
	Platform::Mouse_Lock(WWMouseClass::MutexHandle); // WaitForSingleObject(0xB78168, 10000); a timeout only prints a warning
	RestoreUnderCursor(); // 0x7B9040, inlined there
	Platform::Mouse_Unlock(WWMouseClass::MutexHandle); // ReleaseMutex
}

// gamemd 0x7B9040 WWMouseClass::RestoreUnderCursor() (?)
void WWMouseClass::RestoreUnderCursor()
{
	if (SavedRect.Width > 0 && SavedRect.Height > 0 && DrawSurface != nullptr && SavedBackground != nullptr) { // +0x50, +0x54, +0x24, +0x44
		RectangleStruct const to{SavedRect.X + ConfiningRect.X, SavedRect.Y + ConfiningRect.Y, SavedRect.Width, SavedRect.Height};
		RectangleStruct const from{0, 0, SavedRect.Width, SavedRect.Height};
		DrawSurface->CopyFromPart(&to, SavedBackground, &from, false, true); // slot 2
	}
}

// gamemd 0x7B9930 WWMouseClass::HideCursor()
void WWMouseClass::HideCursor()
{
	Platform::Mouse_Lock(WWMouseClass::MutexHandle);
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
	Platform::Mouse_Unlock(WWMouseClass::MutexHandle);
}

ConvertClass * WWMouseClass::MousePalette = nullptr; // 0x87F6C8

// gamemd 0x7BA2C0 WWMouseClass::LockMutex() (?)
void WWMouseClass::LockMutex()
{
	Platform::Mouse_Lock(WWMouseClass::MutexHandle); // WaitForSingleObject(0xB78168, 10000); a timeout only prints a warning
}

// gamemd 0x7BA2F0 WWMouseClass::UnlockMutex() (?)
void WWMouseClass::UnlockMutex()
{
	Platform::Mouse_Unlock(WWMouseClass::MutexHandle); // ReleaseMutex(0xB78168)
}

// gamemd 0x7B8C50 WWMouseClass::Has_Image() (?)
bool WWMouseClass::Has_Image() const
{
	return Image != nullptr; // +0x04
}

// gamemd 0x7B9DF0 WWMouseClass::Get_Cursor_Position(int *, int *) (?)
void WWMouseClass::Get_Cursor_Position(int * x, int * y)
{
	Point2D cursor{};
	Platform::Get_Cursor_Pos(&cursor); // GetCursorPos (0x7E13C0)
	*x = cursor.X;
	*y = cursor.Y;
	func_44(x, y); // slot 17
}

// gamemd 0x7B9E30 WWMouseClass::Move_Cursor(int, int, bool) (?)
void WWMouseClass::Move_Cursor(int x, int y, bool force)
{
	Platform::Mouse_Lock(WWMouseClass::MutexHandle); // WaitForSingleObject(0xB78168, 10000); a timeout only prints a warning
	if (x != Unknown_14.X || y != Unknown_14.Y || force) { // +0x14, +0x18
		if (IsCaptured() && !IsRefCountNegative() && DSurface::IsFocused) { // slots 7, 2; 0xA8ED80
			EraseCursor(); // 0x7B9690's body, in line: RestoreUnderCursor under the mutex
		}
		Unknown_14.X = x;
		Unknown_14.Y = y;
		if (IsCaptured() && !IsRefCountNegative() && DSurface::IsFocused) {
			PlaceCursor(); // 0x7B9530's body, in line: SaveUnderCursor and the draw under the mutex
		}
	}
	Platform::Mouse_Unlock(WWMouseClass::MutexHandle);
}

// gamemd 0x7B8C60 WWMouseClass::AllocateBuffers() (?)
bool WWMouseClass::AllocateBuffers()
{
	if (Image == nullptr) { // +0x04
		return false;
	}
	// The three pictures, in the original's order: +0x44, +0x58, +0x6C.
	Surface ** const pictures[3] = {&SavedBackground, &Buffer58, &Buffer6C};
	for (Surface ** picture : pictures) {
		if (*picture != nullptr) {
			if ((*picture)->GetWidth() < Image->Width || (*picture)->GetHeight() < Image->Height) { // slots 31, 32; image +0x02, +0x04
				delete *picture; // slot 0 with 1
				*picture = nullptr;
			}
		}
	}
	if (DrawSurface != nullptr) { // +0x24
		for (Surface ** picture : pictures) {
			if (*picture == nullptr) {
				int const height = Image->Height;
				int const width = Image->Width;
				*picture = new BSurface(width, height, DrawSurface->GetBytesPerPixel(), nullptr); // slot 28
			}
		}
	}
	return SavedBackground != nullptr && Buffer58 != nullptr && Buffer6C != nullptr;
}

// gamemd 0x7B93F0 WWMouseClass::DrawCursorOn(Surface *, int, int) (?)
void WWMouseClass::DrawCursorOn(Surface * surface, int x, int y)
{
	if (Image == nullptr || surface == nullptr || MousePalette == nullptr) { // +0x04; 0x87F6C8
		return;
	}
	int const width = SavedRect.Width;   // +0x50
	int const height = SavedRect.Height; // +0x54
	Point2D where{SavedRect.X + x, SavedRect.Y + y}; // +0x48, +0x4C
	// The frame's pixels as a picture of one byte a pixel that does not
	// own them.
	BSurface source(width, height, 1, Image->GetPixels(ImageFrameIndex)); // 0x69E740; +0x08
	RectangleStruct part{0, 0, width, height};
	RectangleStruct whole;
	RectangleStruct * const clip = surface == DrawSurface ? &ConfiningRect : surface->GetRect(&whole); // +0x24, +0x2C; slot 30
	// No depth remap and the palette's own blitter; depth 0, no gradient,
	// brightness 1000, no tint.
	Drawing::DrawSurface(surface, MousePalette, &source, &part, &where, clip, nullptr, nullptr, 0, 0, 1000, 0, 0); // 0x4AF2A0
}

// gamemd 0x7B9530 WWMouseClass::PlaceCursor() (?)
// The block 0x7B9750 and 0x7B9A60 also carry in line (SaveUnderCursor's
// body and the draw, under the mutex); 0x7B9530 is the same body as a
// function of its own, which no call in the executable reaches.
void WWMouseClass::PlaceCursor()
{
	LockMutex(); // inlined
	SaveUnderCursor(); // 0x7B8F30, inlined there
	DrawCursorOn(DrawSurface, 0, 0); // 0x7B93F0
	Platform::Mouse_Unlock(WWMouseClass::MutexHandle);
}

// gamemd 0x7B8F30 WWMouseClass::SaveUnderCursor() (?)
void WWMouseClass::SaveUnderCursor()
{
	if (AllocateBuffers() && DrawSurface != nullptr) { // 0x7B8C60; +0x24
		RectangleStruct bounds;
		GetCursorRect(&bounds); // 0x7B8E80, inlined: the frame's bounds under the mutex when there is an image
		SavedRect = bounds; // +0x48
		RectangleStruct const from{ConfiningRect.X + bounds.X, bounds.Y + ConfiningRect.Y, bounds.Width, bounds.Height}; // +0x2C, +0x30
		RectangleStruct const to{0, 0, bounds.Width, bounds.Height};
		SavedBackground->CopyFromPart(&to, DrawSurface, &from, false, true); // +0x44, slot 2
	}
}

int WWMouseClass::MouseThreadRunning = 0;  // 0xB7816C
void * WWMouseClass::MutexHandle = nullptr; // 0xB78168
bool WWMouseClass::NeedsRedraw = false;     // 0xB78170

MouseThreadClass Game::MouseThread; // 0xB78138

// gamemd 0x7BA090 WWMouseClass::Update() (?)
void WWMouseClass::Update()
{
	if (DrawSurface == nullptr) { // +0x24
		return;
	}
	Platform::Mouse_Lock(WWMouseClass::MutexHandle); // WaitForSingleObject(0xB78168, 10000); a timeout only prints a warning
	int x = 0;
	int y = 0;
	if (SessionIpb::Get_Mode() != 0) { // 0x53E720
		x = XY1.X; // +0x1C
		y = XY1.Y; // +0x20
	} else {
		Point2D cursor{};
		Platform::Get_Cursor_Pos(&cursor); // 0x7E13C0
		x = cursor.X;
		y = cursor.Y;
		func_44(&x, &y); // slot 17
		XY1.X = x;
		XY1.Y = y;
	}
	bool const ready = DrawSurface->vt_entry_68(0, 0); // slot 26
	bool const redraw = NeedsRedraw; // 0xB78170, read after the slot
	if (!ready && !redraw) {
		Unknown_14.X = x; // +0x14
		Unknown_14.Y = y; // +0x18
		NeedsRedraw = true;
		Platform::Mouse_Unlock(WWMouseClass::MutexHandle); // ReleaseMutex (0x7E1198)
		return;
	}
	Platform::Mouse_Lock(WWMouseClass::MutexHandle); // a second hold
	if (x != Unknown_14.X || y != Unknown_14.Y || redraw) {
		if (IsCaptured() && !IsRefCountNegative() && DSurface::IsFocused) { // slots 7, 2; 0xA8ED80
			Platform::Mouse_Lock(WWMouseClass::MutexHandle);
			RestoreUnderCursor(); // 0x7B9040
			Platform::Mouse_Unlock(WWMouseClass::MutexHandle);
		}
		Unknown_14.X = x;
		Unknown_14.Y = y;
		if (IsCaptured() && !IsRefCountNegative() && DSurface::IsFocused) {
			Platform::Mouse_Lock(WWMouseClass::MutexHandle);
			SaveUnderCursor(); // 0x7B8F30
			DrawCursorOn(DrawSurface, 0, 0); // 0x7B93F0
			Platform::Mouse_Unlock(WWMouseClass::MutexHandle);
		}
	}
	Platform::Mouse_Unlock(WWMouseClass::MutexHandle);
	NeedsRedraw = false;
	Platform::Mouse_Unlock(WWMouseClass::MutexHandle);
}

// gamemd 0x7B84D0 WWMouseClass::UpdateActive() (?)
void WWMouseClass::UpdateActive()
{
	if (MouseThreadRunning == 0 && ActiveMouse != nullptr) { // 0xB7816C, 0xB78164
		ActiveMouse->Update(); // 0x7BA090, a tail jump
	}
}

// gamemd 0x7B8610 WWMouseClass::MouseThreadProc(MouseThreadClass *) (?)
unsigned OPENYR_CALLBACK WWMouseClass::MouseThreadProc(void * parameter)
{
	MouseThreadClass & thread = *static_cast<MouseThreadClass *>(parameter);
	thread.IsThreadCalled = 1; // +0x18
	thread.IsStopped = 0;      // +0x08
	if (thread.IsInactive != 0) { // +0x00
		thread.IsStopped = 1;
		return 0;
	}
	do {
		// WaitForSingleObject on the mouse mutex for ten seconds; on a
		// timeout (0x102) "Warning: Probable deadlock occurred on
		// MouseMutex. %s, line %d" (wwmous.cpp, 0x4FD) is logged and the
		// thread goes on. The host's lock never times out.
		Platform::Mouse_Lock(WWMouseClass::MutexHandle); // 0xB78168
		if (ActiveMouse != nullptr) { // 0xB78164
			ActiveMouse->Update(); // 0x7BA090
		}
		Platform::Mouse_Unlock(WWMouseClass::MutexHandle); // ReleaseMutex
		Platform::Sleep_For(static_cast<unsigned>(thread.Interval)); // 0x7E11F0; the low dword of +0x10
		++thread.CallCount; // +0x04
	} while (thread.IsInactive == 0);
	thread.IsStopped = 1;
	return 0;
}

// gamemd 0x7B84F0 WWMouseClass::StartMouseThread() (?)
void WWMouseClass::StartMouseThread()
{
	if (MutexHandle == nullptr) { // 0xB78168
		unsigned lastError = 0;
		MutexHandle = Platform::Create_Mutex(nullptr, &lastError); // CreateMutexA 0x7E1248 (unnamed, not owned)
	}
	if (MouseThreadRunning != 0 || MutexHandle == nullptr) { // 0xB7816C
		return;
	}
	MouseThreadClass & thread = Game::MouseThread; // 0xB78138
	thread.IsInactive = 0;     // +0x00
	thread.IsStopped = 0;      // +0x08
	thread.IsThreadCalled = 0; // +0x18
	thread.Interval = 0x10;    // +0x10 (its high dword +0x14 cleared)
	if constexpr (Library::Points) {
		// LIBRARY Delta6 (Phobos 0.5's change): the cursor updated every
		// millisecond, not every 16. Set here, on the main thread, after
		// WinMain has chosen the libraries.
		if (Library::Delta6::In_Series()) {
			thread.Interval = 1;
		}
	}
	thread.CallCount = 0;      // +0x04
	thread.ThreadHandle = Platform::Thread_Create(0x1000, &MouseThreadProc, &thread, 0, &thread.ThreadID); // 0x7E11F8; +0x1C, +0x20
	if (thread.ThreadHandle == nullptr) {
		return;
	}
	MouseThreadRunning = 1;
	if (Platform::Thread_SetPriority(thread.ThreadHandle, 0xF) == 0) { // 0x7E11FC; THREAD_PRIORITY_TIME_CRITICAL
		char text[0x400];
		Platform::Format_Message(Platform::Last_Error(), text, sizeof(text)); // 0x7E1204, 0x7E1200
		Debug::Log("Unable to change the priority of the mouse thread - %s\n", text); // 0x84E5A4
		// The thread is asked nothing: it is waited for until it says it
		// stopped (it only does once IsInactive is set), then for five
		// seconds, and its handle closed.
		while (thread.IsStopped == 0) { // read anew each time round
			Platform::Sleep_For(0); // 0x7E11F0
		}
		Platform::Thread_Wait(thread.ThreadHandle, 5000); // 0x7E11DC
		Platform::Thread_Close(thread.ThreadHandle);      // 0x7E11E0
		MouseThreadRunning = 0;
	}
}

// gamemd 0x7B86B0 WWMouseClass::StopMouseThread() (?)
void WWMouseClass::StopMouseThread()
{
	if (MouseThreadRunning != 0) { // 0xB7816C
		Game::MouseThread.IsInactive = 1; // 0xB78138
		while (Game::MouseThread.IsStopped == 0) { // 0xB78140, read anew each time round
			Platform::Sleep_For(0); // 0x7E11F0
		}
		Platform::Thread_Wait(Game::MouseThread.ThreadHandle, 5000); // 0x7E11DC; 0xB78154
		Platform::Thread_Close(Game::MouseThread.ThreadHandle);      // 0x7E11E0
		MouseThreadRunning = 0;
	}
	if (MutexHandle != nullptr) { // 0xB78168
		Platform::Close_Handle(MutexHandle); // 0x7E11E0
		MutexHandle = nullptr;
	}
}

// gamemd 0x7B9750 WWMouseClass::ShowCursor()
void WWMouseClass::ShowCursor()
{
	if (RefCount == 0) { // +0x0C
		return;
	}
	Platform::Mouse_Lock(WWMouseClass::MutexHandle);
	++RefCount;
	if (RefCount == 0) {
		if (!IsCaptured()) { // slot 7
			int count = Platform::Mouse_ShowCursor(true);
			while (count < 0) {
				count = Platform::Mouse_ShowCursor(true);
			}
		} else {
			PlaceCursor();
		}
	}
	if (RefCount > 0) {
		RefCount = 0;
	}
	Platform::Mouse_Unlock(WWMouseClass::MutexHandle);
}

// gamemd 0x7B9A60 WWMouseClass::CaptureMouse()
void WWMouseClass::CaptureMouse()
{
	// (The original tests `this` for null first.)
	if (IsCaptured()) { // slot 7
		return;
	}
	Platform::Mouse_Lock(WWMouseClass::MutexHandle);
	Captured = true; // +0x10
	if (!IsRefCountNegative()) { // slot 2
		PlaceCursor();
	}
	Platform::Mouse_ShowCursor(false);
	Platform::Mouse_Unlock(WWMouseClass::MutexHandle);
}

// gamemd 0x7B9C30 WWMouseClass::ReleaseMouse()
void WWMouseClass::ReleaseMouse()
{
	// (The original tests `this` for null first.)
	if (!IsCaptured()) { // slot 7
		return;
	}
	Platform::Mouse_Lock(WWMouseClass::MutexHandle);
	Captured = false; // +0x10
	if (!IsRefCountNegative()) { // slot 2
		EraseCursor();
		int count = Platform::Mouse_ShowCursor(true);
		while (count < 0) {
			count = Platform::Mouse_ShowCursor(true);
		}
	}
	Platform::Mouse_Unlock(WWMouseClass::MutexHandle);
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

// gamemd 0x7B90C0 WWMouseClass::func_3C(DSurface*, bool)
// (from the disassembly; the pseudocode loses the stack slots)
void WWMouseClass::func_3C(Surface * surface, bool alternate)
{
	if (IsRefCountNegative()) { // slot 2
		return;
	}
	if (!IsCaptured()) { // slot 7
		return;
	}
	if (surface == nullptr || surface == DrawSurface) { // +0x24
		return;
	}
	bool const sidebarMode = GameOptionsClass::Instance.SidebarMode; // 0xA8EB7C
	int shift = 0;
	Surface * keep;
	RectangleStruct * kept;
	if (alternate) {
		if (sidebarMode) {
			shift = -DSurface::ViewBounds.Width; // 0x886FA8
		}
		keep = Buffer6C; // +0x6C
		kept = &Rect3;   // +0x70
	} else {
		if (!sidebarMode) {
			if constexpr (Fixes::Enabled) {
				// FIX WWMouseKeepNoSidebar: the executable asks
				// DSurface::Sidebar (0x887300) its width unchecked, through
				// null without one; this does nothing then.
				if (DSurface::Sidebar == nullptr) {
					return;
				}
			}
			int const room = surface->GetWidth() - DSurface::WindowBounds.Width; // slot 31; 0x886FB8
			if (-DSurface::Sidebar->GetWidth() > room) {
				shift = -DSurface::Sidebar->GetWidth();
			} else {
				shift = surface->GetWidth() - DSurface::WindowBounds.Width;
			}
		}
		keep = Buffer58; // +0x58
		kept = &Rect2;   // +0x5C
	}
	if (keep == nullptr || SavedBackground == nullptr) { // +0x44
		kept->Width = 0;
		return;
	}
	Platform::Mouse_Lock(WWMouseClass::MutexHandle); // WaitForSingleObject(0xB78168, 10000); a timeout only prints a warning
	*kept = SavedRect; // +0x48
	kept->X += shift;
	RectangleStruct const whole{0, 0, kept->Width, kept->Height};
	keep->CopyFromPart(&whole, surface, kept, false, true); // slot 2
	if (alternate && kept->X < 0 && -kept->X < SavedBackground->GetWidth()) {
		RectangleStruct const to{-kept->X, 0, kept->Width, kept->Height};
		RectangleStruct const from{0, kept->Y, kept->Width, kept->Height};
		SavedBackground->CopyFromPart(&to, surface, &from, false, true);
	} else {
		RectangleStruct const to{0, 0, kept->Width, kept->Height};
		SavedBackground->CopyFromPart(&to, surface, kept, false, true);
	}
	DrawCursorOn(surface, shift, 0); // 0x7B93F0
	Platform::Mouse_Unlock(WWMouseClass::MutexHandle); // ReleaseMutex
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
		Platform::Mouse_Lock(WWMouseClass::MutexHandle);
		RectangleStruct const from{0, 0, rect.Width, rect.Height};
		surface->CopyFromPart(&rect, source, &from, false, true); // slot 2
		Platform::Mouse_Unlock(WWMouseClass::MutexHandle);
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

// gamemd 0x7B8960 WWMouseClass::Calc_Confining_Rect()
void WWMouseClass::Calc_Confining_Rect()
{
	LTRBStruct client; // what the stack held
	if constexpr (Fixes::Enabled) {
		// FIX WWMouseConfiningRectUnset: the executable reads its stack
		// (garbage C++ cannot reproduce) when GetClientRect fails; this
		// starts the client rectangle at zero, an empty rectangle at the
		// window's origin then.
		client = LTRBStruct{0, 0, 0, 0};
	}
	Platform::Get_Client_Rect(Window, &client); // +0x28; 0x7E14C4
	Point2D topLeft{client.Left, client.Top};
	Platform::Client_To_Screen(Window, &topLeft); // 0x7E14B8
	Point2D bottomRight{client.Right, client.Bottom};
	Platform::Client_To_Screen(Window, &bottomRight);
	ConfiningRect.X = topLeft.X;                      // +0x2C
	ConfiningRect.Y = topLeft.Y;                      // +0x30
	ConfiningRect.Width = bottomRight.X - topLeft.X;  // +0x34
	ConfiningRect.Height = bottomRight.Y - topLeft.Y; // +0x38
	// (The log line, 0x4068E0, is compiled out.)
}

WWMouseClass * WWMouseClass::ActiveMouse = nullptr; // 0xB78164

// gamemd 0x7B8730 WWMouseClass::WWMouseClass(Surface *, HWND)
WWMouseClass::WWMouseClass(Surface * surface, void * window)
{
	// The empty rectangle every rectangle starts as (0xB78128, zero
	// since its initializer 0x7B84B0).
	RectangleStruct const empty{InitialValues::g_b78128, InitialValues::g_b7812c, InitialValues::g_b78130,
		InitialValues::g_b78134};
	DrawSurface = surface;    // +0x24
	Image = nullptr;          // +0x04
	ImageFrameIndex = 0;      // +0x08
	RefCount = -1;            // +0x0C: hidden once
	Captured = false;         // +0x10
	Unknown_14 = Point2D{0, 0}; // +0x14
	XY1 = Point2D{0, 0};      // +0x1C
	Window = window;          // +0x28
	ConfiningRect = empty;    // +0x2C
	XY2 = Point2D{0, 0};      // +0x3C
	SavedBackground = nullptr; // +0x44
	SavedRect = empty;        // +0x48
	Buffer58 = nullptr;       // +0x58
	Rect2 = empty;            // +0x5C
	Buffer6C = nullptr;       // +0x6C
	Rect3 = empty;            // +0x70
	Rect4 = empty;            // +0x80
	field_90 = -1;            // +0x90
	field_94 = 0;             // +0x94
	LockMutex(); // inlined
	Calc_Confining_Rect(); // 0x7B8960
	XY2.X = ConfiningRect.Width / 2 + ConfiningRect.X;  // +0x34, +0x2C
	XY2.Y = ConfiningRect.Height / 2 + ConfiningRect.Y; // +0x38, +0x30
	ActiveMouse = this; // 0xB78164
	Platform::Mouse_Unlock(WWMouseClass::MutexHandle); // ReleaseMutex
	Platform::Mouse_ShowCursor(false); // ShowCursor(FALSE), once
}

// gamemd 0x7B88D0 WWMouseClass::~WWMouseClass()
// gamemd 0x7BA3A0 WWMouseClass::~WWMouseClass() (deleting)
WWMouseClass::~WWMouseClass()
{
	// LockMutex in line: WaitForSingleObject(0xB78168, 10000); on a
	// timeout (0x102) the executable logs "Warning: Probable deadlock
	// occurred on MouseMutex. %s, line %d" (0x84E5DC) with its source file
	// (0x84E61C) and line 0x4FD, and goes on; the shim's wait never times
	// out.
	LockMutex();
	if (ActiveMouse == this) { // 0xB78164
		ActiveMouse = nullptr;
	}
	Platform::Mouse_Unlock(WWMouseClass::MutexHandle); // ReleaseMutex
	// Each through its slot 0 with 1 (the deleting destructor).
	if (SavedBackground != nullptr) { // +0x44
		delete SavedBackground;
		SavedBackground = nullptr;
	}
	if (Buffer58 != nullptr) { // +0x58
		delete Buffer58;
		Buffer58 = nullptr;
	}
	if (Buffer6C != nullptr) { // +0x6C
		delete Buffer6C;
		Buffer6C = nullptr;
	}
	// Then MouseBase's vtable (0x7F7B78) is put back: its destructor in
	// line.
}

// gamemd 0x7BA300 MouseBase::~MouseBase() (deleting)
MouseBase::~MouseBase()
{
	// Only the vtable (0x7F7B78) put back, then the memory freed (0x7C8B3D)
	// for the deleting call.
}

// gamemd 0x7B8A00 WWMouseClass::Draw(Point2D const&, SHPStruct const*, int)
void WWMouseClass::SetCursor(Point2D const * hotSpot, SHPStruct * image, int frame)
{
	if (image == nullptr) {
		return;
	}
	if (!IsCaptured()) { // slot 7
		Image = image;          // +0x04
		ImageFrameIndex = frame; // +0x08
		XY2 = *hotSpot;         // +0x3C
		return;
	}
	Platform::Mouse_Lock(WWMouseClass::MutexHandle); // WaitForSingleObject(0xB78168, 10000)
	if (!IsRefCountNegative()) { // slot 2
		EraseCursor(); // inlined, under the mutex again
	}
	Image = image;
	ImageFrameIndex = frame;
	XY2 = *hotSpot;
	if (!IsRefCountNegative()) {
		PlaceCursor(); // inlined, the bounds through 0x7B8E80
	}
	Platform::Mouse_Unlock(WWMouseClass::MutexHandle);
}

// gamemd 0x7B8E80 WWMouseClass::GetCursorRect(RectangleStruct *) (?)
RectangleStruct * WWMouseClass::GetCursorRect(RectangleStruct * buffer)
{
	int x = 0;
	int y = 0;
	int width = 0;
	int height = 0;
	if (Image != nullptr) { // +0x04
		LockMutex(); // 0x7BA2C0
		RectangleStruct frame;
		Image->GetFrameBounds(&frame, ImageFrameIndex); // 0x69E7E0; +0x08
		width = frame.Width;
		height = frame.Height;
		x = frame.X + (Unknown_14.X - XY2.X); // +0x14, +0x3C
		y = frame.Y + (Unknown_14.Y - XY2.Y); // +0x18, +0x40
		Platform::Mouse_Unlock(WWMouseClass::MutexHandle);
	}
	*buffer = RectangleStruct{x, y, width, height};
	return buffer;
}
