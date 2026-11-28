#pragma once

// (?) SHPReference::Clear_All with a stamp: every reference whose word at
// +0x20 (SHPReference::unknown_20, which nothing but the constructor
// writes: 0) is at most `stamp` (compared unsigned) and that holds a
// loaded shape has it unloaded (Unload's steps, inline: the shape
// destroyed and freed, Data and Loaded cleared), the list kept; then the
// scratch block of GetData is destroyed as a shape and freed, and
// ScratchData, ScratchSize and ScratchIndex cleared (as Clear_All).
// A __fastcall with the stamp in ECX; nothing in the executable calls it.
// Named by behavior.
void SHP_Clear_Older(unsigned stamp);
