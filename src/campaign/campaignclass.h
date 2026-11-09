#pragma once

#include "abstracttype/abstracttypeclass.h"

class INIClass;

// A campaign entry from battle.ini (YRpp CampaignClass.h), 0x3A0 bytes:
// an AbstractTypeClass followed by the CD, the first scenario, the final
// movie and the description. The INI constructor, the list loader and the
// array lookup are converted (MERGE: LoadFromINI, the vtable at 0x7E4A28).
class CampaignClass : public AbstractTypeClass
{
public:
	// Every campaign: the DynamicVectorClass<CampaignClass*> at 0xA83CF8.
	// The constructor appends to it.
	static DynamicVectorClass<CampaignClass *> Array;

	// A campaign named `id`, no CD (-1), no scenario, no final movie (-1),
	// an empty description; appended to Array.
	explicit CampaignClass(char const * id);
	CampaignClass() = default;

	// gamemd 0x46D080 CampaignClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Campaign; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x3A0).
	// gamemd 0x46D070 CampaignClass::Size() const
	int Size() const override { return 0x3A0; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long GetClassID(ClassID * id) const override;

	// Reads [Battles] of battle.ini: each value names a campaign, found in
	// Array (case-insensitive) or made new, which then loads itself from
	// its own section (LoadFromINI through the vtable).
	static void CreateFromINIList(INIClass * ini);

	// The index in CampaignClass::Array of the campaign with this ID
	// (case-insensitive), or -1. Unlike the other type lookups this one
	// has no null test; a null ID is treated as "not found" here.
	static int FindIndex(char const * id);

	// Array's Items and Count under the names earlier conversions used
	// (references into Array).
	static CampaignClass **& ArrayItems; // 0xA83CFC
	static int & ArrayCount;             // 0xA83D08

	int idxCD = -1;                 // +0x98
	char Scenario[512] = {};        // +0x9C   the first scenario's file name
	int FinalMovie = -1;            // +0x29C
	WideChar Description[128] = {}; // +0x2A0
};
