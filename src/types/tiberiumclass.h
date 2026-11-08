#pragma once

#include "abstracttype/abstracttypeclass.h"

// An ore type ([Tiberiums] in rulesmd.ini): an AbstractTypeClass followed
// by the ore keys. Only the field StorageClass::GetTotalValue reads is
// declared; name from YRpp's TiberiumClass.h. The INI constructor is not
// converted yet (MERGE); the default constructor is the loading path (see
// AbstractTypeClass()).
class TiberiumClass : public AbstractTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::Tiberium; }

	// Items of the DynamicVectorClass<TiberiumClass*> TiberiumClass::Array
	// at 0xB0F4E8 (MERGE when the vector exists); the storage code indexes it
	// by Tiberium type.
	static TiberiumClass ** ArrayItems;  // 0xB0F4EC

	int Value = 0;  // +0xB8 credits per unit of ore
};
