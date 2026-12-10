#pragma once

#include "abstract/abstractclass.h"
#include "runtime/vectorclass.h"

struct IStream;

class HouseClass;
class ObjectClass;
class TeamTypeClass;
class TechnoClass;
struct CDTimerClass;

// One event of a trigger type: an AbstractClass (0x24 bytes) followed by
// the chain link, the kind and its argument. Names from YRpp's
// TEventClass.h; only the fields the converted methods read are declared.
// Converted from gamemd 0x71F680 / 0x71F950 / 0x71F9C0; the constructor
// (0x71E6A0, trigger/teventclass.cpp) and destructor (0x71E830,
// trigger/triggerini.cpp) too. TriggerTypeClass::RemoveEvent deletes an
// event through the virtual destructor.
class TEventClass : public AbstractClass
{
public:
	// Slot 6 (+0x18): AbstractClass's part (Internal_Save); any answer
	// that is not a failure becomes 0 (S_OK). (No class of the chain
	// packs fields of its own yet: MERGE.)
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 5 (+0x14): AbstractClass's part (Internal_Load); on success the
	// three pointers (next event, team type, house) are handed to the
	// swizzle manager; 0 then.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Appends the event's part of a map line to `buffer` (YRpp's name):
	// "kind,1,team type's ID" with a team type; else "kind,2,Value,String"
	// for the kinds whose arguments are a number and a text (0x3C, 0x3D),
	// and "kind,0,Value" for the rest.
	void PrepareSaveToINI(char * buffer) const;

	// Not game functions: the 0x58 bytes of the executable's object.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 16 (+0x40): the event's index in its array.
	// gamemd 0x71FA70 TEventClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// Slot 10 (+0x28): `object` has died. A dead next event is skipped over;
	// a dead team type is forgotten. `removed` is not read.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 13 (+0x34): the base's words, then the next event's id, the
	// kind, the team type's id and the value.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x71FA50 TEventClass::Size() const
	int Size() const override { return 0x58; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// gamemd 0x71FA60 TEventClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Event; }

	// Every event: the DynamicVectorClass<TEventClass*> at 0xB0F1A0.
	static DynamicVectorClass<TEventClass *> Array;

	// An empty event (kind 0, no team type, value 0, empty string, no
	// house), appended to Array (its ArrayIndex found by searching it),
	// NotifyInvalidActionOrEvent and NotifyInvalidType.
	TEventClass();

	// (?) 0x71E800, the loading constructor: AbstractClass's no-init constructor
	// (0x4101C0), the four vtable words (the language's); nothing else is
	// written and the event joins no list. No caller in the executable.
	// Modelling: the members' default values are written here (the
	// executable keeps the memory's bytes). Named by behavior.
	explicit TEventClass(NoInit tag);

	// Slot 8 (+0x20), the executable's deleting destructor with the body
	// inline: the event is announced as gone, then leaves
	// NotifyInvalidActionOrEvent, NotifyInvalidType and Array.
	~TEventClass() override;

	// Reads the event's part of a map line from strtok's running state
	// (the caller has started it on the line; "," separates): EventKind,
	// then how the argument is written (0 a number in Value, 1 a team
	// type's ID or Name, 2 a number and a text of at most 24 characters in
	// String), then the argument. Value starts at 0. A missing field reads
	// as 0 (the original hands atoi a null pointer). YRpp's name.
	void LoadFromINI();

	// Event kinds the converted code names (YRpp TriggerEvent).
	enum : int
	{
		ElapsedTime = 0x0D,
		ZoneEntryBy = 0x18,
		CrossesHorizontalLine = 0x19,
		CrossesVerticalLine = 0x1A,
		GlobalSet = 0x1B,
		GlobalCleared = 0x1C,
		LocalSet = 0x24,
		LocalCleared = 0x25,
		RandomDelay = 0x33,
	};

	// What an event kind attaches to, as a bit set (YRpp TriggerAttachType):
	// 1 cell, 2 object, 4 map, 8 house, 0x10 logic/global. Kinds outside the
	// tables give 0.
	static unsigned GetAttachType(int eventKind);

	// (?) 0x71F5B0, no caller: a code per event kind (1 .. 0x3D; 0 for
	// any other), from a byte table and eleven answers; what the codes
	// stand for is not known. A __fastcall static (the kind in ECX).
	// Named by behavior.
	static int GetKindCode(int eventKind);

	// Two kind-dependent flags the repeating-trigger check reads (YRpp names;
	// what they mean is not known).
	bool GetStateA() const;
	bool GetStateB() const;

	// (?) The house the event was made for (TriggerClass::RegisterEvent
	// hands it to the event's test).
	HouseClass * GetHouse() const;

	// (?) 0x71FA40, no caller: House set. Named by behavior.
	void SetHouse(HouseClass * house);

	// Whether the event has come true. `eventKind` is what just happened
	// (the kinds something must raise are true only when it is their own
	// and the Armageddon mode is off); `house` the house of the trigger's
	// type (the counters of the house kinds are read from it, and the
	// kinds are skipped without it); `object` what it happened to;
	// `timer` the trigger's timer (ElapsedTime, RandomDelay); `source`
	// who did it (AttackedByHouse; YRpp's declaration lacks this sixth
	// parameter). `*persistent` (YRpp: isRepeating) is set by the kinds
	// that stay true once seen. After the kind's own test, the house
	// whose country index is Value, when there is one, is asked the
	// kinds about a house's state (thieved, discovered, destroyed,
	// power). The kinds entered by an object remember its owner in
	// House. Kinds the function does not know are true.
	bool HasOccured(int eventKind, HouseClass * house, ObjectClass * object, CDTimerClass * timer,
		bool * persistent, TechnoClass * source);

	int ArrayIndex = -1;                // +0x24
	TEventClass * NextEvent = nullptr;  // +0x28
	int EventKind = 0;                  // +0x2C YRpp TriggerEvent
	TeamTypeClass * TeamType = nullptr; // +0x30
	int Value = 0;                      // +0x34 the kind's argument (variable, frames, ...)
	char String[0x1C] = {};             // +0x38
	HouseClass * House = nullptr;       // +0x54
};
