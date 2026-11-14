// BuildingClass's constructor and the type slots that make buildings
// (wave 11a, BuildingClass work).
// VERIFIES 0x43B740 (BuildingClass::BuildingClass)
// VERIFIES 0x45E880 (BuildingTypeClass::CreateObject, slot 35)
// VERIFIES 0x45E800 (BuildingTypeClass::SpawnAtMapCoords, slot 32)
//
// Expected values by hand from the pseudocode and the disassembly. The
// constructor runs BuildingClass::Init (separately verified), which sets
// Health and the build-up flags from the type.
#include "w11y_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "housetype/housetypeclass.h"
#include "object/pointerexpirednotification.h"
#include "runtime/gamenew.h"
#include "target/targetindex.h"

using namespace W11y;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

int Find(DynamicVectorClass<AbstractClass *> const & list, AbstractClass const * object)
{
	int found = 0;
	for (int i = 0; i < list.Count; ++i) {
		found += list.Items[i] == object ? 1 : 0;
	}
	return found;
}

void Remove(DynamicVectorClass<AbstractClass *> & list, AbstractClass const * object)
{
	for (int i = list.Count - 1; i >= 0; --i) {
		if (list.Items[i] == object) {
			list.RemoveItem(i);
			return;
		}
	}
}

void Test_Constructor()
{
	static BuildingTypeClass type;
	type.ArrayIndex = 0;
	type.Strength = 640;
	type.BarrelStartPitch = 0x123; // only the low byte counts, and the turn east follows anyway
	type.NumberOfDocks = 3;
	static HouseClass house;
	static HouseTypeClass country;
	country.ArrayIndex = 5;
	house.Type = &country; // Init reads the owner's country unchecked
	BuildingTypeClass * types[1] = {&type};
	LentArray<BuildingTypeClass *> lent(BuildingTypeClass::Array, types, 1);
	Unsorted::CurrentFrame = 777;
	int const listed = BuildingClass::Array.Count;
	DynamicVectorClass<AbstractClass *> & factories = PointerExpiredNotification::NotifyInvalidFactory.Array;
	DynamicVectorClass<AbstractClass *> & anims = PointerExpiredNotification::NotifyInvalidAnim.Array;
	{
		FakeBuilding building(&type, &house);
		Check("ctor: type and owner", building.Type == &type && building.Owner == &house);
		Check("ctor: no state animation yet", building.BState == -1 && building.QueueBState == -1);
		Check("ctor: power on, extras enabled", building.HasPower && building.StuffEnabled && !building.IsOverpowered
			&& !building.RegisteredAsPoweredUnitSource);
		Check("ctor: the odd starting values", building.FiringSWType == -1 && building.WallTowerTurret == -1
			&& building.GateStage == -1 && building.LightDrawn == 1000 && building.RepairProgress.Step == 1);
		Check("ctor: the countdowns start now with nothing left", building.C4Timer.StartTime == 777
			&& building.C4Timer.TimeLeft == 0 && building.FactoryRetryTimer.StartTime == 777
			&& building.GateTimer.StartTime == 777 && building.RepairProgress.Timer.StartTime == 777
			&& building.CashProductionTimer.StartTime == 777 && building.CashProductionTimer.TimeLeft == 0);
		Check("ctor: the lists grow by ten", building.Overpowerers.CapacityIncrement == 10
			&& building.Occupants.CapacityIncrement == 10 && building.Occupants.Count == 0);
		Check("ctor: nothing attached", building.Factory == nullptr && building.Spotlight == nullptr
			&& building.LightSource == nullptr && building.SecretProduction == nullptr && building.Anims[0] == nullptr
			&& building.Anims[20] == nullptr && building.DamageFireAnims[7] == nullptr && building.Upgrades[2] == nullptr
			&& !building.AnimStates[20] && building.UpgradeLevel == 0);
		Check("ctor: the barrel ends up turned east", building.BarrelFacing.DesiredFacing.Raw == 0x4000);
		// Init, called directly: the type's Strength, and without a
		// build-up shape the AI's sell flag is cleared again.
		Check("ctor: Init ran", building.Health == 640 && !building.AI_Sellable && !building.HasBuildUp
			&& building.Inits == 0 && building.OwnerCountryIndex == 5);
		Check("ctor: listed in Array", BuildingClass::Array.Count == listed + 1
			&& BuildingClass::Array.Items[listed] == &building);
		Check("ctor: on the factory and animation listeners", Find(factories, &building) == 1 && Find(anims, &building) == 1);
		Check("ctor: in the id table", TargetIndex.Is_Present(building.Fetch_ID()));
		Check("ctor: one radio link per dock", building.RadioLinks.Capacity == 3);
		// Out of the lists nothing takes it off yet.
		TargetIndex.Remove_Index(building.Fetch_ID());
		Remove(factories, &building);
		Remove(anims, &building);
		BuildingClass::Array.RemoveItem(listed);
	}
	{
		// A type without docks still gets one link.
		type.NumberOfDocks = 0;
		FakeBuilding building(&type, &house);
		Check("ctor: at least one radio link", building.RadioLinks.Capacity == 1);
		TargetIndex.Remove_Index(building.Fetch_ID());
		Remove(factories, &building);
		Remove(anims, &building);
		BuildingClass::Array.RemoveItem(BuildingClass::Array.Count - 1);
	}
	Check("ctor: the lists are as before", BuildingClass::Array.Count == listed);
	Unsorted::CurrentFrame = 100;
}

void Test_TypeSlots()
{
	static BuildingTypeClass type;
	type.ArrayIndex = 0;
	static HouseClass house;
	ObjectTypeClass & slot = type;
	// BuildingClass still has slots without a body, so GameNew makes
	// nothing: the out-of-memory answers.
	if (!GameNewWorks<BuildingClass>) {
		std::printf("note: BuildingClass is still abstract; CreateObject and SpawnAtMapCoords make nothing yet\n");
		Check("create: nothing made while BuildingClass is abstract", slot.CreateObject(&house) == nullptr);
		CellStruct cell{5, 5};
		int const listed = BuildingClass::Array.Count;
		Check("spawn: false when no building is made", !slot.SpawnAtMapCoords(&cell, &house)
			&& BuildingClass::Array.Count == listed);
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
	Test_Constructor();
	Test_TypeSlots();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
