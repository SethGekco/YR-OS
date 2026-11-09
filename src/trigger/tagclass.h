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
	// gamemd 0x6E58A0 TagClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Tag; }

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

	// Whether the first trigger's chain has the event or action (through
	// TriggerClass); false without a type (the first trigger itself is not
	// checked, quirk kept: a tag with a type but no trigger reads through
	// null in the original, here it answers false).
	bool HasCrossesVerticalLineEvent() const;
	bool HasCrossesHorizontalLineEvent() const;
	bool HasZoneEntryByEvent() const;
	bool HasAllowWinAction() const;

	// Tells the first trigger's chain that global (local) variable
	// `variable` changed (TriggerClass::NotifyGlobalChanged). The original
	// calls through a null first trigger; here a tag without one does
	// nothing.
	void GlobalChanged(int variable);
	void LocalChanged(int variable);

	// The same for every tag in the array (statics; the variable is in ECX
	// in the executable).
	static void NotifyGlobalChanged(int variable);
	static void NotifyLocalChanged(int variable);

	TagTypeClass * Type = nullptr;          // +0x24
	TriggerClass * FirstTrigger = nullptr;  // +0x28
	int InstanceCount = 0;                  // +0x2C  objects and cells this tag is attached to
	bool Destroyed = false;                 // +0x34
};
