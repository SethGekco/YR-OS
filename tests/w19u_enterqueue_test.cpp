// TechnoClass::EnterQueued and ApproachQueued (wave 19b, upper range): a
// techno waiting to enter QueueUpToEnter. Expected values by hand from the
// disassembly of 0x70D7E0 and 0x70D8F0. The slots the bodies call (158
// SendCommand, 122 QueueMission, 288 SetDestination, 11 WhatAmI) are the
// test's recorders; the free cell is TechnoClass::NearbyLocation's
// (0x703590, converted and pinned elsewhere) on the wave 10a ground,
// asked by the test the same way for the expected cell.
// VERIFIES 0x70D7E0
// VERIFIES 0x70D8F0
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "game/initialvalues.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <map>
#include <string>

using namespace W10a;

namespace {

std::string log;

std::string Name(AbstractClass const * object);

// A techno whose radio, mission and destination slots record.
class Waiter : public FakeUnit
{
public:
	RadioCommand SendCommand(RadioCommand command, TechnoClass * target) override
	{
		log += "send " + std::to_string(static_cast<int>(command)) + " " + Name(target) + ";";
		auto const answer = Answers.find(static_cast<int>(command));
		return answer != Answers.end() ? answer->second : RadioCommand::AnswerInvalid;
	}
	void QueueMission(Mission mission, bool start) override
	{
		log += "queue " + std::to_string(static_cast<int>(mission)) + (start ? " start;" : " wait;");
	}
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		log += "dest " + Name(destination) + (unknown ? " 1;" : " 0;");
	}
	AbstractType WhatAmI() const override { return Kind; }

	AbstractType Kind = AbstractType::Unit;
	std::map<int, RadioCommand> Answers;
};

FakeUnit * barracksStandIn = nullptr;
FakeBuilding * pad = nullptr;
CellClass * cellSeen = nullptr;

std::string Name(AbstractClass const * object)
{
	if (object == nullptr) {
		return "null";
	}
	if (object == barracksStandIn) {
		return "unit";
	}
	if (object == pad) {
		return "pad";
	}
	if (object == cellSeen) {
		return "cell";
	}
	return "?";
}

void TestEnter()
{
	static UnitTypeClass type;
	Waiter waiter;
	waiter.Type = &type;
	FakeUnit target;
	barracksStandIn = &target;
	target.IsAlive = true;

	log.clear();
	Check("enter: nothing queued, false", !waiter.EnterQueued() && log.empty());

	// Linked and allowed in: Enter, started; the destination; forgotten.
	waiter.QueueUpToEnter = &target;
	waiter.Answers = {{2, RadioCommand::AnswerPositive}, {15, RadioCommand::AnswerPositive}};
	log.clear();
	Check("enter: in, true", waiter.EnterQueued());
	Check("enter: link, may I, Enter started, the destination", log == "send 2 unit;send 15 unit;queue 7 start;dest unit 1;");
	Check("enter: forgotten", waiter.QueueUpToEnter == nullptr);

	// Linked, not allowed: no mission, no destination, forgotten, unlinked.
	waiter.QueueUpToEnter = &target;
	waiter.Answers = {{2, RadioCommand::AnswerPositive}, {15, RadioCommand::AnswerNegative}};
	log.clear();
	Check("refused: true", waiter.EnterQueued());
	Check("refused: none queued, no destination, unlinked", log == "send 2 unit;send 15 unit;queue -1 wait;dest null 1;send 3 unit;");
	Check("refused: forgotten", waiter.QueueUpToEnter == nullptr);

	// Not linked: kept, false.
	waiter.QueueUpToEnter = &target;
	waiter.Answers = {};
	log.clear();
	Check("no link: false", !waiter.EnterQueued());
	Check("no link: asked once, kept", log == "send 2 unit;" && waiter.QueueUpToEnter == &target);

	// Dead: forgotten without a word.
	target.IsAlive = false;
	log.clear();
	Check("dead: false, forgotten", !waiter.EnterQueued() && log.empty() && waiter.QueueUpToEnter == nullptr);
	target.IsAlive = true;

	// Not a techno (the flags say so): kept, false.
	waiter.QueueUpToEnter = &target;
	unsigned char const flags = target.AbstractFlags;
	target.AbstractFlags = static_cast<unsigned char>(AbstractFlag::Object);
	log.clear();
	Check("not a techno: false, kept", !waiter.EnterQueued() && log.empty() && waiter.QueueUpToEnter == &target);
	target.AbstractFlags = flags;
	waiter.QueueUpToEnter = nullptr;

	// An aircraft not linked to a reloading pad asks to be loaded.
	static BuildingTypeClass padType;
	padType.UnitReload = true;
	FakeBuilding helipad;
	pad = &helipad;
	helipad.Type = &padType;
	helipad.IsAlive = true;
	waiter.Kind = AbstractType::Aircraft;
	waiter.QueueUpToEnter = &helipad;
	log.clear();
	Check("aircraft, pad: false", !waiter.EnterQueued());
	Check("aircraft, pad: asked to load", log == "send 2 pad;send 14 pad;" && waiter.QueueUpToEnter == &helipad);
	// A pad that repairs as well, or a vehicle waiting: no request.
	padType.UnitRepair = true;
	log.clear();
	waiter.EnterQueued();
	Check("aircraft, repair pad: no request", log == "send 2 pad;");
	padType.UnitRepair = false;
	waiter.Kind = AbstractType::Unit;
	log.clear();
	waiter.EnterQueued();
	Check("vehicle, pad: no request", log == "send 2 pad;");
	waiter.QueueUpToEnter = nullptr;
}

void TestApproach(World & world)
{
	static UnitTypeClass type;
	type.SpeedType = 2;
	type.MovementZone = 0;
	Waiter waiter;
	waiter.Type = &type;
	waiter.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	FakeUnit target;
	barracksStandIn = &target;
	target.IsAlive = true;
	target.Type = &type;
	target.Location = CoordStruct{9 * 256 + 128, 8 * 256 + 128, 0};

	log.clear();
	Check("approach: nothing queued, false", !waiter.ApproachQueued() && log.empty());

	waiter.QueueUpToEnter = &target;
	CellStruct expected;
	waiter.NearbyLocation(&expected, &target);
	Check("approach: the ground has a place", !(expected.X == 0 && expected.Y == 0));
	cellSeen = &world.At(expected.X, expected.Y);
	log.clear();
	Check("approach: true", waiter.ApproachQueued());
	Check("approach: the cell, then Move queued, not started", log == "dest cell 1;queue 2 wait;");
	Check("approach: still queued", waiter.QueueUpToEnter == &target);

	// No place (a floating type on the dry ground): false, kept.
	type.SpeedType = 5;
	CellStruct none;
	waiter.NearbyLocation(&none, &target);
	log.clear();
	Check("no place: the zero cell", none.X == InitialValues::g_b0ea50 && none.Y == InitialValues::g_b0ea52);
	Check("no place: false, nothing", !waiter.ApproachQueued() && log.empty() && waiter.QueueUpToEnter == &target);
	type.SpeedType = 2;

	// Dead, or not a techno: forgotten.
	target.IsAlive = false;
	Check("dead: false, forgotten", !waiter.ApproachQueued() && log.empty() && waiter.QueueUpToEnter == nullptr);
	target.IsAlive = true;
	waiter.QueueUpToEnter = &target;
	unsigned char const flags = target.AbstractFlags;
	target.AbstractFlags = static_cast<unsigned char>(AbstractFlag::Object);
	Check("not a techno: false, forgotten", !waiter.ApproachQueued() && log.empty() && waiter.QueueUpToEnter == nullptr);
	target.AbstractFlags = flags;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	TestEnter();
	TestApproach(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
