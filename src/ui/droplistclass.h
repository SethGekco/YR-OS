#pragma once

#include "ui/editclass.h"
#include "ui/listclass.h"
#include "ui/shapebuttonclass.h"

struct SHPStruct;

// An edit box with a button that drops a list of choices down under it
// (YRpp DropListClass.h; vtable 0x7E7FCC, 46 slots: EditClass's 39, eight
// of them its own, and seven new; 0x224 bytes). The button and the list
// are members linked into the gadget list beside the box: the button
// always (with the box), the list while it is dropped down. Wave 14b,
// lower range.
class DropListClass : public EditClass
{
public:
	// EditClass's box (18 high at first, taking letters, digits and the
	// rest) of `id`, `text`, `maxLength` and `textFlags` at (x, y),
	// `width` wide, then as high as the font's line height plus one; the
	// button (id 0, showing `downShape`) at its right edge, `width` right
	// of x as given; the list (id 0) under the button's height, `height`
	// high and as wide as the box plus the button's shape, with the two
	// scroll shapes; both answer to this box. Ten arguments (`ret 0x28`):
	// YRpp's declaration has two more.
	DropListClass(unsigned id, WideChar * text, int maxLength, unsigned textFlags, int x, int y, int width,
		int height, SHPStruct * upShape, SHPStruct * downShape);
	// (?) The copy (no caller in the executable reaches it): EditClass's
	// copy in line (ControlClass's copy, 0x48E570, then the fields from
	// +0x2C on, the text buffer pointer shared), the dropped flag and
	// height, the button (ControlClass's copy, then ToggleClass's and
	// ShapeButtonClass's fields in line: an owned shape is owned twice
	// then, as in the executable), the list (ListClass's copy, 0x557380),
	// then the list and the button made this box's peers (slot 33, in
	// that order). Named by behavior.
	DropListClass(DropListClass & other);
	// The list's, the button's, then EditClass's destructor.
	~DropListClass() override;

	// (?) Nothing for itself. Otherwise the box joins `other`'s gadget
	// list right after it (LinkClass::operator=) and takes every field
	// from +0x0C on as it is (EditClass's assignment, in line; the text
	// buffer pointer is shared); the list assigned as ListClass's members
	// are (in line: GadgetClass::operator=, the vector's assignment, the
	// two buttons' and the slider's), the dropped flag and height, the
	// button (in line: GadgetClass::operator=, then its fields); both
	// answer to this box again (slot 33). No caller in the executable.
	// The executable's parameter is const; LinkClass::operator= changes
	// `other`'s links, so it is not here (as ShapeButtonClass's).
	DropListClass & operator=(DropListClass & other);

	// Slots 3 to 5 (+0x0C, +0x10, +0x14): the button joins `other`'s list
	// the same way first; then LinkClass's answer.
	LinkClass * Add(LinkClass & other) override;
	LinkClass * AddTail(LinkClass & other) override;
	LinkClass * AddHead(LinkClass & other) override;
	// Slot 8 (+0x20): the list folded up (Collapse in line), the list and
	// the button cut loose (their slot 8), then LinkClass's.
	void Zap() override;
	// Slot 9 (+0x24): the list folded up, the button out of its list
	// (slot 9), then GadgetClass's.
	LinkClass * Remove() override;
	// Slot 19 (+0x4C): a left release on the button drops the list down
	// (Expand in line) or folds it up, the latter reporting the box's id
	// (`*key` = ID | 0x8000); any event from the list copies its selected
	// line into the text (at most MaxLength characters, wcsncpy), redraws
	// and reports the box's id.
	void PeerToPeer(unsigned flags, unsigned * key, GadgetClass * sendTo) override;
	// Slot 21 (+0x54): only folds the list up; the focus is kept (quirk:
	// GadgetClass's KillFocus is not called).
	void KillFocus() override;
	// Slot 25 (+0x64): GadgetClass's; the list under the button's shape
	// height, the button at the right edge.
	void SetPosition(int x, int y) override;

	// Slot 39 (+0x9C): `text` copied into the box (at most MaxLength
	// characters, wcsncpy), a redraw, and the list's AddItem (its answer).
	virtual int AddItem(WideChar const * text);
	// Slots 40 and 41 (+0xA0, +0xA4): the list's.
	virtual WideChar const * CurrentItem();
	virtual int CurrentIndex();
	// Slot 42 (+0xA8): selects (slot 43) the first line equal to `text`
	// ignoring case (_wcsicmp); nothing for null or no match.
	virtual void SetSelectedItem(WideChar const * text);
	// Slot 43 (+0xAC): an index below the count (unsigned) is selected in
	// the list and its line copied into the text (wcscpy, unbounded);
	// another empties the text.
	virtual void SetSelectedIndex(int index);
	// Slots 44 and 45 (+0xB0, +0xB4): the list's.
	virtual int GetCount();
	virtual WideChar const * GetItem(int index);

	// (?) Drops the list down when it is not: the list moved under the
	// box (18 lower), as wide as the box and `SomeHeight` high, added to
	// the head of the box's gadget list (slot 6), redrawn. Named by
	// behavior.
	void Expand();
	// (?) Folds a dropped list up: out of the gadget list (slot 9). Named
	// by behavior.
	void Collapse();

	bool bool_48 = false;           // +0x48  YRpp's name; the list is dropped down
	int SomeHeight = 0;             // +0x4C  YRpp's name; the list's height
	ShapeButtonClass SomeButton;    // +0x50  YRpp's name; the drop button
	ListClass List;                 // +0xB0
};
