// The particle systems' frames, the particles' behaviours and moves, the
// wave tables and the coordinate blend the railgun uses.
// VERIFIES 0x75F540 (LerpCoords)
// VERIFIES 0x75F020 (WaveClass::MakeTables)
// VERIFIES 0x630250 (DynamicVectorClass<ParticleClass *>::AddItem)
// VERIFIES 0x62E4C0 (ParticleSystemClass::SpawnParticleAmong)
// VERIFIES 0x62FD60 (ParticleSystemClass::Update)
// VERIFIES 0x62E6D0 (ParticleSystemClass::UpdateGas)
// VERIFIES 0x62ED40 (ParticleSystemClass::UpdateSmoke)
// VERIFIES 0x62E840 (ParticleSystemClass::UpdateSpark)
// VERIFIES 0x62F230 (ParticleSystemClass::UpdateRailgun)
// VERIFIES 0x62F9A0 (ParticleSystemClass::UpdateFire)
// VERIFIES 0x62E280 (ParticleSystemClass::DrawIt)
// VERIFIES 0x62CE40 (ParticleClass::UpdateBehavior)
// VERIFIES 0x62BD50 (ParticleClass::UpdateGas)
// VERIFIES 0x62C540 (ParticleClass::UpdateSmoke)
// VERIFIES 0x62CB10 (ParticleClass::UpdateFire)
// VERIFIES 0x62C6E0 (ParticleClass::UpdateSpark)
// VERIFIES 0x62C3A0 (ParticleClass::UpdateRailgun)
// VERIFIES 0x62D5E0 (ParticleClass::Move)
// VERIFIES 0x62D2A0 (ParticleClass::MoveGas)
// VERIFIES 0x62D3F0 (ParticleClass::MoveSmoke)
// How the expected values were found:
// - The chopped arithmetic (LerpCoords, the light's size in DrawIt, the
//   smoke speed, the fire particle's step table) by a Python model of the
//   x87 at 53 bits rounding toward zero (exact fractions, chopped after
//   every operation); the values where nearest rounding would differ are
//   marked.
// - The wave tables against Python's sine and square root at entries whose
//   fraction is far from a whole number (the game's table-driven sine and
//   root are within 0.02 there); exact squares against the game's own
//   Math::sqrt.
// - Random draws against a second generator with the same seed, replayed
//   in the order the disassembly makes them.
// - Positions, counts, list orders and the rest by hand from the
//   disassembly.
#include "fakes.h"

#include "cell/cellclass.h"
#include "game/fpscounter.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "laserdraw/laserdrawclass.h"
#include "map/mapclass.h"
#include "particle/particleclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "particle/particletypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/cellcoords.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/math.h"
#include "runtime/pending.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "spotlight/spotlightclass.h"
#include "tactical/screendirection.h"
#include "tactical/tacticalclass.h"
#include "trigger/destroyedobjects.h"
#include "wave/waveclass.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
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

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

bool Near(double got, double expected, double tolerance)
{
	return std::fabs(got - expected) <= tolerance;
}

int Abs32(int value)
{
	return value < 0 ? static_cast<int>(0u - static_cast<unsigned>(value)) : value;
}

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

Randomizer & Draws()
{
	return TheWorld().Scenario.Random;
}

// Update and DrawIt are pure with bodies (the class stays abstract for
// other tests): this double calls them.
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

int AddType(ParticleTypeClass * type)
{
	ParticleTypeClass::Array.AddItem(type);
	return ParticleTypeClass::Array.Count - 1;
}

// A particle type whose particles neither behave nor move (BehavesLike 7,
// past the five kinds): only their EC counts down.
ParticleTypeClass * InertType(int maxEC = 5, float velocity = 4.0f)
{
	ParticleTypeClass * const type = new ParticleTypeClass();
	type->BehavesLike = 7;
	type->MaxEC = maxEC;
	type->Velocity = velocity;
	return type;
}

TestSystem * MakeSystem(TestSystemType & type, CoordStruct const & where, CoordStruct const & target)
{
	TestSystem * const system = new TestSystem(&type, where, nullptr, nullptr, target, nullptr);
	// The constructor's Unlimbo leaves a system in limbo while the game is
	// not running, without a place: it is put there by hand.
	system->Location = where;
	system->IsAlive = true;
	return system;
}

ParticleClass * MakeParticle(ParticleTypeClass * type, CoordStruct const & where, ParticleSystemClass * system)
{
	return GameNew<ParticleClass>(type, &where, &where, system);
}

bool Synced(Randomizer & twin)
{
	return Draws().Random() == twin.Random();
}

// A replay of Fraction(): RandomRanged(0, 0x7FFFFFFE) times 2^-31.
double TwinFraction(Randomizer & twin)
{
	return FPU::Chop_Multiply(static_cast<double>(twin.RandomRanged(0, 0x7FFFFFFE)), 4.656612877414201e-10);
}

// A StateAIAdvance that makes every frame a state step: the divisor is the
// id's low bit plus the advance, so 1 always.
unsigned char EveryFrame(ParticleClass * particle)
{
	return static_cast<unsigned char>(1 - (particle->Fetch_ID() & 1));
}

void TestLerp()
{
	CoordStruct out{};
	CoordStruct const from{10, 100, -50};
	CoordStruct const to{0, 300, 50};
	Check("lerp: answers the result", LerpCoords(&out, &from, &to, 0.1f) == &out);
	// 1 - 0.1f = 0.8999999985..; 10 of it is 8.99999998 (8); Y 120.0000003
	// (120); Z 5.0000000745 - 44.99999992549 = -39.9999998 (-39).
	Check("lerp: a tenth of the way, each part truncated toward zero", out == CoordStruct{8, 120, -39});
	LerpCoords(&out, &from, &to, 0.0f);
	Check("lerp: none of the way", out == from);
	LerpCoords(&out, &from, &to, 1.0f);
	Check("lerp: all of the way", out == to);
	CoordStruct const a{1000, 2000, 100};
	CoordStruct const b{1300, 2400, 100};
	LerpCoords(&out, &a, &b, 0.2f);
	Check("lerp: a fifth of a beam", out == CoordStruct{1060, 2080, 100});
	CoordStruct const c{-7, 5, 3};
	CoordStruct const d{9, -11, 1000};
	LerpCoords(&out, &c, &d, 0.3f);
	Check("lerp: signs mixed", out == CoordStruct{-2, 0, 302});
}

void TestWaveTables()
{
	WaveClass::TablesMade = false;
	WaveClass::MakeTables();
	Check("tables: made", WaveClass::TablesMade);
	// sin(i / 8) * 12 + 0.49, truncated toward zero.
	CheckIs("sine 0", WaveClass::SineTable[0], 0);
	CheckIs("sine 5", WaveClass::SineTable[5], 7);
	CheckIs("sine 13", WaveClass::SineTable[13], 12);
	CheckIs("sine 37", WaveClass::SineTable[37], -11);
	CheckIs("sine 60", WaveClass::SineTable[60], 11);
	CheckIs("sine 100", WaveClass::SineTable[100], 0); // -0.31, toward zero
	CheckIs("sine 250", WaveClass::SineTable[250], -1);
	CheckIs("sine 499", WaveClass::SineTable[499], -4);
	// sin(i / 10) * 12 + 0.49.
	CheckIs("slow sine 0", WaveClass::SlowSineTable[0], 0);
	CheckIs("slow sine 16", WaveClass::SlowSineTable[16], 12);
	CheckIs("slow sine 47", WaveClass::SlowSineTable[47], -11);
	CheckIs("slow sine 495", WaveClass::SlowSineTable[495], -7);
	// The truncated root of x * x + y * y, [y][x].
	CheckIs("distance 0, 0", WaveClass::DistanceTable[0][0], 0);
	CheckIs("distance 1, 1", WaveClass::DistanceTable[1][1], 1);
	CheckIs("distance 10, 10", WaveClass::DistanceTable[10][10], 14);
	CheckIs("distance x 200, y 100", WaveClass::DistanceTable[100][200], 223);
	CheckIs("distance x 2, y 1", WaveClass::DistanceTable[1][2], 2);
	CheckIs("distance 299, 299", WaveClass::DistanceTable[299][299], 422);
	CheckIs("distance 7, 0 (the game's root of 49)", WaveClass::DistanceTable[0][7], FPU::Ftol(Math::sqrt(49.0)));
	CheckIs("radius 0", WaveClass::RadiusTable[0], 110);
	CheckIs("radius 1", WaveClass::RadiusTable[1], 118);
	CheckIs("radius 12", WaveClass::RadiusTable[12], 206);
}

void TestAddItem()
{
	DynamicVectorClass<ParticleClass *> list;
	// Stand-in pointers: the vector never reads through them.
	auto item = [](int i) { return reinterpret_cast<ParticleClass *>(static_cast<std::uintptr_t>(0x1000 + 0x40 * i)); };
	bool all = true;
	for (int i = 0; i < 12; ++i) {
		all = list.AddItem(item(i)) && all;
	}
	Check("add item: every add answers true", all);
	CheckIs("add item: count", list.Count, 12);
	bool inOrder = true;
	for (int i = 0; i < 12; ++i) {
		inOrder = inOrder && list.Items[i] == item(i);
	}
	Check("add item: appended in order past the first growth", inOrder);
	list.Clear();
}

void TestSpawnAmong()
{
	World & world = TheWorld();
	static TestSystemType type;
	type.HoldsWhat = -1;
	CoordStruct const here{1000, 2000, 100};
	TestSystem * const system = MakeSystem(type, here, here);
	int const made = ParticleClass::Array.Count;
	Check("among: no particle type, nothing made", system->SpawnParticleAmong(&here, &here, 4) == nullptr
		&& ParticleClass::Array.Count == made);

	type.HoldsWhat = AddType(InertType());
	ParticleClass * const hidden = system->SpawnParticleAmong(&here, &here, 0);
	Check("among: spread 0 makes a particle but neither lists nor answers it", hidden == nullptr
		&& ParticleClass::Array.Count == made + 1 && system->Particles.Count == 0
		&& ParticleClass::Array.Items[made]->ParticleSystem == system);

	CoordStruct const one{1001, 2000, 100};
	CoordStruct const two{1002, 2000, 100};
	CoordStruct const three{1003, 2000, 100};
	ParticleClass * const a = system->SpawnParticleAmong(&one, &here, 1);
	ParticleClass * const b = system->SpawnParticleAmong(&two, &here, 1);
	ParticleClass * const c = system->SpawnParticleAmong(&three, &here, 1);
	Check("among: spread 1 appends", system->Particles.Count == 3 && system->Particles.Items[0] == a
		&& system->Particles.Items[1] == b && system->Particles.Items[2] == c && a->StartCoords == one
		&& c->StartCoords == three);

	// A seed whose second draw puts the particle two from the back: one
	// draw for the particle's EC, then |draw| % 4.
	unsigned seed = 1;
	for (;; ++seed) {
		Randomizer probe(seed);
		probe.Random();
		if (Abs32(probe.Random()) % 4 == 2) {
			break;
		}
	}
	world.Scenario.Random = Randomizer(seed);
	Randomizer twin(seed);
	twin.Random();
	twin.Random();
	CoordStruct const four{1004, 2000, 100};
	ParticleClass * const d = system->SpawnParticleAmong(&four, &here, 4);
	Check("among: answers the particle", d != nullptr && d->StartCoords == four);
	Check("among: two from the back, the later ones moved up", system->Particles.Count == 4
		&& system->Particles.Items[0] == a && system->Particles.Items[1] == d && system->Particles.Items[2] == b
		&& system->Particles.Items[3] == c);
	Check("among: two draws", Synced(twin));

	// A spread past the count is cut to it: with 5 listed and a spread of
	// 50, the place is |draw| % 5 from the back.
	world.Scenario.Random = Randomizer(77u);
	twin = Randomizer(77u);
	twin.Random();
	int const back = Abs32(twin.Random()) % 5;
	ParticleClass * const e = system->SpawnParticleAmong(&four, &here, 50);
	Check("among: a wide spread is cut to the count", system->Particles.Count == 5
		&& system->Particles.Items[4 - back] == e);
	Check("among: a wide spread, two draws", Synced(twin));
}

void TestUpdate()
{
	World & world = TheWorld();
	CoordStruct const here{1000, 2000, 100};
	world.Scenario.Random = Randomizer(5u);
	Randomizer twin(5u);

	// Told to die with no particles: out of the game.
	static TestSystemType rail;
	rail.BehavesLike = 4;
	TestSystem * const dying = MakeSystem(rail, here, here);
	dying->TimeToDie = true;
	dying->Lifetime = 5;
	int destroyed = DestroyedObjects.Count;
	dying->Update();
	Check("update: lifetime counts down", dying->Lifetime == 4);
	Check("update: told to die and empty: no longer alive", !dying->IsAlive
		&& DestroyedObjects.Count == destroyed + 1 && DestroyedObjects.Items[destroyed] == dying);

	// Lifetime 1 runs out: told to die (UnInit), then out of the game
	// once (no particles).
	static TestSystemType none;
	none.BehavesLike = 9; // none of the five kinds
	TestSystem * const ending = MakeSystem(none, here, here);
	ending->Lifetime = 1;
	destroyed = DestroyedObjects.Count;
	ending->Update();
	Check("update: lifetime out, told to die", ending->TimeToDie && ending->Lifetime == 0);
	Check("update: lifetime out, gone once", !ending->IsAlive && DestroyedObjects.Count == destroyed + 1);

	// With a particle left it stays.
	TestSystem * const busy = MakeSystem(none, here, here);
	busy->Lifetime = 1;
	busy->Particles.AddItem(MakeParticle(InertType(), here, busy));
	destroyed = DestroyedObjects.Count;
	busy->Update();
	Check("update: told to die with a particle left: still alive", busy->TimeToDie && busy->IsAlive
		&& DestroyedObjects.Count == destroyed);

	// Only exactly 0 ends it.
	TestSystem * const endless = MakeSystem(none, here, here);
	endless->Lifetime = 0;
	endless->Update();
	Check("update: a lifetime of 0 goes on below it", endless->Lifetime == -1 && !endless->TimeToDie
		&& endless->IsAlive);

	// The five kinds, each by an effect of its own.
	static TestSystemType smoke;
	smoke.BehavesLike = 0;
	smoke.HoldsWhat = -1;
	smoke.Slowdown = 0.5f;
	smoke.SpawnCutoff = 100.0f;
	TestSystem * const smoker = MakeSystem(smoke, here, here);
	smoker->TimeToDie = true; // no spawning
	smoker->Lifetime = 50;
	smoker->SpawnFrames = 2.0f;
	smoker->Update();
	Check("update: kind 0 is smoke (SpawnFrames grows)", smoker->SpawnFrames == 2.5f);

	static TestSystemType gas;
	gas.BehavesLike = 1;
	TestSystem * const gasser = MakeSystem(gas, here, here);
	gasser->Lifetime = 50;
	ParticleClass * const puff = MakeParticle(InertType(), here, gasser);
	puff->RemainingEC = 1;
	gasser->Particles.AddItem(puff);
	gasser->Update();
	Check("update: kind 1 is gas (the finished particle goes)", gasser->Particles.Count == 0 && !puff->IsAlive);

	static TestSystemType fire;
	fire.BehavesLike = 2;
	TestSystem * const burner = MakeSystem(fire, here, here);
	burner->Lifetime = 50;
	burner->Update();
	Check("update: kind 2 is fire (no owner: told to die)", burner->TimeToDie);

	static TestSystemType spark;
	spark.BehavesLike = 3;
	spark.SpawnSparkPercentage = -1.0; // never a burst
	TestSystem * const sparker = MakeSystem(spark, here, here);
	sparker->Lifetime = 50;
	sparker->SparkSpawnFrames = 3;
	sparker->Update();
	Check("update: kind 3 is spark (SparkSpawnFrames counts down)", sparker->SparkSpawnFrames == 2);

	TestSystem * const railer = MakeSystem(rail, here, here);
	railer->Lifetime = 50;
	railer->Update();
	Check("update: kind 4 is railgun (an empty beam, told to die)", railer->TimeToDie && railer->Particles.Count == 0);
	(void)twin;
}

void TestGas()
{
	CoordStruct const here{1000, 2000, 100};
	static TestSystemType type;
	type.BehavesLike = 1;
	TestSystem * const system = MakeSystem(type, here, here);
	ParticleTypeClass * const next = InertType(50);
	ParticleTypeClass * const first = InertType(50);
	first->NextParticle = AddType(next);
	first->NextParticleOffset = CoordStruct{5, 6, 7};
	ParticleClass * const done = MakeParticle(first, here, system);
	ParticleClass * const going = MakeParticle(first, here, system);
	system->Particles.AddItem(done);
	system->Particles.AddItem(going);
	done->RemainingEC = 1;
	going->RemainingEC = 5;
	done->Speed = 7.5f;
	done->Velocity = CoordStruct{1, 2, 3};
	int const destroyed = DestroyedObjects.Count;
	system->UpdateGas();
	CheckIs("gas: the next particle replaces the finished one", system->Particles.Count, 2);
	ParticleClass * const made = system->Particles.Items[1];
	Check("gas: the other particle stays first", system->Particles.Items[0] == going && going->RemainingEC == 4);
	Check("gas: the next particle's type and place", made->Type == next && made->Location == CoordStruct{1005, 2006, 107}
		&& made->StartCoords == CoordStruct{1005, 2006, 107} && made->TargetCoords == CoordStruct{0, 0, 0});
	Check("gas: speed and velocity carried over", made->Speed == 7.5f && made->Velocity == CoordStruct{1, 2, 3});
	Check("gas: the finished particle is gone", !done->IsAlive && DestroyedObjects.Count == destroyed + 1
		&& DestroyedObjects.Items[destroyed] == done);

	// Without a next particle it only goes.
	first->NextParticle = -1;
	going->RemainingEC = 1;
	system->UpdateGas();
	Check("gas: no next particle", system->Particles.Count == 1 && system->Particles.Items[0] == made && !going->IsAlive);
}

void TestSmoke()
{
	World & world = TheWorld();
	CoordStruct const here{1000, 2000, 100};
	CoordStruct const target{1200, 2000, 100};
	static TestSystemType type;
	type.BehavesLike = 0;
	type.HoldsWhat = AddType(InertType(5, 4.0f));
	type.SpawnFrames = 4;
	type.Slowdown = 0.5f;
	type.SpawnCutoff = 5.0f;
	type.SpawnRadius = 9;
	type.SpawnTranslucencyCutoff = 3.0f;
	TestSystem * const system = MakeSystem(type, here, target);
	Check("smoke: SpawnFrames from the type", system->SpawnFrames == 4.0f);

	// Frame 8, period 4: a particle within 9 of the system, 10 up.
	Unsorted::CurrentFrame = 8;
	world.Scenario.Random = Randomizer(21u);
	Randomizer twin(21u);
	int const first = twin.Random();
	int const second = twin.Random();
	twin.Random(); // the particle's EC
	system->UpdateSmoke();
	CheckIs("smoke: one particle", system->Particles.Count, 1);
	ParticleClass * const puff = system->Particles.Items[0];
	Check("smoke: placed by the two draws' remainders", puff->StartCoords
		== CoordStruct{1000 + first % 10, 2000 + second % 10, 110});
	Check("smoke: toward the system's target", puff->TargetCoords == target);
	Check("smoke: 25 more translucent past the cutoff", puff->Translucency == 0x19);
	Check("smoke: no slowing on the type's own frames", puff->Speed == 4.0f);
	Check("smoke: SpawnFrames grows by Slowdown", system->SpawnFrames == 4.5f && !system->TimeToDie);
	Check("smoke: draws", Synced(twin));

	// Frame 9, period 4 (4.5 truncated): nothing new.
	Unsorted::CurrentFrame = 9;
	system->UpdateSmoke();
	Check("smoke: off frame, nothing made", system->Particles.Count == 1 && puff->RemainingEC >= 3);
	Check("smoke: SpawnFrames 5", system->SpawnFrames == 5.0f && !system->TimeToDie);

	// Frame 10, period 5: the speed loses 0.35f per frame over the type's
	// SpawnFrames: 4 - 0.35f = 3.6500000060 chopped to the float
	// 3.6499998569 (nearest rounding gives 3.6500000954).
	Unsorted::CurrentFrame = 10;
	world.Scenario.Random = Randomizer(22u);
	system->UpdateSmoke();
	CheckIs("smoke: a second particle", system->Particles.Count, 2);
	Check("smoke: slower, chopped", system->Particles.Items[1]->Speed == 3.6499998569488525f);
	Check("smoke: past SpawnCutoff, told to die", system->SpawnFrames == 5.5f && system->TimeToDie);

	// Told to die: no more particles, SpawnFrames still grows.
	Unsorted::CurrentFrame = 12;
	system->UpdateSmoke();
	Check("smoke: told to die, none made", system->Particles.Count == 2 && system->SpawnFrames == 6.0f);

	// Not below 2; no translucency at the cutoff itself.
	static TestSystemType slow;
	slow.BehavesLike = 0;
	slow.SpawnFrames = 4;
	slow.Slowdown = 0.5f;
	slow.SpawnRadius = 9;
	slow.HoldsWhat = AddType(InertType(5, 2.2f));
	slow.SpawnTranslucencyCutoff = 5.0f;
	slow.SpawnCutoff = 100.0f;
	TestSystem * const crawler = MakeSystem(slow, here, target);
	crawler->SpawnFrames = 5.0f;
	Unsorted::CurrentFrame = 10;
	crawler->UpdateSmoke();
	Check("smoke: at least 2", crawler->Particles.Count == 1 && crawler->Particles.Items[0]->Speed == 2.0f);
	Check("smoke: no translucency at the cutoff", crawler->Particles.Items[0]->Translucency == 0);

	// An owner that is an object other than a building carries the
	// system; a foot in a tunnel stops the spawning.
	FakeFoot mole(AbstractType::Unit);
	mole.AbstractFlags = 0x7; // techno, object, foot
	mole.Location = CoordStruct{1500, 1500, 0};
	mole.TubeIndex = 0;
	CoordStruct moleAt;
	mole.GetCoords(&moleAt);
	TestSystem * const carried = MakeSystem(slow, here, target);
	carried->Owner = &mole;
	carried->SpawnDistanceToOwner = CoordStruct{10, 20, 30};
	carried->SpawnFrames = 5.0f;
	world.Scenario.Random = Randomizer(23u);
	twin = Randomizer(23u);
	carried->UpdateSmoke();
	Check("smoke: carried by its owner", carried->Location == CoordStruct{moleAt.X + 10, moleAt.Y + 20, moleAt.Z + 30});
	Check("smoke: a foot in a tunnel spawns nothing", carried->Particles.Count == 0 && Synced(twin));
	mole.TubeIndex = -1;
	carried->UpdateSmoke();
	Check("smoke: out of the tunnel it spawns", carried->Particles.Count == 1);

	FakeObject depot(AbstractType::Building);
	depot.AbstractFlags = 0x2;
	depot.Location = CoordStruct{500, 500, 0};
	TestSystem * const parked = MakeSystem(slow, here, target);
	parked->Owner = &depot;
	parked->TimeToDie = true;
	parked->UpdateSmoke();
	Check("smoke: a building owner does not carry it", parked->Location == here);

	// A finished particle with a next type splits in two, mirrored around
	// it by at least Radius / 8.
	ParticleTypeClass * const next = InertType(5, 1.0f);
	ParticleTypeClass * const parent = InertType(5, 1.0f);
	parent->Radius = 80;
	parent->NextParticle = AddType(next);
	TestSystem * const splitter = MakeSystem(slow, here, target);
	splitter->TimeToDie = true;
	ParticleClass * const old = MakeParticle(parent, here, splitter);
	splitter->Particles.AddItem(old);
	old->RemainingEC = 1;
	old->Speed = 6.5f;
	old->Translucency = 0x10;
	world.Scenario.Random = Randomizer(24u);
	twin = Randomizer(24u);
	int dx = twin.Random() % 10;
	dx = dx > 0 ? dx + 10 : dx - 10;
	int dy = twin.Random() % 10;
	dy = dy > 0 ? dy + 10 : dy - 10;
	twin.Random(); // the first's EC
	int const extraOne = twin.Random() % 6 != 0 ? 0x19 : 0;
	twin.Random(); // the second's EC
	int const extraTwo = twin.Random() % 6 != 0 ? 0x19 : 0;
	splitter->UpdateSmoke();
	CheckIs("smoke split: two particles", splitter->Particles.Count, 2);
	ParticleClass * const left = splitter->Particles.Items[0];
	ParticleClass * const right = splitter->Particles.Items[1];
	Check("smoke split: mirrored", left->StartCoords == CoordStruct{1000 + dx, 2000 + dy, 100}
		&& right->StartCoords == CoordStruct{1000 - dx, 2000 - dy, 100} && left->Type == next && right->Type == next);
	Check("smoke split: the speed carried", left->Speed == 6.5f && right->Speed == 6.5f);
	CheckIs("smoke split: the first's translucency", left->Translucency, 0x10 + extraOne);
	CheckIs("smoke split: the second's translucency", right->Translucency, 0x10 + extraTwo);
	Check("smoke split: the old one gone", !old->IsAlive);
	Check("smoke split: draws", Synced(twin));
}

void TestSpark()
{
	World & world = TheWorld();
	CoordStruct const here{1000, 2000, 300};
	int const savedDetail = GameOptionsClass::Instance.DetailLevel;
	ParticleTypeClass * const sparkType = InertType(5);
	sparkType->XVelocity = 5;
	sparkType->YVelocity = 7;
	sparkType->ZVelocityRange = 4;
	sparkType->MinZVelocity = 2;
	static TestSystemType type;
	type.BehavesLike = 3;
	type.HoldsWhat = AddType(sparkType);
	type.ParticleCap = 6;
	type.SparkSpawnFrames = 1;
	type.LightSize = 5;
	type.SpawnSparkPercentage = 0.5;

	// The last spark frame bursts without a draw: 3 to 5 sparks.
	GameOptionsClass::Instance.DetailLevel = 2;
	TestSystem * const system = MakeSystem(type, here, here);
	Check("spark: frames and light radius from the constructor", system->SparkSpawnFrames == 1
		&& system->SpotlightRadius == 29);
	int const lights = SpotlightClass::Array.Count;
	world.Scenario.Random = Randomizer(31u);
	Randomizer twin(31u);
	int const count = Abs32(twin.Random()) % 3 + 3;
	twin.Random();
	twin.Random();
	twin.Random();
	std::vector<double> expected;
	for (int i = 0; i < count; ++i) {
		twin.Random(); // the spark's EC
		expected.push_back(twin.Random() % 5);
		expected.push_back(twin.Random() % 7);
		expected.push_back(Abs32(twin.Random()) % 4 + 2);
	}
	double const fraction = TwinFraction(twin);
	system->UpdateSpark();
	CheckIs("spark: the burst", system->Particles.Count, count);
	bool directions = true;
	bool places = true;
	for (int i = 0; i < count && i < system->Particles.Count; ++i) {
		ParticleClass * const spark = system->Particles.Items[i];
		for (int axis = 0; axis < 3; ++axis) {
			directions = directions && Near(spark->Direction[axis], expected[static_cast<std::size_t>(i * 3 + axis)], 0.01);
		}
		places = places && spark->StartCoords == here && spark->TargetCoords == here;
	}
	Check("spark: each direction drawn, made a unit vector and scaled back", directions);
	Check("spark: all from the system", places);
	Check("spark: a light on the first spark frame at detail 2", SpotlightClass::Array.Count == lights + 1
		&& SpotlightClass::Array.Items[lights]->Size == 5 && SpotlightClass::Array.Items[lights]->Coords == here);
	Check("spark: out of frames, told to die", system->SparkSpawnFrames == 0 && system->TimeToDie);
	int const radius = fraction < 0.3 ? 26 : (fraction < 0.6 ? 32 : 29);
	CheckIs("spark: the light radius steps", system->SpotlightRadius, radius);
	Check("spark: draws", Synced(twin));
	delete SpotlightClass::Array.Items[lights];

	// Earlier frames burst when a draw is not above the percentage; the
	// burst's offsets bend every spark (unknown_bool_F9).
	static TestSystemType early;
	early.BehavesLike = 3;
	early.HoldsWhat = type.HoldsWhat;
	early.ParticleCap = 6;
	early.LightSize = 5;
	early.SparkSpawnFrames = 3;
	early.SpawnSparkPercentage = 2.0; // always
	GameOptionsClass::Instance.DetailLevel = 0;
	TestSystem * const bent = MakeSystem(early, here, here);
	bent->unknown_bool_F9 = true;
	world.Scenario.Random = Randomizer(32u);
	twin = Randomizer(32u);
	TwinFraction(twin);
	int const many = Abs32(twin.Random()) % 3 + 3;
	int const a = twin.Random();
	int const b = twin.Random();
	int const c = twin.Random();
	double const offset[3] = {static_cast<double>(b % 5), static_cast<double>(a % 7), static_cast<double>(c % 4)};
	bool bends = true;
	std::vector<double> drawn;
	for (int i = 0; i < many; ++i) {
		twin.Random();
		drawn.push_back(twin.Random() % 5);
		drawn.push_back(twin.Random() % 7);
		drawn.push_back(Abs32(twin.Random()) % 4 + 2);
	}
	TwinFraction(twin);
	bent->UpdateSpark();
	CheckIs("spark bent: the burst", bent->Particles.Count, many);
	for (int i = 0; i < many && i < bent->Particles.Count; ++i) {
		double const * const d = &drawn[static_cast<std::size_t>(i * 3)];
		double const length = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
		double const sum[3] = {d[0] + offset[0], d[1] + offset[1], d[2] + offset[2]};
		double const size = std::sqrt(sum[0] * sum[0] + sum[1] * sum[1] + sum[2] * sum[2]);
		for (int axis = 0; axis < 3; ++axis) {
			double const want = size == 0.0 ? sum[axis] * length : sum[axis] / size * length;
			bends = bends && Near(bent->Particles.Items[i]->Direction[axis], want, 0.01);
		}
	}
	Check("spark bent: the drawn direction bent by the burst's offsets, the length kept", bends);
	Check("spark bent: no light below detail 2", SpotlightClass::Array.Count == lights);
	Check("spark bent: frames left", bent->SparkSpawnFrames == 2 && !bent->TimeToDie);
	Check("spark bent: draws", Synced(twin));

	// No burst when the draw is above the percentage.
	early.SpawnSparkPercentage = -1.0;
	TestSystem * const idle = MakeSystem(early, here, here);
	world.Scenario.Random = Randomizer(33u);
	twin = Randomizer(33u);
	TwinFraction(twin);
	TwinFraction(twin);
	idle->UpdateSpark();
	Check("spark: no burst", idle->Particles.Count == 0 && idle->SparkSpawnFrames == 2 && Synced(twin));

	// The radius is kept within 17..41.
	idle->SpotlightRadius = 18;
	idle->SparkSpawnFrames = 5;
	for (unsigned seed = 40; seed < 80; ++seed) {
		world.Scenario.Random = Randomizer(seed);
		twin = Randomizer(seed);
		TwinFraction(twin);
		double const step = TwinFraction(twin);
		int const before = idle->SpotlightRadius;
		idle->UpdateSpark();
		int const want = step < 0.3 ? (before - 3 > 17 ? before - 3 : 17)
			: (step < 0.6 ? (before + 3 < 41 ? before + 3 : 41) : before);
		if (idle->SpotlightRadius != want) {
			Check("spark: radius step", false);
			break;
		}
		idle->SparkSpawnFrames = 5;
	}
	GameOptionsClass::Instance.DetailLevel = savedDetail;
}

void TestRailgun()
{
	World & world = TheWorld();
	CoordStruct const from{1000, 2000, 100};
	CoordStruct const to{1300, 2400, 100};
	ParticleTypeClass * const bead = InertType(5, 3.5f);
	static TestSystemType type;
	type.BehavesLike = 4;
	type.HoldsWhat = AddType(bead);
	type.ParticlesPerCoord = 0.01;
	type.Laser = true;
	type.LaserColor = ColorStruct{1, 2, 3};
	TestSystem * const system = MakeSystem(type, from, to);
	int const length = FPU::Ftol(Math::sqrt(250000.0));
	int const count = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(length), 0.01));
	int const lasers = LaserDrawClass::Array.Count;
	world.Scenario.Random = Randomizer(41u);
	Randomizer twin(41u);
	for (int i = 0; i < count * 8; ++i) {
		twin.Random(); // 3 placing, the EC, 3 bending, 1 for the speed
	}
	system->UpdateRailgun();
	CheckIs("railgun: Ftol(length * ParticlesPerCoord) particles", system->Particles.Count, count);
	Check("railgun: about 5", count >= 4 && count <= 5);
	bool along = true;
	bool across = true;
	bool speeds = true;
	float const countF = FPU::Chop_To_Float(static_cast<double>(count));
	for (int i = 0; i < count && i < system->Particles.Count; ++i) {
		ParticleClass * const bead = system->Particles.Items[i];
		float const t = FPU::Chop_To_Float(FPU::Chop_Divide(static_cast<double>(i), countF));
		CoordStruct want;
		LerpCoords(&want, &from, &to, t);
		along = along && bead->StartCoords == want;
		double const x = bead->Direction[0];
		double const y = bead->Direction[1];
		double const z = bead->Direction[2];
		across = across && Near(x * x + y * y + z * z, 1.0, 0.01) && Near(x * 0.6 + y * 0.8, 0.0, 0.01);
		speeds = speeds && bead->Speed == 3.5f;
	}
	Check("railgun: on the line, no spiral and no jitter", along);
	Check("railgun: unit directions across the beam", across);
	Check("railgun: no speed walk", speeds);
	Check("railgun: told to die", system->TimeToDie);
	Check("railgun: draws", Synced(twin));
	Check("railgun: a laser along the beam", LaserDrawClass::Array.Count == lasers + 1);
	if (LaserDrawClass::Array.Count == lasers + 1) {
		LaserDrawClass * const laser = LaserDrawClass::Array.Items[lasers];
		Check("railgun laser: ends", laser->Source == from && laser->Target == to);
		Check("railgun laser: colour and timing", laser->InnerColor.R == 1 && laser->InnerColor.G == 2
			&& laser->InnerColor.B == 3 && laser->Duration == 10 && !laser->Blinks && laser->Fades
			&& laser->StartIntensity == 0.5f);
		delete laser;
	}
	system->UpdateRailgun();
	Check("railgun: once only", system->Particles.Count == count && LaserDrawClass::Array.Count == lasers);

	// The speed's random walk: at most the VelocityPerturbationCoefficient
	// and at least minus the MovementPerturbationCoefficient (0 here: a
	// quirk, the walk never goes below the type's Velocity).
	static TestSystemType walking;
	walking.BehavesLike = 4;
	walking.HoldsWhat = type.HoldsWhat;
	walking.ParticlesPerCoord = 0.01;
	walking.VelocityPerturbationCoefficient = 1.0;
	TestSystem * const walker = MakeSystem(walking, from, to);
	world.Scenario.Random = Randomizer(42u);
	twin = Randomizer(42u);
	std::vector<float> wanted;
	float last = 0.0f;
	for (int i = 0; i < count; ++i) {
		for (int j = 0; j < 7; ++j) {
			twin.Random();
		}
		double const walk = FPU::Chop_Multiply(FPU::Chop_Subtract(FPU::Chop_Add(FPU::Chop_Multiply(
			static_cast<double>(twin.RandomRanged(0, 0x7FFFFFFE)), 4.656612877414201e-10), last), 0.5), 0.5);
		double step = 1.0 > walk ? walk : 1.0;
		if (!(step > -0.0)) {
			step = -0.0;
		}
		last = FPU::Chop_To_Float(step);
		wanted.push_back(FPU::Chop_To_Float(FPU::Chop_Add(last, 3.5f)));
	}
	walker->UpdateRailgun();
	bool walked = walker->Particles.Count == count;
	bool floor = true;
	for (int i = 0; i < count && walked; ++i) {
		walked = walker->Particles.Items[i]->Speed == wanted[static_cast<std::size_t>(i)];
		floor = floor && walker->Particles.Items[i]->Speed >= 3.5f && walker->Particles.Items[i]->Speed <= 4.5f;
	}
	Check("railgun walk: each speed from the last step", walked);
	Check("railgun walk: never below Velocity", floor);
	Check("railgun walk: draws", Synced(twin));
}

void TestFire()
{
	World & world = TheWorld();
	WaveClass::MakeTables();
	CoordStruct const base{1000, 2000, 0};
	static TestSystemType type;
	type.BehavesLike = 2;
	type.HoldsWhat = AddType(InertType(50));
	type.SpawnFrames = 13;

	// No owner: told to die, nothing made.
	TestSystem * const orphan = MakeSystem(type, base, base);
	Unsorted::CurrentFrame = 13;
	orphan->UpdateFire();
	Check("fire: no owner, told to die", orphan->TimeToDie && orphan->Particles.Count == 0);

	FakeObject mark(AbstractType::Unit);
	mark.Location = CoordStruct{1300, 2400, 0};
	FakeTechno tank(AbstractType::Unit);
	tank.IsAlive = true;
	tank.Location = base;
	tank.Target = &mark;
	tank.PrimaryFacing.ROT.Raw = 0x100;
	tank.PrimaryFacing.DesiredFacing.Raw = 0x3FFF;
	tank.PrimaryFacing.StartFacing.Raw = 0x3FFF;
	tank.PrimaryFacing.RotationTimer.StartTime = 13;
	tank.PrimaryFacing.RotationTimer.TimeLeft = 10;
	TestSystem * const flame = MakeSystem(type, CoordStruct{900, 1900, 0}, base);
	flame->Owner = &tank;
	CoordStruct aim;
	mark.GetCoords(&aim);
	int const reach = FPU::Ftol(Math::sqrt(static_cast<double>((aim.X - 1000) * (aim.X - 1000)
		+ (aim.Y - 2000) * (aim.Y - 2000))));

	// Facing 0x3FFF is angle 0: the target swings to the turret's line,
	// reach leptons along +X.
	world.Scenario.Random = Randomizer(51u);
	Randomizer twin(51u);
	twin.Random(); // the particle's EC
	twin.Random(); // its place among one
	flame->UpdateFire();
	double const zero = FPU::Chop_Multiply(0.0, -9.587672516830327e-05); // -0.0
	int const swungX = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(zero), reach), 1000.0));
	int const swungY = FPU::Ftol(FPU::Chop_Subtract(2000.0, FPU::Chop_Multiply(Math::sin(zero), reach)));
	Check("fire: the target swung with the turning turret", flame->TargetCoords == CoordStruct{swungX, swungY, 0});
	Check("fire: about 500 along X", swungX >= 1495 && swungX <= 1500 && swungY >= 1999 && swungY <= 2001);
	Check("fire: the system at the owner's FLH", flame->Location == base);
	// Frame 13 % 13: a particle one lepton up, aimed 4 * the sine table's
	// entry 13 (12) to the side (direction 2, right: +Y), over 200 away.
	CheckIs("fire: one particle", flame->Particles.Count, 1);
	if (flame->Particles.Count == 1) {
		ParticleClass * const tongue = flame->Particles.Items[0];
		Point2D const from{1000, 2000};
		Point2D const to{swungX, swungY};
		CheckIs("fire: the screen direction", ScreenDirection8(&from, &to), 2);
		Check("fire: from just above the system", tongue->StartCoords == CoordStruct{1000, 2000, 1});
		Check("fire: aimed beside the target by the wobble", tongue->TargetCoords == CoordStruct{swungX, swungY + 48, 0});
	}
	Check("fire: draws", Synced(twin));

	// Facing 0x7FFE (a quarter turn on): the target swings to about
	// reach leptons along +Y.
	tank.PrimaryFacing.DesiredFacing.Raw = 0x7FFE;
	tank.PrimaryFacing.StartFacing.Raw = 0x7FFE;
	Unsorted::CurrentFrame = 14; // not a spawn frame
	tank.PrimaryFacing.RotationTimer.StartTime = 14;
	flame->UpdateFire();
	double const angle = FPU::Chop_Multiply(static_cast<double>(0x7FFE - 0x3FFF), -9.587672516830327e-05);
	int const quarterY = FPU::Ftol(FPU::Chop_Subtract(2000.0, FPU::Chop_Multiply(Math::sin(angle), reach)));
	int const quarterX = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), reach), 1000.0));
	Check("fire: a quarter turn", flame->TargetCoords == CoordStruct{quarterX, quarterY, 0});
	Check("fire: about 500 along Y", quarterX >= 999 && quarterX <= 1002 && quarterY >= 2495 && quarterY <= 2500);
	CheckIs("fire: frame 14, nothing made", flame->Particles.Count, 1);

	// Frame 15: a third frame after a swing spawns; without a swing it does
	// not.
	Unsorted::CurrentFrame = 15;
	tank.PrimaryFacing.RotationTimer.StartTime = 15;
	flame->UpdateFire();
	CheckIs("fire: a third frame after a swing", flame->Particles.Count, 2);
	tank.PrimaryFacing.RotationTimer.TimeLeft = 0;
	Unsorted::CurrentFrame = 18;
	CoordStruct const kept = flame->TargetCoords;
	flame->UpdateFire();
	Check("fire: not turning, no swing and no spawn", flame->Particles.Count == 2 && flame->TargetCoords == kept);

	// A dead owner: told to die.
	tank.IsAlive = false;
	flame->UpdateFire();
	Check("fire: a dead owner", flame->TimeToDie);
}

// A surface whose locks are recorded. With Answer it hands out a few
// pixels; without, the lock fails. SpotlightClass::Draw (0x5FF850,
// converted in wave 14a) locks the screen, then the circle picture its
// size and radius pick (SurfaceCache): a failing picture lock stops it
// before a pixel is drawn, and the two locks tell where and which.
struct LockedSurface : Surface
{
	LockedSurface() : Surface(640, 400) {}
	void * Lock(int x, int y) override
	{
		++Locks;
		LockX = x;
		LockY = y;
		return Answer ? Pixels : nullptr;
	}
	bool Unlock() override
	{
		++Unlocks;
		return true;
	}
	int GetBytesPerPixel() const override { return 2; }
	int GetPitch() const override { return 1280; }
	bool Answer = false;
	int Locks = 0;
	int LockX = 0;
	int LockY = 0;
	int Unlocks = 0;
	unsigned short Pixels[4] = {};
};

struct LightScene
{
	LightScene()
	{
		TacticalClass::Instance = &Tactical;
		Tactical.TacticalPos = Point2D{-300, 0};
		TacticalClass::view_bound = RectangleStruct{0, 0, 640, 400};
		DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
		DSurface::Temp = &Screen;
		Screen.Answer = true;
		for (int i = 0; i < 74; ++i) {
			SpotlightClass::SurfaceCache[i] = &Pictures[i];
		}
		FPSCounter::CurrentFrameRate = 0;
		FPSCounter::ReducedEffects = false;
		Detail::MinFrameRate = 0;
	}
	~LightScene()
	{
		TacticalClass::Instance = nullptr;
		TacticalClass::view_bound = RectangleStruct{};
		DSurface::ViewBounds = RectangleStruct{};
		DSurface::Temp = nullptr;
		for (Surface *& surface : SpotlightClass::SurfaceCache) {
			surface = nullptr;
		}
	}
	// The picture locked since the last call (-1: none), the screen lock
	// counted with it.
	int Picked()
	{
		int picked = -1;
		for (int i = 0; i < 74; ++i) {
			if (Pictures[i].Locks != 0) {
				picked = picked == -1 ? i : -2;
				Pictures[i].Locks = 0;
			}
		}
		return picked;
	}
	TacticalClass Tactical{};
	LockedSurface Screen;
	LockedSurface Pictures[74];
};

void TestDraw()
{
	CoordStruct const here{1000, 2000, 100};
	static TestSystemType type;
	type.OneFrameLight = true;
	type.LightSize = 100;
	type.ParticleCap = 10;
	TestSystem * const system = MakeSystem(type, here, here);
	system->SpotlightRadius = 33;
	ParticleClass * const dummy = MakeParticle(InertType(), here, system);
	LightScene scene;
	int const lights = SpotlightClass::Array.Count;
	auto drawWith = [&](int count) {
		system->Particles.Clear();
		for (int i = 0; i < count; ++i) {
			system->Particles.AddItem(dummy);
		}
		scene.Screen.Locks = 0;
		scene.Screen.Unlocks = 0;
		system->DrawIt(nullptr, nullptr);
		return scene.Picked();
	};
	// The light's picture: radius 33 is RadiusScale 46, so picture
	// size * 46 / 64 (toward zero). Its place: here is (-117, 175 - rise)
	// on the screen (CoordsToScreen: -30000 / 256 and 45000 / 256 toward
	// zero, rise TacticalClass::AdjustForZ(100)), (183, 175 - rise) in the
	// view; the 255 x 127 square is centred on it, 128 left and 64 up.
	int const top = 175 - TacticalClass::AdjustForZ(100) - 64;
	CheckIs("draw: one light of 40, picture 40 * 46 / 64", drawWith(3), 28); // 0.3 is raised to 0.4
	Check("draw: at the light's place, the screen given back", scene.Screen.Locks == 1 && scene.Screen.LockX == 55
		&& scene.Screen.LockY == top && scene.Screen.Unlocks == 1);
	Check("draw: the light deleted again", SpotlightClass::Array.Count == lights);
	// 0.7 chopped is 0.69999999999999996; times 100 chops to
	// 69.999999999999986 (nearest: 70, picture 50): 69, picture 49.
	CheckIs("draw: 7 of 10, chopped", drawWith(7), 49);
	CheckIs("draw: over the cap (100)", drawWith(12), 71); // 1
	type.ParticleCap = 0; // count / 0 is infinite: 1
	CheckIs("draw: no cap (100)", drawWith(1), 71);
	type.ParticleCap = 10;
	type.LightSize = 33;
	CheckIs("draw: truncated (16)", drawWith(5), 11); // 16.5
	CheckIs("draw: no particles, no light", drawWith(0), -1);
	CheckIs("draw: no particles, the screen untouched", scene.Screen.Locks, 0);
	type.LightSize = 0;
	CheckIs("draw: no light size", drawWith(5), -1);
	type.LightSize = 100;
	type.OneFrameLight = false;
	CheckIs("draw: not a one-frame light", drawWith(5), -1);
	CheckIs("draw: not a one-frame light, the screen untouched", scene.Screen.Locks, 0);
	system->Particles.Clear();
}

// The fire particle's step for each draw remainder -14..4, Direction
// (1, 0.5, 0.25) at speed 10 (Python model; -10 and -5 give 7 and 8
// where nearest rounding gives 8 and 9).
int const FireStep[19][3] = {
	{7, 3, 1}, {7, 3, 1}, {7, 3, 1}, {7, 3, 1}, {7, 3, 1}, {8, 4, 2}, {8, 4, 2}, {8, 4, 2}, {8, 4, 2}, {8, 4, 2},
	{9, 4, 2}, {9, 4, 2}, {9, 4, 2}, {9, 4, 2}, {10, 5, 2}, {10, 5, 2}, {10, 5, 2}, {10, 5, 2}, {10, 5, 2},
};

void TestParticleBehaviours()
{
	World & world = TheWorld();
	CoordStruct const here{1000, 2000, 500};
	static TestSystemType holder;
	TestSystem * const system = MakeSystem(holder, here, here);
	Randomizer twin(0u);

	// UpdateBehavior: EC counts down; exactly 0 finishes.
	ParticleTypeClass * const inert = InertType();
	ParticleClass * const p = MakeParticle(inert, here, system);
	p->RemainingEC = 2;
	p->UpdateBehavior();
	Check("behaviour: EC down", p->RemainingEC == 1 && p->unknown_131 == 0);
	p->UpdateBehavior();
	Check("behaviour: EC 0 finishes", p->RemainingEC == 0 && p->unknown_131 == 1);
	p->unknown_131 = 0;
	p->UpdateBehavior();
	Check("behaviour: below 0 does not", p->RemainingEC == -1 && p->unknown_131 == 0);

	// Move: nothing for the other kinds; fire steps by its stored step
	// while it has speed.
	p->Move();
	Check("move: another kind stays", p->Location == here);
	ParticleTypeClass * const fireType = InertType();
	fireType->BehavesLike = 2;
	ParticleClass * const flame = MakeParticle(fireType, here, system);
	flame->unknown_coords_100 = CoordStruct{5, 6, 7};
	flame->Speed = 1.0f;
	flame->Move();
	Check("move: fire steps", flame->Location == CoordStruct{1005, 2006, 507} && flame->unknown_131 == 0);
	flame->Speed = 0.0f;
	flame->Move();
	Check("move: fire without speed stays", flame->Location == CoordStruct{1005, 2006, 507});

	// UpdateRailgun: Position steps by Direction * Speed (stored as
	// floats), the speed jitters by (draw - 0.5) / 10.
	ParticleTypeClass * const railType = InertType();
	railType->BehavesLike = 4;
	railType->ColorSpeed = 0.25;
	ParticleClass * const bead = MakeParticle(railType, CoordStruct{1000, 2000, 50}, system);
	bead->Direction[0] = 0.6f;
	bead->Direction[1] = 0.8f;
	bead->Direction[2] = 0.0f;
	bead->Speed = 10.0f;
	world.Scenario.Random = Randomizer(61u);
	twin = Randomizer(61u);
	double const jitter = TwinFraction(twin);
	double const colour = TwinFraction(twin);
	bead->UpdateRailgun();
	Check("railgun particle: moved 6 and 8", bead->Location == CoordStruct{1006, 2008, 50}
		&& bead->Position[0] == 1006.0f && bead->Position[1] == 2008.0f);
	Check("railgun particle: speed jitter", Near(bead->Speed, 10.0 + (jitter - 0.5) * 0.1, 1e-5));
	Check("railgun particle: colour factor", Near(bead->ColorFactor, colour * 0.05 + 0.25, 1e-9) && bead->ColorIndex == 0);
	Check("railgun particle: draws", Synced(twin));
	// The colour moves to the next entry past 1, and stops at the last but
	// one.
	railType->ColorList.AddItem(ColorStruct{1, 1, 1});
	railType->ColorList.AddItem(ColorStruct{2, 2, 2});
	railType->ColorList.AddItem(ColorStruct{3, 3, 3});
	bead->ColorFactor = 0.99;
	bead->UpdateRailgun();
	Check("railgun particle: next colour", bead->ColorIndex == 1 && bead->ColorFactor == 0.0);
	bead->ColorFactor = 0.99;
	bead->UpdateRailgun();
	Check("railgun particle: the last pair kept", bead->ColorIndex == 1 && bead->ColorFactor == 1.0);

	// UpdateSmoke: even frames only slow it and step its state.
	ParticleTypeClass * const smokeType = InertType();
	smokeType->BehavesLike = 1;
	smokeType->EndStateAI = 2;
	smokeType->DeleteOnStateLimit = true;
	smokeType->Deacc = 0.5f;
	ParticleClass * const puff = MakeParticle(smokeType, here, system);
	smokeType->StateAIAdvance = EveryFrame(puff);
	puff->StartStateAI = 0;
	puff->Speed = 5.0f;
	Unsorted::CurrentFrame = 4;
	world.Scenario.Random = Randomizer(62u);
	twin = Randomizer(62u);
	puff->UpdateSmoke();
	Check("smoke particle: a state step, slower", puff->StartStateAI == 1 && puff->Speed == 4.5f && puff->unknown_131 == 0);
	puff->UpdateSmoke();
	Check("smoke particle: the last state finishes it", puff->StartStateAI == 2 && puff->unknown_131 == 1
		&& puff->Speed == 4.0f);
	puff->Speed = 3.0f;
	puff->UpdateSmoke();
	Check("smoke particle: no slowing at 3", puff->Speed == 3.0f && puff->StartStateAI == 2);
	Check("smoke particle: no draws on even frames", Synced(twin));
	// Odd frames: one draw in four nudges X or Y by -1..1 (within 5);
	// Velocity.Z is 0.
	Unsorted::CurrentFrame = 5;
	bool nudges = true;
	for (unsigned seed = 1; seed < 40; ++seed) {
		puff->Velocity = CoordStruct{4, -5, 3};
		world.Scenario.Random = Randomizer(seed);
		twin = Randomizer(seed);
		CoordStruct want{4, -5, 0};
		if ((Abs32(twin.Random()) & 3) == 0) {
			if ((Abs32(twin.Random()) & 1) == 0) {
				want.X += Abs32(twin.Random()) % 3 - 1;
			} else {
				want.Y += Abs32(twin.Random()) % 3 - 1;
			}
			want.X = want.X > 5 ? 5 : want.X;
			want.Y = want.Y < -5 ? -5 : want.Y;
		}
		puff->UpdateSmoke();
		nudges = nudges && puff->Velocity == want && Synced(twin);
	}
	Check("smoke particle: odd-frame nudges", nudges);

	// UpdateFire: the step for the frame is Direction scaled by 1 + 0.02 *
	// (draw % 10 - 5), times the speed, truncated (FireStep).
	ParticleClass * const tongue = MakeParticle(fireType, here, system);
	fireType->Deacc = 1.0f;
	bool steps = true;
	for (unsigned seed = 1; seed < 60; ++seed) {
		tongue->Direction[0] = 1.0f;
		tongue->Direction[1] = 0.5f;
		tongue->Direction[2] = 0.25f;
		tongue->Speed = 10.0f;
		tongue->RemainingDC = 5;
		world.Scenario.Random = Randomizer(seed);
		twin = Randomizer(seed);
		int const step = twin.Random() % 10 - 5;
		tongue->UpdateFire();
		int const * const want = FireStep[step + 14];
		steps = steps && tongue->unknown_coords_100 == CoordStruct{want[0], want[1], want[2]} && tongue->Speed == 9.0f
			&& tongue->RemainingDC == 4;
	}
	Check("fire particle: the step table", steps);
	tongue->Speed = 0.0f;
	world.Scenario.Random = Randomizer(70u);
	twin = Randomizer(70u);
	tongue->UpdateFire();
	Check("fire particle: out of speed, finished, no draw", tongue->unknown_131 == 1 && tongue->Speed == 0.0f
		&& Synced(twin));
	// The states: 25 and 50 translucent on theirs, finished on the last
	// before slowing.
	ParticleTypeClass * const fadeType = InertType();
	fadeType->BehavesLike = 2;
	fadeType->EndStateAI = 3;
	fadeType->Translucent25State = 1;
	fadeType->Translucent50State = 2;
	fadeType->DeleteOnStateLimit = true;
	fadeType->Deacc = 1.0f;
	ParticleClass * const fading = MakeParticle(fadeType, here, system);
	fading->StateAIAdvance = EveryFrame(fading);
	fading->StartStateAI = 0;
	fading->Speed = 10.0f;
	fading->UpdateFire();
	Check("fire particle: state 1, 25 translucent", fading->StartStateAI == 1 && fading->Translucency == 0x19
		&& fading->Speed == 9.0f);
	fading->UpdateFire();
	Check("fire particle: state 2, 50 translucent", fading->StartStateAI == 2 && fading->Translucency == 0x32
		&& fading->Speed == 8.0f);
	fading->UpdateFire();
	Check("fire particle: the last state finishes before slowing", fading->StartStateAI == 3
		&& fading->unknown_131 == 1 && fading->Speed == 8.0f);

	// UpdateSpark: gravity twice on the step (once stored), then the step.
	world.Rules.Gravity = 1;
	ParticleTypeClass * const sparkType = InertType();
	sparkType->BehavesLike = 3;
	ParticleClass * const spark = MakeParticle(sparkType, here, system);
	spark->Direction[0] = 1.0f;
	spark->Direction[1] = 2.0f;
	spark->Direction[2] = 3.0f;
	world.Scenario.Random = Randomizer(63u);
	twin = Randomizer(63u);
	TwinFraction(twin);
	spark->UpdateSpark();
	Check("spark particle: falls", spark->Location == CoordStruct{1001, 2002, 501} && spark->Direction[2] == 2.0f
		&& spark->unknown_131 == 0);
	Check("spark particle: one draw (the colour)", Synced(twin));
	// Under the ground: set onto it and finished.
	spark->SetLocation(CoordStruct{1000, 2000, 2});
	spark->Direction[0] = 0.0f;
	spark->Direction[1] = 0.0f;
	spark->Direction[2] = -5.0f;
	spark->UpdateSpark();
	Check("spark particle: lands on the ground", spark->Location == CoordStruct{1000, 2000, 0} && spark->unknown_131 == 1);
	// More than 100 under it: left there, finished.
	spark->unknown_131 = 0;
	spark->SetLocation(CoordStruct{1000, 2000, -150});
	spark->Direction[2] = 0.0f;
	spark->UpdateSpark();
	Check("spark particle: deep under the ground", spark->Location == CoordStruct{1000, 2000, -152} && spark->unknown_131 == 1);
	world.Rules.Gravity = 0;

	// UpdateGas: odd frames step the state; even frames fall by the drift.
	ParticleTypeClass * const gasType = InertType();
	gasType->BehavesLike = 0;
	gasType->EndStateAI = 1;
	ParticleClass * const cloud = MakeParticle(gasType, here, system);
	gasType->StateAIAdvance = EveryFrame(cloud);
	cloud->RemainingDC = 3;
	Unsorted::CurrentFrame = 5;
	world.Scenario.Random = Randomizer(64u);
	twin = Randomizer(64u);
	cloud->UpdateGas();
	Check("gas particle: the state wraps without DeleteOnStateLimit", cloud->StartStateAI == 0 && cloud->unknown_131 == 0
		&& cloud->RemainingDC == 2);
	gasType->DeleteOnStateLimit = true;
	cloud->UpdateGas();
	Check("gas particle: the last state finishes it", cloud->StartStateAI == 1 && cloud->unknown_131 == 1);
	Check("gas particle: no draws on odd frames", Synced(twin));
	world.Rules.Gravity = 1;
	Unsorted::CurrentFrame = 6;
	bool falls = true;
	for (unsigned seed = 1; seed < 30; ++seed) {
		cloud->Velocity = CoordStruct{2, -2, 0};
		world.Scenario.Random = Randomizer(seed);
		twin = Randomizer(seed);
		CoordStruct want{2, -2, -1};
		if ((Abs32(twin.Random()) & 7) == 0) {
			if ((Abs32(twin.Random()) & 1) == 0) {
				want.X += Abs32(twin.Random()) % 3 - 1;
			} else {
				want.Y += Abs32(twin.Random()) % 3 - 1;
			}
			want.X = want.X > 2 ? 2 : want.X;
			want.Y = want.Y < -2 ? -2 : want.Y;
		}
		cloud->UpdateGas();
		falls = falls && cloud->Velocity == want && cloud->Drift[0] == 0.0f && cloud->Drift[1] == 0.0f
			&& cloud->Drift[2] == -3.0f && Synced(twin);
	}
	Check("gas particle: even frames: drift -2 - gravity, sinking, nudged", falls);
	cloud->Velocity = CoordStruct{0, 0, -5};
	cloud->UpdateGas();
	Check("gas particle: sinking stops at -5", cloud->Velocity.Z == -5);
	cloud->SetLocation(CoordStruct{1000, 2000, 3});
	cloud->UpdateGas();
	Check("gas particle: near the ground it stops sinking", cloud->Velocity.Z == 0);
	world.Rules.Gravity = 0;

	// MoveGas: the wind on every (10 / WindEffect)th frame; odd frames
	// add the drift, sink by up to 2 toward 5 above the ground and add
	// the velocity, kept 5 above the ground.
	world.Rules.WindDirection = 2;
	gasType->WindEffect = 5;
	cloud->SetLocation(CoordStruct{1000, 2000, 100});
	cloud->Drift[0] = 1.5f;
	cloud->Drift[1] = -2.5f;
	cloud->Velocity = CoordStruct{1, 2, -1};
	Unsorted::CurrentFrame = 7;
	cloud->Move();
	Check("move gas: odd frame", cloud->Location == CoordStruct{1002, 1999, 97});
	Unsorted::CurrentFrame = 8;
	cloud->MoveGas();
	Check("move gas: the wind", cloud->Location == CoordStruct{1004, 1999, 97});
	gasType->WindEffect = 11; // 10 / 11 is 0: no wind
	cloud->MoveGas();
	Check("move gas: too much wind effect, none", cloud->Location == CoordStruct{1004, 1999, 97});
	cloud->SetLocation(CoordStruct{1000, 2000, 6});
	cloud->Drift[0] = 0.0f;
	cloud->Drift[1] = 0.0f;
	cloud->Velocity = CoordStruct{0, 0, -3};
	Unsorted::CurrentFrame = 7;
	cloud->MoveGas();
	Check("move gas: kept 5 above the ground", cloud->Location == CoordStruct{1000, 2000, 5});

	// MoveSmoke: the wind times WindEffect, up by the truncated speed,
	// plus the velocity.
	smokeType->WindEffect = 3;
	puff->SetLocation(CoordStruct{1000, 2000, 100});
	puff->Speed = 2.7f;
	puff->Velocity = CoordStruct{1, 1, 1};
	puff->unknown_131 = 0;
	puff->Move();
	Check("move smoke", puff->Location == CoordStruct{1007, 2001, 103});
	// Under a bridge deck, too close below it: finished, not moved.
	CellClass & cell = world.At(1007 >> 8, 2001 >> 8);
	cell.Flags |= 0x100u;
	int const deck = MapClass::Instance.GetZPos(CoordStruct{1007, 2001, 0}) + InitialValues::g_ac4a0c;
	double const limit = deck - InitialValues::g_ac4a18 * 2.5;
	int const height = static_cast<int>(limit) - 2; // the move takes it above the limit
	puff->SetLocation(CoordStruct{1007, 2001, height});
	puff->Velocity = CoordStruct{0, 0, 1};
	puff->Speed = 2.0f;
	puff->MoveSmoke();
	Check("move smoke: up into the deck, finished, not moved", puff->unknown_131 == 1
		&& puff->Location == CoordStruct{1007, 2001, height});
	puff->unknown_131 = 0;
	puff->SetLocation(CoordStruct{1007, 2001, 0});
	puff->MoveSmoke();
	Check("move smoke: well under the deck it moves", puff->unknown_131 == 0 && puff->Location == CoordStruct{1013, 2001, 3});
	cell.Flags &= ~0x100u;
	world.Rules.WindDirection = 0;
}

} // namespace

int main()
{
	TheWorld();
	bool const savedActive = Game::IsActive;
	Game::IsActive = false; // particles and systems stay in limbo
	TestLerp();
	TestWaveTables();
	TestAddItem();
	TestSpawnAmong();
	TestUpdate();
	TestGas();
	TestSmoke();
	TestSpark();
	TestRailgun();
	TestFire();
	TestDraw();
	TestParticleBehaviours();
	Game::IsActive = savedActive;
	Unsorted::CurrentFrame = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
