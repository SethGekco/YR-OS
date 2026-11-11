#include "foggedobject/foggedobjectclass.h"

#include "types/objecttypeclass.h"

// gamemd 0x4D27D0 FoggedObjectClass::GetClassID(CLSID *) const
long FoggedObjectClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 1C470B0E, 11D269D7, 6000F2B8, ED09C808.
	*id = ClassID{0x1C470B0Eu, 0x69D7, 0x11D2, {0xB8, 0xF2, 0x00, 0x60, 0x08, 0xC8, 0x09, 0xED}};
	return 0;
}

// gamemd 0x4D2790 FoggedObjectClass::GetFoundationData() const (?)
CellStruct * FoggedObjectClass::GetFoundationData() const
{
	if (CoveredType != AbstractType::Building) {
		return nullptr;
	}
	// The original reads the first record without looking at the count: a
	// fogged building without a picture reads through a null or stale
	// array there. No picture answers no foundation here.
	if (DrawRecords.Count <= 0 || DrawRecords.Items == nullptr) {
		return nullptr;
	}
	return DrawRecords.Items[0].Type->GetFoundationData(false); // slot 36
}
