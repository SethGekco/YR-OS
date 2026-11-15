#pragma once

#include "core/basicstructures.h"

// (?) Copies a foundation list (cell offsets ended by (0x7FFF, 0x7FFF)) of
// at most `count` cells, up to and including its terminator; a list that
// does not end within `count` cells is cut by writing the terminator over
// the last cell copied. Nothing for a null source or destination. A
// __fastcall (source in ECX, count in EDX); MapClass::AddContentAt and
// RemoveContentAt call it. Named by behavior.
void Copy_Foundation(CellStruct const * source, int count, CellStruct * destination);
