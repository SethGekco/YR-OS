// The particle's code between the functions (wave 25b): the fire move
// 0x62D510 (Move holds it in line), the plain destructor 0x62BCC0 (the
// body the deleting destructor holds), the foundation terminator's exit
// routine 0x62D760 (a lone ret), the half Manhattan length 0x62D780 and
// the system's Remove_Particle 0x62E5D0. Expected values by hand from
// the disassembly.
// VERIFIES 0x62D510
// VERIFIES 0x62BCC0
// VERIFIES 0x62D760
// VERIFIES 0x62D780
// VERIFIES 0x62E5D0
#include "fakes.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "map/mapclass.h"
#include "particle/particleclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "particle/particletypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "trigger/destroyedobjects.h"

#include <climits>
#include <cstddef>
#include <cstdio>
#include <type_traits>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// The map the GetZPos lookups read: a 16 by 16 corner of cells.
struct World
{
	World() : Cells(0x40000, nullptr), Storage(300)
	{
		ScenarioClass::Instance = &Scenario;
		RulesClass::Instance = &Rules;
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
		for (int y = 0; y < 16; ++y) {
			for (int x = 0; x < 16; ++x) {
				At(x, y);
			}
		}
	}
	~World()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}
	CellClass & At(int x, int y)
	{
		CellClass *& slot = Cells[static_cast<std::size_t>(y * 0x200 + x)];
		if (slot == nullptr) {
			slot = &Storage[Used++];
			slot->MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
		}
		return *slot;
	}
	ScenarioClass Scenario;
	RulesClass Rules;
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	std::size_t Used = 0;
};

World & TheWorld()
{
	static World world;
	return world;
}

// Update and DrawIt are pure with bodies: this double calls them.
struct TestSystem : ParticleSystemClass
{
	using ParticleSystemClass::ParticleSystemClass;
	void Update() override { ParticleSystemClass::Update(); }
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override
	{
		ParticleSystemClass::DrawIt(location, bounds);
	}
	DamageState ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *) override
	{
		return DamageState::Unaffected;
	}
};

struct TestSystemType : ParticleSystemTypeClass
{
	bool LoadFromINI(INIClass *) override { return false; }
};

ParticleTypeClass * TypeLike(int behavesLike)
{
	ParticleTypeClass * const type = new ParticleTypeClass();
	type->BehavesLike = behavesLike;
	type->MaxEC = 5;
	type->Velocity = 4.0f;
	return type;
}

ParticleClass * MakeParticle(ParticleTypeClass * type, CoordStruct const & where, ParticleSystemClass * system)
{
	return GameNew<ParticleClass>(type, &where, &where, system);
}

void TestMoveFire()
{
	World & world = TheWorld();
	ParticleTypeClass * const fire = TypeLike(2);
	ParticleClass * const flame = MakeParticle(fire, CoordStruct{1000, 2000, 500}, nullptr);
	if (flame == nullptr) {
		Check("move fire: a particle made", false);
		return;
	}
	// No speed: stays, nothing set.
	flame->SetLocation(CoordStruct{1000, 2000, 500});
	flame->unknown_coords_100 = CoordStruct{256, 0, 3};
	flame->Speed = 0.0f;
	flame->MoveFire();
	Check("move fire: no speed, not moved", flame->Location == CoordStruct{1000, 2000, 500}
		&& flame->unknown_12D == 0 && flame->unknown_131 == 0);
	// Speed over flat ground: the step added, nothing set.
	flame->Speed = 1.0f;
	flame->MoveFire();
	Check("move fire: flat ground, moved by the step", flame->Location == CoordStruct{1256, 2000, 503}
		&& flame->unknown_12D == 0 && flame->unknown_131 == 0);
	// Into a cell two levels up (cell 5,7 from cell 4,7): ground at 208
	// above 0, both flags set, still moved.
	world.At(5, 7).Level = 2;
	flame->MoveFire();
	Check("move fire: rising ground sets both flags and moves", flame->Location == CoordStruct{1512, 2000, 506}
		&& flame->unknown_12D == 1 && flame->unknown_131 == 1);
	// Down from the high cell: the ground under the new place is lower.
	flame->unknown_12D = 0;
	flame->unknown_131 = 0;
	flame->unknown_coords_100 = CoordStruct{-256, 0, 0};
	flame->MoveFire();
	Check("move fire: falling ground, no flags", flame->Location == CoordStruct{1256, 2000, 506}
		&& flame->unknown_12D == 0 && flame->unknown_131 == 0);
	world.At(5, 7).Level = 0;

	// 0x62BCC0: the body of the deleting destructor, out of Array.
	Check("destructor: listed before", ParticleClass::Array.FindItemIndex(flame) != -1);
	delete flame;
	Check("destructor: out of Array", ParticleClass::Array.FindItemIndex(flame) == -1);
}

void TestFoundation()
{
	// 0x62D760 is a lone ret: the terminator is trivially destructible.
	static_assert(std::is_trivially_destructible_v<CellStruct>);
	ParticleClass * const any = MakeParticle(TypeLike(7), CoordStruct{1000, 2000, 0}, nullptr);
	if (any == nullptr) {
		Check("foundation: a particle made", false);
		return;
	}
	CellStruct const * const cells = any->GetFoundationData(false);
	Check("foundation: the terminator alone", cells->X == 0x7FFF && cells->Y == 0x7FFF
		&& any->GetFoundationData(true) == cells);
	delete any;
}

void TestHalfManhattan()
{
	Check("half manhattan: (3, 5) is 4", Half_Manhattan(Point2D{3, 5}) == 4);
	Check("half manhattan: signs dropped", Half_Manhattan(Point2D{-3, 5}) == 4
		&& Half_Manhattan(Point2D{3, -5}) == 4 && Half_Manhattan(Point2D{-3, -5}) == 4);
	Check("half manhattan: odd sums round down", Half_Manhattan(Point2D{-4, 3}) == 3);
	Check("half manhattan: zero", Half_Manhattan(Point2D{0, 0}) == 0);
	// The sum wraps into the sign bit and the shift keeps it (sar).
	Check("half manhattan: the most negative X wraps", Half_Manhattan(Point2D{INT_MIN, 0}) == INT_MIN / 2);
}

void TestRemoveParticle()
{
	static TestSystemType kind;
	kind.BehavesLike = 9;
	CoordStruct const here{1000, 2000, 100};
	TestSystem * const system = new TestSystem(&kind, here, nullptr, nullptr, here, nullptr);
	system->Location = here;
	system->IsAlive = true;
	ParticleTypeClass * const inert = TypeLike(7);
	ParticleClass * const a = MakeParticle(inert, here, system);
	ParticleClass * const b = MakeParticle(inert, here, system);
	ParticleClass * const c = MakeParticle(inert, here, system);
	if (a == nullptr || b == nullptr || c == nullptr) {
		Check("remove particle: particles made", false);
		return;
	}
	system->Particles.AddItem(a);
	system->Particles.AddItem(b);
	system->Particles.AddItem(c);

	Check("remove particle: index at the count, false", !system->Remove_Particle(3) && system->Particles.Count == 3);
	Check("remove particle: past the count, false", !system->Remove_Particle(7) && system->Particles.Count == 3);

	int const destroyed = DestroyedObjects.Count;
	bool const removed = system->Remove_Particle(0);
	// a told to die (out of the list by its announcement), then the entry
	// now at 0 (b) dropped without being told to die: c is left.
	Check("remove particle: true", removed);
	Check("remove particle: the first told to die", !a->IsAlive && DestroyedObjects.Count == destroyed + 1
		&& DestroyedObjects.Items[destroyed] == a);
	Check("remove particle: the next one dropped too, still alive", b->IsAlive);
	Check("remove particle: one left", system->Particles.Count == 1 && system->Particles.Items[0] == c);
}

} // namespace

int main()
{
	TheWorld();
	bool const savedActive = Game::IsActive;
	Game::IsActive = false; // particles and systems stay in limbo
	TestMoveFire();
	TestFoundation();
	TestHalfManhattan();
	TestRemoveParticle();
	Game::IsActive = savedActive;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w25u_a_particle: all checks passed\n");
	return 0;
}
