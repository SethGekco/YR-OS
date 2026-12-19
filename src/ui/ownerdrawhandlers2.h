#pragma once

// The owner-drawn list box, combo box, check box and group box window
// procedures (wave 25b, the second OwnerDraw fork): what
// RegisterChildControlProc subclasses those controls with (ui/ownerdraw.h,
// OwnerDraw::Handler). Each is converted from the disassembly (Ghidra lost
// the stack of the first two, whose frames are made by _alloca_probe).
// MERGE: declared here, not in ui/ownerdraw.h, while that header belongs to
// another agent of the wave.
#include "platform/systemcall.h"
#include "ui/ownerdraw.h"

#include <cstdint>

namespace OwnerDraw {

// (?) The words of a list box's element that hold pointers in the
// executable: its scroll bar (+0x0C, 1 while it is being made), the
// colours of its items (+0xE8; -1 takes PrimaryTextColor), their
// selection flags (+0xEC) and its columns (+0xF8), each array made the
// first time it is needed (operator new, 0xC bytes there), and the font
// WM_SETFONT gave it (+0x1E8, kept, never read by the list box).
// (Modelling, MERGE) Pointers do not fit the element's int words on the
// host and ui/ownerdraw.h has no members for them yet, so they are kept
// here by window: ListBoxPointersOf makes the window's entry (all null) the
// first time, ForgetListBoxPointers drops it (the list box does at
// WM_NCDESTROY, when the executable's element goes with the window). The
// references stay valid while other windows' entries are made. Named by
// behavior.
struct ListBoxPointers
{
	void * ScrollBar = nullptr;                 // +0x0C
	CountedArray<int> * Colors = nullptr;       // +0xE8
	CountedArray<int> * Selections = nullptr;   // +0xEC
	CountedArray<ListRow> * Columns = nullptr;  // +0xF8
	std::uintptr_t FontHandle = 0;              // +0x1E8
};
ListBoxPointers & ListBoxPointersOf(void * window);
void ForgetListBoxPointers(void * window);

// (?) SCROLLINFO as the owner-drawn controls fill it for SBM_SETSCROLLINFO
// (0xE9; 0x1C bytes): only Size, Mask (5, SIF_RANGE | SIF_POS), Min, Max and
// Pos are set; the scroll bar's procedure reads Max and Pos.
struct ScrollInfo
{
	unsigned Size = 0;     // +0x00
	unsigned Mask = 0;     // +0x04
	int Min = 0;           // +0x08
	int Max = 0;           // +0x0C
	unsigned Page = 0;     // +0x10 (not set: see ListBoxHandlerProc)
	int Pos = 0;           // +0x14
	int TrackPos = 0;      // +0x18 (not set)
};

// (?) DELETEITEMSTRUCT, WM_DELETEITEM's lParam: the list box reads ItemData
// (+0x10 in the executable), the item's node. Host-sized here.
struct DeleteItemStruct
{
	unsigned CtlType = 0;          // +0x00
	unsigned CtlID = 0;            // +0x04
	unsigned ItemID = 0;           // +0x08
	void * HwndItem = nullptr;     // +0x0C
	std::uintptr_t ItemData = 0;   // +0x10
};

// The owner-drawn list box (0x618D40; RegisterChildControlProc's type 4).
// Its element keeps the first item shown (+0xF0), the selected item of a
// single-selection list (+0xF4, -1 none), its scroll bar's width (+0x04)
// and the pointers of ListBoxPointers. Each item's data is a node of the
// element's list (+0x34: the item's wide text, whether it was given wide,
// and the caller's item data); the stock procedure (DialogProcs) keeps the
// items and their nodes. Every message but LB_GETCOUNT, LB_GETITEMHEIGHT
// and WM_VSCROLL first works out whether the items overflow the client
// height (inset: OwnerDraw::ControlInsetPx) and sends the scroll bar its
// range (count less the items shown) and the top item; at the end a
// scroll bar ("Scrollbar", 2 * inset + 0x12 wide) is made right of the
// list when they overflow and there is none, and destroyed (with its
// entries in DialogProcs, Dialogs, SubclassProcs) when they do not and
// there is one, unless NeedsControlImage. The messages:
// - WM_PAINT: the dimmed background and a bevelled border, then each item
//   shown from the top: its selection filled (ListSelectionFillColor) and
//   its cells drawn column by column when there are columns (kind 1 the
//   cell's label, 4 the item's text, both cut with "..." to the column;
//   2 the cell's picture, magenta transparent; 3 a 32 by 12 bar by the
//   cell's Extra: blue for below 0, green below 300, yellow below 500,
//   red), else the item's text in its colour; DisabledTextColor for a
//   disabled list; the window validated, the scroll bar repainted.
// - LB_SETSEL, LB_SELITEMRANGE, LB_GETSEL, LB_GETSELCOUNT, LB_GETSELITEMS,
//   LB_SETCURSEL, LB_GETCURSEL, LB_SETTOPINDEX, LB_GETTOPINDEX,
//   LB_GETITEMRECT: kept in the element (the flags array, +0xF4, +0xF0),
//   the parent told LBN_SELCHANGE where the selection changes
//   (LB_SELITEMRANGE answers at once: not repainted, the scroll bar left).
// - LB_GETITEMDATA, LB_SETITEMDATA (and the combo box's 0x150, 0x151): the
//   node's Value (setting it answers the node).
// - 0x4C7/0x4C8 and 0x4CC/0x4CD: a narrow or wide text inserted at wParam
//   or added (LB_INSERTSTRING or LB_ADDSTRING to the stock procedure with
//   the narrow text, then its node); 0x4B6/0x4B3 and 0x4B7/0x4B5 the item's
//   text wide or narrow, LB_GETTEXTLEN its length, 0x4CF whether it was wide;
//   0x4C4-0x4C6 and 0x4C9-0x4CB find an item from wParam by a narrow or
//   wide text (prefix, whole, whole and select; case folded).
// - 0x4A6 adds a column (lParam its x, wParam its width), 0x4A7 removes
//   one, 0x4A8 sets a cell (wParam: column x low, item high; lParam a
//   NetShare::ListCell), 0x4AD copies the cell text at a point (wParam),
//   0x498 sets an item's colour, 0x497 the item height from the font,
//   0x4E8 the item at a point (lParam), 0x4EF answers the scroll bar.
// - WM_LBUTTONDOWN selects (or toggles, LBS_MULTIPLESEL) with the click
//   sound, WM_RBUTTONDOWN clears a multiple selection, WM_LBUTTONDBLCLK
//   posts LBN_DBLCLK, WM_VSCROLL scrolls to the bar's position, WM_SETFONT
//   sets the item height, WM_DELETEITEM frees the item's node,
//   LB_DELETESTRING, LB_RESETCONTENT and WM_NCDESTROY drop the element's
//   arrays (WM_NCDESTROY the columns too), WM_SIZE moves the bar and frees
//   a picture of another size.
// The rest (and most of the above afterwards) goes to the stock procedure.
std::intptr_t OPENYR_CALLBACK ListBoxHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The text the combo box's WM_PAINT draws (0xAC18F8, 0x100
// characters; only ComboBoxHandlerProc uses it): the selected item's text,
// cut with "..." to the box. The executable's cutting can write two
// characters past its end, over AltDisabledTextColor (0xAC1AF8); the two
// characters after the 0x100 stand for that colour's two halves while it
// cuts (see FIX ComboBoxTextOverrun). Named by behavior.
extern WideChar ComboBoxText[0x100 + 2];

// The owner-drawn combo box (0x617250; RegisterChildControlProc's type 3).
// Its element keeps the open drop window (ComboDropWindow, +0xF4), the
// selection (+0xF8, -1 none), whether item colours are shown (+0xCC, a
// byte), the alternate look (+0xCD, a byte), the most rows the drop window
// shows (+0xD0, 0 for no limit), 50 item colours (+0x110, COLORREFs, -1
// none) and ComboHeightsSet (+0x1C). Items' data are nodes of the
// element's list (+0x34), as the list box's: the item's wide text, whether
// it was given wide and the caller's value; the stock procedure
// (DialogProcs) keeps the items and their nodes. A window not in Dialogs
// goes to the stock procedure. The messages:
// - WM_PAINT: the control's picture of the parent's picture under it made
//   and darkened the first time (+0xC8, CacheSurface), the dimmed
//   background and a blend over the box's top 0x18 rows, a bevelled
//   border, the drop arrow (pressed while dropped), the box blended again
//   when disabled; for a drop-down list the selected item's text
//   (ComboBoxText, cut with "..." to the client width less 0x14) on its
//   colour's fill when item colours are shown; the window validated; 0.
// - WM_LBUTTONDOWN and WM_LBUTTONDBLCLK: GUIComboOpenSound, and a click
//   right of the client width less 0x14 posts CB_SHOWDROPDOWN to open or
//   close the drop window; 0.
// - CB_SHOWDROPDOWN: wParam 0 closes the drop window (the dialog told
//   with 0x4A9, the window destroyed, its picture and entry in Dialogs
//   freed); otherwise one is made under the box ("ComboDropWin", as high
//   as the items, at most the rows of +0xD0 and the space left in the
//   parent, in whole items), put in Dialogs and SessionIpb, told 0x7E8,
//   brought up by 0x4A9, given the capture and shown; 1.
// - CB_GETCURSEL and CB_SETCURSEL keep +0xF8 (setting it gives the box the
//   item's text through 0x4B2 or 0x4B4); CB_GETITEMDATA, CB_SETITEMDATA
//   (and the list box's 0x199, 0x19A): the node's Value; 0x4BB/0x4BC and
//   0x4C1/0x4C2 a narrow or wide text inserted or added, 0x4BD/0x4C3 the
//   item's text narrow or wide, CB_GETLBTEXTLEN its length, 0x4D0 whether
//   it was wide; 0x4B8-0x4BA and 0x4BE-0x4C0 find an item from wParam by a
//   narrow or wide text (prefix, whole, prefix and select).
// - 0x497 sets the item heights from the font and clears the selection
//   and the colours; 0x498 sets an item's colour, 0x4DD shows the colours,
//   0x4DE sets the rows, 0x4F1 the alternate look; 0x4E8 asks the drop
//   window for the item at a point; 0x4DA and 0x4DB go to the parent too.
// - WM_SETFOCUS, the text messages and CB_LIMITTEXT (EM_LIMITTEXT) of a box
//   that is not a drop-down list go to its "listbox" children (the edit's
//   stand-in); its EN_CHANGE is told to the parent as CBN_EDITCHANGE.
// - WM_DESTROY closes the drop window, WM_DELETEITEM frees the node,
//   WM_ERASEBKGND answers 0.
// The rest goes to the stock procedure.
std::intptr_t OPENYR_CALLBACK ComboBoxHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

} // namespace OwnerDraw
