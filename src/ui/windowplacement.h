#pragma once

#include "platform/systemcall.h"
#include <cstdint>

class INIClass;

// The window placement helpers of the dialog support code (wave 26,
// w26b12): the code that saves and restores a dialog's place and its
// list and tree views' state in an INI (0x7768F0 to 0x776CD0, w26b13), and
// Key_Name, which nothing calls. No caller in the executable reaches them.
// Named by behavior.
namespace WindowPlacement {

// (?) The section Restore and Save hand their children's callbacks
// (0xB73098). Named by behavior.
extern char const * Section; // 0xB73098

// (?) `window`'s place read from `ini`'s `section` (a __fastcall:
// `section` ECX, `window` EDX, `ini` on the stack; nothing for a null
// window): X and Y (ReadInteger, the window's rectangle's corner the
// default), pulled back so the window fits the screen (GetSystemMetrics 0
// and 1) and not past its top left corner, the window moved there
// (SetWindowPos, no size, no Z order: 5); then Section is `section` and
// each child (EnumChildWindows) restored by Restore_Child with `ini`.
void Restore(char const * section, void * window, INIClass * ini);

// (?) Restore's EnumChildWindows callback (0x7768F0, __stdcall; `param`
// the INIClass): a tree view (class SysTreeView32) has each root item
// (TVGN_ROOT, then TVGN_NEXT) expanded or collapsed (TVM_EXPAND 2 or 1)
// by the bool "TV<n>" (n from 1, default false); a list view
// (SysListView32, a non-null window) has its columns 0 to 9 set to the
// integer "LV<n>" (the column's width the default) when it is below 1,000
// (unsigned: a negative one is not set; LVM_SETCOLUMNWIDTH with its low
// word). Always 1.
int OPENYR_CALLBACK Restore_Child(void * child, std::intptr_t param);

// (?) `window`'s place written to `ini`'s `section` (a __fastcall like
// Restore; nothing for a null window): X and Y, its rectangle's corner
// (WriteInteger, decimal); then Section is `section` and each child saved
// by Save_Child.
void Save(char const * section, void * window, INIClass * ini);

// (?) Save's EnumChildWindows callback (0x776B40, __stdcall; `param` the
// INIClass): a tree view's root items' expanded states (TVM_GETITEMA,
// TVIF_STATE | TVIF_HANDLE, TVIS_EXPANDED) written as the bools "TV<n>"
// (n from 1; nothing for an item the tree does not answer); a list view's
// columns 0 to 9 written as the integers "LV<n>" when below 1,000
// (unsigned). Always 1.
int OPENYR_CALLBACK Save_Child(void * child, std::intptr_t param);

// (?) The key buffer (0xB73060, 32 bytes before the next global; here
// room for wsprintfA's 1,024 characters, see Key_Name).
extern char KeyBuffer[0x401];

// (?) `prefix` and `number` as "%s%d", or `number` alone ("%d") for a
// null prefix (0x776D40, `prefix` ECX, `number` EDX), written to
// KeyBuffer (wsprintfA), which is the answer. A text past 31 characters
// overruns the executable's 32 bytes (FIX WindowKeyNameBound stops there).
char * Key_Name(char const * prefix, int number);

} // namespace WindowPlacement
