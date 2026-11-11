#pragma once

#include "abstracttype/abstracttypeclass.h"
#include "runtime/vectorclass.h"

struct IStream;

class TechnoTypeClass;

// One line of a task force: how many of which type (YRpp
// TaskForceEntryStruct).
struct TaskForceEntryStruct
{
	int Amount;              // +0x00
	TechnoTypeClass * Type;  // +0x04
};

// The units a team is made of ([TaskForces] of a map or the AI INI): an
// AbstractTypeClass followed by the group and the member table. Only the
// field TeamTypeClass::GetGroup reads is declared; names from YRpp's
// TaskForceClass.h. The INI constructor is not converted yet (MERGE); the
// default constructor is the loading path (see AbstractTypeClass()).
class TaskForceClass : public AbstractTypeClass
{
public:
	// Slot 6 (+0x18): AbstractClass's part (Internal_Save); any answer
	// that is not a failure becomes 0 (S_OK). (No class of the chain
	// packs fields of its own yet: MERGE.)
	long Save(IStream * stream, int clearDirty) override;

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
	bool IsGlobal = false;                // +0xA0
	TaskForceEntryStruct Entries[6] = {}; // +0xA4
};
