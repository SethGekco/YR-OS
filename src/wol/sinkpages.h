#pragma once

// The chat sink's page answers (wave 24w, wol/sinkpages.cpp): OnPaged and
// OnPagedUnicode, and the pager name they hand the page reply line.
#include "platform/systemcall.h"
#include "runtime/wstring.h"

#include <cstdint>

namespace WOL {

// (?) The name of a pager in a chat output list box (`list`): from the
// selected line (LB_GETCURSEL; the first when none is selected) down, the
// first line (Get_List_Item_Wide_Text) that starts with '(' and has a ')'
// gives what stands between them, every '(' taken out
// (WideWstring::ResizeToChar, RemoveCharacter) and narrowed
// (Wstring::FromWide); the count of lines (LB_GETCOUNT) is asked again
// each step. With none, a copy of the selected buddy's name
// (InitialValues::g_b76e24). The page lines are "(name) text"
// (OnPaged's). A __fastcall (the result object in ECX, `list` in EDX).
// Named by behavior.
Wstring Selected_Pager_Name(void * list);

// (?) The page reply dialog's procedure (0x79DB50, a __stdcall DLGPROC
// outside the ledger, read from the disassembly; OnPaged and
// OnPagedUnicode open dialog 0x11E with it when no dialog on the stack has
// a chat output, and the buddy list's page button runs it modally).
// UI::StandardWndProc first, its answer when not 0. WM_DESTROY 0; WM_PAINT
// the owner-draw paint and pending fade-out, the window validated (1);
// WM_ERASEBKGND and WM_DRAWITEM (OwnerDraw::DrawItem) 1. 0x497 sets the
// dialog up: the line box (0x540) limited to 120 characters and emptied
// (0x4B2), the send button 0x5C2 disabled, the reply line 0x718 given the
// pager's name (0x4B4; Selected_Pager_Name of the chat output 0x53F) and
// the mouse released (WWMouseClass slot 5) when there is one; 0.
// WM_COMMAND: the chat output's selection changed names the pager the
// same way; the line box's EN_CHANGE enables 0x5C2 only for a line, its
// 0x400 reads the line and cuts its breaks (L"\n\r") for nothing (quirk
// kept), its 0x501 does the same and clicks 0x5C2 (BM_CLICK) when a line
// is left; 0x5C2 takes the line (the box emptied) and, with a pager and a
// line, pages the line to him (the chat object's RequestUnicodePage with a
// zeroed user of the pager's name, strcpy unbounded: see FIX
// PageReplyNameBound) and shows it in the chat output as "[me] line"
// (colour 0xF0F0), then disables the button and repaints the box; close
// (0x686) ends the dialog with 0x5C2. Everything else 0. Named by
// behavior.
std::intptr_t OPENYR_CALLBACK Page_Reply_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The page dialog for the buddy chosen (0x79D720, a dialog procedure
// no code refers to): the standard procedure first (UI::StandardWndProc,
// its answer when not 0); WM_PAINT, WM_ERASEBKGND and WM_DRAWITEM as
// Page_Reply_Proc's. The start message 0x497 limits the line box (0x540)
// to 0x78 characters and empties it, disables the send button (0x5C2) and
// shows the chosen buddy (InitialValues::g_b76e24) in 0x712 (0x4B4).
// WM_COMMAND: the line box's EN_CHANGE enables 0x5C2 only for a line, its
// 0x400 reads the line and cuts its breaks for nothing (quirk kept), its
// 0x501 clicks 0x5C2 (BM_CLICK) with a line or without; 0x5C2 takes the
// line (the box emptied) and, with a line, pages it to the chosen buddy
// (RequestUnicodePage with a zeroed user of that name, strcpy unbounded:
// see FIX BuddyPageNameBound), then repaints the box and ends the dialog
// with 0x5C2; close (0x686) ends it with 0x686. Everything else 0. Named
// by behavior.
std::intptr_t OPENYR_CALLBACK Buddy_Page_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

} // namespace WOL
