// A building destroyed (wave 12a).
// VERIFIES 0x43BCF0 (BuildingClass::~BuildingClass)
// VERIFIES 0x45AE10 (DynamicVectorClass<BuildingClass *>::RemoveItem)
// VERIFIES 0x45AE50 (VectorClass<T>::VectorClass(int, T *))
//
// Expected values by hand from the disassembly. The destructor runs on a
// heap fake (`delete`): the steps it calls are converted and separately
// verified and are read through their effects: the announcement (0x7258D0)
// clears the display's building being placed; BuildingClass::Limbo
// (0x445880) outside a game unmarks the base spacing and puts out the
// fires; the light source's and the factory's destructors leave their
// arrays; DestroyNthAnim (0x451E40) deletes the animations; ClearBuildUp
// (0x465AF0) frees the build-up shape; UpdateCloak (0x454DB0, forced)
// takes the cloak off the cells and restarts a generator nearby; the
// superweapon recheck (0x50AF10) loses the weapon nothing grants any more;
// RemoveTracking (0x4FF550) lowers the owner's counts.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "anim/animclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "factory/factoryclass.h"
#include "graphics/surface.h"
#include "lighting/lightsourceclass.h"
#include "object/pointerexpirednotification.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "runtime/fixes.h"
#include "target/targetindex.h"

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

int animDeaths = 0;

// An animation that counts its deletion.
class DyingAnim : public FakeAnim
{
public:
	~DyingAnim() override { ++animDeaths; }
};

// A generator nearby whose power answer is set by the test.
class Generator : public FakeBuilding
{
public:
	bool IsPowerOnline() const override { return true; }
};

CoordStruct Centre(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

void Test_Vectors()
{
	// 0x45AE50: owned storage of the capacity, or the block given, or none.
	VectorClass<void *> owned(4, nullptr);
	Check("vector: its own storage", owned.Items != nullptr && owned.Capacity == 4 && owned.IsAllocated
		&& owned.IsInitialized);
	void * block[3];
	VectorClass<void *> lent(3, block);
	Check("vector: the block given", lent.Items == block && lent.Capacity == 3 && !lent.IsAllocated && lent.IsInitialized);
	VectorClass<void *> none(0, nullptr);
	Check("vector: none", none.Items == nullptr && none.Capacity == 0 && !none.IsAllocated);

	// 0x45AE10: the entries after the index move down; an index at or past
	// the count is refused.
	FakeBuilding a, b, c;
	BuildingClass * items[3] = {&a, &b, &c};
	DynamicVectorClass<BuildingClass *> list;
	LentArray<BuildingClass *> lend(list, items, 3);
	Check("RemoveItem: true", list.RemoveItem(1));
	Check("RemoveItem: the rest moved down", list.Count == 2 && list.Items[0] == &a && list.Items[1] == &c);
	Check("RemoveItem: the count is the bound", !list.RemoveItem(2) && list.Count == 2);
}

// Outside a game: a placed building with everything that can go.
void Test_Plain()
{
	world.Reset();
	Game::IsActive = false;
	int const spacing = world.Rules.AIBaseSpacing;
	world.Rules.AIBaseSpacing = 1;
	static HouseClass house;
	house.ArrayIndex = 3;
	static BuildingTypeClass type;
	type.Shape = Foundation::_1x1;
	type.FreeBuildup = true;
	type.Buildup = static_cast<SHPStruct *>(::operator new(16));
	type.BuildupLoaded = true;

	FakeBuilding * const building = new FakeBuilding;
	building->Type = &type;
	building->Owner = &house;
	building->InLimbo = false;
	building->Location = Centre(6, 6);
	building->UniqueID = 4242;
	building->Health = 50;
	building->unknown_544 = 100;
	house.RecheckPower = false;

	unsigned const bit = 1u << 3;
	world.At(6, 6).BaseSpacerOfHouses = bit;
	world.At(12, 12).BaseSpacerOfHouses = bit;
	static FakeAnim fire;
	fire.UnInits = 0;
	building->DamageFireAnims[1] = &fire;
	animDeaths = 0;
	building->Anims[2] = new DyingAnim;
	building->Anims[7] = new DyingAnim;
	building->LightSource = new LightSourceClass(0, 0, 0, 256, 100, 0, 0, 0);
	int const lights = LightSourceClass::Array.Count;
	building->Factory = new FactoryClass;
	int const factories = FactoryClass::Array.Count;
	DisplayClass::Instance.CurrentBuilding = building;
	TargetIndex.Add_Index(4242, building);

	static FakeBuilding stay;
	static FakeBuilding stay2;
	BuildingClass * all[3] = {&stay, building, &stay2};
	LentArray<BuildingClass *> array(BuildingClass::Array, all, 3);
	BuildingClass * labs[1] = {building};
	LentArray<BuildingClass *> secret(BuildingClass::SecretLabs, labs, 1);
	AbstractClass * anims[2] = {&stay, building};
	LentArray<AbstractClass *> animListeners(PointerExpiredNotification::NotifyInvalidAnim.Array, anims, 2);
	AbstractClass * factoryItems[2] = {building, &stay};
	LentArray<AbstractClass *> factoryListeners(PointerExpiredNotification::NotifyInvalidFactory.Array, factoryItems, 2);

	delete building;

	Check("plain: the display no longer places it", DisplayClass::Instance.CurrentBuilding == nullptr);
	Check("plain: the light source deleted", LightSourceClass::Array.Count == lights - 1);
	Check("plain: into limbo (outside a game): the base spacing unmarked, the fire out",
		world.At(6, 6).BaseSpacerOfHouses == 0 && world.At(12, 12).BaseSpacerOfHouses == bit && fire.UnInits == 1);
	Check("plain: out of the array (0x45AE10)", BuildingClass::Array.Count == 2 && BuildingClass::Array.Items[0] == &stay
		&& BuildingClass::Array.Items[1] == &stay2);
	Check("plain: out of the secret labs", BuildingClass::SecretLabs.Count == 0);
	Check("plain: both animations deleted", animDeaths == 2);
	Check("plain: the build-up shape given back", type.Buildup == nullptr && !type.BuildupLoaded);
	Check("plain: outside a game the power is not rechecked", !house.RecheckPower);
	Check("plain: the factory deleted", FactoryClass::Array.Count == factories - 1);
	Check("plain: off the listener lists", PointerExpiredNotification::NotifyInvalidAnim.Array.Count == 1
		&& PointerExpiredNotification::NotifyInvalidAnim.Array.Items[0] == &stay
		&& PointerExpiredNotification::NotifyInvalidFactory.Array.Count == 1
		&& PointerExpiredNotification::NotifyInvalidFactory.Array.Items[0] == &stay);
	Check("plain: out of the id table", !TargetIndex.Is_Present(4242));

	world.At(12, 12).BaseSpacerOfHouses = 0;
	house.Base.Cells_24.Clear();
	world.Rules.AIBaseSpacing = spacing;
}

// In a game: a cloak generator in limbo that grants a superweapon.
void Test_Running()
{
	world.Reset();
	static HouseClass house;
	house.ArrayIndex = 2;
	static SuperWeaponTypeClass kind{};
	static SuperClass super{};
	super.Type = &kind;
	super.IsPresent = true;
	super.CanHold = true;
	SuperClass * supers[1] = {&super};
	LentArray<SuperClass *> owned(house.Supers, supers, 1);
	LentArray<SuperClass *> instances(SuperClass::Array, supers, 1);
	static BuildingTypeClass type;
	type.Shape = Foundation::_1x1;
	type.CloakGenerator = true;
	type.CloakRadiusInCells = 1;
	type.SuperWeapon = 0;
	type.ArrayIndex = 5;
	house.OwnedBuildings = 1;
	house.OwnedBuildingTypes.Increment(5);
	house.RecheckPower = false;
	house.RecheckTechTree = false;
	HouseClass::CurrentPlayer = &house;
	Game::IsActive = true;

	unsigned char block[9 * 9];
	BSurface mask(9, 9, 1, block);
	BuildingClass::CloakMask = &mask;

	FakeBuilding * const building = new FakeBuilding;
	building->Type = &type;
	building->Owner = &house;
	building->Location = Centre(8, 8);
	building->Health = 50;
	building->unknown_544 = 100;
	// Cloaking at 15: no cloak slot is asked.
	building->CloakState = 1;
	building->Translucency = 15;
	static FakeAnim fire;
	fire.UnInits = 0;
	building->DamageFireAnims[3] = &fire;
	world.At(8, 8).FirstObject = building;

	// The cloak of radius 1 (the plus around (8, 8)) and one cell beyond.
	unsigned const bit = 1u << 2;
	CellStruct const plus[5] = {{8, 7}, {7, 8}, {8, 8}, {9, 8}, {8, 9}};
	for (CellStruct const cell : plus) {
		world.At(cell.X, cell.Y).CloakedByHouses = bit;
	}
	world.At(8, 6).CloakedByHouses = bit;
	// A generator three cells east (9 < 4 * 3 * 3), powered and idle.
	static BuildingTypeClass otherType;
	otherType.Shape = Foundation::_1x1;
	otherType.CloakGenerator = true;
	otherType.CloakRadiusInCells = 1;
	static Generator near;
	near.Type = &otherType;
	near.Location = Centre(11, 8);
	near.IsAlive = true;
	near.HasCloakingData = 0;
	BuildingClass * all[2] = {building, &near};
	LentArray<BuildingClass *> array(BuildingClass::Array, all, 2);

	delete building;
	world.At(8, 8).FirstObject = nullptr;

	Check("running: the fire out (already in limbo: the destructor's own loop)", fire.UnInits == 1);
	bool cleared = true;
	for (CellStruct const cell : plus) {
		cleared = cleared && world.At(cell.X, cell.Y).CloakedByHouses == 0;
	}
	Check("running: the cloak taken off in one forced step, its own centre too", cleared
		&& world.At(8, 6).CloakedByHouses == bit);
	Check("running: the generator nearby grows its cloak again", near.HasCloakingData == 1 && near.NeedsRedraw);
	Check("running: the weapon nothing grants any more is lost", !super.IsPresent && house.RecheckTechTree);
	Check("running: the health differs: the power rechecked", house.RecheckPower);
	Check("running: off the owner's counts", house.OwnedBuildings == 0 && house.OwnedBuildingTypes.GetItemCount(5) == 0);
	Check("running: out of the array", BuildingClass::Array.Count == 1 && BuildingClass::Array.Items[0] == &near);

	// Full health, no generator, no weapon: the counts only.
	static BuildingTypeClass plain;
	plain.Shape = Foundation::_1x1;
	plain.ArrayIndex = 5;
	house.OwnedBuildings = 1;
	house.OwnedBuildingTypes.Increment(5);
	house.RecheckPower = false;
	FakeBuilding * const whole = new FakeBuilding;
	whole->Type = &plain;
	whole->Owner = &house;
	whole->Health = 100;
	whole->unknown_544 = 100;
	delete whole;
	Check("full health: the power not rechecked, the counts lowered", !house.RecheckPower && house.OwnedBuildings == 0
		&& house.OwnedBuildingTypes.GetItemCount(5) == 0);

	// The executable reads through a missing owner or type (a fault); under
	// FIX BuildingDestructorNoOwner and BuildingDestructorNoType nothing is:
	// without an owner the health that differs changes nothing; without a
	// type the power is rechecked but the counts are left (no tracking).
	if constexpr (Fixes::Enabled) {
		FakeBuilding * const ownerless = new FakeBuilding;
		ownerless->Type = &plain;
		ownerless->Health = 50;
		delete ownerless;
		Check("no owner: gone, nothing told", !house.RecheckPower && house.OwnedBuildings == 0);
		house.OwnedBuildings = 1;
		FakeBuilding * const typeless = new FakeBuilding;
		typeless->Owner = &house;
		typeless->Health = 50;
		delete typeless;
		Check("no type: gone, the power rechecked, the counts left", house.RecheckPower && house.OwnedBuildings == 1);
	}

	Retire(near); // the destructor is real (tests/fakes.h)
	BuildingClass::CloakMask = nullptr;
	HouseClass::CurrentPlayer = nullptr;
	Unsorted::CurrentSWType = 0; // the lost weapon was the aimed one (0)
	SuperClass::ShowTimers.Clear();
	Game::IsActive = false;
	world.Reset();
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World instance;
	worldPointer = &instance;
	Test_Vectors();
	Test_Plain();
	Test_Running();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
