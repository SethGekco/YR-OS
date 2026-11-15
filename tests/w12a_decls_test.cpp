// VERIFIES 0x4DFA70 (FootClass::EnterGrinder)
// VERIFIES 0x4DFB70 (FootClass::EnterBioReactor)
// VERIFIES 0x459DF0 (TechnoClass::EnterGrinder)
// VERIFIES 0x459E00 (TechnoClass::EnterBioReactor)
//
// Wave 12a, foundation: the declarations owed by wave 11b that come with
// behavior of their own. TechnoClass slots 207 and 208 with FootClass's
// bodies, and the sixteen radar event kinds of the table at 0x7F0998.
// Expected values by hand: the distances are chosen whole (3-4-5 and
// straight lines) so that the truncated square root is the plain one.
#include "fakes.h"

#include "graphics/surface.h"
#include "radar/radareventclass.h"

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

// A building that stands at its Location (no type, no foundation) and
// answers QueryCanEnter as told, counting the questions.
class Plant : public FakeBuilding
{
public:
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		*result = Location;
		return result;
	}
	RadioCommand ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data) override
	{
		(void)from;
		(void)data;
		++Asked;
		LastCommand = command;
		return Answer;
	}
	RadioCommand Answer = RadioCommand::AnswerPositive;
	RadioCommand LastCommand = RadioCommand::AnswerInvalid;
	int Asked = 0;
};

CoordStruct const Here{1000, 1000, 0};

void TestBase()
{
	FakeTechno techno(AbstractType::Unit);
	Check("techno: no grinder entered", !techno.TechnoClass::EnterGrinder());
	Check("techno: no bio reactor entered", !techno.TechnoClass::EnterBioReactor());
}

void TestGrinder()
{
	static HouseClass house;
	Plant far;
	Plant first;
	Plant second;
	far.Location = CoordStruct{Here.X + 300, Here.Y + 400, 0};   // 500
	first.Location = CoordStruct{Here.X + 300, Here.Y, 0};       // 300
	second.Location = CoordStruct{Here.X, Here.Y - 300, 0};      // 300
	FakeFoot unit(AbstractType::Unit);
	unit.Owner = &house;
	unit.Location = Here;

	Check("grinder: none, false", !unit.FootClass::EnterGrinder() && unit.DestinationsSet == 0
		&& unit.QueuedMission == Mission::None);

	// Walked from the last: of two equally near the later one is kept.
	house.Grinders.AddItem(&far);
	house.Grinders.AddItem(&first);
	house.Grinders.AddItem(&second);
	Check("grinder: true", unit.FootClass::EnterGrinder());
	Check("grinder: the nearest, the later of a tie, is the destination", unit.DestinationsSet == 1
		&& unit.LastDestinationSet == &second);
	Check("grinder: Eaten queued", unit.QueuedMission == Mission::Eaten);

	// One strictly nearer earlier in the list wins.
	first.Location = CoordStruct{Here.X + 299, Here.Y, 0};
	unit.FootClass::EnterGrinder();
	Check("grinder: a strictly nearer one", unit.DestinationsSet == 2 && unit.LastDestinationSet == &first);
	house.Grinders.Clear();
}

void TestBioReactor()
{
	static HouseClass house;
	Plant refusing;
	Plant near;
	Plant farther;
	refusing.Location = CoordStruct{Here.X + 100, Here.Y, 0};          // 100, but refuses
	near.Location = CoordStruct{Here.X - 240, Here.Y + 320, 0};       // 400
	farther.Location = CoordStruct{Here.X, Here.Y + 600, 0};          // 600
	refusing.Answer = RadioCommand::AnswerNegative;
	FakeFoot unit(AbstractType::Infantry);
	unit.Owner = &house;
	unit.Location = Here;

	unit.ShouldEnterAbsorber = true;
	Check("bio reactor: none, false, the flag cleared", !unit.FootClass::EnterBioReactor()
		&& !unit.ShouldEnterAbsorber && unit.DestinationsSet == 0);

	house.Absorbers.AddItem(&refusing);
	house.Absorbers.AddItem(&near);
	house.Absorbers.AddItem(&farther);
	Check("bio reactor: true", unit.FootClass::EnterBioReactor());
	Check("bio reactor: each asked QueryCanEnter once", refusing.Asked == 1 && near.Asked == 1 && farther.Asked == 1
		&& refusing.LastCommand == RadioCommand::QueryCanEnter);
	Check("bio reactor: the nearest that takes it is the destination", unit.DestinationsSet == 1
		&& unit.LastDestinationSet == &near);
	Check("bio reactor: Enter queued, the flag raised", unit.QueuedMission == Mission::Enter && unit.ShouldEnterAbsorber);

	// Already queued up to enter it: true, flag raised, nothing else.
	unit.QueueUpToEnter = &near;
	unit.QueuedMission = Mission::None;
	unit.ShouldEnterAbsorber = false;
	Check("bio reactor: queued up already, true", unit.FootClass::EnterBioReactor() && unit.ShouldEnterAbsorber);
	Check("bio reactor: queued up already, no new destination or mission", unit.DestinationsSet == 1
		&& unit.QueuedMission == Mission::None);
	unit.QueueUpToEnter = nullptr;

	// Its first radio contact already: the same.
	unit.RadioLinks.Items[0] = &near;
	Check("bio reactor: linked already, true", unit.FootClass::EnterBioReactor());
	Check("bio reactor: linked already, nothing else", unit.DestinationsSet == 1 && unit.QueuedMission == Mission::None);
	unit.RadioLinks.Items[0] = nullptr;

	// Nobody takes it.
	near.Answer = RadioCommand::AnswerNegative;
	farther.Answer = RadioCommand::AnswerNegative;
	Check("bio reactor: all refuse, false, the flag cleared", !unit.FootClass::EnterBioReactor()
		&& !unit.ShouldEnterAbsorber && unit.DestinationsSet == 1);
	house.Absorbers.Clear();
}

void TestDeclarations()
{
	// The seventeen kinds of the table at 0x7F0998 (read from the
	// executable's data; wave 18g: kind 16, which HouseClass::
	// BuildingUnderAttack makes for an ally, has its row at 0x7F0A98, the
	// vtable follows at 0x7F0AA8): kind 6 is the first past the six of
	// wave 9u.
	RadarEventClass::KindData const & six = RadarEventClass::Kinds[6];
	RadarEventClass::KindData const & thirteen = RadarEventClass::Kinds[13];
	RadarEventClass::KindData const & fifteen = RadarEventClass::Kinds[15];
	Check("radar kinds: 6 is (2, 0, 200, suppressing)", six.MinDistance == 2 && six.SuppressNear);
	Check("radar kinds: 13 is (8, 0, 5, not suppressing)", thirteen.MinDistance == 8 && !thirteen.SuppressNear);
	Check("radar kinds: 15 is (8, 0, 400, suppressing)", fifteen.MinDistance == 8 && fifteen.SuppressNear);
	Check("radar kinds: seventeen", sizeof(RadarEventClass::Kinds) / sizeof(RadarEventClass::Kinds[0]) == 17);

	// The composite surface is null until the display code makes it.
	Check("DSurface::Composite starts null", DSurface::Composite == nullptr);
}

} // namespace

int main()
{
	TestBase();
	TestGrinder();
	TestBioReactor();
	TestDeclarations();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
