#pragma once

#include "runtime/structures.h"
#include "ui/tooltipmanager.h"

// The game's tool tip manager (YRpp CCToolTip.h; vtable 0x7F74C4,
// ToolTipManager's six slots, five bodies of its own): tips are placed
// within the tactical view or the sidebar, whichever the tip's rectangle
// starts in, and drawn as text in a box on the composite or the sidebar
// surface. Wave 13a, surface pass. ToolTipManager::GameInstance (0x887368)
// is YRpp's CCToolTip::Instance.
class CCToolTip : public ToolTipManager
{
public:
	// Kept for tests: value-initialize it (`CCToolTip tips{}`).
	CCToolTip() = default;

	// The game's (in line in the main window procedure 0x7775C0, at
	// WM_CREATE; wave 24a): ToolTipManager's for `window` (0x724000), then
	// Delay 7. Modelling: FullRedraw starts false (the executable leaves
	// the heap's byte).
	explicit CCToolTip(void * window) : ToolTipManager(window)
	{
		Delay = 7; // +0x264
	}

	// Slot 0 (0x7784A0) is not claimed: all it does is the base's
	// destructor body (0x7240B0, not converted; ToolTipManager's MERGE
	// note), then the delete.
	~CCToolTip() override = default;

	// Slot 1 (+0x04): false while the cursor is hidden (the mouse's
	// reference count, slot 10, below 0). Otherwise the area is the
	// sidebar when the tip starts within it (DSurface::SidebarBounds, the
	// sidebar on the left: GameOptionsClass::Instance.SidebarMode 0; on the
	// right: past the view's right edge), which also sets SidebarDirty,
	// else the view (DSurface::ViewBounds). The box grows to the text
	// measured in BitFont::Instance at the area's width (plus 4 by 3), and
	// once more at the width less 4 when it reaches the area's width. A tip
	// with Unknown_18 set is placed beside its gadget's rectangle (5 pixels
	// in, on the side towards the area's middle), not left of or above the
	// area; any other is moved left to end within the area and 16 below
	// the mouse, or above it (by its height and 16) when that would pass
	// the area's bottom. True.
	bool Update(ToolTipManagerData & from) override;

	// Slot 2 (+0x08): a tip over the sidebar (by its left edge, as Update
	// picks the area, except that with the sidebar on the right one exactly
	// at the view's right edge counts) sets SidebarDirty and
	// SidebarClass::CameosChanged; then MapClass::RedrawSidebar(0) and
	// ToolTipManager's MarkToRedraw.
	void MarkToRedraw(ToolTipManagerData & from) override;

	// Slot 3 (+0x0C): FullRedraw = `onSidebar`, then ToolTipManager's Draw
	// with the flag's opposite.
	void Draw(bool onSidebar) override;

	// Slot 4 (+0x10): the tip's surface: DSurface::Composite for a tip
	// within the view (with the sidebar on the left its X made relative to
	// the sidebar's right edge), else, only on a FullRedraw, the sidebar
	// surface (DSurface::Sidebar, X relative to the view's right edge with
	// the sidebar on the right; SidebarClass::ActiveStripChanged set) for
	// a tip wholly on that side; otherwise nothing. The text is measured
	// in BitFont::Instance at the surface's width, the box (8 wider and 4
	// higher than the text, moved left to end within the surface) filled
	// with 0 and outlined (slot 22) in ToolTipTextColor, and the text drawn
	// in it (BitText::DrawText, 4 in and 2 down) with the font's bounds set
	// to the box, field_41 set and the colour set.
	void DrawText(ToolTipManagerData & from) override;

	// Slot 5 (+0x14): null while the cursor is hidden; otherwise the map's
	// text for gadget `id` (DisplayClass's GetToolTip on the map object).
	WideChar const * GetToolTipText(unsigned id) override;

	// YRpp's: the colour of the box's outline and text (0xB0FA1C, a
	// 3-byte RGBClass there; set elsewhere, not converted).
	static ColorStruct ToolTipTextColor;

	// (?) A sidebar flag set when a tip over the sidebar is placed or taken
	// away (the byte at 0x884B8E, beside SidebarClass::CameosChanged at
	// 0x884B8F; also set by 0x4571E0, 0x63FEA0 and 0x6A8B30). Named by
	// behavior. MERGE: SidebarClass's, when its owner declares it.
	static bool SidebarDirty;

	bool FullRedraw = false; // +0x260  YRpp's name
	int Delay = 0;           // +0x264  YRpp's name; not read here
};
