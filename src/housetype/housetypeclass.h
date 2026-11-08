#pragma once

#include "abstracttype/abstracttypeclass.h"

// A country (YRpp HouseTypeClass): an AbstractTypeClass followed by the
// side, colour and multiplayer keys. Only the field the converted functions
// touch is declared: the index the executable compares in
// HouseClass::FindByCountryIndex. YRpp lists ArrayIndex and ArrayIndex2
// next to each other here; +0xB8 is the one the executable reads. The INI
// constructor is not converted yet (MERGE); the default constructor is the
// loading path (see AbstractTypeClass()).
class HouseTypeClass : public AbstractTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::HouseType; }

	int ArrayIndex = -1; // +0xB8
};
