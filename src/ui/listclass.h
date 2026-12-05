#pragma once

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"
#include "ui/controlclass.h"
#include "ui/shapebuttonclass.h"
#include "ui/sliderclass.h"

struct SHPStruct;

// A box of text lines, one of them selected, with a scroll bar (two shape
// buttons and a slider) that it shows when the lines do not fit (YRpp
// ListClass.h; vtable 0x7ED10C, 51 slots: ControlClass's 34 and 17 of its
// own; 0x174 bytes). The lines are wide strings the list does not own.
// YRpp's own-slot names are kept where the behavior matches them; where
// YRpp's order differs from the vtable's the names follow the behavior,
// marked (?). Wave 14a, dialog pass.
class ListClass : public ControlClass
{
public:
	// A control of `id` reacting to left press and release and the
	// keyboard (0x105), not sticky; no lines; the up button (`upShape`)
	// at the top right corner, the down button (`downShape`) at the
	// bottom right, the slider (a list's) between them as wide as the
	// wider button, all three placed inside the rectangle; `flags` the
	// text style; lines of the font's height less one (BitFont at
	// Drawing::GetFont), as many as fit in the height less one.
	ListClass(unsigned id, int x, int y, int width, int height, unsigned flags, SHPStruct * upShape,
		SHPStruct * downShape);
	// (?) The copy (its only caller, 0x4B53E0, copies a list it is given):
	// the control copied (ControlClass's copy, 0x48E570), every field
	// copied, the item list through VectorClass's operator= (0x4B5830,
	// then Count and the increment), the two buttons and the slider
	// copied (their copies in line, the slider's through GaugeClass's,
	// 0x5581A0), then the three made the copy's peers (slot 33). The
	// items themselves are shared, not copied. Named by behavior.
	ListClass(ListClass & other);
	// Slot 0: the scroll bar taken away (DisableScrollBar in line) when it
	// is shown, then the members' and the gadget's destructors.
	~ListClass() override;

	// Slots 3 to 5 (+0x0C, +0x10, +0x14): with the scroll bar shown, the
	// slider and the buttons join `other`'s list as well. Add and AddHead
	// move them first (slider, down, up) and answer LinkClass's; AddTail
	// moves the list first (then up, down, slider) and answers the head
	// of the list (slot 6). LinkClass's Add and AddHead remove the list
	// through slot 9 first, which takes the scroll bar out again, so only
	// AddTail leaves it linked (kept as found).
	LinkClass * Add(LinkClass & other) override;
	LinkClass * AddTail(LinkClass & other) override;
	LinkClass * AddHead(LinkClass & other) override;
	// Slot 9 (+0x24): with the scroll bar, the slider and the buttons
	// leave the list first (slider, down, up); then GadgetClass's.
	LinkClass * Remove() override;
	// Slot 18 (+0x48): the buttons and the slider (when shown) too.
	void MarkRedraw() override;
	// Slot 19 (+0x4C): a left release on the up button steps the view up
	// (slot 49, true), on the down button down; any event from the slider
	// moves the view to the slider's value (slot 48).
	void PeerToPeer(unsigned flags, unsigned * key, GadgetClass * sendTo) override;
	// Slot 25 (+0x64): moves the scroll bar for a list at (x, y): the
	// buttons and the slider are placed against its right edge. Quirk:
	// the list's own X and Y are not changed.
	void SetPosition(int x, int y) override;
	// Slot 27 (+0x6C): when GadgetClass's Draw says so, with the cursor
	// hidden over the rectangle (WWMouseClass slot 8): a box of style 4,
	// filled, then the lines in view (slot 50) one line height apart, one
	// pixel inside, the selected one marked; the cursor shown (slot 9).
	bool Draw(bool forced) override;
	// Slot 31 (+0x7C): a left release is swallowed (`*key` cleared,
	// ControlClass's action without the release bit, true). A key: up
	// arrow (0x26) and down arrow (0x28) move the selection (slot 41,
	// `*key` cleared); other keys go on without the keyboard bit. A press
	// (or anything else) selects the line under the mouse. ControlClass's
	// action follows, with modifier 0.
	bool Action(unsigned flags, unsigned * key, KeyModifier modifier) override;

	// Slot 34 (+0x88): appends `text` (nothing for null); a redraw, the
	// scroll bar shown once the lines do not fit, the slider's maximum
	// the count. Answers the count less one.
	virtual int AddItem(WideChar const * text);
	// Slot 35 (+0x8C): shows the scroll bar (false when it is shown):
	// the list is narrowed by the slider's width; the buttons and the
	// slider are peered to the list, added after it and redrawn; the
	// slider's maximum, thumb and value set from the count, the lines in
	// view and the top line.
	virtual bool EnableScrollBar();
	// Slot 36 (+0x90): with the scroll bar shown, the slider stepped by
	// one (its slot 44, up for `up`); when it moved, the top line follows
	// it and a redraw. The same body as Step (slot 49).
	virtual void Bump(bool up);
	// Slot 37 (+0x94).
	virtual int GetCount();
	// Slot 38 (+0x98).
	virtual int GetCurrentIndex();
	// Slot 39 (+0x9C): the selected line, null when the selection is at
	// or past the count.
	virtual WideChar const * GetCurrentItem();
	// Slot 40 (+0xA0): line `index` (at most the last), null for an empty
	// list.
	virtual WideChar const * GetItem(int index);
	// Slot 41 (+0xA4): selects the line `step` away (slot 46); answers
	// the line selected before.
	virtual int StepSelectedIndex(int step);
	// Slot 42 (+0xA8): (?) removes line `index` (nothing when out of
	// range); the scroll bar hidden once the lines fit, its maximum the
	// count; a selection or top line at or past the count moves up one
	// (not below 0), the slider stepped up with it. YRpp names slot 42
	// RemoveItem(const char *); by behavior it removes by index.
	virtual void RemoveItemAt(int index);
	// Slot 43 (+0xAC): (?) removes the line that is `text` (the same
	// pointer; nothing for null). YRpp names slot 43 RemoveItemAt(int).
	virtual void RemoveItem(WideChar const * text);
	// Slot 44 (+0xB0): hides the scroll bar (false when it is hidden): the
	// list widened by the slider's width, the slider and the buttons out
	// of the list, a redraw.
	virtual bool DisableScrollBar();
	// Slot 45 (+0xB4): (?) selects the first line equal to `text` ignoring
	// case (_wcsicmp; nothing for null or no match). YRpp names slot 45
	// SetSelectedIndex(int).
	virtual void SetSelectedItem(WideChar const * text);
	// Slot 46 (+0xB8): (?) selects line `index` and brings it into view
	// (slot 48); an index out of range selects line 0 (no redraw). YRpp
	// names slot 46 SetSelectedItem(const char *).
	virtual void SetSelectedIndex(int index);
	// Slot 47 (+0xBC): the tab stops handed to the text printer.
	virtual void SetTabs(unsigned const * tabs);
	// Slot 48 (+0xC0): the top line, kept within 0 and the count less the
	// lines in view (not below 0); true and a redraw (and the slider's
	// value) when it changed.
	virtual bool SetViewIndex(int index);
	// Slot 49 (+0xC4): the same body as Bump (slot 36).
	virtual void Step(bool up);
	// Slot 50 (+0xC8): line `index` at (x, y), `width` wide: a selected
	// line on a bar of the gadget scheme's shade +0x31C (style 0x2000),
	// another in style 0x1000 unless the style has 0x4000; printed in the
	// gadget scheme with the tab stops (Tabbed_Text_Print_Wide) on
	// DSurface::Temp.
	virtual void DrawEntry(int index, int x, int y, int width, bool selected);

	// (?) Every line removed and freed: while the count (slot 37) is not
	// 0, line 0 (slot 40) is removed by its text (slot 43) and freed
	// (operator delete, 0x7C8B3D); then a redraw (slot 18). No caller in
	// the executable (0x5DAC80); named by behavior.
	void Delete_All_Items();

	unsigned TextFlags = 0;                      // +0x2C  YRpp TextPrintType
	unsigned const * Tabs = nullptr;             // +0x30  YRpp: void *
	// The lines (the executable's instantiation is DynamicVectorClass<
	// unsigned short const *>, vtable 0x7ED1DC).
	DynamicVectorClass<WideChar const *> List;   // +0x34
	int LineHeight = 0;                          // +0x4C
	int LineCount = 0;                           // +0x50  lines in view
	bool IsScrollActive = false;                 // +0x54
	ShapeButtonClass UpButton;                   // +0x58
	ShapeButtonClass DownButton;                 // +0xB8
	SliderClass Scroller;                        // +0x118
	int SelectedIndex = 0;                       // +0x16C
	int CurrentTopIndex = 0;                     // +0x170
};
