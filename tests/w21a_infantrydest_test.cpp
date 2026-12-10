// InfantryClass::SetDestination (0x51AA40) and the jumpjet soldier's choice
// between flying and walking (0x5221D0), wave 21a, run by their qualified
// names on the small world of w10a_world.h. Expected values by hand from the
// disassembly of both. The soldier's StopMoving (slot 320), SendCommand
// (slot 158) and SendToFirstLink (slot 157) are the test's recorders; its
// PlayAnim and GetHeight are the fakes' (recorded, the Height field).
// FootClass's SetDestination (0x4D94B0, reached at the end), the cells, the
// zones, the path finder and both locomotors' piggy-back bodies are the
// real ones; the jumpjet locomotor is fakes.h's (Move_To recorded), the
// walking one a WalkLocomotionClass that records Move_To, made through the
// platform's class registry under the walker's id. Reference counts are
// followed by hand: a jumpjet soldier that lands to walk ends with the
// walker holding the jumpjet (one reference each); the flight back hands
// the jumpjet's reference back to the soldier and the walker goes.
// VERIFIES 0x51AA40
// VERIFIES 0x5221D0
#include "w12n_common.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "locomotion/jumpjetlocomotionclass.h"
#include "locomotion/walklocomotionclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "platform/com.h"
#include "runtime/fixes.h"
#include "tube/tubeclass.h"

#include <cstdio>
#include <vector>

using namespace W12n;

namespace {

World * worldPointer = nullptr;

CellClass & At(int x, int y)
{
	return worldPointer->At(x, y);
}

int made = 0;
int gone = 0;

// The walker as the registry makes it: counts itself and records where it
// is sent.
struct Walker : WalkLocomotionClass
{
	~Walker() override { ++gone; }
	void OPENYR_SYSTEM_CALL Move_To(CoordStruct to) override
	{
		++Moves;
		Last = to;
	}
	int Moves = 0;
	CoordStruct Last{0, 0, 0};
};

long MakeWalker(ClassID const & interfaceId, void ** out)
{
	Walker * const walker = new Walker;
	++made;
	long const result = walker->QueryInterface(interfaceId, out);
	if (static_cast<int>(result) < 0) {
		delete walker;
	}
	return result;
}

ClassID const WalkID{0x4A582744u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};

void Register(bool walker)
{
	Platform_ClearComClasses();
	if (walker) {
		Platform_RegisterComClass(WalkID, MakeWalker);
	}
	made = 0;
	gone = 0;
}

// The soldier: StopMoving counted, the radio answers scripted.
struct Soldier : FakeInfantry
{
	void StopMoving() override { ++Stops; }
	RadioCommand SendCommand(RadioCommand command, TechnoClass * target) override
	{
		++Commands;
		LastCommand = command;
		LastCommandTarget = target;
		return LinkAnswer;
	}
	RadioCommand SendToFirstLink(RadioCommand command) override
	{
		Sent.push_back(command);
		return LoadAnswer;
	}
	int Stops = 0;
	int Commands = 0;
	RadioCommand LastCommand = RadioCommand::AnswerInvalid;
	TechnoClass * LastCommandTarget = nullptr;
	RadioCommand LinkAnswer = RadioCommand::AnswerNegative;
	RadioCommand LoadAnswer = RadioCommand::AnswerNegative;
	std::vector<RadioCommand> Sent;
};

struct Kit
{
	Kit()
	{
		human.IsHumanPlayer = true;
		human.ArrayIndex = 0;
		computer.ArrayIndex = 1;
		// SpeedType 2: clear ground costs 1 there in this world.
		for (InfantryTypeClass * type : {&walking, &jumper, &hoverer, &fraidy, &cyborg}) {
			type->SpeedType = 2; // +0x67C
		}
		jumper.JumpJet = true;  // +0xD94
		hoverer.JumpJet = true;
		hoverer.HoverAttack = true; // +0x390
		fraidy.Fraidycat = true;    // +0xEBF
		cyborg.Cyborg = true;       // +0xEAC
	}
	HouseClass human;
	HouseClass computer;
	InfantryTypeClass walking;
	InfantryTypeClass jumper;
	InfantryTypeClass hoverer;
	InfantryTypeClass fraidy;
	InfantryTypeClass cyborg;
};

// `soldier` of `type` and `owner` in the middle of cell (x, y), guarding,
// with a jumpjet locomotor at rest on the ground linked to it (one
// reference, the soldier's).
FakeJumpjet * Equip(Soldier & soldier, InfantryTypeClass & type, HouseClass * owner, int x = 5, int y = 5)
{
	soldier.Type = &type;
	soldier.Owner = owner;
	soldier.Location = Centre(x, y);
	soldier.CurrentMission = Mission::Guard;
	soldier.QueuedMission = Mission::None;
	FakeJumpjet * const jumpjet = new FakeJumpjet;
	jumpjet->RefCount = 1;
	jumpjet->Owner = &soldier;
	jumpjet->LinkedTo = &soldier;
	soldier.Locomotor = jumpjet;
	return jumpjet;
}

// A walking locomotor of the soldier's (one reference, the soldier's),
// linked to it, carrying nothing.
Walker * Walk(Soldier & soldier)
{
	Walker * const walker = new Walker;
	walker->RefCount = 1;
	walker->Link_To_Object(static_cast<ObjectClass *>(&soldier));
	if (soldier.Locomotor != nullptr) {
		soldier.Locomotor->Release();
	}
	soldier.Locomotor = walker;
	return walker;
}

bool MovedTo(CoordStruct const & got, CoordStruct const & expected)
{
	return got.X == expected.X && got.Y == expected.Y && got.Z == expected.Z;
}

void TestRefusals(Kit & kit)
{
	Register(false);
	{
		// A human's soldier in a deploy sequence (27 to 30) takes nothing.
		Soldier soldier;
		FakeJumpjet * const jumpjet = Equip(soldier, kit.walking, &kit.human);
		for (Sequence sequence : {Sequence::Deploy, Sequence::DeployedIdle}) {
			soldier.SequenceAnim = sequence;
			soldier.InfantryClass::SetDestination(&At(7, 5), false);
			Check("a human's soldier deploying: nothing", soldier.Destination == nullptr && jumpjet->Moves == 0);
		}
		// Undeploy (31) is not one of them.
		soldier.SequenceAnim = Sequence::Undeploy;
		soldier.InfantryClass::SetDestination(&At(7, 5), false);
		Check("undeploying: given", soldier.Destination == &At(7, 5) && jumpjet->Moves == 1
			&& MovedTo(jumpjet->MovedTo, Centre(7, 5)));
	}
	{
		// A computer's soldier deploying is given it.
		Soldier soldier;
		FakeJumpjet * const jumpjet = Equip(soldier, kit.walking, &kit.computer);
		soldier.SequenceAnim = Sequence::Deployed;
		soldier.InfantryClass::SetDestination(&At(7, 5), false);
		Check("a computer's soldier deploying: given", soldier.Destination == &At(7, 5) && jumpjet->Moves == 1);
		// No owner: read through null in the executable; FIX
		// InfantryNullOwner counts it as a computer's.
		if constexpr (Fixes::Enabled) {
			soldier.Owner = nullptr;
			soldier.InfantryClass::SetDestination(&At(8, 5), false);
			Check("no owner, deploying: given (fix)", soldier.Destination == &At(8, 5));
		}
	}
	{
		// A jumpjet soldier sent to its own cell takes nothing; a walking
		// one does.
		Soldier soldier;
		FakeJumpjet * const jumpjet = Equip(soldier, kit.jumper, &kit.computer);
		soldier.InfantryClass::SetDestination(&At(5, 5), false);
		Check("a jumpjet soldier to its own cell: nothing", soldier.Destination == nullptr && jumpjet->Moves == 0);
		soldier.Type = &kit.walking;
		soldier.InfantryClass::SetDestination(&At(5, 5), false);
		Check("a walking soldier to its own cell: given", soldier.Destination == &At(5, 5) && jumpjet->Moves == 1);
		// The cell is taken toward zero: (-1, -1) leptons is cell (0, 0).
		soldier.Type = &kit.jumper;
		soldier.Destination = nullptr;
		soldier.Location = CoordStruct{-1, -1, 0};
		soldier.InfantryClass::SetDestination(&At(0, 0), false);
		Check("(-1, -1) leptons stands in cell (0, 0): nothing", soldier.Destination == nullptr && jumpjet->Moves == 1);
	}
}

void TestRocker(Kit & kit)
{
	Register(false);
	Soldier soldier;
	Equip(soldier, kit.walking, &kit.computer);
	Soldier other;
	soldier.DirectRockerLinkedUnit = &other; // +0x2A8
	other.DirectRockerLinkedUnit = &soldier;
	soldier.InfantryClass::SetDestination(&At(7, 5), false);
	Check("the rocker link is cut on both sides", soldier.DirectRockerLinkedUnit == nullptr
		&& other.DirectRockerLinkedUnit == nullptr && soldier.Destination == &At(7, 5));
}

void TestStop(Kit & kit)
{
	Register(false);
	Soldier soldier;
	FakeJumpjet * const jumpjet = Equip(soldier, kit.walking, &kit.computer);
	Check("precondition: the soldier's cell is clear to move",
		At(5, 5).IsClearToMove(2, true, false, -1, static_cast<MovementZone>(0), -1, true));

	soldier.InfantryClass::SetDestination(&At(7, 5), false);
	Check("at rest: not stopped", soldier.Stops == 0);
	jumpjet->IsMoving = true;
	soldier.InfantryClass::SetDestination(&At(7, 6), false);
	Check("moving to a new place: stopped", soldier.Stops == 1 && soldier.Destination == &At(7, 6));
	soldier.InfantryClass::SetDestination(nullptr, false);
	Check("moving, no destination: not stopped", soldier.Stops == 1 && soldier.Destination == nullptr);

	// A vehicle's bit in the soldier's cell: not clear (infantry is
	// ignored, vehicles are not).
	At(5, 5).OccupationFlags = 0x20;
	soldier.InfantryClass::SetDestination(&At(7, 5), false);
	Check("a vehicle in its cell: not stopped", soldier.Stops == 1);
	At(5, 5).OccupationFlags = 0x01;
	soldier.InfantryClass::SetDestination(&At(7, 6), false);
	Check("only infantry in its cell: stopped", soldier.Stops == 2);
	At(5, 5).OccupationFlags = 0;

	// Attacking and given its destination again: a walking soldier goes on.
	soldier.CurrentMission = Mission::Attack;
	soldier.InfantryClass::SetDestination(&At(7, 6), false);
	Check("attacking, the same destination: not stopped", soldier.Stops == 2);
	soldier.InfantryClass::SetDestination(&At(7, 5), false);
	Check("attacking, a new destination: stopped", soldier.Stops == 3);
	soldier.CurrentMission = Mission::Guard;
	soldier.InfantryClass::SetDestination(&At(7, 5), false);
	Check("guarding, the same destination: stopped", soldier.Stops == 4);
	// A jumpjet soldier stops whatever it does.
	soldier.Type = &kit.jumper;
	soldier.CurrentMission = Mission::Attack;
	soldier.InfantryClass::SetDestination(&At(7, 5), false);
	Check("a jumpjet soldier attacking, the same destination: stopped", soldier.Stops == 5);
	jumpjet->IsMoving = false;
}

void TestStandUp(Kit & kit)
{
	Register(false);
	Soldier soldier;
	Equip(soldier, kit.walking, &kit.human);
	soldier.Crawling = true; // +0x6DB
	soldier.Destination = &At(7, 5);
	soldier.InfantryClass::SetDestination(&At(7, 5), false);
	Check("a human's crawling soldier, its destination again: stands up", soldier.AnimsPlayed == 1
		&& soldier.LastAnimPlayed == Sequence::Up && !soldier.LastAnimForced && !soldier.LastAnimRandomStart);
	soldier.InfantryClass::SetDestination(&At(8, 5), false);
	Check("a new destination: no", soldier.AnimsPlayed == 1);
	soldier.Destination = nullptr;
	soldier.InfantryClass::SetDestination(nullptr, false);
	Check("no destination, none before: no", soldier.AnimsPlayed == 1);
	soldier.Destination = &At(7, 5);
	soldier.Crawling = false;
	soldier.InfantryClass::SetDestination(&At(7, 5), false);
	Check("not crawling: no", soldier.AnimsPlayed == 1);
	soldier.Crawling = true;
	soldier.Type = &kit.fraidy;
	soldier.InfantryClass::SetDestination(&At(7, 5), false);
	Check("a Fraidycat: no", soldier.AnimsPlayed == 1);
	soldier.Type = &kit.cyborg;
	soldier.InfantryClass::SetDestination(&At(7, 5), false);
	Check("a Cyborg: no", soldier.AnimsPlayed == 1);
	soldier.Type = &kit.walking;
	soldier.Owner = &kit.computer;
	soldier.InfantryClass::SetDestination(&At(7, 5), false);
	Check("a computer's: no", soldier.AnimsPlayed == 1);
	soldier.Owner = &kit.human;
	soldier.InfantryClass::SetDestination(&At(7, 5), false);
	Check("a human's again: stands up", soldier.AnimsPlayed == 2);
}

void TestEnter(Kit & kit)
{
	Register(false);
	FakeUnit vehicle;
	vehicle.Location = Centre(9, 5);
	FakeBuilding building;
	building.Location = Centre(9, 7);
	Soldier rider;
	rider.Location = Centre(9, 9);
	Soldier someone;
	LentLocomotor lent(vehicle, rider, someone); // destinations asked for theirs

	{
		// Not entering: the path's first step is cleared.
		Soldier soldier;
		Equip(soldier, kit.walking, &kit.computer);
		soldier.PathDirections[0] = 3;
		soldier.PathDirections[1] = 4;
		soldier.InfantryClass::SetDestination(&vehicle, false);
		Check("not entering: the path's first step cleared", soldier.PathDirections[0] == -1
			&& soldier.PathDirections[1] == 4 && soldier.Commands == 0 && soldier.Destination == &vehicle);
	}
	{
		// Entering a cell (no techno): nothing asked, the path kept.
		Soldier soldier;
		Equip(soldier, kit.walking, &kit.computer);
		soldier.CurrentMission = Mission::Enter;
		soldier.PathDirections[0] = 3;
		soldier.InfantryClass::SetDestination(&At(7, 5), false);
		Check("entering a cell: the path kept, nothing asked", soldier.PathDirections[0] == 3
			&& soldier.Commands == 0 && soldier.Destination == &At(7, 5));
		// In radio contact already: as if not entering.
		soldier.RadioLinks.Items[0] = &someone;
		soldier.InfantryClass::SetDestination(&vehicle, false);
		Check("entering, in contact already: the path cleared, nothing asked", soldier.PathDirections[0] == -1
			&& soldier.Commands == 0 && soldier.Destination == &vehicle);
		soldier.RadioLinks.Items[0] = nullptr;
	}
	{
		// A busy vehicle: queued up for, the archive target cleared, the
		// soldier stays (no destination; the locomotor told to stop).
		Soldier soldier;
		FakeJumpjet * const jumpjet = Equip(soldier, kit.walking, &kit.computer);
		soldier.CurrentMission = Mission::Enter;
		soldier.PathDirections[0] = 3;
		soldier.ArchiveTarget = &At(1, 1);
		soldier.Destination = &At(2, 2);
		vehicle.RadioLinks.Items[0] = &someone;
		soldier.InfantryClass::SetDestination(&vehicle, false);
		Check("a busy vehicle: queued up for", soldier.QueueUpToEnter == &vehicle && soldier.ArchiveTarget == nullptr);
		Check("a busy vehicle: no destination, stopped", soldier.Destination == nullptr && jumpjet->Stops == 1
			&& jumpjet->Moves == 0 && soldier.Commands == 0 && soldier.PathDirections[0] == 3);
		vehicle.RadioLinks.Items[0] = nullptr;
		// The queued mission counts as well.
		soldier.CurrentMission = Mission::Guard;
		soldier.QueuedMission = Mission::Enter;
		soldier.QueueUpToEnter = nullptr;
		building.RadioLinks.Items[0] = &someone;
		soldier.InfantryClass::SetDestination(&building, false);
		Check("entering next, a busy building: queued up for", soldier.QueueUpToEnter == &building
			&& soldier.Destination == nullptr);
		building.RadioLinks.Items[0] = nullptr;
		// A busy soldier is only the archive target; it stays the
		// destination.
		soldier.QueueUpToEnter = nullptr;
		rider.RadioLinks.Items[0] = &someone;
		soldier.InfantryClass::SetDestination(&rider, false);
		Check("a busy soldier: the archive target, still the destination", soldier.ArchiveTarget == &rider
			&& soldier.QueueUpToEnter == nullptr && soldier.Destination == &rider && jumpjet->Moves == 1);
		rider.RadioLinks.Items[0] = nullptr;
	}
	{
		// A free vehicle: contact asked for.
		Soldier soldier;
		FakeJumpjet * const jumpjet = Equip(soldier, kit.walking, &kit.computer);
		soldier.CurrentMission = Mission::Enter;
		soldier.LinkAnswer = RadioCommand::AnswerNegative;
		soldier.InfantryClass::SetDestination(&vehicle, false);
		Check("refused contact: nothing more, the destination", soldier.Commands == 1
			&& soldier.LastCommand == RadioCommand::RequestLink && soldier.LastCommandTarget == &vehicle
			&& soldier.Sent.empty() && soldier.Destination == &vehicle && jumpjet->Moves == 1);
		// In contact, loading answered: the end (FootClass's body not
		// reached).
		soldier.Destination = nullptr;
		soldier.LinkAnswer = RadioCommand::AnswerPositive;
		soldier.LoadAnswer = RadioCommand::AnswerLoading;
		soldier.InfantryClass::SetDestination(&vehicle, false);
		Check("loading answered: no destination, no move", soldier.Commands == 2 && soldier.Sent.size() == 1
			&& soldier.Sent[0] == RadioCommand::RequestLoading && soldier.Destination == nullptr && jumpjet->Moves == 1);
		// Answered positively: on to it.
		soldier.Sent.clear();
		soldier.LoadAnswer = RadioCommand::AnswerPositive;
		soldier.InfantryClass::SetDestination(&vehicle, false);
		Check("positive: on to it, no unlink", soldier.Sent.size() == 1 && soldier.Destination == &vehicle
			&& jumpjet->Moves == 2);
		// Any other answer: the link is let go, then on to it.
		soldier.Sent.clear();
		soldier.Destination = nullptr;
		soldier.LoadAnswer = RadioCommand::AnswerNegative;
		soldier.InfantryClass::SetDestination(&vehicle, false);
		Check("negative: unlinked, on to it", soldier.Sent.size() == 2 && soldier.Sent[0] == RadioCommand::RequestLoading
			&& soldier.Sent[1] == RadioCommand::NotifyUnlink && soldier.Destination == &vehicle && jumpjet->Moves == 3);
	}
	Retire(building);
}

void TestWalkingJumpjet(Kit & kit)
{
	Register(false);
	{
		// Walking to a new place: it goes first in the NavQueue, and the
		// soldier is sent to its own cell.
		Soldier soldier;
		Equip(soldier, kit.jumper, &kit.computer);
		Walker * const walker = Walk(soldier);
		walker->IsMoving = true;
		soldier.InfantryClass::SetDestination(&At(9, 9), false);
		Check("walking: the destination queued", soldier.NavQueue.Count == 1 && soldier.NavQueue.Items[0] == &At(9, 9));
		Check("walking: sent to its own cell", soldier.Destination == &At(5, 5) && walker->Moves == 1
			&& MovedTo(walker->Last, Centre(5, 5)));
		soldier.InfantryClass::SetDestination(&At(10, 9), false);
		Check("again: at the head of the queue", soldier.NavQueue.Count == 2 && soldier.NavQueue.Items[0] == &At(10, 9)
			&& soldier.NavQueue.Items[1] == &At(9, 9));
		// On a bridge head: no destination.
		At(5, 5).Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
		soldier.InfantryClass::SetDestination(&At(11, 9), false);
		At(5, 5).Flags = 0;
		Check("on a bridge head: queued, no destination", soldier.NavQueue.Count == 3
			&& soldier.NavQueue.Items[0] == &At(11, 9) && soldier.Destination == nullptr);
		// At rest the walker does not queue.
		walker->IsMoving = false;
		soldier.InfantryClass::SetDestination(&At(6, 5), false);
		Check("a walker at rest: nothing queued", soldier.NavQueue.Count == 3 && soldier.Destination == &At(6, 5));
	}
	{
		// A walking type, or a moving jumpjet locomotor, does not queue.
		Soldier soldier;
		Equip(soldier, kit.walking, &kit.computer);
		Walker * const walker = Walk(soldier);
		walker->IsMoving = true;
		soldier.InfantryClass::SetDestination(&At(9, 9), false);
		Check("a walking type: nothing queued", soldier.NavQueue.Count == 0 && soldier.Destination == &At(9, 9));
		Soldier flyer;
		FakeJumpjet * const flying = Equip(flyer, kit.jumper, &kit.computer);
		flying->IsMoving = true;
		flyer.InfantryClass::SetDestination(&At(9, 9), false);
		Check("a moving jumpjet: nothing queued", flyer.NavQueue.Count == 0 && flyer.Destination == &At(9, 9));
	}
}

void TestAtRest(Kit & kit)
{
	Register(true);
	{
		// Four cells off: it flies.
		Soldier soldier;
		FakeJumpjet * const jumpjet = Equip(soldier, kit.jumper, &kit.computer);
		soldier.InfantryClass::SetDestination(&At(9, 5), false);
		Check("four cells off: flown", soldier.Locomotor == jumpjet && made == 0 && soldier.Destination == &At(9, 5)
			&& jumpjet->Moves == 1 && MovedTo(jumpjet->MovedTo, Centre(9, 5)));
		// Next door: it lands to walk.
		soldier.InfantryClass::SetDestination(&At(6, 5), false);
		Walker * const walker = static_cast<Walker *>(static_cast<WalkLocomotionClass *>(soldier.Locomotor));
		Check("next door: a walker made, now the soldier's", made == 1 && soldier.Locomotor != jumpjet);
		Check("the walker is linked, the jumpjet rides on it", walker->LinkedTo == &soldier && walker->Owner == &soldier
			&& walker->Piggybackee == jumpjet);
		Check("one reference each", walker->RefCount == 1 && jumpjet->RefCount == 1);
		Check("the walker heads there", soldier.Destination == &At(6, 5) && walker->Moves == 1
			&& MovedTo(walker->Last, Centre(6, 5)) && jumpjet->Moves == 1);
		// Four cells off again: the walker hands the jumpjet back and goes.
		soldier.InfantryClass::SetDestination(&At(9, 5), false);
		Check("four cells off again: the jumpjet back, the walker gone", soldier.Locomotor == jumpjet && gone == 1
			&& jumpjet->RefCount == 1 && jumpjet->Moves == 2 && soldier.Destination == &At(9, 5));
	}
	Register(true);
	{
		// A HoverAttack type flies even next door.
		Soldier soldier;
		FakeJumpjet * const jumpjet = Equip(soldier, kit.hoverer, &kit.computer);
		soldier.InfantryClass::SetDestination(&At(6, 5), false);
		Check("HoverAttack, next door: flown", soldier.Locomotor == jumpjet && made == 0 && jumpjet->Moves == 1);
	}
	{
		// A plain walker (nothing riding on it) told to fly stays as it is.
		Soldier soldier;
		Equip(soldier, kit.jumper, &kit.computer);
		Walker * const walker = Walk(soldier);
		soldier.InfantryClass::SetDestination(&At(9, 5), false);
		Check("a walker carrying nothing, far: kept", soldier.Locomotor == walker && walker->RefCount == 1
			&& walker->Moves == 1);
	}
	{
		// The flight starts where the locomotor heads (slot 19): a jumpjet
		// in the air bound for (8, 5) is next door to (9, 5).
		Soldier soldier;
		FakeJumpjet * const jumpjet = Equip(soldier, kit.jumper, &kit.computer);
		jumpjet->State = JumpjetLocomotionClass::Hovering;
		jumpjet->DestinationCoords = Centre(8, 5);
		made = 0;
		soldier.InfantryClass::SetDestination(&At(9, 5), false);
		Check("heading for the cell next door: lands to walk", made == 1 && soldier.Locomotor != jumpjet);
	}
	if constexpr (Fixes::Enabled) {
		// No walker can be made: a COM error in the executable; FIX
		// InfantryLandNoWalker keeps the jumpjet.
		Register(false);
		Soldier soldier;
		FakeJumpjet * const jumpjet = Equip(soldier, kit.jumper, &kit.computer);
		soldier.InfantryClass::SetDestination(&At(6, 5), false);
		Check("no walker: the jumpjet kept, heading there (fix)", soldier.Locomotor == jumpjet
			&& jumpjet->RefCount == 1 && jumpjet->Moves == 1 && soldier.Destination == &At(6, 5));
	}
}

void Rezone()
{
	MapClass & map = MapClass::Instance;
	map.Update_Pathfinding_1();
	for (int level = 0; level < 3; ++level) {
		map.RebuildSubzones(level);
	}
}

// Each subzone's parent, as w18l_footpatrol_test sets them up, so the path
// finder can walk the hierarchy.
void Parents()
{
	for (int y = 1; y < World::Side - 1; ++y) {
		for (int x = 1; x < World::Side - 1; ++x) {
			LevelAndPassabilityStruct2 const & entry = worldPointer->SubEntry(x, y);
			for (int level = 0; level < 2; ++level) {
				MapClass::Instance.SubzoneTracking[level].Items[entry.word_0[level]].unknown_word_18 =
					static_cast<unsigned short>(entry.word_0[level + 1]);
			}
		}
	}
}

bool Fly(Soldier & soldier, int fx, int fy, int tx, int ty)
{
	CellStruct from{static_cast<short>(fx), static_cast<short>(fy)};
	CellStruct to{static_cast<short>(tx), static_cast<short>(ty)};
	return soldier.InfantryClass::JumpjetShouldFly(&from, &to);
}

void TestShouldFly(Kit & kit)
{
	Soldier soldier;
	Equip(soldier, kit.jumper, &kit.computer);

	soldier.Height = 1;
	Check("in the air: fly, even in place", Fly(soldier, 5, 5, 5, 5));
	soldier.Height = 0;
	Check("on the ground, in place: walk", !Fly(soldier, 5, 5, 5, 5));
	Check("next door: walk", !Fly(soldier, 5, 5, 6, 6) && !Fly(soldier, 5, 5, 5, 4));
	Check("four off: fly", Fly(soldier, 5, 5, 9, 5) && Fly(soldier, 5, 5, 8, 9) && Fly(soldier, 9, 9, 5, 7));

	// Two off, the destination's cell raised out of the usable area (level
	// 20 against x + y = 14): fly. The start likewise.
	At(7, 7).Level = 20;
	Check("precondition: (7, 7) unusable", !MapClass::Instance.IsWithinUsableArea(CellStruct{7, 7}, true));
	Check("two off, the destination unusable: fly", Fly(soldier, 5, 5, 7, 7));
	Check("two off, the start unusable: fly", Fly(soldier, 7, 7, 5, 7));
	At(7, 7).Level = 0;

	// Two off: the trial path decides (more than 7 flies). Without the
	// subzone hierarchy the search finds nothing (0x7FFFFFFF).
	AStarClass::Instance.SetMapDimensions(MapClass::Instance.MapRect);
	AStarClass::Instance.AllocateLevelTables();
	CellStruct a{5, 5};
	CellStruct b{7, 5};
	CheckIs("precondition: no trial path", AStarClass::Instance.AttemptPath(&a, &b, &soldier, false, false,
		static_cast<MovementZone>(7)), 0x7FFFFFFF);
	Check("two off, no trial path: fly", Fly(soldier, 5, 5, 7, 5));
	Parents();
	int const steps = AStarClass::Instance.AttemptPath(&a, &b, &soldier, false, false, static_cast<MovementZone>(7));
	Check("precondition: a trial path of at most 7", steps <= 7);
	Check("two off, a short trial path: walk", !Fly(soldier, 5, 5, 7, 5));
	Check("three off, a short trial path: walk", !Fly(soldier, 5, 5, 8, 8));

	// A wall across row 7: (5, 6) and (5, 8) in different zones, two off.
	Check("before the wall: walk", !Fly(soldier, 5, 6, 5, 8));
	for (int x = 0; x < World::Side; ++x) {
		worldPointer->Entry(x, 7).CellPassability = 7;
	}
	Rezone();
	CellStruct above{5, 6};
	CellStruct below{5, 8};
	Check("precondition: the wall parts the zones",
		!MapClass::Instance.AreCellsInSameZone(&above, &below, 7, false, false, false));
	Check("different zones: fly", Fly(soldier, 5, 6, 5, 8));
	worldPointer->Reset();
	Parents();

	// A human's soldier at a tunnel mouth walks; a computer's flies.
	int const tubes = TubeClass::ArrayCount;
	TubeClass::ArrayCount = 1;
	At(5, 5).TubeIndex = 0;
	At(5, 5).Land = LandType::Tunnel;
	Check("a computer's at a tunnel mouth: fly", Fly(soldier, 5, 5, 9, 5));
	soldier.Owner = &kit.human;
	Check("a human's at a tunnel mouth: walk", !Fly(soldier, 5, 5, 9, 5));
	// (The cells beside the tunnel are mouths too; (9, 9) is away from it.)
	Check("a human's away from it: fly", Fly(soldier, 9, 9, 5, 9));
	if constexpr (Fixes::Enabled) { // read through null in the executable
		soldier.Owner = nullptr;
		Check("no owner at a tunnel mouth: fly (fix)", Fly(soldier, 5, 5, 9, 5));
	}
	At(5, 5).TubeIndex = -1;
	At(5, 5).Land = LandType::Clear;
	TubeClass::ArrayCount = tubes;
	soldier.Owner = &kit.computer;
}

} // namespace

int main()
{
	RulesToTheEnd(); // infantry types die announcing themselves to the rules (0x524D70)
	static World world;
	worldPointer = &world;
	static Kit kit;
	TestRefusals(kit);
	TestRocker(kit);
	TestStop(kit);
	TestStandUp(kit);
	TestEnter(kit);
	TestWalkingJumpjet(kit);
	TestAtRest(kit);
	TestShouldFly(kit);
	Platform_ClearComClasses();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w21a_infantrydest: all passed\n");
	return 0;
}
