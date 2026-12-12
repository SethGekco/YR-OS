// VERIFIES 0x755D10 (VoxLib::~VoxLib())
// VERIFIES 0x5F61A0 (VoxelStruct::Release() (?))
// VERIFIES 0x5F8080 (ObjectTypeClass::ReleaseChargerVoxels() (?))
// VERIFIES 0x5F7400 (ObjectTypeClass::~ObjectTypeClass())
// VERIFIES 0x5F9AE0 (ObjectTypeClass::~ObjectTypeClass(), deleting)
// VERIFIES 0x717DB0 (DynamicVectorClass<TechnoTypeClass *>::RemoveItem(int))
// VERIFIES 0x711AE0 (TechnoTypeClass::~TechnoTypeClass())
// VERIFIES 0x7179A0 (TechnoTypeClass::~TechnoTypeClass(), deleting)
// VERIFIES 0x6A46D0 (SideClass::FindIndex(char const *) (?))
// VERIFIES 0x6A4930 (SideClass::~SideClass(), deleting)
// VERIFIES 0x6A4920 (SideClass::WhatAmI() const)
// VERIFIES 0x6A4910 (SideClass::Size() const)
// VERIFIES 0x6A4550 (SideClass::SideClass(char const *))
//
// Expected values by hand, read off the pseudocode: which pointers each
// destructor frees and clears and which lists the dying object leaves.
// The frees themselves are not observable; the pointers handed over are
// heap blocks, so a wrong free shows under a checking allocator only.
#include "graphics/motlib.h"
#include "graphics/voxlib.h"
#include "object/pointerexpirednotification.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "side/sideclass.h"
#include "types/objecttypeclass.h"
#include "types/technotypeclass.h"

#include <cstdint>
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

// ObjectTypeClass and TechnoTypeClass are abstract (WhatAmI).
class PlainObjectType : public ObjectTypeClass
{
public:
	explicit PlainObjectType(char const * id) : ObjectTypeClass(id) {}
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
};

class PlainTechnoType : public TechnoTypeClass
{
public:
	PlainTechnoType(char const * id, int speedType) : TechnoTypeClass(id, speedType) {}
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
};

template<class T, class U>
int IndexOf(DynamicVectorClass<T> const & list, U * item)
{
	for (int i = 0; i < list.Count; ++i) {
		if (list.Items[i] == item) {
			return i;
		}
	}
	return -1;
}

void TestVoxels()
{
	// The three blocks are freed and the pointers cleared; the object is
	// built in raw storage so the fields can be read afterwards.
	{
		alignas(VoxLib) unsigned char raw[sizeof(VoxLib)];
		VoxLib * const lib = new (raw) VoxLib{};
		lib->HeaderData = static_cast<VoxelSectionHeader *>(::operator new(sizeof(VoxelSectionHeader) * 2));
		lib->TailerData = static_cast<VoxelSectionTailer *>(::operator new(sizeof(VoxelSectionTailer)));
		lib->BodyData = static_cast<unsigned char *>(::operator new(32));
		lib->~VoxLib();
		VoxLib const * const after = std::launder(reinterpret_cast<VoxLib *>(raw));
		Check("~VoxLib clears the three pointers",
			after->HeaderData == nullptr && after->TailerData == nullptr && after->BodyData == nullptr);
	}
	// A library without blocks.
	{
		VoxLib * const lib = new VoxLib{};
		delete lib;
		Check("~VoxLib without blocks", true);
	}

	VoxelStruct voxel;
	voxel.Release();
	Check("Release of an empty pair", voxel.VXL == nullptr && voxel.HVA == nullptr);
	voxel.VXL = new VoxLib{};
	voxel.HVA = new MotLib;
	voxel.Release();
	Check("Release deletes and forgets both", voxel.VXL == nullptr && voxel.HVA == nullptr);
	voxel.HVA = new MotLib;
	voxel.Release();
	Check("Release with the motion data only", voxel.VXL == nullptr && voxel.HVA == nullptr);
	voxel.VXL = new VoxLib{};
	voxel.Release();
	Check("Release with the body only", voxel.VXL == nullptr && voxel.HVA == nullptr);
}

void TestObjectType()
{
	int const objectsBefore = ObjectTypeClass::Array.Count;
	int const typesBefore = AbstractTypeClass::Array.Count;

	// The charger voxels alone: the other voxel members are kept.
	{
		PlainObjectType type("W7UCHG");
		type.ChargerTurrets[0].VXL = new VoxLib{};
		type.ChargerTurrets[3].HVA = new MotLib;
		type.ChargerTurrets[17].VXL = new VoxLib{};
		type.ChargerTurrets[17].HVA = new MotLib;
		type.ChargerBarrels[0].HVA = new MotLib;
		type.ChargerBarrels[9].VXL = new VoxLib{};
		type.ChargerBarrels[17].VXL = new VoxLib{};
		VoxLib * const main = new VoxLib{};
		type.MainVoxel.VXL = main;
		type.ReleaseChargerVoxels();
		bool clear = true;
		for (int i = 0; i < 18; ++i) {
			clear = clear && type.ChargerTurrets[i].VXL == nullptr && type.ChargerTurrets[i].HVA == nullptr
				&& type.ChargerBarrels[i].VXL == nullptr && type.ChargerBarrels[i].HVA == nullptr;
		}
		Check("ReleaseChargerVoxels clears all 36 pairs", clear);
		Check("ReleaseChargerVoxels keeps the main voxel", type.MainVoxel.VXL == main);
		type.ReleaseChargerVoxels();
		Check("ReleaseChargerVoxels twice", type.MainVoxel.VXL == main);
		// The destructor frees the main voxel.
	}
	Check("a destroyed type left ObjectTypeClass::Array", ObjectTypeClass::Array.Count == objectsBefore);
	Check("a destroyed type left AbstractTypeClass::Array", AbstractTypeClass::Array.Count == typesBefore);

	// Three types; the middle one dies first and the others close the gap.
	PlainObjectType * const first = new PlainObjectType("W7UA");
	PlainObjectType * const middle = new PlainObjectType("W7UB");
	PlainObjectType * const last = new PlainObjectType("W7UC");
	Check("three types joined", ObjectTypeClass::Array.Count == objectsBefore + 3
		&& ObjectTypeClass::Array.Items[objectsBefore + 1] == middle);

	// An image of its own is freed; every voxel member and a cache entry
	// list go with the type.
	middle->Image = static_cast<SHPStruct *>(::operator new(16));
	middle->ImageAllocated = true;
	middle->MainVoxel.VXL = new VoxLib{};
	middle->MainVoxel.HVA = new MotLib;
	middle->TurretVoxel.VXL = new VoxLib{};
	middle->BarrelVoxel.HVA = new MotLib;
	middle->ChargerTurrets[5].VXL = new VoxLib{};
	middle->ChargerBarrels[11].HVA = new MotLib;
	// The deleting variant (slot 0 through the base pointer).
	AbstractTypeClass * const base = middle;
	delete base;
	Check("deleted type left the array", ObjectTypeClass::Array.Count == objectsBefore + 2
		&& ObjectTypeClass::Array.Items[objectsBefore] == first
		&& ObjectTypeClass::Array.Items[objectsBefore + 1] == last);
	Check("deleted type left AbstractTypeClass::Array", AbstractTypeClass::Array.Count == typesBefore + 2
		&& IndexOf(AbstractTypeClass::Array, static_cast<AbstractTypeClass *>(middle)) == -1);

	// An image that is not the type's own is left alone.
	alignas(4) static unsigned char borrowed[16] = {0x5A};
	first->Image = reinterpret_cast<SHPStruct *>(borrowed);
	first->ImageAllocated = false;
	delete first;
	Check("borrowed image untouched", borrowed[0] == 0x5A);
	// A type that is in neither list any more (taken out by hand) dies
	// without touching the lists.
	ObjectTypeClass::Array.RemoveItem(IndexOf(ObjectTypeClass::Array, static_cast<ObjectTypeClass *>(last)));
	int const objectsNow = ObjectTypeClass::Array.Count;
	delete last;
	Check("type missing from the array", ObjectTypeClass::Array.Count == objectsNow && objectsNow == objectsBefore);
	Check("AbstractTypeClass::Array as before", AbstractTypeClass::Array.Count == typesBefore);
}

void TestTechnoType()
{
	// 0x717DB0: the instantiation is the template's RemoveItem. The
	// pointers are never followed.
	{
		TechnoTypeClass * const a = reinterpret_cast<TechnoTypeClass *>(std::uintptr_t{0x1000});
		TechnoTypeClass * const b = reinterpret_cast<TechnoTypeClass *>(std::uintptr_t{0x2000});
		TechnoTypeClass * const c = reinterpret_cast<TechnoTypeClass *>(std::uintptr_t{0x3000});
		DynamicVectorClass<TechnoTypeClass *> list;
		list.AddItem(a);
		list.AddItem(b);
		list.AddItem(c);
		Check("RemoveItem past the end", !list.RemoveItem(3) && list.Count == 3);
		Check("RemoveItem in the middle", list.RemoveItem(1) && list.Count == 2 && list.Items[0] == a
			&& list.Items[1] == c);
		Check("RemoveItem of the last", list.RemoveItem(1) && list.Count == 1 && list.Items[0] == a);
		Check("RemoveItem of the only one", list.RemoveItem(0) && list.Count == 0);
		Check("RemoveItem on an empty list", !list.RemoveItem(0) && list.Count == 0);
	}

	int const technoBefore = TechnoTypeClass::Array.Count;
	int const notifyBefore = PointerExpiredNotification::NotifyInvalidType.Array.Count;
	int const objectsBefore = ObjectTypeClass::Array.Count;

	PlainTechnoType * const first = new PlainTechnoType("W7UTA", 0);
	PlainTechnoType * const middle = new PlainTechnoType("W7UTB", 0);
	PlainTechnoType * const last = new PlainTechnoType("W7UTC", 0);
	Check("three techno types joined", TechnoTypeClass::Array.Count == technoBefore + 3
		&& PointerExpiredNotification::NotifyInvalidType.Array.Count == notifyBefore + 3
		&& ObjectTypeClass::Array.Count == objectsBefore + 3);

	// Cameos of its own are freed, borrowed ones are not.
	alignas(4) static unsigned char borrowed[16] = {0x3C};
	middle->Cameo = static_cast<SHPStruct *>(::operator new(16));
	middle->CameoAllocated = true;
	middle->AltCameo = reinterpret_cast<SHPStruct *>(borrowed);
	middle->AltCameoAllocated = false;
	AbstractTypeClass * const base = middle; // the deleting variant
	delete base;
	Check("deleted techno type left TechnoTypeClass::Array", TechnoTypeClass::Array.Count == technoBefore + 2
		&& TechnoTypeClass::Array.Items[technoBefore] == first
		&& TechnoTypeClass::Array.Items[technoBefore + 1] == last);
	Check("deleted techno type left NotifyInvalidType",
		PointerExpiredNotification::NotifyInvalidType.Array.Count == notifyBefore + 2
		&& IndexOf(PointerExpiredNotification::NotifyInvalidType.Array, static_cast<AbstractClass *>(middle)) == -1);
	Check("deleted techno type left ObjectTypeClass::Array", ObjectTypeClass::Array.Count == objectsBefore + 2);
	Check("borrowed cameo untouched", borrowed[0] == 0x3C);

	first->AltCameo = static_cast<SHPStruct *>(::operator new(16));
	first->AltCameoAllocated = true;
	first->Cameo = reinterpret_cast<SHPStruct *>(borrowed);
	first->CameoAllocated = false;
	delete first;
	Check("first techno type gone", TechnoTypeClass::Array.Count == technoBefore + 1
		&& TechnoTypeClass::Array.Items[technoBefore] == last);

	// A type already out of the listener list leaves the other lists.
	PointerExpiredNotification::NotifyInvalidType.Array.RemoveItem(
		IndexOf(PointerExpiredNotification::NotifyInvalidType.Array, static_cast<AbstractClass *>(last)));
	delete last;
	Check("all techno types gone", TechnoTypeClass::Array.Count == technoBefore
		&& PointerExpiredNotification::NotifyInvalidType.Array.Count == notifyBefore
		&& ObjectTypeClass::Array.Count == objectsBefore);

	// A stack object runs the plain destructor.
	{
		PlainTechnoType type("W7UTD", 0);
		Check("stack techno type joined", TechnoTypeClass::Array.Count == technoBefore + 1);
	}
	Check("stack techno type left", TechnoTypeClass::Array.Count == technoBefore
		&& PointerExpiredNotification::NotifyInvalidType.Array.Count == notifyBefore);
}

void TestSide()
{
	// The announcement of a dying type reaches the rules.
	static RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;

	Check("no side by that name in an empty list", SideClass::FindIndex("GDI") == -1);

	// The default constructor is the loading path: the sides join the list
	// by hand here.
	SideClass * const gdi = new SideClass;
	SideClass * const nod = new SideClass;
	SideClass * const third = new SideClass;
	std::strcpy(gdi->ID, "GDI");
	std::strcpy(nod->ID, "Nod");
	std::strcpy(third->ID, "ThirdSide");
	SideClass::Array.AddItem(gdi);
	SideClass::Array.AddItem(nod);
	SideClass::Array.AddItem(third);

	Check("WhatAmI is Side (28)", static_cast<int>(gdi->WhatAmI()) == 28);
	Check("Size is 0xB4", gdi->Size() == 0xB4);
	Check("FindIndex exact", SideClass::FindIndex("GDI") == 0 && SideClass::FindIndex("Nod") == 1
		&& SideClass::FindIndex("ThirdSide") == 2);
	Check("FindIndex ignores case", SideClass::FindIndex("gdi") == 0 && SideClass::FindIndex("NOD") == 1
		&& SideClass::FindIndex("thirdside") == 2);
	Check("FindIndex of a prefix or a longer name", SideClass::FindIndex("Third") == -1
		&& SideClass::FindIndex("GDI2") == -1 && SideClass::FindIndex("") == -1);
	// Two sides of one name: the first wins.
	std::strcpy(third->ID, "nod");
	Check("FindIndex answers the first match", SideClass::FindIndex("Nod") == 1);
	std::strcpy(third->ID, "ThirdSide");

	nod->HouseTypes.AddItem(4);
	nod->HouseTypes.AddItem(7);
	AbstractClass * const base = nod; // slot 0, the deleting destructor
	delete base;
	Check("deleted side left the list", SideClass::Array.Count == 2 && SideClass::Array.Items[0] == gdi
		&& SideClass::Array.Items[1] == third);
	Check("FindIndex after the removal", SideClass::FindIndex("Nod") == -1 && SideClass::FindIndex("ThirdSide") == 1);

	// A side that is not in the list dies without touching it.
	SideClass * const loose = new SideClass;
	delete loose;
	Check("loose side", SideClass::Array.Count == 2);
	delete gdi;
	delete third;
	Check("every side gone", SideClass::Array.Count == 0 && SideClass::FindIndex("GDI") == -1);

	// The INI constructor: the side is named, takes the scenario's next
	// number (0 without a scenario) and joins both lists.
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = nullptr;
	int const typesBefore = AbstractTypeClass::Array.Count;
	SideClass * const allies = new SideClass("Allies");
	Check("named side: ID and Name", std::strcmp(allies->ID, "Allies") == 0 && std::strcmp(allies->Name, "Allies") == 0);
	Check("named side: no scenario, id 0", allies->UniqueID == 0);
	Check("named side: empty house list", allies->HouseTypes.Count == 0 && allies->HouseTypes.Items == nullptr
		&& allies->HouseTypes.Capacity == 0 && allies->HouseTypes.CapacityIncrement == 10
		&& allies->HouseTypes.IsInitialized && !allies->HouseTypes.IsAllocated);
	Check("named side: +0xB0 stays 0", allies->HouseTypes.unknown_18 == 0);
	Check("named side: listed", SideClass::Array.Count == 1 && SideClass::Array.Items[0] == allies);
	Check("named side: among the types", AbstractTypeClass::Array.Count == typesBefore + 1
		&& AbstractTypeClass::Array.Items[typesBefore] == allies);
	static ScenarioClass scenario;
	scenario.UniqueID = 1000000;
	ScenarioClass::Instance = &scenario;
	SideClass * const soviets = new SideClass("Soviets");
	Check("second side: the scenario's next number", soviets->UniqueID == 1000001 && scenario.UniqueID == 1000001);
	Check("second side: appended", SideClass::Array.Count == 2 && SideClass::Array.Items[1] == soviets
		&& SideClass::FindIndex("soviets") == 1 && SideClass::FindIndex("ALLIES") == 0);
	// A list that may not grow (full, no increment) leaves the side out.
	int const savedIncrement = SideClass::Array.CapacityIncrement;
	int const capacity = SideClass::Array.Capacity;
	while (SideClass::Array.Count < capacity) {
		SideClass * const filler = soviets;
		SideClass::Array.AddItem(filler);
	}
	SideClass::Array.CapacityIncrement = 0;
	SideClass * const unlisted = new SideClass("Yuri");
	Check("full list: the side is built", std::strcmp(unlisted->ID, "Yuri") == 0 && unlisted->UniqueID == 1000002);
	Check("full list: but not listed", SideClass::Array.Count == capacity && SideClass::FindIndex("Yuri") == -1);
	SideClass::Array.CapacityIncrement = savedIncrement;
	SideClass::Array.Count = 2; // the fillers go
	delete unlisted;
	delete soviets;
	delete allies;
	Check("named sides gone", SideClass::Array.Count == 0 && AbstractTypeClass::Array.Count == typesBefore);
	ScenarioClass::Instance = savedScenario;
	RulesClass::Instance = savedRules;
}

} // namespace

int main()
{
	TestVoxels();
	TestObjectType();
	TestTechnoType();
	TestSide();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures;
}
