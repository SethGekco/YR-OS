#pragma once

#include "abstracttype/abstracttypeclass.h"

class TEventClass;
class TActionClass;

// A map trigger's definition: an AbstractTypeClass followed by its events
// and actions. Names from YRpp's TriggerTypeClass.h; only the fields the
// converted methods read are declared. Converted from gamemd 0x726F50 /
// 0x726F80 / 0x726FB0 / 0x726FE0 / 0x727010 / 0x727050 / 0x727120 /
// 0x7271E0 / 0x7279E0 / 0x727A40. The INI constructor is not converted yet
// (MERGE); the default constructor is the loading path (see
// AbstractTypeClass()).
class TriggerTypeClass : public AbstractTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::TriggerType; }

	// Items and Count of the DynamicVectorClass<TriggerTypeClass*>
	// TriggerTypeClass::Array at 0x8B4178 (MERGE when the vector exists).
	static TriggerTypeClass ** ArrayItems;  // 0x8B417C
	static int ArrayCount;                  // 0x8B4188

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

	bool MustTransfer = false;                 // +0xA0 a hijacked vehicle keeps the tag
	TriggerTypeClass * NextTrigger = nullptr;  // +0xA8 the next type in a tag type's chain
	TEventClass * FirstEvent = nullptr;        // +0xAC
	TActionClass * FirstAction = nullptr;      // +0xB0
};
