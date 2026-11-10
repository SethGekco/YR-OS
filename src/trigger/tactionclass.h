#pragma once

#include "abstract/abstractclass.h"
#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

class HouseClass;
class ObjectClass;
class TagTypeClass;
class TeamTypeClass;
class TriggerClass;
class TriggerTypeClass;

// One action of a trigger type: an AbstractClass (0x24 bytes) followed by
// the chain link and the action's kind and arguments. Names from YRpp's
// TActionClass.h; only the fields the converted code reads are declared.
// Converted from gamemd 0x6E3B60 / 0x6E3EE0. The constructor (0x6DD000)
// and destructor are not converted yet; TriggerTypeClass::RemoveAction
// deletes an action through the virtual destructor.
class TActionClass : public AbstractClass
{
public:
	// Slot 16 (+0x40): the action's index in its array.
	// gamemd 0x6E4650 TActionClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// Slot 10 (+0x28): `object` has died. A dead next action is skipped
	// over (the chain closes around it); a dead team type, trigger type or
	// tag type is forgotten. `removed` is not read.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 13 (+0x34): the base's words, then the next action's id, the
	// kind, the ids of the team type, the tag type and the trigger type,
	// and the value at +0x90.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x6E4630 TActionClass::Size() const
	int Size() const override { return 0x94; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long GetClassID(ClassID * id) const override;

	// gamemd 0x6E4640 TActionClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Action; }

	// Every action: the DynamicVectorClass<TActionClass*> at 0xB0E658.
	static DynamicVectorClass<TActionClass *> Array;

	// An empty action (kind 0, no arguments), appended to Array (its
	// ArrayIndex found by searching it), NotifyInvalidType and
	// NotifyInvalidActionOrEvent.
	TActionClass();

	// The action handlers the executable dispatches by kind (YRpp names;
	// the arguments are the acting house, the attached object, the trigger
	// and the trigger's cell). Each answers whether it was carried out.
	// RadarBlackout: a radar outage of Value frames for `house`; nothing
	// without a house.
	bool RadarBlackout(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// DeleteTrigger: destroys every live trigger of TriggerType.
	bool DeleteTrigger(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// DeleteTag: deletes every live tag of TagType.
	bool DeleteTag(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// WakeupAllIdle: every live, placed techno sleeping (mission Sleep)
	// that is not `house`'s is sent to Guard.
	bool WakeupAllIdle(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// SetVeinGrowth / SetTiberiumGrowth / SetIceGrowth: the scenario's flag
	// takes Value's low byte. ToggleTrainCrate flips the scenario's.
	bool SetVeinGrowth(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool SetTiberiumGrowth(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool SetIceGrowth(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool ToggleTrainCrate(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);

	// Action kinds the converted code names (YRpp TriggerAction).
	enum : int
	{
		AllowWin = 0x0F,
	};

	// How an action kind's arguments are parsed (team, trigger, waypoint,
	// number, ...): a small code per kind, 0 for kinds the table does not
	// list. YRpp: GetMode.
	static int GetMode(int actionKind);

	// A flag word per kind: 2 for the handful of kinds the table lists, else
	// 0. YRpp: GetFlags.
	static int GetFlags(int actionKind);

	int ArrayIndex = -1;                  // +0x24
	TActionClass * NextAction = nullptr;  // +0x28
	int ActionKind = 0;                   // +0x2C YRpp TriggerAction
	TeamTypeClass * TeamType = nullptr;   // +0x30
	int Param3 = 0;                       // +0x34  (YRpp: also Bounds.X)
	int Param4 = 0;                       // +0x38
	int Param5 = 0;                       // +0x3C
	int Param6 = 0;                       // +0x40
	int Waypoint = 0;                     // +0x44
	int Value2 = 0;                       // +0x48  multipurpose
	TagTypeClass * TagType = nullptr;     // +0x4C
	TriggerTypeClass * TriggerType = nullptr; // +0x50
	char TechnoID[0x19] = {};             // +0x54
	char Text[0x20] = {};                 // +0x6D
	int Value = 0;                        // +0x90  multipurpose
};
