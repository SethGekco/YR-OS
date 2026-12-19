// VERIFIES 0x741970
// VERIFIES 0x739EC0
// UnitClass::SetDestination (slot 288) and UnitClass::UpdatePosition (slot
// 99), wave 21b upper pass, run by their qualified names on the wave 10a
// ground. The radio answers, Scatter, QueueMission, the sight slots,
// Undiscover, GetRefund, GetROF and TryCrushCell are the test's doubles;
// the cells, the passengers lists, the houses' money and FootClass's
// bodies are the real ones. Expected values by hand from the disassembly;
// the crusher's rocking sum (flds; fadds 0.02f; fstps under the game's
// chopping) from a small Python model: 0.5 + 0.0199999995529651641845703125
// = 0.5199999995529651641845703125, chopped to a float 0.519999980926513671875.
#include "w12n_common.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

World * world = nullptr;

// A vehicle whose radio, missions, sight and crush are recorded.
struct Docker : Vehicle
{
	RadioCommand SendToFirstLink(RadioCommand command) override
	{
		FirstLinkSent[FirstLinkCount < 8 ? FirstLinkCount : 7] = command;
		++FirstLinkCount;
		return FirstLinkAnswer;
	}
	RadioCommand SendCommand(RadioCommand command, TechnoClass * target) override
	{
		LastCommand = command;
		LastCommandTarget = target;
		++Commands;
		return CommandAnswer;
	}
	void Scatter(CoordStruct const &, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		LastScatterMission = ignoreMission;
		LastScatterDestination = ignoreDestination;
	}
	void QueueMission(Mission mission, bool start) override
	{
		Queued[QueuedCount < 4 ? QueuedCount : 3] = mission;
		LastQueueStart = start;
		++QueuedCount;
	}
	bool ReadyToNextMission() const override { return false; }
	void UpdateSight(bool, bool, bool, HouseClass *, int) override { ++Sights; }
	void vt_entry_48C(bool, bool, bool, HouseClass *) override { ++SightsBack; }
	void Undiscover() override { ++Undiscovers; }
	int GetRefund() const override { return Refund; }
	int GetROF(int) override { return Rof; }
	bool TryCrushCell(CellStruct const & cell, bool warn) override
	{
		++Crushes;
		LastCrushCell = cell;
		LastCrushWarn = warn;
		return false;
	}

	RadioCommand FirstLinkAnswer = RadioCommand::AnswerInvalid;
	RadioCommand FirstLinkSent[8] = {};
	int FirstLinkCount = 0;
	RadioCommand CommandAnswer = RadioCommand::AnswerInvalid;
	RadioCommand LastCommand = RadioCommand::AnswerInvalid;
	TechnoClass * LastCommandTarget = nullptr;
	int Commands = 0;
	int Scatters = 0;
	bool LastScatterMission = false;
	bool LastScatterDestination = false;
	Mission Queued[4] = {};
	int QueuedCount = 0;
	bool LastQueueStart = false;
	int Sights = 0;
	int SightsBack = 0;
	int Undiscovers = 0;
	int Refund = 0;
	int Rof = 0;
	int Crushes = 0;
	CellStruct LastCrushCell{-1, -1};
	bool LastCrushWarn = true;
};

struct Things
{
	HouseTypeClass Country;
	HouseClass House;
	HouseClass Other;
	UnitTypeClass Type{"W21UVEH"};
	UnitTypeClass CarrierType{"W21UCAR"};
	BuildingTypeClass Plant;
	Docker Unit;
	Docker Rider;
	Docker Carrier;
	FakeBuilding Building;
	Motor Loco;
	WarheadTypeClass C4;
	TechnoClass * Links[1] = {nullptr};
	TechnoClass * CarrierLinks[1] = {nullptr};
	OverlayTypeClass Overlay;
	OverlayTypeClass * OverlayItems[1] = {&Overlay};
};

Things * things = nullptr;

CellClass * Cell(int x, int y)
{
	return MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)});
}

void Ready(Things & t)
{
	world->Reset();
	Game::IsActive = true;
	Unsorted::CurrentFrame = 200;
	RulesClass::Instance->C4Warhead = &t.C4;
	t.House.Type = &t.Country;
	t.House.ArrayIndex = 0;
	t.House.Balance = 1000;
	t.Other.Type = &t.Country;
	t.Other.ArrayIndex = 1;
	t.Other.Balance = 0;
	t.Type.Strength = 100;
	t.Type.Harvester = false;
	t.Type.Weeder = false;
	t.Type.OpenTopped = false;
	t.Type.Crusher = false;
	t.Type.MobileFire = false;
	t.Type.Passengers = 0;
	t.CarrierType.Passengers = 2;
	t.CarrierType.OpenTopped = false;
	t.Plant.Grinding = false;
	t.Plant.UnitAbsorb = false;
	t.Plant.WeaponsFactory = false;
	t.Plant.UnitRepair = false;
	t.Plant.ExtraPowerBonus = 0;

	for (Docker * d : {&t.Unit, &t.Rider, &t.Carrier}) {
		Docker & unit = *d;
		unit.Type = d == &t.Carrier ? &t.CarrierType : &t.Type;
		unit.Owner = &t.House;
		unit.Locomotor = nullptr;
		unit.NextObject = nullptr;
		unit.Destination = nullptr;
		unit.Target = nullptr;
		unit.ArchiveTarget = nullptr;
		unit.QueueUpToEnter = nullptr;
		unit.unknown_5A0 = nullptr;
		unit.UnlimboingInfantry = false;
		unit.Deployed = false;
		unit.IsDeploying = false;
		unit.IsTether = false;
		unit.IsSinking = false;
		unit.OnBridge = false;
		unit.Transporter = nullptr;
		unit.Passengers.FirstPassenger = nullptr;
		unit.Passengers.NumPassengers = 0;
		unit.ParasiteEatingMe = nullptr;
		unit.CurrentMission = Mission::Sleep;
		unit.QueuedMission = Mission::None;
		unit.PathDirections[0] = -1;
		unit.NavQueue.Clear();
		unit.unknown_abstract_array_588.Clear();
		unit.RearmTimer = CDTimerClass{};
		unit.RockingForwardsPerFrame = 0.5f;
		unit.IsCrushingSomething = true;
		unit.FirstLinkAnswer = RadioCommand::AnswerInvalid;
		unit.FirstLinkCount = 0;
		unit.CommandAnswer = RadioCommand::AnswerInvalid;
		unit.LastCommand = RadioCommand::AnswerInvalid;
		unit.LastCommandTarget = nullptr;
		unit.Commands = 0;
		unit.Scatters = 0;
		unit.QueuedCount = 0;
		unit.Sights = 0;
		unit.SightsBack = 0;
		unit.Undiscovers = 0;
		unit.Refund = 0;
		unit.Rof = 0;
		unit.Crushes = 0;
		unit.Limbos = 0;
		unit.UnInits = 0;
		unit.DamagesReceived = 0;
		unit.DestinationsSet = 0;
		unit.OccupiedScripted = true;
		unit.Occupied = 0;
		Place(unit, Centre(5, 5));
	}
	t.Links[0] = nullptr;
	t.Unit.RadioLinks.Items = t.Links;
	t.Unit.RadioLinks.Capacity = 1;
	t.Unit.RadioLinks.IsAllocated = false;
	t.CarrierLinks[0] = nullptr;
	t.Carrier.RadioLinks.Items = t.CarrierLinks;
	t.Carrier.RadioLinks.Capacity = 1;
	t.Carrier.RadioLinks.IsAllocated = false;
	t.Loco.Moving = false;
	t.Loco.Powered = true;
	t.Loco.Id = ClassID{};
	t.Loco.RefCount = 1; // the unit's own reference
	t.Unit.Locomotor = &t.Loco;

	t.Building.Type = &t.Plant;
	t.Building.Owner = &t.Other;
	t.Building.NextObject = nullptr;
	t.Building.RadioLinks.Items = nullptr;
	t.Building.RadioLinks.Capacity = 0;
	t.Building.Passengers.FirstPassenger = nullptr;
	t.Building.Passengers.NumPassengers = 0;
	for (AnimClass *& anim : t.Building.Anims) {
		anim = nullptr;
	}
	Place(t.Building, Centre(3, 3));
	t.Overlay.Crushable = false;
	t.Overlay.Wall = false;
	t.Overlay.CrushSound = -1;
}

void TestSetDestination(Things & t)
{
	UnitClass & unit = t.Unit;
	CellClass * const cell = Cell(6, 5);
	AbstractClass * const marker = Cell(1, 1);

	// The same destination again: nothing, not even FootClass's body
	// (which clears unknown_5A0).
	Ready(t);
	unit.Destination = cell;
	unit.unknown_5A0 = marker;
	unit.UnitClass::SetDestination(cell, true);
	Check("same destination: kept", unit.Destination == cell && unit.unknown_5A0 == marker);

	// The same destination with the flag at +0x1F8: the flag drops and
	// FootClass's body runs.
	Ready(t);
	unit.Destination = cell;
	unit.unknown_5A0 = marker;
	unit.UnlimboingInfantry = true;
	unit.UnitClass::SetDestination(cell, true);
	Check("flagged: the flag drops", !unit.UnlimboingInfantry);
	Check("flagged: FootClass's body ran", unit.Destination == cell && unit.unknown_5A0 == nullptr);

	// Deployed and not held by a magnetron: AbortMotion, no destination.
	Ready(t);
	t.Unit.Deployed = true;
	unit.Destination = marker;
	unit.unknown_5A0 = marker;
	unit.UnitClass::SetDestination(cell, true);
	Check("deployed: motion aborted", unit.Destination == nullptr && unit.unknown_5A0 == nullptr);

	// A plain cell: the path's first step is dropped, then FootClass's
	// body takes the cell.
	Ready(t);
	unit.PathDirections[0] = 3;
	unit.UnitClass::SetDestination(cell, true);
	Check("plain cell: taken", unit.Destination == cell);
	CheckIs("plain cell: no path step", unit.PathDirections[0], -1);
	CheckIs("plain cell: no radio", t.Unit.Commands + t.Unit.FirstLinkCount, 0);

	// Entering a bio reactor without a radio contact: the unit queues up
	// for it and stays (FootClass's body with null).
	Ready(t);
	t.Plant.UnitAbsorb = true;
	unit.CurrentMission = Mission::Enter;
	unit.Destination = marker;
	unit.ArchiveTarget = marker;
	unit.UnitClass::SetDestination(&t.Building, true);
	Check("bio reactor: queued up", unit.QueueUpToEnter == &t.Building);
	Check("bio reactor: no destination, no archive", unit.Destination == nullptr && unit.ArchiveTarget == nullptr);

	// Another vehicle to enter: queued up for in the same way.
	Ready(t);
	unit.CurrentMission = Mission::Sleep;
	unit.QueuedMission = Mission::Enter;
	unit.UnitClass::SetDestination(&t.Carrier, true);
	Check("vehicle to enter: queued up", unit.QueueUpToEnter == &t.Carrier && unit.Destination == nullptr);

	// Linked to a weapons factory at (3, 3): only its exit cell (7, 4) is
	// taken; anything else goes to the navigation queue, the destination
	// unchanged.
	Ready(t);
	t.Plant.WeaponsFactory = true;
	t.Links[0] = &t.Building;
	unit.CurrentMission = Mission::Guard;
	unit.Destination = marker;
	unit.UnitClass::SetDestination(cell, true);
	Check("factory: elsewhere queued", unit.Destination == marker && unit.NavQueue.Count == 1 && unit.NavQueue.Items[0] == cell);
	unit.UnitClass::SetDestination(Cell(7, 4), true);
	Check("factory: the exit cell taken", unit.Destination == Cell(7, 4));
	t.Links[0] = nullptr;
}

void TestUpdatePosition(Things & t)
{
	UnitClass & unit = t.Unit;

	// Any `how` but 2: only the crush part and the tail.
	Ready(t);
	unit.UnitClass::UpdatePosition(1);
	CheckIs("how 1: TryCrushCell asked", t.Unit.Crushes, 1);
	Check("how 1: on its own cell, no warning",
		t.Unit.LastCrushCell.X == 5 && t.Unit.LastCrushCell.Y == 5 && !t.Unit.LastCrushWarn);
	CheckIs("how 1: no sight", t.Unit.Sights, 0);

	// A crusher on a crushable overlay: the overlay is crushed, the
	// rocking grows by 0.02 (chopped) and IsCrushingSomething drops.
	{
		Ready(t);
		LentArray<OverlayTypeClass *> lent(OverlayTypeClass::Array, t.OverlayItems, 1);
		t.Type.Crusher = true;
		t.Overlay.Crushable = true;
		Cell(5, 5)->OverlayTypeIndex = 0;
		unit.UnitClass::UpdatePosition(1);
		Check("crusher: no longer crushing", !unit.IsCrushingSomething);
		Check("crusher: rocking + 0.02", unit.RockingForwardsPerFrame == 0.519999980926513671875f);
		// A wall only for MovementZone 12.
		Ready(t);
		t.Type.Crusher = true;
		t.Overlay.Wall = true;
		t.Type.MovementZone = 0;
		Cell(5, 5)->OverlayTypeIndex = 0;
		unit.UnitClass::UpdatePosition(1);
		Check("crusher: a wall is not crushed by zone 0", unit.IsCrushingSomething && unit.RockingForwardsPerFrame == 0.5f);
		Cell(5, 5)->OverlayTypeIndex = -1;
		t.Type.Crusher = false;
	}

	// Eaten by the building it drove into (a grinder): the building's
	// owner gets the vehicle's refund and its passenger's, both go.
	Ready(t);
	Cell(5, 5)->FirstObject = &t.Building;
	t.Plant.Grinding = true;
	unit.CurrentMission = Mission::Eaten;
	unit.Destination = &t.Building;
	t.Unit.Refund = 300;
	t.Rider.Refund = 100;
	unit.Passengers.AddPassenger(&t.Rider);
	unit.UnitClass::UpdatePosition(2);
	CheckIs("grinder: paid to the building's owner", t.Other.Balance, 400);
	CheckIs("grinder: the passenger is gone", t.Rider.UnInits, 1);
	CheckIs("grinder: the vehicle is gone", t.Unit.UnInits, 1);
	Check("grinder: no passengers left", unit.Passengers.FirstPassenger == nullptr);
	CheckIs("grinder: no tail", t.Unit.Crushes, 0);

	// Absorbed by a bio reactor that accepts it: off the map, inside the
	// building, the building's owner rechecks its power.
	Ready(t);
	Cell(5, 5)->FirstObject = &t.Building;
	t.Plant.UnitAbsorb = true;
	t.Plant.ExtraPowerBonus = 50;
	t.Other.RecheckPower = false;
	unit.CurrentMission = Mission::Enter;
	unit.Destination = &t.Building;
	unit.OnBridge = true;
	t.Unit.CommandAnswer = RadioCommand::AnswerPositive;
	unit.UnitClass::UpdatePosition(2);
	Check("bio reactor: QueryCanEnter asked",
		t.Unit.LastCommand == RadioCommand::QueryCanEnter && t.Unit.LastCommandTarget == &t.Building);
	// Limbo (slot 53) here and again in PassengersClass::AddPassenger.
	CheckIs("bio reactor: limboed twice", t.Unit.Limbos, 2);
	Check("bio reactor: inside", t.Building.Passengers.FirstPassenger == &t.Unit && !unit.OnBridge);
	Check("bio reactor: power rechecked", t.Other.RecheckPower);
	CheckIs("bio reactor: undiscovered", t.Unit.Undiscovers, 1);
	// Refused: stop, guard, scatter (ignoring mission and destination).
	Ready(t);
	Cell(5, 5)->FirstObject = &t.Building;
	t.Plant.UnitAbsorb = true;
	unit.CurrentMission = Mission::Enter;
	unit.Destination = &t.Building;
	t.Unit.CommandAnswer = RadioCommand::AnswerNegative;
	unit.UnitClass::UpdatePosition(2);
	Check("bio reactor refused: guard queued", t.Unit.QueuedCount == 1 && t.Unit.Queued[0] == Mission::Guard && !t.Unit.LastQueueStart);
	Check("bio reactor refused: scattered", t.Unit.Scatters == 1 && t.Unit.LastScatterMission && t.Unit.LastScatterDestination);
	CheckIs("bio reactor refused: not limboed", t.Unit.Limbos, 0);

	// Boarding a transport in the same cell that accepts it.
	Ready(t);
	Cell(5, 5)->FirstObject = &t.Carrier;
	t.Links[0] = &t.Carrier;
	unit.CurrentMission = Mission::Enter;
	t.Unit.CommandAnswer = RadioCommand::AnswerPositive;
	unit.UnitClass::UpdatePosition(2);
	Check("transport: QueryCanEnter asked", t.Unit.LastCommand == RadioCommand::QueryCanEnter && t.Unit.LastCommandTarget == &t.Carrier);
	Check("transport: aboard", t.Carrier.Passengers.FirstPassenger == &t.Unit && unit.Transporter == &t.Carrier);
	CheckIs("transport: limboed twice", t.Unit.Limbos, 2);
	t.Links[0] = nullptr;

	// LIBRARY Delta4 (Phobos 0.4): the same on a bridge's deck (the
	// transport in the bridge list). gamemd clears OnBridge with the vehicle
	// still marked; from Delta 4 it is marked Up first (off the deck's
	// list).
	for (int library = 0; library < 2; ++library) {
		Ready(t);
		Cell(5, 5)->FirstObject = nullptr;
		Cell(5, 5)->AltObject = &t.Carrier;
		t.Carrier.NextObject = nullptr;
		t.Links[0] = &t.Carrier;
		unit.CurrentMission = Mission::Enter;
		unit.OnBridge = true;
		t.Unit.CommandAnswer = RadioCommand::AnswerPositive;
		int const marks = t.Unit.Marks;
		Library::Clear();
		if (library == 1) {
			Library::Select(Library::Id::Delta4);
		}
		unit.UnitClass::UpdatePosition(2);
		Check(library == 0 ? "deck transport: gamemd, aboard, not marked" : "deck transport: Delta4, aboard, marked Up",
			unit.Transporter == &t.Carrier && !unit.OnBridge && t.Unit.Marks - marks == library
				&& (library == 0 || (t.Unit.LastMark == MarkType::Up && !unit.IsOnMap)));
		Library::Clear();
		Cell(5, 5)->AltObject = nullptr;
		t.Links[0] = nullptr;
	}

	// Tethered harvester told to leave by its link: back to harvesting.
	// Then the sight, and the rearm timer (nowhere to go): a quarter of
	// the rate, toward zero (30 / 4 = 7, -30 / 4 = -7).
	Ready(t);
	t.Type.Harvester = true;
	unit.IsTether = true;
	unit.IsAlive = false; // no FootClass body
	t.Unit.FirstLinkAnswer = RadioCommand::AnswerLeave;
	t.Unit.Rof = 30;
	unit.UnitClass::UpdatePosition(2);
	Check("tether: NotifyUnloaded sent", t.Unit.FirstLinkCount == 1 && t.Unit.FirstLinkSent[0] == RadioCommand::NotifyUnloaded);
	Check("tether: harvest queued at once", t.Unit.QueuedCount == 1 && t.Unit.Queued[0] == Mission::Harvest && t.Unit.LastQueueStart);
	Check("sight both ways", t.Unit.Sights == 1 && t.Unit.SightsBack == 1);
	Check("rearm: a quarter of the rate", unit.RearmTimer.StartTime == 200 && unit.RearmTimer.TimeLeft == 7);
	CheckIs("tether: the tail ran", t.Unit.Crushes, 1);
	Ready(t);
	unit.IsAlive = false;
	t.Unit.Rof = -30;
	unit.UnitClass::UpdatePosition(2);
	CheckIs("rearm: toward zero", unit.RearmTimer.TimeLeft, -7);
	// Not for MobileFire, nor with a path step.
	Ready(t);
	unit.IsAlive = false;
	t.Unit.Rof = 30;
	unit.PathDirections[0] = 2;
	unit.UnitClass::UpdatePosition(2);
	CheckIs("rearm: not with a path", unit.RearmTimer.StartTime, -1);

	// Standing still where it may not stand (answer 7): it blows up with
	// its full health, defenses ignored, and the tail does not run.
	Ready(t);
	t.Unit.Occupied = 7;
	unit.Health = 80;
	int const anims = AnimClass::Array.Count;
	unit.UnitClass::UpdatePosition(2);
	CheckIs("blocked: damaged once", t.Unit.DamagesReceived, 1);
	CheckIs("blocked: the full health", t.Unit.LastDamage, 80);
	Check("blocked: defenses ignored", t.Unit.LastDamageIgnoredDefenses && !t.Unit.LastDamagePreventedEscape);
	CheckIs("blocked: an animation made", AnimClass::Array.Count, anims + 1);
	CheckIs("blocked: no tail", t.Unit.Crushes, 0);
	DropAnims(anims, DestroyedObjects.Count);
	// While entering it scatters instead and the tail runs.
	Ready(t);
	t.Unit.Occupied = 7;
	unit.IsAlive = false;
	unit.CurrentMission = Mission::Enter;
	unit.UnitClass::UpdatePosition(2);
	Check("blocked, entering: scattered", t.Unit.Scatters == 1 && t.Unit.DamagesReceived == 0 && t.Unit.Crushes == 1);
	// Moving: nothing.
	Ready(t);
	t.Unit.Occupied = 7;
	unit.IsAlive = false;
	t.Loco.Moving = true;
	unit.UnitClass::UpdatePosition(2);
	Check("blocked, moving: nothing", t.Unit.Scatters == 0 && t.Unit.DamagesReceived == 0);
}

} // namespace

int main()
{
	world = new World;
	things = new Things;
	TestSetDestination(*things);
	TestUpdatePosition(*things);
	Game::IsActive = false;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
