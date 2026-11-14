// HouseClass: the IHouse power answers, whether a task force can be filled,
// and the superweapon launch with the AI's answer to it (wave 12b, middle
// range).
// VERIFIES 0x4F6A00 (HouseClass::Power_Output)
// VERIFIES 0x4F6A10 (HouseClass::Power_Drain)
// VERIFIES 0x509610 (HouseClass::CanFillTaskForce)
// VERIFIES 0x4FAE50 (HouseClass::Fire_SW)
// VERIFIES 0x4FAF00 (HouseClass::DefendAgainstSuperWeapon (?))
//
// Expected values by hand from the pseudocode and the disassembly.
// SuperClass::ClickFire (0x6CB920, the upper range's) is the real one
// (wave 13b): it launches a charged weapon (or a PostClick one) through
// SuperClass::Launch (0x6CC390, converted in wave 15a), seen by its effect:
// the weapons are chronospheres (kind 3), whose launch notes the cell in
// the weapon's ChronoMapCoords and, for the player, has the warp aimed
// next (Unsorted::CurrentSWType 4); the PostClick one is the warp (kind 4),
// launched charged or not, seen by its radar events at the sphere's cell
// and at the target. A weapon launched that is not PostClick is no longer ready
// and its recharge starts again (StopPreclickAnim). The superweapon
// type's PostClick / PreDependent / AIDefendAgainst and the rules'
// AISuperDefense values are the upper range's fields: while they are not
// declared the house reads none of them (no PostClick, no defence), and
// the parts of the test that set them are compiled once they are.
#include "w10a_world.h"
#include "w15a_launchprobe.h"

#include "foot/footclass.h"
#include "housetype/housetypeclass.h"
#include "session/sessionclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// Two houses, lent to HouseClass's array; the first is the player.
struct Two
{
	Two()
	{
		for (int i = 0; i < 2; ++i) {
			House[i].Type = &Country[i];
			House[i].ArrayIndex = i;
			Items[i] = &House[i];
		}
		SavedItems = HouseClass::ArrayItems;
		SavedCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = Items;
		HouseClass::ArrayCount = 2;
		HouseClass::CurrentPlayer = &House[0];
		House[0].IsHumanPlayer = true;
	}
	~Two()
	{
		HouseClass::CurrentPlayer = nullptr;
		HouseClass::ArrayItems = SavedItems;
		HouseClass::ArrayCount = SavedCount;
		for (HouseClass & house : House) {
			house.Supers.Clear();
		}
	}
	HouseTypeClass Country[2];
	HouseClass House[2];
	HouseClass * Items[2];
	HouseClass ** SavedItems;
	int SavedCount;
};

void SetPostClick(SuperWeaponTypeClass & type, bool post, int dependent)
{
	type.PostClick = post;         // +0xEE
	type.PreDependent = dependent; // +0xF0
}

void SetSuperDefense(RulesClass & rules, int distance, int probability)
{
	rules.AISuperDefenseDistance = distance; // +0xEE4
	rules.AISuperDefenseProbability.Clear();
	for (int i = 0; i < 3; ++i) {
		rules.AISuperDefenseProbability.AddItem(probability);
	}
}

// --- 0x4F6A00 / 0x4F6A10 ----------------------------------------------------

void TestPower()
{
	HouseClass house;
	house.PowerOutput = 250;
	house.PowerDrain = 175;
	CheckIs("power: output", house.Power_Output(), 250);
	CheckIs("power: drain", house.Power_Drain(), 175);
}

// --- 0x509610 ---------------------------------------------------------------

void TestCanFillTaskForce()
{
	world.Reset();
	HouseClass house;
	HouseClass other;
	static UnitTypeClass tankType;
	static UnitTypeClass jeepType;
	TaskForceClass force;
	TeamTypeClass type;
	SessionClass::Instance.GameMode = 0;

	Check("fill: no team type", !house.CanFillTaskForce(nullptr));
	Check("fill: no task force", !house.CanFillTaskForce(&type));
	type.TaskForce = &force;
	Check("fill: an empty task force is filled", house.CanFillTaskForce(&type));

	force.CountEntries = 1;
	force.Entries[0] = TaskForceEntryStruct{1, &tankType};
	// No factory and no foot of that type.
	Check("fill: nothing to recruit", !house.CanFillTaskForce(&type));

	int const feet = FootClass::Array.Count;
	{
		FakeUnit tank;
		tank.Type = &tankType;
		tank.Owner = &house;
		tank.InLimbo = false;
		tank.IsAlive = true;
		tank.Health = 100;
		tank.RecruitableA = true;
		tank.RecruitableB = true;
		FootClass::Array.AddItem(&tank);
		Check("fill: a recruitable foot of the house", house.CanFillTaskForce(&type));

		// Not in a multiplayer game: there only factories count.
		SessionClass::Instance.GameMode = 3;
		Check("fill: multiplayer, no factory", !house.CanFillTaskForce(&type));
		SessionClass::Instance.GameMode = 0;

		// Another house's foot is not recruited.
		tank.Owner = &other;
		Check("fill: not the house's own", !house.CanFillTaskForce(&type));
		Check("fill: the owner's", other.CanFillTaskForce(&type));
		tank.Owner = &house;

		// A foot that will not be recruited (TeamTypeClass::CanRecruitUnit).
		tank.RecruitableA = false;
		Check("fill: a foot that cannot be recruited", !house.CanFillTaskForce(&type));
		tank.RecruitableA = true;

		// A second entry of another type fails it again.
		force.CountEntries = 2;
		force.Entries[1] = TaskForceEntryStruct{1, &jeepType};
		Check("fill: each entry needs one", !house.CanFillTaskForce(&type));
		// The same type twice: the same foot answers both (the count is
		// not compared).
		force.Entries[1] = TaskForceEntryStruct{3, &tankType};
		Check("fill: the count is not compared", house.CanFillTaskForce(&type));
		FootClass::Array.Count = feet;
	}
	FootClass::Array.Count = feet;
}

// --- 0x4FAE50 ---------------------------------------------------------------

bool SphereAt(SuperClass const & super, int x, int y)
{
	return super.ChronoMapCoords.X == x && super.ChronoMapCoords.Y == y;
}

void TestFireSW()
{
	world.Reset();
	Two two;
	HouseClass & player = two.House[0];
	HouseClass & computer = two.House[1];
	static SuperWeaponTypeClass types[2];
	static SuperClass supers[2];
	W15aLaunch::Anims anims;
	for (int i = 0; i < 2; ++i) {
		supers[i].Type = &types[i];
		supers[i].Owner = &player;
		supers[i].CustomChargeTime = -1;
		supers[i].ChronoMapCoords = CellStruct{-9, -9}; // not launched yet
		types[i].RechargeTime = 900;
		types[i].Type = 3; // the chronosphere
		player.Supers.AddItem(&supers[i]);
		computer.Supers.AddItem(&supers[i]);
	}
	Unsorted::CurrentSWType = 99; // no warp aimed
	computer.PreferredDefensiveCellStartTime = -5;
	// Both weapons charged: present, ready, the recharge timer running (its
	// StartTime not -1) and run out.
	for (SuperClass & super : supers) {
		super.IsPresent = true;
		super.IsReady = true;
		super.RechargeTimer.StartTime = 0;
		super.RechargeTimer.TimeLeft = 0;
	}
	Unsorted::CurrentFrame = 200;

	CellStruct const cell{7, 3};
	Check("fire: answers true", player.Fire_SW(1, cell));
	Check("fire: the weapon launched by the player", SphereAt(supers[1], 7, 3) && SphereAt(supers[0], -9, -9)
		&& Unsorted::CurrentSWType == 4);
	Check("fire: no longer ready, recharging again", !supers[1].IsReady && supers[1].RechargeTimer.StartTime == 200
		&& supers[1].RechargeTimer.TimeLeft == 900);
	Unsorted::CurrentSWType = 99;
	Check("fire: by the computer, not the player's", computer.Fire_SW(0, cell) && SphereAt(supers[0], 7, 3)
		&& Unsorted::CurrentSWType == 99);

	// PostClick: the dependent weapon's readiness and animation.
	{
		SetPostClick(types[1], true, 0);
		types[1].Type = 4; // the warp
		supers[0].ChronoMapCoords = CellStruct{2, 2}; // the sphere's cell, copied to the warp
		supers[0].IsPresent = true;
		supers[0].IsReady = true;
		Unsorted::CurrentFrame = 300;
		W15aLaunch::Radar radar;
		Check("fire, post-click: answers true", player.Fire_SW(1, cell));
		std::vector<CellStruct> const events = radar.Cells();
		Check("fire, post-click: launched though not charged", events.size() == 2 && events[0].X == 2
			&& events[0].Y == 2 && events[1].X == 7 && events[1].Y == 3 && SphereAt(supers[1], 2, 2));
		Check("fire, post-click: the dependent is no longer ready", !supers[0].IsReady);
		// StopPreclickAnim: present, not ready: the recharge starts again.
		Check("fire, post-click: its recharge restarts", supers[0].RechargeTimer.StartTime == 300
			&& supers[0].RechargeTimer.TimeLeft == 900);
		SetPostClick(types[1], false, -1);
	}
	for (SuperClass & super : supers) {
		W15aLaunch::Anims::Forget(super);
	}
	Unsorted::CurrentSWType = -1;

	// Without AIDefendAgainst no house answers.
	Check("fire: no defence without AIDefendAgainst", computer.PreferredDefensiveCellStartTime == -5);
}

// --- 0x4FAF00 ---------------------------------------------------------------

void TestDefend()
{
	world.Reset();
	Two two;
	HouseClass & player = two.House[0];
	HouseClass & computer = two.House[1];
	static SuperWeaponTypeClass type;
	static SuperClass super;
	super.Type = &type;
	computer.BaseCenter = CellStruct{5, 5};
	computer.PreferredDefensiveCell = CellStruct{1, 1};
	computer.PreferredDefensiveCellStartTime = -5;
	Unsorted::CurrentFrame = 400;
	CellStruct const near{6, 5};

	// Not AIDefendAgainst: nothing.
	computer.DefendAgainstSuperWeapon(&super, near);
	Check("defend: a weapon not defended against", computer.PreferredDefensiveCellStartTime == -5);
	// No weapon: nothing.
	computer.DefendAgainstSuperWeapon(nullptr, near);
	Check("defend: no weapon", computer.PreferredDefensiveCellStartTime == -5);

	{
		type.AIDefendAgainst = true; // +0xEC
		SetSuperDefense(world.Rules, 256, 100);
		// A human house does nothing.
		player.BaseCenter = CellStruct{5, 5};
		player.DefendAgainstSuperWeapon(&super, near);
		Check("defend: a human house does nothing", player.PreferredDefensiveCellStartTime == 0);

		// A passive country does nothing.
		two.Country[1].MultiplayPassive = true;
		computer.DefendAgainstSuperWeapon(&super, near);
		Check("defend: a passive country does nothing", computer.PreferredDefensiveCellStartTime == -5);
		two.Country[1].MultiplayPassive = false;

		// One cell from the base centre: 256 leptons, within reach.
		computer.DefendAgainstSuperWeapon(&super, near);
		Check("defend: near the base, the base centre", computer.PreferredDefensiveCell.X == 5
			&& computer.PreferredDefensiveCell.Y == 5 && computer.PreferredDefensiveCellStartTime == 400);

		// Two cells away: beyond the distance (a signed comparison).
		computer.PreferredDefensiveCellStartTime = -5;
		computer.DefendAgainstSuperWeapon(&super, CellStruct{7, 5});
		Check("defend: too far", computer.PreferredDefensiveCellStartTime == -5);

		// No base centre: the spawn cell is used for both.
		computer.BaseCenter = CellStruct{0, 0};
		computer.BaseSpawnCell = CellStruct{9, 9};
		computer.DefendAgainstSuperWeapon(&super, CellStruct{9, 10});
		Check("defend: the spawn cell", computer.PreferredDefensiveCell.X == 9
			&& computer.PreferredDefensiveCell.Y == 9 && computer.PreferredDefensiveCellStartTime == 400);

		// A probability of -1: the roll (0 .. 99) always exceeds it.
		SetSuperDefense(world.Rules, 256, -1);
		computer.PreferredDefensiveCellStartTime = -5;
		computer.DefendAgainstSuperWeapon(&super, CellStruct{9, 10});
		Check("defend: the roll fails", computer.PreferredDefensiveCellStartTime == -5);
	}
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	TestPower();
	TestCanFillTaskForce();
	TestFireSW();
	TestDefend();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
