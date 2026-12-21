// VERIFIES 0x4D6AA0
// VERIFIES 0x4DC790
// VERIFIES 0x4DF040
// VERIFIES 0x4DDC60
// FootClass's guard mission and the three slots the aircraft code waits
// for (wave 13b), on the wave 10a ground. Expected values by hand from the
// disassembly; the guard's delays are predicted with a copy of the
// scenario's generator, and the cell the map's search picks near an allied
// building (NearByLocation) is asked of the map again. The guard range
// (slot 199, 0x707E60) is answered by the test's vehicle, and a slave
// miner's recall (0x6B0CC0) is checked on a real, empty manager. The bodies
// run on concrete doubles by their qualified names.
#include "w13f_common.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "ground/groundtype.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "runtime/fpu.h"
#include "runtime/pending.h"
#include "spawn/slavemanagerclass.h"
#include "team/teamclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <cstring>
#include <functional>
#include <utility>
#include <vector>

using namespace W13f;

namespace {

World * world = nullptr;

// The guard range (slot 199) the test answers while one is set; otherwise
// TechnoClass's own (0x707E60, converted in wave 13b and pinned in
// w13u_technoslots_test).
std::function<int(TechnoClass const *, int)> rangeAnswer;

// Sets rangeAnswer for a scope.
struct RangeAnswer
{
	explicit RangeAnswer(std::function<int(TechnoClass const *, int)> answer) { rangeAnswer = std::move(answer); }
	~RangeAnswer() { rangeAnswer = nullptr; }
	RangeAnswer(RangeAnswer const &) = delete;
	RangeAnswer & operator=(RangeAnswer const &) = delete;
};

// What the dock search asked of slot 331.
struct DockAsk
{
	BuildingTypeClass * Type;
	int Second;
	int Third;
	int Distance; // what *distance held on entry
};

// What slot 331 answers for one type.
struct DockAnswer
{
	BuildingTypeClass * Type;
	BuildingClass * Building;
	int Distance;
};

// A vehicle whose dock question (slot 331) answers from a script, each
// question recorded, and whose guard range (slot 199) is rangeAnswer's.
struct Guard : Vehicle
{
	int GetGuardRange(int mode) const override
	{
		return rangeAnswer ? rangeAnswer(this, mode) : Vehicle::GetGuardRange(mode);
	}
	BuildingClass * FindCloserDockBuilding(BuildingTypeClass * type, int second, int third, int * distance) const override
	{
		DockAsks.push_back(DockAsk{type, second, third, *distance});
		for (DockAnswer const & answer : Docks) {
			if (answer.Type == type) {
				*distance = answer.Distance;
				return answer.Building;
			}
		}
		return nullptr;
	}
	std::vector<DockAnswer> Docks;
	mutable std::vector<DockAsk> DockAsks;
};

// RulesClass::GuardModeStray (+0x1724): the value given.
int SetGuardModeStray(RulesClass * rules, int value)
{
	rules->GuardModeStray = value;
	return value;
}

constexpr double Rate = 0.25; // the Area_Guard mission's Rate here: 225 frames

// The guard's answer at the end: Rate x 900 (twice for an aircraft) plus
// 1 to 5 from the generator, a sixth of it when `close`.
int Delay(bool aircraft, bool close = false)
{
	Randomizer copy = ScenarioClass::Instance->Random;
	int delay = FPU::Ftol(FPU::Chop_Multiply(Rate, 900.0));
	if (aircraft) {
		delay *= 2;
	}
	delay += copy.RandomRanged(1, 5);
	return close ? delay / 6 : delay;
}

struct Things
{
	HouseTypeClass Country;
	HouseClass House;
	HouseClass Enemy;
	UnitTypeClass Type;
	Guard Unit;
	Things()
	{
		House.Type = &Country;
		House.ArrayIndex = 0;
		Enemy.Type = &Country;
		Enemy.ArrayIndex = 1;
		Unit.Type = &Type;
		Unit.Owner = &House;
	}
	~Things()
	{
		Unit.Target = nullptr;
		Unit.ArchiveTarget = nullptr;
		Unit.Destination = nullptr;
		Unit.SlaveManager = nullptr;
		Unit.BunkerLinkedItem = nullptr;
		Unit.NavQueue.Clear();
		Unit.Type = nullptr;
		Unit.Owner = nullptr;
		Unit.InLimbo = true;
	}
};

// Back to a computer player's unarmed vehicle at (5, 5) on Area_Guard with
// nothing archived, queued or recorded.
void Ready(Things & t)
{
	world->Reset();
	Guard & unit = t.Unit;
	Place(unit, Centre(5, 5));
	unit.Target = nullptr;
	unit.ArchiveTarget = nullptr;
	unit.Destination = nullptr;
	unit.BunkerLinkedItem = nullptr;
	unit.SlaveManager = nullptr;
	unit.ShouldEnterAbsorber = false;
	unit.ShouldEnterOccupiable = false;
	unit.ShouldGarrisonStructure = false;
	unit.IsFiring = false;
	unit.unknown_bool_68E = false;
	unit.NavQueue.Clear();
	unit.NavQueueLoops = false;
	unit.TargetingTimer = CDTimerClass{};
	unit.CurrentMission = Mission::Area_Guard;
	unit.QueuedMission = Mission::None;
	unit.DestinationsSet = 0;
	unit.LastDestinationSet = nullptr;
	unit.TargetsSet = 0;
	unit.LastTargetSet = nullptr;
	unit.Approaches = 0;
	unit.LastApproachUnknown = true;
	unit.IdleActionUpdates = 0;
	t.Type.Harvester = false;
	t.Type.IsTrain = false;
	t.Type.Weapon[0].WeaponType = nullptr;
	t.Type.Weapon[1].WeaponType = nullptr;
	t.House.IsHumanPlayer = false;
}

void TestAreaGuard(Things & t)
{
	Guard & unit = t.Unit;
	MissionControlClass & control = MissionControlClass::Array[static_cast<int>(Mission::Area_Guard)];
	double const savedRate = control.Rate;
	control.Rate = Rate;
	int guardRange = 0x300;
	std::vector<int> rangeModes;
	RangeAnswer range([&](TechnoClass const * self, int mode) {
		(void)self;
		rangeModes.push_back(mode);
		return guardRange;
	});

	// In a bunker: Guard queued and started, 1.
	Ready(t);
	unit.BunkerLinkedItem = &unit;
	CheckIs("bunker: 1", unit.FootClass::Mission_AreaGuard(), 1);
	Check("bunker: on Guard at once, nothing else", unit.CurrentMission == Mission::Guard && rangeModes.empty()
		&& unit.IdleActionUpdates == 0 && unit.ArchiveTarget == nullptr);

	// Ordered into a reactor, a battle bunker or a neutral building: off it
	// goes (none here), Rate x 900.
	for (int which = 0; which < 3; ++which) {
		Ready(t);
		unit.ShouldEnterAbsorber = which == 0;
		unit.ShouldEnterOccupiable = which == 1;
		unit.ShouldGarrisonStructure = which == 2;
		CheckIs("ordered in: Rate x 900", unit.FootClass::Mission_AreaGuard(), 225);
		Check("ordered in: nothing else", rangeModes.empty() && unit.IdleActionUpdates == 0
			&& unit.ArchiveTarget == nullptr && unit.QueuedMission == Mission::None);
	}

	// Plain: its own cell archived, the guard range asked (1), an idle
	// action asked for, Rate x 900 plus 1 to 5.
	Ready(t);
	int expected = Delay(false);
	CheckIs("plain: the delay", unit.FootClass::Mission_AreaGuard(), expected);
	Check("plain: its cell archived, range asked with 1, an idle action", unit.ArchiveTarget == &world->At(5, 5)
		&& rangeModes.size() == 1 && rangeModes[0] == 1 && unit.IdleActionUpdates == 1 && unit.Approaches == 0
		&& unit.DestinationsSet == 0 && unit.TargetsSet == 0);
	// Something queued: nothing archived.
	Ready(t);
	unit.QueuedMission = Mission::Move;
	unit.FootClass::Mission_AreaGuard();
	Check("plain, a mission queued: nothing archived, no idle action", unit.ArchiveTarget == nullptr
		&& unit.IdleActionUpdates == 0);

	// A harvester: Harvest queued and begun, 2 to 11.
	Ready(t);
	t.Type.Harvester = true;
	{
		Randomizer copy = ScenarioClass::Instance->Random;
		expected = copy.RandomRanged(1, 10) + 1;
	}
	rangeModes.clear();
	CheckIs("harvester: 2 to 11", unit.FootClass::Mission_AreaGuard(), expected);
	Check("harvester: harvesting, nothing archived", unit.CurrentMission == Mission::Harvest
		&& unit.QueuedMission == Mission::None && unit.ArchiveTarget == nullptr && rangeModes.empty());

	// LIBRARY Delta6 (Phobos 0.5): Harvester.CanGuardArea=yes, a human
	// player's: it guards as any unit (its cell archived, an idle action);
	// a computer player's, Delta 5 or no key: Harvest as gamemd.
	{
		char savedId[sizeof(t.Type.ID)];
		std::memcpy(savedId, t.Type.ID, sizeof(savedId));
		std::strcpy(t.Type.ID, "W13LMINER");
		CCINIClass rules;
		rules.WriteString("W13LMINER", "Harvester.CanGuardArea", "yes");
		struct MinerCase
		{
			Library::Id Series;
			bool Human;
			bool Keys;
			bool Guards;
			char const * What;
		};
		for (MinerCase const c : {MinerCase{Library::Id::Delta6, true, true, true, "delta6 miner guard: guards"},
				 MinerCase{Library::Id::Delta6, false, true, false, "delta6 miner guard, computer's: harvests"},
				 MinerCase{Library::Id::Delta5, true, true, false, "delta5 miner guard: harvests"},
				 MinerCase{Library::Id::Delta6, true, false, false, "delta6 miner guard, no key: harvests"}}) {
			Library::Clear();
			Library::Select(c.Series);
			if (c.Keys) {
				Library::Read_Techno_Type(&t.Type, &rules);
			}
			Ready(t);
			t.Type.Harvester = true;
			t.House.IsHumanPlayer = c.Human;
			{
				Randomizer copy = ScenarioClass::Instance->Random;
				expected = c.Guards ? Delay(false) : copy.RandomRanged(1, 10) + 1;
			}
			CheckIs(c.What, unit.FootClass::Mission_AreaGuard(), expected);
			Check(c.What, c.Guards ? unit.CurrentMission == Mission::Area_Guard && unit.ArchiveTarget == &world->At(5, 5)
				&& unit.IdleActionUpdates == 1 : unit.CurrentMission == Mission::Harvest);
		}
		// RequireTarget=yes, armed: a look that finds nothing sends it to
		// Harvest; no look yet (its timer running) it guards; one that
		// cannot look on its own (unarmed) harvests at once.
		rules.WriteString("W13LMINER", "Harvester.CanGuardArea.RequireTarget", "yes");
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		Library::Read_Techno_Type(&t.Type, &rules);
		WeaponTypeClass minerGun;
		BulletTypeClass minerShell;
		minerGun.Projectile = &minerShell;
		minerGun.Range = 0x400;
		Ready(t);
		t.Type.Harvester = true;
		t.Type.CanPassiveAquire = true;
		t.Type.Weapon[0].WeaponType = &minerGun;
		t.House.IsHumanPlayer = true;
		// (The look draws from the generator first.)
		int const lookedAnswer = unit.FootClass::Mission_AreaGuard();
		Check("delta6 RequireTarget, nothing found: 2 to 11", lookedAnswer >= 2 && lookedAnswer <= 11);
		Check("delta6 RequireTarget, nothing found: harvesting", unit.CurrentMission == Mission::Harvest
			&& unit.IdleActionUpdates == 0);
		Ready(t);
		t.Type.Harvester = true;
		t.Type.CanPassiveAquire = true;
		t.Type.Weapon[0].WeaponType = &minerGun;
		t.House.IsHumanPlayer = true;
		unit.TargetingTimer.Start(100);
		expected = Delay(false);
		CheckIs("delta6 RequireTarget, no look yet: the delay", unit.FootClass::Mission_AreaGuard(), expected);
		Check("delta6 RequireTarget, no look yet: guarding", unit.CurrentMission == Mission::Area_Guard
			&& unit.IdleActionUpdates == 1);
		Ready(t);
		t.Type.Harvester = true;
		t.Type.CanPassiveAquire = true;
		t.House.IsHumanPlayer = true;
		unit.FootClass::Mission_AreaGuard();
		Check("delta6 RequireTarget, unarmed: harvesting", unit.CurrentMission == Mission::Harvest
			&& unit.ArchiveTarget == nullptr);
		Library::Clear();
		std::memcpy(t.Type.ID, savedId, sizeof(savedId));
		t.Type.CanPassiveAquire = false;
		t.Type.Harvester = false;
		t.Type.Weapon[0].WeaponType = nullptr;
	}

	// A slave miner calls its slaves in, then guards as before.
	Ready(t);
	SlaveManagerClass manager{};
	manager.State = SlaveManagerClass::Ready;
	unit.SlaveManager = &manager;
	expected = Delay(false);
	CheckIs("slave miner: the delay", unit.FootClass::Mission_AreaGuard(), expected);
	Check("slave miner: its slaves recalled (StartScanning)", manager.State == SlaveManagerClass::Scanning
		&& manager.LastScanFrame == 0x7FFFFFFF);
	unit.SlaveManager = nullptr;

	// Straying: 1,024 leptons from the archived cell against a range of
	// 930 x 1.1 = 1,023: the target dropped, back to the cell.
	CellClass * const far = &world->At(5, 9);
	CheckIs("stray: the distance (premise)", t.Unit.DistanceFrom3D(far), 1024);
	Ready(t);
	unit.ArchiveTarget = far;
	guardRange = 930;
	unit.FootClass::Mission_AreaGuard();
	Check("stray: target dropped, heading back", unit.TargetsSet == 1 && unit.LastTargetSet == nullptr
		&& unit.DestinationsSet == 1 && unit.LastDestinationSet == far && unit.ArchiveTarget == far);
	// 931 x 1.1 = 1,024: within.
	Ready(t);
	unit.ArchiveTarget = far;
	guardRange = 931;
	unit.FootClass::Mission_AreaGuard();
	Check("stray: at the range, stays", unit.TargetsSet == 0 && unit.DestinationsSet == 0);
	// Firing, or going somewhere: stays.
	Ready(t);
	unit.ArchiveTarget = far;
	guardRange = 930;
	unit.IsFiring = true;
	unit.FootClass::Mission_AreaGuard();
	Check("stray, firing: stays", unit.TargetsSet == 0 && unit.DestinationsSet == 0);
	Ready(t);
	unit.ArchiveTarget = far;
	unit.Destination = &world->At(6, 6);
	unit.FootClass::Mission_AreaGuard();
	Check("stray, under way: stays", unit.TargetsSet == 0 && unit.DestinationsSet == 0);
	// Guarding a foot: the rules' GuardModeStray instead (256 leptons away,
	// under the guard range).
	Ready(t);
	guardRange = 0x1000;
	int const stray = SetGuardModeStray(RulesClass::Instance, 0x80);
	Vehicle ward;
	Place(ward, Centre(6, 5));
	CheckIs("ward: the distance (premise)", unit.DistanceFrom3D(&ward), 256);
	unit.ArchiveTarget = &ward;
	unit.FootClass::Mission_AreaGuard();
	Check("ward: GuardModeStray, under 256: heading for it", stray < 256 && unit.DestinationsSet == 1
		&& unit.LastDestinationSet == &ward);
	unit.ArchiveTarget = nullptr;
	ward.InLimbo = true;
	guardRange = 0x300;

	// With a target: it closes in (slot 335 with false), no idle action.
	Ready(t);
	FakeObject site;
	Place(site, Centre(7, 5));
	unit.Target = &site;
	expected = Delay(false);
	CheckIs("target: the delay", unit.FootClass::Mission_AreaGuard(), expected);
	Check("target: closing in", unit.Approaches == 1 && !unit.LastApproachUnknown && unit.IdleActionUpdates == 0);
	// Rearming, 40 frames left: gamemd the whole delay; LIBRARY Delta6
	// (Phobos 0.5's fix) the 40, as Mission_Guard; never later than the
	// delay (300 frames left: the delay).
	unit.RearmTimer.Start(40);
	expected = Delay(false);
	CheckIs("rearming: the delay (gamemd)", unit.FootClass::Mission_AreaGuard(), expected);
	Library::Select(Library::Id::Delta6);
	CheckIs("rearming, delta6: the frames left", unit.FootClass::Mission_AreaGuard(), 40);
	unit.RearmTimer.Start(300);
	expected = Delay(false);
	CheckIs("rearming longer, delta6: the delay", unit.FootClass::Mission_AreaGuard(), expected);
	Library::Clear();
	unit.RearmTimer.Start(0);
	// A primary weapon of two cells' range: a sixth from 282 to 768
	// leptons (512 here), not at 200 or 770, nor with a longer weapon.
	WeaponTypeClass gun;
	BulletTypeClass shell;
	gun.Projectile = &shell;
	gun.Range = 0x200;
	t.Type.Weapon[0].WeaponType = &gun;
	struct Case
	{
		int Dx;
		int WeaponRange;
		bool Close;
	};
	for (Case const c : {Case{512, 0x200, true}, Case{200, 0x200, false}, Case{770, 0x200, false},
			 Case{512, 0x201, false}}) {
		Ready(t);
		t.Type.Weapon[0].WeaponType = &gun;
		gun.Range = c.WeaponRange;
		site.Location = CoordStruct{unit.Location.X + c.Dx, unit.Location.Y, unit.Location.Z};
		unit.Target = &site;
		expected = Delay(false, c.Close);
		char what[64];
		std::snprintf(what, sizeof(what), "target %d leptons, range %d", c.Dx, c.WeaponRange);
		CheckIs(what, unit.FootClass::Mission_AreaGuard(), expected);
	}
	unit.Target = nullptr;
	t.Type.Weapon[0].WeaponType = nullptr;

	// The navigation queue: a computer player's foot going nowhere whose
	// archive target is the first stop heads there and drops it (back on
	// the end when the queue loops).
	CellClass * const stop = &world->At(5, 6);
	Ready(t);
	unit.NavQueue.AddItem(stop);
	unit.ArchiveTarget = stop;
	unit.FootClass::Mission_AreaGuard();
	Check("queue: heading for the stop, dropped", unit.DestinationsSet == 1 && unit.LastDestinationSet == stop
		&& unit.NavQueue.Count == 0);
	Ready(t);
	unit.NavQueue.AddItem(stop);
	unit.ArchiveTarget = stop;
	unit.NavQueueLoops = true;
	unit.FootClass::Mission_AreaGuard();
	Check("queue, looping: back on the end", unit.DestinationsSet == 1 && unit.NavQueue.Count == 1
		&& unit.NavQueue.Items[0] == stop);
	// A human player's, one under way, or one archiving something else:
	// nothing.
	for (int which = 0; which < 3; ++which) {
		Ready(t);
		unit.NavQueue.AddItem(stop);
		unit.ArchiveTarget = which == 2 ? &world->At(6, 5) : stop;
		t.House.IsHumanPlayer = which == 0;
		if (which == 1) {
			unit.Destination = &world->At(6, 6);
		}
		unit.FootClass::Mission_AreaGuard();
		Check("queue: left alone", unit.DestinationsSet == 0 && unit.NavQueue.Count == 1);
	}

	// Guarding a cell with an allied building: the free cell NearByLocation
	// finds around it (track speed, the zone of its own cell, 1 x 1) is
	// archived instead. Not for a human player or an enemy's building.
	// (Clear ground is opened to tracks for the search; the building's own
	// cell is marked occupied, so the map answers another.)
	float & trackCost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1];
	float const savedCost = trackCost;
	trackCost = 1.0f;
	Game::IsActive = true;
	BuildingTypeClass depotType;
	FakeBuilding depot;
	depot.Type = &depotType;
	for (int which = 0; which < 3; ++which) {
		Ready(t);
		guardRange = 0x1000;
		CellClass * const at = &world->At(7, 7);
		at->FirstObject = &depot;
		unsigned const savedOccupation = at->OccupationFlags;
		at->OccupationFlags = 0x80; // a building's bit
		depot.NextObject = nullptr;
		depot.Owner = which == 2 ? &t.Enemy : &t.House;
		t.House.IsHumanPlayer = which == 1;
		unit.ArchiveTarget = at;
		CellStruct const own{5, 5};
		int const zone = MapClass::Instance.GetMovementZoneType(own, MovementZone::Normal, false);
		CellStruct found;
		MapClass::Instance.NearByLocation(found, CellStruct{7, 7}, 1, zone, MovementZone::Normal, false, 1, 1, false,
			false, false, true, CellStruct{0, 0}, false, false);
		CellClass * const near = MapClass::Instance.GetCellAt(found);
		unit.FootClass::Mission_AreaGuard();
		if (which == 0) {
			Check("allied building: the map's free cell near it archived", (found.X != 0 || found.Y != 0)
				&& near != at && unit.ArchiveTarget == near);
		} else {
			Check("allied building, human or enemy: the cell kept", unit.ArchiveTarget == at && near != at);
		}
		at->FirstObject = nullptr;
		at->OccupationFlags = savedOccupation;
	}
	Retire(depot);
	trackCost = savedCost;
	guardRange = 0x300;

	// An electric-assault foot without a target charges the first
	// Overpowerable building of its own house beside it (north first, then
	// clockwise): here east, past an enemy coil north and a plain building
	// of its own north-east.
	WarheadTypeClass shock;
	shock.ElectricAssault = true;
	WeaponTypeClass zap;
	zap.Projectile = &shell;
	zap.Warhead = &shock;
	BuildingTypeClass coilType;
	coilType.Overpowerable = true;
	BuildingTypeClass plainType;
	FakeBuilding enemyCoil;
	FakeBuilding plain;
	FakeBuilding coil;
	FakeBuilding farCoil;
	enemyCoil.Type = &coilType;
	enemyCoil.Owner = &t.Enemy;
	plain.Type = &plainType;
	plain.Owner = &t.House;
	coil.Type = &coilType;
	coil.Owner = &t.House;
	farCoil.Type = &coilType;
	farCoil.Owner = &t.House;
	Ready(t);
	t.Type.Weapon[1].WeaponType = &zap;
	world->At(5, 4).FirstObject = &enemyCoil; // north (AdjacentCell 0)
	world->At(6, 4).FirstObject = &plain;     // north-east (1)
	world->At(6, 5).FirstObject = &coil;      // east (2)
	world->At(5, 6).FirstObject = &farCoil;   // south (4)
	expected = Delay(false);
	CheckIs("electric: the delay", unit.FootClass::Mission_AreaGuard(), expected);
	Check("electric: the coil east, Attack queued", unit.TargetsSet == 1 && unit.LastTargetSet == &coil
		&& unit.unknown_bool_68E && unit.QueuedMission == Mission::Attack);
	// LIBRARY Delta6 (Phobos 0.5's fix): an ally's coil too (the north one
	// here, the house allied with its owner); gamemd passes it by.
	t.House.Allies |= 1u << (t.Enemy.ArrayIndex & 0x1F);
	Ready(t);
	t.Type.Weapon[1].WeaponType = &zap;
	world->At(5, 4).FirstObject = &enemyCoil;
	world->At(6, 4).FirstObject = &plain;
	world->At(6, 5).FirstObject = &coil;
	unit.FootClass::Mission_AreaGuard();
	Check("electric: an ally's coil passed by (gamemd's)", unit.LastTargetSet == &coil);
	Ready(t);
	t.Type.Weapon[1].WeaponType = &zap;
	world->At(5, 4).FirstObject = &enemyCoil;
	world->At(6, 4).FirstObject = &plain;
	world->At(6, 5).FirstObject = &coil;
	Library::Select(Library::Id::Delta6);
	unit.FootClass::Mission_AreaGuard();
	Library::Clear();
	Check("electric, delta6: the ally's coil north", unit.TargetsSet == 1 && unit.LastTargetSet == &enemyCoil
		&& unit.QueuedMission == Mission::Attack);
	t.House.Allies &= ~(1u << (t.Enemy.ArrayIndex & 0x1F));
	// Not ElectricAssault: nothing.
	Ready(t);
	shock.ElectricAssault = false;
	t.Type.Weapon[1].WeaponType = &zap;
	world->At(6, 5).FirstObject = &coil;
	unit.FootClass::Mission_AreaGuard();
	Check("electric, plain warhead: nothing", unit.TargetsSet == 0 && !unit.unknown_bool_68E);
	world->Reset();
	for (FakeBuilding * building : {&enemyCoil, &plain, &coil, &farCoil}) {
		Retire(*building);
	}
	Game::IsActive = false;
	t.Type.Weapon[1].WeaponType = nullptr;

	// An aircraft: twice the delay.
	{
		AircraftTypeClass jetType;
		FakeAircraft jet;
		jet.Type = &jetType;
		jet.Owner = &t.House;
		Place(jet, Centre(5, 5));
		jet.CurrentMission = Mission::Area_Guard;
		expected = Delay(true);
		CheckIs("aircraft: twice the delay", jet.FootClass::Mission_AreaGuard(), expected);
		Check("aircraft: its cell archived, an idle action", jet.ArchiveTarget == &world->At(5, 5)
			&& jet.IdleActionUpdates == 1);
		jet.ArchiveTarget = nullptr;
		jet.Type = nullptr;
		jet.Owner = nullptr;
		jet.InLimbo = true;
	}

	// A computer player's saboteur (a C4 type) queues Sabotage against a
	// building target (1); not for a human player, a target that is no
	// building, or one already on Sabotage. CloseRange infantry takes the
	// sixth too.
	{
		InfantryTypeClass soldierType;
		FakeInfantry soldier;
		soldier.Type = &soldierType;
		soldier.Owner = &t.House;
		Place(soldier, Centre(5, 5));
		FakeBuilding works;
		FakeObject truck;
		Place(truck, Centre(7, 5));
		struct Sabotage
		{
			bool C4;
			bool Human;
			bool Building;
			Mission Current;
			bool Queued;
		};
		for (Sabotage const c : {Sabotage{true, false, true, Mission::Area_Guard, true},
				 Sabotage{false, false, true, Mission::Area_Guard, false},
				 Sabotage{true, true, true, Mission::Area_Guard, false},
				 Sabotage{true, false, false, Mission::Area_Guard, false},
				 Sabotage{true, false, true, Mission::Sabotage, false}}) {
			soldierType.C4 = c.C4;
			t.House.IsHumanPlayer = c.Human;
			soldier.CurrentMission = c.Current;
			soldier.QueuedMission = Mission::None;
			soldier.Target = c.Building ? static_cast<AbstractClass *>(&works) : &truck;
			soldier.ArchiveTarget = nullptr;
			soldier.Approaches = 0;
			int const answer = soldier.FootClass::Mission_AreaGuard();
			if (c.Queued) {
				Check("saboteur: Sabotage queued, 1", answer == 1 && soldier.QueuedMission == Mission::Sabotage
					&& soldier.Approaches == 0);
			} else {
				Check("not a saboteur: no Sabotage, closing in", soldier.QueuedMission == Mission::None
					&& soldier.Approaches == 1);
			}
		}
		t.House.IsHumanPlayer = false;
		soldierType.C4 = false;
		soldierType.CloseRange = true;
		soldier.CurrentMission = Mission::Area_Guard;
		soldier.Target = &truck; // 512 leptons
		expected = Delay(false, true);
		CheckIs("CloseRange infantry: a sixth", soldier.FootClass::Mission_AreaGuard(), expected);
		soldier.Target = nullptr;
		soldier.ArchiveTarget = nullptr;
		soldier.Type = nullptr;
		soldier.Owner = nullptr;
		soldier.InLimbo = true;
		truck.InLimbo = true;
		Retire(works);
	}
	control.Rate = savedRate;
}

void TestLeavingMap(Things & t)
{
	Ready(t);
	Guard & unit = t.Unit;
	unit.IsInPlayfield = false;
	Check("leaving: not in the playfield, no", !unit.FootClass::IsLeavingMap());
	unit.IsInPlayfield = true;
	Check("leaving: in the playfield, no team, yes", unit.FootClass::IsLeavingMap());
	// A team that is not moving off the map (not moving at all): no.
	alignas(TeamClass) static unsigned char teamBytes[sizeof(TeamClass)];
	unit.Team = reinterpret_cast<TeamClass *>(teamBytes);
	Check("leaving: a team staying, no", !unit.FootClass::IsLeavingMap());
	unit.Team = nullptr;
	// A train heading for a cell inside the usable area: no; outside, or
	// going nowhere: yes.
	t.Type.IsTrain = true;
	CellClass * const inside = &world->At(5, 5);
	CellClass * const outside = &world->At(0, 0);
	Check("leaving: the cells (premise)", MapClass::Instance.IsWithinUsableArea(CellStruct{5, 5}, true)
		&& !MapClass::Instance.IsWithinUsableArea(CellStruct{0, 0}, true));
	unit.Destination = inside;
	Check("leaving: a train heading inside, no", !unit.FootClass::IsLeavingMap());
	unit.Destination = outside;
	Check("leaving: a train heading outside, yes", unit.FootClass::IsLeavingMap());
	unit.Destination = nullptr;
	Check("leaving: a train going nowhere, yes", unit.FootClass::IsLeavingMap());
	// Not a train: the destination is not looked at.
	t.Type.IsTrain = false;
	unit.Destination = inside;
	Check("leaving: not a train heading inside, yes", unit.FootClass::IsLeavingMap());
	unit.Destination = nullptr;
	unit.IsInPlayfield = false;
}

void TestDock(Things & t)
{
	Ready(t);
	Guard & unit = t.Unit;
	BuildingTypeClass first;
	BuildingTypeClass second;
	FakeBuilding one;
	FakeBuilding two;
	DynamicVectorClass<BuildingTypeClass *> types;
	Check("dock: none of no types", unit.FootClass::TryNearestDockBuilding(&types, 5, 7) == nullptr
		&& unit.DockAsks.empty());
	types.AddItem(&first);
	types.AddItem(&second);
	struct Case
	{
		char const * What;
		BuildingClass * First;
		int FirstDistance;
		BuildingClass * Second;
		int SecondDistance;
		bool SecondPrimary;
		BuildingClass * Expected;
	};
	for (Case const c : {Case{"dock: the nearer second", &one, 500, &two, 300, false, &two},
			 Case{"dock: the nearer first", &one, 300, &two, 500, false, &one},
			 Case{"dock: a tie keeps the first", &one, 300, &two, 300, false, &one},
			 Case{"dock: a first at -1 gives way (quirk)", &one, -1, &two, 500, false, &two},
			 Case{"dock: a farther primary factory wins", &one, 300, &two, 500, true, &two},
			 Case{"dock: the first type has none", nullptr, 0, &two, 700, false, &two},
			 Case{"dock: the second type has none", &one, 300, nullptr, 0, false, &one},
			 Case{"dock: neither", nullptr, 0, nullptr, 0, false, nullptr}}) {
		unit.Docks = {DockAnswer{&first, c.First, c.FirstDistance}, DockAnswer{&second, c.Second, c.SecondDistance}};
		unit.DockAsks.clear();
		two.IsPrimaryFactory = c.SecondPrimary;
		Check(c.What, unit.FootClass::TryNearestDockBuilding(&types, 5, 7) == c.Expected);
		Check("dock: each type asked once, -1 to beat, the arguments passed", unit.DockAsks.size() == 2
			&& unit.DockAsks[0].Type == &first && unit.DockAsks[1].Type == &second
			&& unit.DockAsks[0].Distance == -1 && unit.DockAsks[1].Distance == -1
			&& unit.DockAsks[0].Second == 5 && unit.DockAsks[0].Third == 7 && unit.DockAsks[1].Second == 5
			&& unit.DockAsks[1].Third == 7);
	}
	two.IsPrimaryFactory = false;
	unit.Docks.clear();
}

void TestLandZone()
{
	world->Reset();
	HouseTypeClass country;
	HouseClass house;
	house.Type = &country;
	AircraftTypeClass jetType;
	Plane jet;
	jet.Type = &jetType;
	jet.Owner = &house;
	Place(jet, Centre(9, 9));
	AircraftTypeClass otherType;
	FakeAircraft other;
	other.Type = &otherType;
	other.Owner = &house;
	Place(other, Centre(9, 10));
	AircraftClass * aircraft[2] = {&jet, &other};
	LentArray<AircraftClass *> lent(AircraftClass::Array, aircraft, 2);
	// Clear ground is open to tracks (the landing question asks for them).
	float & trackCost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1];
	float const savedCost = trackCost;
	trackCost = 1.0f;

	CellClass * const spot = &world->At(5, 5);
	Check("land: none for none", !jet.FootClass::IsLandZoneClear(nullptr));
	Check("land: (0, 0) outside the usable area (premise)", !MapClass::Instance.IsWithinUsableArea(CellStruct{0, 0}, true));
	Check("land: outside the usable area, no", !jet.FootClass::IsLandZoneClear(&world->At(0, 0)));
	Check("land: an empty clear cell, yes", jet.FootClass::IsLandZoneClear(spot));
	// Occupied (the cell's flags): not clear to move into.
	spot->OccupationFlags = 0x20;
	Check("land: occupied, no", !jet.FootClass::IsLandZoneClear(spot));
	spot->OccupationFlags = 0;
	// Another living aircraft on the map heading there: no; in limbo, dead,
	// or the aircraft itself: yes.
	other.Destination = spot;
	Check("land: another heading there, no", !jet.FootClass::IsLandZoneClear(spot));
	other.InLimbo = true;
	Check("land: another in limbo heading there, yes", jet.FootClass::IsLandZoneClear(spot));
	other.InLimbo = false;
	other.IsAlive = false;
	Check("land: a dead one heading there, yes", jet.FootClass::IsLandZoneClear(spot));
	other.IsAlive = true;
	other.Destination = nullptr;
	jet.Destination = spot;
	Check("land: itself heading there, yes", jet.FootClass::IsLandZoneClear(spot));
	jet.Destination = nullptr;

	// A techno on the cell: the aircraft itself or its first radio contact,
	// yes; else only a Spawned aircraft over a spawner or another Spawned.
	UnitTypeClass tankType;
	FakeUnit tank;
	tank.Type = &tankType;
	tank.Owner = &house;
	Place(tank, Centre(6, 5));
	CellClass * const taken = &world->At(6, 5);
	taken->FirstObject = &tank;
	tank.NextObject = nullptr;
	Check("land: a tank there, no", !jet.FootClass::IsLandZoneClear(taken));
	TechnoClass * links[1] = {&tank};
	TechnoClass ** const savedLinks = jet.RadioLinks.Items;
	int const savedCapacity = jet.RadioLinks.Capacity;
	jet.RadioLinks.Items = links;
	jet.RadioLinks.Capacity = 1;
	Check("land: its radio contact there, yes", jet.FootClass::IsLandZoneClear(taken));
	jet.RadioLinks.Items = savedLinks;
	jet.RadioLinks.Capacity = savedCapacity;
	jetType.Spawned = true;
	Check("land: Spawned over a plain tank, no", !jet.FootClass::IsLandZoneClear(taken));
	tankType.Spawned = true;
	Check("land: Spawned over a Spawned, yes", jet.FootClass::IsLandZoneClear(taken));
	tankType.Spawned = false;
	alignas(8) static unsigned char spawnerBytes[64];
	tank.SpawnManager = reinterpret_cast<SpawnManagerClass *>(spawnerBytes);
	Check("land: Spawned over a spawner, yes", jet.FootClass::IsLandZoneClear(taken));
	jetType.Spawned = false;
	Check("land: not Spawned over a spawner, no", !jet.FootClass::IsLandZoneClear(taken));
	tank.SpawnManager = nullptr;
	taken->FirstObject = &jet;
	jet.NextObject = nullptr;
	Check("land: itself there, yes", jet.FootClass::IsLandZoneClear(taken));
	taken->FirstObject = nullptr;

	// LIBRARY Delta4 (Phobos 0.4): asked as the type moves. Water has no
	// track cost: gamemd's answer (and Delta 3's) is no; from Delta 4 a
	// Winged type's is yes, a tracked type's still no.
	CellClass * const sea = &world->At(7, 7);
	sea->Land = LandType::Water;
	jetType.SpeedType = 4; // Winged
	Library::Clear();
	Check("land on water: gamemd, no", !jet.FootClass::IsLandZoneClear(sea));
	Library::Select(Library::Id::Delta3);
	Check("land on water: Delta3, no", !jet.FootClass::IsLandZoneClear(sea));
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	Check("land on water: Delta4 Winged, yes", jet.FootClass::IsLandZoneClear(sea));
	jetType.SpeedType = 1; // Track
	Check("land on water: Delta4 tracked, no", !jet.FootClass::IsLandZoneClear(sea));
	Check("land on clear ground: Delta4 tracked, yes", jet.FootClass::IsLandZoneClear(spot));
	Library::Clear();
	sea->Land = LandType::Clear;
	// LIBRARY Delta4 (Phobos 0.4): a carrier on a bridge's deck (the
	// cell's bridge list and its deck occupation), nobody below. gamemd
	// finds no one in the ground list and the deck taken: no; from Delta 4
	// a Spawned aircraft finds the carrier there: yes.
	CellClass * const deck = &world->At(8, 6);
	deck->Flags |= 0x100u;
	Place(tank, Centre(8, 6));
	deck->FirstObject = nullptr;
	deck->AltObject = &tank;
	tank.NextObject = nullptr;
	deck->AltOccupationFlags = 0x20;
	tank.SpawnManager = reinterpret_cast<SpawnManagerClass *>(spawnerBytes);
	jetType.Spawned = true;
	jetType.SpeedType = 4;
	Check("carrier on the deck: gamemd, no", !jet.FootClass::IsLandZoneClear(deck));
	Library::Select(Library::Id::Delta4);
	Check("carrier on the deck: Delta4, yes", jet.FootClass::IsLandZoneClear(deck));
	jetType.Spawned = false;
	Check("carrier on the deck, not Spawned: Delta4, no", !jet.FootClass::IsLandZoneClear(deck));
	Library::Clear();
	tank.SpawnManager = nullptr;
	deck->AltObject = nullptr;
	deck->AltOccupationFlags = 0;
	deck->Flags = 0;

	trackCost = savedCost;
	for (FootClass * foot : {static_cast<FootClass *>(&jet), static_cast<FootClass *>(&other),
			 static_cast<FootClass *>(&tank)}) {
		foot->InLimbo = true;
		foot->Owner = nullptr;
	}
	jet.Type = nullptr;
	other.Type = nullptr;
	tank.Type = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World w;
	world = &w;
	{
		Things t;
		TestAreaGuard(t);
		TestLeavingMap(t);
		TestDock(t);
	}
	TestLandZone();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
