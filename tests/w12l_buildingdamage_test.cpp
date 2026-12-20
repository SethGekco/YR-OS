// VERIFIES 0x442230
// Expected values by hand from the disassembly: BuildingClass::ReceiveDamage
// on the wave 10a world. TechnoClass's body (0x701900, upper's, converted)
// runs as it is under it, and so do ObjectClass's (0x5F5390) and
// TechnoClass::BaseIsAttacked (0x708080): the damage is dealt to the
// building's Health and the answer (Unchanged, NowYellow at half Strength,
// NowRed at ConditionRed, NowDead at 0, PostMortem) comes from there.
// BaseIsAttacked returns before it recruits anyone for every attacker here
// (an ally, or a building type that is Insignificant); the owner's LATime and
// LAEnemy, set beside it, show the report. Destory (slot 315) is not
// converted; the fake records it, and so does Disappear (slot 55). The
// building's own answers that are not the subject (strange, foundation,
// power, weapon 0, reach, radio messages, UnInit) are the test's. The Sparky
// rolls come from seeds whose first RandomRanged(0, 9) gives the roll wanted
// (the converted generator, verified elsewhere).
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "bullettype/bullettypeclass.h"
#include "convert/colorscheme.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "object/pointerexpirednotification.h"
#include "particle/particlesystemclass.h"
#include "radar/radareventclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "trigger/destroyedobjects.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <vector>

using namespace W10a;

namespace {

World * world = nullptr;

bool Alive(AbstractClass const * object)
{
	DynamicVectorClass<AbstractClass *> const & listeners = PointerExpiredNotification::NotifyInvalidObject.Array;
	for (int i = 0; i < listeners.Count; ++i) {
		if (listeners.Items[i] == object) {
			return true;
		}
	}
	return false;
}

// Puts the object lists back as they were.
struct Lists
{
	int Technos = TechnoClass::Array.Count;
	int Anims = AnimClass::Array.Count;
	int Events = RadarEventClass::Array.Count;
	int Destroyed = DestroyedObjects.Count;
	~Lists()
	{
		while (AnimClass::Array.Count > Anims) {
			AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
			--AnimClass::Array.Count;
			if (Alive(anim)) {
				delete anim;
			}
		}
		DestroyedObjects.Count = Destroyed;
		TechnoClass::Array.Count = Technos;
		RadarEventClass::Array.Count = Events;
	}
};

// Three houses of indices 0 .. 2 lent to HouseClass's array; the first
// owns the building and is the player's.
struct Houses
{
	Houses()
	{
		for (int i = 0; i < 3; ++i) {
			House[i].Type = &Country[i];
			House[i].ArrayIndex = i;
			Items[i] = &House[i];
		}
		SavedItems = HouseClass::ArrayItems;
		SavedCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = Items;
		HouseClass::ArrayCount = 3;
		HouseClass::CurrentPlayer = &House[0];
		SessionClass::Instance.GameMode = 0;
	}
	~Houses()
	{
		HouseClass::CurrentPlayer = nullptr;
		HouseClass::ArrayItems = SavedItems;
		HouseClass::ArrayCount = SavedCount;
	}
	HouseTypeClass Country[3];
	HouseClass House[3];
	HouseClass * Items[3];
	HouseClass ** SavedItems;
	int SavedCount;
};

// The animation types: ALPHA and BETA for the damaged animations, FIRE0
// to FIRE2 for [AudioVisual] OnFire (one loop each).
AnimTypeClass * typeItems[5];

struct Types
{
	Types() : OldItems(AnimTypeClass::ArrayItems), OldCount(AnimTypeClass::ArrayCount)
	{
		static char const * const names[5] = {"ALPHA", "BETA", "FIRE0", "FIRE1", "FIRE2"};
		for (int i = 0; i < 5; ++i) {
			std::strcpy(Type[i].ID, names[i]);
			Type[i].End = 10;
			Type[i].LoopEnd = 8;
			Type[i].LoopCount = 1;
			Type[i].Rate = 3;
			typeItems[i] = &Type[i];
		}
		AnimTypeClass::ArrayItems = typeItems;
		AnimTypeClass::ArrayCount = 5;
		Fires[0] = &Type[2];
		Fires[1] = &Type[3];
		Fires[2] = &Type[4];
		DynamicVectorClass<AnimTypeClass *> & onFire = RulesClass::Instance->OnFire;
		OldFires = onFire.Items;
		OldFireCount = onFire.Count;
		onFire.Items = Fires;
		onFire.Count = 3;
	}
	~Types()
	{
		AnimTypeClass::ArrayItems = OldItems;
		AnimTypeClass::ArrayCount = OldCount;
		RulesClass::Instance->OnFire.Items = OldFires;
		RulesClass::Instance->OnFire.Count = OldFireCount;
	}
	AnimTypeClass Type[5];
	AnimTypeClass * Fires[3];
	AnimTypeClass ** OldItems;
	int OldCount;
	AnimTypeClass ** OldFires;
	int OldFireCount;
};

// A particle system that only holds its fields (Update and DrawIt are
// pure in ParticleSystemClass's header).
class Smoke : public Concrete<ParticleSystemClass>
{
public:
	void Update() override {}
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
};

// One foundation cell (1, 2) and the terminator.
CellStruct OneCell[2] = {{1, 2}, {0x7FFF, 0x7FFF}};

class Struck : public FakeBuilding
{
public:
	bool IsStrange() const override { return Strange; }
	CellStruct * GetFoundationData(bool includeBib) const override
	{
		FoundationAsked.push_back(includeBib);
		return OneCell;
	}
	bool IsPowerOnline() const override { return Powered; }
	bool IsCloseEnoughToAttack(AbstractClass * target) const override
	{
		ReachAsked.push_back(target);
		return InReach;
	}
	WeaponStruct * GetWeapon(int index) override
	{
		WeaponsAsked.push_back(index);
		return &Weapon;
	}
	RadioCommand SendCommand(RadioCommand command, TechnoClass * target) override
	{
		Sent.emplace_back(command, target);
		return RadioCommand::AnswerInvalid;
	}
	void UnInit() override { ++UnInits; }

	bool Strange = false;
	mutable std::vector<bool> FoundationAsked;
	bool Powered = true;
	bool InReach = false;
	mutable std::vector<AbstractClass *> ReachAsked;
	WeaponStruct Weapon{};
	std::vector<int> WeaponsAsked;
	std::vector<std::pair<RadioCommand, TechnoClass *>> Sent;
	int UnInits = 0;
};

void Stand(Struck & building, BuildingTypeClass & type, HouseClass & house)
{
	building.Type = &type;
	building.Owner = &house;
	building.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	building.Health = 100;
	building.IsAlive = true;
	building.InLimbo = false;
	building.BState = 0;
	building.Animation.Value = 0;
	building.OwnerCountryIndex = 7;
	type.Strength = 100;
	type.Shape = Foundation::_2x2;
	type.Insignificant = true;
	type.DamageSound = 0;
	// What TechnoClass's body reads: the armor (the owner's multiplier, 1.0
	// for a country, times the object's own), no retaliation of its own (the
	// building's answer is the subject), the health lines at half and a
	// quarter.
	building.ArmorMultiplier = 1.0;
	type.CanRetaliate = false;
	world->Rules.ConditionYellow = 0.5;
	world->Rules.ConditionRed = 0.25;
}

// One hit through BuildingClass's body on the building at `health`, alive
// and on the map; `left` gets the damage as TechnoClass's body left it.
DamageState Hit(Struck & building, int health, int amount, WarheadTypeClass * warhead, ObjectClass * attacker,
	bool ignoreDefenses = true, HouseClass * attackingHouse = nullptr, int * left = nullptr)
{
	building.Health = health;
	building.IsAlive = true;
	building.InLimbo = false;
	int damage = amount;
	DamageState const result
		= building.BuildingClass::ReceiveDamage(&damage, 0, warhead, attacker, ignoreDefenses, false, attackingHouse);
	if (left != nullptr) {
		*left = damage;
	}
	return result;
}

void Leave(Struck & building)
{
	building.DestroyNthAnim(BuildingAnimSlot::All);
	building.RadioLinks.Items = nullptr;
	building.RadioLinks.Capacity = 0;
	building.BunkerLinkedItem = nullptr;
	building.NaturalParticleSystem = nullptr;
	Retire(building);
}

// A seed whose first RandomRanged(0, max) is `roll`.
unsigned SeedFor(int roll, int max)
{
	for (unsigned seed = 1; seed < 100000; ++seed) {
		Randomizer random(seed);
		if (random.RandomRanged(0, max) == roll) {
			return seed;
		}
	}
	std::printf("no seed for roll %d\n", roll);
	std::abort();
}

void Test_Gates()
{
	world->Reset();
	Lists lists;
	Houses houses;
	Types types;
	static BuildingTypeClass type;
	Struck building;
	Stand(building, type, houses.House[0]);
	FakeUnit enemy;
	static UnitTypeClass enemyType;
	enemy.Type = &enemyType;
	enemy.Owner = &houses.House[1];
	static WarheadTypeClass warhead;
	// TechnoClass's body leaves an object alone when the attacker's house is
	// its ally (its own here) unless the warhead AffectsAllies.
	warhead.AffectsAllies = true;
	type.LeaveRubble = false;
	type.CrateBeneath = false;

	// Hitting itself: nothing, unless the type has DamageSelf.
	type.DamageSelf = false;
	Check("self: Unaffected", Hit(building, 100, 10, &warhead, &building) == DamageState::Unaffected);
	Check("self: nothing done", building.Health == 100 && houses.House[0].LAEnemy == -1 && building.FoundationAsked.empty());
	type.DamageSelf = true;
	Check("self, DamageSelf: dealt", Hit(building, 100, 10, &warhead, &building) == DamageState::Unchanged
		&& building.Health == 90);
	Check("self, DamageSelf: reported, its own house", houses.House[0].LAEnemy == 0);
	type.DamageSelf = false;

	// TechnoClass's body deals the damage; the owner hears of it first.
	houses.House[0].LATime = 0;
	houses.House[0].LAEnemy = -1;
	building.FoundationAsked.clear();
	Check("forward: TechnoClass's answer", Hit(building, 100, 30, &warhead, &enemy) == DamageState::Unchanged
		&& building.Health == 70);
	Check("forward: the owner heard of it", houses.House[0].LATime == Unsorted::CurrentFrame && houses.House[0].LAEnemy == 1);
	Check("forward: the foundation without the bib", !building.FoundationAsked.empty() && !building.FoundationAsked[0]);
	// More than the health left: TechnoClass's body cuts the damage to it
	// through the same pointer (and the building dies of it).
	int left = 0;
	Check("forward: lethal", Hit(building, 100, 150, &warhead, nullptr, true, nullptr, &left) == DamageState::NowDead);
	Check("forward: the damage pointer is TechnoClass's", left == 100 && building.Health == 0);

	// LIBRARY Delta6 (Phobos 0.5's fix): an ally's hit, or one of no
	// damage, tells nobody (gamemd tells the owner of both).
	Library::Select(Library::Id::Delta6);
	houses.House[0].LATime = 0;
	houses.House[0].LAEnemy = -1;
	Hit(building, 100, 0, &warhead, &enemy);
	Check("delta6: no damage, not reported", houses.House[0].LATime == 0 && houses.House[0].LAEnemy == -1);
	houses.House[0].Allies = 1u << 1;
	Hit(building, 100, 10, &warhead, &enemy);
	Check("delta6: an ally's hit, not reported", houses.House[0].LATime == 0 && houses.House[0].LAEnemy == -1);
	houses.House[0].Allies = 0;
	Hit(building, 100, 10, &warhead, &enemy);
	Check("delta6: an enemy's hit, reported", houses.House[0].LATime == Unsorted::CurrentFrame
		&& houses.House[0].LAEnemy == 1);
	Library::Clear();
	houses.House[0].LATime = 0;
	houses.House[0].LAEnemy = -1;
	Hit(building, 100, 0, &warhead, &enemy);
	Check("no damage: reported (gamemd)", houses.House[0].LAEnemy == 1);

	// A strange building tells nobody.
	houses.House[0].LATime = 0;
	houses.House[0].LAEnemy = -1;
	building.Strange = true;
	Hit(building, 100, 10, &warhead, &enemy);
	Check("strange: not reported", houses.House[0].LATime == 0 && houses.House[0].LAEnemy == -1);
	building.Strange = false;

	// A laser fence takes nothing unless the defenses are ignored; the
	// report comes first.
	type.LaserFence = true;
	Check("fence: Unaffected", Hit(building, 100, 10, &warhead, &enemy, false) == DamageState::Unaffected);
	Check("fence: not dealt, still reported", building.Health == 100 && houses.House[0].LAEnemy == 1);
	Hit(building, 100, 10, &warhead, &enemy, true);
	Check("fence, defenses ignored: dealt", building.Health == 90);
	type.LaserFence = false;

	// An Immune bridge repair hut takes nothing, even with the defenses
	// ignored.
	type.BridgeRepairHut = true;
	type.Immune = true;
	Check("hut: Unaffected", Hit(building, 100, 10, &warhead, &enemy) == DamageState::Unaffected && building.Health == 100);
	type.Immune = false;
	Hit(building, 100, 10, &warhead, &enemy);
	Check("hut, not Immune: dealt", building.Health == 90);
	type.BridgeRepairHut = false;

	// No health left: TechnoClass's body is not asked.
	int damage = 30;
	building.Health = 0;
	Check("no health: Unaffected", building.BuildingClass::ReceiveDamage(&damage, 0, &warhead, nullptr, true, false, nullptr)
		== DamageState::Unaffected && damage == 30 && building.Health == 0);
	building.IsAlive = false;
	Check("no health, not alive: NowDead", building.BuildingClass::ReceiveDamage(&damage, 0, &warhead, nullptr, true, false, nullptr)
		== DamageState::NowDead);

	// Not alive: TechnoClass's answer (ObjectClass's PostMortem) at once,
	// nothing remembered.
	building.OwnerCountryIndex = 7;
	building.Health = 100;
	building.IsAlive = false;
	damage = 10;
	Check("not alive: its answer at once", building.BuildingClass::ReceiveDamage(&damage, 0, &warhead, &enemy, true, false, nullptr)
		== DamageState::PostMortem && building.Health == 90 && building.OwnerCountryIndex == 7);

	// PostMortem while alive (a delay-kill warhead on an eligible type:
	// TechnoClass's body leaves it at 1 strength on a C4 timer): answered at
	// once too, without the death of NowDead.
	type.EligibleForDelayKill = true;
	warhead.CausesDelayKill = true;
	warhead.DelayKillFrames = 100;
	warhead.DelayKillAtMax = 1.0f;
	warhead.CellSpread = 1.0f;
	int const destroyed = building.Destories;
	Check("post mortem: answered", Hit(building, 10, 10, &warhead, &enemy) == DamageState::PostMortem);
	Check("post mortem: nothing more", building.OwnerCountryIndex == 7 && building.Destories == destroyed && building.Health == 1
		&& building.C4Applied && building.C4Timer.TimeLeft == 100);
	type.EligibleForDelayKill = false;
	warhead.CausesDelayKill = false;
	building.C4Applied = false;
	building.C4Timer.TimeLeft = 0;

	Leave(building);
}

void Test_Yellow()
{
	world->Reset();
	Lists lists;
	Houses houses;
	Types types;
	static BuildingTypeClass type;
	Struck building;
	Stand(building, type, houses.House[0]);
	static WarheadTypeClass warhead;

	// NowYellow: the natural particle system spawns half as slowly again
	// (left to the end of the test, as the game's would not be).
	ParticleSystemClass & smoke = *new Smoke;
	smoke.SpawnFrames = 3.0f;
	building.NaturalParticleSystem = &smoke;
	Check("yellow: answered", Hit(building, 60, 20, &warhead, nullptr) == DamageState::NowYellow);
	Check("yellow: spawn frames 3 -> 4.5", smoke.SpawnFrames == 4.5f);
	Check("red: answered", Hit(building, 30, 10, &warhead, nullptr) == DamageState::NowRed);
	Check("red: the particle system is left alone", smoke.SpawnFrames == 4.5f);
	building.NaturalParticleSystem = nullptr;

	// A type without its own DamageSound sounds the rules' one (no sound
	// system runs in a test: only the way through is seen).
	type.DamageSound = -1;
	Check("red, rules' sound: answered", Hit(building, 30, 10, &warhead, nullptr) == DamageState::NowRed);
	type.DamageSound = 0;

	// A Sparky warhead rolls once per foundation cell, 0 to 2 + 2 + 5.
	CoordStruct const centre{6 * 256 + 128, 7 * 256 + 128, 0};
	Check("spark: the roll's range", type.GetFoundationHeight(false) + type.GetFoundationWidth() + 5 == 9);
	warhead.Sparky = true;
	struct Roll
	{
		int Value;
		int Fire;     // -1: none
		bool OneLoop; // the third fire loops once
	};
	Roll const rolls[] = {{0, -1, false}, {1, 0, false}, {5, 0, false}, {6, 1, false}, {8, 1, false}, {9, 2, true}};
	// In a game, so that the animations go on the map (AnimClass's
	// constructor unlimbos them).
	Game::IsActive = true;
	Unsorted::ScenarioInit = 1;
	for (Roll const & roll : rolls) {
		for (DamageState answer : {DamageState::NowYellow, DamageState::NowRed}) {
			ScenarioClass::Instance->Random = Randomizer(SeedFor(roll.Value, 9));
			int const anims = AnimClass::Array.Count;
			DamageState const got = answer == DamageState::NowYellow ? Hit(building, 60, 20, &warhead, nullptr)
				: Hit(building, 30, 10, &warhead, nullptr);
			char label[64];
			std::snprintf(label, sizeof(label), "spark: roll %d, answer %d", roll.Value, static_cast<int>(answer));
			if (roll.Fire < 0) {
				Check(label, got == answer && AnimClass::Array.Count == anims);
				continue;
			}
			AnimClass * const fire = AnimClass::Array.Count == anims + 1 ? AnimClass::Array.Items[anims] : nullptr;
			// Where it burns: on the map (in a game), within 0x60 leptons of
			// the cell's centre, its own position kept relative to the
			// building it follows.
			CoordStruct at{};
			if (fire != nullptr) {
				fire->GetCoords(&at);
			}
			Check(label, got == answer && fire != nullptr && fire->Type == types.Fires[roll.Fire]
				&& fire->OwnerObject == &building && fire->AnimFlags == 0x600 && !fire->InLimbo
				&& std::abs(at.X - centre.X) <= 0x60 && std::abs(at.Y - centre.Y) <= 0x60
				&& (roll.OneLoop ? fire->RemainingIterations == 1
								 : fire->RemainingIterations >= 1 && fire->RemainingIterations <= 3));
			if (fire != nullptr) {
				fire->OwnerObject = nullptr; // the building stays as it is
				delete fire;                 // off the map and out of the list
			}
		}
	}
	Game::IsActive = false;
	Unsorted::ScenarioInit = 0;

	// Without Sparky, or for another answer, nothing burns.
	warhead.Sparky = false;
	ScenarioClass::Instance->Random = Randomizer(SeedFor(3, 9));
	int anims = AnimClass::Array.Count;
	Hit(building, 30, 10, &warhead, nullptr);
	Check("spark: not Sparky, nothing", AnimClass::Array.Count == anims);
	warhead.Sparky = true;
	ScenarioClass::Instance->Random = Randomizer(SeedFor(3, 9));
	Check("spark: Unchanged, nothing", Hit(building, 100, 10, &warhead, nullptr) == DamageState::Unchanged
		&& AnimClass::Array.Count == anims);
	warhead.Sparky = false;

	Leave(building);
}

bool SentLeave(Struck const & building, TechnoClass * to)
{
	for (auto const & sent : building.Sent) {
		if (sent.first == RadioCommand::NotifyLeave && sent.second == to) {
			return true;
		}
	}
	return false;
}

int Leaves(Struck const & building)
{
	int count = 0;
	for (auto const & sent : building.Sent) {
		count += sent.first == RadioCommand::NotifyLeave ? 1 : 0;
	}
	return count;
}

void Test_Dead()
{
	world->Reset();
	Lists lists;
	Houses houses;
	Types types;
	static BuildingTypeClass type;
	Struck building;
	Stand(building, type, houses.House[0]);
	type.LeaveRubble = false;
	type.CrateBeneath = false;
	static WarheadTypeClass warhead;
	static WarheadTypeClass c4;
	world->Rules.C4Warhead = &c4;
	FakeUnit enemy;
	static UnitTypeClass enemyType;
	enemy.Type = &enemyType;
	enemy.Owner = &houses.House[1];

	// The radio contacts: one just inside a cell's width, one just
	// outside, and an empty link.
	static UnitTypeClass dockedType;
	dockedType.Strength = 20;
	CoordStruct ours;
	building.GetCoords(&ours);
	FakeUnit nearby;
	nearby.Type = &dockedType;
	nearby.Location = CoordStruct{ours.X + 0xFF, ours.Y, ours.Z};
	FakeUnit away;
	away.Type = &dockedType;
	away.Location = CoordStruct{ours.X + 0x100, ours.Y, ours.Z};
	FakeUnit queued;
	away.QueueUpToEnter = &queued;
	TechnoClass * links[3] = {&nearby, nullptr, &away};
	auto const link = [&]() {
		links[0] = &nearby;
		links[1] = nullptr;
		links[2] = &away;
		building.RadioLinks.Items = links;
		building.RadioLinks.Capacity = 3;
	};
	link();

	// The last of its health: TechnoClass's body answers NowDead (the
	// building's own radio messages, Stun and the rest, are its).
	DamageState const result = Hit(building, 10, 10, &warhead, &enemy);
	Check("dead: answered", result == DamageState::NowDead && building.Health == 0);
	Check("dead: the near one dies of C4", nearby.DamagesReceived == 1 && nearby.LastDamage == 200
		&& nearby.LastDamageDistance == 0 && nearby.LastDamageWarhead == &c4 && nearby.LastDamageAttacker == nullptr
		&& nearby.LastDamageIgnoredDefenses && nearby.LastDamagePreventedEscape && nearby.LastDamageHouse == nullptr);
	Check("dead: the far one is sent away", away.DamagesReceived == 0 && Leaves(building) == 1 && SentLeave(building, &away)
		&& away.QueueUpToEnter == nullptr);
	Check("dead: destroyed with the attacker, ignoreDefenses, the first cell", building.Destories == 1
		&& building.LastDestoryUnused == 0 && building.LastDestoryKiller == &enemy && building.LastDestoryNoSurvivor
		&& building.LastDestoryCell.X == 1 && building.LastDestoryCell.Y == 2);
	Check("dead: no C4, no UnInit", building.UnInits == 0);

	// On a helipad every docked unit dies; occupants are ejected from a
	// garrisonable type; a planted C4 with time left finishes it. The
	// defenses count this time (a building that cannot be blown up with C4
	// takes at least 1).
	type.Helipad = true;
	type.CanBeOccupied = true;
	building.FiringOccupantIndex = 3;
	building.C4Timer.StartTime = -1;
	building.C4Timer.TimeLeft = 5;
	building.Sent.clear();
	link();
	Check("helipad: dead", Hit(building, 1, 5, &warhead, nullptr, false) == DamageState::NowDead);
	Check("helipad: both die", nearby.DamagesReceived == 2 && away.DamagesReceived == 1 && Leaves(building) == 0);
	Check("garrisonable: the occupants are ejected", building.FiringOccupantIndex == 0);
	Check("C4: UnInit", building.UnInits == 1);
	Check("destroyed again, no survivor flag", building.Destories == 2 && !building.LastDestoryNoSurvivor
		&& building.LastDestoryKiller == nullptr);
	building.C4Timer.TimeLeft = 0;
	type.Helipad = false;
	type.CanBeOccupied = false;

	// The unit in the bunker leaves the list: it is unloaded, not killed.
	// UnloadBunker drives it out through its locomotor (a unit without one
	// raises E_POINTER in the executable).
	FakeLocomotion bunkered;
	nearby.Locomotor = &bunkered;
	building.BunkerLinkedItem = &nearby;
	nearby.BunkerLinkedItem = &building;
	building.Sent.clear();
	link();
	Hit(building, 10, 10, &warhead, nullptr);
	nearby.Locomotor = nullptr;
	Check("bunker: unloaded", building.BunkerLinkedItem == nullptr && nearby.BunkerLinkedItem == nullptr);
	Check("bunker: not killed", nearby.DamagesReceived == 2);
	Check("bunker: the far one is still sent away", SentLeave(building, &away));

	Leave(building);
}

void Test_Answer()
{
	world->Reset();
	Lists lists;
	Houses houses;
	Types types;
	static BuildingTypeClass type;
	Struck building;
	Stand(building, type, houses.House[0]);
	static WarheadTypeClass warhead;
	static BulletTypeClass shell;
	static WeaponTypeClass gun;
	gun.Projectile = &shell;
	building.Weapon.WeaponType = &gun;
	FakeUnit enemy;
	static UnitTypeClass enemyType;
	enemy.Type = &enemyType;
	enemy.Owner = &houses.House[1];
	world->Rules.PlayerReturnFire = true;

	// Insignificant: the owner hears nothing; the attacker's house is
	// remembered; a computer-like owner takes the attacker as target.
	int events = RadarEventClass::Array.Count;
	houses.House[0].IsHumanPlayer = false;
	Check("answer: Unchanged", Hit(building, 100, 10, &warhead, &enemy) == DamageState::Unchanged);
	Check("answer: insignificant: no event", RadarEventClass::Array.Count == events);
	Check("answer: the attacker's house", building.OwnerCountryIndex == 1);
	Check("answer: weapon 0 asked twice", building.WeaponsAsked.size() == 2 && building.WeaponsAsked[0] == 0
		&& building.WeaponsAsked[1] == 0);
	Check("answer: the attacker is the target", building.TargetsSet == 1 && building.LastTargetSet == &enemy);

	// Significant, the player's: event 3 at the building.
	type.Insignificant = false;
	houses.House[0].IsHumanPlayer = true;
	Hit(building, 100, 10, &warhead, &enemy);
	Check("answer: significant: event 3", RadarEventClass::Array.Count == events + 1
		&& RadarEventClass::Array.Items[events]->Type == 3);
	Check("answer: human owner with PlayerReturnFire: the target", building.TargetsSet == 2);
	type.Insignificant = true;

	// A human owner without PlayerReturnFire only turns, to a random
	// facing (the random byte as the high byte).
	world->Rules.PlayerReturnFire = false;
	ScenarioClass::Instance->Random = Randomizer(99u);
	Randomizer copy = ScenarioClass::Instance->Random;
	unsigned short const turn = static_cast<unsigned short>((copy.Random() & 0xFF) << 8);
	Hit(building, 100, 10, &warhead, &enemy);
	Check("answer: human: turns", building.TargetsSet == 2 && building.PrimaryFacing.DesiredFacing.Raw == turn
		&& building.PrimaryFacing.DesiredFacing.Padding == 0);
	// Not powered: no turn, no random number.
	building.Powered = false;
	building.PrimaryFacing.DesiredFacing = DirStruct{0x1234, 0};
	Randomizer const kept = ScenarioClass::Instance->Random;
	Hit(building, 100, 10, &warhead, &enemy);
	Check("answer: unpowered: nothing", building.PrimaryFacing.DesiredFacing.Raw == 0x1234
		&& ScenarioClass::Instance->Random.Next1 == kept.Next1 && building.TargetsSet == 2);
	building.Powered = true;
	houses.House[0].IsHumanPlayer = false;
	world->Rules.PlayerReturnFire = true;

	// An aircraft attacker is never taken as target: the building turns.
	FakeAircraft plane;
	plane.Owner = &houses.House[1];
	building.PrimaryFacing.DesiredFacing = DirStruct{0x1234, 0};
	ScenarioClass::Instance->Random = Randomizer(7u);
	copy = ScenarioClass::Instance->Random;
	unsigned short const planeTurn = static_cast<unsigned short>((copy.Random() & 0xFF) << 8);
	Hit(building, 100, 10, &warhead, &plane);
	Check("answer: aircraft: turns", building.TargetsSet == 2 && building.PrimaryFacing.DesiredFacing.Raw == planeTurn);

	// No answer: an ally, while being sold, without a weapon, with an AA
	// projectile, a target in reach.
	auto noAnswer = [&](char const * label) {
		int const targets = building.TargetsSet;
		Hit(building, 100, 10, &warhead, &enemy);
		Check(label, building.TargetsSet == targets);
	};
	houses.House[0].Allies = 1u << 1;
	noAnswer("answer: an ally: none");
	houses.House[0].Allies = 0;
	building.CurrentMission = Mission::Selling;
	noAnswer("answer: selling: none");
	building.CurrentMission = Mission::None;
	building.Weapon.WeaponType = nullptr;
	noAnswer("answer: no weapon: none");
	building.Weapon.WeaponType = &gun;
	shell.AA = true;
	noAnswer("answer: AA: none");
	shell.AA = false;
	FakeUnit other;
	building.Target = &other;
	building.InReach = true;
	noAnswer("answer: a target in reach: none");
	Check("answer: reach asked about the target", !building.ReachAsked.empty() && building.ReachAsked.back() == &other);
	building.InReach = false;
	Hit(building, 100, 10, &warhead, &enemy);
	Check("answer: a target out of reach: the attacker", building.LastTargetSet == &enemy);
	building.Target = nullptr;

	// Unaffected (a hit of 0), or no attacker: nothing remembered.
	building.OwnerCountryIndex = 7;
	Check("answer: unaffected", Hit(building, 100, 0, &warhead, &enemy) == DamageState::Unaffected);
	Check("answer: unaffected: nothing", building.OwnerCountryIndex == 7);
	Hit(building, 100, 10, &warhead, nullptr);
	Check("answer: no attacker: nothing", building.OwnerCountryIndex == 7);

	Leave(building);
}

void Test_Looks()
{
	world->Reset();
	Lists lists;
	Houses houses;
	Types types;
	static BuildingTypeClass type;
	Struck building;
	Stand(building, type, houses.House[0]);
	static WarheadTypeClass warhead;
	BuildingTypeClass::BuildingAnimData & idle = type.BuildingAnim[static_cast<int>(BuildingAnimSlot::Idle)];
	std::strcpy(idle.Anim, "ALPHA");
	std::strcpy(idle.Damaged, "BETA");
	building.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::Idle, false, false, 0);
	// Idle (state 1): the picture is the next frame once the health is at
	// ConditionYellow or below (BuildingClass::GetShapeNumber).
	building.BState = 1;
	// ObjectClass's body makes any hit on a building that cannot take C4 at
	// least 1, a repair too; this one can, so a repair heals.
	type.CanC4 = true;

	// Unaffected and the same picture: the damaged set is not looked at.
	building.NeedsRedraw = false;
	Check("looks: a hit of 0: Unaffected", Hit(building, 40, 0, &warhead, nullptr) == DamageState::Unaffected);
	Check("looks: unaffected: not toggled", !building.IsDamaged && !building.NeedsRedraw
		&& building.Anims[static_cast<int>(BuildingAnimSlot::Idle)]->Type == &types.Type[0]);

	// A hit that did something and a new picture: redrawn, damaged.
	Check("looks: NowYellow", Hit(building, 60, 20, &warhead, nullptr) == DamageState::NowYellow);
	Check("looks: new picture: redrawn and damaged", building.NeedsRedraw && building.IsDamaged
		&& building.Anims[static_cast<int>(BuildingAnimSlot::Idle)]->Type == &types.Type[1]);

	// A new picture alone (a repair: healing answers Unaffected): redrawn,
	// back to the plain set.
	building.NeedsRedraw = false;
	Check("looks: healed: Unaffected", Hit(building, 40, -50, &warhead, nullptr) == DamageState::Unaffected
		&& building.Health == 90);
	Check("looks: healed: redrawn, the plain set", building.NeedsRedraw && !building.IsDamaged
		&& building.Anims[static_cast<int>(BuildingAnimSlot::Idle)]->Type == &types.Type[0]);

	// A hit that did something, the same picture: the set follows the
	// health, nothing redrawn.
	building.ToggleDamagedAnims(true);
	building.NeedsRedraw = false;
	Check("looks: Unchanged", Hit(building, 100, 10, &warhead, nullptr) == DamageState::Unchanged);
	Check("looks: healthy: the plain set, not redrawn", !building.IsDamaged && !building.NeedsRedraw
		&& building.Anims[static_cast<int>(BuildingAnimSlot::Idle)]->Type == &types.Type[0]);

	Leave(building);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	// Colour scheme 0, for the palette the flash (BuildingClass slot 82)
	// asks of slot 121 (never freed: it stays in ColorScheme::Array).
	new ColorScheme;
	Test_Gates();
	Test_Yellow();
	Test_Dead();
	Test_Answer();
	Test_Looks();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
