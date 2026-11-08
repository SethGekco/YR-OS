#pragma once

// An ore type ([Tiberiums] in rulesmd.ini). Only the field
// StorageClass::GetTotalValue reads is declared; name from YRpp's
// TiberiumClass.h. MERGE: the AbstractTypeClass base (0x98 bytes) belongs to
// the 0x401000-0x5fffff conversion.
class TiberiumClass
{
public:
	// Items of the DynamicVectorClass<TiberiumClass*> TiberiumClass::Array
	// at 0xB0F4E8 (MERGE when the vector exists); the storage code indexes it
	// by Tiberium type.
	static TiberiumClass ** ArrayItems;  // 0xB0F4EC

	int Value;  // +0xB8 credits per unit of ore
};
