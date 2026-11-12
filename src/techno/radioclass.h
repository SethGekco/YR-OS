#pragma once

#include "mission/missionclass.h"
#include "runtime/vectorclass.h"

class TechnoClass;

// The radio-contact layer of a game object: which other objects it is talking
// to (docking, loading, ...), 0xF0 bytes in the executable: a MissionClass
// (0xD4) followed by the last commands and the link vector. Names from
// YRpp's RadioClass.h. The vtable (0x7F0508, 161 slots) adds four to
// MissionClass's 157: SendToFirstLink, SendCommand, SendCommandWithData and
// SendToEachLink, all converted.
class RadioClass : public MissionClass
{
public:
	// The fresh object of the executable: one empty link slot (its own
	// block) and no commands heard.
	RadioClass();

	// Slot 53 (+0xD4): an object on the map first tells every link it is
	// gone (slot 160, NotifyUnlink); then ObjectClass's body. TechnoClass,
	// FootClass, InfantryClass and BuildingClass have their own (FootClass
	// keeps it pure for UnitClass, whose 0x7440B0 is not converted).
	bool Limbo() override;

	// Slot 101 (+0x194): records a new command in LastCommands (the three
	// most recent, newest first); NotifyUnlink from a linked object drops
	// the link (ObjectClass's body hears it first) and is accepted;
	// RequestLink from a live object is accepted for an object already
	// linked or put in the first free slot, refused (AnswerNegative) when
	// the sender's house is not allied with this object, when this techno's
	// house is not allied with the sender, or when no slot is free; every
	// other command goes to ObjectClass's body.
	RadioCommand ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data) override;

	// Slot 157 (+0x274): sends `command` to the first link, with no data;
	// AnswerInvalid when there is none.
	virtual RadioCommand SendToFirstLink(RadioCommand command);

	// Slot 158 (+0x278): SendCommandWithData with no data. The pseudocode
	// shows no result; the register carries SendCommandWithData's.
	virtual RadioCommand SendCommand(RadioCommand command, TechnoClass * target);

	// Slot 159 (+0x27C): delivers `command` to `target` (the first link when
	// null) through its ReceiveCommand, with this object (as a techno) as
	// the sender. NotifyUnlink first forgets the target in every slot;
	// RequestLink answers AnswerPositive at once for a target already
	// linked, otherwise unlinks the first link when no slot is free, and
	// records the target in the free (or first) slot when it accepts,
	// else AnswerNegative.
	virtual RadioCommand SendCommandWithData(RadioCommand command, AbstractClass *& data, TechnoClass * target);

	// Slot 160 (+0x280): SendCommandWithData with no data to every link.
	virtual void SendToEachLink(RadioCommand command);

	// Link `index`; the index is not checked. YRpp has this as an inline
	// helper of the same name. The executable has two byte-identical
	// bodies; the non-const one is 0x65AD40 (?).
	TechnoClass * GetNthLink(int index) const;
	TechnoClass *& GetNthLink(int index);

	// True when at least one link slot is occupied.
	bool HasAnyLink() const;

	// Whether `techno` occupies a slot. Null is never contained.
	bool ContainsLink(TechnoClass const * techno) const;

	// The slot `techno` occupies, or -1 (also for null).
	int FindLinkIndex(TechnoClass const * techno) const;

	// Whether a slot is empty.
	bool HasFreeLink() const;

	// Whether a slot is empty or already holds `techno`.
	bool HasFreeLink(TechnoClass const * techno) const;

	// Grows the link vector to `count` slots (through its vtable), the new
	// ones empty; a smaller count changes nothing.
	void SetLinkCount(int count);

	// (?) The word the data-less sends (SendToFirstLink, SendCommand,
	// SendToEachLink) hand to SendCommandWithData as `data`: a global at
	// 0xA8EC30 nothing initializes. Named by behavior.
	static AbstractClass * NoData;

	int LastCommands[3] = {};              // +0xD4  YRpp RadioCommand
	VectorClass<TechnoClass *> RadioLinks; // +0xE0  (vtable +0xE0, Items +0xE4, Capacity +0xE8)
};
