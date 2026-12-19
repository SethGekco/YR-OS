#pragma once

#include "platform/systemcall.h"
#include "core/basicstructures.h"

struct SHPStruct;
class ConvertClass;
class Surface;

// The cursor classes' base: the executable's class Mouse (its RTTI name;
// vtable 0x7F7B78, 18 slots; YRpp does not declare it). Named MouseBase
// here, since thirty tests name their own WWMouseClass stand-ins Mouse
// outside an anonymous namespace. Slot 0 is its destructor (0x7BA300, the
// deleting variant only: the vtable put back, the memory freed); slots 1
// .. 17 are all 0x4C9150 (`xor eax, eax` / `ret`, the body converted as
// AbstractClass::Size), answering 0, and WWMouseClass overrides every one.
// Modelling: that body's plain `ret` would leave a thiscall's arguments on
// the stack; nothing calls it through this vtable.
class MouseBase
{
public:
	virtual ~MouseBase();                                                // slot 0 (+0x00)
	virtual void SetCursor(Point2D const *, SHPStruct *, int) {}         // slot 1 (+0x04)
	virtual bool IsRefCountNegative() const { return false; }            // slot 2 (+0x08)
	virtual void HideCursor() {}                                         // slot 3 (+0x0C)
	virtual void ShowCursor() {}                                         // slot 4 (+0x10)
	virtual void ReleaseMouse() {}                                       // slot 5 (+0x14)
	virtual void CaptureMouse() {}                                       // slot 6 (+0x18)
	virtual bool IsCaptured() const { return false; }                    // slot 7 (+0x1C)
	virtual void func_20(RectangleStruct) {}                             // slot 8 (+0x20)
	virtual void CallFunc10() {}                                         // slot 9 (+0x24)
	virtual int GetRefCount() const { return 0; }                        // slot 10 (+0x28)
	virtual int GetX() const { return 0; }                               // slot 11 (+0x2C)
	virtual int GetY() const { return 0; }                               // slot 12 (+0x30)
	virtual void GetCoords(Point2D *) const {}                           // slot 13 (+0x34)
	virtual void SetCoords(Point2D) {}                                   // slot 14 (+0x38)
	virtual void func_3C(Surface *, bool) {}                             // slot 15 (+0x3C)
	virtual void func_40(Surface *, bool) {}                             // slot 16 (+0x40)
	virtual void func_44(int *, int *) {}                                // slot 17 (+0x44)
};

// The mouse cursor: its position, image and capture state (YRpp
// WWMouseClass.h; vtable 0x7F7B2C, 18 slots). The virtuals are declared in
// vtable order, each overriding MouseBase's.
// The cursor is a software one while the game has the mouse
// captured (Captured): the picture under it is kept in SavedBackground
// and put back to erase it; otherwise the system's cursor shows. The
// mutex the executable takes around the drawing (0xB78168) and the system
// cursor are platform/mouse.h's.
class WWMouseClass : public MouseBase
{
public:
	// Not a game function: the fields' initial values (test doubles).
	WWMouseClass() = default;

	// The mouse of the game: drawn on `surface` in `window`. Every field
	// starts empty (the rectangles copies of the empty one at 0xB78128),
	// the cursor hidden once (RefCount -1); under the mouse mutex the
	// confining rectangle is the window's client area (Calc_Confining_Rect),
	// the hot spot XY2 its centre, and the mouse becomes ActiveMouse; then
	// the system cursor is hidden once (ShowCursor(FALSE)).
	WWMouseClass(Surface * surface, void * window);

	// Slot 0 (+0x00): under the mouse mutex the mouse stops being
	// ActiveMouse (when it is); then the three kept pictures
	// (SavedBackground, Buffer58, Buffer6C) are deleted and their pointers
	// cleared.
	~WWMouseClass() override;

	// Slot 1 (+0x04; YRpp calls it Draw): makes frame `frame` of `image`
	// the cursor, its hot spot at `hotSpot` within the frame. Nothing
	// without an image. A mouse the game has not captured only keeps them;
	// a captured one does it under the mutex, a shown cursor (slot 2)
	// erased before (EraseCursor) and placed again after (PlaceCursor).
	void SetCursor(Point2D const * hotSpot, SHPStruct * image, int frame) override;

	// The mouse (YRpp: WWMouseClass::Instance); null until it is made.
	static WWMouseClass * Instance; // 0x887640

	// (?) The mouse the constructor made last (0xB78164); the destructor
	// (not converted) forgets it when it is that one. Named by behavior.
	static WWMouseClass * ActiveMouse;

	// Slot 2 (+0x08): whether more hides than shows have happened.
	bool IsRefCountNegative() const override;

	// Slot 3 (+0x0C): one more hide. On the first one (RefCount 0) the
	// cursor goes away: a captured mouse has the picture under the cursor
	// put back (EraseCursor), otherwise the system cursor is hidden until
	// its display count is below zero. RefCount goes down by one.
	void HideCursor() override;

	// Slot 4 (+0x10): one hide less; nothing while the cursor is not
	// hidden (RefCount 0). When RefCount comes back to 0 the cursor shows
	// again: a captured mouse draws the software cursor (PlaceCursor),
	// otherwise the system cursor is shown until its display count is 0
	// or more. A RefCount above 0 is set back to 0.
	void ShowCursor() override;

	// Slot 5 (+0x14): gives the mouse back to the system: nothing unless
	// captured; Captured is cleared and, unless the cursor is hidden
	// (slot 2), the software cursor is erased and the system cursor shown
	// until its display count is 0 or more.
	void ReleaseMouse() override;

	// Slot 6 (+0x18), YRpp CaptureMouse: the game takes the mouse:
	// nothing when already captured; Captured is set, the software cursor
	// is drawn unless the cursor is hidden (slot 2), and the system
	// cursor's display count goes down by one (once, whatever the count).
	void CaptureMouse() override;

	// Slot 7 (+0x1C). YRpp: IsCaptured, reading field_10.
	bool IsCaptured() const override;

	// Slot 8 (+0x20), YRpp func_20: HideCursor (slot 3); the rectangle is
	// not read.
	void func_20(RectangleStruct unused) override;

	// Slot 9 (+0x24), YRpp CallFunc10: ShowCursor (slot 4).
	void CallFunc10() override;

	// Slot 10 (+0x28).
	int GetRefCount() const override;
	// Slots 11 and 12 (+0x2C, +0x30).
	int GetX() const override;
	int GetY() const override;

	// Slot 13 (+0x34): copies the position into `buffer` (the original
	// returns nothing useful; YRpp says the buffer).
	void GetCoords(Point2D * buffer) const override;
	// Slot 14 (+0x38).
	void SetCoords(Point2D coords) override;

	// Slot 15 (+0x3C), YRpp func_3C: draws the cursor on another
	// `surface` too, keeping what it covers. Only for a shown cursor (slot
	// 2) of a captured mouse (slot 7) and a surface that is not the
	// mouse's own. The cursor goes `shift` pixels to the right of
	// SavedRect: with `alternate` -ViewBounds.Width in sidebar mode
	// (GameOptionsClass::SidebarMode), else 0; without it 0 in sidebar
	// mode, else the larger of the surface's width less
	// WindowBounds.Width and -DSurface::Sidebar's width (each width asked
	// again for the answer). Without the kept picture (Buffer6C with
	// `alternate`, else Buffer58) or SavedBackground, the kept rectangle's
	// width (Rect3 or Rect2) becomes 0 and that is all. Otherwise, under
	// the mouse mutex: the kept rectangle becomes SavedRect moved by
	// `shift`, that part of `surface` is copied into the kept picture
	// (slot 2 with false, true) and into SavedBackground (with `alternate`
	// and the rectangle starting left of 0 by less than SavedBackground's
	// width, from x 0 into SavedBackground at minus its X), then the
	// cursor is drawn there (DrawCursorOn(surface, shift, 0)).
	// DSurface::Sidebar is asked its width unchecked (see FIX
	// WWMouseKeepNoSidebar).
	void func_3C(Surface * surface, bool alternate) override;

	// Slot 16 (+0x40), YRpp func_40: puts a kept picture back on
	// `surface`: Rect2 from Buffer58, or with `alternate` Rect3 from
	// Buffer6C. Only for a shown cursor (slot 2) of a captured mouse (slot
	// 7), a surface that is not the mouse's own, and with both buffers.
	void func_40(Surface * surface, bool alternate) override;

	// Slot 17 (+0x44), YRpp func_44: a screen position made relative to
	// ConfiningRect and kept inside it: its corner is subtracted, then x
	// is held in 0 .. Width - 1 and y in 0 .. Height - 1 (a negative y is
	// let through while unknown_B78160 is set).
	void func_44(int * x, int * y) override;

	// (?) Puts the picture kept in SavedBackground back where the cursor
	// was drawn (SavedRect, relative to ConfiningRect's corner): the block
	// HideCursor and ReleaseMouse both carry inlined, under the mouse
	// mutex. Nothing without a surface, a saved picture or a size. Also a
	// function of its own (0x7B9690) no call reaches; Move_Cursor holds it
	// in line. Named by behavior.
	void EraseCursor();

	// (?) Makes sure the three kept pictures (SavedBackground, Buffer58,
	// Buffer6C) can hold the cursor image: one narrower or lower than the
	// image (its header's Width and Height) is deleted, and with a
	// DrawSurface each missing one is made as a BSurface of the image's
	// size and the DrawSurface's bytes per pixel. True when all three
	// exist afterwards; false at once without an image. Named by behavior.
	bool AllocateBuffers();

	// Sets ConfiningRect to the window's (Window, +0x28) client area on the
	// screen: GetClientRect, then its two corners through ClientToScreen;
	// the width and height are the corners' differences. A non-virtual
	// member; its name is its own log line's ("Calc_Confining_Rect",
	// compiled out). A failing GetClientRect leaves the client rectangle
	// what the stack held (see FIX WWMouseConfiningRectUnset).
	void Calc_Confining_Rect();

	// (?) Takes the mouse mutex (WaitForSingleObject on 0xB78168 for ten
	// seconds; a timeout only prints a warning). Named by behavior.
	void LockMutex();

	// (?) Gives the mouse mutex back (ReleaseMutex on 0xB78168; 0x7BA2F0).
	// No call in the executable reaches it. Named by behavior.
	void UnlockMutex();

	// (?) Whether the mouse has a cursor image (Image, +0x04; 0x7B8C50).
	// No call in the executable reaches it. Named by behavior.
	bool Has_Image() const;

	// (?) The system cursor's position (GetCursorPos) into *x and *y, made
	// relative to ConfiningRect and kept inside it by slot 17 (func_44;
	// 0x7B9DF0). No call in the executable reaches it. Named by behavior.
	void Get_Cursor_Position(int * x, int * y);

	// (?) The cursor moved to (x, y) (0x7B9E30), under the mouse mutex:
	// when the place differs from Unknown_14 or `force` is set, the cursor
	// is taken off (EraseCursor) while the mouse is captured (slot 7), not
	// hidden (slot 2) and the game window has the focus
	// (DSurface::IsFocused), Unknown_14 becomes the place, and the cursor
	// is put back on the same conditions (PlaceCursor). Update's second
	// half without the redraw flag. No call in the executable reaches it.
	// Named by behavior.
	void Move_Cursor(int x, int y, bool force);

	// (?) The cursor frame's bounds (SHPStruct::GetFrameBounds) moved by
	// Unknown_14 - XY2, read under the mouse mutex, into `buffer`; empty
	// at the origin without an image. Named by behavior.
	RectangleStruct * GetCursorRect(RectangleStruct * buffer);

	// (?) Draws the cursor image on `surface` at SavedRect's corner moved
	// by (x, y): the frame's pixels (SHPStruct::GetPixels) as a one-byte
	// picture of SavedRect's size, through MousePalette, clipped to
	// ConfiningRect on the mouse's own DrawSurface and to the whole
	// surface elsewhere (the draw itself is 0x4AF2A0). Nothing without an
	// image, a surface or the palette. Named by behavior.
	void DrawCursorOn(Surface * surface, int x, int y);

	// (?) The block ShowCursor and CaptureMouse both carry inlined, under
	// the mouse mutex: with the three pictures (AllocateBuffers) and a
	// DrawSurface, SavedRect becomes the image frame's bounds moved by
	// Unknown_14 - XY2 (empty at the origin without an image) and that
	// part of the DrawSurface, moved by ConfiningRect's corner, is copied
	// into SavedBackground; then the cursor is drawn (DrawCursorOn at
	// (0, 0)) whether or not the picture was saved. Also a function of its
	// own (0x7B9530) no call reaches; Move_Cursor holds it in line. Named
	// by behavior.
	void PlaceCursor();

	// (?) What lay under the cursor is saved (0x7B8F30; PlaceCursor's
	// first half, without the mutex of its own): with the three pictures
	// (AllocateBuffers) and a DrawSurface, SavedRect becomes the image
	// frame's bounds moved by Unknown_14 - XY2 (GetCursorRect, in line;
	// it takes the mouse mutex while an image is read) and that part of
	// the DrawSurface, moved by ConfiningRect's corner, is copied into
	// SavedBackground (slot 2 with false, true). Named by behavior.
	void SaveUnderCursor();

	// (?) The saved picture put back (0x7B9040; EraseCursor's body
	// without the mutex): SavedBackground copied to SavedRect moved by
	// ConfiningRect's corner on the DrawSurface, when SavedRect has a
	// width and height and both surfaces exist. Named by behavior.
	void RestoreUnderCursor();

	// (?) The cursor kept up (0x7BA090), once a round of the mouse thread
	// or of the sound service. Nothing without a DrawSurface. Under the
	// mouse mutex: the position is the one the session recorder plays
	// back (XY1, while SessionIpb::Get_Mode answers non-zero) or the
	// system cursor's (GetCursorPos, made relative by slot 17 and kept as
	// XY1). When the DrawSurface's slot 26 answers false and no redraw is
	// due (NeedsRedraw), Unknown_14 becomes the position, NeedsRedraw is
	// set, and that is all (one release). Otherwise, under the mutex a
	// second time, a position other than Unknown_14 or a due redraw takes
	// the cursor off (RestoreUnderCursor, under the mutex) when the mouse
	// is captured (slot 7), not hidden (slot 2) and the game window has
	// the focus (DSurface::IsFocused), moves Unknown_14 there, and puts the
	// cursor back on the same conditions (SaveUnderCursor and DrawCursorOn
	// the DrawSurface at (0, 0), under the mutex); then both holds are
	// released and NeedsRedraw cleared. Named by behavior.
	void Update();

	// (?) The active mouse kept up (0x7B84D0): ActiveMouse's Update,
	// unless the mouse thread runs (MouseThreadRunning) or there is no
	// active mouse. Named by behavior; Audio::Service (0x406F70) calls it
	// last.
	static void UpdateActive();

	// (?) The mouse thread started (0x7B84F0, 278 bytes): the
	// mouse mutex made when there is none (CreateMutexA, unnamed, not
	// owned); unless the thread runs already or there is no mutex,
	// Game::MouseThread's flags cleared (the interval 16), the thread made
	// (CreateThread, 4 KB stack, 0x7B8610) and MouseThreadRunning set, its
	// priority raised to time-critical (15); that failing, the error logged,
	// the thread waited for and closed again and MouseThreadRunning cleared.
	// WinMain calls it after registering FreeGameData. Named by behavior.
	// Quirk kept: on that failure the wait for IsStopped asks the thread
	// nothing, so it lasts until something else sets IsInactive.
	static void StartMouseThread();

	// (?) The mouse thread's procedure (0x7B8610, the CreateThread routine;
	// `parameter` is Game::MouseThread): IsThreadCalled set, IsStopped
	// cleared; unless IsInactive, rounds of the mouse mutex taken, the
	// active mouse's Update (when there is one), the mutex given back, a
	// sleep of Interval milliseconds and CallCount one more, until
	// IsInactive; then IsStopped set; 0. Named by behavior.
	static unsigned OPENYR_CALLBACK MouseThreadProc(void * parameter);

	// (?) The mouse thread stopped (0x7B86B0): when it runs
	// (MouseThreadRunning), it is asked to end (Game::MouseThread.
	// IsInactive), waited for (Sleep(0) until IsStopped, then up to five
	// seconds for the thread) and its handle closed, MouseThreadRunning
	// cleared; then the mouse mutex is closed (CloseHandle) and forgotten.
	// Named by behavior; Game::FreeGameData calls it last.
	static void StopMouseThread();

	// (?) Whether the mouse thread runs (0xB7816C; its start 0x7B84F0, not
	// converted, sets it), the mouse mutex's handle (0xB78168; every
	// Platform::Mouse_Lock and Mouse_Unlock waits on and releases it; null
	// on the host until a test's Create_Mutex answers) and the redraw
	// flag Update keeps (0xB78170). Named by behavior.
	static int MouseThreadRunning;
	static void * MutexHandle;
	static bool NeedsRedraw;

	// The cursor's palette (YRpp FileSystem::MOUSE_PAL). MERGE: belongs in
	// a FileSystem header.
	static ConvertClass * MousePalette; // 0x87F6C8

	// (?) The byte at 0xB78160 func_44 reads. Named by address.
	static bool unknown_B78160;

	SHPStruct * Image = nullptr;      // +0x04
	int ImageFrameIndex = 0;          // +0x08
	int RefCount = 0;                 // +0x0C  0 shown; each hide takes one off
	bool Captured = false;            // +0x10 YRpp: field_10
	Point2D Unknown_14{};             // +0x14 YRpp: field_14
	Point2D XY1{};                    // +0x1C the position GetX/GetY answer
	Surface * DrawSurface = nullptr;  // +0x24 YRpp: Surface, the surface the cursor is drawn on
	void * Window = nullptr;          // +0x28 YRpp: hWnd
	RectangleStruct ConfiningRect{};  // +0x2C YRpp: Rect0
	Point2D XY2{};                    // +0x3C
	Surface * SavedBackground = nullptr; // +0x44 YRpp: field_44, the picture under the cursor
	RectangleStruct SavedRect{};      // +0x48 YRpp: Rect1, where it was taken from
	Surface * Buffer58 = nullptr;     // +0x58 YRpp: field_58
	RectangleStruct Rect2{};          // +0x5C
	Surface * Buffer6C = nullptr;     // +0x6C YRpp: field_6C
	RectangleStruct Rect3{};          // +0x70
	RectangleStruct Rect4{};          // +0x80
	int field_90 = 0;                 // +0x90 the constructor's -1
	int field_94 = 0;                 // +0x94
};

// (?) How many holds the game keeps on the mouse (0xAC48EC):
// Mouse_Take_Hold takes one, Mouse_Release_Hold gives one back. Named by
// behavior.
extern int MouseHolds;

// (?) One hold on the mouse taken (0x6225E0): when there is a mouse
// (WWMouseClass::Instance) the game has captured (slot 7), it is given back
// to the system first (slot 5); MouseHolds goes up. Answers MouseHolds. No
// call in the executable reaches it. A free function of the UI code.
int Mouse_Take_Hold();

// (?) One hold on the mouse released: MouseHolds goes down, never below 0;
// when none is left and there is a mouse (WWMouseClass::Instance) the game
// has not captured (slot 7), the game captures it (slot 6). Answers
// MouseHolds. A free function of the UI code. Caller: GraphicMenu::Run.
int Mouse_Release_Hold();
