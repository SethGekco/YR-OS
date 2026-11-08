#pragma once

#include "abstract/abstractclass.h"

class TagTypeClass;
class TriggerClass;

// A live tag: the link between map objects and a chain of triggers, an
// AbstractClass (0x24 bytes) followed by its type and the chain's head.
// Names from YRpp's TagClass.h; only the fields the converted methods touch
// are declared. Converted from gamemd 0x6E5380 / 0x6E57C0 / 0x6E5850 /
// 0x6E55C0 / 0x6E55D0 / 0x6E5230. DeleteAll (0x6E5570) waits for the
// destructor (it deletes Array[0] until the array is empty). The
// constructor (0x6E4DE0) is not converted yet; the default constructor here
// is the loading path.
class TagClass : public AbstractClass
{
public:
	// Vtable-only in the executable; AbstractType::Tag is 44.
	AbstractType WhatAmI() const override { return static_cast<AbstractType>(44); }

	// Items and Count of the DynamicVectorClass<TagClass*> TagClass::Array at
	// 0xB0E720 (MERGE when the vector exists).
	static TagClass ** ArrayItems;  // 0xB0E724
	static int ArrayCount;          // 0xB0E730

	// Whether `trigger` is in this tag's chain.
	bool ContainsTrigger(TriggerClass const * trigger) const;

	// Whether one of the chained triggers has a type with MustTransfer set.
	bool ShouldReplace() const;

	// Whether no other tag in the array has the same type. Array entries are
	// dereferenced without a null check, as in the original.
	bool IsOnlyInstanceOfType() const;

	// Pushes `trigger` in front of the chain (the original writes through a
	// null trigger; here it is ignored).
	void AddTrigger(TriggerClass * trigger);

	// Unlinks `trigger` from the chain; false when absent or null.
	bool RemoveTrigger(TriggerClass * trigger);

	// Marks the tag destroyed and queues it in DestroyedObjects (when the
	// vector takes it).
	void Destroy();

	TagTypeClass * Type = nullptr;          // +0x24
	TriggerClass * FirstTrigger = nullptr;  // +0x28
	int InstanceCount = 0;                  // +0x2C  objects and cells this tag is attached to
	bool Destroyed = false;                 // +0x34
};
