// BuildingClass: one logic frame (wave 18, lower range): Update (slot 23),
// the AI's repairs and sales and one repair step (UpdateRepairs), and the
// building's factory (UpdateFactory).
//
// Expected values by hand from the disassembly, on the wave 10a world (a
// building at cell (5, 5)). The building's own answers that are not the
// subject are scripted and recorded: power, whether it can be repaired,
// the repair and sell orders, letting a product out (slot 64, the
// converted BuildingClass::KickOutUnit is verified by w18l_kickout), whether a
// target is in reach, warping in, the next mission, the gap, the crew,
// UnInit; Limbo, Mark, SetTarget and ReceiveDamage are the fakes.h
// recorders. TechnoClass::Update (0x6F9E50) runs for real; the mission
// handler it reaches (MissionClass::Update) is recorded and can kill the
// building, and the targeting timer is kept running so that no target
// scan starts. Converted callees run for real (UpdatePowerState, UpdateAnimations,
// GetShapeNumber, the factory, the house's money, the animations made);
// the repair step's cost and size are the type's converted
// GetRepairStepCost / GetRepairStep, and the AI's repair wait and the sell
// roll are replayed from a captured Randomizer twin. Not exercised: the
// working sounds (no sound types), a temporal weapon's frame, the damage
// fire animations and the running animations swapped by a repair (no
// animation types), the death once C4Timer is out reaching
// EjectSurvivors' survivors and AfterDestruction's rubble (each verified
// separately; here a type without crew or rubble), a bridge repair hut's
// bridges, and a naval building refused by its factory.
// VERIFIES 0x43FB20
// VERIFIES 0x450630
// VERIFIES 0x4500F0
#include "alpha2_rail.h"
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "airstrike/airstrikeclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "convert/colorscheme.h"
#include "buildingtype/buildingtypeclass.h"
#include "factory/factoryclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "housetype/housetypeclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

unsigned char const BuildingFlags = static_cast<unsigned char>(AbstractFlag::Techno)
	| static_cast<unsigned char>(AbstractFlag::Object);

struct Site : FakeBuilding
{
	bool IsPowerOnline() const override { return Powered; }
	bool CanBeRepaired() const override { return Repairable; }
	void SetRepairState(int state) override { RepairStates.push_back(state); }
	void Sell(int control) override { Sells.push_back(control); }
	int KickOutUnit(TechnoClass * techno, CellStruct cell) override
	{
		++Kicks;
		LastKicked = techno;
		LastKickCell = cell;
		return KickResult;
	}
	bool IsCloseEnoughToAttack(AbstractClass * target) const override
	{
		++ReachAsked;
		LastReachTarget = target;
		return InReach;
	}
	bool IsWarpingIn() const override { return WarpingIn; }
	bool NextMission() override
	{
		++Nexts;
		return NextAnswer;
	}
	void CreateGap() override
	{
		++GapsMade;
		GeneratingGap = true; // +0x269, as the real one leaves it
	}
	int GetCrewCount() const override { return 0; }
	void UnInit() override { ++BuildingUnInits; }
	// The mission handlers reached by TechnoClass::Update's
	// MissionClass::Update: counted, no delay.
	int Mission_Guard() override { return MissionFrame(); }
	int Mission_Attack() override { return MissionFrame(); }
	int Mission_Selling() override { return MissionFrame(); }
	int Mission_Construction() override { return MissionFrame(); }
	int MissionFrame()
	{
		++MissionFrames;
		if (KillInMission) {
			IsAlive = false;
		}
		return 0;
	}
	void Forget()
	{
		RepairStates.clear();
		Sells.clear();
		Kicks = 0;
		LastKicked = nullptr;
		ReachAsked = 0;
		LastReachTarget = nullptr;
		Nexts = 0;
		GapsMade = 0;
		BuildingUnInits = 0;
		MissionFrames = 0;
		Limbos = 0;
		Marks = 0;
		TargetsSet = 0;
		LastTargetSet = reinterpret_cast<AbstractClass *>(1);
		DamagesReceived = 0;
	}
	bool Powered = false;
	bool Repairable = true;
	std::vector<int> RepairStates;
	std::vector<int> Sells;
	int KickResult = 0;
	int Kicks = 0;
	TechnoClass * LastKicked = nullptr;
	CellStruct LastKickCell{-1, -1};
	bool InReach = false;
	mutable int ReachAsked = 0;
	mutable AbstractClass * LastReachTarget = nullptr;
	bool WarpingIn = false;
	bool NextAnswer = false;
	int Nexts = 0;
	int GapsMade = 0;
	int BuildingUnInits = 0;
	int MissionFrames = 0;
	bool KillInMission = false;
};

// A flying or landed target.
struct Flyer : FakeObject
{
	Flyer() : FakeObject(AbstractType::Aircraft) {}
	bool IsInAir() const override { return Flying; }
	bool IsOnFloor() const override { return Landed; }
	bool Flying = false;
	bool Landed = false;
};

// A vehicle type whose CreateObject hands out what the test says.
struct Maker : UnitTypeClass
{
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		++Made;
		LastOwner = owner;
		return Product;
	}
	ObjectClass * Product = nullptr;
	int Made = 0;
	HouseClass * LastOwner = nullptr;
};

struct Things
{
	HouseTypeClass Country;
	HouseClass House;
	BuildingTypeClass Type;
	UnitTypeClass CarType;
	WarheadTypeClass C4;
	AnimTypeClass Sparkle;
	Site * Building = nullptr;
};

Things * things = nullptr;

// The building at cell (5, 5): guarding, idle (state 1), full health,
// unpowered, nothing pending; its house a computer one with 2000 credits.
Site & Fresh()
{
	world->Reset();
	Things & t = *things;
	Site & b = *t.Building;
	b.Forget();
	b.Type = &t.Type;
	b.Owner = &t.House;
	b.AbstractFlags = BuildingFlags;
	Place(b, Centre(5, 5));
	b.EstimatedHealth = 100;
	b.unknown_544 = 100;
	b.CurrentMission = Mission::Guard;
	b.Powered = false;
	b.WasOnline = false;
	b.Repairable = true;
	b.RequiresDamageFires = false;
	b.BState = 1;
	b.QueueBState = -1;
	b.C4Applied = false;
	b.C4Timer = CDTimerClass{};
	b.C4AppliedBy = nullptr;
	b.Target = nullptr;
	b.Airstrike = nullptr;
	b.TemporalTargetingMe = nullptr;
	b.BeingWarpedOut = false;
	b.WarpingIn = false;
	b.CashProductionTimer = CDTimerClass{};
	b.Ammo = 1;
	b.Factory = nullptr;
	b.FactoryRetryTimer = CDTimerClass{};
	b.IsBeingRepaired = false;
	b.NeedsRepairs = false;
	b.IsDamaged = false;
	b.HasBeenCaptured = false;
	b.ShouldRebuild = false;
	b.AI_Sellable = false;
	b.HasBeenAttacked = false;
	b.AttachedTag = nullptr;
	b.NeedsRedraw = false;
	b.TurretIsRotating = 0;
	b.TurretAnimFrame = 0;
	b.KickResult = 0;
	b.InReach = false;
	b.NextAnswer = false;
	b.KillInMission = false;
	b.UpdateTimer = CDTimerClass{};
	b.TargetingTimer.StartTime = 0;
	b.TargetingTimer.TimeLeft = 1000000;
	t.House.Balance = 2000;
	t.House.Repairing = false;
	t.House.RepairTimer = CDTimerClass{};
	t.House.IQLevel = 0;
	t.House.IQLevel2 = 0;
	t.House.TechLevel = 1;
	t.House.IsHumanPlayer = false;
	t.House.IsInPlayerControl = false;
	t.House.RecheckPower = false;
	t.House.RecheckRadar = false;
	t.House.Production = false;
	t.House.IsBuiltSomething = false;
	t.House.ProducingUnitTypeIndex = -1;
	SessionClass::Instance.GameMode = 0;
	Unsorted::CurrentFrame = 100;
	return b;
}

int TwinRanged(int low, int high)
{
	Randomizer twin = ScenarioClass::Instance->Random;
	return twin.RandomRanged(low, high);
}

void TestRepairOrders()
{
	RulesClass & rules = *RulesClass::Instance;
	rules.IQRepairSell = 3;
	rules.CreditReserve = 1000;
	Site & b = Fresh();
	things->House.IQLevel2 = 3;
	things->House.RepairDelay = 0.02; // 225 x: 4.5 -> 4; 1800 x: 36

	// Captured, the computer house can pay: repairs, then waits 4 to 36.
	b.HasBeenCaptured = true;
	int const wait = TwinRanged(4, 36);
	b.BuildingClass::UpdateRepairs();
	Check("captured: repair on", b.RepairStates == std::vector<int>{1} && things->House.Repairing);
	Check("captured: the house waits 4 to 36 frames", things->House.RepairTimer.StartTime == 100
		&& things->House.RepairTimer.TimeLeft == wait);

	// The house repairing already: nothing.
	b.RepairStates.clear();
	b.BuildingClass::UpdateRepairs();
	Check("house repairing: nothing", b.RepairStates.empty());

	// Neither captured nor to be rebuilt, a computer house: nothing; to
	// be rebuilt: repairs.
	things->House.Repairing = false;
	things->House.RepairTimer = CDTimerClass{};
	b.HasBeenCaptured = false;
	b.BuildingClass::UpdateRepairs();
	Check("plain: nothing", b.RepairStates.empty() && !things->House.Repairing);
	b.ShouldRebuild = true;
	b.BuildingClass::UpdateRepairs();
	Check("ShouldRebuild: repair on", b.RepairStates == std::vector<int>{1});
	b.ShouldRebuild = false;

	// A human house repairs anything, and does not wait.
	b.RepairStates.clear();
	things->House.Repairing = false;
	things->House.RepairTimer = CDTimerClass{};
	things->House.IsHumanPlayer = true;
	b.BuildingClass::UpdateRepairs();
	Check("human: repair on, no wait", b.RepairStates == std::vector<int>{1} && things->House.RepairTimer.StartTime == -1);
	things->House.IsHumanPlayer = false;

	// Already being repaired: no order either.
	b.RepairStates.clear();
	things->House.Repairing = false;
	b.HasBeenCaptured = true;
	b.IsBeingRepaired = true;
	Unsorted::CurrentFrame = 101; // no step on this frame
	b.BuildingClass::UpdateRepairs();
	Check("being repaired: no order", b.RepairStates.empty() && !things->House.Repairing);
	b.IsBeingRepaired = false;
	Unsorted::CurrentFrame = 100;

	// Not asked: below IQRepairSell, being sold or built, not repairable.
	things->House.IQLevel2 = 2;
	b.BuildingClass::UpdateRepairs();
	Check("IQ too low: nothing", b.RepairStates.empty());
	things->House.IQLevel2 = 3;
	b.CurrentMission = Mission::Selling;
	b.BuildingClass::UpdateRepairs();
	b.CurrentMission = Mission::Construction;
	b.BuildingClass::UpdateRepairs();
	b.CurrentMission = Mission::Guard;
	b.Repairable = false;
	b.BuildingClass::UpdateRepairs();
	Check("selling, building, unrepairable: nothing", b.RepairStates.empty());
	b.Repairable = true;
	b.HasBeenCaptured = false;
}

void TestSellOrders()
{
	RulesClass & rules = *RulesClass::Instance;
	rules.IQRepairSell = 3;
	rules.IQSellBack = 2;
	rules.CreditReserve = 1000;
	rules.ConditionRed = 0.25;
	Site & b = Fresh();
	things->House.IQLevel2 = 3;
	things->House.IQLevel = 2;
	things->House.TechLevel = 51; // the roll of 0 to 50 is always below
	things->House.Balance = 999;
	b.AI_Sellable = true;
	b.HasBeenAttacked = true;
	b.Health = 24;
	int const before = TwinRanged(0, 50);
	(void)before;
	b.BuildingClass::UpdateRepairs();
	Check("short of money, attacked, red: sold", b.Sells == std::vector<int>{1} && b.RepairStates.empty());

	// Each condition on its own.
	auto none = [&](char const * what) {
		b.Sells.clear();
		b.BuildingClass::UpdateRepairs();
		Check(what, b.Sells.empty());
	};
	b.Health = 25;
	none("at ConditionRed: kept");
	b.Health = 24;
	b.HasBeenAttacked = false;
	none("never attacked: kept");
	b.HasBeenAttacked = true;
	things->House.IQLevel = 1;
	none("below IQSellBack: kept");
	things->House.IQLevel = 2;
	things->House.TechLevel = 0;
	none("the roll not below TechLevel: kept");
	things->House.TechLevel = 51;
	b.Type->Factory = AbstractType::BuildingType;
	none("a construction yard: kept");
	b.Type->Factory = AbstractType::None;
	b.AttachedTag = reinterpret_cast<TagClass *>(0x10); // only compared
	none("tagged: kept");
	b.AttachedTag = nullptr;
	b.AI_Sellable = false;
	none("campaign, not AI_Sellable: kept");
	SessionClass::Instance.GameMode = 1;
	b.Sells.clear();
	b.BuildingClass::UpdateRepairs();
	Check("multiplayer: sold", b.Sells == std::vector<int>{1});
	SessionClass::Instance.GameMode = 0;

	// The roll: TechLevel 30 against the twin's draw.
	b.AI_Sellable = true;
	things->House.TechLevel = 30;
	int const roll = TwinRanged(0, 50);
	b.Sells.clear();
	b.BuildingClass::UpdateRepairs();
	Check("the roll decides", b.Sells.empty() == !(roll < 30));
	b.Health = 100;
}

void TestRepairStep()
{
	RulesClass & rules = *RulesClass::Instance;
	rules.RepairRate = 0.016; // 14.4 frames: 14
	rules.RepairStep = 8;
	rules.ConditionYellow = 0.5;
	Site & b = Fresh();
	b.Type->Strength = 100;
	b.Type->Cost = 800;
	int const cost = b.Type->GetRepairStepCost();
	int const step = b.Type->GetRepairStep();
	CheckIs("step: 8 health", step, 8);

	// Not a multiple of 14: nothing.
	b.IsBeingRepaired = true;
	b.Health = 40;
	b.EstimatedHealth = 40;
	b.IsDamaged = true;
	Unsorted::CurrentFrame = 29;
	b.BuildingClass::UpdateRepairs();
	Check("frame 29: nothing", b.Health == 40 && !b.NeedsRepairs && things->House.Balance == 2000);

	// Frame 28: one step, paid.
	Unsorted::CurrentFrame = 28;
	b.BuildingClass::UpdateRepairs();
	Check("frame 28: one step", b.Health == 48 && b.EstimatedHealth == 48 && b.NeedsRepairs
		&& things->House.Balance == 2000 - cost && b.IsBeingRepaired);
	Check("frame 28: still damaged, same picture", b.IsDamaged && !b.NeedsRedraw);
	// The next step crosses ConditionYellow: plain again, a new picture.
	b.BuildingClass::UpdateRepairs();
	Check("crossing yellow: not damaged, redrawn", b.Health == 56 && !b.IsDamaged && b.NeedsRedraw && !b.NeedsRepairs);

	// Up to Strength: repairing stops.
	b.NeedsRedraw = false;
	b.Health = 95;
	b.EstimatedHealth = 90;
	b.BuildingClass::UpdateRepairs();
	Check("full: clamped, repair over", b.Health == 100 && b.EstimatedHealth == 100 && !b.IsBeingRepaired);

	// No money: repairing stops, nothing paid, the flag still flips.
	b.IsBeingRepaired = true;
	b.Health = 60;
	things->House.Balance = cost - 1;
	bool const flag = b.NeedsRepairs;
	b.BuildingClass::UpdateRepairs();
	Check("no money: stopped", !b.IsBeingRepaired && b.Health == 60 && things->House.Balance == cost - 1
		&& b.NeedsRepairs != flag);
	if constexpr (Fixes::Enabled) {
		// Fixed (RepairRateNoFrames): a RepairRate of no frames takes no
		// step.
		rules.RepairRate = 0.001; // 0.9 frames: 0
		things->House.Balance = 2000;
		b.IsBeingRepaired = true;
		b.Health = 60;
		bool const before = b.NeedsRepairs;
		b.BuildingClass::UpdateRepairs();
		Check("RepairRate of no frames (fixed): no step", b.IsBeingRepaired && b.Health == 60
			&& b.NeedsRepairs == before && things->House.Balance == 2000);
		b.IsBeingRepaired = false;
		rules.RepairRate = 0.016;
	}
	b.Health = 100;
	b.Type->Cost = 0;
}

void TestFactoryOut()
{
	RulesClass & rules = *RulesClass::Instance;
	rules.PlacementDelay = 0.05; // 45 frames
	Site & b = Fresh();
	b.Type->Factory = AbstractType::UnitType;
	things->CarType.ArrayIndex = 0;
	things->CarType.DontScore = true;
	Vehicle * const car = new Vehicle;
	car->Type = &things->CarType;
	car->Owner = &things->House;
	int const factories = FactoryClass::Array.Count;
	b.Factory = new FactoryClass;
	b.Factory->Owner = &things->House;
	b.Factory->Object = car;
	b.Factory->Production.Value = FactoryClass::StepCount;

	// Blocked: try again in 45 frames.
	b.KickResult = 1;
	b.BuildingClass::UpdateFactory();
	Check("blocked: the product offered at the zero cell", b.Kicks == 1 && b.LastKicked == car
		&& b.LastKickCell.X == 0 && b.LastKickCell.Y == 0);
	Check("blocked: retry in 45", b.FactoryRetryTimer.StartTime == 100 && b.FactoryRetryTimer.TimeLeft == 45
		&& b.Factory != nullptr && b.Factory->Object == car);
	// While the retry timer runs: not offered.
	Unsorted::CurrentFrame = 144;
	b.BuildingClass::UpdateFactory();
	CheckIs("retry timer running: not offered", b.Kicks, 1);
	// Out: registered, the factory completes and goes.
	Unsorted::CurrentFrame = 145;
	b.KickResult = 2;
	b.BuildingClass::UpdateFactory();
	Check("out: the house registers it", b.Kicks == 2 && things->House.IsBuiltSomething
		&& things->House.LastBuiltAircraftType == 0);
	Check("out: the factory gone, the product kept", b.Factory == nullptr && FactoryClass::Array.Count == factories);

	// Refused: the factory abandons the product (deleted) and goes.
	b.Factory = new FactoryClass;
	b.Factory->Owner = &things->House;
	b.Factory->Object = car;
	b.Factory->Production.Value = FactoryClass::StepCount;
	b.KickResult = 0;
	b.FactoryRetryTimer = CDTimerClass{};
	b.BuildingClass::UpdateFactory();
	Check("refused: the factory gone", b.Kicks == 3 && b.Factory == nullptr && FactoryClass::Array.Count == factories);

	// Not done: not offered.
	b.Factory = new FactoryClass;
	b.Factory->Owner = &things->House;
	b.BuildingClass::UpdateFactory();
	Check("not done: not offered, kept", b.Kicks == 3 && b.Factory != nullptr);
	delete b.Factory;
	b.Factory = nullptr;
	b.Type->Factory = AbstractType::None;
}

void TestFactoryStart()
{
	Site & b = Fresh();
	b.Type->Factory = AbstractType::UnitType;
	things->House.Production = true;
	int const factories = FactoryClass::Array.Count;

	// A factory producing, not suspended: kept; suspended: abandoned.
	b.Factory = new FactoryClass;
	b.Factory->Owner = &things->House;
	b.Factory->Production.Rate = 5;
	b.Factory->IsSuspended = false;
	b.BuildingClass::UpdateFactory();
	Check("producing: kept", b.Factory != nullptr);
	b.Factory->IsSuspended = true;
	b.FactoryRetryTimer.StartTime = 100;
	b.FactoryRetryTimer.TimeLeft = 5;
	b.BuildingClass::UpdateFactory();
	Check("retry timer running: kept", b.Factory != nullptr);
	b.FactoryRetryTimer = CDTimerClass{};
	b.BuildingClass::UpdateFactory();
	Check("suspended: gone", b.Factory == nullptr && FactoryClass::Array.Count == factories);

	// No factory: the house's producing vehicle type.
	static Maker maker;
	maker.ArrayIndex = 0;
	maker.Naval = false;
	UnitTypeClass * makers[1] = {&maker};
	LentArray<UnitTypeClass *> lent(UnitTypeClass::Array, makers, 1);
	things->House.Balance = 10;
	things->House.ProducingUnitTypeIndex = 0;
	b.BuildingClass::UpdateFactory();
	Check("10 credits: nothing", b.Factory == nullptr && maker.Made == 0);
	things->House.Balance = 11;
	things->House.ProducingUnitTypeIndex = -1;
	b.BuildingClass::UpdateFactory();
	Check("nothing producing: nothing", b.Factory == nullptr && maker.Made == 0);
	things->House.ProducingUnitTypeIndex = 0;
	maker.Naval = true;
	b.BuildingClass::UpdateFactory();
	Check("a naval type for a land factory: nothing", b.Factory == nullptr && maker.Made == 0);
	maker.Naval = false;
	b.CurrentMission = Mission::Selling;
	b.BuildingClass::UpdateFactory();
	things->House.Production = false;
	b.CurrentMission = Mission::Guard;
	b.BuildingClass::UpdateFactory();
	Check("selling, or no production: nothing", b.Factory == nullptr && maker.Made == 0);
	things->House.Production = true;

	// The type makes nothing: the factory goes again.
	maker.Product = nullptr;
	b.BuildingClass::UpdateFactory();
	Check("refused: made and gone", maker.Made == 1 && maker.LastOwner == &things->House && b.Factory == nullptr
		&& FactoryClass::Array.Count == factories);

	// The type makes a vehicle: the factory stays, running.
	Vehicle * const car = new Vehicle;
	car->Type = &maker;
	car->Owner = &things->House;
	maker.Product = car;
	b.BuildingClass::UpdateFactory();
	Check("made: the factory runs", maker.Made == 2 && b.Factory != nullptr && b.Factory->Object == car
		&& !b.Factory->IsSuspended && b.Factory->Production.Rate >= 1);
	// It keeps running next frame.
	FactoryClass * const running = b.Factory;
	b.BuildingClass::UpdateFactory();
	Check("made: kept next frame", b.Factory == running);
	running->Object = nullptr;
	delete running;
	b.Factory = nullptr;

	// Library Delta 4 (Phobos 0.4): a shipyard makes the house's naval
	// choice, a war factory its other one; Delta 3's shipyard the one
	// choice, refused when that is not naval.
	static Maker ship;
	ship.ArrayIndex = 1;
	ship.Naval = true;
	UnitTypeClass * both[2] = {&maker, &ship};
	{
		LentArray<UnitTypeClass *> lentBoth(UnitTypeClass::Array, both, 2);
		things->House.ProducingUnitTypeIndex = 0;
		maker.Product = nullptr;
		int const madeBefore = maker.Made;
		b.Type->Naval = true;
		Library::Clear();
		Library::Select(Library::Id::Delta3);
		Library::Delta4::Set_Naval_Pick(&things->House, 1);
		b.BuildingClass::UpdateFactory();
		Check("delta3 shipyard: the land choice refused", ship.Made == 0 && maker.Made == madeBefore && b.Factory == nullptr);
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		Library::Delta4::Set_Naval_Pick(&things->House, 1); // Clear forgets it
		b.BuildingClass::UpdateFactory();
		Check("delta4 shipyard: the naval choice", ship.Made == 1 && ship.LastOwner == &things->House
			&& maker.Made == madeBefore && b.Factory == nullptr);
		b.Type->Naval = false;
		b.BuildingClass::UpdateFactory();
		Check("delta4 war factory: the other choice", ship.Made == 1 && maker.Made == madeBefore + 1);
		Library::Delta4::Set_Naval_Pick(&things->House, -1);
		b.Type->Naval = true;
		b.BuildingClass::UpdateFactory();
		Check("delta4 shipyard, no naval choice: the other refused", ship.Made == 1 && maker.Made == madeBefore + 1);
		b.Type->Naval = false;
		Library::Clear();
	}
	car->Type = &things->CarType;
	delete car;
	b.Type->Factory = AbstractType::None;
	things->House.Production = false;
}

void TestUpdatePower()
{
	Site & b = Fresh();
	b.Type->GapGenerator = true; // UpdatePowerState makes the gap when powered
	b.GeneratingGap = false;
	// Quirk kept: UpdatePowerState asks IsPowerOnline itself, so a building
	// being sold while powered still has (or makes) its gap.
	b.Powered = true;
	b.BuildingClass::Update();
	Check("powered: the power state updated", b.WasOnline && b.GapsMade == 1);
	CheckIs("the techno frame once (its mission handler)", b.MissionFrames, 1);
	b.BuildingClass::Update();
	Check("no change: not again", b.GapsMade == 1);
	// Being sold counts as offline.
	b.CurrentMission = Mission::Selling;
	b.BuildingClass::Update();
	Check("selling: offline", !b.WasOnline && b.GapsMade == 1);
	b.CurrentMission = Mission::Guard;
	b.Type->GapGenerator = false;
}

void TestUpdateFires()
{
	RulesClass & rules = *RulesClass::Instance;
	rules.ConditionYellow = 0.5;
	rules.ConditionRed = 0.25;
	Site & b = Fresh();
	b.Health = 50;
	b.unknown_544 = 50;
	b.BuildingClass::Update();
	Check("at yellow: burning", b.RequiresDamageFires);
	// The fires go with the health back.
	static FakeAnim fires[2];
	b.DamageFireAnims[0] = &fires[0];
	b.DamageFireAnims[5] = &fires[1];
	b.Health = 51;
	b.BuildingClass::Update();
	Check("above yellow: the fires go", !b.RequiresDamageFires && fires[0].UnInits == 1 && fires[1].UnInits == 1
		&& b.DamageFireAnims[0] == nullptr && b.DamageFireAnims[5] == nullptr);
	// A garrisonable type burns at red.
	b.Type->CanBeOccupied = true;
	b.Health = 26;
	b.BuildingClass::Update();
	Check("garrisonable above red: not burning", !b.RequiresDamageFires);
	b.Health = 25;
	b.BuildingClass::Update();
	Check("garrisonable at red: burning", b.RequiresDamageFires);
	b.Type->CanBeOccupied = false;
	b.Health = 100;
}

void TestUpdateTurret()
{
	Site & b = Fresh();
	b.TurretIsRotating = 5;
	b.BuildingClass::Update();
	CheckIs("no turret: 0", b.TurretIsRotating, 0);
	b.Type->Turret = true;
	b.PrimaryFacing.SetROT(8);
	b.PrimaryFacing.SetDesired(Dir(0x4000));
	bool const turning = b.PrimaryFacing.IsRotating();
	b.BuildingClass::Update();
	Check("a turret turning: 1", turning && b.TurretIsRotating == 1);
	b.PrimaryFacing.SetCurrent(Dir(0x4000));
	b.BuildingClass::Update();
	CheckIs("a turret at rest: 0", b.TurretIsRotating, 0);
	b.Type->Turret = false;
}

void TestUpdateWarping()
{
	RulesClass::Instance->ChronoSparkle1 = &things->Sparkle;
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	Site & b = Fresh();
	static Vehicle target;
	b.Target = &target;
	b.BeingWarpedOut = true;
	Unsorted::CurrentFrame = 48;
	// An animation takes its place (and Location) only in a running game
	// (ObjectClass::Unlimbo).
	Game::IsActive = true;
	b.BuildingClass::Update();
	Check("warped out: one sparkle at the building", AnimClass::Array.Count == anims + 1
		&& AnimClass::Array.Items[anims]->Location.X == b.Location.X
		&& AnimClass::Array.Items[anims]->Location.Y == b.Location.Y && AnimClass::Array.Items[anims]->ZAdjust == 0);
	Check("warped out: the target dropped, no techno frame", b.TargetsSet == 1 && b.LastTargetSet == nullptr
		&& b.MissionFrames == 0);
	DropAnims(anims, destroyed);
	Unsorted::CurrentFrame = 49;
	b.BeingWarpedOut = false;
	b.WarpingIn = true;
	b.BuildingClass::Update();
	Check("warping in, frame 49: no sparkle", AnimClass::Array.Count == anims && b.MissionFrames == 0);

	// With occupants: one sparkle per muzzle position, frame + i a
	// multiple of 24.
	b.Type->MaxNumberOccupants = 2;
	b.Type->MuzzleFlash[0] = Point2D{10, -20};
	b.Type->MuzzleFlash[1] = Point2D{-6, 4};
	Unsorted::CurrentFrame = 47; // 47 + 1
	b.BuildingClass::Update();
	Point2D pixel;
	TacticalClass::Instance->ApplyMatrix_Pixel(&pixel, &b.Type->MuzzleFlash[1]);
	CoordStruct render;
	b.GetRenderCoords(&render);
	Check("occupants: the second muzzle's sparkle", AnimClass::Array.Count == anims + 1
		&& AnimClass::Array.Items[anims]->Location.X == pixel.X + render.X
		&& AnimClass::Array.Items[anims]->Location.Y == pixel.Y + render.Y
		&& AnimClass::Array.Items[anims]->Location.Z == render.Z && AnimClass::Array.Items[anims]->ZAdjust == -200);
	DropAnims(anims, destroyed);
	Game::IsActive = false;
	b.Type->MaxNumberOccupants = 0;
	b.WarpingIn = false;
	b.Target = nullptr;
	RulesClass::Instance->ChronoSparkle1 = nullptr;
}

// Library Delta 4 (Phobos 0.4): ChronoSparkleDisplayDelay= and
// ChronoSparkleBuildingDisplayPositions=.
void TestDelta4Sparkles()
{
	RulesClass::Instance->ChronoSparkle1 = &things->Sparkle;
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	Site & b = Fresh();
	b.WarpingIn = true;
	Game::IsActive = true;
	CCINIClass ini;
	auto read = [&]() {
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		Library::Read_General(&ini);
	};
	auto at = [&](int index, CoordStruct const & where, int z) {
		return AnimClass::Array.Count > anims + index && AnimClass::Array.Items[anims + index]->Location == where
			&& AnimClass::Array.Items[anims + index]->ZAdjust == z;
	};
	CoordStruct centre;
	b.GetCoords(&centre);
	read();
	Unsorted::CurrentFrame = 48;
	b.BuildingClass::Update();
	Check("delta4: no occupants, one sparkle at the centre", AnimClass::Array.Count == anims + 1 && at(0, centre, 0));
	DropAnims(anims, destroyed);

	ini.WriteString("General", "ChronoSparkleDisplayDelay", "10");
	read();
	b.BuildingClass::Update();
	Check("delay 10: frame 48, none", AnimClass::Array.Count == anims);
	Unsorted::CurrentFrame = 50;
	b.BuildingClass::Update();
	Check("delay 10: frame 50, one", AnimClass::Array.Count == anims + 1 && at(0, centre, 0));
	DropAnims(anims, destroyed);

	// Slots: frame + i a multiple of the delay; no centre.
	b.Type->MaxNumberOccupants = 2;
	b.Type->MuzzleFlash[0] = Point2D{10, -20};
	b.Type->MuzzleFlash[1] = Point2D{-6, 4};
	Point2D pixel;
	TacticalClass::Instance->ApplyMatrix_Pixel(&pixel, &b.Type->MuzzleFlash[1]);
	CoordStruct render;
	b.GetRenderCoords(&render);
	CoordStruct const second{pixel.X + render.X, pixel.Y + render.Y, render.Z};
	Unsorted::CurrentFrame = 49;
	b.BuildingClass::Update();
	Check("occupantslots: the second slot's at 49 + 1", AnimClass::Array.Count == anims + 1 && at(0, second, -200));
	DropAnims(anims, destroyed);
	ini.WriteString("General", "ChronoSparkleBuildingDisplayPositions", "occupants");
	read();
	Unsorted::CurrentFrame = 50;
	b.BuildingClass::Update();
	Check("occupants, none inside: the centre's", AnimClass::Array.Count == anims + 1 && at(0, centre, 0));
	DropAnims(anims, destroyed);
	ini.WriteString("General", "ChronoSparkleBuildingDisplayPositions", "building, occupantslots");
	read();
	Unsorted::CurrentFrame = 50;
	b.BuildingClass::Update();
	TacticalClass::Instance->ApplyMatrix_Pixel(&pixel, &b.Type->MuzzleFlash[0]);
	CoordStruct const first{pixel.X + render.X, pixel.Y + render.Y, render.Z};
	Check("building, occupantslots: the first slot's and the centre's", AnimClass::Array.Count == anims + 2
		&& at(0, first, -200) && at(1, centre, 0));
	DropAnims(anims, destroyed);
	ini.WriteString("General", "ChronoSparkleBuildingDisplayPositions", "nonsense");
	read();
	b.BuildingClass::Update();
	Check("an unknown word: occupantslots", AnimClass::Array.Count == anims + 1 && at(0, first, -200));
	DropAnims(anims, destroyed);

	Library::Clear();
	Check("out of the series: 24", Library::Delta4::Sparkle_Delay() == 24);
	Game::IsActive = false;
	b.Type->MaxNumberOccupants = 0;
	b.WarpingIn = false;
	RulesClass::Instance->ChronoSparkle1 = nullptr;
}

void TestUpdateCash()
{
	Site & b = Fresh();
	b.Type->ProduceCashDelay = 30;
	b.Type->ProduceCashAmount = 50;
	b.Powered = true;
	b.WasOnline = true;
	b.CashProductionTimer.StartTime = 91;
	b.CashProductionTimer.TimeLeft = 10; // one frame left at 100
	b.BuildingClass::Update();
	Check("one frame left: paid, restarted", things->House.Balance == 2050 && b.CashProductionTimer.StartTime == 100
		&& b.CashProductionTimer.TimeLeft == 30);
	b.BuildingClass::Update();
	CheckIs("thirty left: nothing", things->House.Balance, 2050);
	// A charge, a passive country, no power.
	b.Type->ProduceCashAmount = -20;
	b.CashProductionTimer.StartTime = 91;
	b.CashProductionTimer.TimeLeft = 10;
	b.BuildingClass::Update();
	CheckIs("a negative amount: charged", things->House.Balance, 2030);
	things->Country.MultiplayPassive = true;
	b.CashProductionTimer.StartTime = 91;
	b.CashProductionTimer.TimeLeft = 10;
	b.BuildingClass::Update();
	Check("passive: restarted, nothing paid", things->House.Balance == 2030 && b.CashProductionTimer.TimeLeft == 30);
	things->Country.MultiplayPassive = false;
	b.Powered = false;
	b.CashProductionTimer.StartTime = 91;
	b.CashProductionTimer.TimeLeft = 10;
	b.BuildingClass::Update();
	CheckIs("unpowered: nothing paid", things->House.Balance, 2030);
	b.Type->ProduceCashDelay = 0;
	b.Type->ProduceCashAmount = 0;
}

void TestUpdateTargets()
{
	Site & b = Fresh();
	// An air strike aimed at the building redraws it.
	{
		AirstrikeClass strike;
		b.Airstrike = &strike;
		strike.Target = &b;
		b.BuildingClass::Update();
		Check("air strike: redrawn", b.Marks == 1 && b.LastMark == MarkType::Change);
		strike.Target = nullptr;
		b.Marks = 0;
		b.BuildingClass::Update();
		CheckIs("air strike elsewhere: not redrawn", b.Marks, 0);
		b.Airstrike = nullptr;
	}

	// A SAM drops a target on the ground (first), a target out of reach is
	// dropped (last).
	static Flyer plane;
	b.Type->SAM = true;
	b.Target = &plane;
	plane.Flying = false;
	plane.Landed = false;
	b.InReach = true;
	b.BuildingClass::Update();
	Check("SAM, target not flying: dropped", b.TargetsSet == 1 && b.LastTargetSet == nullptr && b.ReachAsked == 1);
	b.Forget();
	plane.Flying = true;
	b.BuildingClass::Update();
	Check("SAM, flying, in reach: kept", b.TargetsSet == 0 && b.ReachAsked == 1 && b.LastReachTarget == &plane);
	b.Type->SAM = false;
	// Out of reach: an aircraft only once landed.
	b.InReach = false;
	b.Forget();
	b.BuildingClass::Update();
	CheckIs("aircraft out of reach, in the air: kept", b.TargetsSet, 0);
	plane.Landed = true;
	b.BuildingClass::Update();
	Check("aircraft out of reach, landed: dropped", b.TargetsSet == 1 && b.LastTargetSet == nullptr);
	static Vehicle tank;
	b.Target = &tank;
	b.Forget();
	b.BuildingClass::Update();
	Check("vehicle out of reach: dropped", b.TargetsSet == 1);
	b.Target = nullptr;
}

void TestUpdateMissionsAndState()
{
	Site & b = Fresh();
	// The next mission asked twice in state 1 (once with the state, once
	// after the techno frame); taken: not ready.
	b.IsReadyToCommence = true;
	b.BuildingClass::Update();
	Check("state 1: asked twice, not taken", b.Nexts == 2 && b.IsReadyToCommence);
	b.NextAnswer = true;
	b.BuildingClass::Update();
	Check("taken: not ready", b.Nexts == 4 && !b.IsReadyToCommence);
	b.NextAnswer = false;
	b.BState = 0;
	b.Nexts = 0;
	b.BuildingClass::Update();
	CheckIs("state 0: asked once", b.Nexts, 1);

	// The queued state starts after the frame.
	auto & frames = b.Type->BuildingAnimFrame;
	frames[2].Start = 7;
	frames[2].Count = 4;
	frames[2].Duration = 9;
	frames[1].Start = 3;
	frames[1].Duration = 6;
	b.BState = 1;
	b.QueueBState = 2;
	Unsorted::CurrentFrame = 200;
	b.BuildingClass::Update();
	Check("queued state 2: started at its own rate", b.BState == 2 && b.QueueBState == -1 && b.Animation.Value == 7
		&& b.Animation.Rate == 9 && b.Animation.Timer.StartTime == 200 && b.Animation.Timer.TimeLeft == 9);
	b.QueueBState = 1;
	int const speed = GameOptionsClass::Instance.GetAnimSpeed(6);
	b.BuildingClass::Update();
	Check("queued state 1: at the game's animation speed", b.BState == 1 && b.Animation.Value == 3
		&& b.Animation.Rate == speed && b.Animation.Timer.TimeLeft == speed);
	// The same state queued: only the queue cleared.
	b.QueueBState = 1;
	b.Animation.Value = 99;
	b.BuildingClass::Update();
	Check("queued the state playing: queue cleared", b.QueueBState == -1 && b.Animation.Value != 3);
	frames[2] = {};
	frames[1] = {};

	// Ammo refilled to the type's, except for a hospital.
	b.Type->Ammo = 3;
	b.Ammo = 0;
	b.BuildingClass::Update();
	CheckIs("ammo: refilled", b.Ammo, 3);
	b.Ammo = 0;
	b.Type->Hospital = true;
	b.BuildingClass::Update();
	CheckIs("hospital: not refilled", b.Ammo, 0);
	b.Type->Hospital = false;
	b.Type->Ammo = 0;

	// A health change rechecks the owner's power and radar.
	b.Health = 90;
	b.BuildingClass::Update();
	Check("health changed: rechecks", things->House.RecheckPower && things->House.RecheckRadar && b.unknown_544 == 90);
	things->House.RecheckPower = false;
	b.BuildingClass::Update();
	CheckIs("health unchanged: no recheck", things->House.RecheckPower, 0);

	// Killed in the techno frame: nothing after it.
	b.KillInMission = true;
	b.Ammo = 0;
	b.Type->Ammo = 3;
	b.QueueBState = 2;
	b.BuildingClass::Update();
	Check("killed in the techno frame: nothing more", b.Ammo == 0 && b.QueueBState == 2 && b.MissionFrames > 0);
	b.KillInMission = false;
	b.IsAlive = true;
	b.Type->Ammo = 0;
	b.QueueBState = -1;
}

void TestUpdateGattling()
{
	RulesClass::Instance->GuardAreaTargetingDelay = 36;
	Site & b = Fresh();
	b.Type->IsGattling = true;
	b.Type->RateDown = 3;
	b.Type->WeaponStage[0] = 8;
	b.GattlingValue = 10;
	b.CurrentGattlingStage = 1;
	b.LastFireBulletFrame = 100 - 41; // 41 frames: not past 36 + 5
	b.BuildingClass::Update();
	Check("gattling: counted twice, not run down", b.TurretAnimFrame == 2 && b.GattlingValue == 10);
	b.CurrentMission = Mission::Attack;
	b.BuildingClass::Update();
	CheckIs("attacking: counted once", b.TurretAnimFrame, 3);
	b.CurrentMission = Mission::Guard;
	b.LastFireBulletFrame = 100 - 42;
	b.BuildingClass::Update();
	Check("42 frames after the shot: run down by 3, a stage lower", b.GattlingValue == 7
		&& b.CurrentGattlingStage == 0 && b.TurretAnimFrame == 5);
	b.Type->IsGattling = false;
	b.Type->WeaponStage[0] = 0;
	b.Type->RateDown = 0;
	b.GattlingValue = 0;
}

void TestUpdateC4()
{
	Site & b = Fresh();
	static Vehicle sapper;
	RulesClass::Instance->C4Warhead = &things->C4;
	// Planted, the timer running: nothing yet.
	b.C4Applied = true;
	b.C4AppliedBy = reinterpret_cast<InfantryClass *>(&sapper); // only passed on
	b.C4Timer.StartTime = 90;
	b.C4Timer.TimeLeft = 20;
	b.BuildingClass::Update();
	CheckIs("C4 ticking: nothing", b.DamagesReceived, 0);
	// Out: all the health as C4 damage, the building redrawn.
	b.C4Timer.TimeLeft = 10;
	b.Health = 70;
	b.unknown_544 = 70;
	b.BuildingClass::Update();
	Check("C4 out: all the health as C4Warhead damage from the sapper", b.DamagesReceived == 1 && b.LastDamage == 70
		&& b.LastDamageDistance == 0 && b.LastDamageWarhead == &things->C4
		&& b.LastDamageAttacker == reinterpret_cast<ObjectClass *>(b.C4AppliedBy) && b.LastDamageIgnoredDefenses
		&& !b.LastDamagePreventedEscape && b.LastDamageHouse == nullptr);
	Check("C4 out: redrawn, still planted", b.Marks == 1 && b.LastMark == MarkType::Change && b.C4Applied);

	// At no health: the fires go; while C4Timer runs nothing more.
	static FakeAnim fire;
	b.Forget();
	b.DamageFireAnims[2] = &fire;
	b.RequiresDamageFires = true;
	b.Health = 0;
	b.unknown_544 = 0;
	b.C4Timer.StartTime = 95;
	b.C4Timer.TimeLeft = 10;
	b.BuildingClass::Update();
	Check("no health, C4 ticking: fires out, nothing more", fire.UnInits == 1 && b.DamageFireAnims[2] == nullptr
		&& b.Limbos == 0 && b.BuildingUnInits == 0 && b.DamagesReceived == 0);
	// Out: the building leaves (Limbo, survivors, UnInit, rubble).
	b.C4Timer.TimeLeft = 5;
	b.BuildingClass::Update();
	Check("no health, C4 out: limbo and UnInit", b.Limbos == 1 && b.BuildingUnInits == 1 && b.DamagesReceived == 0);
	b.C4Applied = false;
	b.C4AppliedBy = nullptr;
	b.C4Timer = CDTimerClass{};
	b.Health = 100;
	b.InLimbo = false;
}

// C4 on a bridge repair hut at (5, 5): the bridge around it is destroyed
// instead (DestroyWoodBridgeAt / DestroyConcreteBridgeAt, their own tests),
// no damage taken. Seen here by a high bridge whose owner cell is the hut's
// and whose start (piece 1, TopRight1, at tile cell 12) lies at (5, 2):
// found, it sets the view's flag. Library Alpha 2 (RockPatch 1.05,
// TrainBridgeSet): with a rail tile within two and no concrete one, the
// concrete call has a rail bridge in hand and looks for the rail set's
// start (the rail set here at 200, the concrete one at 100).
void TestUpdateC4Hut()
{
	int const savedTopRight1 = IsometricTileTypeClass::BridgeTopRight1;
	int const savedMiddle1 = IsometricTileTypeClass::BridgeMiddle1;
	int const savedMiddle2 = IsometricTileTypeClass::BridgeMiddle2;
	int const savedConcrete = IsometricTileTypeClass::BridgeSet;
	IsometricTileTypeClass::BridgeTopRight1 = 1;
	IsometricTileTypeClass::BridgeMiddle1 = 3;
	IsometricTileTypeClass::BridgeMiddle2 = 8;
	IsometricTileTypeClass::BridgeSet = 100;
	static Vehicle sapper;
	RulesClass::Instance->C4Warhead = &things->C4;
	auto const blow = [&](int startTile, int nearTile, bool library) {
		Site & b = Fresh();
		b.Type->BridgeRepairHut = true;
		world->At(5, 5).Flags = 0x80u | 0x100u; // BridgeOwner, BridgeHead
		world->At(5, 2).IsoTileTypeIndex = startTile;
		world->At(5, 2).SubTileIndex = 12;
		world->At(4, 4).IsoTileTypeIndex = nearTile;
		world->Tactical.field_D7C = false;
		if (library) {
			Alpha2Rail::Choose(200);
		}
		b.C4Applied = true;
		b.C4AppliedBy = reinterpret_cast<InfantryClass *>(&sapper);
		b.C4Timer.StartTime = 90;
		b.C4Timer.TimeLeft = 10;
		b.BuildingClass::Update();
		Library::Clear();
		bool const started = world->Tactical.field_D7C;
		Check("C4 hut: no damage, C4 taken off", b.DamagesReceived == 0 && !b.C4Applied && b.C4AppliedBy == nullptr);
		Check("C4 hut: no rail bridge in hand afterwards", Library::Alpha2::Work_Set(true, 100) == 100);
		b.Type->BridgeRepairHut = false;
		b.C4Timer = CDTimerClass{};
		world->At(5, 5).Flags = 0;
		world->At(5, 2).IsoTileTypeIndex = 0xFFFF;
		world->At(5, 2).SubTileIndex = 0;
		world->At(4, 4).IsoTileTypeIndex = 0xFFFF;
		return started;
	};
	Check("C4 hut: the concrete bridge's start found", blow(100, 0xFFFF, false));
	Check("C4 hut: a rail bridge without the library, none found", !blow(200, 205, false));
	Check("C4 hut alpha2: a rail bridge, its start found", blow(200, 205, true));
	Check("C4 hut alpha2: a concrete tile near, the concrete set's looked for", !blow(200, 100, true));
	Check("C4 hut alpha2: no rail tile near, the concrete set's looked for", !blow(200, 0xFFFF, true));
	IsometricTileTypeClass::BridgeTopRight1 = savedTopRight1;
	IsometricTileTypeClass::BridgeMiddle1 = savedMiddle1;
	IsometricTileTypeClass::BridgeMiddle2 = savedMiddle2;
	IsometricTileTypeClass::BridgeSet = savedConcrete;
	world->Tactical.field_D7C = false;
}

} // namespace

int main()
{
	RulesToTheEnd(); // building, unit and animation types die announcing themselves to the rules
	world = new World;
	things = new Things; // never deleted
	things->Country.IncomeMult = 1.0f;
	things->House.Type = &things->Country;
	things->House.ArrayIndex = 0;
	// The house's colour: a scheme of its own (UpdateAnimations asks the
	// building's remap; no LightConvert, no animations to light).
	static ColorScheme scheme;
	things->House.ColorSchemeIndex = scheme.ArrayIndex - 1;
	things->Type.Strength = 100;
	things->CarType.Strength = 100;
	std::strcpy(things->Sparkle.ID, "SPARKLE");
	things->Sparkle.End = 10;
	things->Sparkle.LoopEnd = 8;
	things->Sparkle.LoopCount = 1;
	things->Sparkle.Rate = 1;
	things->Building = new Site; // never deleted
	TestRepairOrders();
	TestSellOrders();
	TestRepairStep();
	TestFactoryOut();
	TestFactoryStart();
	TestUpdatePower();
	TestUpdateFires();
	TestUpdateTurret();
	TestUpdateWarping();
	TestDelta4Sparkles();
	TestUpdateCash();
	TestUpdateTargets();
	TestUpdateMissionsAndState();
	TestUpdateGattling();
	TestUpdateC4();
	TestUpdateC4Hut();
	Retire(*things->Building);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_buildingupdate: all passed\n");
	return 0;
}
