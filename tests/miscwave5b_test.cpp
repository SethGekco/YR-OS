// VERIFIES 0x420DA0 (AlphaShapeClass::ComputeCRC), VERIFIES 0x4A7B80 (DiskLaserClass::
// ComputeCRC), VERIFIES 0x4726F0 (CaptureManagerClass::ComputeCRC), VERIFIES 0x438A90
// (BombClass::ComputeCRC), VERIFIES 0x46AFD0 (BulletClass::AddRef), VERIFIES 0x46AFF0
// (BulletClass::Release), VERIFIES 0x4E14A0 (GadgetClass::GetNext), VERIFIES 0x4E14B0
// (GadgetClass::GetPrev), VERIFIES 0x4B5780 (GadgetClass::operator=), VERIFIES 0x473460
// (PassengersClass::GetTotalSize), VERIFIES 0x4C9E10 (FactoryClass::SetObject),
// VERIFIES 0x436A00 (BuildingLightClass::PointerExpired). The checksums are compared
// with a CRCEngine fed the same values by hand, in the order the
// disassembly feeds them; the passenger sizes are worked out by hand
// (1.5 + 1.5 is 2: the sum is truncated after every passenger).
#include "fakes.h"
#include "rules/rulesclass.h"

#include "alphashape/alphashapeclass.h"
#include "bomb/bombclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "disklaser/disklaserclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "house/houseclass.h"
#include "locomotion/locomotionclass.h"
#include "runtime/crc.h"
#include "techno/passengersclass.h"
#include "ui/gadgetclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include "w12a_typerules.h"

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int BulletsDestroyed = 0;

// A bullet that says when it is destroyed.
class Counted : public TypedFakeBullet
{
public:
	~Counted() override { ++BulletsDestroyed; }
};

} // namespace

int main()
{
	RulesToTheEnd(); // unit types die announcing themselves to the rules (0x748190)
	// ComputeCRC: AlphaShape, DiskLaser, CaptureManager, Bomb
	{
		BuildingTypeClass shapeType;
		SHPStruct image{0, 30, 40, 1};
		shapeType.AlphaImage = &image;
		FakeObject object;
		object.TypePtr = &shapeType;
		AlphaShapeClass shape(&object, 5, 6);
		shape.UniqueID = 77;
		shape.Dirty = true;
		shape.Rect = RectangleStruct{11, -22, 33, 44};
		CRCEngine expected;
		expected(77);
		expected(true);
		expected(11);
		expected(-22);
		expected(33);
		expected(44);
		CRCEngine actual;
		shape.ComputeCRC(actual);
		Check("AlphaShape: the base, then the rectangle", actual() == expected());
	}
	{
		DiskLaserClass laser;
		laser.UniqueID = 5;
		CRCEngine expected;
		expected(5);
		expected(false);
		CRCEngine actual;
		laser.ComputeCRC(actual);
		Check("DiskLaser: the base only", actual() == expected());
	}
	{
		CaptureManagerClass capture;
		capture.UniqueID = 9;
		CRCEngine expected;
		expected(9);
		expected(false);
		CRCEngine actual;
		capture.ComputeCRC(actual);
		Check("CaptureManager without an owner: the base only", actual() == expected());

		FakeTechno owner(AbstractType::Unit);
		owner.UniqueID = 4321;
		capture.Owner = &owner;
		CRCEngine expectedOwned;
		expectedOwned(9);
		expectedOwned(false);
		expectedOwned(4321);
		CRCEngine actualOwned;
		capture.ComputeCRC(actualOwned);
		Check("CaptureManager: the base, then the owner's id", actualOwned() == expectedOwned());
		capture.Owner = nullptr;
	}
	{
		static HouseClass house;
		house.UniqueID = 11;
		FakeTechno planter(AbstractType::Infantry);
		planter.UniqueID = 22;
		FakeObject target;
		target.UniqueID = 33;

		// The bomb constructor (0x4385D0) reads the rules' BombTickingSound.
		static RulesClass bombRules;
		RulesClass * const savedRules = RulesClass::Instance;
		RulesClass::Instance = &bombRules;
		BombClass bomb;
		RulesClass::Instance = savedRules;
		bomb.UniqueID = 3;
		bomb.Harmless = true;
		CRCEngine expectedBare;
		expectedBare(3);
		expectedBare(false);
		expectedBare(true);
		CRCEngine actualBare;
		bomb.ComputeCRC(actualBare);
		Check("Bomb with nothing attached: the base and the flag", actualBare() == expectedBare());

		bomb.OwnerHouse = &house;
		bomb.Owner = &planter;
		bomb.Target = &target;
		bomb.Harmless = false;
		CRCEngine expected;
		expected(3);
		expected(false);
		expected(11); // the house first
		expected(22); // then who planted it
		expected(33); // then what it sits on
		expected(false);
		CRCEngine actual;
		bomb.ComputeCRC(actual);
		Check("Bomb: house, planter, target, flag", actual() == expected());

		bomb.Owner = nullptr;
		CRCEngine expectedTwo;
		expectedTwo(3);
		expectedTwo(false);
		expectedTwo(11);
		expectedTwo(33);
		expectedTwo(false);
		CRCEngine actualTwo;
		bomb.ComputeCRC(actualTwo);
		Check("Bomb: a missing planter is left out", actualTwo() == expectedTwo());
		bomb.OwnerHouse = nullptr;
		bomb.Target = nullptr;
	}

	// BulletClass::AddRef / Release
	{
		int const before = LocomotionClass::LocomotorCount;
		Counted * const bullet = new Counted;
		Check("AddRef answers the new count", bullet->AddRef() == 1 && bullet->RefCount == 1);
		Check("AddRef counts into the locomotor total", LocomotionClass::LocomotorCount == before + 1);
		Check("AddRef again", bullet->AddRef() == 2 && LocomotionClass::LocomotorCount == before + 2);
		Check("Release answers the count left", bullet->Release() == 1 && bullet->RefCount == 1);
		Check("Release counts out of the total", LocomotionClass::LocomotorCount == before + 1 && BulletsDestroyed == 0);
		Check("the last Release answers 0", bullet->Release() == 0);
		Check("and deletes the bullet", BulletsDestroyed == 1 && LocomotionClass::LocomotorCount == before);
	}

	// GadgetClass::GetNext / GetPrev / operator=
	{
		GadgetClass first(1, 2, 3, 4, 0x5, true);
		GadgetClass second(10, 20, 30, 40, 0x100, false);
		GadgetClass third(7, 8, 9, 10, 0x4, false);
		second.Add(first);
		Check("GetNext is the next link", first.GetNext() == &second && second.GetNext() == nullptr);
		Check("GetPrev is the previous link", second.GetPrev() == &first && first.GetPrev() == nullptr);
		LinkClass const & asLink = first;
		Check("through the base's slot", asLink.GetNext() == &second && static_cast<LinkClass const &>(second).GetPrev() == &first);

		first.NeedsRedraw = true;
		first.Disabled = true;
		GadgetClass & returned = (third = first);
		Check("operator= answers the gadget", &returned == &third);
		Check("operator= links it right after the source", first.GetNext() == &third && third.GetPrev() == &first
			&& third.GetNext() == &second && second.GetPrev() == &third);
		Check("operator= copies the rectangle", third.X == 1 && third.Y == 2 && third.Width == 3 && third.Height == 4);
		Check("operator= copies the state", third.NeedsRedraw && third.IsSticky && third.Disabled && third.Flags == 0x5);

		// From its own list into another one.
		GadgetClass alone(50, 60, 70, 80, 0x8, false);
		third = alone;
		Check("operator= leaves the old list", first.GetNext() == &second && second.GetPrev() == &first);
		Check("operator= joins the new one", alone.GetNext() == &third && third.GetPrev() == &alone && third.GetNext() == nullptr);
		Check("operator= copies again", third.X == 50 && third.Height == 80 && !third.NeedsRedraw && !third.IsSticky && !third.Disabled && third.Flags == 0x8);

		// Onto itself: the links stay, the fields are its own.
		GadgetClass & same = third;
		third = same;
		Check("self-assignment keeps the links", alone.GetNext() == &third && third.GetPrev() == &alone && third.X == 50);
	}

	// PassengersClass::GetTotalSize
	{
		UnitTypeClass small;
		small.TechnoTypeClass::Size = 1.5; // the field: UnitTypeClass::Size() is slot 12
		UnitTypeClass big;
		big.TechnoTypeClass::Size = 3.0;
		UnitTypeClass tiny;
		tiny.TechnoTypeClass::Size = 0.9;
		FakeFoot p1(AbstractType::Infantry);
		FakeFoot p2(AbstractType::Infantry);
		FakeFoot p3(AbstractType::Unit);
		p1.TypePtr = &small;
		p2.TypePtr = &small;
		p3.TypePtr = &big;
		p1.NextObject = &p2;
		p2.NextObject = &p3;

		PassengersClass passengers;
		Check("nobody aboard", passengers.GetTotalSize() == 0);
		passengers.FirstPassenger = &p1;
		passengers.NumPassengers = 1;
		Check("one passenger of size 1.5 takes 1", passengers.GetTotalSize() == 1);
		passengers.NumPassengers = 2;
		Check("two of size 1.5 take 2, not 3", passengers.GetTotalSize() == 2);
		passengers.NumPassengers = 3;
		Check("with a size 3 behind them: 5", passengers.GetTotalSize() == 5);
		passengers.NumPassengers = 9;
		Check("the chain's end stops the count", passengers.GetTotalSize() == 5);
		p1.TypePtr = &tiny;
		p2.TypePtr = &tiny;
		passengers.NumPassengers = 2;
		Check("sizes under one never add up", passengers.GetTotalSize() == 0);
		p1.NextObject = nullptr;
		p2.NextObject = nullptr;
	}

	// FactoryClass::SetObject
	{
		int const savedFrame = Unsorted::CurrentFrame;
		Unsorted::CurrentFrame = 777;
		static HouseClass house;
		FakeTechno object(AbstractType::Unit);
		object.Owner = &house;

		FactoryClass factory;
		factory.Balance = 400;
		factory.Production.Value = 3;
		factory.Production.Rate = 9;
		factory.Production.Timer.StartTime = 1;
		factory.Production.Timer.TimeLeft = 50;
		factory.SetObject(&object);
		Check("SetObject takes the object and its owner", factory.Object == &object && factory.Owner == &house);
		Check("SetObject clears the balance", factory.Balance == 0);
		Check("SetObject puts the stage at its last step", factory.Production.Value == 54 && factory.Production.Rate == 0);
		Check("SetObject restarts the timer with nothing left", factory.Production.Timer.StartTime == 777 && factory.Production.Timer.TimeLeft == 0);
		Check("SetObject marks the factory changed and suspended", factory.IsDifferent && factory.IsSuspended);
		factory.Object = nullptr;
		Unsorted::CurrentFrame = savedFrame;
	}

	// BuildingLightClass::PointerExpired
	{
		FakeBuildingLight light;
		FakeObject followed;
		FakeTechno owner(AbstractType::Building);
		FakeObject other;
		light.FollowingObject = &followed;
		light.OwnerObject = &owner;
		light.PointerExpired(&other, true);
		Check("another object changes nothing", light.FollowingObject == &followed && light.OwnerObject == &owner);
		light.PointerExpired(&followed, false);
		Check("the followed object is forgotten, removed or not", light.FollowingObject == nullptr && light.OwnerObject == &owner);
		light.PointerExpired(&owner, true);
		Check("the owner is forgotten", light.OwnerObject == nullptr);
		// One object in both roles.
		light.FollowingObject = &owner;
		light.OwnerObject = &owner;
		light.PointerExpired(&owner, false);
		Check("both roles at once", light.FollowingObject == nullptr && light.OwnerObject == nullptr);
		// The base's part: the next link is dropped only when removed.
		light.NextObject = &other;
		light.PointerExpired(&other, false);
		Check("the base keeps the link of an object not removed", light.NextObject == &other);
		light.PointerExpired(&other, true);
		Check("the base drops the link of a removed object", light.NextObject == nullptr);
	}

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
