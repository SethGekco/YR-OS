// DiskLaserClass's frame and its end (wave 18a, world).
// VERIFIES 0x4A7340
// VERIFIES 0x4A79D0
//
// Expected values by hand from the disassembly. The ring's sixteen points
// (DrawCoords, 240 leptons round) at the four quarters: 0 is (0, -240), 4
// (240, 0), 8 (0, 240), 12 (-240, 0) (cos and sin of 3/2 pi, 0, pi/2 and
// pi times 240, truncated). A laser marked done (-1) or below is listed in
// DestroyedObjects; a waiting one counts down; a target out of the
// weapon's Range (or a crashing firer) ends it; otherwise the firer's FLH
// (the fake techno's: its Location) is the ring's centre. Step 0 at
// facing 4: two arcs of 8 frames from point 4 (to points 5 and 3),
// intensity 1 to 0.5, Progress 1 and the step 1. Step 8 at facing 0: the
// arcs meet at point 8, the strike: one beam from there to the target's
// coordinates for the weapon's LaserDuration, intensity 1 to 0, and the
// laser done (-1, not listed yet). An IsHouseColor weapon draws in the
// firer's house's LaserColor with each byte halved outside.
#include "w12n_common.h"

#include "disklaser/disklaserclass.h"
#include "laserdraw/laserdrawclass.h"
#include "trigger/destroyedobjects.h"
#include "types/weapontypeclass.h"

using namespace W12n;

namespace {

bool Same(CoordStruct const & a, int x, int y, int z)
{
	return a.X == x && a.Y == y && a.Z == z;
}

bool SameColor(ColorStruct const & a, int r, int g, int b)
{
	return a.R == r && a.G == g && a.B == b;
}

// The beams made since `from`, deleted (each leaves LaserDrawClass::Array).
void DropBeams(int from)
{
	while (LaserDrawClass::Array.Count > from) {
		delete LaserDrawClass::Array.Items[LaserDrawClass::Array.Count - 1];
	}
}

void TestUpdate(World & world)
{
	world.Reset();
	world.Rules.DiskLaserChargeUp = -1;
	static WeaponTypeClass weapon;
	weapon.Range = 1000;
	weapon.LaserInnerColor = ColorStruct{10, 20, 30};
	weapon.LaserOuterColor = ColorStruct{40, 50, 60};
	weapon.LaserOuterSpread = ColorStruct{70, 80, 90};
	weapon.LaserDuration = 15;
	weapon.Warhead = nullptr; // MapClass::DamageArea misses at once
	static FakeTechno owner(AbstractType::Unit);
	owner.Location = CoordStruct{1000, 1000, 0};
	static FakeObject target;
	target.Location = CoordStruct{1600, 1000, 0};

	int const destroyed = DestroyedObjects.Count;
	int const beams = LaserDrawClass::Array.Count;
	DiskLaserClass * const laser = new DiskLaserClass;
	laser->Owner = &owner;
	laser->Target = &target;
	laser->Weapon = &weapon;
	laser->Damage = 50;

	// Marked done (or below): listed, -1.
	laser->Progress = -5;
	laser->Update();
	Check("done: -1, listed in DestroyedObjects", laser->Progress == -1 && DestroyedObjects.Count == destroyed + 1
		&& DestroyedObjects.Items[destroyed] == laser);
	DestroyedObjects.Count = destroyed;

	// Waiting: counts down, nothing drawn.
	laser->Progress = 3;
	laser->Update();
	Check("waiting: one frame less, nothing drawn", laser->Progress == 2 && LaserDrawClass::Array.Count == beams);

	// Step 0 at facing 4: two arcs.
	laser->Progress = 0;
	laser->Facing = 4;
	laser->unknown_38 = 0;
	laser->Update();
	Check("arcs: two beams", LaserDrawClass::Array.Count == beams + 2);
	if (LaserDrawClass::Array.Count == beams + 2) {
		LaserDrawClass const * const one = LaserDrawClass::Array.Items[beams];
		LaserDrawClass const * const two = LaserDrawClass::Array.Items[beams + 1];
		Check("arcs: both from point 4 (240, 0) round the FLH", Same(one->Source, 1240, 1000, 0)
			&& Same(two->Source, 1240, 1000, 0));
		Check("arcs: 8 frames, intensity 1 to 0.5", one->Duration == 8 && two->Duration == 8
			&& one->StartIntensity == 1.0f && one->EndIntensity == 0.5f && two->EndIntensity == 0.5f);
		Check("arcs: the weapon's colours", SameColor(one->InnerColor, 10, 20, 30)
			&& SameColor(one->OuterColor, 40, 50, 60) && SameColor(one->OuterSpread, 70, 80, 90));
		Check("arcs: toward points 5 and 3 (other ends)", one->Target.X != two->Target.X
			&& one->Target.Z == 0 && two->Target.Z == 0);
	}
	Check("arcs: Progress 1, the step 1", laser->Progress == 1 && laser->unknown_38 == 1);
	DropBeams(beams);

	// Step 8 at facing 0: the strike from point 8 (0, 240).
	laser->Progress = 0;
	laser->Facing = 0;
	laser->unknown_38 = 8;
	CoordStruct aim;
	target.GetTargetCoords(&aim);
	laser->Update();
	Check("strike: one beam", LaserDrawClass::Array.Count == beams + 1);
	if (LaserDrawClass::Array.Count == beams + 1) {
		LaserDrawClass const * const beam = LaserDrawClass::Array.Items[beams];
		Check("strike: from point 8 to the target", Same(beam->Source, 1000, 1240, 0)
			&& Same(beam->Target, aim.X, aim.Y, aim.Z));
		Check("strike: LaserDuration frames, intensity 1 to 0", beam->Duration == 15 && beam->StartIntensity == 1.0f
			&& beam->EndIntensity == 0.0f);
	}
	Check("strike: done, not listed yet", laser->Progress == -1 && DestroyedObjects.Count == destroyed);
	DropBeams(beams);

	// The house's colour, halved outside.
	weapon.IsHouseColor = true;
	static HouseClass * const house = new HouseClass();
	house->LaserColor = ColorStruct{200, 101, 51};
	owner.Owner = house;
	laser->Progress = 0;
	laser->Facing = 4;
	laser->unknown_38 = 2;
	laser->Update();
	Check("house colour: two beams", LaserDrawClass::Array.Count == beams + 2);
	if (LaserDrawClass::Array.Count == beams + 2) {
		LaserDrawClass const * const one = LaserDrawClass::Array.Items[beams];
		Check("house colour: LaserColor inside, halved outside, 6 frames", SameColor(one->InnerColor, 200, 101, 51)
			&& SameColor(one->OuterColor, 100, 50, 25) && one->Duration == 6);
	}
	DropBeams(beams);
	weapon.IsHouseColor = false;
	owner.Owner = nullptr;

	// Out of range: done and listed.
	weapon.Range = 500;
	laser->Progress = 0;
	laser->unknown_38 = 0;
	laser->Update();
	Check("out of range: done, listed, nothing drawn", laser->Progress == -1 && DestroyedObjects.Count == destroyed + 1
		&& LaserDrawClass::Array.Count == beams);
	DestroyedObjects.Count = destroyed;
	// A crashing firer: the same.
	weapon.Range = 1000;
	owner.IsCrashing = true;
	laser->Progress = 0;
	laser->Update();
	Check("crashing firer: done, listed", laser->Progress == -1 && DestroyedObjects.Count == destroyed + 1);
	DestroyedObjects.Count = destroyed;
	owner.IsCrashing = false;

	// Finish: done and listed.
	laser->Progress = 4;
	laser->Finish();
	Check("finish: -1, listed", laser->Progress == -1 && DestroyedObjects.Count == destroyed + 1
		&& DestroyedObjects.Items[destroyed] == laser);
	DestroyedObjects.Count = destroyed;

	laser->Owner = nullptr;
	laser->Target = nullptr;
	laser->Weapon = nullptr;
	delete laser;
}

} // namespace

int main()
{
	static World world;
	TestUpdate(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
