#include "infantrytype/infantrytypeclass.h"

DynamicVectorClass<InfantryTypeClass *> InfantryTypeClass::Array;

// gamemd 0x523C20 InfantryTypeClass::GetFoundationData(bool) const
CellStruct * InfantryTypeClass::GetFoundationData(bool includeBib) const
{
	(void)includeBib;
	static CellStruct data[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
	return data;
}
