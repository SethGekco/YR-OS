#pragma once

#include "abstracttype/abstracttypeclass.h"

// A campaign entry from battle.ini (YRpp CampaignClass.h). Only the type
// array lookup is converted so far (MERGE: idxCD, Scenario, FinalMovie,
// Description).
class CampaignClass : public AbstractTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::Campaign; }

	// The index in CampaignClass::Array of the campaign with this ID
	// (case-insensitive), or -1. Unlike the other type lookups this one
	// has no null test; a null ID is treated as "not found" here.
	static int FindIndex(char const * id);

	// All campaigns: Items and Count of the DynamicVectorClass<CampaignClass*>
	// at 0xA83CF8 (MERGE when the vector itself exists).
	static CampaignClass ** ArrayItems; // 0xA83CFC
	static int ArrayCount;              // 0xA83D08
};
