#include "techno/radioclass.h"

#include "runtime/fixes.h"

// gamemd 0x65AD30 RadioClass::GetNthLink(int index) const
TechnoClass * RadioClass::GetNthLink(int index) const
{
	// Unchecked index into the link vector, as in the original.
	return RadioLinks.Items[index];
}

// gamemd 0x65AE30 RadioClass::HasAnyLink() const
bool RadioClass::HasAnyLink() const
{
	for (int i = 0; i < RadioLinks.Capacity; ++i) {
		if (RadioLinks.Items[i] != nullptr) {
			return true;
		}
	}
	return false;
}

// gamemd 0x65AD50 RadioClass::ContainsLink(TechnoClass const * techno) const
bool RadioClass::ContainsLink(TechnoClass const * techno) const
{
	// The original computes FindLinkIndex inline and tests it against -1.
	return FindLinkIndex(techno) != -1;
}

// gamemd 0x65AD90 RadioClass::FindLinkIndex(TechnoClass const * techno) const
int RadioClass::FindLinkIndex(TechnoClass const * techno) const
{
	if (techno != nullptr) {
		for (int i = 0; i < RadioLinks.Capacity; ++i) {
			if (RadioLinks.Items[i] == techno) {
				return i;
			}
		}
	}
	return -1;
}

// gamemd 0x65ADC0 RadioClass::HasFreeLink() const
bool RadioClass::HasFreeLink() const
{
	for (int i = 0; i < RadioLinks.Capacity; ++i) {
		if (RadioLinks.Items[i] == nullptr) {
			return true;
		}
	}
	return false;
}

// gamemd 0x65ADF0 RadioClass::HasFreeLink(TechnoClass const * techno) const
bool RadioClass::HasFreeLink(TechnoClass const * techno) const
{
	for (int i = 0; i < RadioLinks.Capacity; ++i) {
		TechnoClass * link = RadioLinks.Items[i];
		if (link == nullptr || link == techno) {
			return true;
		}
	}
	return false;
}

// gamemd 0x65AE60 RadioClass::SetLinkCount(int)
void RadioClass::SetLinkCount(int count)
{
	int const old = RadioLinks.Capacity;
	if (old < count) {
		RadioLinks.SetCapacity(count, nullptr); // through the vector's vtable (slot 2)
		// The new slots are emptied whether or not the block was had (a
		// failed allocation writes through null), as in the original.
		bool had = true;
		if constexpr (Fixes::Enabled) {
			// FIX RadioLinksNotMade: the executable empties the new slots
			// through a null block when the allocation failed (a fault);
			// this skips the fill then.
			had = RadioLinks.Items != nullptr;
		}
		if (had) {
			for (int i = old; i < count; ++i) {
				RadioLinks.Items[i] = nullptr;
			}
		}
	}
}

#include "abstract/abstractclass.h"
#include "techno/technoclass.h"

AbstractClass * RadioClass::NoData = nullptr;

#include "house/houseclass.h"

// gamemd 0x65A820 RadioClass::ReceiveCommand(TechnoClass *, RadioCommand, AbstractClass *&)
RadioCommand RadioClass::ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data)
{
	if (command != static_cast<RadioCommand>(LastCommands[0])) {
		LastCommands[2] = LastCommands[1];
		LastCommands[1] = LastCommands[0];
		LastCommands[0] = static_cast<int>(command);
	}
	if (command == RadioCommand::NotifyUnlink) {
		for (int i = 0; i < RadioLinks.Capacity; ++i) {
			if (from == RadioLinks.Items[i]) {
				ObjectClass::ReceiveCommand(from, RadioCommand::NotifyUnlink, data);
				RadioLinks.Items[i] = nullptr;
				return RadioCommand::AnswerPositive;
			}
		}
	} else if (command == RadioCommand::RequestLink && Health != 0) {
		// The sender's owner is read unchecked in the original; a request
		// from nobody is refused here.
		if (from == nullptr || from->Owner == nullptr || !from->Owner->IsAlliedWith(this)) {
			return RadioCommand::AnswerNegative;
		}
		if ((AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) {
			HouseClass const * const owner = static_cast<TechnoClass const *>(this)->Owner;
			if (owner == nullptr || !owner->IsAlliedWith(from)) {
				return RadioCommand::AnswerNegative;
			}
		}
		for (int i = 0; i < RadioLinks.Capacity; ++i) {
			if (RadioLinks.Items[i] == from) {
				return RadioCommand::AnswerPositive;
			}
		}
		for (int i = 0; i < RadioLinks.Capacity; ++i) {
			if (RadioLinks.Items[i] == nullptr) {
				RadioLinks.Items[i] = from;
				return RadioCommand::AnswerPositive;
			}
		}
		return RadioCommand::AnswerNegative;
	}
	return ObjectClass::ReceiveCommand(from, command, data);
}

// gamemd 0x65AD40 RadioClass::GetNthLink(int index)
// (?) the non-const twin of 0x65AD30, byte for byte the same body.
TechnoClass *& RadioClass::GetNthLink(int index)
{
	return RadioLinks.Items[index];
}

// gamemd 0x65A970 RadioClass::SendCommandWithData(RadioCommand command, AbstractClass *& data, TechnoClass * target)
// From the disassembly: Ghidra reads the AsTechno thunk (0x40DD70, which
// takes nothing from the stack) as consuming `command` and `data`, which
// really stay pushed for the ReceiveCommand call that follows it.
RadioCommand RadioClass::SendCommandWithData(RadioCommand command, AbstractClass *& data, TechnoClass * target)
{
	if (target == nullptr) {
		// The first link, read without a check: the constructor always
		// gives the vector one slot. A double with no slots has no link
		// here (the original would read through null).
		target = RadioLinks.Items != nullptr ? RadioLinks.Items[0] : nullptr;
		if (target == nullptr) {
			return RadioCommand::AnswerInvalid;
		}
	}
	TechnoClass * const sender = AbstractClass::AsTechno(this);
	if (command == RadioCommand::NotifyUnlink) {
		for (int i = 0; i < RadioLinks.Capacity; ++i) {
			if (RadioLinks.Items[i] == target) {
				RadioLinks.Items[i] = nullptr;
			}
		}
		return target->ReceiveCommand(sender, command, data); // slot 101
	}
	if (command != RadioCommand::RequestLink) {
		return target->ReceiveCommand(sender, command, data); // slot 101
	}

	int freeSlot = -1;
	for (int i = 0; i < RadioLinks.Capacity; ++i) {
		if (freeSlot == -1 && RadioLinks.Items[i] == nullptr) {
			freeSlot = i;
		}
		if (RadioLinks.Items[i] == target) {
			return RadioCommand::AnswerPositive;
		}
	}
	if (freeSlot == -1) {
		// No room: the first link is told to unlink (through slot 158) and
		// its slot is taken, whether or not it cleared itself.
		SendCommand(RadioCommand::NotifyUnlink, RadioLinks.Items[0]);
		freeSlot = 0;
	}
	if (target->ReceiveCommand(sender, RadioCommand::RequestLink, data) == RadioCommand::AnswerPositive) {
		RadioLinks.Items[freeSlot] = target;
		return RadioCommand::AnswerPositive;
	}
	return RadioCommand::AnswerNegative;
}

// gamemd 0x65ACB0 RadioClass::SendToFirstLink(RadioCommand command)
RadioCommand RadioClass::SendToFirstLink(RadioCommand command)
{
	// Slot 0 is read without a check (see SendCommandWithData).
	TechnoClass * const first = RadioLinks.Items != nullptr ? RadioLinks.Items[0] : nullptr;
	if (first == nullptr) {
		return RadioCommand::AnswerInvalid;
	}
	return SendCommandWithData(command, NoData, first); // slot 159
}

// gamemd 0x65AAA0 RadioClass::SendCommand(RadioCommand command, TechnoClass * target)
RadioCommand RadioClass::SendCommand(RadioCommand command, TechnoClass * target)
{
	return SendCommandWithData(command, NoData, target); // slot 159
}

// gamemd 0x65ACE0 RadioClass::SendToEachLink(RadioCommand command)
void RadioClass::SendToEachLink(RadioCommand command)
{
	for (int i = 0; i < RadioLinks.Capacity; ++i) {
		TechnoClass * const link = RadioLinks.Items[i];
		if (link != nullptr) {
			SendCommandWithData(command, NoData, link); // slot 159
		}
	}
}

// gamemd 0x65A750 RadioClass::RadioClass()
RadioClass::RadioClass()
	: MissionClass()
	, RadioLinks(1)
{
	// The link vector is built in place (VectorClass's constructor inlined:
	// one slot from the allocator, recorded as its own block) and the slot
	// emptied. The original writes the slot without testing the block;
	// the test here keeps an exhausted allocator from being written
	// through.
	if (RadioLinks.Items != nullptr) {
		RadioLinks.Items[0] = nullptr;
	}
	LastCommands[0] = 0;
	LastCommands[1] = 0;
	LastCommands[2] = 0;
}

// gamemd 0x65A7E0 RadioClass::RadioClass(noinit_t)
void RadioClass::ConstructNoInit()
{
	// ObjectClass's no-init constructor (0x5F3B50) stores the four vtable
	// words only; then the link vector's vtable (0x7E180C) and RadioClass's
	// four (0x7F0508, 0x7F04EC, 0x7F04E4, 0x7F04DC). The loaded words are
	// kept.
}

// gamemd 0x65AA80 RadioClass::Limbo()
bool RadioClass::Limbo()
{
	if (!InLimbo) { // +0x81
		SendToEachLink(RadioCommand::NotifyUnlink); // slot 160 with 3
	}
	return ObjectClass::Limbo(); // 0x5F4D30
}
