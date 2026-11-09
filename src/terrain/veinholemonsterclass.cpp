#include "terrain/veinholemonsterclass.h"

VeinholeMonsterClass ** VeinholeMonsterClass::ArrayItems = nullptr;
int VeinholeMonsterClass::ArrayCount = 0;

// gamemd 0x74CD60 VeinholeMonsterClass::GetVeinholeMonsterFrom(CellStruct*)
VeinholeMonsterClass * VeinholeMonsterClass::GetVeinholeMonsterFrom(CellStruct const * cell)
{
	// Scanned from the last entry down; the entries are dereferenced
	// without a null check, as in the original.
	for (int i = ArrayCount - 1; i >= 0; --i) {
		VeinholeMonsterClass * const monster = ArrayItems[i];
		if (monster->Position.X == cell->X && monster->Position.Y == cell->Y) {
			return ArrayItems[i];
		}
	}
	return nullptr;
}
