#pragma once

#include "core/basicstructures.h"

struct SHPStruct;
class Surface;

// The mouse cursor: its position, image and capture state (YRpp
// WWMouseClass.h; vtable 0x7F7B2C, 18 slots). The virtuals are declared in
// vtable order. Not declared: slot 0's own body (0x7BA3A0), slot 6
// CaptureMouse (0x7B9A60) and slot 15 func_3C (0x7B90C0): not converted,
// and nothing converted calls them. Slot 1 is pure (0x7B8A00, not
// converted; test doubles fill it); slot 4 ShowCursor (0x7B9750) is a
// pending seam. The cursor is a software one while the game has the mouse
// captured (Captured): the picture under it is kept in SavedBackground
// and put back to erase it; otherwise the system's cursor shows. The
// mutex the executable takes around the drawing (0xB78168) and the system
// cursor are platform/mouse.h's.
class WWMouseClass
{
public:
	virtual ~WWMouseClass() = default;                     // slot 0 (+0x00)

	// Slot 1 (+0x04; YRpp calls it Draw): makes frame `frame` of `image`
	// the cursor, its hot spot at `hotSpot` within the frame. Pure: the
	// body (0x7B8A00) is not converted.
	virtual void SetCursor(Point2D const * hotSpot, SHPStruct * image, int frame) = 0;

	// The mouse (YRpp: WWMouseClass::Instance); null until it is made.
	static WWMouseClass * Instance; // 0x887640

	// Slot 2 (+0x08): whether more hides than shows have happened.
	virtual bool IsRefCountNegative() const;

	// Slot 3 (+0x0C): one more hide. On the first one (RefCount 0) the
	// cursor goes away: a captured mouse has the picture under the cursor
	// put back (EraseCursor), otherwise the system cursor is hidden until
	// its display count is below zero. RefCount goes down by one.
	virtual void HideCursor();

	// Slot 4 (+0x10): one hide less; at RefCount 0 the cursor is drawn
	// again. A pending seam: the body (0x7B9750) waits for 0x7B8C60,
	// 0x7B93F0 and 0x7BA2C0.
	virtual void ShowCursor();

	// Slot 5 (+0x14): gives the mouse back to the system: nothing unless
	// captured; Captured is cleared and, unless the cursor is hidden
	// (slot 2), the software cursor is erased and the system cursor shown
	// until its display count is 0 or more.
	virtual void ReleaseMouse();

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
};
