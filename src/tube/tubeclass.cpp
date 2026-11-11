#include "tube/tubeclass.h"

#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "map/mapclass.h"
#include "runtime/crc.h"

DynamicVectorClass<TubeClass *> & TubeClass::Array = InitialValues::TubeClass_Array; // 0x8B4138
TubeClass **& TubeClass::ArrayItems = InitialValues::TubeClass_Array.Items;
int & TubeClass::ArrayCount = InitialValues::TubeClass_Array.Count;

// gamemd 0x727FD0 TubeClass::TubeClass(CellStruct const *, int)
TubeClass::TubeClass(CellStruct const * cell, int exitFace)
	: EnterCell(*cell)
	, ExitCell(*cell)
	, ExitFace(exitFace)
{
	Create_ID();
	for (int i = 0; i < 100; ++i) {
		Faces[i] = -1;
	}
	TubeClass * const self = this;
	Array.AddItem(self);
	if (cell->X != 0 || cell->Y != 0) {
		// The index is searched for (the vector's own search, inlined):
		// -1 when the array could not grow.
		MapClass::Instance.GetCellAt(*cell)->TubeIndex = static_cast<short>(Array.FindItemIndex(self));
	}
}

// gamemd 0x728710 TubeClass::~TubeClass() (deleting)
TubeClass::~TubeClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true);
	TubeClass * const self = this;
	CellClass * const cell = MapClass::Instance.GetCellAt(EnterCell);
	if (cell != nullptr) {
		if (cell->TubeIndex == Array.FindItemIndex(self)) {
			cell->TubeIndex = -1;
		}
	}
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
}

// gamemd 0x7286D0 TubeClass::GetClassID(CLSID *) const
long TubeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 0B4CA41C, 11D1B3A7, 600057B4, 79A9C697.
	*id = ClassID{0x0B4CA41Cu, 0xB3A7, 0x11D1, {0xB4, 0x57, 0x00, 0x60, 0x97, 0xC6, 0xA9, 0x79}};
	return 0;
}

// gamemd 0x728630 TubeClass::ComputeCRC(CRCEngine &) const
void TubeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
	crc(EnterCell.X);
	crc(EnterCell.Y);
	crc(ExitCell.X);
	crc(ExitCell.Y);
	crc(ExitFace);
	for (int i = 0; i < 100; ++i) {
		crc(Faces[i]);
	}
	crc(FaceCount);
}
