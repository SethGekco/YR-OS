// LocomotionClass's base behavior, one pin per line:
// VERIFIES 0x55A6C0 (LocomotionClass::LocomotionClass)
// VERIFIES 0x55A6F0 (LocomotionClass::LocomotionClass(NoInit))
// VERIFIES 0x55A950 (AddRef) and VERIFIES 0x55A970 (Release)
// VERIFIES 0x55A710 (Link_To_Object)
// VERIFIES 0x55ACD0 (Is_Moving)
// VERIFIES 0x55AC70 (Destination) and VERIFIES 0x55ACA0 (Head_To_Coord)
// VERIFIES 0x55ABF0 (Can_Enter_Cell) and VERIFIES 0x55ABE0 (Is_To_Have_Shadow)
// VERIFIES 0x55ABD0 (Draw_Point) and VERIFIES 0x55ABC0 (Visual_Character)
// VERIFIES 0x55ABA0 (Z_Adjust) and VERIFIES 0x55ABB0 (Z_Gradient)
// VERIFIES 0x55AC60 (Process)
// VERIFIES 0x55AC50 (Move_To), VERIFIES 0x55AC40 (Stop_Moving), VERIFIES 0x55AC30 (Do_Turn)
// VERIFIES 0x55AC20 (Unlimbo) and VERIFIES 0x55AB90 (Tilt_Pitch_AI)
// VERIFIES 0x55A8F0 (Power_On), VERIFIES 0x55A910 (Power_Off), VERIFIES 0x55A930 (Is_Powered)
// VERIFIES 0x55A940 (Is_Ion_Sensitive)
// VERIFIES 0x55AB70 (Push) and VERIFIES 0x55AB80 (Shove)
// VERIFIES 0x55AC10 (Force_Track), VERIFIES 0x55AC00 (Force_Immediate_Destination), VERIFIES 0x55ACE0 (Force_New_Slope)
// VERIFIES 0x55ACF0 (Drawing_Code) and VERIFIES 0x55AD00 (Can_Fire)
// Expected values read off the pseudocode (every method is a few lines).
#include "locomotion/locomotionclass.h"
#include "fakes.h"

#include "object/objectclass.h"

#include <cstdio>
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

class Thing : public FakeObject
{
public:
	AbstractType WhatAmI() const override { return AbstractType::Unit; }
	HouseClass * GetOwningHouse() const override { return nullptr; }
	ObjectTypeClass * GetType() const override { return nullptr; }
};

// A locomotor that answers Is_Powered through its own override, to show
// Power_On goes through the vtable.
class Stubborn : public FakeLocomotion
{
public:
	bool OPENYR_SYSTEM_CALL Is_Powered() override { return !Powered; }
};

// Counts destructions for the Release test.
class Counted : public FakeLocomotion
{
public:
	explicit Counted(int & deaths) : Deaths(deaths) {}
	~Counted() override { ++Deaths; }
	int & Deaths;
};

} // namespace

int main()
{
	FakeLocomotion loco;
	Check("constructor", loco.LinkedTo == nullptr && loco.Owner == nullptr && loco.Powered && loco.Dirty && loco.RefCount == 0);

	Thing thing;
	thing.Location = CoordStruct{1000, 2000, 300};
	Check("link answers S_OK", loco.Link_To_Object(&thing) == 0);
	Check("link sets both", loco.LinkedTo == &thing && loco.Owner == &thing);

	CoordStruct const head = loco.Head_To_Coord();
	Check("head to the owner's position", head.X == 1000 && head.Y == 2000 && head.Z == 300);
	CoordStruct const destination = loco.Destination();
	Check("default destination", destination.X == 0 && destination.Y == 0 && destination.Z == 0);

	Check("power off", !loco.Power_Off() && !loco.Powered && !loco.Is_Powered());
	Check("power on", loco.Power_On() && loco.Powered && loco.Is_Powered());
	Stubborn stubborn;
	Check("power on through the vtable", !stubborn.Power_On() && stubborn.Powered);
	Check("power off through the vtable", stubborn.Power_Off() && !stubborn.Powered);

	// AddRef / Release and the global count; Release at zero deletes.
	int deaths = 0;
	Counted * counted = new Counted(deaths);
	int const before = LocomotionClass::LocomotorCount;
	Check("addref", counted->AddRef() == 1 && counted->RefCount == 1 && LocomotionClass::LocomotorCount == before + 1);
	Check("addref again", counted->AddRef() == 2 && LocomotionClass::LocomotorCount == before + 2);
	Check("release", counted->Release() == 1 && deaths == 0 && LocomotionClass::LocomotorCount == before + 1);
	Check("release deletes at zero", counted->Release() == 0 && deaths == 1 && LocomotionClass::LocomotorCount == before);

	// The stubs.
	Point2D const point = loco.Draw_Point();
	Check("stubs", !loco.Is_Moving() && loco.Can_Enter_Cell(CellStruct{1, 2}) == 0 && loco.Is_To_Have_Shadow()
		&& point.X == 0 && point.Y == 0 && loco.Visual_Character(true) == 0 && loco.Z_Adjust() == 0
		&& loco.Z_Gradient() == 2 && loco.Process() && !loco.Is_Ion_Sensitive() && !loco.Push(DirStruct{})
		&& !loco.Shove(DirStruct{}) && loco.Drawing_Code() == 0 && loco.Can_Fire() == 0);
	loco.Move_To(CoordStruct{1, 2, 3});
	loco.Stop_Moving();
	loco.Do_Turn(DirStruct{});
	loco.Unlimbo();
	loco.Tilt_Pitch_AI();
	loco.Force_Track(1, CoordStruct{1, 2, 3});
	loco.Force_Immediate_Destination(CoordStruct{4, 5, 6});
	loco.Force_New_Slope(3);
	Check("the empty stubs leave the fields alone", loco.LinkedTo == &thing && loco.Owner == &thing && loco.Powered);

	// The no-init constructor clears only LinkedTo (+0x0C).
	alignas(FakeLocomotion) unsigned char raw[sizeof(FakeLocomotion)];
	for (unsigned char & byte : raw) {
		byte = 0xAB;
	}
	LocomotionClass * noinit = new (raw) FakeLocomotion(LocomotionClass::NoInit{});
	Check("noinit clears LinkedTo", noinit->LinkedTo == nullptr);
	Check("noinit leaves the rest", noinit->RefCount == static_cast<int>(0xABABABABu));
	noinit->~LocomotionClass();

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
