// UnitClass slots 50, 132, 139, 147, 174, 241, 245, 309 and 310 (wave
// 13b, upper range), run by their qualified names on the wave 10a ground:
// the disguise as a house sees it, the attack and pip jumps, the move and
// repair missions, the threat bits added before FootClass's search, the
// owner change of a train of cars, and an IFV's gunner coming in and going
// out with its temporal weapon. Expected values by hand from the
// disassembly; TechnoClass's search (0x6F8DF0, converted in wave 14b) is
// real: the threat bits are checked by doing what TechnoClass's own search
// does with the bits expected (tests/w14u_threatwatch.h); the weapons, the
// ROF, the dock search and the radio answer are scripted by the test unit.
// VERIFIES 0x746750
// VERIFIES 0x7447A0
// VERIFIES 0x740A90
// VERIFIES 0x740EF0
// VERIFIES 0x740E50
// VERIFIES 0x743190
// VERIFIES 0x7463A0
// VERIFIES 0x746420
// VERIFIES 0x7464E0
#include "w12n_common.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"
#include "w14u_threatwatch.h"

#include "bullettype/bullettypeclass.h"
#include "building/buildingclass.h"
#include "housetype/housetypeclass.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "temporal/temporalclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

struct Houses
{
	HouseTypeClass Country;
	HouseClass House;
	HouseClass Enemy;
	HouseClass Third;
	Houses()
	{
		for (HouseClass * h : {&House, &Enemy, &Third}) {
			h->Type = &Country;
		}
		House.ArrayIndex = 0;
		Enemy.ArrayIndex = 1;
		Third.ArrayIndex = 2;
	}
};

struct DockAsk
{
	DynamicVectorClass<BuildingTypeClass *> const * Types;
	int Unknown2;
	int Unknown3;
};

// A vehicle whose ROF (slot 198), weapons (slot 254), dock search (slot
// 330), radio answer (slot 158) and disguise flag (slot 49) the test
// scripts; each is recorded (the weapons asked only before a search when
// SearchMark holds the search count then). A searcher of
// tests/w14u_threatwatch.h.
struct Ifv : W14u::Searcher<FakeUnit>
{
	int GetROF(int weaponIndex) override
	{
		++RofAsked;
		LastRofWeapon = weaponIndex;
		return Rof;
	}
	WeaponStruct * GetWeapon(int index) override
	{
		if (SearchMark < 0 || TechnoClass::GreatestThreatCalls == SearchMark) {
			WeaponAsks.push_back(index);
		}
		return &Weapons[index & 1];
	}
	BuildingClass * TryNearestDockBuilding(DynamicVectorClass<BuildingTypeClass *> const * types, int unknown2,
		int unknown3) override
	{
		DockAsks.push_back(DockAsk{types, unknown2, unknown3});
		return unknown3 == 0 ? Bay : FarBay;
	}
	RadioCommand SendCommand(RadioCommand command, TechnoClass * target) override
	{
		++Sent;
		LastSent = command;
		LastSentTo = target;
		return Answer;
	}
	bool IsDisguised() const override { return DisguisedAnswer; }

	int Rof = 0;
	int RofAsked = 0;
	int LastRofWeapon = -1;
	WeaponStruct Weapons[2]{};
	std::vector<int> WeaponAsks;
	int SearchMark = -1;
	std::vector<DockAsk> DockAsks;
	BuildingClass * Bay = nullptr;
	BuildingClass * FarBay = nullptr;
	int Sent = 0;
	RadioCommand LastSent = RadioCommand::AnswerInvalid;
	TechnoClass * LastSentTo = nullptr;
	RadioCommand Answer = RadioCommand::AnswerNegative;
	bool DisguisedAnswer = false;
};

void TestDisguise(Houses & h)
{
	UnitTypeClass type;
	Ifv unit;
	unit.Type = &type;
	unit.Owner = &h.House;
	Place(unit, Centre(5, 6));
	CellClass & cell = world->At(5, 6);

	Check("disguise: not disguised", !unit.UnitClass::IsDisguisedAs(&h.Enemy));
	unit.DisguisedAnswer = true;
	unit.DisguisedAsHouse = nullptr;
	Check("disguise: no house shown", unit.UnitClass::IsDisguisedAs(&h.Enemy));
	// The owner allied with the house asking: not to it.
	h.House.Allies = 1u << 1;
	Check("disguise: owner allied", !unit.UnitClass::IsDisguisedAs(&h.Enemy));
	Check("disguise: own house", !unit.UnitClass::IsDisguisedAs(&h.House));
	h.House.Allies = 0;
	// A disguise sensor of the house asking over the unit's cell.
	cell.DisguiseSensorsOfHouses[1] = 1;
	Check("disguise: sensed", !unit.UnitClass::IsDisguisedAs(&h.Enemy));
	Check("disguise: another house's sensor", unit.UnitClass::IsDisguisedAs(&h.Third));
	cell.DisguiseSensorsOfHouses[1] = 0;
	// The house shown: the asker itself, one it is allied with, or not.
	unit.DisguisedAsHouse = &h.Enemy;
	Check("disguise: shows the asker", unit.UnitClass::IsDisguisedAs(&h.Enemy));
	unit.DisguisedAsHouse = &h.Third;
	Check("disguise: shows a stranger", !unit.UnitClass::IsDisguisedAs(&h.Enemy));
	h.Enemy.Allies = 1u << 2;
	Check("disguise: shows the asker's ally", unit.UnitClass::IsDisguisedAs(&h.Enemy));
	h.Enemy.Allies = 0;
	// Library Delta 4 (Phobos 0.4): not to the observer's house.
	{
		unit.DisguisedAsHouse = &h.Enemy;
		HouseClass * const savedObserver = HouseClass::Observer;
		HouseClass::Observer = &h.Enemy;
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		Check("delta4 disguise: not to the observer", !unit.UnitClass::IsDisguisedAs(&h.Enemy)
			&& unit.UnitClass::IsDisguisedAs(&h.Third) == false);
		HouseClass::Observer = &h.Third;
		Check("delta4 disguise: to another, as before", unit.UnitClass::IsDisguisedAs(&h.Enemy));
		Library::Clear();
		HouseClass::Observer = savedObserver;
	}

	unit.DisguisedAsHouse = nullptr;
	unit.Type = nullptr;
	unit.Owner = nullptr;
}

void TestMissions(Houses & h)
{
	UnitTypeClass type;
	type.DeployTime = 0.5;
	Ifv unit;
	unit.Type = &type;
	unit.Owner = &h.House;
	Place(unit, Centre(5, 5));
	LentLocomotor lent(unit); // Mission_Move asks the locomotor
	MissionControlClass & control = MissionControlClass::Array[static_cast<int>(Mission::Move)];
	MissionControlClass const saved = control;
	control.Rate = 0.5;
	unit.CurrentMission = Mission::Move;

	// Deployed (or deploying, undeploying): Guard queued, 1.
	unit.IsHarvesting = true;
	unit.Deployed = true;
	unit.QueuedMission = Mission::None;
	Check("move: deployed answers 1", unit.UnitClass::Mission_Move() == 1);
	Check("move: deployed queues Guard", unit.QueuedMission == Mission::Guard && unit.EnterIdles == 0);
	Check("move: not harvesting", !unit.IsHarvesting);
	unit.Deployed = false;
	unit.Undeploying = true;
	unit.QueuedMission = Mission::None;
	unit.UnitClass::Mission_Move();
	Check("move: undeploying queues Guard", unit.QueuedMission == Mission::Guard);
	unit.Undeploying = false;

	// Neither: the open door closes over DeployTime (450 frames), then
	// FootClass's body (no destination, the locomotor at rest, nothing
	// queued: idle, 1).
	unit.QueuedMission = Mission::None;
	unit.UnloadTimer.State1 = false;
	unit.UnloadTimer.State2 = true;
	Check("move: FootClass's answer", unit.UnitClass::Mission_Move() == 1);
	Check("move: idle", unit.EnterIdles == 1 && !unit.LastEnterIdleInitial && unit.LastEnterIdleUnused);
	Check("move: door closing", unit.UnloadTimer.State1 && !unit.UnloadTimer.State2 && unit.UnloadTimer.Rate2 == 450
		&& unit.UnloadTimer.ActionTimer.StartTime == Unsorted::CurrentFrame);
	// A door at rest closed: left alone.
	unit.UnloadTimer.State1 = false;
	unit.UnloadTimer.State2 = false;
	unit.UnloadTimer.Rate2 = 7;
	unit.UnitClass::Mission_Move();
	Check("move: door at rest untouched", !unit.UnloadTimer.State1 && unit.UnloadTimer.Rate2 == 7);

	// Repair: the bay asked for a link.
	MissionControlClass & repair = MissionControlClass::Array[static_cast<int>(Mission::Repair)];
	MissionControlClass const savedRepair = repair;
	repair.Rate = 0.5;
	unit.CurrentMission = Mission::Repair;
	unit.QueuedMission = Mission::None;
	FakeBuilding bay;
	FakeBuilding farBay;
	unit.Bay = &bay;
	unit.Answer = RadioCommand::AnswerPositive;
	unit.IsHarvesting = true;
	unit.EnterIdles = 0;
	Check("repair: linked answers 1", unit.UnitClass::Mission_Repair() == 1);
	Check("repair: the rules' bays, 0, 0", unit.DockAsks.size() == 1
		&& unit.DockAsks[0].Types == &RulesClass::Instance->RepairBay && unit.DockAsks[0].Unknown2 == 0
		&& unit.DockAsks[0].Unknown3 == 0);
	Check("repair: link asked of the bay", unit.Sent == 1 && unit.LastSent == RadioCommand::RequestLink
		&& unit.LastSentTo == &bay);
	Check("repair: Enter queued", unit.QueuedMission == Mission::Enter && !unit.IsHarvesting);
	// Refused: Rate x 900.
	unit.QueuedMission = Mission::None;
	unit.Answer = RadioCommand::AnswerNegative;
	unit.DockAsks.clear();
	Check("repair: refused answers 450", unit.UnitClass::Mission_Repair() == 450);
	Check("repair: refused queues nothing", unit.QueuedMission == Mission::None && unit.DockAsks.size() == 1);
	// No bay; one found with 0, 1: idle.
	unit.Bay = nullptr;
	unit.FarBay = &farBay;
	unit.DockAsks.clear();
	unit.Sent = 0;
	Check("repair: no bay answers 450", unit.UnitClass::Mission_Repair() == 450);
	Check("repair: asked again with 0, 1", unit.DockAsks.size() == 2 && unit.DockAsks[1].Unknown3 == 1
		&& unit.DockAsks[1].Types == &RulesClass::Instance->RepairBay && unit.Sent == 0);
	Check("repair: idle", unit.EnterIdles == 1 && !unit.LastEnterIdleInitial && unit.LastEnterIdleUnused);
	// None at all: no idle.
	unit.FarBay = nullptr;
	Check("repair: none answers 450", unit.UnitClass::Mission_Repair() == 450 && unit.EnterIdles == 1);

	// The attack jump: FootClass's body (no target: idle; Rate x 900 plus
	// 0 to 2).
	MissionControlClass & attack = MissionControlClass::Array[static_cast<int>(Mission::Attack)];
	MissionControlClass const savedAttack = attack;
	attack.Rate = 0.5;
	unit.CurrentMission = Mission::Attack;
	unit.Target = nullptr;
	int const delay = unit.UnitClass::Mission_Attack();
	Check("attack: FootClass's body", unit.EnterIdles == 2 && delay >= 450 && delay <= 452);

	// The pip jump: TechnoClass's body (pip scale 0, none: 0).
	Check("pips: TechnoClass's body", unit.UnitClass::GetPipFillLevel() == unit.TechnoClass::GetPipFillLevel()
		&& unit.UnitClass::GetPipFillLevel() == 0);

	control = saved;
	repair = savedRepair;
	attack = savedAttack;
	unit.Type = nullptr;
	unit.Owner = nullptr;
}

void TestGreatestThreat(Houses & h)
{
	UnitTypeClass type;
	BulletTypeClass air;
	air.AA = true;
	BulletTypeClass ground;
	ground.AG = true;
	WeaponTypeClass missile;
	missile.Projectile = &air;
	WeaponTypeClass cannon;
	cannon.Projectile = &ground;
	Ifv unit;
	unit.Type = &type;
	unit.Owner = &h.House;
	Place(unit, Centre(5, 5));
	unit.CurrentMission = Mission::Guard;
	unit.Weapons[0].WeaponType = &missile;
	unit.Weapons[1].WeaponType = &cannon;

	W14u::Field & field = W14u::TheField();
	field.In();
	h.House.EnemyHouseIndex = W14u::Field::EnemyIndex;
	CoordStruct where = Centre(5, 5);
	auto call = [&](unsigned threat, bool only) {
		return [&unit, &where, threat, only] { return unit.UnitClass::GreatestThreat(threat, &where, only); };
	};
	auto same = [&](unsigned threat, unsigned expected, bool only = false) {
		unit.WeaponAsks.clear();
		unit.SearchMark = TechnoClass::GreatestThreatCalls;
		bool const ok = W14u::Same(unit, call(threat, only), expected, &where, only);
		unit.SearchMark = -1;
		return ok;
	};

	// A human player's DeployToFire type: nothing, no search.
	SessionClass::Instance.GameMode = 0;
	h.House.IsHumanPlayer = true;
	type.DeployToFire = true;
	W14u::Seen const none = W14u::Watch(call(0, true));
	Check("threat: human deploy-to-fire", none.Result == nullptr && none.Searches == 0);
	// A computer's: searched, with both weapons' bits (Air 0x4; ground
	// 0xB8), each slot asked twice; the field's prey found.
	h.House.IsHumanPlayer = false;
	Check("threat: both weapons' bits", same(0, 0xBC, true));
	Check("threat: each slot twice", unit.WeaponAsks == std::vector<int>{0, 0, 1, 1});
	Check("threat: computer deploy-to-fire found", W14u::Watch(call(0, true)).Result == &field.Prey);
	type.DeployToFire = false;
	// A human's other vehicle: searched too; a bit outside 0x1B978 keeps
	// the weapons' bits coming.
	h.House.IsHumanPlayer = true;
	Check("threat: bit 0 plus the weapons'", same(0x1, 0xBD));
	h.House.IsHumanPlayer = false;
	// A bit inside 0x1B978: as asked, no weapon read.
	Check("threat: a covered bit as asked", same(0x8, 0x8) && unit.WeaponAsks.empty());
	Check("threat: 0x10000 as asked", same(0x10000, 0x10000) && unit.WeaponAsks.empty());
	// An empty second slot: asked once.
	unit.Weapons[1].WeaponType = nullptr;
	Check("threat: one weapon", same(0, 0x4) && unit.WeaponAsks == std::vector<int>{0, 0, 1});
	unit.Weapons[1].WeaponType = &cannon;
	// Multiple turrets: the current weapon's bits only.
	type.TurretCount = 2;
	unit.CurrentWeaponNumber = 1;
	Check("threat: the turret's weapon", same(0, 0xB8) && unit.WeaponAsks == std::vector<int>{1});
	// Its slot empty: the executable reads through null (FIX
	// UnitThreatEmptyTurret, which adds nothing): only under Fixes.
	if constexpr (Fixes::Enabled) {
		unit.Weapons[1].WeaponType = nullptr;
		Check("threat: an empty turret slot", same(0, 0));
		unit.Weapons[1].WeaponType = &cannon;
	}
	// Gattling: both slots again.
	type.IsGattling = true;
	Check("threat: Gattling, both slots", same(0, 0xBC) && unit.WeaponAsks.size() == 4);
	type.IsGattling = false;
	type.TurretCount = 0;
	unit.CurrentWeaponNumber = 0;

	field.Out();
	h.House.EnemyHouseIndex = -1;
	unit.Type = nullptr;
	unit.Owner = nullptr;
}

void TestOwner(Houses & h)
{
	HouseClass::CurrentPlayer = nullptr;
	UnitTypeClass type;
	type.ArrayIndex = 2; // the tracking counters' index
	Ifv unit;
	unit.Type = &type;
	unit.Owner = &h.House;
	unit.Location = Centre(5, 5);
	unit.InLimbo = true;
	unit.CurrentMission = Mission::Move;
	h.House.AddTracking(&unit);
	Ifv car;
	car.Type = &type;
	car.Owner = &h.House;
	car.SetOwningHouseResult = true;

	// The owner already: false; nothing touched.
	unit.FollowerCar = &car;
	unit.IsFollowerCar = true;
	Check("owner: same house", !unit.UnitClass::SetOwningHouse(&h.House, true));
	Check("owner: same house, nothing touched", unit.IsFollowerCar && car.OwningHousesSet == 0);

	// Another: the car follows (announced), the train relinked, this
	// car's own flag cleared, then FootClass's change.
	car.IsFollowerCar = false;
	Check("owner: changed", unit.UnitClass::SetOwningHouse(&h.Enemy, false));
	Check("owner: the new owner", unit.Owner == &h.Enemy);
	Check("owner: the car told", car.OwningHousesSet == 1 && car.LastOwningHouseSet == &h.Enemy
		&& car.LastOwningHouseAnnounce);
	Check("owner: relinked", unit.FollowerCar == &car && car.IsFollowerCar && !unit.IsFollowerCar);
	// No car: only the flag and the change.
	unit.FollowerCar = nullptr;
	unit.IsFollowerCar = true;
	Check("owner: back, no car", unit.UnitClass::SetOwningHouse(&h.House, true) && unit.Owner == &h.House);
	Check("owner: no car, flag cleared", !unit.IsFollowerCar && car.OwningHousesSet == 1);

	unit.Owner->RemoveTracking(&unit);
	unit.Type = nullptr;
	unit.Owner = nullptr;
	car.Type = nullptr;
	car.Owner = nullptr;
}

void TestGunner(Houses & h)
{
	UnitTypeClass type;
	UnitTypeClass gunnerType;
	gunnerType.IFVMode = 3;
	Ifv unit;
	unit.Type = &type;
	unit.Owner = &h.House;
	Ifv gunner;
	gunner.Type = &gunnerType;
	gunner.Owner = &h.House;
	static TemporalClass temporal;
	Unsorted::CurrentFrame = 100;

	// In: the gunner's temporal weapon, rearming (10 frames left).
	temporal.Owner = &gunner;
	gunner.TemporalImUsing = &temporal;
	gunner.RearmTimer.StartTime = 90;
	gunner.RearmTimer.TimeLeft = 20;
	unit.TemporalImUsing = nullptr;
	unit.CurrentBurstIndex = 2;
	unit.Rof = 33;
	unit.UnitClass::ReceiveGunner(&gunner);
	Check("in: the weapon taken over", unit.TemporalImUsing == &temporal && temporal.Owner == &unit
		&& gunner.TemporalImUsing == nullptr);
	Check("in: rearming", unit.CurrentBurstIndex == 3 && unit.RofAsked == 1 && unit.LastRofWeapon == 7
		&& unit.RearmTimer.StartTime == 100 && unit.RearmTimer.TimeLeft == 33);
	Check("in: the gunner's IFVMode", unit.CurrentWeaponNumber == 3);
	// Its rearming over (started at 50 for 20): no new count.
	unit.TemporalImUsing = nullptr;
	gunner.TemporalImUsing = &temporal;
	gunner.RearmTimer.StartTime = 50;
	unit.CurrentWeaponNumber = 0;
	unit.UnitClass::ReceiveGunner(&gunner);
	Check("in: not rearming", unit.TemporalImUsing == &temporal && unit.CurrentBurstIndex == 3 && unit.RofAsked == 1);
	// A timer never started counts its TimeLeft.
	unit.TemporalImUsing = nullptr;
	gunner.TemporalImUsing = &temporal;
	gunner.RearmTimer.StartTime = -1;
	gunner.RearmTimer.TimeLeft = 5;
	unit.UnitClass::ReceiveGunner(&gunner);
	Check("in: a stopped timer with time left", unit.CurrentBurstIndex == 4 && unit.RofAsked == 2);
	// No temporal weapon: only the weapon slot.
	gunner.TemporalImUsing = nullptr;
	unit.TemporalImUsing = nullptr;
	unit.CurrentWeaponNumber = 0;
	unit.UnitClass::ReceiveGunner(&gunner);
	Check("in: nothing to take", unit.TemporalImUsing == nullptr && unit.CurrentBurstIndex == 4
		&& unit.CurrentWeaponNumber == 3);

	// Out: back to the gunner, the vehicle rearming.
	unit.TemporalImUsing = &temporal;
	temporal.Owner = &unit;
	temporal.Target = nullptr;
	unit.RearmTimer.StartTime = 95;
	unit.RearmTimer.TimeLeft = 20;
	unit.CurrentWeaponNumber = 3;
	gunner.CurrentBurstIndex = 0;
	gunner.Rof = 44;
	unit.UnitClass::RemoveGunner(&gunner);
	Check("out: the weapon back", gunner.TemporalImUsing == &temporal && temporal.Owner == &gunner
		&& unit.TemporalImUsing == nullptr);
	Check("out: the gunner rearming", gunner.CurrentBurstIndex == 1 && gunner.RofAsked == 1 && gunner.LastRofWeapon == 0
		&& gunner.RearmTimer.StartTime == 100 && gunner.RearmTimer.TimeLeft == 44);
	Check("out: weapon 0", unit.CurrentWeaponNumber == 0);
	// A target still held is let go.
	FakeUnit victim;
	victim.TemporalTargetingMe = &temporal;
	victim.BeingWarpedOut = true;
	temporal.Target = &victim;
	gunner.TemporalImUsing = nullptr;
	unit.TemporalImUsing = &temporal;
	unit.RearmTimer.StartTime = 50; // over
	unit.UnitClass::RemoveGunner(&gunner);
	Check("out: let go", temporal.Target == nullptr && victim.TemporalTargetingMe == nullptr && !victim.BeingWarpedOut);
	Check("out: not rearming", gunner.CurrentBurstIndex == 1 && gunner.RofAsked == 1 && gunner.TemporalImUsing == &temporal);
	// No gunner, or no weapon at work: only weapon 0.
	unit.TemporalImUsing = &temporal;
	unit.CurrentWeaponNumber = 3;
	unit.UnitClass::RemoveGunner(nullptr);
	Check("out: no gunner", unit.TemporalImUsing == &temporal && unit.CurrentWeaponNumber == 0);
	unit.TemporalImUsing = nullptr;
	unit.CurrentWeaponNumber = 3;
	gunner.TemporalImUsing = nullptr;
	unit.UnitClass::RemoveGunner(&gunner);
	Check("out: nothing at work", gunner.TemporalImUsing == nullptr && unit.CurrentWeaponNumber == 0);

	temporal.Owner = nullptr;
	unit.Type = nullptr;
	unit.Owner = nullptr;
	gunner.Type = nullptr;
	gunner.Owner = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World w;
	world = &w;
	{
		Houses h;
		TestDisguise(h);
		TestMissions(h);
		TestGreatestThreat(h);
		TestOwner(h);
		TestGunner(h);
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
