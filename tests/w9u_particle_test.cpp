// Particles, particle systems and their types.
// VERIFIES 0x62DC50 (ParticleSystemClass::ParticleSystemClass)
// VERIFIES 0x62E070 (ParticleSystemClass::~ParticleSystemClass)
// VERIFIES 0x630230 (ParticleSystemClass::~ParticleSystemClass, deleting)
// VERIFIES 0x62E380 (ParticleSystemClass::SpawnParticle, of the type's own particle)
// VERIFIES 0x62E430 (ParticleSystemClass::SpawnParticle, of a given type)
// VERIFIES 0x62B5E0 (ParticleClass::ParticleClass)
// VERIFIES 0x62D9A0 (ParticleClass::~ParticleClass, deleting)
// VERIFIES 0x62D710 (ParticleClass::GetFoundationData)
// VERIFIES 0x645950 (ParticleTypeClass::~ParticleTypeClass, deleting)
// VERIFIES 0x644E40 (ParticleTypeClass::~ParticleTypeClass, the plain body)
// VERIFIES 0x645620 (ParticleTypeClass::GetClassID)
// VERIFIES 0x6458B0 (ParticleTypeClass::PointerExpired)
// VERIFIES 0x645920 (ParticleTypeClass::WhatAmI)
// VERIFIES 0x645910 (ParticleTypeClass::Size)
// VERIFIES 0x6454E0 (ParticleTypeClass::ComputeCRC)
// VERIFIES 0x645930 (ParticleTypeClass::SpawnAtMapCoords)
// VERIFIES 0x645940 (ParticleTypeClass::CreateObject)
// VERIFIES 0x6458D0 (ParticleTypeClass::FindBehavesLike)
// VERIFIES 0x6440A0 (ParticleSystemTypeClass::ParticleSystemTypeClass)
// VERIFIES 0x644960 (ParticleSystemTypeClass::~ParticleSystemTypeClass, deleting)
// VERIFIES 0x644250 (ParticleSystemTypeClass::~ParticleSystemTypeClass, the plain body)
// VERIFIES 0x644700 (ParticleSystemTypeClass::ComputeCRC)
// VERIFIES 0x644850 (ParticleSystemTypeClass::FindBehavesLike)
// Expected values worked out by hand from the pseudocode and the
// disassembly. Random draws are checked against a second generator with
// the same seed; the unit vector against the game's own square root of a
// hand-computed sum (300, 400, 0 has length 500).
#include "fakes.h"

#include "cell/cellclass.h"
#include "color/colorstruct.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "map/mapclass.h"
#include "object/pointerexpirednotification.h"
#include "particle/particleclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "particle/particletypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "trigger/destroyedobjects.h"
#include "types/warheadtypeclass.h"

#include <cstddef>
#include <cstdio>
#include <cstring>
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

struct World
{
	World() : Cells(0x40000, nullptr), Storage(16)
	{
		ScenarioClass::Instance = &Scenario;
		RulesClass::Instance = &Rules;
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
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

// The slots of the two classes that have no converted body yet.
struct TestParticle : ParticleClass
{
	using ParticleClass::ParticleClass;
	~TestParticle() override { ++Destroyed; }
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
	int vt_entry_1E8() override { return 0; }
	DamageState ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *) override { return DamageState::Unaffected; }
	static int Destroyed;
};
int TestParticle::Destroyed = 0;

struct TestSystem : ParticleSystemClass
{
	using ParticleSystemClass::ParticleSystemClass;
	void Update() override {}
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
	DamageState ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *) override { return DamageState::Unaffected; }
};

struct TestSystemType : ParticleSystemTypeClass
{
	using ParticleSystemTypeClass::ParticleSystemTypeClass;
	bool LoadFromINI(INIClass *) override { return false; }
};

int Listed(DynamicVectorClass<AbstractClass *> const & list, AbstractClass const * object)
{
	int count = 0;
	for (int i = 0; i < list.Count; ++i) {
		count += list.Items[i] == object ? 1 : 0;
	}
	return count;
}

void TestParticleType()
{
	TheWorld();
	static ParticleTypeClass type;
	Check("particle type: kind", type.WhatAmI() == AbstractType::ParticleType && static_cast<int>(type.WhatAmI()) == 0x17);
	CheckIs("particle type: size", type.Size(), 0x318);
	ClassID id{};
	Check("particle type: class id", type.GetClassID(&id) == 0 && id.Data1 == 0x703E044Bu && id.Data2 == 0x0FB1
		&& id.Data3 == 0x11D2 && id.Data4[0] == 0x81 && id.Data4[1] == 0x72 && id.Data4[2] == 0x00 && id.Data4[3] == 0x60
		&& id.Data4[4] == 0x08 && id.Data4[5] == 0x05 && id.Data4[6] == 0x5B && id.Data4[7] == 0xB5);
	Check("particle type: class id without a place", static_cast<int>(type.GetClassID(nullptr)) == static_cast<int>(0x80004003u));
	CellStruct cell{1, 2};
	Check("particle type: not spawned, not made", !type.SpawnAtMapCoords(&cell, nullptr) && type.CreateObject(nullptr) == nullptr);

	// PointerExpired: only the warhead.
	static WarheadTypeClass warhead, other;
	type.Warhead = &warhead;
	type.PointerExpired(&other, true);
	Check("particle type: another pointer", type.Warhead == &warhead);
	type.PointerExpired(&warhead, false);
	Check("particle type: its warhead is forgotten", type.Warhead == nullptr);

	// The checksum, field by field in the executable's order.
	type.MaxDC = 11;
	type.MaxEC = 12;
	type.Damage = 13;
	type.StartFrame = 14;
	type.NumLoopFrames = 15;
	type.Translucency = 16;
	type.WindEffect = 17;
	type.Velocity = 1.5f;
	type.Deacc = 2.5f;
	type.Radius = 18;
	type.DeleteOnStateLimit = true;
	type.EndStateAI = 19;
	type.StartStateAI = 20;
	type.StateAIAdvance = 21;
	type.FinalDamageState = 22;
	type.Translucent25State = 0xF0; // hashed as the int 240, not as a byte
	type.Translucent50State = 24;
	type.Normalized = true;
	type.NextParticle = 25;
	type.BehavesLike = 3;
	type.ColorSpeed = 0.125;
	CRCEngine got;
	type.ComputeCRC(got);
	CRCEngine want;
	type.AbstractTypeClass::ComputeCRC(want);
	want(11);
	want(12);
	want(13);
	want(14);
	want(15);
	want(16);
	want(17);
	want(1.5f);
	want(2.5f);
	want(18);
	want(true);
	want(static_cast<char>(19));
	want(static_cast<char>(20));
	want(static_cast<char>(21));
	want(240);
	want(24);
	want(true);
	want(25);
	want(3);
	want(0.125);
	Check("particle type: checksum", got() == want());
	// FinalDamageState is not part of it.
	type.FinalDamageState = 99;
	CRCEngine again;
	type.ComputeCRC(again);
	Check("particle type: FinalDamageState is left out", again() == want());
	type.ColorSpeed = 0.25;
	CRCEngine changed;
	type.ComputeCRC(changed);
	Check("particle type: the colour speed counts", changed() != want());

	// The behaviour names.
	CheckIs("behaves like: Gas", ParticleTypeClass::FindBehavesLike("gas"), 0);
	CheckIs("behaves like: Smoke", ParticleTypeClass::FindBehavesLike("SMOKE"), 1);
	CheckIs("behaves like: Fire", ParticleTypeClass::FindBehavesLike("Fire"), 2);
	CheckIs("behaves like: Spark", ParticleTypeClass::FindBehavesLike("Spark"), 3);
	CheckIs("behaves like: Railgun", ParticleTypeClass::FindBehavesLike("Railgun"), 4);
	CheckIs("behaves like: unknown", ParticleTypeClass::FindBehavesLike("Laser"), -1);

	// The destructor: out of the type listeners (one entry) and Array.
	ParticleTypeClass * const dying = new ParticleTypeClass;
	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidType.Array;
	int const listedBefore = Listed(listeners, dying);
	ParticleTypeClass::Array.AddItem(dying);
	ParticleTypeClass::Array.AddItem(&type);
	int const count = ParticleTypeClass::Array.Count;
	listeners.AddItem(dying); // one entry for the destructor to take out
	std::uintptr_t const address = reinterpret_cast<std::uintptr_t>(dying);
	delete dying;
	Check("particle type destructor: left the array", ParticleTypeClass::Array.Count == count - 1
		&& ParticleTypeClass::Array.Items[count - 2] == &type);
	Check("particle type destructor: one listener entry gone",
		Listed(listeners, reinterpret_cast<AbstractClass *>(address)) <= listedBefore);
	ParticleTypeClass::Array.Count = count - 2;
}

void TestSystemTypeClass()
{
	TheWorld();
	int const before = ParticleSystemTypeClass::Array.Count;
	static TestSystemType type("W9U_PSYS");
	Check("system type ctor: listed", ParticleSystemTypeClass::Array.Count == before + 1
		&& ParticleSystemTypeClass::Array.Items[before] == &type);
	Check("system type ctor: the indices", type.HoldsWhat == -1 && type.BehavesLike == -1 && type.Lifetime == -1);
	Check("system type ctor: spawning", !type.Spawns && type.SpawnFrames == 1 && type.Slowdown == 0.0f
		&& type.ParticleCap == 50 && type.SpawnRadius == 0 && type.SpawnCutoff == 0.0f && type.SpawnTranslucencyCutoff == 0.0f);
	Check("system type ctor: the spiral", type.ParticlesPerCoord == 0.1 && type.SpiralDeltaPerCoord == 0.025
		&& type.SpiralRadius == 25.0);
	Check("system type ctor: the rest is zero", type.SpawnDirection[0] == 0.0f && type.SpawnDirection[1] == 0.0f
		&& type.SpawnDirection[2] == 0.0f && type.PositionPerturbationCoefficient == 0.0
		&& type.MovementPerturbationCoefficient == 0.0 && type.VelocityPerturbationCoefficient == 0.0
		&& type.SpawnSparkPercentage == 0.0 && type.SparkSpawnFrames == 0 && type.LightSize == 0
		&& type.LaserColor.R == 0 && type.LaserColor.G == 0 && type.LaserColor.B == 0 && !type.Laser && !type.OneFrameLight);
	Check("system type ctor: a logic type", type.IsLogic);
	Check("system type ctor: the name", std::strcmp(type.ID, "W9U_PSYS") == 0);

	// The checksum.
	type.HoldsWhat = 3;
	type.Spawns = true;
	type.SpawnFrames = 4;
	type.Slowdown = 0.5f;
	type.ParticleCap = 5;
	type.SpawnRadius = 6;
	type.SpawnCutoff = 0.25f;
	type.SpawnTranslucencyCutoff = 0.75f;
	type.BehavesLike = 2;
	type.Lifetime = 7;
	CRCEngine got;
	type.ParticleSystemTypeClass::ComputeCRC(got);
	CRCEngine want;
	type.AbstractTypeClass::ComputeCRC(want);
	want(3);
	want(true);
	want(4);
	want(0.5f);
	want(5);
	want(6);
	want(0.25f);
	want(0.75f);
	want(2);
	want(7);
	Check("system type: checksum", got() == want());
	type.SparkSpawnFrames = 9; // not part of it
	CRCEngine again;
	type.ParticleSystemTypeClass::ComputeCRC(again);
	Check("system type: the spark frames are left out", again() == want());

	// The behaviour names: Smoke and Gas the other way round from the
	// particle types' table.
	CheckIs("system behaves like: Smoke", ParticleSystemTypeClass::FindBehavesLike("smoke"), 0);
	CheckIs("system behaves like: Gas", ParticleSystemTypeClass::FindBehavesLike("GAS"), 1);
	CheckIs("system behaves like: Fire", ParticleSystemTypeClass::FindBehavesLike("Fire"), 2);
	CheckIs("system behaves like: Spark", ParticleSystemTypeClass::FindBehavesLike("Spark"), 3);
	CheckIs("system behaves like: Railgun", ParticleSystemTypeClass::FindBehavesLike("railgun"), 4);
	CheckIs("system behaves like: unknown", ParticleSystemTypeClass::FindBehavesLike(""), -1);

	// The destructor.
	TestSystemType * const dying = new TestSystemType("W9U_PSYS2");
	Check("system type: a second one", ParticleSystemTypeClass::Array.Count == before + 2);
	delete dying;
	Check("system type destructor: left the array", ParticleSystemTypeClass::Array.Count == before + 1
		&& ParticleSystemTypeClass::Array.Items[before] == &type);
}

void TestParticles()
{
	World & world = TheWorld();
	bool const savedActive = Game::IsActive;
	Game::IsActive = false; // the particles stay in limbo: nothing is drawn or listed for logic
	static ParticleTypeClass type;
	type.Velocity = 10.5f;
	type.StateAIAdvance = 7;
	type.StartStateAI = 3;
	type.Translucency = 0x125; // only the low byte is kept
	type.MaxDC = 0x10005;      // only the low word
	type.MaxEC = 40;
	type.BehavesLike = 0;
	type.Normalized = false;
	type.FinalDamageState = 3;
	world.At(3, 7); // under (1000, 2000): level 0, flat
	static TestSystem system;
	int const before = ParticleClass::Array.Count;

	// The foundation: the terminator alone.
	{
		static TestParticle bare;
		CellStruct const * const data = bare.GetFoundationData(false);
		Check("foundation: the terminator alone", data != nullptr && data[0].X == 0x7FFF && data[0].Y == 0x7FFF
			&& bare.GetFoundationData(true) == data);
	}

	CoordStruct const coords{1000, 2000, 50};
	CoordStruct const target{1300, 2400, 50};
	world.Scenario.Random = Randomizer(11u);
	Randomizer twin(11u);
	{
		TestParticle particle(&type, &coords, &target, &system);
		Check("particle: listed", ParticleClass::Array.Count == before + 1 && ParticleClass::Array.Items[before] == &particle);
		Check("particle: type, system, speed", particle.Type == &type && particle.ParticleSystem == &system
			&& particle.Speed == 10.5f);
		Check("particle: the two positions kept", particle.StartCoords.X == 1000 && particle.StartCoords.Y == 2000
			&& particle.StartCoords.Z == 50 && particle.TargetCoords.X == 1300 && particle.TargetCoords.Y == 2400
			&& particle.TargetCoords.Z == 50);
		Check("particle: position as floats", particle.Position[0] == 1000.0f && particle.Position[1] == 2000.0f
			&& particle.Position[2] == 50.0f);
		Check("particle: the constants", particle.Drift[2] == -1.0f && particle.Drift[1] == 0.0f && particle.Drift[0] == 0.0f
			&& particle.Velocity.X == 0 && particle.Velocity.Y == 0 && particle.Velocity.Z == 0
			&& particle.unknown_coords_100.X == 0 && particle.unknown_coords_100.Y == 0 && particle.unknown_coords_100.Z == 0);
		Check("particle: the state bytes", particle.StateAIAdvance == 7 && particle.StartStateAI == 3
			&& particle.Translucency == 0x25 && particle.unknown_12D == 0 && particle.unknown_130 == 0
			&& particle.unknown_131 == 0);
		// The unit vector: (300, 400, 0) / 500.
		double const length = Math::sqrt(250000.0);
		Check("particle: direction", particle.Direction[0] == FPU::Chop_To_Float(FPU::Chop_Divide(300.0, length))
			&& particle.Direction[1] == FPU::Chop_To_Float(FPU::Chop_Divide(400.0, length)) && particle.Direction[2] == 0.0f);
		Check("particle: direction is about (0.6, 0.8)", particle.Direction[0] > 0.5999f && particle.Direction[0] < 0.6001f
			&& particle.Direction[1] > 0.7999f && particle.Direction[1] < 0.8001f);
		// MaxDC's low word; MaxEC plus |draw % MaxEC|.
		int draw = twin.Random();
		int remainder = draw % 40;
		if (remainder < 0) {
			remainder = -remainder;
		}
		CheckIs("particle: RemainingDC", particle.RemainingDC, 5);
		CheckIs("particle: RemainingEC", particle.RemainingEC, 40 + remainder);
		Check("particle: one draw", world.Scenario.Random.Random() == twin.Random());
		Check("particle: stands at the coordinates", particle.Location.X == 1000 && particle.Location.Y == 2000
			&& particle.Location.Z == 50);
		Check("particle: no colour without a list", particle.Color.R == 0 && particle.Color.G == 0 && particle.Color.B == 0);
		Check("particle: in limbo while the game is not running", particle.InLimbo);
	}
	Check("particle destructor: left the array", ParticleClass::Array.Count == before);

	// The same place and target: no length, the vector is left (zero).
	{
		TestParticle still(&type, &coords, &coords, &system);
		Check("particle: no direction to itself", still.Direction[0] == 0.0f && still.Direction[1] == 0.0f
			&& still.Direction[2] == 0.0f);
	}

	// Below the ground: lifted to it.
	{
		world.At(3, 7).Level = 2;
		int const ground = MapClass::Instance.GetZPos(coords);
		Check("the ground is above the particle", ground > 50);
		TestParticle low(&type, &coords, &target, &system);
		CheckIs("particle: lifted to the ground", low.Location.Z, ground);
		Check("particle: the kept position is not lifted", low.StartCoords.Z == 50 && low.Position[2] == 50.0f);
		world.At(3, 7).Level = 0;
	}

	// Smoke drifts: the speed gains the draw's remainder by 2.
	{
		type.BehavesLike = 1;
		world.Scenario.Random = Randomizer(12u);
		twin = Randomizer(12u);
		TestParticle smoke(&type, &coords, &target, &system);
		int const drift = twin.Random() % 2;
		Check("smoke: the speed drifts by -1, 0 or 1", smoke.Speed == 10.5f + static_cast<float>(drift));
		type.BehavesLike = 0;
	}
	// A railgun particle: MaxEC plus |draw % 10|.
	{
		type.BehavesLike = 4;
		world.Scenario.Random = Randomizer(13u);
		twin = Randomizer(13u);
		TestParticle rail(&type, &coords, &target, &system);
		int remainder = twin.Random() % 10;
		if (remainder < 0) {
			remainder = -remainder;
		}
		CheckIs("railgun: RemainingEC", rail.RemainingEC, 40 + remainder);
		type.BehavesLike = 0;
	}
	// A MaxEC of 0 (a division fault in the original): no remainder.
	{
		type.MaxEC = 0;
		TestParticle none(&type, &coords, &target, &system);
		CheckIs("MaxEC 0: RemainingEC", none.RemainingEC, 0);
		type.MaxEC = 40;
	}

	// Normalized: the frames on the way per state. Direction (0.6, 0.8)
	// at speed 10.5 covers 6 and 8 whole leptons a frame; 300 / 6 = 50 and
	// 400 / 8 = 50 frames; with 4 states (FinalDamageState 3): 50 / 4 + 1
	// = 13.5, truncated.
	{
		type.Normalized = true;
		TestParticle normal(&type, &coords, &target, &system);
		CheckIs("normalized: frames per state", normal.StateAIAdvance, 13);
		// Along Y only (dx 0): 400 leptons at 10 a frame (direction 1.0 x
		// 10.5 = 10.5, truncated): 40 frames; 40 / 4 + 1 = 11.
		CoordStruct const north{1000, 2400, 50};
		TestParticle alongY(&type, &coords, &north, &system);
		CheckIs("normalized: along Y only", alongY.StateAIAdvance, 11);
		// No movement at all: 9999 / 4 + 1 = 2500.75; the low byte of 2500.
		TestParticle nowhere(&type, &coords, &coords, &system);
		CheckIs("normalized: no movement", nowhere.StateAIAdvance, 2500 & 0xFF);
		// The shorter axis decides: X 300 / 6 = 50, Y 80 / 1 (0.2577 x 10.5
		// = 2.7, truncated to 2): direction (300, 80) / 310.48.. = (0.966,
		// 0.2577): X 0.966 x 10.5 = 10.1 -> 10: 30 frames; Y 80 / 2 = 40:
		// 30 / 4 + 1 = 8.5.
		CoordStruct const east{1300, 2080, 50};
		TestParticle shorter(&type, &coords, &east, &system);
		CheckIs("normalized: the fewer frames decide", shorter.StateAIAdvance, 8);
		type.Normalized = false;
	}

	// The colour: the list's first entry when both start colours are
	// black; else a blend of the start colours by a drawn fraction.
	{
		type.ColorList.AddItem(ColorStruct{10, 20, 30});
		type.ColorList.AddItem(ColorStruct{40, 50, 60});
		TestParticle listed(&type, &coords, &target, &system);
		Check("colour: the list's first entry", listed.Color.R == 10 && listed.Color.G == 20 && listed.Color.B == 30);
		type.StartColor1 = ColorStruct{100, 0, 40};
		type.StartColor2 = ColorStruct{200, 80, 40};
		world.Scenario.Random = Randomizer(14u);
		twin = Randomizer(14u);
		TestParticle blended(&type, &coords, &target, &system);
		twin.Random(); // RemainingEC's draw
		int const draw = twin.RandomRanged(0, 0x7FFFFFFE);
		float const amount = FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(draw), 4.656612877414201e-10));
		ColorStruct want;
		BlendColors(&want, &type.StartColor1, &type.StartColor2, amount);
		Check("colour: a blend of the start colours", blended.Color.R == want.R && blended.Color.G == want.G
			&& blended.Color.B == want.B);
		Check("colour: between the two", blended.Color.R >= 100 && blended.Color.B == 40);
		// Only the second start colour set counts too.
		type.StartColor1 = ColorStruct{0, 0, 0};
		type.StartColor2 = ColorStruct{0, 0, 1};
		TestParticle second(&type, &coords, &target, &system);
		Check("colour: a second start colour alone blends", second.Color.R == 0 && second.Color.G == 0 && second.Color.B <= 1);
		type.StartColor2 = ColorStruct{0, 0, 0};
		type.ColorList.Count = 0;
	}
	Check("particles: all gone again", ParticleClass::Array.Count == before);
	Game::IsActive = savedActive;
}

void TestSystemClass()
{
	World & world = TheWorld();
	bool const savedActive = Game::IsActive;
	Game::IsActive = false;
	int const savedDestroyed = DestroyedObjects.Count;
	static TestSystemType type("W9U_PSYS3");
	type.SpawnFrames = 7;
	type.Lifetime = 90;
	type.SparkSpawnFrames = 4;
	static HouseClass house;
	DynamicVectorClass<AbstractClass *> & objects = PointerExpiredNotification::NotifyInvalidObject.Array;
	int const before = ParticleSystemClass::Array.Count;
	CoordStruct const coords{1000, 2000, 30};
	CoordStruct const aim{5000, 6000, 70};

	// No target, no owner.
	{
		TestSystem * const system = new TestSystem(&type, coords, nullptr, nullptr, aim, &house);
		Check("system: listed", ParticleSystemClass::Array.Count == before + 1
			&& ParticleSystemClass::Array.Items[before] == system);
		CheckIs("system: twice among the object listeners", Listed(objects, system), 2);
		Check("system: from the type", system->Type == &type && system->SpawnFrames == 7.0f
			&& system->Lifetime == 90 && system->SparkSpawnFrames == 4 && system->SpotlightRadius == 29);
		Check("system: the given target coordinates", system->TargetCoords.X == 5000 && system->TargetCoords.Y == 6000
			&& system->TargetCoords.Z == 70);
		Check("system: no owner, no target", system->Owner == nullptr && system->Target == nullptr
			&& system->OwnerHouse == &house && !system->TimeToDie && !system->unknown_bool_F9);
		Check("system: no particles, no distance", system->Particles.Count == 0 && system->SpawnDistanceToOwner.X == 0
			&& system->SpawnDistanceToOwner.Y == 0 && system->SpawnDistanceToOwner.Z == 0);
		std::uintptr_t const address = reinterpret_cast<std::uintptr_t>(system);
		delete system;
		Check("system destructor: left the array", ParticleSystemClass::Array.Count == before);
		CheckIs("system destructor: both listener entries gone", Listed(objects, reinterpret_cast<AbstractClass *>(address)), 0);
	}

	// A target: its coordinates; a cell on a bridge is lifted.
	{
		world.At(4, 8).Flags = 0x100; // under (1100, 2100)
		FakeObject spot(AbstractType::Cell);
		spot.Location = CoordStruct{1100, 2100, 5};
		TestSystem * const system = new TestSystem(&type, coords, &spot, nullptr, aim, nullptr);
		Check("system: the target", system->Target == &spot && system->Owner == nullptr);
		Check("system: a bridge cell's coordinates are lifted", system->TargetCoords.X == 1100 && system->TargetCoords.Y == 2100
			&& system->TargetCoords.Z == 5 + InitialValues::g_ac4a8c);
		delete system;
		// Any other kind on the same cell is not lifted; nor a cell
		// without the flag.
		FakeObject thing(AbstractType::Terrain);
		thing.Location = CoordStruct{1100, 2100, 5};
		TestSystem * const plain = new TestSystem(&type, coords, &thing, nullptr, aim, nullptr);
		CheckIs("system: another kind is not lifted", plain->TargetCoords.Z, 5);
		delete plain;
		world.At(4, 8).Flags = 0;
		TestSystem * const flat = new TestSystem(&type, coords, &spot, nullptr, aim, nullptr);
		CheckIs("system: a cell without the flag is not lifted", flat->TargetCoords.Z, 5);
		delete flat;
	}

	// An owner: the system aims at a techno owner's own target, at
	// nothing for another kind of owner; the target argument only gives
	// the coordinates.
	{
		FakeObject spot(AbstractType::Terrain);
		spot.Location = CoordStruct{700, 800, 9};
		FakeObject prey(AbstractType::Terrain);
		FakeTechno shooter(AbstractType::Unit);
		shooter.Location = CoordStruct{400, 300, 20};
		shooter.Target = &prey;
		TestSystem * const system = new TestSystem(&type, coords, &spot, &shooter, aim, nullptr);
		Check("system: a techno owner's target", system->Owner == &shooter && system->Target == &prey);
		Check("system: the coordinates still come from the target argument", system->TargetCoords.X == 700
			&& system->TargetCoords.Y == 800 && system->TargetCoords.Z == 9);
		// Not placed (the game is not running): the system stands at the
		// origin, so the distance is minus the owner's position.
		Check("system: the distance to the owner", system->SpawnDistanceToOwner.X == -400
			&& system->SpawnDistanceToOwner.Y == -300 && system->SpawnDistanceToOwner.Z == -20);
		delete system;
		shooter.Target = nullptr;
		FakeObject crate(AbstractType::Terrain);
		TestSystem * const other = new TestSystem(&type, coords, &spot, &crate, aim, nullptr);
		Check("system: an owner that is no techno gives no target", other->Owner == &crate && other->Target == nullptr);
		delete other;
	}

	// The destructor's sweep of the particles: the first is deleted; its
	// announcement makes the system drop it, so the entry dropped next is
	// the second particle, which is not deleted; the third is deleted
	// again. (Quirk kept.)
	{
		TestSystem * const system = new TestSystem(&type, coords, nullptr, nullptr, aim, nullptr);
		TestParticle * const first = new TestParticle;
		TestParticle * const second = new TestParticle;
		TestParticle * const third = new TestParticle;
		system->Particles.AddItem(first);
		system->Particles.AddItem(second);
		system->Particles.AddItem(third);
		DestroyedObjects.AddItem(second); // taken out by the sweep
		TestParticle::Destroyed = 0;
		delete system;
		CheckIs("sweep: two of three particles are deleted", TestParticle::Destroyed, 2);
		Check("sweep: the survivor left DestroyedObjects", DestroyedObjects.Count == savedDestroyed);
		delete second;
		CheckIs("sweep: the survivor deleted by the test", TestParticle::Destroyed, 3);
	}
	// A null entry is skipped, not deleted, and dropped.
	{
		TestSystem * const system = new TestSystem(&type, coords, nullptr, nullptr, aim, nullptr);
		system->Particles.AddItem(nullptr);
		TestParticle::Destroyed = 0;
		delete system;
		CheckIs("sweep: a null entry", TestParticle::Destroyed, 0);
	}

	// SpawnParticle. ParticleClass still has slots without a converted
	// body, so no particle can be made yet (GameNew answers the
	// out-of-memory null); the refusals are pinned either way.
	{
		static ParticleTypeClass particleType;
		particleType.Velocity = 2.0f;
		particleType.MaxEC = 5;
		int const savedTypes = ParticleTypeClass::Array.Count;
		ParticleTypeClass::Array.AddItem(&particleType);
		TestSystem * const system = new TestSystem(&type, coords, nullptr, nullptr, aim, nullptr);
		type.HoldsWhat = -1;
		Check("spawn: a type that holds no particle type", system->SpawnParticle(&coords, &aim) == nullptr
			&& system->Particles.Count == 0);
		type.HoldsWhat = savedTypes;
		ParticleClass * const made = system->SpawnParticle(&coords, &aim);
		ParticleClass * const given = system->SpawnParticle(&particleType, &coords);
		if (GameNewWorks<ParticleClass>) {
			Check("spawn: the type's own particle", made != nullptr && made->Type == &particleType
				&& made->ParticleSystem == system && made->TargetCoords.X == 5000 && system->Particles.Count == 2
				&& system->Particles.Items[0] == made);
			Check("spawn: a given type, heading for the zero coordinates", given != nullptr && given->Type == &particleType
				&& given->TargetCoords.X == 0 && given->TargetCoords.Y == 0 && given->TargetCoords.Z == 0
				&& system->Particles.Items[1] == given);
		} else {
			std::printf("note: ParticleClass is still abstract; SpawnParticle makes nothing yet\n");
			Check("spawn: nothing can be made yet", made == nullptr && given == nullptr && system->Particles.Count == 0);
		}
		delete system; // deletes what it lists (every second one, see above)
		ParticleTypeClass::Array.Count = savedTypes;
		type.HoldsWhat = -1;
	}
	DestroyedObjects.Count = savedDestroyed;
	Game::IsActive = savedActive;
}

} // namespace

int main()
{
	TestParticleType();
	TestSystemTypeClass();
	TestParticles();
	TestSystemClass();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
