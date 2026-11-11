#pragma once

#include "abstracttype/abstracttypeclass.h"

struct IStream;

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
	// Slot 6 (+0x18): AbstractClass's part (Internal_Save); any answer
	// that is not a failure becomes 0 (S_OK). (No class of the chain
	// packs fields of its own yet: MERGE.)
	long Save(IStream * stream, int clearDirty) override;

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

	// The flags of every chained trigger type or-ed together
	// (TriggerTypeClass::GetFlags).
	unsigned GetFlags() const;

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long GetClassID(ClassID * id) const override;

	// Slot 10 (+0x28): a dead first trigger type hands the chain to the
	// next one. `removed` is not read.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 12 (+0x30): the object's size in bytes.
	// Slot 13 (+0x34): AbstractTypeClass's part, then Persistence.
	void ComputeCRC(CRCEngine & crc) const override;

	// gamemd 0x6E64A0 TagTypeClass::Size() const
	int Size() const override { return 0xA4; }

	// Slot 26 (+0x68): writes the tag's line into [Tags] of `ini`, keyed by
	// the ID: "persistence,name,first trigger's ID", or "name,<none>"
	// (without the persistence) when the chain is empty. Always true.
	bool SaveToINI(INIClass * ini) override;

	// Writes every tag type into `ini` (a __fastcall with the file in
	// ECX): first every section a value of [Tags] names is removed, then
	// [Tags] itself, then each type writes its line (slot 26).
	static void SaveToINIList(INIClass * ini);

	// Slot 16 (+0x40).
	// gamemd 0x6E64B0 TagTypeClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// gamemd 0x6E6490 TagTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::TagType; }

	// Whether one of the chained trigger types has the event or action.
	bool HasAllowWinAction() const;
	bool HasCrossesHorizontalLineEvent() const;
	bool HasCrossesVerticalLineEvent() const;
	bool HasZoneEntryByEvent() const;

	int ArrayIndex = -1;                        // +0x98
	int Persistence = 0;                        // +0x9C  YRpp TriggerPersistence
	TriggerTypeClass * FirstTrigger = nullptr;  // +0xA0
};
