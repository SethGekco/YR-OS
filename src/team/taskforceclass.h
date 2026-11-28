#pragma once

#include "abstracttype/abstracttypeclass.h"
#include "runtime/vectorclass.h"

struct IStream;
class INIClass;

class CRCEngine;
class TechnoTypeClass;

// One line of a task force: how many of which type (YRpp
// TaskForceEntryStruct).
struct TaskForceEntryStruct
{
	// Reads "amount,type" (sscanf "%d,%s"): the type is the infantry,
	// vehicle or aircraft type of that ID, looked up in that order; both
	// fields are cleared first, so an unknown type leaves none.
	void FromString(char const * text);

	// "amount,type ID" ("%d,%s") in a buffer of the executable's own
	// (0x8A37A0), rewritten by every call.
	char const * ToString() const;

	// (?) 0x4C4FC0: the entry fed into `crc`: Amount, then, when there is a
	// type, its kind (WhatAmI, slot 11) and its id (Fetch_ID, slot 4 of
	// the IRTTITypeInfo vtable at +0x04). Nothing calls it
	// (TaskForceClass::ComputeCRC leaves the entries out). Named by
	// behavior.
	void ComputeCRC(CRCEngine & crc) const;

	int Amount;              // +0x00
	TechnoTypeClass * Type;  // +0x04
};

// The units a team is made of ([TaskForces] of a map or the AI INI): an
// AbstractTypeClass followed by the group and the member table. Names from
// YRpp's TaskForceClass.h. The default constructor is the loading path
// (see AbstractTypeClass()).
class TaskForceClass : public AbstractTypeClass
{
public:
	// Slot 5 (+0x14): AbstractClass's part (Internal_Load); then
	// AbstractTypeClass's no-init constructor runs in place (0x410960, a
	// seam) and the six entries' types go to the swizzle manager.
	long Load(IStream * stream) override;

	// Slot 6 (+0x18): AbstractClass's part (Internal_Save); any answer
	// that is not a failure becomes 0 (S_OK). (AbstractTypeClass packs no
	// fields of its own yet: MERGE.)
	long Save(IStream * stream, int clearDirty) override;

	// Slot 8 (+0x20): announced as expired, out of Array, then
	// AbstractTypeClass's part.
	~TaskForceClass() override;

	// Slot 25 (+0x64): AbstractTypeClass's keys, then the entries "0" to
	// "5" of the force's section (each kept only when its type is known)
	// and Group=. False without the section.
	bool LoadFromINI(INIClass * ini) override;

	// Slot 26 (+0x68): AbstractTypeClass's keys, the entries in use as
	// "0" to "5" (the keys beyond them removed) and Group=. Always true
	// once the base wrote.
	bool SaveToINI(INIClass * ini) override;

	// Not game functions: the saved-game image of the fields (see
	// AbstractClass::Pack_Image).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// (?) The members a full team of this force has: the sum of the
	// entries' amounts. Named by behavior.
	int GetTotalAmount() const;

	// (?) The highest TechLevel of the entries' types (0 without
	// entries). Quirk: outside a campaign a type of level -1 makes the
	// answer 11 where it is met, whatever came before. Named by behavior.
	int GetTechLevel() const;

	// (?) The force whose ID (0x6E8180) or whose Name (0x6E81D0) is
	// `name`, case ignored; null for none or a null name. __fastcalls
	// with the name in ECX; nothing calls either. Named by behavior.
	static TaskForceClass * Find(char const * name);
	static TaskForceClass * FindByName(char const * name);

	// The force with the ID `id` (case does not matter), a new one when
	// none has it; null for "<none>" and "none". A __fastcall with the ID
	// in ECX.
	static TaskForceClass * FindOrAllocate(char const * id);

	// [TaskForces]: every value is the ID of a force (found or made), whose
	// old address for the swizzle manager is the ID read as hex; each
	// reads itself (slot 25) and takes `global` as IsGlobal. A __fastcall
	// with the INI in ECX and `global` in EDX.
	static void LoadFromINIList(INIClass * ini, int global);

	// The sections the list names are removed and the list emptied; then
	// every force whose IsGlobal is `global` is listed again ("0", "1",
	// ...) and writes itself (slot 26).
	static void SaveToINIList(INIClass * ini, int global);

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long GetClassID(ClassID * id) const override;

	// Slot 12 (+0x30): the object's size in bytes.
	// Slot 13 (+0x34): AbstractTypeClass's part, then Group and the number
	// of entries in use.
	void ComputeCRC(CRCEngine & crc) const override;

	// gamemd 0x6E87E0 TaskForceClass::Size() const
	int Size() const override { return 0xD4; }

	// gamemd 0x6E87D0 TaskForceClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::TaskForce; }

	// Every task force: the DynamicVectorClass<TaskForceClass*> at 0xA8E8D0.
	static DynamicVectorClass<TaskForceClass *> Array;

	// A task force named `id` with group -1 and no entries, appended to
	// Array.
	explicit TaskForceClass(char const * id);

	// The loading path (see AbstractTypeClass()).
	TaskForceClass() = default;

	int Group = -1;                       // +0x98
	int CountEntries = 0;                 // +0x9C  entries in use (at most 6)
	int IsGlobal = 0;                     // +0xA0  an int in the executable (LoadFromINIList stores EDX)
	TaskForceEntryStruct Entries[6] = {}; // +0xA4
};
