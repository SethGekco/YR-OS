#include "target/targetclass.h"

// gamemd 0x6E6AB0 TargetClass::TargetClass(AbstractClass * item)
TargetClass::TargetClass(AbstractClass * item)
{
	if (item == nullptr) {
		m_RTTI = 0;
		m_ID = 0;
		return;
	}
	if (item->WhatAmI() == AbstractType::Cell) {
		m_RTTI = static_cast<unsigned char>(AbstractType::Cell);
		CellStruct const & cell = static_cast<CellClass *>(item)->MapCoords;
		// Both halves are read as signed shorts.
		m_ID = static_cast<int>(cell.X) + static_cast<int>(cell.Y) * 1000;
		return;
	}
	m_RTTI = static_cast<unsigned char>(AbstractType::Abstract);
	m_ID = item->Fetch_ID();
}
