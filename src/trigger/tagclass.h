#pragma once

#include "abstract/abstractclass.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

struct IStream;

class TagTypeClass;
class ObjectClass;
class TriggerClass;

// A live tag: the link between map objects and a chain of triggers, an
// AbstractClass (0x24 bytes) followed by its type and the chain's head.
// Names from YRpp's TagClass.h; only the fields the converted methods touch
// are declared. Converted from gamemd 0x6E5380 / 0x6E57C0 / 0x6E5850 /
// 0x6E55C0 / 0x6E55D0 / 0x6E5230 / 0x6E4DE0 / 0x6E4F60 / 0x6E5570.
class TechnoClass;

class TagClass : public AbstractClass
{
public:
	// Slot 6 (+0x18): AbstractClass's part (Internal_Save); any answer
	// that is not a failure becomes 0 (S_OK). (No class of the chain
	// packs fields of its own yet: MERGE.)
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 5 (+0x14): AbstractClass's part (Internal_Load); on success the
	// type and the first trigger are handed to the swizzle manager; 0
	// then.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Not game functions: the 0x38 bytes of the executable's object.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// (?) The cell at +0x30 (DefaultCoords), written to `result`, which is
	// answered; and the same cell set. Named by behavior.
	CellStruct * GetDefaultCoords(CellStruct * result) const;
	void SetDefaultCoords(CellStruct cell);

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x6E5890 TagClass::Size() const
	int Size() const override { return 0x38; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 10 (+0x28): `object` has died. A dead type is forgotten; a dead
	// first trigger hands the chain to the next one. A tag without a type
	// (also one that had none before) is then marked destroyed and queued
	// in DestroyedObjects, once per call. `removed` is not read.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 13 (+0x34): the base's part, the type's id, the first trigger's
	// id when there is one, and Destroyed.
	void ComputeCRC(CRCEngine & crc) const override;

	// gamemd 0x6E58A0 TagClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Tag; }

	// Every live tag: the DynamicVectorClass<TagClass*> at 0xB0E720, and its
	// Items and Count words under the names the older conversions use.
	static DynamicVectorClass<TagClass *> Array;  // 0xB0E720
	static TagClass **& ArrayItems;               // 0xB0E724
	static int & ArrayCount;                      // 0xB0E730

	// A tag of `type`, attached to nothing, appended to Array,
	// NotifyInvalidType and NotifyInvalidTrigger; with a type, one new
	// TriggerClass per trigger type of the tag type's chain, each pushed on
	// the front of the tag's chain (so the chain is the type's reversed).
	explicit TagClass(TagTypeClass * type);

	// The loading path and the tests.
	TagClass() = default;

	// Slot 8 (+0x20). The death is announced (AnnounceExpiredPointer, which
	// takes the tag off the cells, out of MapTags and LogicTags and tells
	// the teams); in a running game a tag of a type listed for the logic
	// (flags bit 0x10) or the map (bit 4) pulls the matching walk index
	// back, and a tag whose type has an "allow win" action releases its
	// first trigger's house: one block less (not below 0) and BorrowedTime
	// restarted with 60 frames. Every trigger of the chain is queued in
	// DestroyedObjects, the tag leaves NotifyInvalidType,
	// NotifyInvalidTrigger and Array, and the death is announced again.
	~TagClass() override;

	// Deletes every tag: Array's first entry until the array is empty.
	static void DeleteAll();

	// Whether `trigger` is in this tag's chain.
	bool ContainsTrigger(TriggerClass const * trigger) const;

	// Whether one of the chained triggers has a type with MustTransfer set.
	bool ShouldReplace() const;

	// Whether no other tag in the array has the same type. Array entries are
	// dereferenced without a null check, as in the original.
	bool IsOnlyInstanceOfType() const;

	// Pushes `trigger` in front of the chain. Modelling: the executable
	// writes through a null trigger, but nothing in it calls this, so no
	// mod reaches the null; here it is ignored.
	void AddTrigger(TriggerClass * trigger);

	// Unlinks `trigger` from the chain; false when absent or null.
	bool RemoveTrigger(TriggerClass * trigger);

	// Marks the tag destroyed and queues it in DestroyedObjects (when the
	// vector takes it).
	void Destroy();

	// (?) Whether Destroy marked it (Destroyed). No caller. Named by
	// behavior.
	bool IsDestroyed() const;

	// `event` happened to the object or cell carrying this tag (YRpp's
	// name and arguments: `object` the tagged object or null, `cell` the
	// tagged cell or the zero cell, `forceFire` passes for "every event
	// occurred", `source` what caused it). Nothing (false) in Armageddon
	// mode, for a tag that is destroyed or already in here, and without a
	// type. Each trigger of the chain registers the event
	// (TriggerClass::RegisterEvent, persistent for a tag type of
	// persistence 2); one that is then complete fires its actions,
	// depending on the type's persistence: 0 (volatile) fires, destroys
	// the trigger and lets go of the tag; 1 fires and destroys the trigger
	// only when this is the tag's last instance (InstanceCount 1), and
	// otherwise just lets go of the tag without firing; 2 fires and keeps
	// everything. "Letting go": `object`, when it carries this tag, loses
	// it, and a `cell` other than the zero cell loses its tag. When a
	// trigger was destroyed the tag is announced as gone and queues
	// itself in DestroyedObjects. True when a trigger fired.
	bool RaiseEvent(int event, ObjectClass * object, CellStruct cell, bool forceFire, TechnoClass * source);

	// Whether the tag's type's chain of trigger types has the event or
	// action (TagTypeClass's question); false without a type. The tag's
	// own triggers (FirstTrigger) are not read.
	bool HasCrossesVerticalLineEvent() const;
	bool HasCrossesHorizontalLineEvent() const;
	bool HasZoneEntryByEvent() const;
	bool HasAllowWinAction() const;

	// Tells the first trigger's chain that global (local) variable
	// `variable` changed (TriggerClass::NotifyGlobalChanged). The
	// executable passes a null first trigger on, and the chain walk there
	// stops at once; the null is tested before the call instead (C++ does
	// not call through null), which does the same.
	void GlobalChanged(int variable);
	void LocalChanged(int variable);

	// The same for every tag in the array (statics; the variable is in ECX
	// in the executable).
	static void NotifyGlobalChanged(int variable);
	static void NotifyLocalChanged(int variable);

	// The tag made from `type`: the first one in the array with that type,
	// else a new one (static; the type is in ECX in the original).
	static TagClass * GetInstance(TagTypeClass * type);

	TagTypeClass * Type = nullptr;          // +0x24
	TriggerClass * FirstTrigger = nullptr;  // +0x28
	int InstanceCount = 0;                  // +0x2C  objects and cells this tag is attached to
	CellStruct DefaultCoords{0, 0};         // +0x30
	bool Destroyed = false;                 // +0x34
	bool IsExecuting = false;               // +0x35
};
