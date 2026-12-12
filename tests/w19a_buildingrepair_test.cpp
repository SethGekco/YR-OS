// A building's repair mission (wave 19a, foundation): BuildingClass::
// Mission_Repair for a construction yard, a hospital, an armory, an
// airfield (UnitReload) and a service depot (UnitRepair) through its three
// statuses, and the 15 of a building that is none of them.
//
// Expected values by hand from the disassembly, on the wave 10a world.
// The building's radio (slots 157 and 158), mission queue, kick-out, exit
// cell and dock distance are scripted and record their calls; the units'
// mission queue, destination, sale and idling are recorders, their
// locomotor a motor whose power and motion the test sets. The animations
// are real (BuildingClass::PlayAnim): ALPHA is each slot's plain name,
// BETA its damaged one. The rates are exact in binary: the mission
// control's Rate 0.5 (450 frames), ReloadRate 0.25 (225), IRepairRate and
// URepairRate 1/64 (14.0625 progress steps: done at 15, not at 14). Not
// exercised: a bunker's update (UpdateBunker, tested in w12l_bunker) and
// the sounds and voices (no audio here). A null first link at the armory
// and a depot's unit without a locomotor are tried only in a build with
// the fixes (the executable faults, or raises a COM error).
// VERIFIES 0x44B780
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "radar/radareventclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <cstring>
#include <map>
#include <utility>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

unsigned char const UnitFlags = static_cast<unsigned char>(AbstractFlag::Techno)
	| static_cast<unsigned char>(AbstractFlag::Object) | static_cast<unsigned char>(AbstractFlag::Foot);

AnimTypeClass * typeItems[2];

AnimTypeClass & Named(int index, char const * id)
{
	static AnimTypeClass types[2];
	AnimTypeClass & type = types[index];
	std::strcpy(type.ID, id);
	type.End = 10;
	type.LoopEnd = 8;
	type.LoopCount = 2;
	type.Rate = 3;
	typeItems[index] = &type;
	return type;
}

using Queue = std::vector<std::pair<Mission, bool>>;

// The building: its radio, mission queue, kick-out, exit cell and dock
// distance scripted.
struct Depot : FakeBuilding
{
	RadioCommand SendToFirstLink(RadioCommand command) override
	{
		Sent.push_back(command);
		auto const found = FirstAnswers.find(command);
		return found == FirstAnswers.end() ? RadioCommand::AnswerInvalid : found->second;
	}
	RadioCommand SendCommand(RadioCommand command, TechnoClass * target) override
	{
		Told.emplace_back(command, target);
		auto const found = Answers.find(std::make_pair(target, command));
		return found == Answers.end() ? RadioCommand::AnswerInvalid : found->second;
	}
	void QueueMission(Mission mission, bool start) override { Queued.emplace_back(mission, start); }
	int KickOutUnit(TechnoClass * techno, CellStruct cell) override
	{
		Kicked.push_back(techno);
		KickedCell = cell;
		return 0;
	}
	int DistanceToDockingCoord(ObjectClass *) const override
	{
		++DistanceAsked;
		return Distance;
	}
	CellStruct * FindExitCell(CellStruct * result, TechnoClass * techno, CellStruct) const override
	{
		ExitAskedFor = techno;
		*result = Exit;
		return result;
	}
	void Forget()
	{
		Sent.clear();
		FirstAnswers.clear();
		Told.clear();
		Answers.clear();
		Queued.clear();
		Kicked.clear();
		KickedCell = CellStruct{-1, -1};
		DistanceAsked = 0;
		Distance = 0;
		ExitAskedFor = nullptr;
		Exit = CellStruct{0, 0};
	}

	std::vector<RadioCommand> Sent;
	std::map<RadioCommand, RadioCommand> FirstAnswers;
	std::vector<std::pair<RadioCommand, TechnoClass *>> Told;
	std::map<std::pair<TechnoClass *, RadioCommand>, RadioCommand> Answers;
	Queue Queued;
	std::vector<TechnoClass *> Kicked;
	CellStruct KickedCell{-1, -1};
	mutable int DistanceAsked = 0;
	int Distance = 0;
	mutable TechnoClass * ExitAskedFor = nullptr;
	CellStruct Exit{0, 0};
};

// A unit whose mission queue, destination, sale and idling are recorded.
struct Car : Vehicle
{
	void QueueMission(Mission mission, bool start) override { Queued.emplace_back(mission, start); }
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		++DestinationsGiven;
		Given = destination;
		GivenFlag = unknown;
	}
	void Sell(int control) override { Sold.push_back(control); }
	bool EnterIdleMode(bool initial, bool unused) override
	{
		Idled.emplace_back(initial, unused);
		return false;
	}
	void ForceMission(Mission mission) override { Forced.push_back(mission); }
	void ProceedToNextPlanningWaypoint() override { ++NextWaypoints; }
	void Forget()
	{
		Queued.clear();
		DestinationsGiven = 0;
		Given = nullptr;
		GivenFlag = false;
		Sold.clear();
		Idled.clear();
		Forced.clear();
		NextWaypoints = 0;
	}

	Queue Queued;
	int DestinationsGiven = 0;
	AbstractClass * Given = nullptr;
	bool GivenFlag = false;
	std::vector<int> Sold;
	std::vector<std::pair<bool, bool>> Idled;
	std::vector<Mission> Forced;
	int NextWaypoints = 0;
};

// A motor whose power switches are counted, with its holder's reference.
struct DepotMotor : Motor
{
	DepotMotor() { RefCount = 1; }
	bool OPENYR_SYSTEM_CALL Power_On() override
	{
		++Ons;
		Powered = true;
		return true;
	}
	bool OPENYR_SYSTEM_CALL Power_Off() override
	{
		++Offs;
		Powered = false;
		return false;
	}
	int Ons = 0;
	int Offs = 0;
};

struct Things
{
	HouseTypeClass Country;
	HouseClass Human;
	HouseClass Computer;
	BuildingTypeClass Type;
	UnitTypeClass CarType;
	Car Unit;
	Car Other;
	Car Third;
	DepotMotor Loco;
	CellStruct Foundation[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
	TechnoClass * Links[8] = {};
	Depot * Building = nullptr;
};

Things * things = nullptr;

void Name(BuildingTypeClass & type, BuildingAnimSlot slot, char const * anim, char const * damaged)
{
	BuildingTypeClass::BuildingAnimData & data = type.BuildingAnim[static_cast<int>(slot)];
	std::strcpy(data.Anim, anim);
	std::strcpy(data.Damaged, damaged);
}

AnimClass *& Slot(BuildingClass & building, BuildingAnimSlot slot)
{
	return building.Anims[static_cast<int>(slot)];
}

// Whether `slot` holds an animation of `type`.
bool Holds(BuildingClass & building, BuildingAnimSlot slot, AnimTypeClass const & type)
{
	AnimClass const * const anim = Slot(building, slot);
	return anim != nullptr && anim->Type == &type;
}

int anims = 0;
int destroyed = 0;
int events = 0;

// The building at (5, 5), healthy, repairing, status 0, none of the
// kinds; one link (the unit, healthy, human-owned, at (5, 6), its motor
// powered and at rest); the other two units unlinked.
Depot & Fresh()
{
	world->Reset();
	world->Rules.ConditionYellow = 0.5;
	world->Rules.unknown_double_16F8 = 1.0;
	world->Rules.IRepairRate = 1.0 / 64;
	world->Rules.URepairRate = 1.0 / 64;
	world->Rules.ReloadRate = 0.25;
	world->Rules.HealCrateSound = -1;
	MissionControlClass::Array[static_cast<int>(Mission::Repair)].Rate = 0.5;
	SessionClass::Instance.GameMode = 0;
	Things & t = *things;
	t.Human.Type = &t.Country;
	t.Human.IsHumanPlayer = true;
	t.Computer.Type = &t.Country;
	t.Computer.IsHumanPlayer = false;
	t.Computer.IsInPlayerControl = false;

	BuildingTypeClass & type = t.Type;
	type.Strength = 100;
	type.FoundationData = t.Foundation;
	type.Ammo = -1;
	type.Bunker = false;
	type.ConstructionYard = false;
	type.Hospital = false;
	type.Armory = false;
	type.UnitRepair = false;
	type.UnitReload = false;
	Name(type, BuildingAnimSlot::PreProduction, "ALPHA", "BETA");
	Name(type, BuildingAnimSlot::Active, "ALPHA", "BETA");
	Name(type, BuildingAnimSlot::Special, "ALPHA", "BETA");
	Name(type, BuildingAnimSlot::SpecialThree, "ALPHA", "BETA");
	for (BuildingAnimSlot const slot : {BuildingAnimSlot::Production, BuildingAnimSlot::SpecialTwo, BuildingAnimSlot::Idle}) {
		Name(type, slot, "", "");
	}

	Depot & b = *t.Building;
	for (AnimClass *& anim : b.Anims) {
		anim = nullptr;
	}
	DropAnims(anims, destroyed);
	RadarEventClass::Array.Count = events; // the made ones are left (they would suppress later ones)
	b.Forget();
	b.Type = &type;
	b.Owner = &t.Human;
	b.IsOwnedByCurrentPlayer = true;
	Place(b, Centre(5, 5));
	b.HasPower = true;
	b.StuffEnabled = true;
	b.IsDamaged = false;
	b.BState = -1;
	b.CurrentMission = Mission::Repair;
	b.MissionStatus = 0;
	b.IsReadyToCommence = true;
	b.ArchiveTarget = nullptr;
	b.Ammo = 5;
	b.Passengers.NumPassengers = 0;
	b.Passengers.FirstPassenger = nullptr;
	b.RepairProgress.Value = 0;
	b.RepairProgress.HasChanged = false;
	b.RepairProgress.Timer.StartTime = Unsorted::CurrentFrame;
	b.RepairProgress.Timer.TimeLeft = 100;
	b.RepairProgress.Rate = 1;
	b.RepairProgress.Step = 1;
	for (TechnoClass *& link : t.Links) {
		link = nullptr;
	}
	t.Links[0] = &t.Unit;
	b.RadioLinks.Items = t.Links;
	b.RadioLinks.Capacity = 8;
	b.RadioLinks.IsAllocated = false;

	t.CarType.Strength = 100;
	t.CarType.ManualReload = false;
	for (Car * car : {&t.Unit, &t.Other, &t.Third}) {
		car->Forget();
		car->Type = &t.CarType;
		car->Owner = &t.Human;
		car->AbstractFlags = UnitFlags;
		car->Locomotor = nullptr;
		car->Destination = nullptr;
		car->ArchiveTarget = nullptr;
		car->QueueUpToEnter = &b;
		car->IsUseless = false;
		car->CurrentMission = Mission::Sleep;
		car->QueuedMission = Mission::None;
		car->NextObject = nullptr;
		car->Veterancy.Veterancy = 0.0f;
	}
	t.Unit.Locomotor = &t.Loco;
	t.Loco.Moving = false;
	t.Loco.Powered = true;
	t.Loco.Id = ClassID{};
	t.Loco.Ons = 0;
	t.Loco.Offs = 0;
	Place(t.Unit, Centre(5, 6));
	Place(t.Other, Centre(9, 9));
	Place(t.Third, Centre(6, 8));
	return b;
}

bool Sent(Depot const & b, std::vector<RadioCommand> const & commands)
{
	return b.Sent == commands;
}

bool QueuedOnly(Queue const & queue, Mission mission, bool start)
{
	return queue.size() == 1 && queue[0].first == mission && queue[0].second == start;
}

// The progress restarted: 0, rate 1, one frame from now.
bool Restarted(BuildingClass const & b)
{
	return b.RepairProgress.Value == 0 && b.RepairProgress.Rate == 1 && b.RepairProgress.Timer.TimeLeft == 1
		&& b.RepairProgress.Timer.StartTime == Unsorted::CurrentFrame;
}

// The progress at `value` with its timer run out (a step this frame).
void Due(BuildingClass & b, int value)
{
	b.RepairProgress.Value = value;
	b.RepairProgress.Timer.StartTime = Unsorted::CurrentFrame;
	b.RepairProgress.Timer.TimeLeft = 0;
}

void TestNone()
{
	Depot & b = Fresh();
	CheckIs("none: 15", b.BuildingClass::Mission_Repair(), 15);
	Check("none: nothing asked", b.Sent.empty() && b.Queued.empty());
}

void TestConstructionYard(AnimTypeClass const & alpha, AnimTypeClass const & beta)
{
	Depot & b = Fresh();
	b.Type->ConstructionYard = true;
	CheckIs("yard 0: 1", b.BuildingClass::Mission_Repair(), 1);
	Check("yard 0: the active state, status 2", b.BState == 2 && b.MissionStatus == 2);
	Check("yard 0: pre-production played (healthy)", Holds(b, BuildingAnimSlot::PreProduction, alpha) && !b.IsDamaged);
	CheckIs("yard 2, linked: 1", b.BuildingClass::Mission_Repair(), 1);
	Check("yard 2, linked: nothing", b.Queued.empty() && Holds(b, BuildingAnimSlot::PreProduction, alpha));
	things->Links[0] = nullptr;
	CheckIs("yard 2, alone: 1", b.BuildingClass::Mission_Repair(), 1);
	Check("yard 2, alone: Guard queued, the animation gone", QueuedOnly(b.Queued, Mission::Guard, false)
		&& Slot(b, BuildingAnimSlot::PreProduction) == nullptr && b.MissionStatus == 2);
	b.MissionStatus = 1;
	b.Queued.clear();
	CheckIs("yard 1: 1", b.BuildingClass::Mission_Repair(), 1);
	Check("yard 1: nothing", b.Queued.empty());

	// Damaged: the damaged name.
	Depot & d = Fresh();
	d.Type->ConstructionYard = true;
	d.Health = 50;
	d.BuildingClass::Mission_Repair();
	Check("yard 0, half health: BETA, damaged", Holds(d, BuildingAnimSlot::PreProduction, beta) && d.IsDamaged);
}

void TestHospital()
{
	Things & t = *things;
	{
		Depot & b = Fresh();
		b.Type->Hospital = true;
		b.Type->Ammo = 3;
		CheckIs("hospital 0: the mission rate", b.BuildingClass::Mission_Repair(), 450);
		Check("hospital 0: status 2, not ready, restarted", b.MissionStatus == 2 && !b.IsReadyToCommence && Restarted(b));
		Check("hospital 0: an Ammo spent", b.Ammo == 4);
		b.MissionStatus = 0;
		b.Ammo = 1;
		b.BuildingClass::Mission_Repair();
		Check("hospital 0: Ammo 1 to 0", b.Ammo == 0);
		b.MissionStatus = 0;
		b.Ammo = 0;
		b.BuildingClass::Mission_Repair();
		Check("hospital 0: Ammo stays 0", b.Ammo == 0);
		b.MissionStatus = 0;
		b.Ammo = 5;
		b.Type->Ammo = -1;
		b.BuildingClass::Mission_Repair();
		Check("hospital 0: the type's Ammo -1 spends none", b.Ammo == 5 && b.MissionStatus == 2);
		b.MissionStatus = 1;
		CheckIs("hospital 1: the mission rate", b.BuildingClass::Mission_Repair(), 450);
	}

	// Status 2: the progress steps until 1/64 x 900 = 14.0625.
	{
		Depot & b = Fresh();
		b.Type->Hospital = true;
		b.MissionStatus = 2;
		b.RepairProgress.Value = 3;
		CheckIs("hospital 2, timer running: 1", b.BuildingClass::Mission_Repair(), 1);
		Check("hospital 2, timer running: no step, nothing sent", b.RepairProgress.Value == 3 && !b.RepairProgress.HasChanged
			&& b.Sent.empty());
		Due(b, 13);
		CheckIs("hospital 2, 14: 1", b.BuildingClass::Mission_Repair(), 1);
		Check("hospital 2, 14: stepped, the timer restarted, nothing sent", b.RepairProgress.Value == 14
			&& b.RepairProgress.HasChanged && b.RepairProgress.Timer.TimeLeft == 1 && b.Sent.empty());
	}

	// Done: RequestRepair, then by the answer.
	struct Case
	{
		char const * What;
		RadioCommand Answer;
		bool Kicked;
		bool Guard;
	};
	Case const cases[] = {
		{"blocked: kicked out", RadioCommand::AnswerBlocked, true, false},
		{"negative: kicked out, Guard", RadioCommand::AnswerNegative, true, true},
		{"positive: nothing", RadioCommand::AnswerPositive, false, false},
		{"done: kicked out, Guard", RadioCommand::AnswerDone, true, true},
	};
	for (Case const & c : cases) {
		Depot & b = Fresh();
		b.Type->Hospital = true;
		b.MissionStatus = 2;
		b.IsReadyToCommence = true;
		b.Passengers.AddPassenger(&t.Third);
		b.FirstAnswers[RadioCommand::RequestRepair] = c.Answer;
		Due(b, 14);
		int const before = RadarEventClass::Array.Count;
		CheckIs(c.What, b.BuildingClass::Mission_Repair(), 1);
		Check(c.What, Sent(b, {RadioCommand::RequestRepair}) && b.RepairProgress.Value == 0 && !b.IsReadyToCommence);
		Check(c.What, c.Kicked ? b.Kicked.size() == 1 && b.Kicked[0] == &t.Third && b.KickedCell == CellStruct{0, 0}
			&& b.Passengers.NumPassengers == 0 : b.Kicked.empty());
		Check(c.What, c.Guard ? QueuedOnly(b.Queued, Mission::Guard, false) : b.Queued.empty());
		bool const event = c.Answer == RadioCommand::AnswerDone;
		Check(c.What, RadarEventClass::Array.Count == before + (event ? 1 : 0)
			&& (!event || (RadarEventClass::Array.Items[before]->Type == 8
				&& RadarEventClass::Array.Items[before]->MapCoords == CellStruct{5, 5})));
		b.Passengers.NumPassengers = 0;
		b.Passengers.FirstPassenger = nullptr;
	}

	// Done for a house the player does not control: no radar event.
	{
		Depot & b = Fresh();
		b.Type->Hospital = true;
		b.Owner = &t.Computer;
		b.MissionStatus = 2;
		b.FirstAnswers[RadioCommand::RequestRepair] = RadioCommand::AnswerDone;
		Due(b, 14);
		int const before = RadarEventClass::Array.Count;
		b.BuildingClass::Mission_Repair();
		Check("hospital done, computer: no event, kicked, Guard", RadarEventClass::Array.Count == before
			&& b.Kicked.size() == 1 && b.Kicked[0] == nullptr && QueuedOnly(b.Queued, Mission::Guard, false));
	}
}

void TestArmory()
{
	Things & t = *things;
	{
		Depot & b = Fresh();
		b.Type->Armory = true;
		b.Type->Ammo = -1;
		CheckIs("armory 0: the mission rate", b.BuildingClass::Mission_Repair(), 450);
		Check("armory 0: status 2, restarted, an Ammo spent whatever the type", b.MissionStatus == 2 && Restarted(b)
			&& b.Ammo == 4 && !b.IsReadyToCommence);
		CheckIs("armory 2, timer running: the mission rate", b.BuildingClass::Mission_Repair(), 450);
		Check("armory 2, timer running: nothing", b.Kicked.empty() && b.Queued.empty());
	}
	{
		Depot & b = Fresh();
		b.Type->Armory = true;
		b.MissionStatus = 2;
		b.Passengers.AddPassenger(&t.Third);
		Due(b, 14);
		CheckIs("armory 2, done: the mission rate", b.BuildingClass::Mission_Repair(), 450);
		Check("armory 2, done: a rookie link made elite", t.Unit.Veterancy.Veterancy == 2.0f);
		Check("armory 2, done: kicked out, Guard", b.Kicked.size() == 1 && b.Kicked[0] == &t.Third
			&& QueuedOnly(b.Queued, Mission::Guard, false));
		Check("armory 2, done: the progress kept (quirk)", b.RepairProgress.Value == 15 && b.Sent.empty());
		b.Passengers.NumPassengers = 0;
		b.Passengers.FirstPassenger = nullptr;
	}
	{
		Depot & b = Fresh();
		b.Type->Armory = true;
		b.MissionStatus = 2;
		t.Unit.Veterancy.Veterancy = -0.5f;
		Due(b, 14);
		b.BuildingClass::Mission_Repair();
		Check("armory 2, done: a negative veterancy made veteran", t.Unit.Veterancy.Veterancy == 1.0f);
	}
	if constexpr (Fixes::Enabled) {
		// Fixed (ArmoryTraineeNullLink): no first link, no one promoted.
		Depot & b = Fresh();
		b.Type->Armory = true;
		b.MissionStatus = 2;
		t.Links[0] = nullptr;
		Due(b, 14);
		CheckIs("armory 2, done, no link (fixed): the mission rate", b.BuildingClass::Mission_Repair(), 450);
		Check("armory 2, done, no link (fixed): no one promoted, kicked out, Guard",
			t.Unit.Veterancy.Veterancy == 0.0f && b.Kicked.size() == 1
			&& QueuedOnly(b.Queued, Mission::Guard, false));
	}
}

void TestAirfield()
{
	Things & t = *things;
	{
		Depot & b = Fresh();
		b.Type->UnitReload = true;
		// Done: ready and at full strength.
		b.Answers[{&t.Unit, RadioCommand::QueryReadiness}] = RadioCommand::AnswerPositive;
		CheckIs("airfield, one done: Guard, 3", b.BuildingClass::Mission_Repair(), 3);
		Check("airfield, one done: sent on", t.Unit.Idled.size() == 1 && !t.Unit.Idled[0].first && t.Unit.Idled[0].second
			&& t.Unit.Forced == std::vector<Mission>{Mission::Guard} && t.Unit.NextWaypoints == 1);
		Check("airfield, one done: Guard queued", QueuedOnly(b.Queued, Mission::Guard, false));
	}
	{
		Depot & b = Fresh();
		b.Type->UnitReload = true;
		t.Links[0] = nullptr;
		t.Links[1] = &t.Unit;
		t.Links[3] = &t.Other;
		t.Links[7] = &t.Third;
		// The unit: ready but damaged, entering: skipped.
		t.Unit.Health = 60;
		t.Unit.CurrentMission = Mission::Enter;
		b.Answers[{&t.Unit, RadioCommand::QueryReadiness}] = RadioCommand::AnswerPositive;
		// The other: not ready, moving, guarding: put to sleep.
		t.Other.CurrentMission = Mission::Guard;
		b.Answers[{&t.Other, RadioCommand::QueryMoving}] = RadioCommand::AnswerPositive;
		// The third: asleep, neither reloaded nor repaired: done.
		b.Answers[{&t.Third, RadioCommand::QueryMoving}] = RadioCommand::AnswerPositive;
		CheckIs("airfield, three: ReloadRate", b.BuildingClass::Mission_Repair(), 225);
		Check("airfield, three: the entering one left alone", t.Unit.Idled.empty() && t.Unit.Queued.empty());
		Check("airfield, three: the guarding one put to sleep", QueuedOnly(t.Other.Queued, Mission::Sleep, false)
			&& t.Other.Idled.empty());
		Check("airfield, three: the sleeping one sent on", t.Third.Idled.size() == 1 && t.Third.NextWaypoints == 1
			&& t.Third.Forced == std::vector<Mission>{Mission::Guard});
		Check("airfield, three: nothing queued", b.Queued.empty());
		using Told = std::vector<std::pair<RadioCommand, TechnoClass *>>;
		Check("airfield, three: the questions", b.Told == Told{
			{RadioCommand::QueryReadiness, &t.Unit},
			{RadioCommand::QueryReadiness, &t.Other}, {RadioCommand::QueryMoving, &t.Other},
			{RadioCommand::QueryReadiness, &t.Third}, {RadioCommand::QueryMoving, &t.Third},
			{RadioCommand::RequestReload, &t.Third}, {RadioCommand::RequestRepair, &t.Third}});
	}
	{
		Depot & b = Fresh();
		b.Type->UnitReload = true;
		b.Answers[{&t.Unit, RadioCommand::QueryMoving}] = RadioCommand::AnswerPositive;
		b.Answers[{&t.Unit, RadioCommand::RequestReload}] = RadioCommand::AnswerPositive;
		CheckIs("airfield, reloading: ReloadRate", b.BuildingClass::Mission_Repair(), 225);
		Check("airfield, reloading: kept", t.Unit.Idled.empty() && b.Told.size() == 3);
		b.Told.clear();
		b.Answers[{&t.Unit, RadioCommand::RequestReload}] = RadioCommand::AnswerNegative;
		b.Answers[{&t.Unit, RadioCommand::RequestRepair}] = RadioCommand::AnswerPositive;
		CheckIs("airfield, repairing: ReloadRate", b.BuildingClass::Mission_Repair(), 225);
		Check("airfield, repairing: kept", t.Unit.Idled.empty() && b.Told.size() == 4);
	}
	{
		Depot & b = Fresh();
		b.Type->UnitReload = true;
		b.RadioLinks.Capacity = 0;
		CheckIs("airfield, no room: 3", b.BuildingClass::Mission_Repair(), 3);
		Check("airfield, no room: Guard", QueuedOnly(b.Queued, Mission::Guard, false) && b.Told.empty());
	}
}

// The service depot (UnitRepair).
void TestDepotArrival(AnimTypeClass const & alpha)
{
	Things & t = *things;
	{
		Depot & b = Fresh();
		b.Type->UnitRepair = true;
		t.Links[0] = nullptr;
		CheckIs("depot 0, alone: 1", b.BuildingClass::Mission_Repair(), 1);
		Check("depot 0, alone: closed", Holds(b, BuildingAnimSlot::SpecialThree, alpha)
			&& Holds(b, BuildingAnimSlot::Active, alpha));
		Check("depot 0, alone: Guard queued and started", QueuedOnly(b.Queued, Mission::Guard, true));
	}
	{
		Depot & b = Fresh();
		b.Type->UnitRepair = true;
		b.FirstAnswers[RadioCommand::QueryMoving] = RadioCommand::AnswerPositive;
		b.Distance = 99;
		CheckIs("depot 0, stopped within 100: 3", b.BuildingClass::Mission_Repair(), 3);
		Check("depot 0, stopped within 100: status 1, not ready", b.MissionStatus == 1 && !b.IsReadyToCommence
			&& t.Loco.Ons == 0);
		b.MissionStatus = 0;
		b.Distance = 100;
		t.Loco.Powered = false;
		CheckIs("depot 0, at 100: the mission rate", b.BuildingClass::Mission_Repair(), 450);
		Check("depot 0, at 100: status 0, powered on", b.MissionStatus == 0 && t.Loco.Ons == 1);
		t.Loco.Id = ClassID{0x4A582742u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
		b.Distance = 199;
		CheckIs("depot 0, hover within 200: 3", b.BuildingClass::Mission_Repair(), 3);
		b.MissionStatus = 0;
		t.Loco.Id = ClassID{0x2BEA74E1u, 0x7CCA, 0x11D3, {0xBE, 0x14, 0x00, 0x10, 0x4B, 0x62, 0xA1, 0x6C}};
		CheckIs("depot 0, ship within 200: 3", b.BuildingClass::Mission_Repair(), 3);
		b.MissionStatus = 0;
		b.Distance = 200;
		CheckIs("depot 0, ship at 200: the mission rate", b.BuildingClass::Mission_Repair(), 450);
		b.MissionStatus = 0;
		b.Distance = 0;
		b.FirstAnswers[RadioCommand::QueryMoving] = RadioCommand::AnswerNegative;
		int const asked = b.DistanceAsked;
		CheckIs("depot 0, still moving: the mission rate", b.BuildingClass::Mission_Repair(), 450);
		Check("depot 0, still moving: no distance asked", b.DistanceAsked == asked && b.MissionStatus == 0);
	}
}

void TestDepotOnPad(AnimTypeClass const & alpha)
{
	Things & t = *things;
	// No link: the depot closes while it shows production.
	{
		Depot & b = Fresh();
		b.Type->UnitRepair = true;
		b.MissionStatus = 1;
		t.Links[0] = nullptr;
		b.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::Production, false, false, 0);
		b.IsReadyToCommence = false;
		CheckIs("depot 1, alone: 1", b.BuildingClass::Mission_Repair(), 1);
		Check("depot 1, alone: closed", Slot(b, BuildingAnimSlot::Production) == nullptr
			&& Holds(b, BuildingAnimSlot::SpecialThree, alpha) && Holds(b, BuildingAnimSlot::Active, alpha));
		Check("depot 1, alone: a lid there, nothing queued", b.Queued.empty() && !b.IsReadyToCommence);
		Name(*b.Type, BuildingAnimSlot::SpecialThree, "", "");
		Slot(b, BuildingAnimSlot::SpecialThree) = nullptr;
		b.IsReadyToCommence = false;
		b.BuildingClass::Mission_Repair();
		Check("depot 1, alone, no lid: ready, Guard started", b.IsReadyToCommence
			&& QueuedOnly(b.Queued, Mission::Guard, true));
	}
	// Production showing: nothing yet.
	{
		Depot & b = Fresh();
		b.Type->UnitRepair = true;
		b.MissionStatus = 1;
		b.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::Production, false, false, 0);
		CheckIs("depot 1, producing: 1", b.BuildingClass::Mission_Repair(), 1);
		Check("depot 1, producing: nothing asked", b.Sent.empty() && b.DistanceAsked == 0);
	}
	// On the pad with the locomotor on: switched off when at rest.
	{
		Depot & b = Fresh();
		b.Type->UnitRepair = true;
		b.MissionStatus = 1;
		b.Distance = 199;
		CheckIs("depot 1, on the pad, at rest: 1", b.BuildingClass::Mission_Repair(), 1);
		Check("depot 1, on the pad, at rest: switched off", t.Loco.Offs == 1 && b.Sent.empty());
		t.Loco.Powered = true;
		t.Loco.Moving = true;
		CheckIs("depot 1, on the pad, moving: 1", b.BuildingClass::Mission_Repair(), 1);
		Check("depot 1, on the pad, moving: left on", t.Loco.Offs == 1 && b.Sent.empty());
	}
	// On the pad, switched off, a damaged unit: the repair starts.
	{
		Depot & b = Fresh();
		b.Type->UnitRepair = true;
		b.MissionStatus = 1;
		b.Distance = 10;
		t.Loco.Powered = false;
		t.Unit.Destination = &t.Other;
		t.Unit.Health = 99;
		b.FirstAnswers[RadioCommand::QueryMoving] = RadioCommand::AnswerPositive;
		b.FirstAnswers[RadioCommand::RequestRepair] = RadioCommand::AnswerPositive;
		b.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::Active, false, false, 0);
		CheckIs("depot 1, damaged: the mission rate", b.BuildingClass::Mission_Repair(), 450);
		Check("depot 1, damaged: the motion aborted", t.Unit.Destination == nullptr);
		Check("depot 1, damaged: asked", Sent(b, {RadioCommand::QueryMoving, RadioCommand::RequestRepair}));
		Check("depot 1, damaged: status 2, the special animation, the active one gone", b.MissionStatus == 2
			&& Holds(b, BuildingAnimSlot::Special, alpha) && Slot(b, BuildingAnimSlot::Active) == nullptr);
		Check("depot 1, damaged: not ready, restarted", !b.IsReadyToCommence && Restarted(b) && t.Loco.Ons == 0);
	}
	// A healthy ManualReload unit answered Done: the repair starts too.
	{
		Depot & b = Fresh();
		b.Type->UnitRepair = true;
		b.MissionStatus = 1;
		b.Distance = 500;
		t.CarType.ManualReload = true;
		b.FirstAnswers[RadioCommand::QueryMoving] = RadioCommand::AnswerPositive;
		b.FirstAnswers[RadioCommand::RequestRepair] = RadioCommand::AnswerDone;
		b.BuildingClass::Mission_Repair();
		Check("depot 1, manual reload, done: status 2", b.MissionStatus == 2);
		t.CarType.ManualReload = false;
	}
	// A useless computer unit: sold.
	{
		Depot & b = Fresh();
		b.Type->UnitRepair = true;
		b.MissionStatus = 1;
		b.Distance = 500;
		t.Unit.Health = 50;
		t.Unit.IsUseless = true;
		t.Unit.Owner = &t.Computer;
		b.FirstAnswers[RadioCommand::QueryMoving] = RadioCommand::AnswerPositive;
		b.FirstAnswers[RadioCommand::RequestRepair] = RadioCommand::AnswerPositive;
		b.IsReadyToCommence = false;
		CheckIs("depot 1, useless: the mission rate", b.BuildingClass::Mission_Repair(), 450);
		Check("depot 1, useless: sold, status 0, ready", t.Unit.Sold == std::vector<int>{1} && b.MissionStatus == 0
			&& b.IsReadyToCommence);
		// A human's useless unit is repaired.
		b.MissionStatus = 1;
		t.Unit.Owner = &t.Human;
		b.BuildingClass::Mission_Repair();
		Check("depot 1, useless, human: repaired", t.Unit.Sold.size() == 1 && b.MissionStatus == 2);
	}
	// Damaged but refused: kept on the pad.
	{
		Depot & b = Fresh();
		b.Type->UnitRepair = true;
		b.MissionStatus = 1;
		b.Distance = 500;
		t.Unit.Health = 90;
		t.Loco.Powered = false;
		b.FirstAnswers[RadioCommand::QueryMoving] = RadioCommand::AnswerPositive;
		b.FirstAnswers[RadioCommand::RequestRepair] = RadioCommand::AnswerNegative;
		CheckIs("depot 1, refused: the mission rate", b.BuildingClass::Mission_Repair(), 450);
		Check("depot 1, refused: nothing done", b.MissionStatus == 1 && t.Loco.Ons == 0 && t.Unit.Queued.empty());
	}
	// Not stopped: its locomotor switched back on.
	{
		Depot & b = Fresh();
		b.Type->UnitRepair = true;
		b.MissionStatus = 1;
		b.Distance = 500;
		t.Loco.Powered = false;
		CheckIs("depot 1, not stopped: the mission rate", b.BuildingClass::Mission_Repair(), 450);
		Check("depot 1, not stopped: powered on", t.Loco.Ons == 1 && Sent(b, {RadioCommand::QueryMoving}));
		CheckIs("depot 1, not stopped, on: the mission rate", b.BuildingClass::Mission_Repair(), 450);
		Check("depot 1, not stopped, on: not again", t.Loco.Ons == 1);
	}
	if constexpr (Fixes::Enabled) {
		// Fixed (RepairLinkNoLocomotor): a unit without a locomotor is
		// asked about as one whose motor is off and nothing is told to it.
		Depot & b = Fresh();
		b.Type->UnitRepair = true;
		t.Unit.Locomotor = nullptr;
		b.FirstAnswers[RadioCommand::QueryMoving] = RadioCommand::AnswerPositive;
		b.Distance = 150;
		CheckIs("depot 0, no locomotor, at 150 (fixed): the mission rate", b.BuildingClass::Mission_Repair(), 450);
		Check("depot 0, no locomotor, at 150 (fixed): status 0", b.MissionStatus == 0);
		b.Distance = 99;
		CheckIs("depot 0, no locomotor, within 100 (fixed): 3", b.BuildingClass::Mission_Repair(), 3);
		b.FirstAnswers[RadioCommand::QueryMoving] = RadioCommand::AnswerNegative;
		b.Distance = 10;
		CheckIs("depot 1, no locomotor, on the pad (fixed): the mission rate", b.BuildingClass::Mission_Repair(), 450);
		Check("depot 1, no locomotor, on the pad (fixed): status 1, the motor untouched", b.MissionStatus == 1
			&& t.Loco.Ons == 0 && t.Loco.Offs == 0);
		t.Unit.Locomotor = &t.Loco;
	}
}

void TestDepotSendOff()
{
	Things & t = *things;
	// Full health, switched off: on, and back to the archive target (a
	// computer's unit).
	{
		Depot & b = Fresh();
		b.Type->UnitRepair = true;
		b.MissionStatus = 1;
		b.Distance = 500;
		t.Loco.Powered = false;
		t.Unit.Owner = &t.Computer;
		t.Unit.ArchiveTarget = &t.Other;
		b.FirstAnswers[RadioCommand::QueryMoving] = RadioCommand::AnswerPositive;
		CheckIs("depot 1, full, archive: the mission rate", b.BuildingClass::Mission_Repair(), 450);
		Check("depot 1, full, archive: powered on", t.Loco.Ons == 1);
		Check("depot 1, full, archive: Move to the target", QueuedOnly(t.Unit.Queued, Mission::Move, false)
			&& t.Unit.Given == &t.Other && t.Unit.GivenFlag && t.Unit.ArchiveTarget == nullptr);
		Check("depot 1, full, archive: unlinked, no queue", Sent(b, {RadioCommand::QueryMoving, RadioCommand::RequestRepair,
			RadioCommand::NotifyUnlink}) && t.Unit.QueueUpToEnter == nullptr && b.ExitAskedFor == nullptr);
	}
	// A human's unit: to the exit cell.
	{
		Depot & b = Fresh();
		b.Type->UnitRepair = true;
		b.MissionStatus = 1;
		b.Distance = 500;
		t.Loco.Powered = false;
		t.Unit.ArchiveTarget = &t.Other;
		b.Exit = CellStruct{7, 6};
		b.FirstAnswers[RadioCommand::QueryMoving] = RadioCommand::AnswerPositive;
		b.BuildingClass::Mission_Repair();
		Check("depot 1, full, human: to the exit cell", b.ExitAskedFor == &t.Unit
			&& QueuedOnly(t.Unit.Queued, Mission::Move, false)
			&& t.Unit.Given == MapClass::Instance.GetCellAt(CellStruct{7, 6}) && t.Unit.GivenFlag);
		Check("depot 1, full, human: the archive target dropped, unlinked", t.Unit.ArchiveTarget == nullptr
			&& b.Sent.back() == RadioCommand::NotifyUnlink && t.Unit.QueueUpToEnter == nullptr);
	}
	// The building's archive target overrides the exit cell.
	{
		Depot & b = Fresh();
		b.Type->UnitRepair = true;
		b.MissionStatus = 1;
		b.Distance = 500;
		t.Loco.Powered = false;
		b.ArchiveTarget = &t.Other;
		b.Exit = CellStruct{7, 6};
		b.FirstAnswers[RadioCommand::QueryMoving] = RadioCommand::AnswerPositive;
		b.BuildingClass::Mission_Repair();
		Check("depot 1, full, building archive: to its cell", t.Unit.Given == MapClass::Instance.GetCellAt(CellStruct{9, 9}));
	}
	// No exit: nothing more (powered on all the same).
	{
		Depot & b = Fresh();
		b.Type->UnitRepair = true;
		b.MissionStatus = 1;
		b.Distance = 500;
		t.Loco.Powered = false;
		b.FirstAnswers[RadioCommand::QueryMoving] = RadioCommand::AnswerPositive;
		b.BuildingClass::Mission_Repair();
		Check("depot 1, full, no exit: on, kept", t.Loco.Ons == 1 && t.Unit.Queued.empty()
			&& t.Unit.QueueUpToEnter == &b && b.Sent.size() == 2);
	}
	// Full health, still powered: kept.
	{
		Depot & b = Fresh();
		b.Type->UnitRepair = true;
		b.MissionStatus = 1;
		b.Distance = 500;
		b.Exit = CellStruct{7, 6};
		b.FirstAnswers[RadioCommand::QueryMoving] = RadioCommand::AnswerPositive;
		b.BuildingClass::Mission_Repair();
		Check("depot 1, full, powered: kept", t.Unit.Queued.empty() && b.ExitAskedFor == nullptr);
	}
}

void TestDepotRepairing(AnimTypeClass const & alpha)
{
	Things & t = *things;
	{
		Depot & b = Fresh();
		b.Type->UnitRepair = true;
		b.MissionStatus = 2;
		t.Links[0] = nullptr;
		CheckIs("depot 2, alone: 1", b.BuildingClass::Mission_Repair(), 1);
		Check("depot 2, alone: closed, status 1", b.MissionStatus == 1 && Holds(b, BuildingAnimSlot::SpecialThree, alpha)
			&& Holds(b, BuildingAnimSlot::Active, alpha));
	}
	{
		Depot & b = Fresh();
		b.Type->UnitRepair = true;
		b.MissionStatus = 2;
		b.RepairProgress.Rate = 0;
		Due(b, 3);
		CheckIs("depot 2, rate 0: 1", b.BuildingClass::Mission_Repair(), 1);
		Check("depot 2, rate 0: made 1, stepped", b.RepairProgress.Rate == 1 && b.RepairProgress.Value == 4
			&& b.Sent.empty());
		Due(b, 14);
		CheckIs("depot 2, done, moving: 1", b.BuildingClass::Mission_Repair(), 1);
		Check("depot 2, done, moving: only asked", Sent(b, {RadioCommand::QueryMoving}) && b.RepairProgress.Value == 15);
		b.Sent.clear();
		b.FirstAnswers[RadioCommand::QueryMoving] = RadioCommand::AnswerPositive;
		b.FirstAnswers[RadioCommand::RequestRepair] = RadioCommand::AnswerPositive;
		b.IsReadyToCommence = true;
		CheckIs("depot 2, a step repaired: 1", b.BuildingClass::Mission_Repair(), 1);
		Check("depot 2, a step repaired: progress 0, not ready", b.RepairProgress.Value == 0 && !b.IsReadyToCommence
			&& b.MissionStatus == 2 && Sent(b, {RadioCommand::QueryMoving, RadioCommand::RequestRepair}));
	}
	{
		Depot & b = Fresh();
		b.Type->UnitRepair = true;
		b.MissionStatus = 2;
		b.FirstAnswers[RadioCommand::QueryMoving] = RadioCommand::AnswerPositive;
		b.FirstAnswers[RadioCommand::RequestRepair] = RadioCommand::AnswerBlocked;
		Due(b, 14);
		CheckIs("depot 2, blocked: 1", b.BuildingClass::Mission_Repair(), 1);
		Check("depot 2, blocked: closed, status 1, kept", b.MissionStatus == 1 && Holds(b, BuildingAnimSlot::Active, alpha)
			&& t.Unit.Queued.empty());
	}
	{
		Depot & b = Fresh();
		b.Type->UnitRepair = true;
		b.MissionStatus = 2;
		b.FirstAnswers[RadioCommand::QueryMoving] = RadioCommand::AnswerPositive;
		b.FirstAnswers[RadioCommand::RequestRepair] = RadioCommand::AnswerDone;
		b.Exit = CellStruct{7, 6};
		t.Unit.ArchiveTarget = &t.Other;
		Due(b, 14);
		int const before = RadarEventClass::Array.Count;
		CheckIs("depot 2, repaired: 1", b.BuildingClass::Mission_Repair(), 1);
		Check("depot 2, repaired: a radar event at the depot", RadarEventClass::Array.Count == before + 1
			&& RadarEventClass::Array.Items[before]->Type == 8);
		Check("depot 2, repaired: closed, status 1", b.MissionStatus == 1 && Holds(b, BuildingAnimSlot::Active, alpha));
		Check("depot 2, repaired: to the exit, the archive target kept (quirk)", b.ExitAskedFor == &t.Unit
			&& t.Unit.Given == MapClass::Instance.GetCellAt(CellStruct{7, 6}) && t.Unit.ArchiveTarget == &t.Other);
		Check("depot 2, repaired: unlinked, no queue", b.Sent.back() == RadioCommand::NotifyUnlink
			&& t.Unit.QueueUpToEnter == nullptr);
	}
	{
		Depot & b = Fresh();
		b.Type->UnitRepair = true;
		b.MissionStatus = 2;
		b.IsOwnedByCurrentPlayer = false;
		b.FirstAnswers[RadioCommand::QueryMoving] = RadioCommand::AnswerPositive;
		b.FirstAnswers[RadioCommand::RequestRepair] = RadioCommand::AnswerNegative;
		t.Unit.Owner = &t.Computer;
		t.Unit.ArchiveTarget = &t.Other;
		Due(b, 14);
		int const before = RadarEventClass::Array.Count;
		b.BuildingClass::Mission_Repair();
		Check("depot 2, computer's unit: back to its target, dropped", RadarEventClass::Array.Count == before
			&& t.Unit.Given == &t.Other && t.Unit.ArchiveTarget == nullptr && b.ExitAskedFor == nullptr
			&& t.Unit.QueueUpToEnter == nullptr && b.Sent.back() == RadioCommand::NotifyUnlink);
	}
	{
		Depot & b = Fresh();
		b.Type->UnitRepair = true;
		b.MissionStatus = 3;
		CheckIs("depot 3: the mission rate", b.BuildingClass::Mission_Repair(), 450);
		Check("depot 3: nothing", b.Sent.empty());
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // building types die announcing themselves to the rules
	world = new World;
	AnimTypeClass & alpha = Named(0, "ALPHA");
	AnimTypeClass & beta = Named(1, "BETA");
	AnimTypeClass ** const oldItems = AnimTypeClass::ArrayItems;
	int const oldCount = AnimTypeClass::ArrayCount;
	AnimTypeClass::ArrayItems = typeItems;
	AnimTypeClass::ArrayCount = 2;
	anims = AnimClass::Array.Count;
	destroyed = DestroyedObjects.Count;
	events = RadarEventClass::Array.Count;
	things = new Things; // never deleted
	things->Building = new Depot; // never deleted

	TestNone();
	TestConstructionYard(alpha, beta);
	TestHospital();
	TestArmory();
	TestAirfield();
	TestDepotArrival(alpha);
	TestDepotOnPad(alpha);
	TestDepotSendOff();
	TestDepotRepairing(alpha);

	Fresh(); // the animations dropped
	Depot & b = *things->Building;
	b.RadioLinks.Items = nullptr;
	b.RadioLinks.Capacity = 0;
	Retire(b);
	AnimTypeClass::ArrayItems = oldItems;
	AnimTypeClass::ArrayCount = oldCount;
	RadarEventClass::Array.Count = events;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w19a_buildingrepair: all passed\n");
	return 0;
}
