#pragma once

#include "mission/missionclass.h"
#include "runtime/vectorclass.h"

class TechnoClass;

// The messages objects send each other over the radio (YRpp RadioCommand);
// only the values the converted code names are listed.
enum class RadioCommand : int
{
	AnswerInvalid = 0,
	AnswerPositive = 1,
	RequestLink = 2,
	NotifyUnlink = 3,
};

// The radio-contact layer of a game object: which other objects it is talking
// to (docking, loading, ...), 0xF0 bytes in the executable: a MissionClass
// (0xD4) followed by the last commands and the link vector. Names from
// YRpp's RadioClass.h. The vtable (0x7F0508, 161 slots) adds four to
// MissionClass's 157; only SendToFirstLink is declared, pure, because its
// body (0x65ACB0, vtable-only) calls SendCommandWithData (0x65A970), whose
// pseudocode is not converted yet.
class RadioClass : public MissionClass
{
public:
	// Slot 157 (+0x274): sends `command` to the first link.
	virtual RadioCommand SendToFirstLink(RadioCommand command) = 0;

	// Link `index`; the index is not checked. YRpp has this as an inline
	// helper of the same name.
	TechnoClass * GetNthLink(int index) const;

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

	int LastCommands[3] = {};              // +0xD4  YRpp RadioCommand
	VectorClass<TechnoClass *> RadioLinks; // +0xE0  (vtable +0xE0, Items +0xE4, Capacity +0xE8)
};
