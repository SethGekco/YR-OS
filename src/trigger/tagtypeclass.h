#pragma once

#include "abstracttype/abstracttypeclass.h"

class TriggerTypeClass;

// A map tag's definition (YRpp TagTypeClass.h): an AbstractTypeClass
// followed by the repeat kind and the chain of trigger types it fires
// (linked through TriggerTypeClass::NextTrigger). Converted from gamemd
// 0x6E5E70 (FindByNameOrID), 0x6E5DD0 / 0x6E5E00 / 0x6E62E0 / 0x6E6220 /
// 0x6E6250 / 0x6E6280 / 0x6E62B0. The INI constructor is not converted yet
// (MERGE); the default constructor is the loading path (see
// AbstractTypeClass()).
class TagTypeClass : public AbstractTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::TagType; }

	// Items and Count of the DynamicVectorClass<TagTypeClass*>
	// TagTypeClass::Array at 0xB0E780 (MERGE when the vector exists).
	static TagTypeClass ** ArrayItems;  // 0xB0E784
	static int ArrayCount;              // 0xB0E790

	// The first type whose ID or Name equals `name` ignoring case, or null
	// (also for a null name).
	static TagTypeClass * FindByNameOrID(char const * name);

	// Pushes `trigger` in front of the chain; false for null.
	bool AddTrigger(TriggerTypeClass * trigger);

	// Unlinks `trigger` from the chain; false when absent (a null trigger
	// makes the original read through it; here it is absent).
	bool RemoveTrigger(TriggerTypeClass * trigger);

	// Whether `trigger` is in the chain.
	bool ContainsTrigger(TriggerTypeClass const * trigger) const;

	// Whether one of the chained trigger types has the event or action.
	bool HasAllowWinAction() const;
	bool HasCrossesHorizontalLineEvent() const;
	bool HasCrossesVerticalLineEvent() const;
	bool HasZoneEntryByEvent() const;

	TriggerTypeClass * FirstTrigger = nullptr;  // +0xA0
};
