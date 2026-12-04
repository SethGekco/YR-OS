#pragma once

#include "ui/listclass.h"

// A list box whose lines carry a check mark the mouse toggles (YRpp
// CheckListClass.h; vtable 0x7E4F84, ListClass's 51 slots; 0x178 bytes).
// The list holds Entry pointers where ListClass holds texts; the check
// list owns them. Wave 14a, dialog pass.
class CheckListClass : public ListClass
{
public:
	// (?) One line: its text (not owned) and whether it is checked (8
	// bytes). Named by behavior.
	struct Entry
	{
		WideChar const * Text = nullptr; // +0x0
		bool Checked = false;            // +0x4
	};

	// ListClass's construction, not read-only.
	CheckListClass(unsigned id, int x, int y, int width, int height, unsigned flags, SHPStruct * upShape,
		SHPStruct * downShape);
	// Slot 0: every line removed from the front and its entry deleted,
	// then ListClass's destructor.
	~CheckListClass() override;

	// Slot 31 (+0x7C): nothing (false) when read-only. Otherwise
	// ListClass's action; on a left press the selected line's check mark
	// flips (a redraw, slot 18). Answers ListClass's answer.
	bool Action(unsigned flags, unsigned * key, KeyModifier modifier) override;
	// Slot 34 (+0x88): a new unchecked entry for `text` (ListClass's
	// AddItem of a null pointer when the entry cannot be allocated).
	int AddItem(WideChar const * text) override;
	// Slots 39 and 40 (+0x9C, +0xA0): the entry's text, null without one.
	WideChar const * GetCurrentItem() override;
	WideChar const * GetItem(int index) override;
	// Slot 42 (+0xA8): ListClass's (the entry is not deleted).
	void RemoveItemAt(int index) override;
	// Slot 43 (+0xAC): the first line whose text is `text` ignoring case
	// (_wcsicmp) is removed and its entry deleted.
	void RemoveItem(WideChar const * text) override;
	// Slot 45 (+0xB4): selects the first line whose text is `text`
	// ignoring case (slot 46).
	void SetSelectedItem(WideChar const * text) override;
	// Slot 46 (+0xB8): ListClass's.
	void SetSelectedIndex(int index) override;
	// Slot 50 (+0xC8): for a line within the count (slot 37): its text
	// after a check mark (character 3, else a space) and a space, then
	// drawn as ListClass draws its lines.
	void DrawEntry(int index, int x, int y, int width, bool selected) override;

	// (?) Line `index` (ListClass's GetItem: at most the last, nothing for
	// an empty list) checked or not; a redraw (slot 18) only when the mark
	// changes. No caller in the executable. Named by behavior.
	void SetChecked(int index, bool checked);
	// (?) Whether line `index` (as SetChecked finds it) is checked; false
	// without one. No caller in the executable. Named by behavior.
	bool IsChecked(int index);

	bool IsReadOnly = false; // +0x174
};
