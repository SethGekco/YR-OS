// VERIFIES 0x550080 (LaserDrawClass::Update)
// VERIFIES 0x5548E0 (LightSourceClass::ConstructNoInit, the loading constructor)
// VERIFIES 0x554910 (LightSourceClass::~LightSourceClass, the non-deleting copy)
// VERIFIES 0x556AD0 (LineTrail::Unlink_And_Unlist)
// VERIFIES 0x556D20 (LineTrail::Is_Spent)
// VERIFIES 0x54D0C0 (JumpjetLocomotionClass::Empty)
// The exit routines of the beams' function-local step tables (a lone
// `ret`: the tables' elements have nothing to destroy), pinned by the
// tables staying as they were once a Point2D like theirs is destroyed:
// VERIFIES 0x5509E0
// VERIFIES 0x5512C0
//
// Effects code found between the functions (wave 25b, middle range).
// Expected values by hand from the disassembly; the beam's update as
// UpdateAll's (verified in w15g_ebolt_test.cpp), on one beam.
#include "fakes.h"

#include "game/globals.h"
#include "laserdraw/laserdrawclass.h"
#include "lighting/lightsourceclass.h"
#include "linetrail/linetrail.h"
#include "locomotion/jumpjetlocomotionclass.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

LaserDrawClass * Beam(int duration, bool blinks)
{
	return new LaserDrawClass(CoordStruct{0, 0, 0}, CoordStruct{1, 1, 1}, 0, 0, ColorStruct{}, ColorStruct{},
		ColorStruct{}, duration, blinks, false, 1.0f, 0.0f);
}

void TestLaser()
{
	DynamicVectorClass<LaserDrawClass *> & beams = LaserDrawClass::Array;
	beams.Clear();
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 200;
	LaserDrawClass * const beam = Beam(2, true);
	LaserDrawClass * const other = Beam(1, false);
	// Same frame: no step; the blink flips.
	beam->Update();
	Check("update: no step yet, the blink flipped", beam->Progress.Value == 0 && !beam->Progress.HasChanged
		&& beam->BlinkState && beams.Count == 2);
	Unsorted::CurrentFrame = 201;
	beam->Update();
	Check("update: a step, the timer again", beam->Progress.Value == 1 && beam->Progress.HasChanged
		&& beam->Progress.Timer.StartTime == 201 && beam->Progress.Timer.TimeLeft == 1 && !beam->BlinkState);
	Check("update: the other beam untouched", other->Progress.Value == 0 && beams.Count == 2);
	// A stopped counter does not step.
	other->Progress.Rate = 0;
	other->Update();
	Check("update: a stopped counter stays", other->Progress.Value == 0 && !other->Progress.HasChanged);
	// At its duration the beam deletes itself (and leaves Array).
	Unsorted::CurrentFrame = 202;
	beam->Update();
	Check("update: deleted at its duration", beams.Count == 1 && beams.Items[0] == other);
	delete other;
	Check("update: none left", beams.Count == 0);
	Unsorted::CurrentFrame = savedFrame;

	// The step tables' exit routines destroy elements with nothing to do.
	// The storage's bytes, read as bytes, are the same once the element
	// is destroyed.
	alignas(Point2D) unsigned char storage[sizeof(Point2D)];
	Point2D * const point = new (storage) Point2D{3, -4};
	unsigned char before[sizeof(Point2D)];
	std::memcpy(before, storage, sizeof(before));
	point->~Point2D();
	Check("step tables: a Point2D's destruction changes nothing", std::memcmp(before, storage, sizeof(before)) == 0);
}

void TestLight()
{
	int const lights = LightSourceClass::Array.Count;
	LightSourceClass * const light = new LightSourceClass(256, 512, 0, 300, 100, 10, 20, 30);
	Check("light: listed", LightSourceClass::Array.Count == lights + 1);
	light->ConstructNoInit();
	Check("loading constructor: nothing changes", light->LightIntensity == 100 && light->LightVisibility == 300
		&& light->Location.X == 256 && light->Location.Y == 512 && !light->Activated
		&& LightSourceClass::Array.Count == lights + 1);
	// The non-deleting copy: the light leaves Array; switched off it does
	// not relight.
	light->~LightSourceClass();
	Check("destructor: unlisted", LightSourceClass::Array.Count == lights
		&& LightSourceClass::Array.FindItemIndex(light) == -1);
	::operator delete(light);
}

void TestTrail()
{
	int const before = LineTrail::Array.Count;
	{
		FakeObject owner;
		LineTrail trail;
		trail.Owner = &owner;
		owner.LineTrailer = &trail;
		Check("trail: listed", LineTrail::Array.Count == before + 1);
		Check("spent: an owner, not", !trail.Is_Spent());
		trail.Unlink_And_Unlist();
		Check("unlink and unlist: no owner, not listed", trail.Owner == nullptr && owner.LineTrailer == nullptr
			&& LineTrail::Array.Count == before && LineTrail::Array.FindItemIndex(&trail) == -1);
		Check("spent: no owner, the newest node at 0", trail.Is_Spent());
		trail.ActiveSlot = 5;
		trail.Trails[5].Value = 9;
		Check("spent: the newest node still bright, not", !trail.Is_Spent());
		trail.Trails[5].Value = 0;
		Check("spent: again", trail.Is_Spent());
		// Not listed any more: nothing to take out.
		trail.Unlink_And_Unlist();
		Check("unlink and unlist: twice, nothing", LineTrail::Array.Count == before);
	}
	JumpjetLocomotionClass::Empty();
	Check("jumpjet empty: nothing", LineTrail::Array.Count == before);
}

} // namespace

int main()
{
	TestLaser();
	TestLight();
	TestTrail();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
