#pragma once

class TEventClass;
class TActionClass;

// A map trigger's definition: its events and actions. Names from YRpp's
// TriggerTypeClass.h; only the fields the converted methods read are
// declared. Converted from gamemd 0x726F50 / 0x726F80 / 0x726FB0 /
// 0x726FE0 / 0x727010 / 0x727050. FindByNameOrID (0x727120) waits for the
// AbstractTypeClass ID and Name fields.
// MERGE: the AbstractTypeClass base (0x98 bytes) belongs to the
// 0x401000-0x5fffff conversion.
class TriggerTypeClass
{
public:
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

	bool MustTransfer;          // +0xA0 a hijacked vehicle keeps the tag
	TEventClass * FirstEvent;   // +0xAC
	TActionClass * FirstAction; // +0xB0
};
