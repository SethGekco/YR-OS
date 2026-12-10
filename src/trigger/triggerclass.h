#pragma once

#include "abstract/abstractclass.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"

struct IStream;

class HouseClass;
class ObjectClass;
class TechnoClass;
class TriggerTypeClass;

// A live map trigger: an AbstractClass (0x24 bytes) followed by its type,
// the next trigger of the same tag, the owning house and its timer. Names
// from YRpp's TriggerClass.h; only the fields the converted methods touch
// are declared. Converted from gamemd 0x726400 / 0x726910 / 0x726250 /
// 0x726290 / 0x7262D0 / 0x726310 / 0x726350 / 0x7263A0 / 0x7263D0 /
// 0x726720. The constructor (0x725FA0) and destructor are not converted
// yet; the default constructor here is the loading path.
class TriggerClass : public AbstractClass
{
public:
	// Slot 6 (+0x18): AbstractClass's part (Internal_Save); any answer
	// that is not a failure becomes 0 (S_OK). (No class of the chain
	// packs fields of its own yet: MERGE.)
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 5 (+0x14): AbstractClass's part (Internal_Load); on success the
	// type, the next trigger and the house are handed to the swizzle
	// manager; 0 then.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Not game functions: the 0x48 bytes of the executable's object.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 10 (+0x28): `object` has died. A dead type or house is forgotten;
	// a dead next trigger is skipped over. `removed` is not read.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 13 (+0x34): the base's words, then the type's id, the next
	// trigger's id, the destroyed and enabled flags, what is left on the
	// timer and the occurred-event bits.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x726930 TriggerClass::Size() const
	int Size() const override { return 0x48; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// gamemd 0x726940 TriggerClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Trigger; }

	// Every live trigger: the DynamicVectorClass<TriggerClass*> at 0xA8EAE8.
	static DynamicVectorClass<TriggerClass *> Array;

	// A trigger of `type`, enabled, its timer started on the current frame
	// with nothing left, appended to NotifyInvalidType, NotifyInvalidTrigger
	// and Array; with a type, the timers are reset and the trigger is
	// disabled when the type is or does not exist at the scenario's
	// difficulty.
	explicit TriggerClass(TriggerTypeClass * type);

	// The loading path and the tests.
	TriggerClass() = default;

	// Slot 8 (+0x20), the executable's deleting destructor with the body
	// inline: the trigger is announced as gone, then leaves Array,
	// NotifyInvalidType and NotifyInvalidTrigger.
	~TriggerClass() override;

	// (?) The trigger's owning house; used by actions whose house argument is
	// 8997 ("the trigger's house"). Named by behavior.
	HouseClass * GetHouse() const;

	// (?) No caller: bit `index` (taken modulo 32) of OccuredEvents set
	// (0x7266C0), cleared (0x7266E0) or tested (0x726700); Destroyed
	// (0x726780); House set (0x726920). Named by behavior.
	void SetEventOccured(unsigned char index);
	void ClearEventOccured(unsigned char index);
	bool HasEventOccured(unsigned char index) const;
	bool IsDestroyed() const;
	void SetHouse(HouseClass * house);

	// Restarts the timer for every ElapsedTime and RandomDelay event of the
	// type (value in seconds, 15 frames each; a random delay picks 0..value
	// on top of half the value) and clears those events' occurred bits.
	void ResetTimers();

	// Whether this trigger's type, or any later trigger's in the chain, has
	// the event or action.
	bool HasCrossesHorizontalLineEvent() const;
	bool HasCrossesVerticalLineEvent() const;
	bool HasZoneEntryByEvent() const;
	bool HasAllowWinAction() const;

	// Whether this trigger's type or the next one's (one link only, not the
	// whole chain: quirk kept) has a GlobalSet/GlobalCleared event on
	// `variable`.
	bool HasGlobalSetOrClearedEvent(int variable) const;

	// Resets the timers of every trigger down the chain whose type watches
	// global (local) variable `variable`.
	void NotifyGlobalChanged(int variable);

	// The trigger made from `type`: the first one in the array with that
	// type, else a new one; null for a null type (static; the type is in ECX
	// in the original).
	static TriggerClass * GetInstance(TriggerTypeClass * type);
	void NotifyLocalChanged(int variable);

	// Marks the trigger destroyed and queues it in DestroyedObjects (when
	// the vector takes it).
	void Destroy();

	// `event` happened (to `object`, by `source`): asks every event of
	// the type that has not occurred yet (TEventClass::HasOccured, with
	// the house of the type's country). An event that has occurred, now
	// or before, hands its house to the trigger when it has one, and its
	// bit is kept when `persistent` (which an event's test may set) and
	// the kind's two state flags allow. True when all events have
	// occurred, or at once with `forceFire`, which asks none; the timers
	// are then reset when `persistent`. False for a disabled or
	// destroyed trigger. YRpp's names.
	bool RegisterEvent(int event, ObjectClass * object, bool forceFire, bool persistent, TechnoClass * source);

	// Runs every action of the type's chain (TActionClass::Execute) for
	// the house of the type's country, `object` and `cell`; true when one
	// of them answered true. Nothing (false) for a disabled or destroyed
	// trigger. YRpp's name.
	bool FireActions(ObjectClass * object, CellStruct cell);

	// (?) Switches the trigger off (Enabled false). Named by behavior.
	// gamemd 0x726900 TriggerClass::Disable() (?)
	void Disable() { Enabled = false; }

	// (?) Switches the trigger on (Enabled true) and resets its timers
	// (ResetTimers, which reads the type unchecked). Named by behavior.
	void Enable();

	TriggerTypeClass * Type = nullptr;     // +0x24
	TriggerClass * NextTrigger = nullptr;  // +0x28
	HouseClass * House = nullptr;          // +0x2C
	bool Destroyed = false;                // +0x30
	CDTimerClass Timer;                    // +0x34
	unsigned OccuredEvents = 0;            // +0x40 one bit per event, in chain order
	bool Enabled = false;                  // +0x44
};
