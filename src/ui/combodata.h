#pragma once

// A combo box search by item data (wave 20b, upper range). Named by
// behavior; its callers are the skirmish dialog's (0x695FD0 to 0x6969C0)
// and 0x5B4EE0, 0x5B82F0.

namespace ComboData {

// (?) The index of the first item of `combo` at or after `start` whose
// item data (CB_GETITEMDATA) is `data`; -1 when none. The count
// (CB_GETCOUNT) is asked once, first, and compared signed. A __fastcall
// (the combo in ECX, `start` in EDX, `data` on the stack).
int Find(void * combo, int start, int data);

} // namespace ComboData
