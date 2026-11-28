#pragma once

// The chat sink's page answers (wave 24w, wol/sinkpages.cpp): OnPaged and
// OnPagedUnicode, and the pager name they hand the page reply line.
#include "runtime/wstring.h"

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

} // namespace WOL
