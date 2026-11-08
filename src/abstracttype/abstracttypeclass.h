#pragma once

#include "abstract/abstractclass.h"

// The base of every *TypeClass read from the INIs (YRpp AbstractTypeClass.h):
// an AbstractClass with the type's INI section name. Only the field the
// converted functions read is declared (MERGE: UINameLabel, UIName, Name
// and the LoadFromINI/SaveToINI virtuals).
class AbstractTypeClass : public AbstractClass
{
public:
	char ID[0x18] = {}; // +0x24  the INI section name
};
