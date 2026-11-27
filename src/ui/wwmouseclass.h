#pragma once

#include "core/basicstructures.h"

struct SHPStruct;
class ConvertClass;
class Surface;

// The mouse cursor: its position, image and capture state (YRpp
// WWMouseClass.h; vtable 0x7F7B2C, 18 slots). The virtuals are declared in
// vtable order. Not declared: slot 0's own body (0x7BA3A0, with the
// destructor 0x7B88D0): not converted (it deletes the three kept
// pictures, and the wave 10u and 14d tests keep stack surfaces there).
// The cursor is a software one while the game has the mouse
// captured (Captured): the picture under it is kept in SavedBackground
// and put back to erase it; otherwise the system's cursor shows. The
// mutex the executable takes around the drawing (0xB78168) and the system
// cursor are platform/mouse.h's.
class WWMouseClass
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

	virtual ~WWMouseClass() = default;                     // slot 0 (+0x00)

	// Slot 1 (+0x04; YRpp calls it Draw): makes frame `frame` of `image`
	// the cursor, its hot spot at `hotSpot` within the frame. Nothing
	// without an image. A mouse the game has not captured only keeps them;
	// a captured one does it under the mutex, a shown cursor (slot 2)
	// erased before (EraseCursor) and placed again after (PlaceCursor).
	virtual void SetCursor(Point2D const * hotSpot, SHPStruct * image, int frame);

	// The mouse (YRpp: WWMouseClass::Instance); null until it is made.
	static WWMouseClass * Instance; // 0x887640

	// (?) The mouse the constructor made last (0xB78164); the destructor
	// (not converted) forgets it when it is that one. Named by behavior.
	static WWMouseClass * ActiveMouse;

	// Slot 2 (+0x08): whether more hides than shows have happened.
	virtual bool IsRefCountNegative() const;

	// Slot 3 (+0x0C): one more hide. On the first one (RefCount 0) the
	// cursor goes away: a captured mouse has the picture under the cursor
	// put back (EraseCursor), otherwise the system cursor is hidden until
	// its display count is below zero. RefCount goes down by one.
	virtual void HideCursor();

	// Slot 4 (+0x10): one hide less; nothing while the cursor is not
	// hidden (RefCount 0). When RefCount comes back to 0 the cursor shows
	// again: a captured mouse draws the software cursor (PlaceCursor),
	// otherwise the system cursor is shown until its display count is 0
	// or more. A RefCount above 0 is set back to 0.
	virtual void ShowCursor();

	// Slot 5 (+0x14): gives the mouse back to the system: nothing unless
	// captured; Captured is cleared and, unless the cursor is hidden
	// (slot 2), the software cursor is erased and the system cursor shown
	// until its display count is 0 or more.
	virtual void ReleaseMouse();

	// Slot 6 (+0x18), YRpp CaptureMouse: the game takes the mouse:
	// nothing when already captured; Captured is set, the software cursor
	// is drawn unless the cursor is hidden (slot 2), and the system
	// cursor's display count goes down by one (once, whatever the count).
	virtual void CaptureMouse();

	// Slot 7 (+0x1C). YRpp: IsCaptured, reading field_10.
	virtual bool IsCaptured() const;

	// Slot 8 (+0x20), YRpp func_20: HideCursor (slot 3); the rectangle is
	// not read.
	virtual void func_20(RectangleStruct unused);

	// Slot 9 (+0x24), YRpp CallFunc10: ShowCursor (slot 4).
	virtual void CallFunc10();

	// Slot 10 (+0x28).
	virtual int GetRefCount() const;
	// Slots 11 and 12 (+0x2C, +0x30).
	virtual int GetX() const;
	virtual int GetY() const;

	// Slot 13 (+0x34): copies the position into `buffer` (the original
	// returns nothing useful; YRpp says the buffer).
	virtual void GetCoords(Point2D * buffer) const;
	// Slot 14 (+0x38).
	virtual void SetCoords(Point2D coords);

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
	// cursor is drawn there (DrawCursorOn(surface, shift, 0)). Deliberate
	// guard: without DSurface::Sidebar where its width is asked, nothing
	// happens (the original calls through null).
	virtual void func_3C(Surface * surface, bool alternate);

	// Slot 16 (+0x40), YRpp func_40: puts a kept picture back on
	// `surface`: Rect2 from Buffer58, or with `alternate` Rect3 from
	// Buffer6C. Only for a shown cursor (slot 2) of a captured mouse (slot
	// 7), a surface that is not the mouse's own, and with both buffers.
	virtual void func_40(Surface * surface, bool alternate);

	// Slot 17 (+0x44), YRpp func_44: a screen position made relative to
	// ConfiningRect and kept inside it: its corner is subtracted, then x
	// is held in 0 .. Width - 1 and y in 0 .. Height - 1 (a negative y is
	// let through while unknown_B78160 is set).
	virtual void func_44(int * x, int * y);

	// (?) Puts the picture kept in SavedBackground back where the cursor
	// was drawn (SavedRect, relative to ConfiningRect's corner): the block
	// HideCursor and ReleaseMouse both carry inlined, under the mouse
	// mutex. Nothing without a surface, a saved picture or a size. A
	// helper, not a game function.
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
	// compiled out). Deliberate change: the client rectangle starts at
	// zero, so a failing GetClientRect gives an empty rectangle at the
	// window's origin (the original reads its stack).
	void Calc_Confining_Rect();

	// (?) Takes the mouse mutex (WaitForSingleObject on 0xB78168 for ten
	// seconds; a timeout only prints a warning). Named by behavior.
	void LockMutex();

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
	// (0, 0)) whether or not the picture was saved. A helper, not a game
	// function.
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
	static unsigned MouseThreadProc(void * parameter);

	// (?) The mouse thread stopped (0x7B86B0): when it runs
	// (MouseThreadRunning), it is asked to end (Game::MouseThread.
	// IsInactive), waited for (Sleep(0) until IsStopped, then up to five
	// seconds for the thread) and its handle closed, MouseThreadRunning
	// cleared; then the mouse mutex is closed (CloseHandle) and forgotten.
	// Named by behavior; Game::FreeGameData calls it last.
	static void StopMouseThread();

	// (?) Whether the mouse thread runs (0xB7816C; its start 0x7B84F0, not
	// converted, sets it), the mouse mutex's handle (0xB78168; null on the
	// host, where Platform::Mouse_Lock stands for it) and the redraw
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

// (?) How many holds the game keeps on the mouse (0xAC48EC): the code at
// 0x6225E0 (no ledger entry, no direct caller) takes one, first giving the
// mouse back to the system when the game has it (slots 7, 5);
// Mouse_Release_Hold gives one back. Named by behavior.
extern int MouseHolds;

// (?) One hold on the mouse released: MouseHolds goes down, never below 0;
// when none is left and there is a mouse (WWMouseClass::Instance) the game
// has not captured (slot 7), the game captures it (slot 6). Answers
// MouseHolds. A free function of the UI code. Caller: GraphicMenu::Run.
int Mouse_Release_Hold();
