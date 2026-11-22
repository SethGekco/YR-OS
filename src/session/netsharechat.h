#pragma once

#include "core/basicstructures.h"

#include <cstdint>

// The network dialogs' chat output (wave 20a, WOL pass): text added to the
// owner-drawn list boxes of the lobby, host and guest dialogs. The
// executable keeps it with the netshare.cpp code. Names by behavior
// (YRpp names none of them).
namespace NetShare {

// (?) The line buffer List_Add_Line copies into (0xAC029C, 512
// characters, zeroed before each use).
extern WideChar ListLineText[512]; // 0xAC029C

// (?) The first `count` characters of `text` (wcsncpy into ListLineText,
// cut at the first carriage return, else at the first line feed) added to
// the owner-drawn list box `list`: the box's redraw is switched off
// (message 0x49D, lParam 1; the old setting kept), the top item
// (LB_GETTOPINDEX), the item count (LB_GETCOUNT) and the top item's height
// (LB_GETITEMHEIGHT) are asked, the box's rectangle is taken
// (GetWindowRect); with more than 500 items the first is deleted
// (LB_DELETESTRING 0) and counted out; the line is added (message 0x4CD
// with the text) and given colour `color` unless it is -1 (message 0x498
// with the new item's index); when the items from the top one on all fitted
// in the box before (count - top <= the box's height / the item height) the
// box is scrolled to the old count (LB_SETTOPINDEX); the redraw setting is
// put back (0x49D). A __fastcall (`list` in ECX, `text` in EDX).
void List_Add_Line(void * list, WideChar const * text, int count, int color);

// (?) `text` added to the owner-drawn list box `list` in colour `color`,
// broken into lines that fit the box (List_Add_Line for each): a line
// ends after the first line feed, or earlier, at a blank (a character that
// is not iswgraph), where the text is wider than the box's width
// (GetDisplayRect) less a margin of 18 pixels (1 when the box answers
// message 0x4A0) and 4, measured with the game's font (BitFont::Instance,
// GetTextDimension). While a line is too wide it is shortened by 10
// characters at a time when its width is more than twice the room, else by
// 1, and then cut at the last blank before that length; the spaces (0x20)
// at the start of the rest are skipped. The box gets the device context of
// its window (GetDC; message 0x49E) while it is measured, released at the
// end (ReleaseDC). A __fastcall (`color` in ECX, `text` in EDX).
void List_Add_Text(int color, WideChar const * text, void * list);

// (?) A line formatted from `format` and the arguments behind it
// (vswprintf into 1,024 characters) added (List_Add_Text) in colour `color`
// to the chat output, control 0x53F (the lobby's, host's and guest's
// "EditOutput"), of the top dialog that has one: the dialog stack is walked
// down from the top dialog (UI::GetTopDialog, UI::GetDialogBelow); nothing
// without a dialog or when none has the control. cdecl.
void Print_To_Chat_Output(int color, WideChar const * format, ...);

// (?) As Print_To_Chat_Output, to control 0x5B5.
void Print_To_Chat_Output_5B5(int color, WideChar const * format, ...);

// (?) A dot added to the chat output (control 0x53F of the top dialog that
// has one, as Print_To_Chat_Output finds it; nothing without one): the
// last line's text (Get_List_Item_Wide_Text of the last item, LB_GETCOUNT
// less one; none for an empty box), when shorter than 36 characters, is
// taken out (LB_DELETESTRING) and added again with L"." (0x831774)
// appended; a longer one is left and L"." added as a line of its own.
// Added with List_Add_Text (colour -1: none), then the box invalidated
// (InvalidateRect, the whole box, no erase). Quirk kept: an empty box gets
// LB_DELETESTRING with index -1 (it answers LB_ERR). Named by behavior.
void Add_Chat_Dot();

} // namespace NetShare
