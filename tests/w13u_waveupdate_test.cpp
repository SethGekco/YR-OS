// WaveClass's update (wave 13b, upper range): the area hit (the cell under
// the point, the bridge's objects for a wave four levels above a bridge
// head, the owner and the dead, the limboed, the unplaced and the healthless
// spared, one damage word for all, a wall damaged by AmbientDamage, a
// destroyable cliff's draw against CollapseChance), slot 23 by kind (sonic:
// the wave's update, every listed cell hit, a frame of WaveEC; magnetron:
// the update and a frame; lasers: 6 off LaserEC and gone below 32; gone
// when WaveEC runs out, otherwise ObjectClass's update) and the
// magnetron's update on its own. Expected values by hand from the
// disassembly. Update_Wave (0x762AF0, real since its conversion) runs
// first: the wave has no target, so it stops, its tail (put back to 0
// before each update) moves a step past the head and the wave is UnInit
// (recorded, x) before any cell is walked. ObjectClass::Update (0x5F3E70,
// converted in wave 14a) is seen through the type it asks for first
// (slot 34, recorded, o: a wave out of limbo); slot 62 is recorded.
// VERIFIES 0x75F330
// VERIFIES 0x760F50
// VERIFIES 0x7610A0
// VERIFIES 0x7610D0
#include "w12n_common.h"

#include "game/initialvalues.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "wave/waveclass.h"

#include <string>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;
std::string steps; // o: ObjectClass::Update, x: UnInit (Update_Wave's first)

struct TestWave : WaveClass
{
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
	void UnInit() override { steps.push_back('x'); }
	// ObjectClass::Update's first question: no type, so no ambient sound.
	ObjectTypeClass * GetType() const override
	{
		steps.push_back('o');
		return nullptr;
	}
};

struct Hit
{
	ObjectClass * Victim;
	int Damage;
	int Distance;
	WarheadTypeClass * Warhead;
	ObjectClass * Attacker;
	bool Flags;
	HouseClass * House;
};

std::vector<Hit> hits;

// A vehicle that records what hit it and takes 3 off the damage word.
struct Victim : FakeUnit
{
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventsPassengerEscape, HouseClass * attackingHouse) override
	{
		hits.push_back(Hit{this, *damage, distance, warhead, attacker, ignoreDefenses || preventsPassengerEscape,
			attackingHouse});
		*damage -= 3;
		return DamageState::Unchanged;
	}
};

// The owner: weapon 0 is the test's.
struct Shooter : Victim
{
	WeaponStruct * GetWeapon(int index) override
	{
		LastIndex = index;
		return &Weapon;
	}
	WeaponStruct Weapon{};
	int LastIndex = -1;
};

void Chain(CellClass & cell, std::vector<ObjectClass *> const & objects, bool bridge)
{
	ObjectClass *& head = bridge ? cell.AltObject : cell.FirstObject;
	head = objects.empty() ? nullptr : objects[0];
	for (std::size_t i = 0; i < objects.size(); ++i) {
		objects[i]->NextObject = i + 1 < objects.size() ? objects[i + 1] : nullptr;
	}
}

void TestDamageArea()
{
	world->Reset();
	static UnitTypeClass unitType;
	static WarheadTypeClass warhead;
	static WeaponTypeClass weapon;
	weapon.AmbientDamage = 20;
	weapon.Damage = 999;
	weapon.Warhead = &warhead;
	Shooter owner;
	owner.Type = &unitType;
	owner.Weapon.WeaponType = &weapon;
	Victim a;
	Victim b;
	Victim dead;
	Victim limbo;
	Victim unplaced;
	Victim healthless;
	for (Victim * v : {&a, &b, &dead, &limbo, &unplaced, &healthless}) {
		v->Type = &unitType;
		Place(*v, Centre(5, 5));
	}
	Place(owner, Centre(5, 5));
	dead.IsAlive = false;
	limbo.InLimbo = true;
	unplaced.IsOnMap = false;
	healthless.Health = 0;
	CellClass & cell = world->At(5, 5);
	Chain(cell, {&a, &owner, &dead, &limbo, &unplaced, &healthless, &b}, false);

	TestWave wave;
	CoordStruct const point{5 * 256 + 200, 5 * 256 + 10, 0};
	wave.DamageArea(point);
	Check("no owner: nothing", hits.empty());
	wave.Owner = &owner;
	wave.DamageArea(point);
	Check("two hit, the rest spared", hits.size() == 2 && hits[0].Victim == &a && hits[1].Victim == &b
		&& owner.LastIndex == 0);
	if (hits.size() == 2) {
		Check("AmbientDamage through the warhead from the owner", hits[0].Damage == 20 && hits[0].Distance == 0
			&& hits[0].Warhead == &warhead && hits[0].Attacker == &owner && !hits[0].Flags
			&& hits[0].House == nullptr);
		Check("one damage word: the second takes what the first left", hits[1].Damage == 17);
	}

	// A point in another cell hits that cell's objects.
	hits.clear();
	wave.DamageArea(CoordStruct{6 * 256, 5 * 256, 0});
	Check("another cell: nothing there", hits.empty());

	// A bridge head: the wave at four levels above the cell hits the
	// bridge's objects, below that the ground's.
	Victim high;
	high.Type = &unitType;
	Place(high, Centre(5, 5));
	Chain(cell, {&high}, true);
	cell.Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	cell.Level = 1;
	int const bridgeHeight = 5 * InitialValues::g_b725c8;
	wave.LimboCoords = CoordStruct{0, 0, bridgeHeight - 1};
	hits.clear();
	wave.DamageArea(point);
	Check("bridge head, below: the ground's", hits.size() == 2 && hits[0].Victim == &a);
	wave.LimboCoords.Z = bridgeHeight;
	hits.clear();
	wave.DamageArea(point);
	Check("bridge head, at the height: the bridge's", hits.size() == 1 && hits[0].Victim == &high);
	cell.Flags = 0;
	hits.clear();
	wave.DamageArea(point);
	Check("no bridge head: the ground's", hits.size() == 2);
	cell.Level = 0;
	cell.AltObject = nullptr;
	high.NextObject = nullptr;

	// A wall overlay: AmbientDamage at or above its strength moves it on a
	// stage (OverlayData + 0x10).
	static OverlayTypeClass wall;
	wall.Wall = true;
	wall.Strength = 20;
	wall.DamageLevels = 5;
	int const savedOverlays = OverlayTypeClass::Array.Count;
	OverlayTypeClass::Array.AddItem(&wall);
	cell.OverlayTypeIndex = savedOverlays;
	cell.OverlayData = 0;
	Chain(cell, {}, false);
	wave.DamageArea(point);
	Check("wall: a stage on", cell.OverlayData == 0x10);
	wall.Wall = false;
	wave.DamageArea(point);
	Check("not a wall: left alone", cell.OverlayData == 0x10);
	cell.OverlayTypeIndex = -1;
	cell.OverlayData = 0;
	OverlayTypeClass::Array.Count = savedOverlays;

	// A destroyable cliff draws 0..99 against CollapseChance (0: never
	// falls); other ground draws nothing.
	int const savedCliffs = IsometricTileTypeClass::DestroyableCliffs;
	IsometricTileTypeClass::DestroyableCliffs = 300;
	RulesClass::Instance->CollapseChance = 0;
	Randomizer const before = ScenarioClass::Instance->Random;
	wave.DamageArea(point);
	Randomizer copy = before;
	Check("ground: no draw", ScenarioClass::Instance->Random.RandomRanged(0, 99) == copy.RandomRanged(0, 99));
	ScenarioClass::Instance->Random = before;
	cell.IsoTileTypeIndex = 301;
	wave.DamageArea(point);
	copy = before;
	copy.RandomRanged(0, 99);
	Check("cliff: one draw, chance 0, still there", ScenarioClass::Instance->Random.RandomRanged(0, 99)
		== copy.RandomRanged(0, 99) && cell.IsoTileTypeIndex == 301);
	cell.IsoTileTypeIndex = 0xFFFF;
	IsometricTileTypeClass::DestroyableCliffs = savedCliffs;

	Chain(cell, {}, false);
	hits.clear();
	wave.Owner = nullptr;
	for (Victim * v : {&a, &b, &dead, &limbo, &unplaced, &healthless, &high, static_cast<Victim *>(&owner)}) {
		v->NextObject = nullptr;
	}
}

void TestUpdate()
{
	world->Reset();
	static UnitTypeClass unitType;
	static WarheadTypeClass warhead;
	static WeaponTypeClass weapon;
	weapon.AmbientDamage = 10;
	weapon.Warhead = &warhead;
	Shooter owner;
	owner.Type = &unitType;
	owner.Weapon.WeaponType = &weapon;
	Victim a;
	Victim b;
	a.Type = &unitType;
	b.Type = &unitType;
	Place(a, Centre(4, 4));
	Place(b, Centre(6, 4));
	world->At(4, 4).FirstObject = &a;
	world->At(6, 4).FirstObject = &b;

	TestWave wave;
	wave.Owner = &owner;
	wave.Type = WaveType::Sonic;
	wave.Cells.AddItem(&world->At(4, 4));
	wave.Cells.AddItem(&world->At(6, 4));
	wave.WaveEC = 5;
	wave.InLimbo = false; // ObjectClass::Update asks for the type (o) out of limbo only
	steps.clear();
	hits.clear();
	wave.MatrixScale2 = 0.0;
	wave.WaveClass::Update();
	Check("sonic: update, both cells hit, a frame, ObjectClass's update", steps == "xo" && hits.size() == 2
		&& hits[0].Victim == &a && hits[1].Victim == &b && wave.WaveEC == 4);
	wave.WaveEC = 0;
	steps.clear();
	wave.MatrixScale2 = 0.0;
	wave.WaveClass::Update();
	Check("sonic: out of frames, gone", steps == "xx" && wave.WaveEC == -1);

	wave.Type = WaveType::Magnetron;
	wave.WaveEC = 3;
	steps.clear();
	hits.clear();
	wave.MatrixScale2 = 0.0;
	wave.WaveClass::Update();
	Check("magnetron: update and a frame, no cells hit", steps == "xo" && hits.empty() && wave.WaveEC == 2);
	wave.WaveEC = 0;
	steps.clear();
	wave.MatrixScale2 = 0.0;
	wave.WaveClass::Update();
	Check("magnetron: out of frames, gone", steps == "xx");

	for (WaveType type : {WaveType::Laser, WaveType::BigLaser}) {
		wave.Type = type;
		wave.WaveEC = 3;
		wave.LaserEC = 38;
		steps.clear();
		wave.WaveClass::Update();
		Check("laser: 6 off, still 32", steps.empty() && wave.LaserEC == 32 && wave.WaveEC == 3);
		wave.WaveClass::Update();
		Check("laser: below 32, gone", steps == "x" && wave.LaserEC == 26);
	}
	wave.Type = static_cast<WaveType>(4);
	wave.WaveEC = 3;
	steps.clear();
	wave.WaveClass::Update();
	Check("another kind: nothing", steps.empty() && wave.WaveEC == 3);

	// The magnetron's own copy, whatever the kind: no cells hit.
	wave.Type = WaveType::Sonic;
	wave.WaveEC = 2;
	steps.clear();
	hits.clear();
	wave.MatrixScale2 = 0.0;
	wave.UpdateMagnetron();
	Check("UpdateMagnetron: update, a frame, ObjectClass's update", steps == "xo" && wave.WaveEC == 1 && hits.empty());
	wave.WaveEC = 0;
	steps.clear();
	wave.MatrixScale2 = 0.0;
	wave.UpdateMagnetron();
	Check("UpdateMagnetron: out of frames, gone", steps == "xx");

	// The lasers' own copy (wave 25b), whatever the kind.
	wave.LaserEC = 38;
	wave.WaveEC = 3;
	steps.clear();
	wave.UpdateLaser();
	Check("UpdateLaser: 6 off, still 32", steps.empty() && wave.LaserEC == 32 && wave.WaveEC == 3);
	wave.UpdateLaser();
	Check("UpdateLaser: below 32, gone", steps == "x" && wave.LaserEC == 26);

	wave.Owner = nullptr;
	wave.Cells.Clear();
	world->At(4, 4).FirstObject = nullptr;
	world->At(6, 4).FirstObject = nullptr;
}

} // namespace

int main()
{
	world = new World;
	TestDamageArea();
	TestUpdate();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
