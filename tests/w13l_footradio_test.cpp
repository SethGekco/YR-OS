// A foot's answers to radio messages (wave 13b, lower range).
// VERIFIES 0x4D8FB0 (FootClass::ReceiveCommand)
//
// Expected values by hand from the disassembly (the byte table at
// 0x4D9274 sends commands 17, 18, 19, 23, 28 and 35 to their cases, every
// other one to TechnoClass's body). The slots the body calls are recorded
// by the test's foot; the missions are MissionClass's real ones.
#include "w12n_common.h"

#include "building/buildingclass.h"
#include "mission/missioncontrolclass.h"

#include <cstdio>

using namespace W12n;

namespace {

World * world = nullptr;

RadioCommand Command(int value)
{
	return static_cast<RadioCommand>(value);
}

// A vehicle whose destination, scatter and locomotor answers are recorded.
struct Listener : Vehicle
{
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		++Sets;
		LastSet = destination;
		LastSetFlag = unknown;
		Destination = destination;
	}
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		LastScatter = coords;
		ScatterFlags = ignoreMission && ignoreDestination;
	}
	int Sets = 0;
	AbstractClass * LastSet = reinterpret_cast<AbstractClass *>(1);
	bool LastSetFlag = false;
	int Scatters = 0;
	CoordStruct LastScatter{-1, -1, -1};
	bool ScatterFlags = false;
};

void TestOnBuilding()
{
	World & w = *world;
	bool const oldActive = Game::IsActive;
	Game::IsActive = true;
	Listener unit;
	Place(unit, Centre(5, 5));
	FakeBuilding depot;
	FakeBuilding other;
	w.At(5, 5).FirstObject = &depot;
	depot.NextObject = nullptr;
	AbstractClass * data = nullptr;
	Check("on building: the one under the foot", unit.FootClass::ReceiveCommand(&depot, Command(35), data)
		== RadioCommand::AnswerPositive);
	Check("on building: another one", unit.FootClass::ReceiveCommand(&other, Command(35), data)
		== RadioCommand::AnswerNegative);
	w.At(5, 5).FirstObject = nullptr;
	Check("on building: none there", unit.FootClass::ReceiveCommand(&depot, Command(35), data)
		== RadioCommand::AnswerNegative);
	Game::IsActive = oldActive;
}

void TestRepairAndMoving()
{
	Listener unit;
	Place(unit, Centre(5, 5));
	FakeObject goal(AbstractType::Unit);
	AbstractClass * data = nullptr;

	unit.Destination = &goal;
	Check("repair: refused while heading somewhere", unit.FootClass::ReceiveCommand(nullptr, RadioCommand::RequestRepair, data)
		== RadioCommand::AnswerNegative);

	// QueryMoving: the destination in `data`; refused only while the
	// locomotor moves.
	data = nullptr;
	Check("moving: no locomotor, positive, the destination given",
		unit.FootClass::ReceiveCommand(nullptr, RadioCommand::QueryMoving, data) == RadioCommand::AnswerPositive
			&& data == &goal);
	Motor motor;
	motor.Moving = true;
	unit.Locomotor = &motor;
	Check("moving: the locomotor moves, negative", unit.FootClass::ReceiveCommand(nullptr, RadioCommand::QueryMoving, data)
		== RadioCommand::AnswerNegative);
	motor.Moving = false;
	Check("moving: standing, positive", unit.FootClass::ReceiveCommand(nullptr, RadioCommand::QueryMoving, data)
		== RadioCommand::AnswerPositive);
	unit.Destination = nullptr;
	motor.Moving = true;
	data = &goal;
	Check("moving: no destination, positive and data cleared", unit.FootClass::ReceiveCommand(nullptr, RadioCommand::QueryMoving, data)
		== RadioCommand::AnswerPositive && data == nullptr);
	unit.Locomotor = nullptr;
}

void TestMoveTo()
{
	Listener unit;
	Place(unit, Centre(5, 5));
	FakeObject here(AbstractType::Unit);
	here.Location = CoordStruct{5 * 256 + 3, 5 * 256 + 250, 0};
	FakeObject there(AbstractType::Unit);
	there.Location = Centre(7, 5);
	unit.CurrentMission = Mission::Guard;
	unit.QueuedMission = Mission::None;
	unit.UpdateTimer.StartTime = -1;
	unit.UpdateTimer.TimeLeft = 33;

	AbstractClass * data = &here;
	Check("move to: already on that cell, awaiting", unit.FootClass::ReceiveCommand(nullptr, Command(18), data)
		== Command(20) && unit.Sets == 0 && unit.QueuedMission == Mission::None && unit.UpdateTimer.TimeLeft == 33);

	data = &there;
	Check("move to: elsewhere, positive", unit.FootClass::ReceiveCommand(nullptr, Command(18), data)
		== RadioCommand::AnswerPositive);
	Check("move to: a guard queues Move", unit.QueuedMission == Mission::Move && unit.CurrentMission == Mission::Guard);
	Check("move to: the destination, with true", unit.Sets == 1 && unit.LastSet == &there && unit.LastSetFlag);
	Check("move to: the update timer restarted at 0", unit.UpdateTimer.StartTime == Unsorted::CurrentFrame
		&& unit.UpdateTimer.TimeLeft == 0);

	// A queued Enter starts when ready; another mission queues nothing.
	unit.CurrentMission = Mission::Attack;
	unit.QueuedMission = Mission::Enter;
	unit.Ready = true;
	unit.FootClass::ReceiveCommand(nullptr, Command(18), data);
	Check("move to: a queued Enter started", unit.CurrentMission == Mission::Enter && unit.QueuedMission == Mission::None);
	unit.CurrentMission = Mission::Attack;
	unit.QueuedMission = Mission::Enter;
	unit.Ready = false;
	unit.FootClass::ReceiveCommand(nullptr, Command(18), data);
	Check("move to: not ready, still queued", unit.CurrentMission == Mission::Attack && unit.QueuedMission == Mission::Enter);

	// No object: the destination is cleared.
	unit.CurrentMission = Mission::Guard;
	unit.QueuedMission = Mission::Hunt;
	data = nullptr;
	Check("move to: nothing, positive", unit.FootClass::ReceiveCommand(nullptr, Command(18), data)
		== RadioCommand::AnswerPositive && unit.LastSet == nullptr && unit.QueuedMission == Mission::Hunt);
}

void TestLeave()
{
	Listener unit;
	Place(unit, Centre(5, 5));
	FakeTechno partner(AbstractType::Building);
	unit.SetLinkCount(1);
	unit.GetNthLink(0) = &partner;
	unit.Destination = &partner;
	unit.CurrentMission = Mission::Sleep;
	unit.QueuedMission = Mission::None;
	unit.Ready = true;

	AbstractClass * data = nullptr;
	RadioCommand const answer = unit.FootClass::ReceiveCommand(&partner, RadioCommand::NotifyLeave, data);
	Check("leave: the partner as destination is dropped", unit.Sets == 1 && unit.LastSet == nullptr && unit.LastSetFlag);
	Check("leave: a sleeping foot guards at once", unit.CurrentMission == Mission::Guard);
	Check("leave: no destination, it scatters from the zero coordinate", unit.Scatters == 1 && unit.LastScatter.X == 0
		&& unit.LastScatter.Y == 0 && unit.LastScatter.Z == 0 && unit.ScatterFlags);
	Check("leave: TechnoClass's answer", answer == unit.TechnoClass::ReceiveCommand(&partner, RadioCommand::NotifyLeave, data));

	// Another destination stays; an entering foot queues Guard; with
	// unknown_bool_6AF no scatter.
	FakeObject goal(AbstractType::Unit);
	unit.Destination = &goal;
	unit.CurrentMission = Mission::Enter;
	unit.QueuedMission = Mission::None;
	unit.FootClass::ReceiveCommand(&partner, RadioCommand::NotifyLeave, data);
	Check("leave: another destination kept, no scatter", unit.Sets == 1 && unit.Destination == &goal && unit.Scatters == 1);
	Check("leave: entering, Guard queued", unit.CurrentMission == Mission::Enter && unit.QueuedMission == Mission::Guard);
	unit.Destination = nullptr;
	unit.unknown_bool_6AF = true;
	unit.FootClass::ReceiveCommand(&partner, RadioCommand::NotifyLeave, data);
	Check("leave: unknown_bool_6AF, no scatter", unit.Scatters == 1);
	unit.GetNthLink(0) = nullptr;
}

void TestWantEnter()
{
	Listener unit;
	Place(unit, Centre(5, 5));
	AbstractClass * data = nullptr;
	unit.CurrentMission = Mission::Enter;
	Check("want enter: entering, positive", unit.FootClass::ReceiveCommand(nullptr, Command(17), data)
		== RadioCommand::AnswerPositive);
	unit.CurrentMission = Mission::Guard;
	unit.QueuedMission = Mission::Enter;
	Check("want enter: Enter queued, positive", unit.FootClass::ReceiveCommand(nullptr, Command(17), data)
		== RadioCommand::AnswerPositive);
	unit.QueuedMission = Mission::None;
	Check("want enter: otherwise TechnoClass's answer", unit.FootClass::ReceiveCommand(nullptr, Command(17), data)
		== unit.TechnoClass::ReceiveCommand(nullptr, Command(17), data));
	// A command of no case of its own: TechnoClass's.
	Check("redraw: TechnoClass's answer", unit.FootClass::ReceiveCommand(nullptr, RadioCommand::RequestRedraw, data)
		== unit.TechnoClass::ReceiveCommand(nullptr, RadioCommand::RequestRedraw, data));
	unit.Destination = nullptr;
	Check("repair without a destination: TechnoClass's answer", unit.FootClass::ReceiveCommand(nullptr, Command(29), data)
		== unit.TechnoClass::ReceiveCommand(nullptr, Command(29), data));
}

} // namespace

int main()
{
	static World w;
	world = &w;
	TestOnBuilding();
	TestRepairAndMoving();
	TestMoveTo();
	TestLeave();
	TestWantEnter();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
