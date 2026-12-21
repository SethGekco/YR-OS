// HouseClass: alliances, the house-wide orders of the map actions, the
// reinforcement edge, the base restart and the pointer clean-up (wave
// 11b, middle range).
// VERIFIES 0x4F9F90 (HouseClass::MakeEnemy)
// VERIFIES 0x4F9B70 (HouseClass::MakeAlly)
// VERIFIES 0x501640 (HouseClass::AllyAIHouses)
// VERIFIES 0x501400 (HouseClass::All_To_Hunt)
// VERIFIES 0x4FC6D0 (HouseClass::DestroyAll)
// VERIFIES 0x50D6D0 (HouseClass::ChronoWarpForcesTo (?))
// VERIFIES 0x50DB00 (HouseClass::UpdateEdgeFromBase (?))
// VERIFIES 0x50C210 (HouseClass::RestartBaseAtConYard (?))
// VERIFIES 0x4FB9B0 (HouseClass::PointerExpired)
//
// Expected values by hand from the pseudocode and the disassembly. The
// callees that are not converted are pending seams whose handlers record
// what they were given (none now: the base plan 0x5054B0 is converted and
// its plan checked). The ChronoWarpTo slot
// (322: 0x4DF7F0 vehicles, 0x522FE0 infantry) is recorded by the test's
// objects. Converted callees
// (CaptureManagerClass::SetOriginalOwnerToCivilian 0x472330,
// UpdateAngerNodes, CanAlly, CellClass::
// FindInfantrySubposition, MapClass::GetCellFromVisibleCoords) are
// separately verified; the spread table is read for the expected cells.
// The campaign (GameMode 0) is played unless a test says otherwise.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "foot/footclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "layer/logicclass.h"
#include "map/cellspread.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "side/sideclass.h"
#include "target/targetindex.h"
#include "trigger/tagclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdint>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

unsigned Bit(int index) { return 1u << index; }

// Four houses of indices 0 .. 3, lent to HouseClass's array; the first is
// the player.
struct Four
{
	Four()
	{
		for (int i = 0; i < 4; ++i) {
			House[i].Type = &Country[i];
			House[i].ArrayIndex = i;
			Items[i] = &House[i];
		}
		SavedItems = HouseClass::ArrayItems;
		SavedCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = Items;
		HouseClass::ArrayCount = 4;
		HouseClass::CurrentPlayer = &House[0];
		SessionClass::Instance.GameMode = 0;
		Unsorted::ScenarioInit = 0;
	}
	~Four()
	{
		HouseClass::CurrentPlayer = nullptr;
		HouseClass::ArrayItems = SavedItems;
		HouseClass::ArrayCount = SavedCount;
		SessionClass::Instance.GameMode = 0;
		SessionClass::Instance.MPGameMode = nullptr;
		Unsorted::ScenarioInit = 0;
	}
	HouseTypeClass Country[4];
	HouseClass House[4];
	HouseClass * Items[4];
	HouseClass ** SavedItems;
	int SavedCount;
};

int AngerAt(HouseClass const & house, HouseClass const * at)
{
	for (int i = 0; i < house.AngerNodes.Count; ++i) {
		if (house.AngerNodes.Items[i].House == at) {
			return house.AngerNodes.Items[i].AngerLevel;
		}
	}
	return -999;
}

// The technos the tests make are never deleted (their destructors would
// reach far); each test takes them off the object lists again.
struct Lists
{
	int Technos = TechnoClass::Array.Count;
	int Foots = FootClass::Array.Count;
	int Logic = LogicClass::Instance.Count;
	~Lists()
	{
		TechnoClass::Array.Count = Technos;
		FootClass::Array.Count = Foots;
		LogicClass::Instance.Count = Logic;
	}
};

UnitTypeClass & PlainType()
{
	static UnitTypeClass type;
	return type;
}

// A techno that remembers the target it was given; listed under its id so
// that a target can name it. (Not alive: the threat estimates pass it
// over.)
struct Aimer : FakeTechno
{
	explicit Aimer(HouseClass * owner) : FakeTechno(AbstractType::Unit)
	{
		Owner = owner;
		InLimbo = false;
		IsAlive = false;
		TypePtr = &PlainType();
		// A fake has no id of its own (-1); each aimer takes the next.
		Create_ID();
		TargetIndex.Add_Index(Fetch_ID(), this);
	}
	void SetTarget(AbstractClass * target) override
	{
		Target = target;
		++TargetsSet;
	}
};

// --- 0x4F9F90 ---------------------------------------------------------------

void TestMakeEnemy()
{
	world.Reset();
	Four four;
	HouseClass & a = four.House[0];
	HouseClass & b = four.House[1];
	a.Allies = Bit(1) | Bit(3);
	b.Allies = Bit(0);
	a.AngerNodes.AddItem(AngerStruct{&b, 5});
	b.AngerNodes.AddItem(AngerStruct{&a, 3});
	b.AngerNodes.AddItem(AngerStruct{&b, 0});
	a.MakeEnemy(&b, false);
	Check("enemy: the alliance goes both ways", a.Allies == Bit(3) && b.Allies == 0);
	// The anger at B grows while B is still an ally: no enemy picked.
	Check("enemy: angrier at the other house, picked while still allied", AngerAt(a, &b) == 6 && a.EnemyHouseIndex == -1);
	// Quirk kept: the other house grows angry at itself; its own anger at
	// the first decides its enemy.
	Check("enemy: the other house angry at itself", AngerAt(b, &b) == 1 && AngerAt(b, &a) == 3 && b.EnemyHouseIndex == 0);
	Check("enemy: AltAllies untouched outside the set-up", a.AltAllies == 0 && b.AltAllies == 0);

	// Not allied: only the anger.
	a.MakeEnemy(&b, false);
	Check("enemy: not allied, only angrier", a.Allies == Bit(3) && AngerAt(a, &b) == 7 && a.EnemyHouseIndex == 1);

	// While a scenario is set up. Quirk kept: AltAllies is masked with "the
	// bit is zero", which is never so: the whole word goes.
	HouseClass & c = four.House[2];
	c.Allies = Bit(1);
	c.AltAllies = 0xFFu;
	Unsorted::ScenarioInit = 1;
	c.MakeEnemy(&b, false);
	Check("enemy, set-up: the alliance and the whole AltAllies word go", c.Allies == 0 && c.AltAllies == 0);
	Unsorted::ScenarioInit = 0;

	// In a multiplayer game a passive country keeps its alliances; nothing
	// at all happens.
	SessionClass::Instance.GameMode = 3;
	four.Country[1].MultiplayPassive = true;
	a.Allies = Bit(1);
	a.MakeEnemy(&b, false);
	Check("enemy, multiplayer: a passive country keeps it", a.Allies == Bit(1) && AngerAt(a, &b) == 7);
	four.Country[1].MultiplayPassive = false;
}

// --- 0x4F9B70 ---------------------------------------------------------------

void TestMakeAlly()
{
	world.Reset();
	Four four;
	Lists lists;
	HouseClass & a = four.House[0];
	HouseClass & b = four.House[1];
	HouseClass & c = four.House[2];

	// Refused (CanAlly, 0x501540): with itself, by a defeated house, and the
	// alliance that would leave no other house to fight (in a running game
	// the active houses may not number the allied ones plus one).
	a.MakeAlly(&a, false);
	Check("ally: not with itself", a.Allies == 0);
	a.Defeated = true;
	a.MakeAlly(&b, false);
	Check("ally: a defeated house is refused", a.Allies == 0);
	a.Defeated = false;
	c.Allies = Bit(1) | Bit(3);
	c.MakeAlly(&a, false);
	Check("ally: the last other house is refused", c.Allies == (Bit(1) | Bit(3)) && c.AltAllies == 0);
	c.Allies = 0;

	// The player allies B: one-sided; the anger at B is taken back and B
	// stops being the enemy.
	a.AngerNodes.AddItem(AngerStruct{&b, 5});
	a.EnemyHouseIndex = 1;
	// What A's units aim at: B's unit, A's own, C's; one of C's aims at B.
	Aimer * const mine1 = new Aimer(&a);
	Aimer * const mine2 = new Aimer(&a);
	Aimer * const mine3 = new Aimer(&a);
	Aimer * const theirs = new Aimer(&c);
	Aimer * const bUnit = new Aimer(&b);
	Aimer * const cUnit = new Aimer(&c);
	Aimer * const ownUnit = new Aimer(&a);
	(void)theirs;
	mine1->Target = bUnit;
	mine2->Target = ownUnit;
	mine3->Target = cUnit;
	theirs->Target = bUnit;
	for (Aimer * each : {mine1, mine2, mine3, theirs}) {
		LogicClass::Instance.AddItem(each);
	}
	a.MakeAlly(&b, false);
	Check("ally: the bit in Allies, one-sided", a.Allies == Bit(1) && b.Allies == 0 && a.AltAllies == 0);
	Check("ally: the anger taken back, no enemy", AngerAt(a, &b) == 0 && a.EnemyHouseIndex == -1);
	Check("ally: aims at the new ally and at its own let go", mine1->Target == nullptr && mine1->TargetsSet == 1
		&& mine2->Target == nullptr && mine2->TargetsSet == 1);
	Check("ally: other aims kept", mine3->Target == cUnit && mine3->TargetsSet == 0 && theirs->Target == bUnit
		&& theirs->TargetsSet == 0);

	// While a scenario is set up any alliance is allowed, the last other
	// house too; the bit is kept in AltAllies as well, and the aims are not
	// looked at.
	mine1->Target = bUnit;
	Unsorted::ScenarioInit = 1;
	a.MakeAlly(&c, false);
	a.MakeAlly(&four.House[3], false);
	Unsorted::ScenarioInit = 0;
	Check("ally, set-up: Allies and AltAllies", a.Allies == (Bit(1) | Bit(2) | Bit(3)) && a.AltAllies == (Bit(2) | Bit(3)));
	Check("ally, set-up: aims are not looked at", mine1->Target == bUnit && mine1->TargetsSet == 1
		&& mine3->Target == cUnit && mine3->TargetsSet == 0);
}

// --- 0x501640 ---------------------------------------------------------------

struct Mode : MPGameModeClass
{
	bool vt_entry_04() override { return true; }
	int FirstValidMapIndex() override { return 0; }
	void PopulateTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void DrawTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void PopulateTeamDropdownForPlayer(void *, int) override {}
	int RandomHumanCountryIndex() override { return 0; }
	bool StartingPositionsToHouseBaseCells(char) override { return false; }
	bool StartingPositionsToHouseBaseCells2(bool) override { return false; }
	bool AllyTeams() override { return false; }
	void CreateMPTeams(DynamicVectorClass<MPTeam *> *) override {}
	bool SpawnBaseUnits(HouseClass *, unsigned) override { return false; }
	bool GenerateStartingUnits(HouseClass *, int &) override { return false; }
};

void TestAllyAIHouses()
{
	world.Reset();
	Four four;
	HouseClass & human = four.House[0];
	HouseClass & first = four.House[1];
	HouseClass & second = four.House[2];
	HouseClass & beaten = four.House[3];
	human.IsHumanPlayer = true;
	beaten.Defeated = true;

	// No mode that asks for it (and the rules' AlliesAllowed clear):
	// nothing.
	human.AllyAIHouses();
	Check("AI allies: not asked for, nothing", !first.IsParanoid && !second.IsParanoid && first.Allies == 0);

	// The rules' AlliesAllowed (+0x14B5) asks for it without a mode; teams
	// in the scenario (TeamsPresent, +0x11E0) still stop it.
	world.Rules.AlliesAllowed = true;
	world.Scenario.TeamsPresent = true;
	Unsorted::ScenarioInit = 1;
	human.AllyAIHouses();
	Check("AI allies: teams present, nothing", !first.IsParanoid && !second.IsParanoid && first.Allies == 0);
	world.Scenario.TeamsPresent = false;
	human.AllyAIHouses();
	Check("AI allies: AlliesAllowed without a mode", first.IsParanoid && second.IsParanoid && first.Allies == Bit(2)
		&& second.Allies == Bit(1));
	world.Rules.AlliesAllowed = false;
	Unsorted::ScenarioInit = 0;
	for (HouseClass * house : {&first, &second}) {
		house->IsParanoid = false;
		house->Allies = 0;
		house->AltAllies = 0;
	}

	static Mode mode;
	SessionClass::Instance.MPGameMode = &mode;
	Unsorted::ScenarioInit = 1;
	human.AllyAIHouses();
	Check("AI allies: every live computer house paranoid", first.IsParanoid && second.IsParanoid && !beaten.IsParanoid
		&& !human.IsParanoid);
	Check("AI allies: the computers allied with each other", first.Allies == Bit(2) && second.Allies == Bit(1)
		&& first.AltAllies == Bit(2) && second.AltAllies == Bit(1));
	Check("AI allies: not with the human or the defeated", (first.Allies & (Bit(0) | Bit(3))) == 0
		&& human.Allies == 0 && beaten.Allies == 0);

	// MakeAlly by a human house in a multiplayer game with the rules'
	// Paranoid (+0x17E0), the ally's type not MultiplayPassive: the
	// computer houses ally each other (AllyAIHouses) as well.
	Unsorted::ScenarioInit = 0;
	for (HouseClass * house : {&first, &second}) {
		house->IsParanoid = false;
		house->Allies = 0;
		house->AltAllies = 0;
	}
	SessionClass::Instance.GameMode = 1;
	// (No side is "Civilian" here: with the countries on side 0 none is
	// refused as a civilian one in a multiplayer game.)
	for (HouseTypeClass & country : four.Country) {
		country.SideIndex = 0;
	}
	world.Rules.Paranoid = false; // the constructor's is true
	human.MakeAlly(&first, false);
	Check("ally, not paranoid: the computers left alone", human.Allies == Bit(1) && !first.IsParanoid
		&& second.Allies == 0);
	human.Allies = 0;
	world.Rules.Paranoid = true;
	human.MakeAlly(&first, false);
	Check("ally, paranoid: the computers ally each other", human.Allies == Bit(1) && first.IsParanoid
		&& second.IsParanoid && first.Allies == Bit(2) && second.Allies == Bit(1));
	world.Rules.Paranoid = false;
	SessionClass::Instance.GameMode = 0;
}

// --- 0x501400 ---------------------------------------------------------------

void TestAllToHunt()
{
	world.Reset();
	Four four;
	Lists lists;
	HouseClass & a = four.House[0];
	HouseClass & b = four.House[1];
	static WarheadTypeClass c4;
	world.Rules.C4Warhead = &c4;
	UnitTypeClass & plain = PlainType();
	static UnitTypeClass small;
	small.Insignificant = true;
	small.Strength = 300;
	auto foot = [](HouseClass * owner, bool onMap, bool limbo, UnitTypeClass * type) {
		FakeFoot * const made = new FakeFoot(AbstractType::Unit);
		made->Owner = owner;
		made->IsOnMap = onMap;
		made->InLimbo = limbo;
		made->TypePtr = type;
		return made;
	};
	FakeFoot * const hunter = foot(&a, true, false, &plain);
	FakeFoot * const away = foot(&a, false, false, &plain);
	FakeFoot * const stored = foot(&a, true, true, &plain);
	FakeFoot * const stranger = foot(&b, true, false, &plain);
	FakeFoot * const thrall = foot(&a, true, false, &small);
	thrall->MindControlledByAUnit = true;
	long const answer = a.All_To_Hunt();
	Check("hunt: answers 0, the house flagged", answer == 0 && a.AllToHunt && !b.AllToHunt);
	Check("hunt: an own unit on the map hunts", hunter->QueuedMission == Mission::Hunt);
	Check("hunt: off the map, in limbo, or another's: left", away->QueuedMission == Mission::None
		&& stored->QueuedMission == Mission::None && stranger->QueuedMission == Mission::None);
	Check("hunt: a computer's insignificant thrall is killed instead", thrall->QueuedMission == Mission::None
		&& thrall->DamagesReceived == 1 && thrall->LastDamage == 300 && thrall->LastDamageWarhead == &c4
		&& thrall->LastDamageAttacker == nullptr && thrall->LastDamageIgnoredDefenses
		&& thrall->LastDamagePreventedEscape && thrall->LastDamageHouse == nullptr);
	// A human's thrall hunts.
	a.IsHumanPlayer = true;
	FakeFoot * const kept = foot(&a, true, false, &small);
	kept->MindControlledByAUnit = true;
	a.All_To_Hunt();
	Check("hunt: a human's thrall hunts", kept->QueuedMission == Mission::Hunt && kept->DamagesReceived == 0);
	world.Rules.C4Warhead = nullptr;
}

// --- 0x4FC6D0 ---------------------------------------------------------------

void TestDestroyAll()
{
	world.Reset();
	Four four;
	Lists lists;
	HouseClass & a = four.House[0];
	HouseClass & b = four.House[1];
	static WarheadTypeClass c4;
	world.Rules.C4Warhead = &c4;
	auto techno = [](HouseClass * owner, int health) {
		FakeTechno * const made = new FakeTechno(AbstractType::Unit);
		made->Owner = owner;
		made->Health = health;
		return made;
	};
	FakeTechno * const own = techno(&a, 120);
	FakeTechno * const other = techno(&b, 80);
	// Taken over by B from A by a house (no controller): still A's.
	FakeTechno * const taken = techno(&b, 60);
	taken->MindControlledByHouse = &b;
	taken->OriginallyOwnedByHouse = &a;
	// B's, taken over by A: spared.
	FakeTechno * const borrowed = techno(&a, 40);
	borrowed->MindControlledByHouse = &a;
	borrowed->OriginallyOwnedByHouse = &b;
	// A's, under B's mind control: the controller's manager decides.
	static CaptureManagerClass manager;
	FakeTechno * const controller = techno(&b, 10);
	controller->CaptureManager = &manager;
	FakeTechno * const kept = techno(&b, 30);
	FakeTechno * const freed = techno(&b, 20);
	static ControlNode nodes[2];
	nodes[0].Unit = kept;
	nodes[0].OriginalOwner = &a;
	nodes[1].Unit = freed;
	nodes[1].OriginalOwner = &a;
	manager.ControlNodes.AddItem(&nodes[0]);
	manager.ControlNodes.AddItem(&nodes[1]);
	kept->MindControlledBy = controller;
	freed->MindControlledBy = controller;
	// The manager (0x472330, converted) gives a unit away when a house of
	// the side named "Civilian" exists. No sides are listed here, so the
	// side asked for is -1: with every country of side 0 there is none.
	LentArray<SideClass *> sides(SideClass::Array, nullptr, 0);
	for (HouseTypeClass & country : four.Country) {
		country.SideIndex = 0;
	}
	a.DestroyAll();
	Check("destroy: A's own, its health as damage, once", own->DamagesReceived == 1 && own->LastDamage == 120
		&& own->LastDamageWarhead == &c4 && own->LastDamageAttacker == nullptr && own->LastDamageIgnoredDefenses
		&& own->LastDamagePreventedEscape);
	Check("destroy: another house's and a borrowed one are spared", other->DamagesReceived == 0
		&& borrowed->DamagesReceived == 0 && controller->DamagesReceived == 0);
	Check("destroy: one taken from A by a house goes", taken->DamagesReceived == 1 && taken->LastDamage == 60);
	Check("destroy: under mind control, no civilian house: both go", kept->DamagesReceived == 1
		&& kept->LastDamage == 30 && freed->DamagesReceived == 1 && freed->LastDamage == 20);
	Check("destroy: no civilian house, the nodes keep A", nodes[0].OriginalOwner == &a && nodes[1].OriginalOwner == &a);

	// D's country is of side -1: the manager hands both to D and both are
	// spared.
	four.Country[3].SideIndex = -1;
	kept->DamagesReceived = 0;
	freed->DamagesReceived = 0;
	a.DestroyAll();
	Check("destroy: under mind control, a civilian house: both spared", kept->DamagesReceived == 0
		&& freed->DamagesReceived == 0);
	Check("destroy: the nodes now name the civilian house", nodes[0].OriginalOwner == &four.House[3]
		&& nodes[1].OriginalOwner == &four.House[3]);
	manager.ControlNodes.Count = 0;
	world.Rules.C4Warhead = nullptr;
}

// --- 0x50D6D0 ---------------------------------------------------------------

struct Warp
{
	FootClass * Who;
	CoordStruct Where;
};

std::vector<Warp> * warpLog = nullptr;
bool vehicleWarps = false;

struct Warper : FakeFoot
{
	Warper(AbstractType kind, HouseClass * owner) : FakeFoot(kind) { Owner = owner; }
	// A recorder of slot 322, ChronoWarpTo (the converted bodies, 0x4DF7F0
	// and InfantryClass's 0x522FE0, are verified in w12a_warp_test): what
	// it was asked; a vehicle answers `vehicleWarps`, infantry true.
	bool ChronoWarpTo(CoordStruct where) override
	{
		warpLog->push_back(Warp{this, where});
		return Kind == AbstractType::Infantry || vehicleWarps;
	}
	int IsCellOccupied(CellClass * destination, FacingType, int, CellClass *, bool) const override
	{
		for (CellStruct const & cell : Blocked) {
			if (cell.X == destination->MapCoords.X && cell.Y == destination->MapCoords.Y) {
				return 1;
			}
		}
		return 0;
	}
	std::vector<CellStruct> Blocked;
};

void TestChronoWarp()
{
	world.Reset();
	Four four;
	Lists lists;
	HouseClass & a = four.House[0];
	HouseClass & b = four.House[1];
	std::vector<Warp> warps;
	warpLog = &warps;
	vehicleWarps = false;
	// Walked from the last to the first.
	Warper * const tank = new Warper(AbstractType::Unit, &a);
	Warper * const soldier = new Warper(AbstractType::Infantry, &a);
	Warper * const stranger = new Warper(AbstractType::Unit, &b);
	Warper * const plane = new Warper(AbstractType::Aircraft, &a);
	Warper * const carried = new Warper(AbstractType::Unit, &a);
	carried->Transporter = tank;
	CellStruct const target{6, 6};
	soldier->Blocked.push_back(target);

	a.ChronoWarpForcesTo(CellStruct{0, 0});
	Check("warp: the zero cell, nothing", warps.empty());

	// The spot of a cell's middle is drawn from the scenario's numbers
	// (0x481180 picks a random search order for the centre): the expected
	// spot is found again from the numbers as they were before the walk.
	auto spotOf = [&](CellStruct cell, Randomizer const & before) {
		Randomizer const after = world.Scenario.Random;
		world.Scenario.Random = before;
		CellClass * const place = MapClass::Instance.GetCellAt(cell);
		CoordStruct centre;
		place->GetCoords(&centre);
		CoordStruct spot;
		place->FindInfantrySubposition(&spot, centre, false, false, false);
		world.Scenario.Random = after;
		return spot;
	};
	Randomizer random = world.Scenario.Random;
	a.ChronoWarpForcesTo(target);
	auto at = [&](int spread) {
		return CellStruct{static_cast<short>(target.X + Unsorted::CellSpreadTable[spread].X),
			static_cast<short>(target.Y + Unsorted::CellSpreadTable[spread].Y)};
	};
	// The soldier may not enter the cell itself: the next one of the
	// spread, on a free spot of it. Its warp worked: the tank gets the
	// third.
	CoordStruct const spot = spotOf(at(1), random);
	CoordStruct tankCentre;
	MapClass::Instance.GetCellAt(at(2))->GetCoords(&tankCentre);
	Check("warp: two warps, the infantry's first", warps.size() == 2 && warps[0].Who == soldier && warps[1].Who == tank);
	Check("warp: the soldier to a free spot of the next spread cell", warps.size() == 2 && warps[0].Where.X == spot.X
		&& warps[0].Where.Y == spot.Y && warps[0].Where.Z == spot.Z);
	Check("warp: the tank to the middle of the cell after", warps.size() == 2 && warps[1].Where.X == tankCentre.X
		&& warps[1].Where.Y == tankCentre.Y && warps[1].Where.Z == tankCentre.Z);
	(void)stranger;
	(void)plane;
	(void)carried;

	// The soldier now gets the target cell itself; its warp steps the
	// spread on to the next cell, which the tank may not enter: it gets
	// the one after.
	warps.clear();
	soldier->Blocked.clear();
	tank->Blocked.push_back(at(1));
	random = world.Scenario.Random;
	a.ChronoWarpForcesTo(target);
	CoordStruct const targetSpot = spotOf(at(0), random);
	Check("warp: the soldier on the target cell", warps.size() == 2 && warps[0].Who == soldier
		&& warps[0].Where.X == targetSpot.X && warps[0].Where.Y == targetSpot.Y);
	Check("warp: a refused cell steps on as a worked warp does", warps.size() == 2 && warps[1].Who == tank
		&& warps[1].Where.X == tankCentre.X && warps[1].Where.Y == tankCentre.Y);

	// A failed warp does not step on: the next one is offered the same
	// cell. From the last: the new vehicle (the target cell refused: the
	// next, its warp fails), the soldier (that same cell, works), the tank
	// (the cell after).
	warps.clear();
	tank->Blocked.clear();
	Warper * const second = new Warper(AbstractType::Unit, &a);
	second->Blocked.push_back(at(0));
	random = world.Scenario.Random;
	a.ChronoWarpForcesTo(target);
	CoordStruct one;
	MapClass::Instance.GetCellAt(at(1))->GetCoords(&one);
	CoordStruct const oneSpot = spotOf(at(1), random);
	Check("warp: a failed warp keeps the cell for the next", warps.size() == 3 && warps[0].Who == second
		&& warps[0].Where.X == one.X && warps[0].Where.Y == one.Y && warps[1].Who == soldier
		&& warps[1].Where.X == oneSpot.X && warps[1].Where.Y == oneSpot.Y && warps[2].Who == tank
		&& warps[2].Where.X == tankCentre.X && warps[2].Where.Y == tankCentre.Y);
}

// --- 0x50DB00 ---------------------------------------------------------------

struct EdgeBuildings
{
	EdgeBuildings()
	{
		Yard.ConstructionYard = true;
		Factory.Factory = AbstractType::BuildingType;
	}
	FakeBuilding * Make(BuildingTypeClass * type, HouseClass * owner, int x, int y)
	{
		FakeBuilding * const building = new FakeBuilding;
		building->Type = type;
		building->Owner = owner;
		building->InLimbo = false;
		building->Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
		return building;
	}
	BuildingTypeClass Plain;
	BuildingTypeClass Yard;
	BuildingTypeClass Factory;
};

void TestEdge()
{
	world.Reset();
	Four four;
	Lists lists;
	HouseClass & a = four.House[0];
	static EdgeBuildings types;
	RectangleStruct const saved = MapClass::Instance.VisibleRect;
	// The four edge midpoints of an 8 x 8 visible area on the test map
	// (MapRect width 4): north (5, 0), east (12, 0), south (12, 8), west
	// (4, 8).
	MapClass::Instance.VisibleRect = RectangleStruct{0, 0, 8, 8};

	// Nothing to go by: the stored edge, clamped.
	a.Edge = 7;
	Check("edge: no building, the stored edge clamped", a.UpdateEdgeFromBase(nullptr) == 0 && a.Edge == 7);
	a.Edge = 2;
	Check("edge: no building, the stored edge", a.UpdateEdgeFromBase(nullptr) == 2);

	// A primary factory of buildings decides by itself: (11, 1) lies 6,
	// 1, 7 and 9 cells (truncated roots) from north, east, south, west.
	FakeBuilding * const factory = types.Make(&types.Factory, &a, 11, 1);
	factory->IsPrimaryFactory = true;
	Check("edge: a primary building factory, east", a.UpdateEdgeFromBase(factory) == 1 && a.Edge == 1);

	// Otherwise the house's buildings: the primary yard, else the last
	// yard, else the first building; one in limbo is passed over.
	FakeBuilding * const plain = types.Make(&types.Plain, &a, 11, 7);    // 9, 7, 1, 7: south
	FakeBuilding * const yard = types.Make(&types.Yard, &a, 5, 7);       // 7, 9, 7, 1: west
	FakeBuilding * const primary = types.Make(&types.Yard, &a, 8, 4);    // all 5: north wins
	FakeBuilding * const limbo = types.Make(&types.Yard, &a, 11, 1);
	limbo->InLimbo = true;
	primary->IsPrimaryFactory = true;
	BuildingClass * items[4] = {plain, yard, primary, limbo};
	LentArray<BuildingClass *> lent(a.Buildings, items, 4);
	a.OwnedBuildings = 4;
	a.Edge = 3;
	Check("edge: the primary yard, a tie goes north", a.UpdateEdgeFromBase(nullptr) == 0 && a.Edge == 0);
	items[1] = limbo;
	items[2] = yard;
	a.Buildings.Count = 3;
	Check("edge: the last yard, west", a.UpdateEdgeFromBase(nullptr) == 3 && a.Edge == 3);
	items[1] = limbo;
	a.Buildings.Count = 2;
	Check("edge: no yard, the first building, south", a.UpdateEdgeFromBase(nullptr) == 2 && a.Edge == 2);
	// A factory that is not primary does not decide: the buildings do.
	factory->IsPrimaryFactory = false;
	a.Edge = 0;
	Check("edge: a factory not primary, the buildings", a.UpdateEdgeFromBase(factory) == 2);
	a.OwnedBuildings = 0;
	MapClass::Instance.VisibleRect = saved;
}

// --- 0x50C210 ---------------------------------------------------------------

void TestRestartBase()
{
	world.Reset();
	Four four;
	Lists lists;
	HouseClass & a = four.House[0];
	static EdgeBuildings types;
	BuildingTypeClass * buildConst[1] = {&types.Yard};
	LentArray<BuildingTypeClass *> lentConst(world.Rules.BuildConst, buildConst, 1);
	FakeBuilding * const yard = types.Make(&types.Yard, &a, 6, 7);
	FakeBuilding * const plain = types.Make(&types.Plain, &a, 9, 9);
	FakeBuilding * const stored = types.Make(&types.Yard, &a, 3, 3);
	stored->InLimbo = true;
	BuildingClass * items[3] = {yard, plain, stored};
	LentArray<BuildingClass *> lent(a.Buildings, items, 3);
	// The plan is made by GenerateBaseNodes (0x5054B0, converted in wave
	// 12b and verified by w12m_basenodes_test): with a power plant the
	// house can build (its parent country, "", is no country: bit 31) and
	// no candidate types, a plan of that one node.
	static BuildingTypeClass power;
	power.OwnerFlags = 0xFFFFFFFFu;
	power.RequiredHouses = 0xFFFFFFFFu;
	power.ForbiddenHouses = 0xFFFFFFFFu;
	power.AIBasePlanningSide = -1;
	power.ArrayIndex = 12;
	BuildingTypeClass * buildPower[1] = {&power};
	LentArray<BuildingTypeClass *> lentPower(world.Rules.BuildPower, buildPower, 1);
	// No plan yet: one is made, as in a running game. (An order of one
	// entry: the executable copies three words of it, garbage past the
	// first; the plan is made only with the fix HouseBaseOrderFirstThree,
	// and put there first without it.)
	Unsorted::ScenarioInit = 1;
	if constexpr (!Fixes::Enabled) {
		a.Base.BaseNodes.AddItem(BaseNodeClass{12, CellStruct{0, 0}, false, 0});
	}
	a.RestartBaseAtConYard();
	Check("restart: the yard's cell is the spawn cell and the centre", a.BaseSpawnCell.X == 6 && a.BaseSpawnCell.Y == 7
		&& a.Base.Center.X == 6 && a.Base.Center.Y == 7);
	Check(Fixes::Enabled ? "restart: a plan is made, its first node at the yard (fix)"
			: "restart: the plan put there, its first node at the yard", a.Base.BaseNodes.Count == 1
		&& a.Base.BaseNodes.Items[0].BuildingTypeIndex == 12 && a.Base.BaseNodes.Items[0].MapCoords.X == 6
		&& a.Base.BaseNodes.Items[0].MapCoords.Y == 7 && Unsorted::ScenarioInit == 1);
	Unsorted::ScenarioInit = 0;
	// A plan: none is made; its first node moves to the yard.
	a.Base.BaseNodes.Clear();
	a.Base.BaseNodes.AddItem(BaseNodeClass{3, CellStruct{1, 2}, false, 0});
	a.Base.BaseNodes.AddItem(BaseNodeClass{4, CellStruct{2, 2}, false, 0});
	a.Base.Center = CellStruct{0, 0};
	a.RestartBaseAtConYard();
	Check("restart: with a plan, none made; its first node at the yard", a.Base.BaseNodes.Count == 2
		&& a.Base.BaseNodes.Items[0].BuildingTypeIndex == 3
		&& a.Base.BaseNodes.Items[0].MapCoords.X == 6 && a.Base.BaseNodes.Items[0].MapCoords.Y == 7
		&& a.Base.BaseNodes.Items[1].MapCoords.X == 2 && a.Base.Center.X == 6);
	// LIBRARY Delta6 [AI] AIBiasSpawnCell=yes (Phobos 0.5): a computer
	// house in a network game with two yards restarts at the one nearest
	// its start position (start 0, waypoint 0 at (1, 1)): the yard at
	// (2, 2); in a campaign, or with one yard (Phobos 0.5's fix), at
	// gamemd's.
	{
		FakeBuilding * const nearer = types.Make(&types.Yard, &a, 2, 2);
		BuildingClass * yards[2] = {yard, nearer};
		LentArray<BuildingClass *> lentYards(a.ConYards, yards, 2);
		ScenarioClass & scenario = *ScenarioClass::Instance;
		int indices[16];
		for (int k = 0; k < 16; ++k) {
			indices[k] = scenario.HouseIndices[k];
			scenario.HouseIndices[k] = -1;
		}
		scenario.HouseIndices[0] = a.ArrayIndex;
		CellStruct const waypoint = scenario.Waypoints[0];
		scenario.Waypoints[0] = CellStruct{1, 1};
		int const mode = SessionClass::Instance.GameMode;
		bool const human = a.IsHumanPlayer;
		a.IsHumanPlayer = false;
		CCINIClass ini;
		ini.WriteString("AI", "AIBiasSpawnCell", "yes");
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		Library::Read_General(&ini);
		auto restart = [&](int game) {
			SessionClass::Instance.GameMode = game;
			a.BaseSpawnCell = CellStruct{0, 0};
			a.Base.Center = CellStruct{0, 0};
			a.RestartBaseAtConYard();
			return a.BaseSpawnCell;
		};
		CellStruct at = restart(3);
		Check("delta6 AIBiasSpawnCell=yes: the yard nearest the start", at.X == 2 && at.Y == 2 && a.Base.Center.X == 2
			&& a.Base.Center.Y == 2 && a.Base.BaseNodes.Items[0].MapCoords.X == 2);
		at = restart(0);
		Check("delta6 AIBiasSpawnCell=yes, a campaign: gamemd's yard", at.X == 6 && at.Y == 7);
		a.ConYards.Count = 1;
		at = restart(3);
		Check("delta6 AIBiasSpawnCell=yes, one yard: gamemd's", at.X == 6 && at.Y == 7);
		a.ConYards.Count = 2;
		scenario.HouseIndices[0] = -1;
		at = restart(3);
		Check("delta6 AIBiasSpawnCell=yes, no start position: gamemd's", at.X == 6 && at.Y == 7);
		scenario.HouseIndices[0] = a.ArrayIndex;
		// The yard a computer's deployed yard centres the base on
		// (UnitClass::TryToDeploy; the deploy itself is not run here): with
		// the bias, the nearest; AISetBaseCenter=no and a yard owned
		// before, none (the centre kept); its first yard, itself.
		SessionClass::Instance.GameMode = 3;
		Check("delta6 deployed, AIBiasSpawnCell=yes: the nearest yard", Library::Delta6::Deployed_Base_Yard(yard) == nearer);
		CCINIClass keep;
		keep.WriteString("AI", "AISetBaseCenter", "no");
		keep.WriteString("AI", "AIBiasSpawnCell", "no");
		Library::Read_General(&keep);
		Check("delta6 deployed, AISetBaseCenter=no, a yard owned before: none",
			Library::Delta6::Deployed_Base_Yard(nearer) == nullptr);
		a.ConYards.Count = 1;
		Check("delta6 deployed, AISetBaseCenter=no, the first yard: itself", Library::Delta6::Deployed_Base_Yard(yard) == yard);
		a.ConYards.Count = 2;
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		Check("delta6 deployed, no keys: itself", Library::Delta6::Deployed_Base_Yard(nearer) == nearer);
		Library::Clear();
		Library::Select(Library::Id::Delta5);
		Library::Read_General(&ini);
		at = restart(3);
		Check("delta5 AIBiasSpawnCell=yes: not read, gamemd's", at.X == 6 && at.Y == 7);
		Library::Clear();
		SessionClass::Instance.GameMode = mode;
		a.IsHumanPlayer = human;
		scenario.Waypoints[0] = waypoint;
		for (int k = 0; k < 16; ++k) {
			scenario.HouseIndices[k] = indices[k];
		}
		delete nearer;
	}
	// No yard on the map: nothing.
	items[0] = plain;
	a.BaseSpawnCell = CellStruct{1, 1};
	a.RestartBaseAtConYard();
	Check("restart: no yard, nothing", a.BaseSpawnCell.X == 1 && a.BaseSpawnCell.Y == 1 && a.Base.BaseNodes.Count == 2);
	a.Base.BaseNodes.Clear();
}

// --- 0x4FB9B0 ---------------------------------------------------------------

void TestPointerExpired()
{
	world.Reset();
	Four four;
	Lists lists;
	HouseClass & a = four.House[0];
	static EdgeBuildings types;
	static BuildingTypeClass plantType;
	plantType.InfantryCostBonus = 0.5f;
	FakeBuilding * const gone = types.Make(&types.Plain, &a, 5, 5);
	FakeBuilding * const plant = types.Make(&plantType, &a, 6, 6);
	DynamicVectorClass<BuildingClass *> * const lists11[] = {
		&a.ConYards, &a.UnitRepairStations, &a.Grinders, &a.Absorbers, &a.Bunkers, &a.Occupiables, &a.CloningVats,
		&a.SecretLabs, &a.PsychicDetectionBuildings, &a.FactoryPlants, &a.Buildings,
	};
	for (DynamicVectorClass<BuildingClass *> * list : lists11) {
		list->AddItem(gone);
		list->AddItem(plant);
		list->AddItem(gone);
	}
	a.CostInfantryMult = 0.1f;
	a.ToCapture = gone;
	a.PlanningPaths[3] = reinterpret_cast<WaypointPathClass *>(gone);
	a.Primary_ForInfantry = reinterpret_cast<FactoryClass *>(gone);
	a.Primary_Unused2 = reinterpret_cast<FactoryClass *>(gone);
	a.Primary_ForDefenses = reinterpret_cast<FactoryClass *>(plant);

	// Not removed: the pointers go, the lists stay.
	a.PointerExpired(gone, false);
	Check("expired: ToCapture, the path and the primaries cleared", a.ToCapture == nullptr && a.PlanningPaths[3] == nullptr
		&& a.Primary_ForInfantry == nullptr && a.Primary_Unused2 == nullptr
		&& a.Primary_ForDefenses == reinterpret_cast<FactoryClass *>(plant));
	bool kept = true;
	for (DynamicVectorClass<BuildingClass *> * list : lists11) {
		kept = kept && list->Count == 3;
	}
	Check("expired: not removed, the lists kept", kept && a.CostInfantryMult == 0.1f);

	// Removed: the first entry in each of the eleven lists goes, and the
	// cost bonuses are worked out again.
	a.PointerExpired(gone, true);
	bool once = true;
	for (DynamicVectorClass<BuildingClass *> * list : lists11) {
		once = once && list->Count == 2 && list->Items[0] == plant && list->Items[1] == gone;
	}
	Check("expired: removed, the first entry of each list goes", once);
	// The plants left: the plant's 0.5 and the removed building's second
	// entry (its type's 1.0).
	Check("expired: the bonuses again", a.CostInfantryMult == 0.5f);

	// A tag: the first entry of RelatedTags goes.
	static TagClass tag;
	static TagClass other;
	a.RelatedTags.AddItem(&tag);
	a.RelatedTags.AddItem(&other);
	a.RelatedTags.AddItem(&tag);
	a.PointerExpired(&tag, false);
	Check("expired: a tag leaves RelatedTags once", a.RelatedTags.Count == 2 && a.RelatedTags.Items[0] == &other
		&& a.RelatedTags.Items[1] == &tag);
	a.RelatedTags.Clear();
	for (DynamicVectorClass<BuildingClass *> * list : lists11) {
		list->Clear();
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
	TestMakeEnemy();
	TestMakeAlly();
	TestAllyAIHouses();
	TestAllToHunt();
	TestDestroyAll();
	TestChronoWarp();
	TestEdge();
	TestRestartBase();
	TestPointerExpired();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
