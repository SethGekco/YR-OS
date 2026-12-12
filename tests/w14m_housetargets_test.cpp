// VERIFIES 0x50D170
// VERIFIES 0x509F60
// VERIFIES 0x50A150
// VERIFIES 0x50CBF0
// VERIFIES 0x509CD0
// VERIFIES 0x509E00
// VERIFIES 0x5098F0
//
// HouseClass: where the computer houses aim their superweapons (wave 14b,
// middle range). Expected values by hand from the pseudocode and the
// disassembly; the random picks are replayed on a copy of Scenario's
// Randomizer. A superweapon fired goes through HouseClass::Fire_SW and
// SuperClass::ClickFire to SuperClass::Launch (0x6CC390, converted in wave
// 15a), seen by its effects (w15a_launchprobe.h): a weapon ClickFire
// launched is no longer ready (Spent), and its kind leaves a mark at the
// cell. The weapon of the single-weapon tests is a psychic dominator (kind
// 7) unless a test says otherwise: its launch leaves one radar event (kind
// 13) at the cell and touches nobody (the rules here have no dominator
// animations, so PsyDom::Start returns at once); the house functions do
// not read the kind.
#include "w10a_world.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"
#include "w15a_launchprobe.h"

#include "buildingtype/buildingtypeclass.h"
#include "factory/factoryclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/alpha3.h"
#include "library/library.h"
#include "session/sessionclass.h"
#include "super/lightningstorm.h"
#include "super/psydom.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "team/teamclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

constexpr unsigned char ObjectFlags = static_cast<unsigned char>(AbstractFlag::Object);
constexpr unsigned char FootFlags = static_cast<unsigned char>(AbstractFlag::Techno)
	| static_cast<unsigned char>(AbstractFlag::Object) | static_cast<unsigned char>(AbstractFlag::Foot);

// Three houses lent to HouseClass's array: 0 the house asking, 1 its
// enemy, 2 its ally.
struct Houses
{
	Houses()
	{
		for (int i = 0; i < 3; ++i) {
			House[i].Type = &Country[i];
			House[i].ArrayIndex = i;
			Items[i] = &House[i];
		}
		House[0].Allies = 1u << 2;
		SavedItems = HouseClass::ArrayItems;
		SavedCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = Items;
		HouseClass::ArrayCount = 3;
		HouseClass::CurrentPlayer = nullptr;
	}
	~Houses()
	{
		HouseClass::ArrayItems = SavedItems;
		HouseClass::ArrayCount = SavedCount;
		for (HouseClass & house : House) {
			house.Supers.Clear();
		}
	}
	HouseTypeClass Country[3];
	HouseClass House[3];
	HouseClass * Items[3];
	HouseClass ** SavedItems;
	int SavedCount;
};

// The radar events since `radar` was made: `count` of them, the last one at
// (x, y).
bool LastAt(W15aLaunch::Radar const & radar, std::size_t count, int x, int y)
{
	std::vector<CellStruct> const cells = radar.Cells();
	return cells.size() == count && cells.back().X == x && cells.back().Y == y;
}

std::size_t Launches(W15aLaunch::Radar const & radar)
{
	return radar.Cells().size();
}

void Charge(SuperClass & super)
{
	super.IsPresent = true;
	super.IsReady = true;
	super.RechargeTimer.StartTime = 0;
	super.RechargeTimer.TimeLeft = 0;
}

// The house's two weapons, dominators; the second is the one fired.
struct Weapons
{
	explicit Weapons(HouseClass & house)
	{
		for (int i = 0; i < 2; ++i) {
			Type[i].RechargeTime = 900;
			Type[i].Type = 7;
			Super[i].Type = &Type[i];
			Super[i].Owner = &house;
			Super[i].CustomChargeTime = -1;
			house.Supers.AddItem(&Super[i]);
		}
	}
	SuperWeaponTypeClass Type[2];
	// Value-initialized: the default constructor leaves the fields (such as
	// Animation, which SuperClass::StopPreclickAnim reads) as they are.
	SuperClass Super[2]{};
};

template<class T>
T & Place(T & object, HouseClass * owner, int x, int y, unsigned char flags = FootFlags)
{
	object.Owner = owner;
	object.Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
	object.AbstractFlags = flags;
	object.IsOnMap = true;
	object.IsAlive = true;
	object.InLimbo = false;
	object.NextObject = nullptr;
	return object;
}

// Links the objects into a cell's list (the bridge's with `alt`).
void Chain(int x, int y, std::initializer_list<ObjectClass *> objects, bool alt = false)
{
	ObjectClass * previous = nullptr;
	for (ObjectClass * object : objects) {
		if (previous == nullptr) {
			(alt ? world.At(x, y).AltObject : world.At(x, y).FirstObject) = object;
		} else {
			previous->NextObject = object;
		}
		object->NextObject = nullptr;
		previous = object;
	}
}

// --- 0x50D170 ---------------------------------------------------------------

struct Leader : FakeUnit
{
	AbstractClass * GreatestThreat(unsigned threat, CoordStruct * coords, bool onlyTargetHouseEnemy) override
	{
		++Asked;
		Threat = threat;
		Coords = *coords;
		OnlyEnemy = onlyTargetHouseEnemy;
		return Answer;
	}
	int Asked = 0;
	unsigned Threat = 0;
	CoordStruct Coords{};
	bool OnlyEnemy = false;
	AbstractClass * Answer = nullptr;
};

void TestPickTargetByType()
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	static UnitTypeClass type;
	Leader foreignLeader;
	Leader leader;
	Leader secondLeader;
	for (Leader * one : {&foreignLeader, &leader, &secondLeader}) {
		one->Type = &type;
		one->NextTeamMember = nullptr;
	}
	leader.Location = CoordStruct{1000, 2000, 30};
	FakeObject target;
	target.Location = CoordStruct{-300, 700, 50};
	leader.Answer = &target;

	CellStruct result{5, 5};
	Check("by type: no team, the zero cell", house.PickTargetByType(&result, 2) == &result
		&& result.X == 0 && result.Y == 0);

	TeamClass foreign;
	foreign.Owner = &houses.House[1];
	foreign.FirstUnit = &foreignLeader;
	TeamClass team;
	team.Owner = &house;
	team.FirstUnit = &leader;
	TeamClass second;
	second.Owner = &house;
	second.FirstUnit = &secondLeader;
	int const before = TeamClass::Array.Count;
	TeamClass::Array.AddItem(&foreign);
	TeamClass::Array.AddItem(&team);
	TeamClass::Array.AddItem(&second);

	result = CellStruct{5, 5};
	Check("by type: the result returned", house.PickTargetByType(&result, 2) == &result);
	Check("by type: the first team of the house's leader asked", leader.Asked == 1 && secondLeader.Asked == 0
		&& foreignLeader.Asked == 0);
	Check("by type: quarry 2 is threat 0x20, enemies only, from where it stands", leader.Threat == 0x20
		&& leader.OnlyEnemy && leader.Coords.X == 1000 && leader.Coords.Y == 2000 && leader.Coords.Z == 30);
	// -300 / 256 toward zero is -1 (a floor would give -2).
	Check("by type: the target's cell", result.X == -1 && result.Y == 2);

	leader.Answer = nullptr;
	house.PickTargetByType(&result, 9);
	Check("by type: no threat, the zero cell", result.X == 0 && result.Y == 0 && leader.Threat == 0x800);

	// The empty team: the executable asks a null leader (a fault); only
	// the fix answers the zero cell (FIX HouseTargetNoLeader).
	if constexpr (Fixes::Enabled) {
		team.FirstUnit = nullptr;
		result = CellStruct{5, 5};
		house.PickTargetByType(&result, 2);
		Check("by type: an empty team, the zero cell", result.X == 0 && result.Y == 0 && secondLeader.Asked == 0);
	}

	while (TeamClass::Array.Count > before) {
		TeamClass::Array.RemoveItem(TeamClass::Array.Count - 1);
	}
}

// --- 0x509F60 ---------------------------------------------------------------

void TestGenMutator()
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	HouseClass * const enemy = &houses.House[1];
	HouseClass * const ally = &houses.House[2];
	Weapons weapons(house);
	W15aLaunch::Anims anims;
	W15aLaunch::Radar radar;

	FakeInfantry soldier, second, limbo;
	FakeInfantry e1, e2, e3, e4, e5, e6, n1, a1;
	FakeInfantry t1, t2, t3, t4, b1, l1, l2, l3, l4, l5;
	FakeUnit vehicle;
	vehicle.Owner = enemy;

	// The soldier at (8, 8): the ten cells are offsets 0..9 of the spread
	// table; offset 9 is (-1, -2), offset 10 (0, -2) is not looked at.
	Place(soldier, &house, 8, 8);
	Chain(8, 8, {&soldier});
	Chain(7, 6, {&Place(e1, enemy, 7, 6)});  // offset 9: counts
	Chain(8, 6, {&Place(e2, enemy, 8, 6)});  // offset 10: not looked at
	// Offset 1 (1, -1): an enemy and a houseless one count; the ally and
	// the enemy in the air do not.
	Place(e4, enemy, 9, 7).Height = 300;
	Chain(9, 7, {&Place(a1, ally, 9, 7), &Place(e3, enemy, 9, 7), &e4, &Place(n1, nullptr, 9, 7)});
	// Offset 4 (-1, 0): the walk stops at the first object that is not
	// infantry.
	Chain(7, 8, {&Place(e5, enemy, 7, 8), &vehicle, &Place(e6, enemy, 7, 8)});
	// Four: e1, e3, n1, e5.

	// The second at (3, 12) also counts four (the enemies after it in its
	// cell); the soldier, looked at first, keeps the tie.
	Place(second, &house, 3, 12);
	Chain(3, 12, {&second, &Place(t1, enemy, 3, 12), &Place(t2, enemy, 3, 12), &Place(t3, enemy, 3, 12),
		&Place(t4, enemy, 3, 12)});
	// One in limbo with five enemies about it is passed over.
	Place(limbo, &house, 12, 3).InLimbo = true;
	Chain(12, 3, {&limbo, &Place(l1, enemy, 12, 3), &Place(l2, enemy, 12, 3), &Place(l3, enemy, 12, 3),
		&Place(l4, enemy, 12, 3), &Place(l5, enemy, 12, 3)});

	InfantryClass * items[] = {&second, &limbo, &soldier};
	LentArray<InfantryClass *> lent(InfantryClass::Array, items, 3);
	// CellClass::GetInfantry finds nothing outside a game.
	auto mutate = [&] {
		Charge(weapons.Super[1]);
		Game::IsActive = true;
		house.Fire_GenMutator(&weapons.Super[1]);
		Game::IsActive = false;
	};

	mutate();
	Check("mutator: fired once, the weapon's index", Launches(radar) == 1 && W15aLaunch::Spent(weapons.Super[1]));
	Check("mutator: at the soldier's cell (an earlier tie wins)", LastAt(radar, 1, 8, 8));

	// A fifth enemy at offset 2 (0, -1) of the second: it wins.
	FakeInfantry t5;
	Chain(3, 11, {&Place(t5, enemy, 3, 11)});
	mutate();
	Check("mutator: the most enemies", LastAt(radar, 2, 3, 12));
	world.At(3, 11).FirstObject = nullptr;

	// A preferred target cell: nothing.
	house.PreferredTargetCell = CellStruct{2, 2};
	mutate();
	Check("mutator: a preferred cell, nothing", Launches(radar) == 2 && weapons.Super[1].IsReady);
	house.PreferredTargetCell = CellStruct{0, 0};

	// On a bridge the soldier counts the bridge layer: one enemy there
	// loses to the second's four.
	soldier.OnBridge = true;
	FakeInfantry high;
	Chain(8, 7, {&Place(high, enemy, 8, 7)}, true);
	mutate();
	Check("mutator: the bridge layer", LastAt(radar, 3, 3, 12));
	soldier.OnBridge = false;
	world.At(8, 7).AltObject = nullptr;

	// The best cell outside the usable area (x + y must exceed 16 with the
	// view's Y at 6): nothing.
	RectangleStruct const view = MapClass::Instance.VisibleRect;
	MapClass::Instance.VisibleRect.Y = 6;
	mutate();
	Check("mutator: outside the usable area, nothing", Launches(radar) == 3);
	MapClass::Instance.VisibleRect = view;

	// Nobody to count: nothing.
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).FirstObject = nullptr;
		}
	}
	mutate();
	Check("mutator: no enemy, nothing", Launches(radar) == 3);
	world.Reset();
}

// --- 0x50A150 ---------------------------------------------------------------

void TestPsyDom()
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	HouseClass * const enemy = &houses.House[1];
	HouseClass * const ally = &houses.House[2];
	house.EnemyHouseIndex = 1;
	Weapons weapons(house);
	W15aLaunch::Anims anims;
	W15aLaunch::Radar radar;
	static UnitTypeClass tank;
	static UnitTypeClass immune;
	immune.ImmuneToPsionics = true;

	FakeUnit centre, g1, g2, g3, g4, g5, g6, g7, g8, a2;
	for (FakeUnit * unit : {&centre, &g1, &g2, &g3, &g4, &g5, &g6, &g7, &g8, &a2}) {
		unit->Type = &tank;
	}
	FakeObject wall(AbstractType::Overlay, enemy);
	FakeObject post(AbstractType::Terrain, enemy);

	// The centre at (8, 8): 38 cells, offsets 0..37; offset 37 is
	// (-1, -4), offset 38 (0, -4) is not looked at.
	Place(centre, &house, 8, 8);
	Chain(8, 8, {&centre});
	Chain(9, 11, {&Place(g1, enemy, 9, 11)}); // offset 36 (1, 3): counts
	Chain(7, 4, {&Place(g2, enemy, 7, 4)});   // offset 37: counts
	Chain(8, 4, {&Place(g3, enemy, 8, 4)});   // offset 38: not looked at
	// Offset 5 (1, 0): the walk stops at an object without the Foot flag.
	wall.AbstractFlags = ObjectFlags;
	Chain(9, 8, {&Place(g4, enemy, 9, 8), &wall, &Place(g5, enemy, 9, 8)});
	// Offset 6 (-1, 1): immune to psionics, in the air, an ally: none.
	Place(g6, enemy, 7, 9).Type = &immune;
	Place(g7, enemy, 7, 9).Height = 300;
	Chain(7, 9, {&g6, &g7, &Place(a2, ally, 7, 9)});
	// Offset 7 (0, 1): a list that starts with no foot is not walked.
	post.AbstractFlags = ObjectFlags;
	Chain(8, 9, {&post, &Place(g8, enemy, 8, 9)});
	// Three: g1, g2, g4.

	FootClass * items[] = {&centre};
	LentArray<FootClass *> lent(FootClass::Array, items, 1);

	Charge(weapons.Super[1]);
	house.Fire_PsyDom(&weapons.Super[1]);
	Check("dominator: fired at the centre", LastAt(radar, 1, 8, 8) && W15aLaunch::Spent(weapons.Super[1]));

	// One under way: nothing.
	unsigned const status = PsyDom::Status;
	PsyDom::Status = 1;
	Charge(weapons.Super[1]);
	house.Fire_PsyDom(&weapons.Super[1]);
	Check("dominator: one under way, nothing", Launches(radar) == 1);
	PsyDom::Status = status;

	// No enemy: nothing.
	house.EnemyHouseIndex = -1;
	house.Fire_PsyDom(&weapons.Super[1]);
	Check("dominator: no enemy, nothing", Launches(radar) == 1);
	house.EnemyHouseIndex = 1;

	// Nobody that may be dominated: nothing.
	for (FakeUnit * unit : {&g1, &g2, &g4}) {
		unit->Type = &immune;
	}
	house.Fire_PsyDom(&weapons.Super[1]);
	Check("dominator: none to take, nothing", Launches(radar) == 1);
	world.Reset();
}

// --- 0x50CBF0 ---------------------------------------------------------------

void FillIonValues(RulesClass & rules)
{
	DynamicVectorClass<int> * const vectors[] = {&rules.AIIonCannonConYardValue, &rules.AIIonCannonWarFactoryValue,
		&rules.AIIonCannonPowerValue, &rules.AIIonCannonTechCenterValue, &rules.AIIonCannonEngineerValue,
		&rules.AIIonCannonThiefValue, &rules.AIIonCannonHarvesterValue, &rules.AIIonCannonMCVValue,
		&rules.AIIonCannonAPCValue, &rules.AIIonCannonBaseDefenseValue, &rules.AIIonCannonPlugValue,
		&rules.AIIonCannonHelipadValue, &rules.AIIonCannonTempleValue};
	// ConYard 10/11/12, WarFactory 20/21/22, ... (ten per kind, one per
	// difficulty).
	int base = 10;
	for (DynamicVectorClass<int> * vector : vectors) {
		vector->Clear();
		for (int difficulty = 0; difficulty < 3; ++difficulty) {
			vector->AddItem(base + difficulty);
		}
		base += 10;
	}
}

CellStruct Pick(HouseClass const & house)
{
	CellStruct result{-7, -7};
	CellStruct * const answer = house.PickIonCannonTarget(&result);
	Check("ion: the result returned", answer == &result);
	return result;
}

bool Is(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

void TestIonCannon()
{
	world.Reset();
	FillIonValues(world.Rules);
	Houses houses;
	HouseClass & house = houses.House[0];
	HouseClass * const enemy = &houses.House[1];
	house.EnemyHouseIndex = 1;
	house.AIDifficulty = 1; // the values read are base + 1

	static UnitTypeClass plain;
	static UnitTypeClass harvester;
	harvester.Harvester = true; // 71
	static UnitTypeClass mcv;
	static BuildingTypeClass yard;
	yard.Factory = AbstractType::BuildingType; // 11
	mcv.DeploysInto = &yard; // 81
	world.Rules.BuildConst.Clear();
	world.Rules.BuildConst.AddItem(&yard);
	static UnitTypeClass apc;
	apc.Passengers = 5; // 91
	static InfantryTypeClass engineer;
	engineer.Engineer = true; // 51
	static InfantryTypeClass thief;
	thief.VehicleThief = true; // 61

	FakeUnit p1, p2, h1, h2, m1, a1, mine;
	FakeInfantry i1, i2;
	for (FakeUnit * unit : {&p1, &p2, &h1, &h2, &m1, &a1, &mine}) {
		unit->Type = &plain;
	}
	Place(p1, enemy, 3, 3);
	Place(p2, enemy, 12, 12);
	Place(h1, enemy, 5, 6).Type = &harvester;
	Place(h2, enemy, 10, 4).Type = &harvester;
	Place(m1, enemy, 6, 2).Type = &mcv;
	Place(a1, enemy, 2, 9).Type = &apc;
	Place(mine, &house, 9, 9).Type = &harvester;
	Place(i1, enemy, 7, 7).Type = &engineer;
	Place(i2, enemy, 4, 11).Type = &thief;
	LentLocomotor lent(p1, p2, h1, h2, m1, a1, mine, i1, i2); // the pick asks their layers

	auto run = [&](std::initializer_list<TechnoClass *> list) {
		static TechnoClass * items[16];
		int count = 0;
		for (TechnoClass * techno : list) {
			items[count++] = techno;
		}
		LentArray<TechnoClass *> lent(TechnoClass::Array, items, count);
		return Pick(house);
	};

	// The highest value wins.
	Check("ion: the APC (91) over the MCV (81), harvester (71), thief (61), engineer (51), plain (2)",
		Is(run({&p1, &h1, &m1, &a1, &i1, &i2, &mine}), 2, 9));
	Check("ion: the MCV (81) over the harvester (71)", Is(run({&p1, &h1, &m1, &i1}), 6, 2));
	Check("ion: the thief (61) over the engineer (51)", Is(run({&i1, &i2, &p1}), 4, 11));
	Check("ion: the engineer (51) over a plain unit (2)", Is(run({&p1, &i1}), 7, 7));
	Check("ion: the house's own harvester is not weighed", Is(run({&mine, &p2}), 12, 12));
	Check("ion: nothing, the zero cell", Is(run({&mine}), 0, 0));

	// Buildings (1x1, so where they stand): a temple (+0x154C, 131) over a
	// plug (+0x154D, 111), a plug over the APC (91), a plain building (4)
	// over a plain unit (2).
	{
		constexpr unsigned char TechnoFlags = static_cast<unsigned char>(AbstractFlag::Techno)
			| static_cast<unsigned char>(AbstractFlag::Object);
		static BuildingTypeClass shed;
		static BuildingTypeClass plug;
		plug.IsPlug = true;
		static BuildingTypeClass temple;
		temple.IsTemple = true;
		FakeBuilding b1, b2, b3;
		Place(b1, enemy, 3, 5, TechnoFlags).Type = &shed;
		Place(b2, enemy, 5, 3, TechnoFlags).Type = &plug;
		Place(b3, enemy, 8, 2, TechnoFlags).Type = &temple;
		Check("ion: the temple (131) over the plug (111)", Is(run({&b1, &b2, &b3, &a1}), 8, 2));
		Check("ion: the plug (111) over the APC (91)", Is(run({&a1, &b2, &b1}), 5, 3));
		Check("ion: a plain building (4) over a plain unit (2)", Is(run({&p1, &b1}), 3, 5));
	}

	// A tie: a random one of the list, in the array's order.
	{
		Randomizer replay = world.Scenario.Random;
		int const k = replay.RandomRanged(0, 1);
		CellStruct const got = run({&h1, &p1, &h2});
		Check("ion: a tie drawn at random", k == 0 ? Is(got, 5, 6) : Is(got, 10, 4));
		Check("ion: one draw", replay.Random() == world.Scenario.Random.Random());
	}

	// Cloaked: worth a draw of 0 .. best + 10 (here 71 + 10), of any house.
	{
		Randomizer replay = world.Scenario.Random;
		int const own = replay.RandomRanged(0, 10); // the house's own, cloaked, before any value
		int const value = replay.RandomRanged(0, 81);
		int const pick = value == 71 ? replay.RandomRanged(0, 1) : replay.RandomRanged(0, 0);
		(void)own;
		mine.CloakState = 2;
		p1.CloakState = 2;
		CellStruct const got = run({&mine, &h1, &p1});
		bool const expected = value > 71 ? Is(got, 3, 3) : value == 71 ? (pick == 0 ? Is(got, 5, 6) : Is(got, 3, 3))
											   : Is(got, 5, 6);
		Check("ion: cloaked, worth a draw", expected);
		Check("ion: three draws", replay.Random() == world.Scenario.Random.Random());
		mine.CloakState = 0;
		p1.CloakState = 0;
	}

	// Outside the usable area (x + y must exceed 16 with the view's Y at
	// 6) a techno is worth 0; while the best is 0 it still joins.
	{
		RectangleStruct const view = MapClass::Instance.VisibleRect;
		MapClass::Instance.VisibleRect.Y = 6;
		Check("ion: outside the area, worth 0", Is(run({&h1, &p2}), 12, 12));
		Check("ion: outside the area, alone, still answered", Is(run({&h1}), 5, 6));
		MapClass::Instance.VisibleRect = view;
	}

	// Eligible: on the ground, alive, out of limbo; or, for the hard
	// difficulty, in a factory making it.
	h1.InLimbo = true;
	Check("ion: in limbo, not eligible", Is(run({&h1, &p2}), 12, 12));
	h1.InLimbo = false;
	h1.IsAlive = false;
	Check("ion: dead, not eligible", Is(run({&h1, &p2}), 12, 12));
	h1.IsAlive = true;
	h1.InLimbo = true;
	{
		FactoryClass factory;
		factory.Object = &h1;
		factory.Production.Rate = 0;
		FactoryClass * factories[] = {&factory};
		LentArray<FactoryClass *> lentFactories(FactoryClass::Array, factories, 1);
		house.AIDifficulty = 0; // values base + 0
		Check("ion: hard, a factory at rate 0, not eligible", Is(run({&h1, &p2}), 12, 12));
		factory.Production.Rate = 3;
		Check("ion: hard, in production, eligible (70)", Is(run({&h1, &p2}), 5, 6));
		factory.IsSuspended = true;
		Check("ion: hard, suspended, not eligible", Is(run({&h1, &p2}), 12, 12));
		factory.IsSuspended = false;
		house.AIDifficulty = 1;
		Check("ion: normal, the factory not asked", Is(run({&h1, &p2}), 12, 12));
		factory.Object = nullptr;
	}
	h1.InLimbo = false;

	// No enemy (index -1): the executable reads the word before the array
	// (garbage); only the fix answers the zero cell (FIX
	// HouseIonTargetEnemyBound).
	if constexpr (Fixes::Enabled) {
		house.EnemyHouseIndex = -1;
		Check("ion: no enemy, the zero cell", Is(run({&h1, &p2}), 0, 0));
		house.EnemyHouseIndex = 1;
	}
	world.Rules.BuildConst.Clear();
}

// --- 0x509CD0, 0x509E00, 0x5098F0 -------------------------------------------

bool Same(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

void TestParaDrop()
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	HouseClass & enemy = houses.House[1];
	Weapons weapons(house);
	W15aLaunch::Anims anims;
	W15aLaunch::Fleet fleet(world.Rules);
	weapons.Type[1].Type = 5; // the paradrop: one PDPLANE with the trooper list of one kind
	// The last aircraft asked for, the `count`th, for the house at (x, y).
	auto dropped = [&house](std::size_t count, int x, int y) {
		std::vector<W15aLaunch::Sent> const & planes = W15aLaunch::Planes();
		if (planes.size() != count) {
			return false;
		}
		CellClass const * const cell = static_cast<CellClass const *>(planes.back().Target);
		return std::strcmp(planes.back().Type, "PDPLANE") == 0 && planes.back().House == &house && cell != nullptr
			&& cell->MapCoords.X == x && cell->MapCoords.Y == y;
	};
	auto drop = [&] {
		Charge(weapons.Super[1]);
		house.Fire_ParaDrop(&weapons.Super[1]);
	};
	house.PreferredTargetCell = CellStruct{4, 9};
	drop();
	Check("paradrop: at the preferred cell", dropped(1, 4, 9) && W15aLaunch::Spent(weapons.Super[1]));
	// Type 2 and no team: the zero cell, nothing.
	house.PreferredTargetCell = CellStruct{0, 0};
	house.PreferredTargetType = 2;
	drop();
	Check("paradrop: no target of the type, nothing", W15aLaunch::Planes().size() == 1);

	// Type 1: a 5 x 5 place near the enemy's base, two cells on. The
	// expected cells are NearByLocation's for the same arguments, asked
	// here directly.
	auto nearBy = [](int x, int y) {
		CellStruct found;
		CellStruct const base{static_cast<short>(x), static_cast<short>(y)};
		MapClass::Instance.NearByLocation(found, base, 0, -1, static_cast<MovementZone>(0), false, 5, 5, false,
			false, false, true, CellStruct{0, 0}, false, false);
		return CellStruct{static_cast<short>(found.X + 2), static_cast<short>(found.Y + 2)};
	};
	house.PreferredTargetType = 1;
	house.EnemyHouseIndex = 1;
	enemy.BaseCenter = CellStruct{7, 7};
	enemy.BaseSpawnCell = CellStruct{3, 9};
	house.BaseCenter = CellStruct{9, 4};
	// In this small world (its legal cells a narrow diagonal band) there is
	// no free 5 x 5 place: NearByLocation answers the zero cell and the
	// drop goes to (2, 2) whichever base is asked about. The choice of
	// the base is read from the disassembly, not pinned here.
	CellStruct expected = nearBy(7, 7);
	Check("paradrop: no 5 x 5 place here", Same(expected, 2, 2));
	drop();
	Check("paradrop: near the enemy's base centre", dropped(2, expected.X, expected.Y));
	enemy.BaseCenter = CellStruct{0, 0};
	expected = nearBy(3, 9);
	drop();
	Check("paradrop: no base centre, near the spawn cell", dropped(3, expected.X, expected.Y));
	house.EnemyHouseIndex = -1;
	expected = nearBy(9, 4);
	drop();
	Check("paradrop: no enemy, near the house's own base", dropped(4, expected.X, expected.Y));
}

void TestLightningStorm()
{
	world.Reset();
	FillIonValues(world.Rules);
	Houses houses;
	HouseClass & house = houses.House[0];
	HouseClass * const enemy = &houses.House[1];
	Weapons weapons(house);
	W15aLaunch::Anims anims;
	W15aLaunch::Storm guard;
	weapons.Type[1].Type = 2; // the lightning storm: booked at the cell (the rules' deferment)
	auto booked = [&house](int x, int y) {
		return W15aLaunch::Storm::At(x, y, &house);
	};
	auto none = [] {
		return W15aLaunch::Storm::At(-9, -9, nullptr);
	};
	// Each storm is called with none booked (Active as the test set it).
	auto storm = [&] {
		bool const active = LightningStorm::Active;
		W15aLaunch::Storm::Reset();
		LightningStorm::Active = active;
		Charge(weapons.Super[1]);
		house.Fire_LightningStorm(&weapons.Super[1]);
	};
	house.PreferredTargetCell = CellStruct{4, 9};
	storm();
	Check("storm: no enemy, nothing", none());
	house.EnemyHouseIndex = 1;
	LightningStorm::Active = true;
	storm();
	Check("storm: one under way, nothing", none());
	LightningStorm::Active = false;
	storm();
	Check("storm: at the preferred cell", booked(4, 9) && W15aLaunch::Spent(weapons.Super[1]));
	// Type 1: PickIonCannonTarget, here the one enemy unit.
	house.PreferredTargetCell = CellStruct{0, 0};
	house.PreferredTargetType = 1;
	storm();
	Check("storm: type 1, no techno, nothing", none());
	static UnitTypeClass plain;
	FakeUnit unit;
	unit.Type = &plain;
	Place(unit, enemy, 5, 6);
	LentLocomotor unitLegs(unit); // the pick asks its layer
	TechnoClass * items[] = {&unit};
	{
		LentArray<TechnoClass *> lent(TechnoClass::Array, items, 1);
		storm();
	}
	Check("storm: type 1, the ion cannon's pick", booked(5, 6));
	// Type 2, no team: nothing.
	house.PreferredTargetType = 2;
	storm();
	Check("storm: type 2, no team, nothing", none());
}

void TestTryFire()
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	// Types: nuke, iron curtain, storm, paradrop, spy plane, dominator,
	// mutator, force shield, psychic reveal, chronosphere.
	int const kinds[] = {0, 1, 2, 5, 8, 7, 9, 10, 11, 3};
	constexpr int Count = 10;
	SuperWeaponTypeClass types[Count];
	SuperClass supers[Count]{};
	for (int i = 0; i < Count; ++i) {
		types[i].RechargeTime = 900;
		types[i].Type = kinds[i];
		supers[i].Type = &types[i];
		supers[i].Owner = &house;
		supers[i].CustomChargeTime = -1;
		house.Supers.AddItem(&supers[i]);
		if (i == 4) {
			house.Supers.AddItem(nullptr); // passed over
		}
	}
	// What each kind's launch leaves (w15a_launchprobe.h): the nuke a silo
	// told to fire at the house's NukeTarget; the storm a booked storm; the
	// paradrop and the spy plane the PDPLANE and SPYP asked for (one each:
	// one kind of trooper in the lists); the force shield its sound's place;
	// the curtain, the dominator and the mutator a radar event; the
	// chronosphere its ChronoMapCoords. The psychic reveal reveals for the
	// player at this computer only (none here): it is seen as launched
	// (Spent) only. Which weapons were launched is the set no longer ready;
	// the order they went in is not seen.
	W15aLaunch::Anims anims;
	W15aLaunch::Storm guard;
	W15aLaunch::Fleet fleet(world.Rules);
	W15aLaunch::Radar radar;
	for (int i = 0; i < Count; ++i) {
		types[i].ArrayIndex = i;
	}
	types[7].StartSound = -1;
	W15aLaunch::Silo silo(house, 0); // the nuke's (types[0])
	auto prepare = [&] {
		W15aLaunch::Storm::Reset();
		W15aLaunch::Planes().clear();
		radar.Clear();
		house.NukeTarget = CellStruct{-9, -9};
		silo.Building.FiringSWType = -1;
		supers[7].SpecialSoundLocation = CoordStruct{-9, -9, -9};
		supers[9].ChronoMapCoords = CellStruct{-9, -9};
		for (SuperClass & super : supers) {
			Charge(super);
		}
	};
	auto run = [&] {
		prepare();
		house.AI_TryFireSW();
	};
	// The places in `supers` of the weapons launched, as a mask.
	auto spent = [&] {
		unsigned mask = 0;
		for (int i = 0; i < Count; ++i) {
			if (W15aLaunch::Spent(supers[i])) {
				mask |= 1u << i;
			}
		}
		return mask;
	};
	auto nukeAt = [&](int x, int y) {
		return Same(house.NukeTarget, x, y) && silo.Building.FiringSWType == 0;
	};
	auto stormAt = [&](int x, int y) {
		return W15aLaunch::Storm::At(x, y, &house);
	};
	auto planeAt = [&](char const * id, int x, int y) {
		return W15aLaunch::Fleet::SentTo(id, x, y, &house) == 1;
	};
	auto shieldAt = [&](int x, int y) {
		return supers[7].SpecialSoundLocation.X == x * 256 + 128 && supers[7].SpecialSoundLocation.Y == y * 256 + 128;
	};
	// The nuke, the storm, the two drops and the reveal (places 0, 2, 3, 4,
	// 8), with the force shield (7).
	unsigned const Five = 1u << 0 | 1u << 2 | 1u << 3 | 1u << 4 | 1u << 8;
	unsigned const Six = Five | 1u << 7;
	house.EnemyHouseIndex = 1;
	house.PreferredTargetCell = CellStruct{4, 9};
	house.PreferredDefensiveCell2 = CellStruct{6, 6};
	house.PreferredDefensiveCell = CellStruct{5, 5};
	run();
	// The dominator and the mutator do nothing at a preferred cell; the
	// iron curtain and the chronosphere are not fired.
	Check("try: six fired", spent() == Six && radar.Cells().empty() && Same(supers[9].ChronoMapCoords, -9, -9));
	Check("try: the nuke, storm and drops at the preferred cell", nukeAt(4, 9) && stormAt(4, 9)
		&& planeAt("PDPLANE", 4, 9) && planeAt("SPYP", 4, 9) && W15aLaunch::Planes().size() == 2);
	Check("try: the force shield at the second defensive cell", shieldAt(6, 6));

	// The force shield: the first defensive cell while it is fresh.
	house.PreferredDefensiveCell2 = CellStruct{0, 0};
	house.PreferredDefensiveCellStartTime = 100 - 25 + 1; // AISuperDefenseFrames 25, frame 100
	run();
	Check("try: force shield at a fresh defensive cell", shieldAt(5, 5) && spent() == Six);
	house.PreferredDefensiveCellStartTime = 100 - 25;
	run();
	Check("try: a stale defensive cell, no force shield", spent() == Five && supers[7].SpecialSoundLocation.X == -9);
	house.PreferredDefensiveCellStartTime = 100;
	house.PreferredDefensiveCell = CellStruct{0, 0};
	run();
	Check("try: no defensive cell, no force shield", spent() == Five);

	// No enemy: the nuke and the storm wait; the drops still go.
	house.EnemyHouseIndex = -1;
	run();
	Check("try: no enemy, the drops only", spent() == (1u << 3 | 1u << 4 | 1u << 8) && planeAt("PDPLANE", 4, 9)
		&& planeAt("SPYP", 4, 9) && Same(house.NukeTarget, -9, -9) && W15aLaunch::Storm::At(-9, -9, nullptr));
	house.EnemyHouseIndex = 1;

	// A weapon not ready is passed over.
	prepare();
	supers[0].IsReady = false;
	house.AI_TryFireSW();
	Check("try: not ready, not fired", (spent() & ~1u) == (Five & ~1u) && Same(house.NukeTarget, -9, -9));

	// A human's house: nothing. In a campaign the player's control counts
	// too; in a skirmish only IsHumanPlayer.
	int const mode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Campaign);
	house.IsHumanPlayer = true;
	run();
	Check("try: a human's house, nothing", spent() == 0 && Same(house.NukeTarget, -9, -9));
	house.IsHumanPlayer = false;
	house.IsInPlayerControl = true;
	run();
	Check("try: the player's house in a campaign, nothing", spent() == 0);
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Skirmish);
	run();
	Check("try: the player's control alone in a skirmish fires", spent() == Five && nukeAt(4, 9));
	SessionClass::Instance.GameMode = mode;
	house.IsInPlayerControl = false;
	house.Supers.Clear();
}

// Library Alpha 3 (RockPatch 1.06): the AI fires a clone (gamemd's kind
// none, -1: never) as it fires the kind its AITargetingType less one
// names (1 by default, the nuclear missile's way); before series 3,
// never.
void TestTryFireClones()
{
	world.Reset();
	Houses houses;
	HouseClass & house = houses.House[0];
	W15aLaunch::Anims anims;
	W15aLaunch::Fleet fleet(world.Rules);
	SuperWeaponTypeClass & type = *new SuperWeaponTypeClass;
	type.RechargeTime = 900;
	type.Type = -1;
	type.StartSound = -1;
	std::strcpy(type.ID, "W14MSPY");
	SuperClass super{};
	super.Type = &type;
	super.Owner = &house;
	super.CustomChargeTime = -1;
	house.Supers.AddItem(&super);
	house.EnemyHouseIndex = 1;
	house.PreferredTargetCell = CellStruct{4, 9};
	auto fire = [&](char const * targeting, Library::Id library) {
		Library::Clear();
		Library::Select(library);
		CCINIClass ini;
		ini.WriteString("W14MSPY", "Type", "NewSpyPlane");
		if (targeting != nullptr) {
			ini.WriteString("W14MSPY", "AITargetingType", targeting);
		}
		Library::Read_Super_Weapon_Type(&type, &ini);
		W15aLaunch::Planes().clear();
		Charge(super);
		house.AI_TryFireSW();
		return W15aLaunch::Spent(super) ? W15aLaunch::Fleet::SentTo("SPYP", 4, 9, &house) : -1;
	};
	// The Allied list (one trooper): one plane.
	Check("try clone: the nuke's way by default", fire(nullptr, Library::Id::Alpha3) == 1
		&& Library::Alpha3::AI_Kind(&type) == 0);
	Check("try clone: AITargetingType=6, the paradrop's way", fire("6", Library::Id::Alpha3) == 1
		&& Library::Alpha3::AI_Kind(&type) == 5);
	fire("8", Library::Id::Alpha3);
	Check("try clone: AITargetingType=8, the dominator's way", Library::Alpha3::AI_Kind(&type) == 7);
	fire("10", Library::Id::Alpha3);
	Check("try clone: AITargetingType=10, the mutator's way", Library::Alpha3::AI_Kind(&type) == 9);
	// The numbers the help does not list: the switch's own cases (9, the
	// spy plane's: the paradrop's way), nothing for a kind it does not fire
	// (2, the iron curtain), never outside 1 to 13.
	Check("try clone: AITargetingType=9, the spy plane's (paradrop's) way", fire("9", Library::Id::Alpha3) == 1
		&& Library::Alpha3::AI_Kind(&type) == 8);
	Check("try clone: AITargetingType=2, the iron curtain's: nothing", fire("2", Library::Id::Alpha3) == -1
		&& Library::Alpha3::AI_Kind(&type) == 1);
	Check("try clone: AITargetingType=14, never", fire("14", Library::Id::Alpha3) == -1
		&& Library::Alpha3::AI_Kind(&type) == -1);
	// No enemy: the nuke's way waits, the paradrop's goes.
	house.EnemyHouseIndex = -1;
	Check("try clone: no enemy, the nuke's way waits", fire(nullptr, Library::Id::Alpha3) == -1);
	Check("try clone: no enemy, the paradrop's way goes", fire("6", Library::Id::Alpha3) == 1);
	house.EnemyHouseIndex = 1;
	// Alpha 2's nuke clone in series 2: never (in series 3 the AI fires
	// it, the default way).
	{
		Library::Clear();
		Library::Select(Library::Id::Alpha2);
		CCINIClass ini;
		ini.WriteString("W14MSPY", "Type", "NewNuke");
		Library::Read_Super_Weapon_Type(&type, &ini);
		Check("try clone: alpha2's nuke clone, series 2: never", Library::Alpha3::AI_Kind(&type) == -1);
		Library::Clear();
		Library::Select(Library::Id::Alpha3);
		Library::Read_Super_Weapon_Type(&type, &ini);
		Check("try clone: alpha2's nuke clone, series 3: the nuke's way", Library::Alpha3::AI_Kind(&type) == 0
			&& !Library::Alpha3::Is_Clone(&type));
	}
	// Without the library the clone is none: never fired.
	Library::Clear();
	W15aLaunch::Planes().clear();
	Charge(super);
	house.AI_TryFireSW();
	Check("try clone: no library, never", !W15aLaunch::Spent(super) && W15aLaunch::Planes().empty());
	house.Supers.Clear();
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
	TestPickTargetByType();
	TestGenMutator();
	TestPsyDom();
	TestIonCannon();
	TestParaDrop();
	TestLightningStorm();
	TestTryFire();
	TestTryFireClones();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
