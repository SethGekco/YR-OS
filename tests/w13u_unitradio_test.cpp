// UnitClass::ReceiveCommand (slot 101; wave 13b, upper range), run by its
// qualified name on the wave 10a ground: the transport's and harvester's
// radio. Expected values by hand from the disassembly (the jump table at
// 0x737B54 / 0x737B78 read for the cases). The vehicle's outgoing radio
// (slots 157 to 159), its destination (slot 288), its scatter (slot 93)
// and whether it is in the air (slot 117) are recorded or scripted by the
// test unit; FootClass's body (and the bodies below it) are the converted
// ones, so their own messages (RequestTether for NotifyBeginLoad and
// RequestDockRefinery) come first in the record.
// VERIFIES 0x737430
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "housetype/housetypeclass.h"
#include "mission/missioncontrolclass.h"
#include "tube/tubeclass.h"

#include <cstdio>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

struct Message
{
	RadioCommand Command;
	TechnoClass * Target;
};

struct Scattered
{
	CoordStruct Coords;
	bool IgnoreMission;
	bool IgnoreDestination;
};

struct Bus : FakeUnit
{
	RadioCommand SendCommand(RadioCommand command, TechnoClass * target) override
	{
		Out.push_back(Message{command, target});
		return command == RadioCommand::QueryMoving ? MovingAnswer : RadioCommand::AnswerPositive;
	}
	RadioCommand SendCommandWithData(RadioCommand command, AbstractClass *& data, TechnoClass * target) override
	{
		++WithData;
		LastWithData = command;
		LastWithDataData = data;
		LastWithDataTarget = target;
		return WithDataAnswer;
	}
	RadioCommand SendToFirstLink(RadioCommand command) override
	{
		ToFirst.push_back(command);
		return RadioCommand::AnswerPositive;
	}
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		Destinations.push_back(destination);
		LastDestinationFlag = unknown;
	}
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		Scatters.push_back(Scattered{coords, ignoreMission, ignoreDestination});
	}
	bool IsInAir() const override { return InAir; }

	bool HasSent(RadioCommand command, TechnoClass * target) const
	{
		for (Message const & s : Out) {
			if (s.Command == command && s.Target == target) {
				return true;
			}
		}
		return false;
	}
	void Forget()
	{
		Out.clear();
		ToFirst.clear();
		Destinations.clear();
		WithData = 0;
	}

	std::vector<Message> Out;
	std::vector<RadioCommand> ToFirst;
	std::vector<AbstractClass *> Destinations;
	bool LastDestinationFlag = false;
	RadioCommand MovingAnswer = RadioCommand::AnswerPositive;
	int WithData = 0;
	RadioCommand LastWithData = RadioCommand::AnswerInvalid;
	AbstractClass * LastWithDataData = nullptr;
	TechnoClass * LastWithDataTarget = nullptr;
	RadioCommand WithDataAnswer = RadioCommand::AnswerPositive;
	std::vector<Scattered> Scatters;
	bool InAir = false;
};

// A motor whose turns are recorded.
struct Turner : Motor
{
	void OPENYR_SYSTEM_CALL Do_Turn(DirStruct facing) override
	{
		++Turns;
		LastTurn = facing.Raw;
	}
	int Turns = 0;
	unsigned short LastTurn = 0;
};

// YRpp names, in objectclass.h's RadioCommand since wave 14a.
constexpr RadioCommand Loading = RadioCommand::RequestLoading;
constexpr RadioCommand MoveTo = RadioCommand::RequestMoveTo;
constexpr RadioCommand CompleteEnter = RadioCommand::RequestCompleteEnter;
constexpr RadioCommand Tote = RadioCommand::QueryCanTote;

struct Rig
{
	HouseTypeClass Country;
	HouseClass House;
	HouseClass Enemy;
	UnitTypeClass Type;
	UnitTypeClass RiderType;
	Bus Unit;
	Bus Rider;
	Turner Motor;
	Rig()
	{
		House.Type = &Country;
		House.ArrayIndex = 0;
		Enemy.Type = &Country;
		Enemy.ArrayIndex = 1;
		Type.Passengers = 3;
		Type.SizeLimit = 2.0;
		Type.DeployTime = 0.5;
		RiderSize() = 1.0;
		Unit.Type = &Type;
		Unit.Owner = &House;
		Rider.Type = &RiderType;
		Rider.Owner = &House;
		Place(Unit, Centre(5, 5));
		Place(Rider, Centre(6, 5));
		Unit.LastMapCoords = CellStruct{5, 5};
		Rider.LastMapCoords = CellStruct{6, 5};
		Unit.Locomotor = &Motor;
		Motor.LinkedTo = &Unit;
	}
	~Rig()
	{
		Unit.Locomotor = nullptr;
		Unit.RadioLinks.Items[0] = nullptr;
		Unit.Type = nullptr;
		Unit.Owner = nullptr;
		Rider.Type = nullptr;
		Rider.Owner = nullptr;
	}
	// The type's Size field (UnitTypeClass's Size() slot hides it).
	double & RiderSize() { return static_cast<TechnoTypeClass &>(RiderType).Size; }
	RadioCommand Ask(RadioCommand command, TechnoClass * from)
	{
		AbstractClass * data = nullptr;
		return Unit.UnitClass::ReceiveCommand(from, command, data);
	}
};

void TestUnlinkAndLoad()
{
	Rig r;
	// NotifyUnlink: Return becomes Guard.
	r.Unit.CurrentMission = Mission::Return;
	r.Unit.QueuedMission = Mission::None;
	Check("unlink: positive", r.Ask(RadioCommand::NotifyUnlink, &r.Rider) == RadioCommand::AnswerPositive);
	Check("unlink: Return queues Guard", r.Unit.QueuedMission == Mission::Guard);
	r.Unit.CurrentMission = Mission::Move;
	r.Unit.QueuedMission = Mission::None;
	r.Ask(RadioCommand::NotifyUnlink, &r.Rider);
	Check("unlink: Move queues nothing", r.Unit.QueuedMission == Mission::None);

	// NotifyBeginLoad: stopped, no target, Sleep; not tethered: a link
	// asked of the rider and a tether of the first link.
	r.Unit.CurrentMission = Mission::Guard;
	r.Unit.TargetsSet = 0;
	r.Unit.Forget();
	Check("begin load: positive", r.Ask(RadioCommand::NotifyBeginLoad, &r.Rider) == RadioCommand::AnswerPositive);
	Check("begin load: no destination", r.Unit.Destinations.size() == 1 && r.Unit.Destinations[0] == nullptr
		&& r.Unit.LastDestinationFlag);
	Check("begin load: no target", r.Unit.TargetsSet == 1 && r.Unit.LastTargetSet == nullptr);
	Check("begin load: Sleep", r.Unit.QueuedMission == Mission::Sleep);
	Check("begin load: FootClass's tether, then the link", r.Unit.Out.size() == 2
		&& r.Unit.Out[0].Command == RadioCommand::RequestTether && r.Unit.Out[1].Command == RadioCommand::RequestLink
		&& r.Unit.Out[1].Target == &r.Rider);
	Check("begin load: the first link tethered", r.Unit.ToFirst.size() == 1
		&& r.Unit.ToFirst[0] == RadioCommand::RequestTether);
	// Tethered to a first link: nothing asked.
	r.Unit.IsTether = true;
	r.Unit.RadioLinks.Items[0] = &r.Rider;
	r.Unit.Forget();
	r.Ask(RadioCommand::NotifyBeginLoad, &r.Rider);
	Check("begin load: tethered, linked", r.Unit.Out.size() == 1 && r.Unit.ToFirst.empty());
	// Tethered without a link: asked.
	r.Unit.RadioLinks.Items[0] = nullptr;
	r.Unit.Forget();
	r.Ask(RadioCommand::NotifyBeginLoad, &r.Rider);
	Check("begin load: tethered, no link", r.Unit.Out.size() == 2 && r.Unit.ToFirst.size() == 1);
	r.Unit.IsTether = false;
}

void TestLoading()
{
	Rig r;
	int const zone = MapClass::Instance.GetMovementZoneType(CellStruct{5, 5}, static_cast<MovementZone>(0), false);
	Check("fixture: the vehicle's cell has a zone", zone != -1
		&& zone == MapClass::Instance.GetMovementZoneType(CellStruct{6, 5}, static_cast<MovementZone>(0), false));

	// Moving under Move: refused.
	r.Unit.CurrentMission = Mission::Move;
	r.Motor.Moving = true;
	Check("loading: moving under Move", r.Ask(Loading, &r.Rider) == RadioCommand::AnswerNegative);
	r.Motor.Moving = false;
	Check("loading: still under Move goes on", r.Ask(Loading, &r.Rider) == RadioCommand::AnswerPositive);
	r.Unit.CurrentMission = Mission::Guard;

	// Too heavy: refused before anything is sent.
	r.RiderSize() = 3.5;
	r.Unit.Forget();
	Check("loading: too big for the room", r.Ask(Loading, &r.Rider) == RadioCommand::AnswerNegative && r.Unit.Out.empty());
	r.Type.SizeLimit = 5.0;
	r.Type.Passengers = 4;
	r.RiderSize() = 4.5;
	Check("loading: over SizeLimit", r.Ask(Loading, &r.Rider) == RadioCommand::AnswerNegative);
	r.Type.SizeLimit = 2.0;
	r.Type.Passengers = 3;
	r.RiderSize() = 1.0;

	// Fits, no link: one asked; same zone, dry ground: the rider asked
	// whether it moves, then told to come (the vehicle as data).
	r.Unit.Forget();
	r.Unit.MovingAnswer = RadioCommand::AnswerPositive;
	r.Unit.WithDataAnswer = RadioCommand::AnswerPositive;
	Check("loading: positive", r.Ask(Loading, &r.Rider) == RadioCommand::AnswerPositive);
	Check("loading: link asked first", !r.Unit.Out.empty() && r.Unit.Out[0].Command == RadioCommand::RequestLink
		&& r.Unit.Out[0].Target == &r.Rider);
	Check("loading: moving asked", r.Unit.HasSent(RadioCommand::QueryMoving, &r.Rider));
	Check("loading: told to come", r.Unit.WithData == 1 && r.Unit.LastWithData == MoveTo
		&& r.Unit.LastWithDataData == &r.Unit && r.Unit.LastWithDataTarget == &r.Rider);
	Check("loading: no unlink", !r.Unit.HasSent(RadioCommand::NotifyUnlink, &r.Rider) && r.Unit.Destinations.empty());
	// Refused: unlinked.
	r.Unit.Forget();
	r.Unit.WithDataAnswer = RadioCommand::AnswerNegative;
	r.Ask(Loading, &r.Rider);
	Check("loading: refused come, unlinked", r.Unit.HasSent(RadioCommand::NotifyUnlink, &r.Rider));
	// The rider moving: not told.
	r.Unit.Forget();
	r.Unit.MovingAnswer = RadioCommand::AnswerNegative;
	r.Ask(Loading, &r.Rider);
	Check("loading: a moving rider is not told", r.Unit.WithData == 0);
	r.Unit.MovingAnswer = RadioCommand::AnswerPositive;
	// Busy (+0x6AF), tethered or moving: not asked.
	r.Unit.unknown_bool_6AF = true;
	r.Unit.Forget();
	r.Ask(Loading, &r.Rider);
	Check("loading: busy, not asked", !r.Unit.HasSent(RadioCommand::QueryMoving, &r.Rider));
	r.Unit.unknown_bool_6AF = false;
	r.Unit.IsTether = true;
	r.Unit.Forget();
	r.Ask(Loading, &r.Rider);
	Check("loading: tethered, not asked", !r.Unit.HasSent(RadioCommand::QueryMoving, &r.Rider));
	r.Unit.IsTether = false;
	// Already linked to the rider: no link asked, no size check.
	r.Unit.RadioLinks.Items[0] = &r.Rider;
	r.Unit.Forget();
	r.Ask(Loading, &r.Rider);
	Check("loading: the first link, no link asked", !r.Unit.HasSent(RadioCommand::RequestLink, &r.Rider));
	// A link (another) held: none asked either.
	r.Unit.RadioLinks.Items[0] = &r.Unit;
	r.Unit.Forget();
	r.Ask(Loading, &r.Rider);
	Check("loading: linked elsewhere, no link asked", !r.Unit.HasSent(RadioCommand::RequestLink, &r.Rider));
	r.Unit.RadioLinks.Items[0] = nullptr;

	// A rider in another zone (a non-foot answers -1): driven to, 14.
	FakeBuilding hut;
	BuildingTypeClass hutType;
	hut.Type = &hutType;
	hut.Owner = &r.House;
	r.Unit.Forget();
	Check("loading: another zone answers 14", r.Ask(Loading, &hut) == Loading);
	Check("loading: driven to", r.Unit.Destinations.size() == 1 && r.Unit.Destinations[0] == &hut
		&& r.Unit.LastDestinationFlag);
	// The vehicle on water: driven to, 14.
	world->At(5, 5).Land = LandType::Water;
	r.Unit.Forget();
	Check("loading: on water answers 14", r.Ask(Loading, &r.Rider) == Loading && r.Unit.Destinations.size() == 1
		&& r.Unit.Destinations[0] == &r.Rider);
	// With a destination: no zone or water check.
	r.Unit.Destination = &hut;
	r.Unit.Forget();
	Check("loading: with a destination, positive", r.Ask(Loading, &r.Rider) == RadioCommand::AnswerPositive
		&& r.Unit.Destinations.empty());
	// ... where a non-transport gets FootClass's answer (the rider is the
	// first link, so no size check stops it first).
	r.Type.Passengers = 0;
	r.Unit.RadioLinks.Items[0] = &r.Rider;
	r.Unit.Forget();
	AbstractClass * data = nullptr;
	RadioCommand const foot = r.Unit.FootClass::ReceiveCommand(&r.Rider, Loading, data);
	r.Unit.Forget();
	Check("loading: no room, FootClass's answer", r.Ask(Loading, &r.Rider) == foot && r.Unit.WithData == 0);
	r.Type.Passengers = 3;
	r.Unit.RadioLinks.Items[0] = nullptr;
	r.Unit.Destination = nullptr;
	world->At(5, 5).Land = LandType::Clear;
	hut.Type = nullptr;
	hut.Owner = nullptr;
}

void TestCanEnter()
{
	Rig r;
	Check("can enter: fits", r.Ask(RadioCommand::QueryCanEnter, &r.Rider) == RadioCommand::AnswerPositive);
	r.RiderSize() = 3.5;
	r.Type.SizeLimit = 5.0;
	Check("can enter: no room", r.Ask(RadioCommand::QueryCanEnter, &r.Rider) == RadioCommand::AnswerNegative);
	r.Type.SizeLimit = 2.0;
	r.RiderSize() = 3.0;
	r.Type.Passengers = 4;
	Check("can enter: over SizeLimit", r.Ask(RadioCommand::QueryCanEnter, &r.Rider) == RadioCommand::AnswerNegative);
	r.Type.SizeLimit = 3.0;
	Check("can enter: at SizeLimit", r.Ask(RadioCommand::QueryCanEnter, &r.Rider) == RadioCommand::AnswerPositive);
	r.Type.SizeLimit = 2.0;
	r.Type.Passengers = 3;
	r.RiderSize() = 1.0;
	r.Type.Passengers = 0;
	Check("can enter: no transport", r.Ask(RadioCommand::QueryCanEnter, &r.Rider) == RadioCommand::AnswerInvalid);
	r.Type.Passengers = 3;
	Check("can enter: no one", r.Ask(RadioCommand::QueryCanEnter, nullptr) == RadioCommand::AnswerInvalid);
	r.Rider.Owner = &r.Enemy;
	Check("can enter: a stranger", r.Ask(RadioCommand::QueryCanEnter, &r.Rider) == RadioCommand::AnswerInvalid);
	r.Rider.Owner = &r.House;
	r.Unit.InAir = true;
	Check("can enter: in the air", r.Ask(RadioCommand::QueryCanEnter, &r.Rider) == RadioCommand::AnswerInvalid);
	r.Unit.InAir = false;
	r.Rider.MindControlledByAUnit = true;
	Check("can enter: mind-controlled", r.Ask(RadioCommand::QueryCanEnter, &r.Rider) == RadioCommand::AnswerInvalid);
	r.Rider.MindControlledByAUnit = false;
	FakeUnit drone;
	r.Rider.ParasiteEatingMe = &drone;
	Check("can enter: eaten", r.Ask(RadioCommand::QueryCanEnter, &r.Rider) == RadioCommand::AnswerInvalid);
	r.Rider.ParasiteEatingMe = nullptr;
	// A capture manager controlling nothing does not stop it.
	CaptureManagerClass manager(&r.Rider, 1, false);
	r.Rider.CaptureManager = &manager;
	Check("can enter: a manager with none", r.Ask(RadioCommand::QueryCanEnter, &r.Rider) == RadioCommand::AnswerPositive);
	r.Rider.CaptureManager = nullptr;
	// Over a building: no answer.
	BuildingTypeClass hutType;
	FakeBuilding hut;
	hut.Type = &hutType;
	hut.Owner = &r.House;
	CellClass & cell = world->At(5, 5);
	cell.FirstObject = &hut;
	hut.NextObject = nullptr;
	Game::IsActive = true; // GetBuilding looks only in a running game
	Check("can enter: over a building", r.Ask(RadioCommand::QueryCanEnter, &r.Rider) == RadioCommand::AnswerInvalid);
	Game::IsActive = false;
	cell.FirstObject = nullptr;
	hut.Type = nullptr;
	hut.Owner = nullptr;
}

void TestCompleteDockLeave()
{
	Rig r;
	// RequestCompleteEnter: answers 5; a full load closes the door.
	r.Unit.UnloadTimer.State1 = false;
	r.Unit.UnloadTimer.State2 = true;
	Check("complete: answers 5", r.Ask(CompleteEnter, &r.Rider) == RadioCommand::unknown_5);
	Check("complete: not full, door open", !r.Unit.UnloadTimer.State1 && r.Unit.UnloadTimer.State2);
	r.Unit.Passengers.FirstPassenger = &r.Rider;
	r.Unit.Passengers.NumPassengers = 1;
	r.Rider.NextObject = nullptr;
	r.Type.Passengers = 1;
	Check("complete: full answers 5", r.Ask(CompleteEnter, &r.Rider) == RadioCommand::unknown_5);
	Check("complete: full, door closing", r.Unit.UnloadTimer.State1 && !r.Unit.UnloadTimer.State2
		&& r.Unit.UnloadTimer.Rate2 == 450);
	r.Unit.Passengers.FirstPassenger = nullptr;
	r.Unit.Passengers.NumPassengers = 0;
	r.Type.Passengers = 3;

	// RequestDockRefinery: a turn to 0x4000 first.
	r.Unit.PrimaryFacing.SetCurrent(DirStruct{});
	r.Unit.Forget();
	Check("dock: turning answers positive", r.Ask(RadioCommand::RequestDockRefinery, &r.Rider) == RadioCommand::AnswerPositive);
	Check("dock: turned to 0x4000", r.Motor.Turns == 1 && r.Motor.LastTurn == 0x4000);
	Check("dock: FootClass's tether first", !r.Unit.Out.empty() && r.Unit.Out[0].Command == RadioCommand::RequestTether);
	// Facing the dock, still, tethered to a building, entering: told 21.
	r.Unit.PrimaryFacing.SetCurrent(Dir(0x4000));
	BuildingTypeClass refineryType;
	FakeBuilding refinery;
	refinery.Type = &refineryType;
	refinery.Owner = &r.House;
	r.Unit.RadioLinks.Items[0] = &refinery;
	r.Unit.IsTether = true;
	r.Unit.CurrentMission = Mission::Enter;
	r.Unit.Forget();
	Check("dock: in place answers positive", r.Ask(RadioCommand::RequestDockRefinery, &r.Rider) == RadioCommand::AnswerPositive);
	Check("dock: no turn", r.Motor.Turns == 1);
	Check("dock: the refinery told", r.Unit.HasSent(CompleteEnter, &refinery));
	// Busy (+0x6AF): no turn either, and the message still goes.
	r.Unit.PrimaryFacing.SetCurrent(DirStruct{});
	r.Unit.unknown_bool_6AF = true;
	r.Unit.Forget();
	r.Ask(RadioCommand::RequestDockRefinery, &r.Rider);
	Check("dock: busy, no turn, told", r.Motor.Turns == 1 && r.Unit.HasSent(CompleteEnter, &refinery));
	r.Unit.unknown_bool_6AF = false;
	r.Unit.PrimaryFacing.SetCurrent(Dir(0x4000));
	// Moving, not entering, untethered, or a non-building link: not told.
	r.Motor.Moving = true;
	r.Unit.Forget();
	r.Ask(RadioCommand::RequestDockRefinery, &r.Rider);
	Check("dock: moving, not told", !r.Unit.HasSent(CompleteEnter, &refinery));
	r.Motor.Moving = false;
	r.Unit.CurrentMission = Mission::Guard;
	r.Unit.Forget();
	r.Ask(RadioCommand::RequestDockRefinery, &r.Rider);
	Check("dock: not entering, not told", !r.Unit.HasSent(CompleteEnter, &refinery));
	r.Unit.CurrentMission = Mission::Enter;
	r.Unit.IsTether = false;
	r.Unit.Forget();
	r.Ask(RadioCommand::RequestDockRefinery, &r.Rider);
	Check("dock: untethered, not told", !r.Unit.HasSent(CompleteEnter, &refinery));
	r.Unit.IsTether = true;
	r.Unit.RadioLinks.Items[0] = &r.Rider;
	r.Unit.Forget();
	r.Ask(RadioCommand::RequestDockRefinery, &r.Rider);
	Check("dock: a vehicle link, not told", !r.Unit.HasSent(CompleteEnter, &r.Rider));
	r.Unit.RadioLinks.Items[0] = nullptr;
	r.Unit.IsTether = false;
	r.Unit.CurrentMission = Mission::Guard;
	refinery.Type = nullptr;
	refinery.Owner = nullptr;

	// NotifyLeave: an unloading harvester scatters and harvests.
	r.Type.Harvester = true;
	r.Unit.Unloading = true;
	r.Unit.CurrentMission = Mission::Guard;
	r.Unit.QueuedMission = Mission::None;
	r.Ask(RadioCommand::NotifyLeave, &r.Rider);
	Check("leave: unloaded", !r.Unit.Unloading);
	// Its own scatter first (anywhere, true, false), then FootClass's.
	Check("leave: scattered anywhere", !r.Unit.Scatters.empty() && r.Unit.Scatters[0].Coords == CoordStruct{0, 0, 0}
		&& r.Unit.Scatters[0].IgnoreMission && !r.Unit.Scatters[0].IgnoreDestination);
	Check("leave: Harvest", r.Unit.QueuedMission == Mission::Harvest || r.Unit.CurrentMission == Mission::Harvest);
	// Not unloading, or not a harvester: no scatter of its own.
	r.Unit.QueuedMission = Mission::None;
	r.Unit.CurrentMission = Mission::Guard;
	r.Unit.Scatters.clear();
	r.Ask(RadioCommand::NotifyLeave, &r.Rider);
	Check("leave: not unloading, no own scatter", r.Unit.Scatters.empty() || r.Unit.Scatters[0].IgnoreDestination);
	r.Type.Harvester = false;
	r.Type.Weeder = true;
	r.Unit.Unloading = true;
	r.Ask(RadioCommand::NotifyLeave, &r.Rider);
	Check("leave: a weeder too", !r.Unit.Unloading);
	r.Type.Weeder = false;
	r.Unit.Unloading = true;
	r.Unit.Scatters.clear();
	r.Ask(RadioCommand::NotifyLeave, &r.Rider);
	Check("leave: others keep Unloading", r.Unit.Unloading
		&& (r.Unit.Scatters.empty() || r.Unit.Scatters[0].IgnoreDestination));
	r.Unit.Unloading = false;
}

void TestTote()
{
	Rig r;
	r.Unit.CurrentMission = Mission::Guard;
	Check("tote: positive", r.Ask(Tote, nullptr) == RadioCommand::AnswerPositive);
	r.Unit.InAir = true;
	Check("tote: in the air", r.Ask(Tote, nullptr) == RadioCommand::AnswerInvalid);
	r.Unit.InAir = false;
	r.Unit.CurrentMission = Mission::Unload;
	Check("tote: unloading", r.Ask(Tote, nullptr) == RadioCommand::AnswerNegative);
	r.Unit.CurrentMission = Mission::Guard;
	r.Unit.IsTether = true;
	Check("tote: tethered", r.Ask(Tote, nullptr) == RadioCommand::AnswerNegative);
	r.Unit.IsTether = false;
	// In a tunnel (its destination the tube's exit, which GetDestination
	// reads): a real tube, kept in the array.
	CellStruct const entrance{8, 8};
	new TubeClass(&entrance, 2);
	r.Unit.TubeIndex = static_cast<signed char>(TubeClass::Array.Count - 1);
	Check("tote: in a tunnel", r.Ask(Tote, nullptr) == RadioCommand::AnswerNegative);
	r.Unit.TubeIndex = -1;
	// A bridgehead under it that it is not on.
	world->At(5, 5).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	Check("tote: at a bridgehead", r.Ask(Tote, nullptr) == RadioCommand::AnswerNegative);
	world->At(5, 5).Flags = 0;

	// Anything else: FootClass's answer (a redraw request: positive).
	AbstractClass * data = nullptr;
	RadioCommand const foot = r.Unit.FootClass::ReceiveCommand(&r.Rider, RadioCommand::RequestRedraw, data);
	Check("other: FootClass's answer", r.Ask(RadioCommand::RequestRedraw, &r.Rider) == foot
		&& foot == RadioCommand::AnswerPositive);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World w;
	world = &w;
	TestUnlinkAndLoad();
	TestLoading();
	TestCanEnter();
	TestCompleteDockLeave();
	TestTote();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
