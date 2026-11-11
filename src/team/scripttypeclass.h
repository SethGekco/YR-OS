#pragma once

#include "abstracttype/abstracttypeclass.h"
#include "runtime/vectorclass.h"

struct IStream;

// One step of a team script. Names from YRpp's ScriptTypeClass.h.
struct ScriptActionNode
{
	int Action;    // +0x00
	int Argument;  // +0x04
};

// A team script as read from the INI: an AbstractTypeClass followed by the
// action table. Only the table and its count are declared. The INI
// constructor is not converted yet (MERGE); the default constructor is the
// loading path (see AbstractTypeClass()).
class ScriptTypeClass : public AbstractTypeClass
{
public:
	// Slot 6 (+0x18): AbstractClass's part (Internal_Save); any answer
	// that is not a failure becomes 0 (S_OK). (No class of the chain
	// packs fields of its own yet: MERGE.)
	long Save(IStream * stream, int clearDirty) override;

	// gamemd 0x691F70 ScriptTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::ScriptType; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long GetClassID(ClassID * id) const override;

	// Slot 10 (+0x28): a team type has died. Every action 18 holds an index
	// into TeamTypeClass::Array as its argument: indexes above the dead
	// type's move down by one, its own index becomes 0. Nothing happens
	// when the type is not in the array. `removed` is not read.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 12 (+0x30): the object's size in bytes.
	// Slot 13 (+0x34): AbstractTypeClass's part, then the number of
	// actions in use.
	void ComputeCRC(CRCEngine & crc) const override;

	// gamemd 0x691F80 ScriptTypeClass::Size() const
	int Size() const override { return 0x234; }

	// Slot 16 (+0x40).
	// gamemd 0x691F90 ScriptTypeClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// Every script type: the DynamicVectorClass<ScriptTypeClass*> at
	// 0x8B41C8.
	static DynamicVectorClass<ScriptTypeClass *> Array;

	// A script named `id` with no actions, appended to Array (its
	// ArrayIndex found by searching it).
	explicit ScriptTypeClass(char const * id);

	// The loading path (see AbstractTypeClass()).
	ScriptTypeClass() = default;

	// The type whose ID is `id` ignoring case, or a new one; null for the
	// names "none" and "<none>".
	static ScriptTypeClass * FindOrAllocate(char const * id);

	int ArrayIndex = -1;                      // +0x98
	bool IsGlobal = false;                    // +0x9C
	int ActionsCount = 0;                     // +0xA0 actions in use (at most 50)
	ScriptActionNode ScriptActions[50] = {};  // +0xA4
};
