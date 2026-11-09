#include "terrain/veinholemonsterclass.h"

#include "types/technotypeclass.h"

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

// gamemd 0x74F2D0 VeinholeMonsterClass::GetClassID(ClassID *) const
long VeinholeMonsterClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x5192D06A, 0x11D2C632, 0x60000BB9, 0xED09C808.
	*id = ClassID{0x5192D06A, 0xC632, 0x11D2, {0xB9, 0x0B, 0x00, 0x60, 0x08, 0xC8, 0x09, 0xED}};
	return 0;
}
