#pragma once

class TagTypeClass;
class TriggerClass;

// A live tag: the link between map objects and a chain of triggers. Names
// from YRpp's TagClass.h; only the fields the converted methods read are
// declared. Converted from gamemd 0x6E5380 / 0x6E57C0 / 0x6E5850. Destroy
// (0x6E5230) and DeleteAll (0x6E5570) wait for the DynamicVectorClass
// growth and the destructor.
// MERGE: the AbstractClass base (0x24 bytes) belongs to the
// 0x401000-0x5fffff conversion.
class TagClass
{
public:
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

	TagTypeClass * Type;          // +0x24
	TriggerClass * FirstTrigger;  // +0x28
};
