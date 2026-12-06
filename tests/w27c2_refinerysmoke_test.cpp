// A refinery's smoke (wave 27c2): BuildingClass::UpdateRefinerySmokeSystems
// (0x459900, slot 282). Expected values by hand from the disassembly:
// - Nothing without the type's RefinerySmokeParticleSystem (Type +0x520,
//   +0x774); the offsets are not read then.
// - RefinerySmokeFrames (+0x156C) is read once; then for each of the four
//   offsets in turn (RefinerySmokeOffsetOne to Four, +0x7CC, +0x7D8,
//   +0x7E4, +0x7F0, the type read again for each): an offset equal to the
//   three words at 0x89C848 (zero) or, through CoordStruct::operator==
//   (0x459F60: all three words), to the ones at 0x89C870 (128, 128, 0, a
//   cell's centre) makes nothing; any other makes a system (operator
//   new(0x100) and 0x62DC50) of that type at Location (+0x9C) plus the
//   offset, word by word, with no target, the building as owner, the zero
//   words at 0x89C848 as target coordinates and no house, and sets its
//   lifetime to the frames (0x6301F0, +0xEC).
// What the constructor does with those (0x62DC50, by hand): the owner's
// Target (+0x2B4) becomes the system's target; in a running game the
// system is placed (ObjectClass::Unlimbo) at the coordinates; its distance
// to the owner (+0xB0) is its Location less the owner's centre (slot 18:
// Location for a 1x1 foundation). The systems are deleted again.
// VERIFIES 0x459900
#include "w10a_world.h"
#include "w12a_typerules.h"
#include "w27c2_systems.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

bool At(CoordStruct const & a, int x, int y, int z)
{
	return a.X == x && a.Y == y && a.Z == z;
}

// A refinery at the centre of cell (5, 5), (1408, 1408, 0), in a running
// game, aiming at cell (6, 6).
struct Refinery
{
	Refinery()
	{
		world.Reset();
		Game::IsActive = true;
		Unsorted::ScenarioInit = 0;
		Type.RefinerySmokeFrames = 77;
		Building.Type = &Type;
		Building.Location = CoordStruct{1408, 1408, 0};
		Building.InLimbo = false;
		Building.IsOnMap = true;
		Building.IsAlive = true;
		Building.Health = 100;
		Building.Target = &world.At(6, 6);
		Systems = ParticleSystemClass::Array.Count;
	}
	~Refinery()
	{
		W27c2::DropSystems(Systems);
		Game::IsActive = false;
		Building.Target = nullptr;
		Retire(Building);
	}
	void Offsets(CoordStruct one, CoordStruct two, CoordStruct three, CoordStruct four)
	{
		Type.RefinerySmokeOffsetOne = one;
		Type.RefinerySmokeOffsetTwo = two;
		Type.RefinerySmokeOffsetThree = three;
		Type.RefinerySmokeOffsetFour = four;
	}
	// The n-th system made, of the smoke type, for the building, aiming at
	// its target, living 77 frames, placed at (x, y, z), at the offset
	// (x, y, z) less the building's place from it.
	bool Made(int n, int x, int y, int z) const
	{
		if (ParticleSystemClass::Array.Count <= Systems + n) {
			return false;
		}
		ParticleSystemClass const * const system = ParticleSystemClass::Array.Items[Systems + n];
		return system->Type == Type.RefinerySmokeParticleSystem && system->Owner == &Building
			&& system->Target == &world.At(6, 6) && system->OwnerHouse == nullptr && system->Lifetime == 77
			&& At(system->TargetCoords, 0, 0, 0) && !system->InLimbo && At(system->Location, x, y, z)
			&& At(system->SpawnDistanceToOwner, x - 1408, y - 1408, z);
	}
	int Count() const { return ParticleSystemClass::Array.Count - Systems; }
	BuildingTypeClass & Type = *new BuildingTypeClass; // types live on
	FakeBuilding Building;
	int Systems = 0;
};

void TestNoType()
{
	Refinery r;
	r.Offsets(CoordStruct{10, 20, 30}, CoordStruct{1, 2, 3}, CoordStruct{4, 5, 6}, CoordStruct{7, 8, 9});
	r.Building.BuildingClass::UpdateRefinerySmokeSystems();
	CheckIs("no type: nothing made", r.Count(), 0);
}

void TestFourOffsets()
{
	Refinery r;
	ParticleSystemTypeClass * const smoke = W27c2::SystemType();
	smoke->Lifetime = 5; // overwritten by RefinerySmokeFrames
	r.Type.RefinerySmokeParticleSystem = smoke;
	// None zero, none the centre: (0, 0, 7) and (128, 128, 1) differ from
	// them in one word only.
	r.Offsets(CoordStruct{10, 20, 30}, CoordStruct{-40, 50, 0}, CoordStruct{0, 0, 7}, CoordStruct{128, 128, 1});
	r.Building.BuildingClass::UpdateRefinerySmokeSystems();
	CheckIs("four offsets: four systems", r.Count(), 4);
	Check("offset one: (1418, 1428, 30)", r.Made(0, 1418, 1428, 30));
	Check("offset two: (1368, 1458, 0)", r.Made(1, 1368, 1458, 0));
	Check("offset three: (1408, 1408, 7)", r.Made(2, 1408, 1408, 7));
	Check("offset four: (1536, 1536, 1)", r.Made(3, 1536, 1536, 1));
}

void TestSkipped()
{
	{
		Refinery r;
		r.Type.RefinerySmokeParticleSystem = W27c2::SystemType();
		r.Offsets(CoordStruct{0, 0, 0}, CoordStruct{128, 128, 0}, CoordStruct{0, 0, 0}, CoordStruct{-30, -60, 90});
		r.Building.BuildingClass::UpdateRefinerySmokeSystems();
		CheckIs("zero and centre skipped: one system", r.Count(), 1);
		Check("the fourth: (1378, 1348, 90)", r.Made(0, 1378, 1348, 90));
	}
	{
		Refinery r;
		r.Type.RefinerySmokeParticleSystem = W27c2::SystemType();
		r.Offsets(CoordStruct{128, 128, 0}, CoordStruct{0, 0, 0}, CoordStruct{5, 6, 7}, CoordStruct{128, 128, 0});
		r.Building.BuildingClass::UpdateRefinerySmokeSystems();
		CheckIs("centre first and last: one system", r.Count(), 1);
		Check("the third: (1413, 1414, 7)", r.Made(0, 1413, 1414, 7));
	}
	{
		Refinery r;
		r.Type.RefinerySmokeParticleSystem = W27c2::SystemType();
		r.Offsets(CoordStruct{0, 0, 0}, CoordStruct{0, 0, 0}, CoordStruct{0, 0, 0}, CoordStruct{0, 0, 0});
		r.Building.BuildingClass::UpdateRefinerySmokeSystems();
		CheckIs("all zero: nothing", r.Count(), 0);
		r.Offsets(CoordStruct{128, 128, 0}, CoordStruct{128, 128, 0}, CoordStruct{128, 128, 0}, CoordStruct{128, 128, 0});
		r.Building.BuildingClass::UpdateRefinerySmokeSystems();
		CheckIs("all the centre: nothing", r.Count(), 0);
	}
}

// Every call makes its systems anew: two calls, two each.
void TestAgain()
{
	Refinery r;
	r.Type.RefinerySmokeParticleSystem = W27c2::SystemType();
	r.Offsets(CoordStruct{1, 0, 0}, CoordStruct{0, 0, 0}, CoordStruct{0, 0, 0}, CoordStruct{0, 1, 0});
	r.Building.BuildingClass::UpdateRefinerySmokeSystems();
	r.Building.BuildingClass::UpdateRefinerySmokeSystems();
	CheckIs("twice: four systems", r.Count(), 4);
	Check("twice: one, four, one, four", r.Made(0, 1409, 1408, 0) && r.Made(1, 1408, 1409, 0) && r.Made(2, 1409, 1408, 0)
		&& r.Made(3, 1408, 1409, 0));
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World theWorld;
	worldPointer = &theWorld;
	int const systems = ParticleSystemClass::Array.Count;
	TestNoType();
	TestFourOffsets();
	TestSkipped();
	TestAgain();
	CheckIs("every system deleted again", ParticleSystemClass::Array.Count, systems);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
