#pragma once

#include "abstracttype/abstracttypeclass.h"
#include "runtime/vectorclass.h"

struct IStream;

class HouseTypeClass;
class TEventClass;
class TActionClass;

// A map trigger's definition: an AbstractTypeClass followed by its events
// and actions. Names from YRpp's TriggerTypeClass.h; only the fields the
// converted methods read are declared. Converted from gamemd 0x726F50 /
// 0x726F80 / 0x726FB0 / 0x726FE0 / 0x727010 / 0x727050 / 0x727120 /
// 0x7271E0 / 0x7279E0 / 0x727A40 and (wave 12t) the destructor 0x726E00,
// which deletes the events and actions: tests keep those on the heap. The
// default constructor is the loading path (see AbstractTypeClass()).
class TriggerTypeClass : public AbstractTypeClass
{
public:
	// Slot 5 (+0x14): AbstractClass's part (Internal_Load); then
	// AbstractTypeClass's no-init constructor runs in place (0x410960, a
	// seam) and NextTrigger, FirstEvent, FirstAction and House go to the
	// swizzle manager.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): AbstractClass's part (Internal_Save); any answer
	// that is not a failure becomes 0 (S_OK).
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 8 (+0x20): the death is announced, the type leaves Array, every
	// action and then every event is deleted (each one's announcement
	// moves the chain head on), and the type leaves NotifyInvalidType and
	// NotifyInvalidActionOrEvent. The next type in a chain is not deleted.
	~TriggerTypeClass() override;

	// Slot 26 (+0x68): the type's lines under its ID: [Triggers]
	// "house,next,name,disabled,easy,normal,hard,mustTransfer" (the house
	// type's and the next type's IDs, "<none>" for none), [Events] the
	// count and each event's fields, [Actions] the count and each
	// action's fields, every item after a comma. Always true.
	bool SaveToINI(INIClass * ini) override;

	// (?) The index of `name` among "Volatile", "Semi-persistant" and
	// "Persistent" (case does not matter); 0 when it is none of them. A
	// __fastcall with the name in ECX. Named by behavior.
	static int PersistenceFromName(char const * name);

	// (?) 0x7271D0, no caller: the name of persistence `persistence`
	// from the same table, not checked (a __fastcall). Named by behavior.
	static char const * PersistenceName(int persistence);

	// Not game functions: the saved-game image of the fields (see
	// AbstractClass::Pack_Image).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 10 (+0x28): `object` has died. A dead next type is skipped
	// over; every action, then every event, is told (as removed), and a
	// dead first action or first event is skipped over. `removed` is not
	// read.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x727CB0 TriggerTypeClass::Size() const
	int Size() const override { return 0xB4; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// gamemd 0x727CA0 TriggerTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::TriggerType; }

	// Slot 16 (+0x40).
	// gamemd 0x727CC0 TriggerTypeClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// A type named `id`, enabled for every difficulty, with no house, no
	// events and no actions, appended to NotifyInvalidActionOrEvent,
	// NotifyInvalidType and Array (its ArrayIndex is Array's count before
	// the append).
	explicit TriggerTypeClass(char const * id);

	// The loading path (see AbstractTypeClass()).
	TriggerTypeClass() = default;

	// Slot 13 (+0x34): the type's own words (AbstractTypeClass), then the
	// ids of the house, the next type, the first event and the first
	// action, each when there is one. (The executable asks the house
	// unchecked; a type without one leaves its id out here.)
	void ComputeCRC(CRCEngine & crc) const override;

	// (?) The type named `name` (case does not matter), a new one when no
	// type has that name; null for "<none>", "none" and when no type can
	// be made. A __fastcall with the name in ECX; the readers of the map's
	// actions call it. Named by behavior.
	static TriggerTypeClass * FindOrAllocate(char const * name);

	// Writes every trigger type into `ini` (a __fastcall with the file in
	// ECX): for each of [Triggers], [Events] and [Actions] every section
	// a value names is removed and then the section itself; then each
	// type writes its lines (slot 26). Quirk kept: the values of [Events]
	// and [Actions] are looked up in [Triggers], under the keys of those
	// two sections (trigger, event and action lines share their keys).
	static void SaveToINIList(INIClass * ini);

	// Slot 25 (+0x64): reads the type's line of [Triggers] (keyed by ID,
	// the INI's cached section forgotten first): the house ("<none>" is
	// the first country), the next type (FindOrAllocate; "<none>" none),
	// the Name, a "disabled" flag (Enabled is its negation), the three
	// Difficulty flags and MustTransfer (only ever set). Then [Events]
	// and [Actions] under the same key: a count, then that many events
	// (TEventClass::LoadFromINI, each pushed in front of FirstEvent) and
	// actions (TActionClass::LoadFromINI, appended in order; FirstAction is
	// cleared first). False without a [Triggers] line, else true. A missing
	// field reads as 0 (an unknown house as none), a negative count as 0.
	bool LoadFromINI(INIClass * ini) override;

	// Reads every trigger type the keys of [Triggers] name (FindOrAllocate,
	// then slot 25). A __fastcall with the file in ECX.
	static void LoadFromINIList(INIClass * ini);

	// Every trigger type: the DynamicVectorClass<TriggerTypeClass*> at
	// 0x8B4178. ArrayItems and ArrayCount are references into it, kept for
	// the earlier conversions and tests.
	static DynamicVectorClass<TriggerTypeClass *> Array;
	static TriggerTypeClass **& ArrayItems;  // 0x8B417C
	static int & ArrayCount;                 // 0x8B4188

	// The first type whose ID or Name equals `name` ignoring case, or null
	// (also for a null name).
	static TriggerTypeClass * FindByNameOrID(char const * name);

	// Whether one of the events is of the given kind (YRpp TriggerEvent).
	bool HasCrossesVerticalLineEvent() const;    // CrossesVerticalLine, 0x1A
	bool HasCrossesHorizontalLineEvent() const;  // CrossesHorizontalLine, 0x19
	bool HasZoneEntryByEvent() const;            // ZoneEntryBy, 0x18

	// Whether a GlobalSet/GlobalCleared (0x1B/0x1C) or LocalSet/LocalCleared
	// (0x24/0x25) event with the given variable number exists.
	bool HasGlobalSetOrClearedEvent(int variable) const;
	bool HasLocalSetOrClearedEvent(int variable) const;

	// Whether one of the actions is AllowWin (TriggerAction 0xF).
	bool HasAllowWinAction() const;

	// The attach-type bits of every event (TEventClass::GetAttachType) or-ed
	// with the flags of every action (TActionClass::GetFlags), and those of
	// the next trigger type in the chain.
	unsigned GetFlags() const;

	// Unlinks `action` (`event`) from the chain and deletes it; false when
	// absent. Null is absent here (the original reads through it when the
	// chain head is null as well).
	bool RemoveAction(TActionClass * action);
	bool RemoveEvent(TEventClass * event);

	int ArrayIndex = -1;                       // +0x98
	bool Difficulty[3] = {};                   // +0x9C easy, normal, hard: whether the trigger exists at that difficulty
	bool Enabled = false;                      // +0x9F
	bool MustTransfer = false;                 // +0xA0 a hijacked vehicle keeps the tag
	HouseTypeClass * House = nullptr;          // +0xA4
	TriggerTypeClass * NextTrigger = nullptr;  // +0xA8 the next type in a tag type's chain
	TEventClass * FirstEvent = nullptr;        // +0xAC
	TActionClass * FirstAction = nullptr;      // +0xB0
};
