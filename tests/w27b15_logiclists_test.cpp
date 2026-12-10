// Two LogicClass functions no caller reaches (wave 27b, batch 15), on the
// wave 10a world. Expected values by hand from the disassembly:
// - UpdateRegrowthAndLocomotors (0x55B720): with the rules' ShroudGrow
//   (+0x17F0) and a ShroudRate (+0x1640) that is not 0.0 (fcomp and C3: a
//   NaN counts as 0), the scenario's ShroudRegrowTimer (+0x1218) is asked
//   for its time left (TimeLeft for a stopped timer, else what the frames
//   since StartTime leave of it); at 0 the timer starts anew at this frame
//   with ShroudRate x 900 frames (_ftol, toward zero) and the shroud grows
//   back (DisplayClass::GrowShroud 0x4ACAC0: a mapped cell covered, the
//   sidebar redrawn). Then with the scenario's FogOfWar bit (0x1000) and a
//   FogRate (+0x1648) not 0.0 the same for FogTimer (+0x1224) with FogRate
//   x 900 and DisplayClass::GrowFog (0x4ACBC0: a cell revealed at the edge
//   only is fogged, Foggedness -2). Then for every item of the logic list
//   from the first, Count read again each time round: a non-null object
//   whose AbstractFlags (+0x14) has the Foot bit (4), with a locomotor
//   (+0x674) and not sinking (+0x3CD), has its locomotor's Process
//   (ILocomotion slot 16) called. 0.05 x 900 = 45.00000000000001 and
//   1.5 x 900 = 1350 cut toward zero: 45 and 1350; -0.05 x 900: -45.
// - UpdateTypeLists (0x55B8F0): for each of AnimClass::Array, the building
//   lights', bullets', buildings', aircraft, infantry, units, particle
//   systems, terrain objects, voxel animations and waves, in that order,
//   from the last item to the first (the count read once), Update (slot
//   23) for each one in the logic (+0x98).
#include "w10a_world.h"

#include "aircraft/aircraftclass.h"
#include "anim/animclass.h"
#include "building/buildingclass.h"
#include "buildinglight/buildinglightclass.h"
#include "bullet/bulletclass.h"
#include "display/displayclass.h"
#include "foot/footclass.h"
#include "infantry/infantryclass.h"
#include "layer/logicclass.h"
#include "locomotion/locomotionclass.h"
#include "particle/particlesystemclass.h"
#include "terrain/terrainclass.h"
#include "unit/unitclass.h"
#include "voxelanim/voxelanimclass.h"
#include "wave/waveclass.h"

#include <limits>
#include <string>
#include <vector>

using namespace W10a;

namespace {

World * world = nullptr;
std::vector<std::string> Log;

// A locomotor whose Process logs its name; one may cut the logic list's
// count when it runs.
struct LogMotor : FakeLocomotion
{
	explicit LogMotor(char const * name) : Name(name) { RefCount = 1 << 20; }
	bool OPENYR_SYSTEM_CALL Process() override
	{
		Log.push_back(Name);
		if (CutTo >= 0) {
			LogicClass::Instance.Count = CutTo;
		}
		return true;
	}
	char const * Name;
	int CutTo = -1;
};

FakeFoot * Foot(LocomotionClass * motor)
{
	FakeFoot * const foot = new FakeFoot; // kept: never deleted
	foot->AbstractFlags = static_cast<unsigned char>(AbstractFlag::Techno) | static_cast<unsigned char>(AbstractFlag::Object)
		| static_cast<unsigned char>(AbstractFlag::Foot);
	foot->Locomotor = motor;
	foot->IsSinking = false;
	return foot;
}

void Quiet()
{
	Log.clear();
	Unsorted::CurrentFrame = 100;
	world->Reset();
	world->Rules.ShroudGrow = false;
	world->Rules.ShroudRate = 0.0;
	world->Rules.FogRate = 0.0;
	world->Scenario.SpecialFlags = 0;
	world->Scenario.ShroudRegrowTimer = CDTimerClass{};
	world->Scenario.FogTimer = CDTimerClass{};
	MapClass::Instance.Redraws = 0;
}

unsigned const Mapped = static_cast<unsigned>(AltCellFlag::Mapped);
unsigned const Edge = static_cast<unsigned>(CellFlag::EdgeRevealed);
unsigned const Center = static_cast<unsigned>(CellFlag::CenterRevealed);

bool ShroudGrew()
{
	return (world->At(5, 5).AltFlags & Mapped) == 0;
}

bool FogGrew()
{
	return world->At(6, 6).Foggedness == -2 && (world->At(6, 6).Flags & (Edge | Center)) == 0;
}

void Arm()
{
	world->At(5, 5).AltFlags |= Mapped;
	world->At(6, 6).Flags = Edge;
	world->At(6, 6).Foggedness = -1;
}

// VERIFIES 0x55B720
void TestRegrowth()
{
	LogicClass & logic = LogicClass::Instance;
	ObjectClass * none[1] = {nullptr};
	LentArray<ObjectClass *> empty(logic, none, 0);

	// The shroud: the timer stopped with nothing left runs out at once.
	Quiet();
	Arm();
	world->Rules.ShroudGrow = true;
	world->Rules.ShroudRate = 0.05;
	logic.UpdateRegrowthAndLocomotors();
	Check("shroud: grown back", ShroudGrew());
	Check("shroud: the timer from this frame, 45", world->Scenario.ShroudRegrowTimer.StartTime == 100
		&& world->Scenario.ShroudRegrowTimer.TimeLeft == 45);
	Check("shroud: the sidebar", MapClass::Instance.Redraws == 1);
	Check("shroud: no fog without FogOfWar", !FogGrew() && world->Scenario.FogTimer.StartTime == -1);

	// Time left: nothing; run out exactly (100 - 55 = 45): grows.
	Quiet();
	Arm();
	world->Rules.ShroudGrow = true;
	world->Rules.ShroudRate = 1.5;
	world->Scenario.ShroudRegrowTimer.StartTime = 56;
	world->Scenario.ShroudRegrowTimer.TimeLeft = 45;
	logic.UpdateRegrowthAndLocomotors();
	Check("shroud: one frame left, nothing", !ShroudGrew() && world->Scenario.ShroudRegrowTimer.StartTime == 56
		&& MapClass::Instance.Redraws == 0);
	world->Scenario.ShroudRegrowTimer.StartTime = 55;
	logic.UpdateRegrowthAndLocomotors();
	Check("shroud: used up, 1350 frames", ShroudGrew() && world->Scenario.ShroudRegrowTimer.StartTime == 100
		&& world->Scenario.ShroudRegrowTimer.TimeLeft == 1350);

	// A stopped timer with time left is not run out.
	Quiet();
	Arm();
	world->Rules.ShroudGrow = true;
	world->Rules.ShroudRate = 0.05;
	world->Scenario.ShroudRegrowTimer.TimeLeft = 3;
	logic.UpdateRegrowthAndLocomotors();
	Check("shroud: stopped with time left, nothing", !ShroudGrew() && world->Scenario.ShroudRegrowTimer.StartTime == -1);

	// Without ShroudGrow, at the rate 0 or NaN: nothing. A negative rate
	// counts: -45 frames.
	Quiet();
	Arm();
	world->Rules.ShroudRate = 0.05;
	logic.UpdateRegrowthAndLocomotors();
	Check("shroud: not without ShroudGrow", !ShroudGrew() && world->Scenario.ShroudRegrowTimer.StartTime == -1);
	world->Rules.ShroudGrow = true;
	world->Rules.ShroudRate = 0.0;
	logic.UpdateRegrowthAndLocomotors();
	Check("shroud: not at the rate 0", !ShroudGrew() && world->Scenario.ShroudRegrowTimer.StartTime == -1);
	world->Rules.ShroudRate = std::numeric_limits<double>::quiet_NaN();
	logic.UpdateRegrowthAndLocomotors();
	Check("shroud: not at a NaN rate", !ShroudGrew() && world->Scenario.ShroudRegrowTimer.StartTime == -1);
	world->Rules.ShroudRate = -0.05;
	logic.UpdateRegrowthAndLocomotors();
	Check("shroud: a negative rate, -45", ShroudGrew() && world->Scenario.ShroudRegrowTimer.StartTime == 100
		&& world->Scenario.ShroudRegrowTimer.TimeLeft == -45);

	// The fog under FogOfWar (0x1000), with its own rate and timer.
	Quiet();
	Arm();
	world->Scenario.SpecialFlags = 0x1000;
	world->Rules.FogRate = 0.05;
	logic.UpdateRegrowthAndLocomotors();
	Check("fog: a step", FogGrew());
	Check("fog: the timer from this frame, 45", world->Scenario.FogTimer.StartTime == 100
		&& world->Scenario.FogTimer.TimeLeft == 45);
	Check("fog: no shroud without ShroudGrow", !ShroudGrew());
	Quiet();
	Arm();
	world->Scenario.SpecialFlags = 0x1000;
	world->Rules.FogRate = 1.5;
	world->Scenario.FogTimer.StartTime = 80;
	world->Scenario.FogTimer.TimeLeft = 45;
	logic.UpdateRegrowthAndLocomotors();
	Check("fog: time left, nothing", !FogGrew() && world->Scenario.FogTimer.StartTime == 80);
	Unsorted::CurrentFrame = 125;
	logic.UpdateRegrowthAndLocomotors();
	Check("fog: used up, 1350 frames", FogGrew() && world->Scenario.FogTimer.StartTime == 125
		&& world->Scenario.FogTimer.TimeLeft == 1350);
	Quiet();
	Arm();
	world->Scenario.SpecialFlags = ~0x1000u;
	world->Rules.FogRate = 0.05;
	logic.UpdateRegrowthAndLocomotors();
	Check("fog: not without FogOfWar", !FogGrew() && world->Scenario.FogTimer.StartTime == -1);
	world->Scenario.SpecialFlags = 0x1000;
	world->Rules.FogRate = std::numeric_limits<double>::quiet_NaN();
	logic.UpdateRegrowthAndLocomotors();
	Check("fog: not at a NaN rate", !FogGrew() && world->Scenario.FogTimer.StartTime == -1);

	// Both in one call, the shroud first (GrowShroud uncovers nothing the
	// fog step needs).
	Quiet();
	Arm();
	world->Rules.ShroudGrow = true;
	world->Rules.ShroudRate = 0.05;
	world->Scenario.SpecialFlags = 0x1000;
	world->Rules.FogRate = 1.5;
	logic.UpdateRegrowthAndLocomotors();
	Check("both: grown", ShroudGrew() && FogGrew() && world->Scenario.ShroudRegrowTimer.TimeLeft == 45
		&& world->Scenario.FogTimer.TimeLeft == 1350);
	Quiet();
}

// VERIFIES 0x55B720
void TestLocomotors()
{
	Quiet();
	static LogMotor first("first");
	static LogMotor second("second");
	static LogMotor sinking("sinking");
	static LogMotor notFoot("not a foot");
	static LogMotor last("last");
	FakeFoot * const a = Foot(&first);
	FakeFoot * const b = Foot(&second);
	FakeFoot * const c = Foot(&sinking);
	c->IsSinking = true;
	FakeFoot * const d = Foot(nullptr);
	// A foot object without the Foot bit is passed over.
	FakeFoot * const e = Foot(&notFoot);
	e->AbstractFlags = static_cast<unsigned char>(AbstractFlag::Techno) | static_cast<unsigned char>(AbstractFlag::Object);
	FakeObject * const plain = new FakeObject; // kept
	FakeFoot * const f = Foot(&last);
	ObjectClass * items[8] = {b, nullptr, c, d, e, plain, a, f};
	LentArray<ObjectClass *> lent(LogicClass::Instance, items, 8);
	LogicClass::Instance.UpdateRegrowthAndLocomotors();
	Check("locomotors: from the first, feet with a locomotor, not sinking",
		Log == std::vector<std::string>{"second", "first", "last"});

	// The count is read again each time round: cut to 7 by the first
	// locomotor, the last item is not reached.
	Log.clear();
	LogicClass::Instance.Count = 8;
	second.CutTo = 7;
	LogicClass::Instance.UpdateRegrowthAndLocomotors();
	Check("locomotors: the count read each time round", Log == std::vector<std::string>{"second", "first"});
	second.CutTo = -1;
}

std::vector<std::string> * Order = nullptr;

template<class T>
struct Probe : Concrete<T>
{
	explicit Probe(std::string name, bool inLogic) : Name(std::move(name)) { this->IsInLogic = inLogic; }
	void Update() override { Order->push_back(Name); }
	std::string Name;
};

struct ProbeSystem : Probe<ParticleSystemClass>
{
	using Probe<ParticleSystemClass>::Probe;
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
};

// Three probes for `list`: [0] and [2] in the logic, [1] not; lent as
// the whole list.
template<class T, class P = Probe<T>>
struct Three
{
	explicit Three(DynamicVectorClass<T *> & list, char const * name)
		: Items{new P(std::string(name) + " 0", true), new P(std::string(name) + " 1", false),
			new P(std::string(name) + " 2", true)}
		, Lent(list, Items, 3)
	{
	}
	T * Items[3];
	LentArray<T *> Lent;
};

// VERIFIES 0x55B8F0
void TestTypeLists()
{
	Quiet();
	std::vector<std::string> order;
	Order = &order;
	// The probes are kept: never deleted (their constructors may list them;
	// the lists are lent over).
	Three<AnimClass> anims(AnimClass::Array, "anim");
	Three<BuildingLightClass> lights(BuildingLightClass::Array, "light");
	Three<BulletClass> bullets(BulletClass::Array, "bullet");
	Three<BuildingClass> buildings(BuildingClass::Array, "building");
	Three<AircraftClass> aircraft(AircraftClass::Array, "aircraft");
	Three<InfantryClass> infantry(InfantryClass::Array, "infantry");
	Three<UnitClass> units(UnitClass::Array, "unit");
	Three<ParticleSystemClass, ProbeSystem> systems(ParticleSystemClass::Array, "system");
	Three<TerrainClass> terrain(TerrainClass::Array, "terrain");
	Three<VoxelAnimClass> voxels(VoxelAnimClass::Array, "voxel");
	Three<WaveClass> waves(WaveClass::Array, "wave");
	LogicClass::Instance.UpdateTypeLists();
	std::vector<std::string> expected;
	for (char const * name : {"anim", "light", "bullet", "building", "aircraft", "infantry", "unit", "system",
			 "terrain", "voxel", "wave"}) {
		expected.push_back(std::string(name) + " 2");
		expected.push_back(std::string(name) + " 0");
	}
	Check("type lists: each list from the last, in the logic only, in order", order == expected);

	// An empty list is passed over; the others still run.
	order.clear();
	AnimClass::Array.Count = 0;
	WaveClass::Array.Count = 1;
	LogicClass::Instance.UpdateTypeLists();
	Check("type lists: empty anims, one wave", order.size() == 19 && order.front() == "light 2"
		&& order.back() == "wave 0");
	AnimClass::Array.Count = 3;
	WaveClass::Array.Count = 3;
	Order = nullptr;
}

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	TestRegrowth();
	TestLocomotors();
	TestTypeLists();
	if (failures == 0) {
		std::printf("w27b15 logic lists: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
