#pragma once

#include "abstracttype/abstracttypeclass.h"
#include "runtime/vectorclass.h"

struct IStream;

class TriggerTypeClass;

// A map tag's definition (YRpp TagTypeClass.h): an AbstractTypeClass
// followed by the repeat kind and the chain of trigger types it fires
// (linked through TriggerTypeClass::NextTrigger). Converted from gamemd
// 0x6E5E70 (FindByNameOrID), 0x6E5DD0 / 0x6E5E00 / 0x6E62E0 / 0x6E6220 /
// 0x6E6250 / 0x6E6280 / 0x6E62B0, the constructor 0x6E5B60 and (wave 12t)
// the destructor 0x6E5CA0, which deletes the chained trigger types and the
// tags of the type: tests keep those on the heap.
class TagTypeClass : public AbstractTypeClass
{
public:
	// Slot 5 (+0x14): AbstractClass's part (Internal_Load); then
	// AbstractTypeClass's no-init constructor runs in place (0x410960, a
	// seam) and FirstTrigger goes to the swizzle manager.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): AbstractClass's part (Internal_Save); any answer
	// that is not a failure becomes 0 (S_OK).
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 8 (+0x20): the death is announced; every chained trigger type
	// is unlinked and deleted, then every tag of this type; the type leaves
	// NotifyInvalidType and Array.
	~TagTypeClass() override;

	// Slot 25 (+0x64): the type's line of [Tags] (keyed by ID; the INI's
	// cached section forgotten first): the persistence (atoi of the first
	// field), the Name (48 characters; empty without the field) and the
	// first trigger type (TriggerTypeClass::FindOrAllocate). False without
	// the line. AbstractTypeClass's keys are not read.
	bool LoadFromINI(INIClass * ini) override;

	// Reads every tag type the keys of [Tags] name whose line is not empty
	// (FindOrAllocate, the hex value of the key handed to the swizzle
	// manager as the type's old address, then slot 25). A __fastcall with
	// the file in ECX.
	static void LoadFromINIList(INIClass * ini);

	// Not game functions: the saved-game image of the fields (see
	// AbstractClass::Pack_Image).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Every tag type: the DynamicVectorClass<TagTypeClass*> at 0xB0E780.
	// ArrayItems and ArrayCount are references into it, kept for the
	// earlier conversions and tests.
	static DynamicVectorClass<TagTypeClass *> Array;
	static TagTypeClass **& ArrayItems;  // 0xB0E784
	static int & ArrayCount;             // 0xB0E790

	// A tag type named `id` (AbstractTypeClass's constructor), repeat kind
	// 0, no trigger types; Name is the ID again (its first 48 characters).
	// ArrayIndex is Array's count before the type is appended to Array,
	// then it is appended to NotifyInvalidType (DynamicVectorClass::AddItem
	// inlined both times).
	explicit TagTypeClass(char const * id);

	// The loading path and the tests (see AbstractTypeClass()).
	TagTypeClass() = default;

	// (?) The type named `name` (case does not matter), a new one when no
	// type has that name; null for "<none>" and "none" (and when no type
	// can be made). A __fastcall with the name in ECX; the readers of the
	// map's triggers call it. Named by behavior.
	static TagTypeClass * FindOrAllocate(char const * name);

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
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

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
