// VERIFIES 0x65A970 (RadioClass::SendCommandWithData, from the disassembly),
// VERIFIES 0x65ACB0 (SendToFirstLink), VERIFIES 0x65AAA0 (SendCommand),
// VERIFIES 0x65ACE0 (SendToEachLink) and VERIFIES 0x65AD40 (the non-const
// GetNthLink). Expected values worked out by hand from the disassembly; the
// receiving end (ReceiveCommand, not converted) is a recording double.
#include "fakes.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A techno that records what it receives and answers as told.
class Receiver : public FakeTechno
{
public:
	using FakeTechno::FakeTechno;
	RadioCommand ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data) override
	{
		++Received;
		LastFrom = from;
		LastCommand = command;
		LastData = &data;
		return Answer;
	}
	int Received = 0;
	TechnoClass * LastFrom = nullptr;
	RadioCommand LastCommand = RadioCommand::AnswerInvalid;
	AbstractClass ** LastData = nullptr;
	RadioCommand Answer = RadioCommand::AnswerPositive;
};

} // namespace

int main()
{
	Receiver sender(AbstractType::Unit);
	Receiver a;
	Receiver b;
	Receiver c;
	TechnoClass * links[2] = {nullptr, nullptr};
	sender.RadioLinks.Items = links;
	sender.RadioLinks.Capacity = 2;
	AbstractClass * data = nullptr;

	// No target and no first link: nothing is sent.
	Check("no link: invalid", sender.SendCommandWithData(RadioCommand::AnswerPositive, data, nullptr) == RadioCommand::AnswerInvalid
		&& a.Received == 0);
	Check("SendToFirstLink with no link", sender.RadioClass::SendToFirstLink(RadioCommand::RequestLink) == RadioCommand::AnswerInvalid);

	// RequestLink to a new target that accepts: recorded in the first free slot.
	Check("link a", sender.SendCommandWithData(RadioCommand::RequestLink, data, &a) == RadioCommand::AnswerPositive);
	Check("a asked once, by the sender as a techno", a.Received == 1 && a.LastFrom == &sender
		&& a.LastCommand == RadioCommand::RequestLink && a.LastData == &data);
	Check("a in slot 0", links[0] == &a && links[1] == nullptr);
	// Already linked: answered without asking.
	Check("link a again", sender.SendCommandWithData(RadioCommand::RequestLink, data, &a) == RadioCommand::AnswerPositive && a.Received == 1);
	// A target that refuses is not recorded.
	b.Answer = RadioCommand::AnswerNegative;
	Check("b refuses", sender.SendCommandWithData(RadioCommand::RequestLink, data, &b) == RadioCommand::AnswerNegative
		&& links[1] == nullptr && b.Received == 1);
	b.Answer = RadioCommand::AnswerPositive;
	Check("b accepts into slot 1", sender.SendCommandWithData(RadioCommand::RequestLink, data, &b) == RadioCommand::AnswerPositive
		&& links[1] == &b);
	// Full: the first link is told to unlink and its slot taken.
	Check("c takes slot 0", sender.SendCommandWithData(RadioCommand::RequestLink, data, &c) == RadioCommand::AnswerPositive
		&& links[0] == &c && links[1] == &b);
	Check("a was told NotifyUnlink", a.Received == 2 && a.LastCommand == RadioCommand::NotifyUnlink
		&& a.LastData == &RadioClass::NoData);
	// Even a refused request takes the slot.
	a.Answer = RadioCommand::AnswerNegative;
	// The NotifyUnlink sent to c forgets it in slot 0; the refused request
	// is not recorded, so the slot stays empty.
	Check("refused request still unlinks the first", sender.SendCommandWithData(RadioCommand::RequestLink, data, &a) == RadioCommand::AnswerNegative
		&& links[0] == nullptr && links[1] == &b && c.Received == 2 && c.LastCommand == RadioCommand::NotifyUnlink && a.Received == 3);
	a.Answer = RadioCommand::AnswerPositive;

	// Another command goes straight through, data and all.
	AbstractClass * payload = &sender;
	Check("passes a command", sender.SendCommandWithData(static_cast<RadioCommand>(7), payload, &b) == RadioCommand::AnswerPositive
		&& b.LastCommand == static_cast<RadioCommand>(7) && b.LastData == &payload);
	// NotifyUnlink clears the target's slots first.
	links[0] = &b;
	links[1] = &b;
	Check("NotifyUnlink forgets every slot", sender.SendCommandWithData(RadioCommand::NotifyUnlink, data, &b) == RadioCommand::AnswerPositive
		&& links[0] == nullptr && links[1] == nullptr && b.LastCommand == RadioCommand::NotifyUnlink);

	// The first link is the default target.
	links[0] = &a;
	int const before = a.Received;
	Check("null target: the first link", sender.SendCommandWithData(static_cast<RadioCommand>(9), data, nullptr) == RadioCommand::AnswerPositive
		&& a.Received == before + 1 && a.LastCommand == static_cast<RadioCommand>(9));
	// tests/fakes.h still overrides SendToFirstLink (it was pure before this
	// conversion), so RadioClass's body is named.
	Check("SendToFirstLink", sender.RadioClass::SendToFirstLink(static_cast<RadioCommand>(11)) == RadioCommand::AnswerPositive
		&& a.LastCommand == static_cast<RadioCommand>(11) && a.LastData == &RadioClass::NoData);
	Check("SendCommand", sender.SendCommand(static_cast<RadioCommand>(12), &c) == RadioCommand::AnswerPositive
		&& c.LastCommand == static_cast<RadioCommand>(12) && c.LastData == &RadioClass::NoData);
	links[1] = &b;
	int const aBefore = a.Received;
	int const bBefore = b.Received;
	sender.SendToEachLink(static_cast<RadioCommand>(13));
	Check("SendToEachLink reaches both", a.Received == aBefore + 1 && b.Received == bBefore + 1
		&& a.LastCommand == static_cast<RadioCommand>(13) && b.LastCommand == static_cast<RadioCommand>(13));
	links[0] = nullptr;
	sender.SendToEachLink(static_cast<RadioCommand>(14));
	Check("an empty slot is skipped", a.Received == aBefore + 1 && b.LastCommand == static_cast<RadioCommand>(14));

	// The non-const GetNthLink is a reference into the vector.
	sender.GetNthLink(0) = &c;
	Check("GetNthLink writes the slot", links[0] == &c && static_cast<RadioClass const &>(sender).GetNthLink(0) == &c);

	// RadioClass's own ReceiveCommand (converted, tests/objectmark_test.cpp):
	// a link request from nobody is refused.
	Check("base ReceiveCommand", sender.RadioClass::ReceiveCommand(nullptr, RadioCommand::RequestLink, data) == RadioCommand::AnswerNegative);

	sender.RadioLinks.Items = nullptr;
	sender.RadioLinks.Capacity = 0;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
