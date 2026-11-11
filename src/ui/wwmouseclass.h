#pragma once

#include "core/basicstructures.h"

struct SHPStruct;

// The mouse cursor: its position, image and capture state. Names from
// YRpp's WWMouseClass.h; only the members the converted methods touch are
// declared, the virtuals by their vtable offset (Draw and the cursor
// show/hide/capture slots between them are not converted). Converted from
// gamemd 0x7BA320 / 0x7BA330 / 0x7B89F0 / 0x7BA340 / 0x7BA350 / 0x7BA360 /
// 0x7BA380.
class WWMouseClass
{
public:
	virtual ~WWMouseClass() = default;                     // +0x00

	// Slot 1 (+0x04; YRpp calls it Draw): makes frame `frame` of `image`
	// the cursor, its hot spot at `hotSpot` within the frame. Pure: the
	// body (0x7B8A00) is not converted.
	virtual void SetCursor(Point2D const * hotSpot, SHPStruct * image, int frame) = 0;

	// The mouse (YRpp: WWMouseClass::Instance); null until it is made.
	static WWMouseClass * Instance; // 0x887640

	// Whether more releases than captures have happened.
	virtual bool IsRefCountNegative() const;               // +0x08

	// YRpp: IsCaptured, reading field_10.
	virtual bool IsCaptured() const;                       // +0x1C

	virtual int GetRefCount() const;                       // +0x28
	virtual int GetX() const;                              // +0x2C
	virtual int GetY() const;                              // +0x30

	// Copies the position into `buffer` (the original returns nothing
	// useful; YRpp says the buffer).
	virtual void GetCoords(Point2D * buffer) const;        // +0x34
	virtual void SetCoords(Point2D coords);                // +0x38

	int ImageFrameIndex;  // +0x08
	int RefCount;         // +0x0C
	bool Captured;        // +0x10 YRpp: field_10
	Point2D Unknown_14;   // +0x14 YRpp: field_14
	Point2D XY1;          // +0x1C the position GetX/GetY answer
	Point2D XY2;          // +0x24
};
